#include "websocket_handler.h"
#include "pwm_output.h"
#include <ArduinoJson.h>

static AsyncWebSocket ws_instance("/ws");

// Set all channels to safe values: throttle off, sticks centred.
static void apply_safe_defaults() {
    pwm_set(0, 1500); // Roll
    pwm_set(1, 1500); // Pitch
    pwm_set(2, 1000); // Throttle — motors off
    pwm_set(3, 1500); // Yaw
}

// Parse a JSON command and drive the PWM outputs.
// Expected: { "throttle": 1350, "yaw": 1500, "pitch": 1480, "roll": 1520 }
static void handle_message(const char* data, size_t len) {
    if (len > 256) {
        apply_safe_defaults();
        return;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, data, len);
    if (err) {
        apply_safe_defaults();
        return;
    }

    // Missing fields fall back to safe defaults via the | operator.
    pwm_set(0, doc["roll"]     | 1500);
    pwm_set(1, doc["pitch"]    | 1500);
    pwm_set(2, doc["throttle"] | 1000);
    pwm_set(3, doc["yaw"]      | 1500);
}

static void on_ws_event(
    AsyncWebSocket*       server,
    AsyncWebSocketClient* client,
    AwsEventType          type,
    void*                 arg,
    uint8_t*              data,
    size_t                len)
{
    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("[WS] Client #%u connected\n", client->id());
            break;

        case WS_EVT_DISCONNECT:
            Serial.printf("[WS] Client #%u disconnected\n", client->id());
            apply_safe_defaults();
            break;

        case WS_EVT_ERROR:
            Serial.printf("[WS] Client #%u error\n", client->id());
            apply_safe_defaults();
            break;

        case WS_EVT_DATA: {
            AwsFrameInfo* info = (AwsFrameInfo*)arg;
            // Only process complete, single-frame text messages.
            // Joystick JSON is always ~60 bytes so it always arrives in one frame.
            if (info->final && info->index == 0 && info->len == len
                && info->opcode == WS_TEXT) {
                char buf[257];
                size_t n = (len < 256) ? len : 256;
                memcpy(buf, data, n);
                buf[n] = '\0';
                handle_message(buf, n);
            }
            break;
        }

        default:
            break;
    }
}

void ws_init(AsyncWebServer* server) {
    ws_instance.onEvent(on_ws_event);
    server->addHandler(&ws_instance);
}

void ws_cleanup() {
    ws_instance.cleanupClients();
}
