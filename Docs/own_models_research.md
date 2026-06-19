# Custom and Private Local Models for Xoras

To achieve absolute independence, privacy, and custom tailoring, the Xoras Command Center requires the ability to run proprietary or custom-trained models. Below is the architectural blueprint and roadmap for implementing this capability.

---

## 1. Local Inference Architectures for Tauri

We have three primary architectural pathways to execute our own models directly on the host machine:

### Pathway A: Tauri Sidecar with `llama.cpp` (Highly Recommended)
Tauri supports packaging external binaries called **sidecars**. We compile a lightweight `llama.cpp` server binary for target architectures (macOS Apple Silicon/Intel) and bundle it within the application.
- **How it works:** When Xoras starts, it spawns the `llama.cpp` sidecar server in the background on a random local port. The Rust backend communicates with it via standard HTTP/JSON (OpenAI-compatible API).
- **Pros:** Completely self-contained; no external dependencies or installations required for the user; utilizes Apple Silicon GPU acceleration (Metal) natively.
- **Cons:** Increases the initial application installer size by the size of the model (or we download the model file on first startup).

### Pathway B: Ollama Integration
If the host system already has Ollama installed or if we orchestrate its installation, we can interface directly with it.
- **How it works:** The Tauri backend sends requests to `http://localhost:11434/api/generate` or `/api/chat`.
- **Pros:** Extremely easy to configure; handles model loading/unloading automatically; supports a massive library of models (Llama 3, Phi 3, Mistral).
- **Cons:** Requires Ollama to be installed and running as a background daemon on the host.

### Pathway C: In-Process Inference via Rust (`candle` or `ort`)
We link an inference library directly into the Tauri Rust binary.
- **How it works:** Using Hugging Face's `candle` crate or `ort` (ONNX Runtime Rust bindings) to load and run models.
- **Pros:** Maximum control over memory and execution; zero IPC overhead.
- **Cons:** Higher development complexity; GPU acceleration configuration in Rust across different operating systems can be difficult to maintain.

---

## 2. Dataset Pipeline & Custom Fine-Tuning

To train a model specifically for the Xoras CTPU and Omni-Dojo, we establish a fine-tuning pipeline using open-source tools:

```mermaid
graph TD
    A["Raw Data Sources (Wikipedia, Journals, Forums)"] --> B["Data Cleaning & Formatting (JSONL/ShareGPT)"]
    B --> C["Supervised Fine-Tuning (SFT) using Unsloth/Axolotl"]
    C --> D["Base Model (Llama-3-8B / Mistral-7B)"]
    D --> E["LoRA / QLoRA Adapter Weights"]
    E --> F["Merge Weights & Quantize to GGUF (4-bit/8-bit)"]
    F --> G["Deploy to Xoras Local Inference Engine"]
```

### The Fine-Tuning Stack
1. **Unsloth (Llama / Mistral Fine-Tuning):** Highly optimized library that speeds up training by 2-5x and reduces VRAM usage by 80%, allowing fine-tuning on a single local GPU.
2. **Format:** Standardize the training data into conversational templates:
   ```json
   {"instruction": "Expose logic flaws in the system", "input": "...", "output": "..."}
   ```
3. **Quantization:** Convert the merged FP16 model to GGUF format (specifically `Q4_K_M` or `Q8_0`) using the `llama.cpp` quantization tools to ensure it runs efficiently on standard consumer Mac hardware.

---

## 3. Implementation Roadmap

```mermaid
gantt
    title Xoras Custom Model Integration
    dateFormat  YYYY-MM-DD
    section Phase 1: Integration
    Implement Ollama API Client      :active, 2026-06-19, 3d
    Design Model Selection Settings UI: 2026-06-22, 4d
    section Phase 2: Self-Containment
    Compile llama.cpp Sidecars       : 2026-06-26, 5d
    Implement Model Downloader       : 2026-06-31, 4d
    section Phase 3: Fine-Tuning
    Establish Training Pipeline      : 2026-07-05, 7d
    Train Xoras-v1-8B Model          : 2026-07-12, 5d
```

---

## The Good, The Bad, & What Still Needs Work

### The Good
* **Clean Compilation:** The backend compiles flawlessly with optimized performance.
* **Lightweight Monitoring:** The background metric thread uses a single, long-lived `System` instance to prevent heavy overhead and calculate CPU usage accurately.
* **Functional SQLite Logging:** System snapshots and detected anomalies are successfully persisted in `system_metrics` and `anomalies` tables.
* **Tauri 2.0 Ready:** Code relies strictly on Tauri 2.0 APIs (`listen_any`, `Emitter`, and `State`).

### The Bad
* **Synchronous Disks Check:** Although optimized, `Disks::new_with_refreshed_list()` is called on every tick (2.5s). On systems with slow external drives, this could block the thread momentarily.
* **Broad Database Locking:** SQLite connection uses a basic `Mutex<Connection>`. While fine for low-frequency writes, high-volume logging might cause write contention.

### What Still Needs Work
1. **Disk Collection Optimization:** Cache the disk list and only refresh it every 30 seconds rather than every 2.5 seconds.
2. **Frontend UI Hooks:** Connect the frontend React components to listen to `anomaly_detected` and render real-time warnings.
3. **Model Configuration Backend:** Implement the database tables and command handlers to let the user select and switch between external APIs and local models.
