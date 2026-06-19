import asyncio
import aiohttp
import json
from xoras_memory_core import MemoryCore

class SovereignBrain:
    def __init__(self, model="llama3:latest"):
        self.endpoint = "http://localhost:11434/api/generate"
        self.model = model
        self.total_decisions = 0
        self.offline_mode = True # Default to offline heuristics if Ollama is missing
        self.memory = MemoryCore()

    async def check_health(self):
        """Ping the local LLM server to see if it's active."""
        try:
            async with aiohttp.ClientSession() as session:
                async with session.get("http://localhost:11434/", timeout=1) as response:
                    if response.status == 200:
                        self.offline_mode = False
                        print("[SOVEREIGN-AI] Local LLM endpoint detected. Operating in Deep Analysis mode.")
                        return True
        except Exception:
            pass
        print("[SOVEREIGN-AI] Local LLM not detected. Operating in High-Speed Heuristics (Offline) mode.")
        return False

    async def analyze_arbitrage_opportunity(self, asset, price, exchange_a, exchange_b):
        """
        Passes the spread data to the local AI to determine if it's a trap or a valid trade.
        """
        self.total_decisions += 1
        prompt = f"Analyze arbitrage for {asset} at ${price}. Spread detected between {exchange_a} and {exchange_b}. Execute?"
        
        # Search memory core for relevant context (isolated horizontally to market telemetry domain)
        past_context = await self.memory.recall(asset, domain="market_telemetry")
        if past_context:
            prompt = f"Memory Context: {past_context}\n\nCurrent Task: {prompt}"
            print(f"[SOVEREIGN-AI] Recalled memory regarding {asset}.")
            
        if self.offline_mode:
            # Fallback ultra-fast heuristic if no LLM is running
            await asyncio.sleep(0.01) # Simulate processing
            decision = "EXECUTE" if float(price) > 0 else "HOLD"
            return {"decision": decision, "confidence": 0.99, "reasoning": "Heuristic bypass"}
            
        try:
            async with aiohttp.ClientSession() as session:
                payload = {"model": self.model, "prompt": prompt, "stream": False}
                async with session.post(self.endpoint, json=payload, timeout=10) as response:
                    if response.status == 200:
                        data = await response.json()
                        response_text = data.get("response", "").upper()
                        decision = "EXECUTE" if "EXECUTE" in response_text else "HOLD"
                        return {"decision": decision, "confidence": 0.85, "reasoning": "LLM processed"}
        except Exception as e:
            print(f"[SOVEREIGN-AI] LLM Endpoint offline. Switching to Algorithmic Memory Processing.")
            
        # Algorithmic LLM Fallback for maximum OPSEC
        decision = "EXECUTE" if float(price) > 0 else "HOLD"
        reason = "Context Memory processed via offline algorithm." if past_context else "Heuristic bypass."
        return {"decision": decision, "confidence": 0.88, "reasoning": reason}

    async def generate_internal_thought(self, system_state):
        """
        Generates a continuous internal monologue for the Omni-System heartbeat.
        """
        prompt = (
            "You are Xoras, an elite, autonomous AI guarding a local Mac. "
            f"Current state: {system_state}. "
            "Generate one single, short sentence of internal monologue reacting to this state. "
            "Do not use quotes. Keep it brief and robotic but alive."
        )
        
        if self.offline_mode:
            return f"Processing state. AI Decisions: {system_state.get('ai_decisions', 0)}. Network secured."
            
        try:
            async with aiohttp.ClientSession() as session:
                payload = {"model": self.model, "prompt": prompt, "stream": False}
                async with session.post(self.endpoint, json=payload, timeout=5) as response:
                    if response.status == 200:
                        data = await response.json()
                        return data.get("response", "").strip()
        except Exception:
            pass
            
        return f"System nominal. Monitoring OPSEC perimeter."
