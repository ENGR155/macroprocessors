#include <Arduino.h>
#include <HardwareSerial.h>
#include <WebServer.h>
#include <WiFi.h>
#include "dashboard.h"
#include "json_reply.h"

// Defaults for the pictured classic ESP32 DevKit-style board, with D16/D17 exposed.
// Other module variants require their own verified pinout (WROVER reserves 16/17).
#if !defined(CONFIG_IDF_TARGET_ESP32)
#error "Select ESP32 Dev Module; verify UART pins before porting to another ESP32 SoC."
#endif

namespace {
constexpr int stm32RxPin = 16;
constexpr int stm32TxPin = 17;
// Keep UART1 independent of UART0, used by the onboard USB-to-UART bridge.
HardwareSerial stm32(1);
constexpr uint32_t baud = 500000; // Must match STM32 MAGLEV_UART_BAUD.
constexpr uint32_t replyTimeoutMs = 360;
constexpr unsigned minTarget = 167;
constexpr unsigned maxTarget = 1166;
constexpr char ssid[] = "MicroPEs-FinalTest1";
constexpr char password[] = "MicroPEs155";
constexpr char commandHeader[] = "X-Maglev-Command";

WebServer server(80);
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
    stm32.print(prefix);
    stm32.print(command);
    stm32.write('\n');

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
        while (stm32.available() && static_cast<uint32_t>(millis() - started) < replyTimeoutMs) {
            const int incoming = stm32.read();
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

bool parseGain(const String &input, unsigned &value) {
    if (input.length() == 0 || input.length() > 5) return false;
    value = 0;
    for (unsigned i = 0; i < input.length(); ++i) {
        if (input[i] < '0' || input[i] > '9') return false;
        value = value * 10u + static_cast<unsigned>(input[i] - '0');
    }
    return value <= 32767u;
}

void setPid() {
    if (server.header(commandHeader) != "1") {
        sendJson(403, R"({"error":"Open the dashboard to update PID gains"})");
        return;
    }
    unsigned kp, ki, kd;
    if (!server.hasArg("kp") || !server.hasArg("ki") || !server.hasArg("kd") ||
        !parseGain(server.arg("kp"), kp) || !parseGain(server.arg("ki"), ki) ||
        !parseGain(server.arg("kd"), kd)) {
        sendJson(400, R"({"error":"Send kp, ki and kd as integers from 0 to 32767"})");
        return;
    }
    char command[32];
    snprintf(command, sizeof(command), "PID %u %u %u", kp, ki, kd);
    exchange(command);
}

}  // namespace

void setup() {
    Serial.begin(115200); // USB diagnostics only; never connected to the STM32.
    Serial.setDebugOutput(false);
    stm32.setRxBufferSize(sizeof(uartLine));
    stm32.begin(baud, SERIAL_8N1, stm32RxPin, stm32TxPin);
    Serial.printf("\nMaglev ESP32: %s; ESP-IDF %s\n", ESP.getChipModel(), ESP.getSdkVersion());
    Serial.printf("STM32 UART1: %lu baud 8N1, RX GPIO%d, TX GPIO%d\n",
                  static_cast<unsigned long>(baud), stm32RxPin, stm32TxPin);
    nextRequestId = micros();

    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);
    accessPointReady = WiFi.softAP(ssid, password);
    lastAccessPointAttempt = millis();

    const char *headerKeys[] = {commandHeader};
    server.collectHeaders(headerKeys, 1);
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
    server.on("/api/pid", HTTP_POST, setPid);
    server.onNotFound([] { sendJson(404, R"({"error":"Unknown route"})"); });
    if (accessPointReady) {
        server.begin();
        Serial.print("Dashboard: http://");
        Serial.println(WiFi.softAPIP());
    } else {
        Serial.println("Wi-Fi AP start failed; retrying every 5 seconds.");
    }
}

void loop() {
    if (!accessPointReady) {
        // Retry AP creation without printing debug text onto the STM32 UART.
        if (static_cast<uint32_t>(millis() - lastAccessPointAttempt) >= 5000u) {
            lastAccessPointAttempt = millis();
            accessPointReady = WiFi.softAP(ssid, password);
            if (accessPointReady) {
                server.begin();
                Serial.print("Dashboard: http://");
                Serial.println(WiFi.softAPIP());
            } else {
                Serial.println("Wi-Fi AP start failed; retrying every 5 seconds.");
            }
        }
        delay(1);
        return;
    }
    server.handleClient();
}
