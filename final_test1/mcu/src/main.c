/* MicroPEs STM32L432KC application.
 * Exchanges 24-bit duty/position/setpoint transactions using SPI DMA.
 * MOSI: ignored byte, target high byte, target low byte.
 * MISO: duty byte, position high byte, position low byte.
 * Targets commit at the NEXT CS falling edge. No acknowledgement exists.
 * active_target/manual in UART telemetry are software estimates only.
 * pwm_sweeper2 adds 19-byte PID frames with validated gain readback.
 * DMA1 also sends telemetry over USART1 to the ESP32.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef MAGLEV_MONITOR_TEST
#include "stm32l432xx.h"
#endif

/* How often the STM32 reads the FPGA. The ADC runs on the FPGA's own clock. */
#define MAGLEV_SAMPLE_PERIOD_MS 25u
/* HSI16 feeds USART1 directly. Match the ESP32 runtime UART (USB is separate). */
#define MAGLEV_UART_CLOCK_HZ 16000000u
#define MAGLEV_UART_BAUD 500000u
#ifndef PRINT_TO_SEGGER
#define PRINT_TO_SEGGER 0    /* Set to 1 for optional RTT debug output. */
#endif
#if PRINT_TO_SEGGER
#define SEGGER_PRINT_PERIOD_MS 250u
#endif

#define AVERAGE_WINDOW 10u
#define PWM_PERIOD_COUNTS 256u
#define FRAME_BYTES 3u
#define PID_FRAME_BYTES 19u
#define PID_TIMEOUT_MS 200u
#define PID_POLL_MS 250u
#define PID_FRESH_MS 1000u
#define TARGET_STEP 19u
#define TARGET_MIN 240u
#define TARGET_MAX 325u
#define SET_TIMEOUT_MS 1000u

/* Debugger/JS Scope variables. The average is in PWM counts. */
volatile uint16_t fpga_word;
volatile uint16_t fpga_average;
volatile uint32_t read_count, rejected_count, spi_failures;
static uint8_t samples[AVERAGE_WINDOW];
static unsigned sample_sum;
static unsigned sample_count, next_sample;

static void update_average(uint8_t duty) {
    if (sample_count == AVERAGE_WINDOW) {
        sample_sum -= samples[next_sample];
    } else {
        sample_count++;
    }
    samples[next_sample] = duty;
    sample_sum += duty;
    next_sample = (next_sample + 1u) % AVERAGE_WINDOW;
    fpga_average = (uint16_t)((sample_sum + sample_count / 2u) / sample_count);
}

/* The FPGA does not echo setpoints. All SET results are unconfirmed. */
typedef struct {
    uint32_t sample_ms, sequence, failures, uart_errors, rejected_requests, invalid_words;
    uint32_t command_requested_ms, command_request_id;
    uint16_t position, active_target, target_goal, accepted_id;
    uint16_t command_id, command_target;
    uint8_t duty;
    bool have_sample, valid, position_valid, manual, command_pending;
    uint16_t wire_target, previous_wire_target;
    bool previous_wire_valid;
    unsigned goal_transfers;
    uint16_t pid_kp, pid_ki, pid_kd, pid_applied_id;
    uint16_t pid_goal_kp, pid_goal_ki, pid_goal_kd, pid_command_id;
    uint32_t pid_sample_ms, pid_requested_ms, pid_request_id;
    bool pid_have_sample, pid_busy, pid_pending, pid_sent;
    char line[128], reply[768];
    size_t used, tx_size;
    bool overflow;
} maglev_monitor_t;

static bool valid_target(uint32_t target) {
    return target >= TARGET_MIN && target <= TARGET_MAX;
}

static void record_fpga_reading(maglev_monitor_t *m,
                                const volatile uint8_t frame[FRAME_BYTES], uint32_t now_ms) {
    read_count++;
    /* A completed transfer is not proof of valid FPGA data: no CRC/header exists. */
    //if (frame[0] == 0xffu && frame[1] == 0xffu && frame[2] == 0xffu) {
    //    m->valid = false;
    //    m->position_valid = false;
    //    m->invalid_words = ++rejected_count;
    //    return;
    //}
    m->valid = true; /* Transport/plausibility only, not integrity verification. */
    m->duty = frame[0];
    fpga_word = m->duty;
    m->position = ((uint16_t)frame[1] << 8) | frame[2];
    m->position_valid = true; /* No conversion-valid bit is transmitted. */
    /* This CS falling edge attempted to apply the PREVIOUS transaction's target. */
    if (m->previous_wire_valid) {
        m->active_target = m->previous_wire_target;
        m->manual = m->active_target != 0;
    }
    m->previous_wire_target = m->wire_target;
    m->previous_wire_valid = true;
    if (m->command_pending) {
        if (m->wire_target == m->command_target) m->goal_transfers++;
        else m->goal_transfers = 0;
    }
    update_average(m->duty);
    m->sample_ms = now_ms;
    m->sequence++;
    m->have_sample = true;
}

static bool parse_uint(const char **cursor, char terminator, uint32_t *value) {
    const char *p = *cursor;
    uint32_t result = 0; unsigned digits = 0;
    while (*p >= '0' && *p <= '9') {
        uint32_t digit = (unsigned)(*p++ - '0');
        if (++digits > 10 || result > (UINT32_MAX - digit) / 10u) return false;
        result = result * 10u + digit;
    }
    if (!digits || *p != terminator) return false;
    *value = result;
    *cursor = terminator ? p + 1 : p;
    return true;
}

static bool pid_fresh(const maglev_monitor_t *m, uint32_t now_ms) {
    return m->pid_have_sample && (uint32_t)(now_ms - m->pid_sample_ms) <= PID_FRESH_MS;
}

static uint16_t wire_u16(const volatile uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static void put_u16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8); p[1] = (uint8_t)value;
}

static bool record_pid_reading(maglev_monitor_t *m,
                               const volatile uint8_t frame[PID_FRAME_BYTES], uint32_t now_ms) {
    uint16_t check = 0;
    for (unsigned i = 0; i < 14; i += 2) check ^= wire_u16(frame + i);
    if (wire_u16(frame + 3) != 0x4d50u || check != wire_u16(frame + 14) ||
        (frame[13] & ~1u) || wire_u16(frame + 7) > 32767u ||
        wire_u16(frame + 9) > 32767u || wire_u16(frame + 11) > 32767u) return false;
    m->pid_kp = wire_u16(frame + 7); m->pid_ki = wire_u16(frame + 9);
    m->pid_kd = wire_u16(frame + 11); m->pid_applied_id = wire_u16(frame + 5);
    m->pid_busy = (frame[13] & 1u) != 0;
    m->pid_sample_ms = now_ms; m->pid_have_sample = true;
    return true;
}

static void prepare_pid_frame(maglev_monitor_t *m, uint8_t frame[PID_FRAME_BYTES]) {
    memset(frame, 0, PID_FRAME_BYTES);
    // Prefix and final bit preserve the old FPGA's 24-bit setpoint behavior.
    put_u16(frame + 1, m->wire_target);
    const bool write = m->pid_pending && !m->pid_sent;
    const uint16_t id = write ? m->pid_command_id : 0;
    put_u16(frame + 3, write ? 0x5047u : 0x5051u);
    put_u16(frame + 5, id);
    put_u16(frame + 7, write ? m->pid_goal_kp : 0);
    put_u16(frame + 9, write ? m->pid_goal_ki : 0);
    put_u16(frame + 11, write ? m->pid_goal_kd : 0);
    put_u16(frame + 13, (uint16_t)~id);
    uint16_t check = m->wire_target;
    for (unsigned i = 3; i < 15; i += 2) check ^= wire_u16(frame + i);
    put_u16(frame + 15, check);
    put_u16(frame + 17, (uint16_t)(0xc35au | (m->wire_target & 1u)));
    if (write) m->pid_sent = true;
}

static void format_status(maglev_monitor_t *m, uint32_t id, uint32_t now_ms, const char *result) {
    int n = snprintf(m->reply, sizeof(m->reply),
        "@M1 %lu {\"schema\":\"maglev-gap-v1\",\"result\":\"%s\","
        "\"ms\":%lu,\"sample_ms\":%lu,\"seq\":%lu,\"valid\":%s,\"age_ms\":%lu,"
        "\"duty_count\":%u,\"period_counts\":%u,"
        "\"position_valid\":%s,\"position_count\":%u,"
        "\"active_target\":%u,\"target_goal\":%u,\"manual\":%s,"
        "\"setpoint_confirmed\":false,\"target_source\":\"software_estimate\","
        "\"min_target\":%u,\"max_target\":%u,"
        "\"pid_supported\":%s,\"pid_confirmed\":%s,\"pid_id\":%u,"
        "\"pid\":{\"kp\":%u,\"ki\":%u,\"kd\":%u},"
        "\"spi_failures\":%lu,\"invalid_words\":%lu,\"uart_errors\":%lu,\"bad_requests\":%lu}\n",
        (unsigned long)id, result, (unsigned long)now_ms,
        (unsigned long)m->sample_ms, (unsigned long)m->sequence,
        m->valid ? "true" : "false",
        (unsigned long)(m->have_sample ? now_ms - m->sample_ms : 0),
        (unsigned)m->duty, PWM_PERIOD_COUNTS,
        m->valid && m->position_valid ? "true" : "false", (unsigned)m->position,
        (unsigned)m->active_target, (unsigned)m->target_goal, m->manual ? "true" : "false",
        TARGET_MIN, TARGET_MAX, pid_fresh(m, now_ms) ? "true" : "false",
        pid_fresh(m, now_ms) && !m->pid_busy ? "true" : "false",
        (unsigned)m->pid_applied_id, (unsigned)m->pid_kp, (unsigned)m->pid_ki, (unsigned)m->pid_kd,
        (unsigned long)m->failures, (unsigned long)m->invalid_words, (unsigned long)m->uart_errors,
        (unsigned long)m->rejected_requests);
    m->tx_size = n >= 0 && (size_t)n < sizeof(m->reply) ? (size_t)n : 0;
}

static void handle_uart_request(maglev_monitor_t *m, uint32_t now_ms) {
    const char *command = m->line + 4;
    uint32_t id;
    if (m->overflow || strncmp(m->line, "@M1 ", 4) ||
        !parse_uint(&command, ' ', &id)) {
        if (m->used || m->overflow) m->rejected_requests++;
        return;
    }
    if (!strcmp(command, "GET")) {
        format_status(m, id, now_ms, "ok");
    } else if (!strncmp(command, "SET ", 4)) {
        command += 4;
        uint32_t target;
        if (!parse_uint(&command, '\0', &target) || !valid_target(target)) {
            m->rejected_requests++;
            format_status(m, id, now_ms, "bad_target");
        } else if (!m->valid || !m->position_valid || now_ms - m->sample_ms > 100u) {
            format_status(m, id, now_ms, "no_fpga");
        } else {
            m->command_id = (uint16_t)(m->accepted_id + 1u);
            if (!m->command_id) m->command_id = 1;
            m->command_target = (uint16_t)target;
            m->target_goal = (uint16_t)target;
            m->goal_transfers = 0;
            m->command_request_id = id;
            m->command_requested_ms = now_ms;
            m->command_pending = true;
        }
    } else if (!strncmp(command, "PID ", 4)) {
        command += 4;
        uint32_t kp, ki, kd;
        if (!parse_uint(&command, ' ', &kp) || !parse_uint(&command, ' ', &ki) ||
            !parse_uint(&command, '\0', &kd) || kp > 32767u || ki > 32767u || kd > 32767u) {
            m->rejected_requests++;
            format_status(m, id, now_ms, "bad_pid");
        } else if (!pid_fresh(m, now_ms) || m->pid_busy) {
            format_status(m, id, now_ms, "pid_unavailable");
        } else {
            m->pid_command_id = (uint16_t)(m->pid_applied_id + 1u);
            if (!m->pid_command_id) m->pid_command_id = 1;
            m->pid_goal_kp = (uint16_t)kp; m->pid_goal_ki = (uint16_t)ki;
            m->pid_goal_kd = (uint16_t)kd;
            m->pid_request_id = id; m->pid_requested_ms = now_ms;
            m->pid_pending = true; m->pid_sent = false;
        }
    } else {
        m->rejected_requests++;
        format_status(m, id, now_ms, "read_only");
    }
}

static void maglev_monitor_feed(maglev_monitor_t *m, char byte, uint32_t now_ms) {
    if (byte == '@') {
        if (m->used || m->overflow) m->rejected_requests++;
        m->used = 0;
        m->overflow = false;
    }
    if (byte == '\n') {
        m->line[m->used] = 0;
        /* The ESP makes one request at a time. Never overwrite an in-flight
         * response if a second client/request arrives unexpectedly. */
        if (!m->tx_size && !m->command_pending && !m->pid_pending) handle_uart_request(m, now_ms);
        else m->rejected_requests++;
        m->used = 0; m->overflow = false;
    } else {
        if (byte < 32 || byte > 126) m->overflow = true;
        if (m->used + 1 < sizeof(m->line)) m->line[m->used++] = byte;
        else m->overflow = true;
    }
}

static void prepare_spi_frame(maglev_monitor_t *m, uint8_t frame[FRAME_BYTES]) {
    if (m->command_pending) {
        uint16_t goal = m->command_target;
        /* Zero is the FPGA startup sentinel. Later moves must be <20 counts. */
        if (m->wire_target == 0) m->wire_target = goal;
        else if (goal > m->wire_target) {
            unsigned distance = goal - m->wire_target;
            m->wire_target += distance > TARGET_STEP ? TARGET_STEP : distance;
        } else {
            unsigned distance = m->wire_target - goal;
            m->wire_target -= distance > TARGET_STEP ? TARGET_STEP : distance;
        }
    }
    frame[0] = 0; /* Ignored by FPGA. */
    frame[1] = (uint8_t)(m->wire_target >> 8);
    frame[2] = (uint8_t)m->wire_target;
}

static void service_setpoint_reply(maglev_monitor_t *m, uint32_t now_ms) {
    if (!m->command_pending) return;
    /* Two goal transactions ensure another CS falling edge followed reception.
     * This is a transmission attempt, NEVER a hardware acknowledgement. */
    if (m->goal_transfers >= 2 ||
        (uint32_t)(now_ms - m->command_requested_ms) >= SET_TIMEOUT_MS) {
        m->command_pending = false;
        format_status(m, m->command_request_id, now_ms, "unconfirmed");
    }
}

static void service_pid_reply(maglev_monitor_t *m, uint32_t now_ms) {
    if (!m->pid_pending) return;
    const bool applied = pid_fresh(m, now_ms) && !m->pid_busy &&
        m->pid_applied_id == m->pid_command_id && m->pid_kp == m->pid_goal_kp &&
        m->pid_ki == m->pid_goal_ki && m->pid_kd == m->pid_goal_kd;
    if (applied || (uint32_t)(now_ms - m->pid_requested_ms) >= PID_TIMEOUT_MS) {
        m->pid_pending = false;
        format_status(m, m->pid_request_id, now_ms, applied ? "pid_applied" : "pid_unconfirmed");
    }
}

#ifndef MAGLEV_MONITOR_TEST

/* The SEGGER linker calls the 0x20000000 SRAM1 region RAM2.
 * Place the DMA buffers there explicitly so DMA uses system-bus addresses. */
#if defined(__SES_ARM)
#define DMA_SRAM __attribute__((section(".RAM2.maglev_dma")))
#else
#define DMA_SRAM
#endif
/* The reply buffer is part of monitor and is owned by TX DMA until completion. */
static maglev_monitor_t monitor DMA_SRAM;
static volatile unsigned rx_head, rx_tail;
static volatile uint32_t rx_errors, rx_dropped;
static uint32_t uart_tx_failures, uart_tx_started_ms;
static bool uart_tx_active;
static volatile char rx_ring[256];

/* DMA1 keeps CS low for either the original 3-byte or the new 19-byte frame. */
/* Match the incoming firmware's PA11 SPI chip-select mapping. */
#define FPGA_CS_PIN 11u
#define FPGA_CS_HIGH (1u << FPGA_CS_PIN)
#define FPGA_CS_LOW  (1u << (FPGA_CS_PIN + 16u))
#define SPI_DMA_WIDTH 0u /* 8-bit peripheral and memory transfers. */
#define SPI_DMA_TIMEOUT_MS 5u
/* 768 bytes at 500000 baud with 8N1 take about 16 ms. */
#define UART_TX_TIMEOUT_MS 100u
static uint8_t spi_dma_tx[PID_FRAME_BYTES] DMA_SRAM;
static volatile uint8_t spi_dma_rx[PID_FRAME_BYTES] DMA_SRAM;
static bool spi_dma_pid;
static bool spi_dma_active;
static uint32_t spi_dma_started_ms;

/* The interrupt buffers UART RX. The foreground parses and answers requests. */
void USART1_IRQHandler(void) {
    uint32_t flags = USART1->ISR;
    const bool error = (flags & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) != 0;
    if (error) {
        USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF;
        rx_errors++;
    }
    if ((flags & USART_ISR_RXNE) || error) {
        char byte = flags & USART_ISR_RXNE ? (char)USART1->RDR : '\0';
        unsigned next = (rx_head + 1u) & 255u;
        if (next == rx_tail) {
            rx_errors++;
            rx_dropped++;
        } else {
            rx_ring[rx_head] = error ? '\0' : byte;
            rx_head = next;
        }
    }
}

static bool uart_receive(char *byte) {
    static uint32_t seen_dropped;
    uint32_t saved_mask = __get_PRIMASK();
    __disable_irq();
    if (seen_dropped != rx_dropped) {
        seen_dropped = rx_dropped;
        rx_tail = rx_head;
        monitor.overflow = true;
    }
    bool available = rx_tail != rx_head;
    if (available) {
        *byte = rx_ring[rx_tail];
        rx_tail = (rx_tail + 1u) & 255u;
    }
    __set_PRIMASK(saved_mask);
    return available;
}

static void uart_tx_dma_init(void) {
    DMA1_Channel4->CCR = 0;
    DMA1->IFCR = DMA_IFCR_CGIF4;
    /* RM0394 Table 45: USART1_TX is DMA1 CH4, request 2. */
    DMA1_CSELR->CSELR = (DMA1_CSELR->CSELR & ~DMA_CSELR_C4S) |
                       (2u << DMA_CSELR_C4S_Pos);
    DMA1_Channel4->CPAR = (uint32_t)(uintptr_t)&USART1->TDR;
    DMA1_Channel4->CMAR = (uint32_t)(uintptr_t)monitor.reply;
    DMA1_Channel4->CCR = DMA_CCR_DIR | DMA_CCR_MINC;
}

static void service_uart_tx_dma(uint32_t now_ms) {
    if (!monitor.tx_size) return;

    if (!uart_tx_active) {
        DMA1->IFCR = DMA_IFCR_CGIF4;
        DMA1_Channel4->CNDTR = (uint32_t)monitor.tx_size;
        uart_tx_started_ms = now_ms;
        uart_tx_active = true;
        __DMB();
        DMA1_Channel4->CCR |= DMA_CCR_EN;
        USART1->CR3 |= USART_CR3_DMAT;
        return;
    }

    uint32_t flags = DMA1->ISR;
    bool complete = (flags & DMA_ISR_TCIF4) != 0;
    bool failed = (flags & DMA_ISR_TEIF4) ||
                  (!complete && (uint32_t)(now_ms - uart_tx_started_ms) >= UART_TX_TIMEOUT_MS);
    if (complete || failed) {
        /* After DMA TC the last byte can still be shifting out, but the RAM
         * buffer is free and USART1 queues any following byte in wire order. */
        USART1->CR3 &= ~USART_CR3_DMAT;
        DMA1_Channel4->CCR &= ~DMA_CCR_EN;
        DMA1->IFCR = DMA_IFCR_CGIF4;
        if (failed) uart_tx_failures++;
        uart_tx_active = false;
        monitor.tx_size = 0;
    }
}

static void spi_reset(void) {
    RCC->APB2RSTR |= RCC_APB2RSTR_SPI1RST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SPI1RST;
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI |
                (6u << SPI_CR1_BR_Pos); /* 16 MHz / 128 = 125 kHz */
    SPI1->CR2 = (7u << SPI_CR2_DS_Pos) | SPI_CR2_FRXTH; /* 8-bit frames, byte RX threshold. */
}

static void spi_dma_init(void) {
    DMA1_Channel2->CCR = 0;
    DMA1_Channel3->CCR = 0;
    DMA1->IFCR = DMA_IFCR_CGIF2 | DMA_IFCR_CGIF3;

    /* RM0394 Table 45: request 1 maps SPI1_RX to CH2 and SPI1_TX to CH3. */
    DMA1_CSELR->CSELR = (DMA1_CSELR->CSELR & ~(DMA_CSELR_C2S | DMA_CSELR_C3S)) |
                      (1u << DMA_CSELR_C2S_Pos) | (1u << DMA_CSELR_C3S_Pos);
    DMA1_Channel2->CPAR = (uint32_t)(uintptr_t)&SPI1->DR;
    DMA1_Channel2->CMAR = (uint32_t)(uintptr_t)spi_dma_rx;
    DMA1_Channel3->CPAR = (uint32_t)(uintptr_t)&SPI1->DR;
    DMA1_Channel3->CMAR = (uint32_t)(uintptr_t)spi_dma_tx;
    DMA1_Channel2->CCR = SPI_DMA_WIDTH | DMA_CCR_PL_1 | DMA_CCR_MINC;
    DMA1_Channel3->CCR = SPI_DMA_WIDTH | DMA_CCR_DIR | DMA_CCR_MINC;
}
static void board_init(void) {
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) {}
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    SystemCoreClock = 16000000u;
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;
    (void)RCC->AHB1ENR;
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN | RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;

    /* Free-running 32-bit millisecond counter, wraps after about 49 days. */
    TIM2->CR1 = 0; TIM2->PSC = 16000u - 1u; TIM2->ARR = UINT32_MAX;
    TIM2->EGR = TIM_EGR_UG; TIM2->CNT = 0; TIM2->CR1 = TIM_CR1_CEN;
    GPIOA->BSRR = FPGA_CS_HIGH;
    GPIOA->OTYPER &= ~FPGA_CS_HIGH;
    GPIOA->MODER = (GPIOA->MODER & ~(3u << (2u * FPGA_CS_PIN))) |
                   (1u << (2u * FPGA_CS_PIN));
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3u << (2u * FPGA_CS_PIN))) |
                   (1u << (2u * FPGA_CS_PIN));
    for (unsigned p = 3; p <= 5; p++) {
        GPIOB->MODER = (GPIOB->MODER & ~(3u << (2*p))) | (2u << (2*p));
        GPIOB->AFR[0] = (GPIOB->AFR[0] & ~(15u << (4*p))) | (5u << (4*p));
        GPIOB->OTYPER &= ~(1u << p); GPIOB->OSPEEDR |= 3u << (2*p);
        GPIOB->PUPDR &= ~(3u << (2*p));
    }
    GPIOB->PUPDR |= (1u << 8) | (2u << 6); /* MISO pull-up, mode 0 SCK pull-down. */
    spi_reset();
    spi_dma_init();
    for (unsigned p = 9; p <= 10; p++) {
        GPIOA->MODER = (GPIOA->MODER & ~(3u << (2*p))) | (2u << (2*p));
        GPIOA->AFR[1] = (GPIOA->AFR[1] & ~(15u << (4*(p-8)))) | (7u << (4*(p-8)));
        GPIOA->OTYPER &= ~(1u << p);
        GPIOA->OSPEEDR |= 2u << (2*p);
        GPIOA->PUPDR &= ~(3u << (2*p));
    }
    GPIOA->PUPDR |= 1u << 20; /* RX idles high if ESP is disconnected. */
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_USART1SEL) |
                 (2u << RCC_CCIPR_USART1SEL_Pos); /* HSI16 */
    USART1->CR1 = 0; USART1->CR2 = 0; USART1->CR3 = 0;
    USART1->BRR = MAGLEV_UART_CLOCK_HZ / MAGLEV_UART_BAUD; /* 32, oversampling 16, 8N1 */
    USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;
    uart_tx_dma_init();
    NVIC_SetPriority(USART1_IRQn, 2); NVIC_EnableIRQ(USART1_IRQn);
    __enable_irq();
}
static void start_spi_dma(uint32_t now_ms, bool pid_frame) {
    spi_dma_pid = pid_frame;
    if (pid_frame) prepare_pid_frame(&monitor, spi_dma_tx);
    else prepare_spi_frame(&monitor, spi_dma_tx);
    const unsigned length = pid_frame ? PID_FRAME_BYTES : FRAME_BYTES;
    DMA1_Channel2->CNDTR = length;
    DMA1_Channel3->CNDTR = length;
    DMA1->IFCR = DMA_IFCR_CGIF2 | DMA_IFCR_CGIF3;
    spi_dma_started_ms = now_ms;
    spi_dma_active = true;

    GPIOA->BSRR = FPGA_CS_LOW;
    /* Preserve the original chip-select setup time before generating clocks. */
    for (volatile unsigned n = 0; n < 100; n++) __NOP();

    /* Arm RX first. TX DMA clocks out the poll or setpoint command. */
    __DMB();
    SPI1->CR2 |= SPI_CR2_RXDMAEN;
    DMA1_Channel2->CCR |= DMA_CCR_EN;
    DMA1_Channel3->CCR |= DMA_CCR_EN;
    SPI1->CR2 |= SPI_CR2_TXDMAEN;
    SPI1->CR1 |= SPI_CR1_SPE;
}

static void stop_spi_dma(void) {
    GPIOA->BSRR = FPGA_CS_HIGH;
    DMA1_Channel3->CCR &= ~DMA_CCR_EN;
    DMA1_Channel2->CCR &= ~DMA_CCR_EN;
    SPI1->CR1 &= ~SPI_CR1_SPE;
    SPI1->CR2 &= ~(SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN);
    DMA1->IFCR = DMA_IFCR_CGIF2 | DMA_IFCR_CGIF3;
    spi_dma_active = false;
}

static void service_spi_dma(uint32_t now_ms) {
    if (!spi_dma_active) return;

    uint32_t dma_flags = DMA1->ISR;
    uint32_t spi_status = SPI1->SR;
    const uint32_t complete = DMA_ISR_TCIF2 | DMA_ISR_TCIF3;
    bool error = (dma_flags & (DMA_ISR_TEIF2 | DMA_ISR_TEIF3)) ||
                 (spi_status & (SPI_SR_OVR | SPI_SR_MODF | SPI_SR_FRE));
    if (!error && (dma_flags & complete) == complete &&
        !(spi_status & (SPI_SR_FTLVL | SPI_SR_BSY))) {
        __DMB(); /* Read the DMA-written frame after observing completion. */
        for (volatile unsigned n = 0; n < 100; n++) __NOP(); /* CS hold. */
        stop_spi_dma();
        record_fpga_reading(&monitor, spi_dma_rx, spi_dma_started_ms);
        if (spi_dma_pid) record_pid_reading(&monitor, spi_dma_rx, now_ms);
    } else if (error || (uint32_t)(now_ms - spi_dma_started_ms) >= SPI_DMA_TIMEOUT_MS) {
        stop_spi_dma();
        spi_reset(); /* Flush an incomplete transaction before the next sample. */
        monitor.valid = false;
        monitor.position_valid = false;
        monitor.previous_wire_valid = false;
        monitor.goal_transfers = 0;
        monitor.failures = ++spi_failures;
        if (spi_dma_pid) monitor.pid_sent = false;
    }
}

int main(void) {
    board_init();
    uint32_t last_sample = TIM2->CNT - MAGLEV_SAMPLE_PERIOD_MS;
    uint32_t last_pid = TIM2->CNT - PID_POLL_MS;
#if PRINT_TO_SEGGER
    uint32_t last_print_ms = TIM2->CNT - SEGGER_PRINT_PERIOD_MS;
#endif
    for (;;) {
        uint32_t now = TIM2->CNT;
        /* Check the DMA once per pass so UART processing continues during SPI. */
        service_spi_dma(now);
        service_setpoint_reply(&monitor, now);
        service_pid_reply(&monitor, now);
        if (!spi_dma_active && (uint32_t)(now - last_sample) >= MAGLEV_SAMPLE_PERIOD_MS) {
            last_sample = now;
            start_spi_dma(now, false);
        } else if (!spi_dma_active && !monitor.command_pending &&
                   (uint32_t)(now - last_pid) >= (monitor.pid_pending ? 25u : PID_POLL_MS)) {
            last_pid = now;
            start_spi_dma(now, true);
        }
        monitor.uart_errors = rx_errors + uart_tx_failures;
        char byte;
        for (unsigned budget = 0; budget < 16 && uart_receive(&byte); budget++) {
            maglev_monitor_feed(&monitor, byte, TIM2->CNT);
        }
        service_uart_tx_dma(TIM2->CNT);
#if PRINT_TO_SEGGER
        if (!spi_dma_active && !monitor.tx_size &&
            (uint32_t)(now - last_print_ms) >= SEGGER_PRINT_PERIOD_MS) {
            last_print_ms = now;
            printf("FPGA (target unconfirmed): spi_valid=%u position_valid=%u position=%u target=%u "
                   "duty=%u/256 reads=%lu rejected=%lu spi_errors=%lu\n",
                   (unsigned)monitor.valid, (unsigned)(monitor.valid && monitor.position_valid),
                   (unsigned)monitor.position, (unsigned)monitor.active_target,
                   (unsigned)monitor.duty, (unsigned long)read_count,
                   (unsigned long)rejected_count, (unsigned long)spi_failures);
            fflush(stdout);
        }
#endif
    }
}

#endif
