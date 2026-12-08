#include <stdbool.h>
#include <stdint.h>
#include "stm32l432xx.h"

#ifdef ESP8266_BRIDGE_RTT
#include <RTT/SEGGER_RTT.h>
#ifndef ESP8266_BOOT_LOG
#define ESP8266_BRIDGE_STATS
#include <stdio.h>
#endif
#endif

#define HSI_HZ 16000000u
#define PC_BAUD 115200u
#ifdef ESP8266_BOOT_LOG
#define ESP_BAUD 74880u
#else
#define ESP_BAUD 115200u
#endif
#define QUEUE_SIZE 1024u
#define RX_ERRORS (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)
#define CLEAR_RX_ERRORS (USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF)

typedef struct {
    uint8_t data[QUEUE_SIZE];
    unsigned head;
    unsigned tail;
#ifdef ESP8266_BRIDGE_STATS
    uint32_t rx_bytes;
    uint32_t uart_errors;
    uint32_t dropped_bytes;
#endif
} UartQueue;

#ifndef ESP8266_BOOT_LOG
static UartQueue to_esp;
#endif
static UartQueue to_pc;

#ifdef ESP8266_BRIDGE_STATS
#define REPORT_TICKS (HSI_HZ / 2u)
#define UART_QUIET_TICKS (HSI_HZ / 100u)
static uint32_t last_uart_tick;
static uint32_t last_report_tick;

static void report_bridge_status(void) {
    uint32_t now = SysTick->VAL;
    if (((last_report_tick - now) & SysTick_LOAD_RELOAD_Msk) < REPORT_TICKS ||
        ((last_uart_tick - now) & SysTick_LOAD_RELOAD_Msk) < UART_QUIET_TICKS ||
        to_esp.head != to_esp.tail || to_pc.head != to_pc.tail ||
        !(USART1->ISR & USART_ISR_TC) || !(USART2->ISR & USART_ISR_TC)) {
        return;
    }

    last_report_tick = now;
    char line[132];
    int length = snprintf(line, sizeof(line),
        "PC -> ESP: %lu bytes | ESP -> PC: %lu bytes | UART errors: %lu | Dropped: %lu\r\n",
        (unsigned long)to_esp.rx_bytes, (unsigned long)to_pc.rx_bytes,
        (unsigned long)(to_esp.uart_errors + to_pc.uart_errors),
        (unsigned long)(to_esp.dropped_bytes + to_pc.dropped_bytes));
    if (length > 0 && (size_t)length < sizeof(line)) {
        SEGGER_RTT_Write(0, line, (unsigned)length);
    }
}
#endif

static void configure_uart_pin(unsigned pin, unsigned af, bool receive) {
    unsigned mode_shift = 2u * pin;
    unsigned af_shift = 4u * (pin % 8u);
    GPIOA->AFR[pin / 8u] =
        (GPIOA->AFR[pin / 8u] & ~(15u << af_shift)) | (af << af_shift);
    GPIOA->OTYPER &= ~(1u << pin);
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3u << mode_shift)) |
                   ((receive ? 1u : 0u) << mode_shift);
    GPIOA->MODER = (GPIOA->MODER & ~(3u << mode_shift)) | (2u << mode_shift);
}

static void init_uart(USART_TypeDef *uart, uint32_t baud, uint32_t directions) {
    uart->CR1 = 0;
    uart->CR2 = 0;
    uart->CR3 = 0;
    uart->BRR = (HSI_HZ + baud / 2u) / baud;
    uart->ICR = CLEAR_RX_ERRORS;
    uart->CR1 = USART_CR1_UE | directions;  // 8N1
}

#ifdef ESP8266_BOOT_LOG
static void service_pc_input(void) {
    uint32_t status = USART2->ISR;
    if (status & RX_ERRORS) {
        USART2->ICR = CLEAR_RX_ERRORS;
    }
    if ((status & USART_ISR_RXNE) && (uint8_t)USART2->RDR == '?') {
        // This response verifies both directions of the Nucleo virtual COM port.
        const char *message = "\r\nSTM32 boot log bridge ready. Reset the ESP8266 now.\r\n";
        for (; *message != '\0'; ++message) {
            while (!(USART2->ISR & USART_ISR_TXE)) {}
            USART2->TDR = (uint8_t)*message;
        }
    }
}
#endif

static void forward_bytes(USART_TypeDef *source, USART_TypeDef *destination,
                          UartQueue *queue) {
    // Free a slot before reading new data. Neither direction waits on the other.
    if (queue->tail != queue->head && (destination->ISR & USART_ISR_TXE)) {
        destination->TDR = queue->data[queue->tail];
        queue->tail = (queue->tail + 1u) % QUEUE_SIZE;
    }

    uint32_t status = source->ISR;
    if (status & USART_ISR_RXNE) {
        uint8_t byte = (uint8_t)source->RDR;
#ifdef ESP8266_BRIDGE_STATS
        queue->rx_bytes++;
        last_uart_tick = SysTick->VAL;
#endif
#if defined(ESP8266_BRIDGE_RTT) && defined(ESP8266_BOOT_LOG)
        // Only this mode forwards text from the ESP ROM console to RTT.
        char text = (byte == '\r' || byte == '\n' || (byte >= ' ' && byte <= '~'))
            ? (char)byte : '?';
        SEGGER_RTT_Write(0, &text, 1);
#endif
        unsigned next = (queue->head + 1u) % QUEUE_SIZE;
        if (next != queue->tail) {
            queue->data[queue->head] = byte;
            queue->head = next;
        }
#ifdef ESP8266_BRIDGE_STATS
        else {
            queue->dropped_bytes++;
        }
#endif
    }
    if (status & RX_ERRORS) {
        source->ICR = CLEAR_RX_ERRORS;
#ifdef ESP8266_BRIDGE_STATS
        queue->uart_errors++;
#endif
    }
}

int main(void) {
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) {}
    SystemCoreClockUpdate();

    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    RCC->CCIPR = (RCC->CCIPR & ~(RCC_CCIPR_USART1SEL | RCC_CCIPR_USART2SEL)) |
                 RCC_CCIPR_USART1SEL_1 | RCC_CCIPR_USART2SEL_1; // HSI16 for both USARTs.
    RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;
    (void)RCC->APB1ENR1;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;

    // USART2 goes to the Nucleo's onboard USB virtual COM port.
    configure_uart_pin(2, 7, false);  // PA2 TX, AF7
    configure_uart_pin(15, 3, true);  // PA15 RX, AF3
    // USART1 goes to the ESP8266 through the socket or crossed TX/RX jumpers.
    configure_uart_pin(10, 7, true);  // PA10 RX, AF7
    init_uart(USART2, PC_BAUD, USART_CR1_TE | USART_CR1_RE);
#ifdef ESP8266_BOOT_LOG
    init_uart(USART1, ESP_BAUD, USART_CR1_RE);
#else
    configure_uart_pin(9, 7, false);  // PA9 TX, AF7
    init_uart(USART1, ESP_BAUD, USART_CR1_TE | USART_CR1_RE);
#endif

#ifdef ESP8266_BRIDGE_RTT
    SEGGER_RTT_Init();
    SEGGER_RTT_SetFlagsUpBuffer(0, SEGGER_RTT_MODE_NO_BLOCK_SKIP);
#ifdef ESP8266_BOOT_LOG
    SEGGER_RTT_WriteString(0, "ESP8266 Boot Log ready. Reset the ESP to read its boot mode.\r\n");
#else
    SEGGER_RTT_WriteString(0, "ESP8266 upload bridge ready at 115200 baud. Start Arduino upload.\r\n");
#endif
#endif
#ifdef ESP8266_BRIDGE_STATS
    // Free-running 24-bit counter, with no interrupts.
    SysTick->LOAD = SysTick_LOAD_RELOAD_Msk;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    last_report_tick = last_uart_tick = SysTick->VAL;
#endif

    for (;;) {
#ifdef ESP8266_BOOT_LOG
        service_pc_input();
#else
        forward_bytes(USART2, USART1, &to_esp);
#endif
        forward_bytes(USART1, USART2, &to_pc);
#ifdef ESP8266_BRIDGE_STATS
        report_bridge_status();
#endif
    }
}
