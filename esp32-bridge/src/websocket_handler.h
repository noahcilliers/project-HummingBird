#pragma once
#include <ESPAsyncWebServer.h>

// Register the /ws WebSocket endpoint on the given server.
void ws_init(AsyncWebServer* server);

// Free disconnected client memory. Call from loop() every ~100 ms.
void ws_cleanup();
