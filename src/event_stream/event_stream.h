#pragma once
#include "../../include/event.h"

#ifdef __cplusplus
extern "C" {
#endif

// Start the WebSocket event stream server on the given port (e.g., 9001)
void event_stream_start(int port);
// Stop the WebSocket event stream server
void event_stream_stop();
// Broadcast an event to all connected clients
void event_stream_broadcast(const event_t* ev);

#ifdef __cplusplus
}
#endif
