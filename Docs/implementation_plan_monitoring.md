# Monitoring & Anomaly Detection – Implementation Plan

## Goal
Create a robust, enterprise‑grade subsystem that continuously collects system metrics, detects anomalous behavior, and emits Tauri events for the frontend. It must respect the cautious remediation policy (no automatic termination without user approval) and include thorough logging.

## Scope
- Backend Rust modules (`monitor.rs`, `anomaly.rs`).
- Integration with Tauri 2.0 event system.
- SQLite logging of metrics and anomalies.
- Unit tests for both modules.
- No UI changes in this phase (frontend integration will be added later).

## Steps
1. **Add dependencies** in `Cargo.toml`:
   - `sysinfo = "0.33"`
   - `serde = { version = "1.0", features = ["derive"] }`
   - `tauri = { version = "2.0", features = ["api-all"] }`
   - `tokio = { version = "1", features = ["full"] }`
2. **Create `src-tauri/src/monitor.rs`**:
   - Initialize a `sysinfo::System` with all components.
   - Spawn a Tokio task that runs every configurable interval (default 5 seconds).
   - Collect CPU, memory, disk, and process info.
   - Serialize the metrics to JSON and emit via `app_handle.emit_all("monitor_update", payload)`.
   - Log each sample to SQLite (`system_metrics` table).
3. **Create `src-tauri/src/anomaly.rs`**:
   - Define a `MetricSnapshot` struct matching the monitor payload.
   - Implement simple rule‑based checks (e.g., CPU > 90% for >3 consecutive samples, memory usage > 80%, process count spikes).
   - When a rule triggers, emit `anomaly_detected` event with details.
   - Log anomalies to SQLite (`anomalies` table).
   - Ensure each detection runs after the monitor sample is stored, using a channel or shared state.
4. **Expose commands in `src-tauri/src/lib.rs`**:
   - `monitor_start` – starts the monitoring task.
   - `monitor_stop` – stops the task gracefully.
   - Register event listeners for `monitor_update` and `anomaly_detected`.
5. **SQLite schema updates** (`src-tauri/src/db.rs`):
   - Add tables `system_metrics` (timestamp, cpu, mem, disk, processes_json) and `anomalies` (timestamp, type, description, payload_json).
   - Provide helper functions `log_metric` and `log_anomaly`.
6. **Write unit tests** (`src-tauri/tests/monitor_test.rs`):
   - Verify that `monitor.rs` collects data and emits events.
   - Test anomaly rules with synthetic data.
7. **Documentation**:
   - Add Rust doc comments for public functions.
   - Update README with usage instructions and configuration options.

## Safety & Quality Guarantees
- No automatic termination; this phase only detects and reports anomalies.
- All database writes are performed inside a transaction to avoid partial state.
- Errors are propagated to the frontend via Tauri events (`monitor_error`).
- Code coverage target ≥ 80 % for new modules.

## Verification
- Run `cargo test` and ensure all new tests pass.
- Manually start the monitor (`tauri dev` then call `monitor_start`) and observe console logs for metric emission.
- Inject a high‑CPU load (e.g., `yes > /dev/null &`) and confirm an `anomaly_detected` event is emitted.

---
*Please review this plan and confirm to proceed, or specify any changes.*
