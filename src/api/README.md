# API Server (cpp-httplib)

This module exposes HTTP APIs for the orchestration engine using [cpp-httplib](https://github.com/yhirose/cpp-httplib).

## Implemented Endpoints
- `POST /task` — Submit a new synthetic task (`priority`, `timeoutMs`, `runtimeMs`)
- `GET /metrics` — Current metrics snapshot
- `GET /health` — Health check and scheduler pause status
- `GET /queue` — Current queue depth
- `GET /workers` — Worker pool aggregate status
- `POST /control/scale_up` — Increase desired worker count
- `POST /control/scale_down` — Decrease desired worker count
- `POST /control/pause` — Pause scheduler dequeue loop
- `POST /control/resume` — Resume scheduler dequeue loop
- `POST /control/inject` — Inject synthetic task burst (`count`)

## Integration
- API server implementation: `src/api/api_server.cpp` (Mongoose HTTP server)
- Runtime wiring in `main.cpp`:
  - `api_server_set_context(&queue, &pool, &metrics)`
  - `api_server_start(8080)` and `api_server_stop()`
