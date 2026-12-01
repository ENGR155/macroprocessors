#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include "dashboard.h"

namespace {
constexpr uint32_t baud = 125000;
constexpr uint32_t replyTimeoutMs = 180;
constexpr unsigned minTarget = 240;
constexpr unsigned maxTarget = 325;
constexpr char ssid[] = "MicroPEs-FinalTest1";
constexpr char password[] = "MicroPEs155";
constexpr char commandHeader[] = "X-Maglev-Command";

ESP8266WebServer server(80);
uint32_t nextRequestId;
char uartLine[768];

void sendJson(int status, const char *body) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(status, "application/json", String(body));
}

// Match each UART reply to its HTTP request, including delayed FPGA acknowledgments.
void exchange(const char *command) {
    char prefix[20];
    const size_t prefixLength = snprintf(prefix, sizeof(prefix), "@M1 %lu ",
                                         static_cast<unsigned long>(++nextRequestId));
    Serial.print(prefix);
    Serial.print(command);
    Serial.write('\n');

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

void setTarget() {
    if (server.header(commandHeader) != "1") {
        sendJson(403, R"({"error":"Open the dashboard to request a target"})");
        return;
    }

    const String input = server.arg("target");
    unsigned target = 0;
    if (input.length() == 3) {
        for (unsigned i = 0; i < 3; ++i) {
            if (input[i] < '0' || input[i] > '9') {
                target = 0;
                break;
            }
            target = target * 10u + static_cast<unsigned>(input[i] - '0');
        }
    }
    if (target < minTarget || target > maxTarget) {
        char error[64];
        snprintf(error, sizeof(error), "{\"error\":\"Enter an integer target from %u to %u\"}",
                 minTarget, maxTarget);
        sendJson(400, error);
        return;
    }

    char command[12];
    snprintf(command, sizeof(command), "SET %u", target);
    exchange(command);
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

    server.collectHeaders(commandHeader);
    server.on("/", HTTP_GET, [] {
        server.sendHeader("Cache-Control", "no-store");
        server.send_P(200, PSTR("text/html; charset=utf-8"), maglev_dashboard,
                      sizeof(maglev_dashboard) - 1);
    });
    server.on("/api/status", HTTP_GET, [] { exchange("GET"); });
    server.on("/api/target", HTTP_POST, setTarget);
    server.onNotFound([] { sendJson(404, R"({"error":"Unknown route"})"); });
    server.begin();
}

void loop() {
    server.handleClient();
}
