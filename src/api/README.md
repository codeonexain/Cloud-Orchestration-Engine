# API Server (cpp-httplib)

This module exposes HTTP APIs for the orchestration engine using [cpp-httplib](https://github.com/yhirose/cpp-httplib).

## Endpoints (to implement)
- `POST /task` — Submit a new task
- `GET /metrics` — Get current metrics
- `GET /logs` — Stream or fetch logs
- `GET /health` — Health check
- `GET /queue` — Inspect task queue
- `GET /workers` — Worker status

## Integration
- Add cpp-httplib as a submodule or install via package manager.
- Link with the rest of the engine for task, metrics, and log APIs.
