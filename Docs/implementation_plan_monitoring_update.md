# Monitoring & Anomaly Detection – Revised Implementation Plan

## Goal
Create a fully functional monitoring and anomaly detection subsystem that:
- Continuously gathers system metrics.
- Detects simple rule‑based anomalies.
- Persists metrics and anomalies to SQLite.
- Emits Tauri events for the frontend.
- Provides explicit Tauri commands to start/stop monitoring (future extensibility).

## User Review Required
> [!IMPORTANT] 
> The plan introduces new SQLite tables and helper functions. This will modify the existing database schema and may affect migrations. Approve before proceeding.

## Open Questions
- Do you want the monitoring interval to be configurable via a setting (default 5 s)?
- Should the `monitor_start`/`monitor_stop` commands be exposed now, or only after initial testing?
- Any specific naming conventions for the new tables (`system_metrics`, `anomalies`)?

## Proposed Changes
---
### src-tauri/src/db.rs
- **[MODIFY]** `DbState::new` to execute additional `CREATE TABLE` statements for `system_metrics` and `anomalies`.
- **[NEW]** `log_metric(metric: &monitor::MetricSnapshot) -> Result<(), String>` inserts a row into `system_metrics`.
- **[NEW]** `log_anomaly(timestamp_ms: i64, typ: &str, description: &str, payload: &serde_json::Value) -> Result<(), String>` inserts a row into `anomalies`.
- Add necessary `use` imports (`serde_json`, `monitor`).
---
### src-tauri/src/monitor.rs
- **[MODIFY]** At the end of `collect_snapshot`, call `db::log_metric(&snapshot)` and handle errors (emit `monitor_error`).
---
### src-tauri/src/anomaly.rs
- **[MODIFY]** Replace placeholder comment with a real call to `db::log_anomaly` after emitting `anomaly_detected`.
---
### src-tauri/src/lib.rs
- **[MODIFY]** Register new Tauri commands:
  ```rust
  sys::monitor_start,
  sys::monitor_stop,
  ```
- Ensure `setup` only spawns the monitor once; `monitor_start` can be a no‑op if already running.
---
### src-tauri/src/sys.rs
- **[NEW]** Add `#[tauri::command] async fn monitor_start(app: AppHandle) -> Result<(), String>` which spawns the monitor task (if not already running).
- **[NEW]** Add `#[tauri::command] async fn monitor_stop(app: AppHandle) -> Result<(), String>` which signals the monitor task to stop via a shared atomic flag.
---
### Tests
- **[NEW]** `src-tauri/tests/monitor_test.rs` – verify `log_metric` writes correctly and `monitor::start` emits events.
- **[NEW]** `src-tauri/tests/anomaly_test.rs` – feed synthetic snapshots and assert `anomaly_detected` is emitted.

## Verification Plan
- Run `cargo test` to ensure all new tests pass.
- Start the app with `npm run dev` (or `cargo tauri dev`) and manually trigger `monitor_start` from the console, observing console logs for `monitor_update` and `anomaly_detected`.
- Inspect the SQLite file (`xoras.db`) to confirm rows appear in `system_metrics` and `anomalies`.

**Next Steps**
1. Await your approval or clarification on the open questions.
2. Upon approval, implement the changes outlined above.

---
*Please confirm to proceed or adjust the plan as needed.*
