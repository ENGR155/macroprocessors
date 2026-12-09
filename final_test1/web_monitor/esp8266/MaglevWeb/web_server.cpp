#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include "dashboard.h"
#include "json_reply.h"

namespace {
constexpr uint32_t baud = 125000;
constexpr uint32_t replyTimeoutMs = 360;
constexpr unsigned minTarget = 167;
constexpr unsigned maxTarget = 1166;
constexpr char ssid[] = "MicroPEs-FinalTest1";
constexpr char password[] = "MicroPEs155";
constexpr char commandHeader[] = "X-Maglev-Command";

ESP8266WebServer server(80);
uint32_t nextRequestId;
char uartLine[768];
bool accessPointReady = false;
uint32_t lastAccessPointAttempt = 0;

void sendJson(int status, const char *body) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(status, "application/json", String(body));
}

// Match each UART reply to its HTTP request, including delayed FPGA acknowledgments.
void exchange(const char *command) {
    char prefix[20];
    const uint32_t requestId = ++nextRequestId;
    const int prefixResult = snprintf(prefix, sizeof(prefix), "@M1 %lu ",
                                      static_cast<unsigned long>(requestId));
    if (prefixResult <= 0 || static_cast<size_t>(prefixResult) >= sizeof(prefix)) {
        sendJson(500, R"({"error":"Unable to format UART request"})");
        return;
    }
    const size_t prefixLength = static_cast<size_t>(prefixResult);
    Serial.print(prefix);
    Serial.print(command);
    Serial.write('\n');

    const uint32_t started = millis();
    size_t length = 0;
    bool inString = false;
    bool escaped = false;
    bool pendingCr = false;
    uint32_t rxBytes = 0;
    uint32_t invalidBytes = 0;
    uint32_t rejectedFrames = 0;
    uint32_t mismatchedReplies = 0;
    uint32_t overflowFrames = 0;
    char preview[65] = {};
    size_t previewLength = 0;
    constexpr char hex[] = "0123456789ABCDEF";
    const auto resetFrame = [&] {
        length = 0;
        inString = false;
        escaped = false;
        pendingCr = false;
    };

    while (static_cast<uint32_t>(millis() - started) < replyTimeoutMs) {
        while (Serial.available() && static_cast<uint32_t>(millis() - started) < replyTimeoutMs) {
            const int incoming = Serial.read();
            if (incoming < 0) {
                break;
            }
            const uint8_t byte = static_cast<uint8_t>(incoming);
            ++rxBytes;
            if (previewLength + 2 < sizeof(preview)) {
                preview[previewLength++] = hex[byte >> 4];
                preview[previewLength++] = hex[byte & 0x0f];
            }

            // Accept CRLF, but do not silently remove CR from a damaged header/body.
            if (pendingCr && byte != '\n') {
                ++invalidBytes;
                ++rejectedFrames;
                resetFrame();
            }
            if (byte == '\r') {
                pendingCr = length != 0;
                continue;
            }
            // A new header can replace a partial frame; '@' inside JSON is data.
            if (byte == '@' && !inString) {
                if (length != 0) {
                    ++rejectedFrames;
                }
                resetFrame();
            } else if (length == 0) {
                if (byte != '\n' && (byte < 32 || byte > 126)) {
                    ++invalidBytes;
                }
                continue;
            }
            if (byte == '\n') {
                uartLine[length] = '\0';
                if (!inString && length > prefixLength + 1 &&
                    memcmp(uartLine, prefix, prefixLength) == 0 &&
                    maglev::JsonReply::validObject(uartLine + prefixLength, length - prefixLength)) {
                    sendJson(200, uartLine + prefixLength);
                    return;
                }

                size_t body = 4;
                if (length > 4 && memcmp(uartLine, "@M1 ", 4) == 0) {
                    while (body < length && uartLine[body] >= '0' && uartLine[body] <= '9') {
                        ++body;
                    }
                }
                if (!inString && body > 4 && body + 1 < length &&
                    uartLine[body] == ' ' &&
                    maglev::JsonReply::validObject(uartLine + body + 1, length - body - 1) &&
                    (length < prefixLength || memcmp(uartLine, prefix, prefixLength) != 0)) {
                    ++mismatchedReplies;
                } else {
                    ++rejectedFrames;
                }
                resetFrame();
                continue;
            }
            if (byte < 32 || byte > 126) {
                ++invalidBytes;
                ++rejectedFrames;
                resetFrame();
                continue;
            }
            if (length == sizeof(uartLine) - 1) {
                ++overflowFrames;
                ++rejectedFrames;
                resetFrame();
                continue;
            }
            uartLine[length++] = static_cast<char>(byte);
            if (inString && escaped) {
                escaped = false;
            } else if (inString && byte == '\\') {
                escaped = true;
            } else if (byte == '"') {
                inString = !inString;
            }
        }
        delay(1);
    }
    preview[previewLength] = '\0';
    char error[448];
    snprintf(error, sizeof(error),
             "{\"error\":\"STM32 UART response timed out\",\"request_id\":%lu,"
             "\"rx_bytes\":%lu,\"invalid_bytes\":%lu,\"rejected_frames\":%lu,"
             "\"mismatched_replies\":%lu,\"overflow_frames\":%lu,\"partial_bytes\":%u,"
             "\"rx_preview_hex\":\"%s\"}",
             static_cast<unsigned long>(requestId), static_cast<unsigned long>(rxBytes),
             static_cast<unsigned long>(invalidBytes), static_cast<unsigned long>(rejectedFrames),
             static_cast<unsigned long>(mismatchedReplies), static_cast<unsigned long>(overflowFrames),
             static_cast<unsigned>(length), preview);
    sendJson(504, error);
}

void setTarget() {
    if (server.header(commandHeader) != "1") {
        sendJson(403, R"({"error":"Open the dashboard to request a target"})");
        return;
    }

    if (!server.hasArg("target")) {
        sendJson(400, R"({"error":"Send target as an application/x-www-form-urlencoded field"})");
        return;
    }
    const String input = server.arg("target");
    unsigned target = 0;
    if (input.length() >= 1 && input.length() <= 4) {
        for (unsigned i = 0; i < input.length(); ++i) {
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
    accessPointReady = WiFi.softAP(ssid, password);
    lastAccessPointAttempt = millis();

    server.collectHeaders(commandHeader);
    server.on("/", HTTP_GET, [] {
        server.sendHeader("Cache-Control", "no-store");
        server.send_P(200, PSTR("text/html; charset=utf-8"), maglev_dashboard,
                      strlen_P(maglev_dashboard));
    });
    // ESP-only health check: available even with no STM32 connected.
    server.on("/api/health", HTTP_GET, [] {
        char body[192];
        const String ip = WiFi.softAPIP().toString();
        snprintf(body, sizeof(body),
                 "{\"ok\":true,\"uptime_ms\":%lu,\"uart_baud\":%lu,\"ip\":\"%s\"}",
                 static_cast<unsigned long>(millis()), static_cast<unsigned long>(baud), ip.c_str());
        sendJson(200, body);
    });
    server.on("/api/status", HTTP_GET, [] { exchange("GET"); });
    server.on("/api/target", HTTP_POST, setTarget);
    server.onNotFound([] { sendJson(404, R"({"error":"Unknown route"})"); });
    if (accessPointReady) server.begin();
}

void loop() {
    if (!accessPointReady) {
        // Retry AP creation without printing debug text onto the STM32 UART.
        if (static_cast<uint32_t>(millis() - lastAccessPointAttempt) >= 5000u) {
            lastAccessPointAttempt = millis();
            accessPointReady = WiFi.softAP(ssid, password);
            if (accessPointReady) server.begin();
        }
        delay(1);
        return;
    }
    server.handleClient();
}
