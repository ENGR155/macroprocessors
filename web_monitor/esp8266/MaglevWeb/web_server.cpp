#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include "dashboard.h"

namespace {
constexpr uint32_t baud = 125000;
constexpr uint32_t replyTimeoutMs = 180;
constexpr char ssid[] = "MicroPEs-Maglev";
constexpr char password[] = "MicroPEs155";

ESP8266WebServer server(80);
uint32_t nextRequestId;
char uartLine[768];

void sendJson(int status, const char *body) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(status, "application/json", String(body));
}

// Each status request gets its own ID so late replies are discarded.
void readStatus() {
    char prefix[20];
    const size_t prefixLength = snprintf(prefix, sizeof(prefix), "@M1 %lu ",
                                         static_cast<unsigned long>(++nextRequestId));
    Serial.print(prefix);
    Serial.print("GET\n");

    const uint32_t started = millis();
    size_t length = 0;
    while (static_cast<uint32_t>(millis() - started) < replyTimeoutMs) {
        while (Serial.available() && static_cast<uint32_t>(millis() - started) < replyTimeoutMs) {
            const char byte = static_cast<char>(Serial.read());
            if (byte == '@') {
                length = 0;
            } else if (length == 0) {
                continue;
            }
            if (byte == '\n') {
                uartLine[length] = '\0';
                if (length > prefixLength + 1 &&
                    memcmp(uartLine, prefix, prefixLength) == 0 &&
                    uartLine[prefixLength] == '{' && uartLine[length - 1] == '}') {
                    sendJson(200, uartLine + prefixLength);
                    return;
                }
                length = 0;
            } else if (length < sizeof(uartLine) - 1 && byte >= 32 && byte <= 126) {
                uartLine[length++] = byte;
            } else {
                length = 0;
            }
        }
        delay(1);
    }
    sendJson(504, R"({"error":"STM32 UART response timed out"})");
}

}  // namespace

void setup() {
    Serial.setRxBufferSize(sizeof(uartLine));
    Serial.begin(baud, SERIAL_8N1);
    Serial.setDebugOutput(false);
    nextRequestId = micros();

    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid, password);

    server.on("/", HTTP_GET, [] {
        server.sendHeader("Cache-Control", "no-store");
        server.send_P(200, PSTR("text/html; charset=utf-8"), maglev_dashboard,
                      sizeof(maglev_dashboard) - 1);
    });
    server.on("/api/status", HTTP_GET, readStatus);
    server.on("/api/pid", HTTP_POST, [] {
        sendJson(403, R"({"error":"FPGA gains are fixed in RTL"})");
    });
    server.onNotFound([] { sendJson(404, R"({"error":"Unknown route"})"); });
    server.begin();
}

void loop() {
    server.handleClient();
}
