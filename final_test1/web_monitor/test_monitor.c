/* Portable protocol tests: cc -std=c11 -Wall -Wextra -Werror
 * web_monitor/test_monitor.c -o test_monitor */
#ifdef MAGLEV_TEST_SPI_DMA
/* Substitute RAM registers for the SPI/DMA state machine in the ARM simulator. */
#include "stm32l432xx.h"
static RCC_TypeDef test_rcc;
static SPI_TypeDef test_spi1;
static USART_TypeDef test_usart1;
static GPIO_TypeDef test_gpioa;
static DMA_TypeDef test_dma1;
static DMA_Request_TypeDef test_dma1_selector;
static DMA_Channel_TypeDef test_dma1_ch2, test_dma1_ch3, test_dma1_ch4;
#undef RCC
#undef SPI1
#undef USART1
#undef GPIOA
#undef DMA1
#undef DMA1_CSELR
#undef DMA1_Channel2
#undef DMA1_Channel3
#undef DMA1_Channel4
#define RCC (&test_rcc)
#define SPI1 (&test_spi1)
#define USART1 (&test_usart1)
#define GPIOA (&test_gpioa)
#define DMA1 (&test_dma1)
#define DMA1_CSELR (&test_dma1_selector)
#define DMA1_Channel2 (&test_dma1_ch2)
#define DMA1_Channel3 (&test_dma1_ch3)
#define DMA1_Channel4 (&test_dma1_ch4)
#define main maglev_firmware_main
#else
#define MAGLEV_MONITOR_TEST
#endif
#include "../mcu/src/main.c"
#ifdef MAGLEV_TEST_SPI_DMA
#undef main
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static maglev_monitor_t m;
static char output[sizeof(m.reply)];
static unsigned assertions;
static uint32_t now_ms = 1000;
/* A named successful endpoint lets emSim distinguish success from a fault. */
void maglev_tests_pass(void) {}
#define CHECK(x) do { assertions++; if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static const char *drain(void) {
    size_t n = m.tx_size;
    CHECK(n < sizeof(output));
    memcpy(output, m.reply, n);
    output[n] = 0;
    m.tx_size = 0;
    if (n) {
        CHECK(!strncmp(output, "@M1 ", 4));
        CHECK(n >= 3 && !strcmp(output + n - 2, "}\n"));
    }
    return output;
}
static const char *request(const char *line) {
    while (*line) maglev_monitor_feed(&m, *line++, now_ms);
    return drain();
}
static void make_telemetry(volatile uint16_t frame[FRAME_WORDS], uint16_t pos,
                           uint16_t active, uint16_t goal, uint16_t flags, uint16_t ack) {
    const uint16_t words[] = {TELEMETRY_MAGIC, pos, active, goal, flags, ack};
    uint16_t check = 0;
    for (unsigned i = 0; i < FRAME_WORDS - 1; i++) {
        frame[i] = words[i];
        check ^= words[i];
    }
    frame[FRAME_WORDS - 1] = check;
}
#ifdef MAGLEV_TEST_SPI_DMA
static void test_spi_dma(void) {
    CHECK(FPGA_CS_HIGH == (1u << 12) && FPGA_CS_LOW == (1u << 28));
    spi_reset();
    spi_dma_init();
    CHECK(DMA1_CSELR->CSELR == ((1u << DMA_CSELR_C2S_Pos) | (1u << DMA_CSELR_C3S_Pos)));
    CHECK(DMA1_Channel2->CPAR == (uint32_t)(uintptr_t)&SPI1->DR);
    CHECK(DMA1_Channel3->CPAR == (uint32_t)(uintptr_t)&SPI1->DR);
    CHECK(DMA1_Channel2->CMAR == (uint32_t)(uintptr_t)spi_dma_rx);
    CHECK(DMA1_Channel3->CMAR == (uint32_t)(uintptr_t)spi_dma_tx);
    CHECK(DMA1_Channel2->CCR == (SPI_DMA_WIDTH | DMA_CCR_PL_1 | DMA_CCR_MINC));
    CHECK(DMA1_Channel3->CCR == (SPI_DMA_WIDTH | DMA_CCR_DIR | DMA_CCR_MINC));

    start_spi_dma(2000);
    CHECK(DMA1_Channel2->CNDTR == FRAME_WORDS && DMA1_Channel3->CNDTR == FRAME_WORDS);
    CHECK(spi_dma_active && GPIOA->BSRR == FPGA_CS_LOW);
    CHECK((SPI1->CR2 & (SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN)) ==
          (SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN));
    uint32_t before = read_count;
    DMA1->ISR = DMA_ISR_TCIF3; /* TX DMA is done before SPI clocks the word. */
    service_spi_dma(2000);
    CHECK(spi_dma_active && read_count == before);
    DMA1->ISR |= DMA_ISR_TCIF2;
    SPI1->SR = SPI_SR_BSY;
    service_spi_dma(2000);
    CHECK(spi_dma_active && GPIOA->BSRR == FPGA_CS_LOW && read_count == before);
    SPI1->SR = 0;
    make_telemetry(spi_dma_rx, 282, 286, 286, 0x1ff, 0);
    service_spi_dma(2001);
    CHECK(!spi_dma_active && GPIOA->BSRR == FPGA_CS_HIGH);
    CHECK(read_count == before + 1 && fpga_word == 255);
    CHECK(monitor.valid && monitor.duty == 255);
    CHECK(!(DMA1_Channel2->CCR & DMA_CCR_EN) && !(DMA1_Channel3->CCR & DMA_CCR_EN));
    CHECK(!(SPI1->CR2 & (SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN)));

    start_spi_dma(UINT32_MAX);
    DMA1->ISR = 0;
    service_spi_dma(SPI_DMA_TIMEOUT_MS - 1); /* Timeout across counter wrap. */
    CHECK(!spi_dma_active && GPIOA->BSRR == FPGA_CS_HIGH);
    CHECK(spi_failures == 1 && read_count == before + 1);
    CHECK(!monitor.valid && monitor.duty == 255 && monitor.sequence == 1);

    start_spi_dma(2200);
    DMA1->ISR = DMA_ISR_TEIF3;
    service_spi_dma(2200);
    CHECK(!spi_dma_active && spi_failures == 2 && read_count == before + 1);

    start_spi_dma(2300);
    DMA1->ISR = DMA_ISR_TCIF2 | DMA_ISR_TCIF3;
    make_telemetry(spi_dma_rx, 284, 286, 286, 0x12c, 0);
    service_spi_dma(2300);
    CHECK(!spi_dma_active && read_count == before + 2 && fpga_word == 44 && monitor.valid);
}

static void feed_hardware_monitor(const char *line) {
    while (*line) maglev_monitor_feed(&monitor, *line++, now_ms);
}

static void test_uart_tx_dma(void) {
    uart_tx_dma_init();
    CHECK((DMA1_CSELR->CSELR & DMA_CSELR_C4S) == (2u << DMA_CSELR_C4S_Pos));
    CHECK(DMA1_Channel4->CPAR == (uint32_t)(uintptr_t)&USART1->TDR);
    CHECK(DMA1_Channel4->CMAR == (uint32_t)(uintptr_t)monitor.reply);
    CHECK(DMA1_Channel4->CCR == (DMA_CCR_DIR | DMA_CCR_MINC));
    feed_hardware_monitor("@M1 60 GET\n");
    CHECK(monitor.tx_size > 0);
    service_uart_tx_dma(2400);
    CHECK(uart_tx_active && DMA1_Channel4->CNDTR == monitor.tx_size);
    CHECK((USART1->CR3 & USART_CR3_DMAT) && (DMA1_Channel4->CCR & DMA_CCR_EN));
    feed_hardware_monitor("@M1 61 GET\n");
    CHECK(!strncmp(monitor.reply, "@M1 60 ", 7));
    DMA1->ISR = DMA_ISR_TCIF4;
    service_uart_tx_dma(2425);
    CHECK(!uart_tx_active && monitor.tx_size == 0);
    CHECK(!(USART1->CR3 & USART_CR3_DMAT) && !(DMA1_Channel4->CCR & DMA_CCR_EN));
    feed_hardware_monitor("@M1 62 GET\n");
    DMA1->ISR = 0;
    service_uart_tx_dma(2500);
    service_uart_tx_dma(2600);
    CHECK(!uart_tx_active && monitor.tx_size == 0 && uart_tx_failures == 1);
    feed_hardware_monitor("@M1 63 GET\n");
    CHECK(!strncmp(monitor.reply, "@M1 63 ", 7));
}
#endif
int main(void) {
    uint16_t frame[FRAME_WORDS], tx[FRAME_WORDS];
    CHECK(strstr(request("@M1 41 GET\n"), "@M1 41 {\"schema\":\"maglev-gap-v1\",\"result\":\"ok\""));
    CHECK(strstr(output, "\"valid\":false"));
    CHECK(strstr(request("@M1 40 SET 286\n"), "no_fpga"));
    make_telemetry(frame, 282, 286, 286, 0x180, 0);
    record_fpga_reading(&m, frame, 975);
    CHECK(strstr(request("@M1 42 GET\n"), "\"age_ms\":25"));
    CHECK(strstr(output, "\"duty_count\":128,\"period_counts\":256"));
    CHECK(strstr(output, "\"pid_defaults\":{\"kp\":2000,\"ki\":100,\"kd\":14000}"));
    CHECK(strstr(output, "\"min_target\":240,\"max_target\":325"));
    CHECK(strstr(output, "\"position_valid\":true,\"position_count\":282"));
    CHECK(fpga_word == 128 && fpga_average == 128 && read_count == 1);
    const char *pending = "@M1 57 GET\n";
    while (*pending) maglev_monitor_feed(&m, *pending++, 1000);
    make_telemetry(frame, 284, 286, 286, 0x184, 0);
    record_fpga_reading(&m, frame, 1001);
    CHECK(strstr(drain(), "\"duty_count\":128")); /* Reply owns its original snapshot. */
    CHECK(fpga_word == 132 && fpga_average == 130 && read_count == 2);
    frame[1] ^= 1u; /* Corrupt a reading and leave its check word alone. */
    record_fpga_reading(&m, frame, 1002);
    now_ms = 1003;
    CHECK(strstr(request("@M1 58 GET\n"), "\"valid\":false"));
    CHECK(strstr(output, "\"invalid_words\":1"));
    CHECK(m.sequence == 2 && m.sample_ms == 1001 && fpga_average == 130 && rejected_count == 1);
    make_telemetry(frame, 286, 286, 286, 0x100, 0);
    record_fpga_reading(&m, frame, 1003);
    CHECK(strstr(request("@M1 59 GET\n"), "\"valid\":true"));
    CHECK(strstr(output, "\"duty_count\":0"));
    CHECK(strstr(request("@M1 44 SET 239\n"), "bad_target"));
    CHECK(strstr(request("@M1 44 SET 326\n"), "bad_target"));
    CHECK(!*request("@M1 45 SET 325\n") && m.command_pending);
    prepare_spi_frame(&m, tx);
    CHECK(tx[0] == 0xa501 && tx[1] == 1 && tx[2] == 325 &&
          tx[3] == (uint16_t)~325u && tx[4] == 0xfffe && tx[5] == 0x5afe && tx[6] == 0xc35a);
    service_setpoint_reply(&m, 1028);
    CHECK(m.command_pending && !m.tx_size); /* An old FPGA reply is not an acknowledgment. */
    make_telemetry(frame, 286, 286, 325, 0x300, 1);
    record_fpga_reading(&m, frame, 1035);
    service_setpoint_reply(&m, 1035);
    CHECK(!m.command_pending && strstr(drain(), "\"result\":\"accepted\""));
    CHECK(strstr(output, "\"active_target\":286,\"target_goal\":325,\"manual\":true"));
    prepare_spi_frame(&m, tx);
    for (unsigned i = 0; i < FRAME_WORDS; i++) CHECK(tx[i] == 0);
    now_ms = 1037;
    CHECK(!*request("@M1 46 SET 240\n") && m.command_pending);
    prepare_spi_frame(&m, tx);
    CHECK(tx[2] == 240 && tx[3] == (uint16_t)~240u);
    service_setpoint_reply(&m, now_ms + SET_TIMEOUT_MS);
    CHECK(!m.command_pending && strstr(drain(), "\"result\":\"unconfirmed\""));
    CHECK(strstr(request("@M1 43 PID 1 2 3 0\n"), "read_only"));
    CHECK(!*request("junk/REQ:pid/1/2/3/3\n"));
    CHECK(!*request("@M1 4294967296 PID 1 2 3 3\n"));
    CHECK(!*request("@M1 50 PID 1 2 3 3"));
    CHECK(strstr(request("@M1 51 GET\n"), "@M1 51 "));  /* restart without a newline */
    CHECK(!*request("@M1 52 PID 1 "));
    maglev_monitor_feed(&m, '\0', now_ms);
    CHECK(!*request("2 3 3\n"));
    for (unsigned i = 0; i < 200; i++) maglev_monitor_feed(&m, 'a', now_ms);
    CHECK(!*request("\n"));
    CHECK(strstr(request("@M1 53 GET\n"), "\"result\":\"ok\""));
    const char *line = "@M1 54 GET\n";
    while (*line) maglev_monitor_feed(&m, *line++, now_ms);
    line = "@M1 55 PID 1 2 3 3\n";
    while (*line) maglev_monitor_feed(&m, *line++, now_ms);
    CHECK(strstr(drain(), "@M1 54 ")); /* Keep the reply while TX owns the buffer. */
    m.sequence = UINT32_MAX; m.sample_ms = 999;
    m.failures = m.uart_errors = m.rejected_requests = UINT32_MAX;
    CHECK(strstr(request("@M1 4294967295 GET\n"), "@M1 4294967295 "));
    CHECK(strstr(output, "\"seq\":4294967295"));
#ifdef MAGLEV_TEST_SPI_DMA
    test_spi_dma();
    test_uart_tx_dma();
#endif
    printf("PASS monitor protocol: %u assertions\n", assertions);
    maglev_tests_pass();
    return 0;
}
