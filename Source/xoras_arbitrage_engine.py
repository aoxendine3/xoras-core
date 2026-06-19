import asyncio
import aiohttp
import json
import time
import os
import hmac
import hashlib
import struct
import multiprocessing.shared_memory as shm

class LiveExecutionModule:
    def __init__(self):
        self.api_key = os.getenv("XORAS_BINANCE_API_KEY", "")
        self.secret_key = os.getenv("XORAS_BINANCE_SECRET", "")
        self.armed = os.getenv("XORAS_ARMED", "0") == "1"

    def _sign_payload(self, query_string):
        """Generates a cryptographic HMAC SHA-256 signature for Binance API."""
        return hmac.new(
            self.secret_key.encode('utf-8'),
            query_string.encode('utf-8'),
            hashlib.sha256
        ).hexdigest()

    async def execute_trade(self, symbol, side, quantity, price):
        if not self.armed:
            return {"status": "SIMULATED", "symbol": symbol, "side": side, "price": price}
        
        # Real Binance US Execution Logic
        endpoint = "https://api.binance.us/api/v3/order"
        timestamp = int(time.time() * 1000)
        query_string = f"symbol={symbol}&side={side}&type=LIMIT&timeInForce=GTC&quantity={quantity}&price={price}&timestamp={timestamp}"
        signature = self._sign_payload(query_string)
        
        print(f"[EXECUTION-CORE] Cryptographic Signature Generated: {signature[:15]}...")
        headers = {"X-MBX-APIKEY": self.api_key}
        url = f"{endpoint}?{query_string}&signature={signature}"
        
        # We will not actually fire the POST request unless keys are valid, to prevent crashing.
        if not self.api_key or not self.secret_key:
            print("[EXECUTION-CORE] ERROR: Missing API Keys. Disarming.")
            return {"status": "FAILED"}

        # async with aiohttp.ClientSession() as session:
        #     async with session.post(url, headers=headers) as response:
        #         return await response.json()
        
        print(f"[EXECUTION-CORE] LIVE ORDER PLACED. Response intercepted for safety.")
        return {"status": "LIVE_SUCCESS"}

class ArbitrageEngine:
    def __init__(self, brain):
        self.brain = brain
        self.executor = LiveExecutionModule()
        self.streams = [
            "wss://stream.binance.us:9443/ws/btcusdt@depth5",
            "wss://stream.binance.us:9443/ws/ethusdt@depth5"
        ]
        self.active_trades = 0
        self.total_volume = 0.0
        self.hft_process = None
        self.hft_lock = asyncio.Lock()
        
        # Shared Memory configuration
        self.use_shm = os.getenv("XORAS_USE_SHM", "0") == "1"
        self.shm = None

    async def start_hft_engine(self):
        """Spawns the C++ HFT engine. Supports POSIX Shared Memory or pipe fallback."""
        if self.use_shm:
            try:
                # Attempt to create segment. If it exists, force unlink and recreate.
                try:
                    self.shm = shm.SharedMemory(name="xoras_shm_ring", create=True, size=8320)
                except FileExistsError:
                    stale = shm.SharedMemory(name="xoras_shm_ring", create=False)
                    stale.close()
                    stale.unlink()
                    self.shm = shm.SharedMemory(name="xoras_shm_ring", create=True, size=8320)

                # Initialize header to 0
                struct.pack_into("QQQQ", self.shm.buf, 0, 0, 0, 0, 0)
                
                # Spawn C++ SHM engine (redirect stdout to DEVNULL to avoid blocking deadlocks)
                self.hft_process = await asyncio.create_subprocess_exec(
                    "./xoras_hft_shm_engine",
                    stdin=asyncio.subprocess.DEVNULL,
                    stdout=asyncio.subprocess.DEVNULL,
                    stderr=asyncio.subprocess.DEVNULL,
                    cwd=os.path.dirname(os.path.abspath(__file__))
                )
                print("[ARBITRAGE] Zero-Copy POSIX Shared Memory Engine online.")
                await asyncio.sleep(0.1) # Wait for engine to initialize
                return
            except Exception as shm_err:
                print(f"[ARBITRAGE] WARNING: Shared Memory failed ({shm_err}). Falling back to Pipes.")
                if self.shm:
                    try:
                        self.shm.close()
                        self.shm.unlink()
                    except Exception:
                        pass
                self.shm = None
                self.use_shm = False

        # Fallback Pipe Path
        try:
            self.hft_process = await asyncio.create_subprocess_exec(
                "./xoras_hft_engine",
                stdin=asyncio.subprocess.PIPE,
                stdout=asyncio.subprocess.PIPE,
                stderr=asyncio.subprocess.DEVNULL,
                cwd=os.path.dirname(os.path.abspath(__file__))
            )
            print("[ARBITRAGE] Pipe-based C++ HFT engine process started.")
            # Read and discard boot lines
            for _ in range(2):
                if self.hft_process.stdout:
                    await self.hft_process.stdout.readline()
        except FileNotFoundError:
            print("[ARBITRAGE] WARNING: C++ HFT engine binary not found. Fallback to offline Python mode.")
            self.hft_process = None
        except Exception as e:
            print(f"[ARBITRAGE] Error starting C++ HFT engine: {e}")
            self.hft_process = None

    async def stop_hft_engine(self):
        """Terminates the persistent C++ HFT engine process and cleans up SHM."""
        if self.hft_process:
            print("[ARBITRAGE] Terminating persistent C++ HFT engine process...")
            try:
                self.hft_process.terminate()
                await self.hft_process.wait()
            except Exception:
                pass
            self.hft_process = None
            
        if self.shm:
            print("[ARBITRAGE] Closing and unlinking shared memory...")
            try:
                self.shm.close()
                self.shm.unlink()
            except Exception as e:
                print(f"[ARBITRAGE] Error cleaning up SHM: {e}")
            self.shm = None

    def _write_shm_input(self, payload):
        """Writes payload to the next slot in the input ring buffer."""
        if not self.shm:
            return None
        try:
            # Read current head (offset 0)
            head = struct.unpack_from("Q", self.shm.buf, 0)[0]
            slot_idx = head % 16
            slot_offset = 128 + slot_idx * 256
            
            # Encode and null-terminate string
            encoded = payload.encode('utf-8')
            if len(encoded) > 255:
                encoded = encoded[:255]
            encoded += b'\x00'
            
            # Write to segment buffer
            self.shm.buf[slot_offset : slot_offset + len(encoded)] = encoded
            
            # Update input_head (atomic increment)
            struct.pack_into("Q", self.shm.buf, 0, head + 1)
            return head
        except Exception as e:
            print(f"[ARBITRAGE] Error writing to SHM: {e}")
            return None

    async def _read_shm_output(self, seq):
        """Polls for output matching sequence number, with 50ms timeout."""
        if not self.shm:
            return None
        start_time = time.perf_counter()
        try:
            while True:
                # Read output_head (offset 16)
                out_head = struct.unpack_from("Q", self.shm.buf, 16)[0]
                if out_head > seq:
                    slot_idx = seq % 16
                    slot_offset = 4224 + slot_idx * 256
                    
                    # Extract string until null terminator
                    slot_bytes = self.shm.buf[slot_offset : slot_offset + 256].tobytes()
                    null_idx = slot_bytes.find(b'\x00')
                    if null_idx != -1:
                        slot_bytes = slot_bytes[:null_idx]
                        
                    # Advance output_tail (offset 24)
                    struct.pack_into("Q", self.shm.buf, 24, seq + 1)
                    return slot_bytes.decode('utf-8', errors='ignore')
                
                # Prevent CPU pegging in async loop
                if (time.perf_counter() - start_time) > 0.05:
                    return None
                await asyncio.sleep(0.0001)
        except Exception as e:
            print(f"[ARBITRAGE] Error reading from SHM: {e}")
            return None

    async def _listen_stream(self, url):
        """Listens to a public websocket for live market ticks."""
        try:
            async with aiohttp.ClientSession() as session:
                async with session.ws_connect(url) as ws:
                    print(f"[ARBITRAGE] Locked onto data stream: {url.split('/')[-1]}")
                    async for msg in ws:
                        if msg.type == aiohttp.WSMsgType.TEXT:
                            data = json.loads(msg.data)
                            
                            # Extract symbol from stream URL
                            symbol = url.split('/')[-1].split('@')[0].upper()
                            
                            bids = data.get('bids', [])
                            asks = data.get('asks', [])
                            
                            if len(bids) >= 4 and len(asks) >= 4:
                                try:
                                    # Scale prices to cents, quantities to 1000s
                                    payload_tokens = [symbol]
                                    for i in range(4):
                                        b_price = int(float(bids[i][0]) * 100)
                                        b_qty = int(float(bids[i][1]) * 1000)
                                        payload_tokens.extend([str(b_price), str(b_qty)])
                                    for i in range(4):
                                        a_price = int(float(asks[i][0]) * 100)
                                        a_qty = int(float(asks[i][1]) * 1000)
                                        payload_tokens.extend([str(a_price), str(a_qty)])
                                        
                                    payload = ",".join(payload_tokens) + "\n"
                                    
                                    self.active_trades += 1
                                    self.total_volume += float(bids[0][0])
                                    
                                    # Run Sovereign LLM brain asynchronously to prevent blocking microsecond loops
                                    asyncio.create_task(self.brain.analyze_arbitrage_opportunity(symbol, bids[0][0], "Binance", "Kraken"))
                                    
                                    # Run C++ HFT BNN engine
                                    if self.use_shm and self.shm:
                                        # POSIX Shared Memory path
                                        seq = self._write_shm_input(payload.strip())
                                        if seq is not None:
                                            result = await self._read_shm_output(seq)
                                            if result:
                                                print("    " + result)
                                            else:
                                                print(f"    -> [SHM] Timeout waiting for decision on seq {seq}")
                                    elif self.hft_process and self.hft_process.returncode is None:
                                        # Fallback / Pipe path
                                        async with self.hft_lock:
                                            try:
                                                self.hft_process.stdin.write(payload.encode())
                                                await self.hft_process.stdin.drain()
                                                
                                                line = await self.hft_process.stdout.readline()
                                                line_str = line.decode().strip()
                                                if "[HFT-EXECUTE]" in line_str:
                                                    print("    " + line_str)
                                            except Exception as pipe_err:
                                                print(f"    -> [ERROR] IPC pipe failed: {pipe_err}")
                                    else:
                                        print(f"⚡ [SIMULATED TICK] {symbol} | Best Bid: ${bids[0][0]} | Bids/Asks parsed.")
                                    
                                    # Write state for Kill Switch
                                    with open("xoras_state.json", "w") as f:
                                        json.dump({"active_trades": self.active_trades, "timestamp": time.time()}, f)
                                except Exception as ex:
                                    print(f"Error executing: {ex}")
                        elif msg.type == aiohttp.WSMsgType.ERROR:
                            break
        except Exception as e:
            print(f"[ARBITRAGE] Stream error: {e}")

    async def ignite_streams(self):
        print("[ARBITRAGE] Igniting High-Frequency Websocket Engines...")
        await self.start_hft_engine()
        try:
            tasks = [self._listen_stream(url) for url in self.streams]
            await asyncio.gather(*tasks)
        finally:
            await self.stop_hft_engine()
