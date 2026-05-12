#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include "pwm_output.h"
#include "websocket_handler.h"
#include "web_ui.h"

#define AP_SSID     "HummingBird"
#define AP_PASSWORD "hummingbird"

static AsyncWebServer server(80);

void setup() {
    Serial.begin(115200);
    Serial.println("\n[HummingBird] Booting...");

    // Initialise PWM first so Arduino sees valid signals during WiFi startup.
    pwm_init();
    Serial.println("[PWM] Ready (throttle=1000, others=1500)");

    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.printf("[WiFi] AP started — SSID=%s  IP=%s\n",
                  AP_SSID, WiFi.softAPIP().toString().c_str());

    server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send_P(200, "text/html", WEB_UI);
    });
    server.onNotFound([](AsyncWebServerRequest* request) {
        request->send(404, "text/plain", "Not found");
    });

    ws_init(&server);
    server.begin();
    Serial.println("[HTTP] Server started on port 80");
}

void loop() {
    // Release memory from disconnected WebSocket clients.
    // ESPAsyncWebServer does not do this automatically.
    ws_cleanup();
    delay(100);
}
