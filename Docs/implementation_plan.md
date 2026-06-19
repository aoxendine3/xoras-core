# Secure Immune Core Logic – Implementation Plan

## Goal Description
Create a self‑healing, immune‑system‑inspired core for the Xoras application that continuously monitors system health, detects anomalies, visualises threats, and automatically remediates issues. The system must integrate tightly with the Tauri 2.0 frontend, use Rust for low‑level telemetry, and provide a premium UI with modern glassmorphic visualisations.

## User Review Required
> [!IMPORTANT]
> **Performance & Security** – The core will run privileged system calls (e.g., `sysinfo`, process inspection). Ensure the Tauri security policy isolates these calls and that any remediation actions are sandboxed or require explicit user consent where appropriate.
>
> > **Breaking Change** – Existing UI components (Dashboard, SystemPanel) will be refactored to consume new event streams. This may require updating component props and state management.

## Open Questions
- **Remediation Policy**: Remediation actions will only terminate processes that have been positively identified as malicious or causing conflicts, and will require explicit user approval unless verified safe.
- **Visualization Theme**: Do you prefer a dark‑mode glassmorphism layout with particle‑based threat heatmaps, or a more minimal chart‑focused view?
- **Persistence**: Should threat logs be persisted locally (SQLite) or sent to a remote analytics endpoint?

## Proposed Changes
---
### Backend (Rust – src‑tauri)
- **[NEW] src-tauri/src/monitor.rs** – Implements periodic collection of CPU, memory, I/O, and process stats using the `sysinfo` crate. Exposes async functions that emit Tauri events via `AppHandle::emit_all`.
- **[MODIFY] src-tauri/src/lib.rs** – Register new commands `monitor_start`, `monitor_stop` and forward events to the frontend.
- **[NEW] src-tauri/src/anomaly.rs** – Simple rule‑based anomaly detector (thresholds, deviation detection) that triggers `anomaly_detected` events.
- **[NEW] src-tauri/src/remediation.rs** – API for safe remediation actions (restart process, clear temp files). Calls are wrapped in a permission check.
- **[MODIFY] Cargo.toml** – Add dependencies: `sysinfo = "0.33"`, `serde = { version = "1.0", features = ["derive"] }`, `tauri = { version = "2.0", features = ["api-all"] }`.
---
### Frontend (React – src/components)
- **[NEW] src/components/ImmuneCorePanel.jsx** – Sub‑panel showing real‑time health metrics, threat heatmap, and remediation controls.
- **[MODIFY] src/components/Dashboard.jsx** – Integrate `ImmuneCorePanel` and subscribe to `tauri://event` channels (`monitor_update`, `anomaly_detected`).
- **[NEW] src/components/ThreatCanvas.jsx** – Canvas‑based particle system visualising active threats; uses `react-three-fiber` + `three.js` for performant rendering.
- **[MODIFY] src/lib/api.js** – Add wrappers for new Tauri commands (`monitor_start`, `monitor_stop`, `remediation_action`).
---
### UI/Design
- Introduce a global CSS token set for glass‑morphism (backdrop‑filter, subtle gradients).
- Use Google Font **Inter** for premium typography.
- Add micro‑animations for threat particles (pulsing, fade‑in/out).
---
### Persistence & Logging
- **[NEW] src-tauri/src/db.rs** – Extend existing SQLite layer with tables: `system_metrics`, `anomalies`, `remediation_actions`.
- Expose `log_metric`, `log_anomaly`, `log_remediation` commands.
---
### Testing & Verification
- Unit tests for `monitor.rs` and `anomaly.rs` using `cargo test`.
- End‑to‑end UI tests with Jest + React Testing Library to verify event handling.
- Manual verification: run the app, trigger a synthetic anomaly (e.g., CPU spike), ensure UI updates and optional auto‑remediation.

## Verification Plan
### Automated Tests
- `cargo test --manifest-path src-tauri/Cargo.toml`
- `npm run test` (covers React components and API wrappers).

### Manual Verification
- Launch the app (`npm run dev`).
- Open the Immune Core panel, observe live metrics.
- Simulate high CPU usage (e.g., `yes > /dev/null &`) and verify anomaly detection.
- Test a remediation action (restart a dummy process) and confirm UI reflects the change.

---
*This plan is ready for your review. Approve to proceed with implementation, or provide clarification on the open questions.*
