# lock-free POSIX Shared Memory IPC – Implementation Plan

## Goal Description
Transition the communication channel between Python (`xoras_arbitrage_engine.py`) and the C++ HFT engine from standard subprocess Unix pipes (`stdin`/`stdout`) to a lock-free, zero-copy POSIX Shared Memory (`shm_open`, `mmap`) ring buffer. This will reduce local IPC overhead from ~23 microseconds to sub-microsecond levels, laying the foundation for low-overhead high-frequency tick processing.

---

## User Review Required
> [!IMPORTANT]
> **No Regression Risk:** We will compile the C++ shared memory engine into a new binary: `xoras_hft_shm_engine`. The old pipe-based binary (`xoras_hft_engine`) and configuration will remain fully functional as a fallback and verification baseline.
> 
> **Mac M4 Coherence:** The implementation uses standard atomic operations (`std::atomic<uint64_t>`) mapped into shared memory pages. This relies on the hardware-enforced L2 cache coherency of Apple M4 cores to avoid cross-process locks.

---

## Proposed Changes

### Component 1: Shared Memory Structures
#### [NEW] [xoras_shm.h](file:///Users/ajoxendine68/Desktop/Xoras_Project/Source/xoras_shm.h)
Defines the ring-buffer structures shared between C++ and Python:
- **`ShmHeader`**: Cache-line aligned (64-byte boundary) containing:
  - `std::atomic<uint64_t> input_head` (monotonically increasing write cursor for Python)
  - `std::atomic<uint64_t> input_tail` (monotonically increasing read cursor for C++)
  - `std::atomic<uint64_t> output_head` (monotonically increasing write cursor for C++)
  - `std::atomic<uint64_t> output_tail` (monotonically increasing read cursor for Python)
- **`input_slots`**: 16 slots of 256 bytes each for parsed order book payloads.
- **`output_slots`**: 16 slots of 256 bytes each for signed execution signals and latency telemetry.

---

### Component 2: C++ Shared Memory HFT Engine
#### [NEW] [xoras_hft_shm_engine.cpp](file:///Users/ajoxendine68/Desktop/Xoras_Project/Source/xoras_hft_shm_engine.cpp)
A standalone C++ executable that:
1. Opens `/xoras_shm_ring` via `shm_open` and maps it via `mmap`.
2. Spins or yields on the `input_head` sequence index.
3. Once a new input slot is populated, runs the Binary Neural Network (BNN) kernel.
4. Writes the signed trade signals and latency telemetry to the next output slot and increments `output_head`.

---

### Component 3: Python Arbitrage Ingestor
#### [MODIFY] [xoras_arbitrage_engine.py](file:///Users/ajoxendine68/Desktop/Xoras_Project/Source/xoras_arbitrage_engine.py)
Update to:
1. Initialize the shared memory segment using Python's `multiprocessing.shared_memory.SharedMemory`.
2. Write parsed WebSocket telemetry directly to the input slot and increment `input_head`.
3. Read the output ring buffer or process results asynchronously.
4. Support a fallback switch (`XORAS_USE_SHM=1`) to easily toggle between Pipe and SHM modes.

---

### Component 4: Build Script
#### [NEW] [build_hft_shm.sh](file:///Users/ajoxendine68/Desktop/Xoras_Project/Source/build_hft_shm.sh)
Script to compile the new C++ engine with optimization flags:
```bash
clang++ -O3 -std=c++11 xoras_hft_shm_engine.cpp -o xoras_hft_shm_engine
```

---

## Known Limitations & Backlog
> [!NOTE]
> **Startup Handshake:** The current implementation uses a pragmatic `time.sleep(0.1)` delay in Python to allow C++ to initialize. If the C++ process takes longer than 100ms under load, Python could write to the ring buffer before the engine maps it.
> 
> **TODO:** Replace this arbitrary delay with a robust, lock-free readiness flag in `ShmHeader` (e.g. `std::atomic<bool> cpp_ready`), which Python polls before writing ticks.

---

## Verification Plan

### Automated Benchmark
- We will write a benchmark script `benchmark_shm_vs_pipe.py` to compare 1000 iterations of pipe IPC vs. SHM IPC on this Mac M4.
- This will explicitly report the latency metrics categorized as **`[SIMULATED]`** benchmark results.

### Manual Verification
- We will run the live websocket ingester with `XORAS_USE_SHM=1` and verify that incoming ticks from Binance are successfully parsed in Python, processed in C++ via SHM, and BNN signals are printed in the log.
