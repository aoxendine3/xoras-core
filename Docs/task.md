# Xoras Desktop Rebuild — Task List

## Backend (Rust)
- [x] Add `sysinfo` crate to Cargo.toml
- [x] Add `system_info` Tauri command (disk, RAM, CPU)
- [x] Add `speak` Tauri command (macOS say)
- [x] Add `run_shell` Tauri command (shell exec)
- [x] Add `read_file` / `write_file` Tauri commands
- [x] Add `get_dojo_errors` Tauri command (reads global_catalyst.db)
- [x] Register all new commands in lib.rs
- [x] Cross-platform path resolution via app_data_dir()

## Frontend — Design System
- [x] Delete old index.css, write new dark premium design-system.css
- [x] Define all CSS tokens (colors, spacing, typography, glassmorphism)

## Frontend — App Shell
- [x] Rebuild App.jsx (multi-panel layout with nav)
- [x] Rebuild AppContext with new state shape

## Frontend — Panels
- [x] Dashboard.jsx (live metrics, dojo feed, quick actions)
- [x] ChatPanel.jsx (voice input, voice output, streaming, markdown)
- [x] SystemPanel.jsx (model manager, process monitor)
- [x] FileExplorer.jsx (workspace file tree, preview)
- [x] TerminalPanel.jsx (embedded shell)
- [x] DojoPanel.jsx (Omni-Dojo live view)
- [x] SettingsPanel.jsx (profile, API keys, themes)
- [x] Sidebar.jsx (rebuilt navigation)

## Integration
- [x] Wire voice input (Web Speech API)
- [x] Wire voice output (Tauri speak command)
- [x] Wire system metrics to Dashboard
- [x] Wire Dojo DB to DojoPanel
- [x] Wire terminal to TerminalPanel
- [x] Remove Tailwind — vanilla CSS only
- [x] Remove stale components

## Verification
- [/] Rust cargo build — deps compiling
- [/] Frontend vite build — running
- [ ] `npm run tauri dev` — full app launch
- [ ] All panels render and function
- [ ] Chat sends/receives from Ollama
- [ ] Voice round-trip works

## Shared Memory (SHM) IPC Integration
- [x] Create `Source/xoras_shm.h` containing struct layouts
- [x] Create `Source/xoras_hft_shm_engine.cpp` with mapping and BNN
- [x] Update `Source/xoras_arbitrage_engine.py` to support `XORAS_USE_SHM` toggle & fallback
- [x] Create `Source/build_hft_shm.sh` helper compilation script
- [x] Write `Source/benchmark_shm_vs_pipe.py` for latency comparison
- [x] Verify execution and latency speedup
