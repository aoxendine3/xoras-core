# Xoras System: Present State, Resources, and Advanced Research

A comprehensive audit of the Xoras CTPU ecosystem, local database conversations, wisdom ledger databases, and future architectural theories.

---

## 1. Present State & Active Resources

The Xoras System spans two key environments: the **Command Center (Tauri 2.0)** and the **Sovereign Engine Core (Python/C++).**

```mermaid
graph TD
    subgraph "Command Center (Tauri 2.0)"
        A["Tauri Backend (Rust)"] --> B["SQLite xoras.db"]
        A --> C["System Monitor (sysinfo 0.33)"]
        A --> D["Anomaly Detector (listen_any)"]
    end
    
    subgraph "Sovereign Engine Core (Python/C++)"
        E["OmniCore (xoras_omni_core.py)"] --> F["SovereignBrain (Ollama Link)"]
        E --> G["Arbitrage Engine (xoras_arbitrage_engine.py)"]
        E --> H["Swarm Manager (xoras_swarm_manager.py)"]
        E --> I["Sentinel Guard (sentinel_core.py)"]
    end
    
    subgraph "Omni-Dojo Testing Ground"
        J["Error Catalyst (global_catalyst.db)"]
        K["Wisdom Archives (Training Manuals)"]
        L["Active Knowledge (XORAS_ACTIVE_KNOWLEDGE.json)"]
    end
    
    F <--> M["Ollama (llama3:latest)"]
    B <--> J
```

### Active Core Subsystems
1. **Command Center Backend:** Built with Tauri 2.0 and Rust. It compiles cleanly. Features a single-instance CPU monitor using `sysinfo 0.33` (preventing CPU thread overhead) and a global `listen_any` event subscriber in `anomaly.rs`. Both log system metrics and anomalies directly to SQLite.
2. **Sovereign Brain (`xoras_sovereign_ai.py`):** Coordinates model inference with local Ollama APIs.
   > [!IMPORTANT]
   > **Bug Fix Deployed:** The default model configuration in `xoras_sovereign_ai.py` has been updated from `llama3.2:latest` (which was deleted to free up space) to `llama3:latest` (the active 4.7 GB model) to prevent execution crashes during local testing.
3. **Offensive Sentinel (`xoras_sentinel_offensive.py` & `sentinel_core.py`):** Actively audits local Mac network connections via `lsof -i -n -P`, logging established external ports to `sentinel.db`, and serving a status web page on port `9090`.
4. **Wisdom Sandbox (`Omni_Dojo_Sandbox`):** Contains `global_catalyst.db` (error database documenting division-by-zero fixes and OS daemon validation logs) and `XORAS_ACTIVE_KNOWLEDGE.json` (a 335 KB structural index of all python entities and modules).

---

## 2. Local Database & Conversation Audit

Querying the local SQLite database (`~/Library/Application Support/Xoras/xoras.db`) reveals a single active conversation history.

### The Findings
* **User Directives:** The user has established strict quality guidelines for the system's responses.
  > "You are not allowed to settle at 'this is my 100% now.' That is not acceptable. If I notice that your quality is not visibly improving over time, I will call it out. I want you to treat every single task like it’s an opportunity to raise your own ceiling — not just complete the task."
* **System Limitation Exposed:** When asked how to solve Tauri permission block issues, the previous local model (`llama3.2:latest`) hallucinated, suggesting the insertion of a custom `[permissions]` section into the `Cargo.toml` file and reading it in Rust. 
* **Conclusion:** This highlights the limitations of 3B parameter models for engineering tasks and reinforces the necessity of upgrading to `qwen2.5-coder:14b` for precise, non-hallucinated codebase assistance.

---

## 3. Advanced Research & Theoretical Horizons

To push the envelope, we explore three cutting-edge AI engineering theories:

### Theory A: Local Speculative Decoding
- **Concept:** Pair a fast, lightweight draft model (`Qwen-2.5-Coder-1.5B`, ~1GB RAM) with a heavy, high-performing target model (`Qwen-2.5-Coder-14B`, ~9GB RAM).
- **Impact:** The draft model predicts a token sequence at high speed (40+ tokens/sec) and the 14B model verifies it in parallel on the base M4 GPU. This achieves 14B reasoning quality at near 7B speed.

### Theory B: Hierarchical Multi-Agent Swarms
- **Concept:** Instead of running a single 70B model, we deploy a swarm of small, specialized models (e.g., 3B router, 7B coder, 8B validator) that coordinate tasks.
- **Impact:** Minimizes peak memory footprint below the 16 GB threshold, as only one specialized model executes at any given time, while achieving high-quality results by chaining reasoning steps.

### Theory C: Distributed Local Swarms (LAN Offloading)
- **Concept:** Shard large model layers across multiple devices on the local network (such as your M4 Mac, an iPad, or secondary laptop) using Petals-like protocols.
- **Impact:** Run massive, unquantized models (e.g. 70B or 405B) collectively on home hardware, keeping the dataset completely local and offline.
