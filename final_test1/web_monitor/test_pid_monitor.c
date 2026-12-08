#define MAGLEV_MONITOR_TEST
#include "../mcu/src/main.c"
#include <stdlib.h>

static unsigned assertions;
#define CHECK(x) do { ++assertions; if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static maglev_monitor_t m;
static uint8_t frame[PID_FRAME_BYTES];
static const char *request(const char *line, uint32_t now) {
    m.tx_size = 0;
    while (*line) maglev_monitor_feed(&m, *line++, now);
    return m.tx_size ? m.reply : "";
}
static void reply(uint16_t id, uint16_t kp, uint16_t ki, uint16_t kd, bool busy, uint32_t now) {
    memset(frame, 0, sizeof(frame));
    frame[0] = 128; put_u16(frame + 1, 286); put_u16(frame + 3, 0x4d50);
    put_u16(frame + 5, id); put_u16(frame + 7, kp); put_u16(frame + 9, ki);
    put_u16(frame + 11, kd); frame[13] = busy;
    uint16_t check = 0;
    for (unsigned i = 0; i < 14; i += 2) check ^= wire_u16(frame + i);
    put_u16(frame + 14, check);
    CHECK(record_pid_reading(&m, frame, now));
}
void maglev_tests_pass(void) {}
int main(void) {
    const uint8_t normal[] = {128, 1, 30};
    record_fpga_reading(&m, normal, 1000);
    CHECK(strstr(request("@M1 1 PID 1800 1000 15000\n", 1000), "pid_unavailable"));
    reply(0, 1800, 1000, 15000, false, 1000);
    CHECK(strstr(request("@M1 2 GET\n", 1000), "\"pid_supported\":true"));
    CHECK(strstr(m.reply, "\"kp\":1800"));
    const char *bad[] = {"-1 0 0", "32768 0 0", "1.5 0 0", "1 2", "1 2 3 extra",
                         "1 2 3 ", "42949672960 0 0", "0 0 32768"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        char line[100]; snprintf(line, sizeof(line), "@M1 3 PID %s\n", bad[i]);
        CHECK(strstr(request(line, 1001), "bad_pid"));
        CHECK(!m.pid_pending);
    }
    CHECK(!*request("@M1 4 PID 0 32767 15001\n", 1002));
    CHECK(m.pid_pending && m.pid_command_id == 1);
    m.wire_target = 287;
    prepare_pid_frame(&m, frame);
    CHECK(wire_u16(frame + 1) == 287 && frame[0] == 0);
    CHECK(wire_u16(frame + 3) == 0x5047 && wire_u16(frame + 5) == 1);
    CHECK(wire_u16(frame + 7) == 0 && wire_u16(frame + 9) == 32767);
    CHECK(wire_u16(frame + 11) == 15001 && wire_u16(frame + 13) == 0xfffe);
    uint16_t check = 287;
    for (unsigned i = 3; i < 15; i += 2) check ^= wire_u16(frame + i);
    CHECK(check == wire_u16(frame + 15));
    CHECK(wire_u16(frame + 17) == 0xc35b && m.pid_sent);
    CHECK(!*request("@M1 5 GET\n", 1003)); // No overwrite while waiting for FPGA.
    prepare_pid_frame(&m, frame);
    CHECK(wire_u16(frame + 3) == 0x5051); // Follow writes with readback queries.
    reply(1, 0, 32767, 15000, false, 1010); // Matching ID alone is insufficient.
    service_pid_reply(&m, 1010); CHECK(m.pid_pending && !m.tx_size);
    reply(1, 0, 32767, 15001, true, 1015);
    service_pid_reply(&m, 1015); CHECK(m.pid_pending && !m.tx_size);
    reply(1, 0, 32767, 15001, false, 1020);
    service_pid_reply(&m, 1020);
    CHECK(!m.pid_pending && strstr(m.reply, "pid_applied"));
    CHECK(strstr(m.reply, "@M1 4 ") && strstr(m.reply, "\"pid_confirmed\":true"));
    frame[8] ^= 1;
    CHECK(!record_pid_reading(&m, frame, 1021)); CHECK(m.pid_kp == 0);
    CHECK(!*request("@M1 6 PID 10 20 30\n", 1022));
    service_pid_reply(&m, 1222);
    CHECK(!m.pid_pending && strstr(m.reply, "pid_unconfirmed"));
    CHECK(strstr(request("@M1 7 PID 0 0 0\n", 3000), "pid_unavailable"));
    reply(65535, 32767, 32767, 32767, false, 3000);
    CHECK(!*request("@M1 8 PID 0 0 0\n", 3001)); CHECK(m.pid_command_id == 1);
    m.pid_pending = false; m.pid_sent = false; m.wire_target = 286;
    prepare_pid_frame(&m, frame); CHECK(wire_u16(frame + 17) == 0xc35a);
    // Ordinary position commands keep their original three-byte layout.
    m.command_pending = false;
    prepare_spi_frame(&m, frame); CHECK(frame[0] == 0 && wire_u16(frame + 1) == 286);
    // Bound the response even at maximum counters and maximum request ID.
    m.sequence = m.failures = m.uart_errors = m.rejected_requests = m.invalid_words = UINT32_MAX;
    format_status(&m, UINT32_MAX, UINT32_MAX, "pid_unconfirmed");
    CHECK(m.tx_size > 0 && m.tx_size < sizeof(m.reply));
    printf("PASS PID monitor: %u assertions\n", assertions);
    maglev_tests_pass();
    return 0;
}
