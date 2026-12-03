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
    USART1->BRR = 128; /* 125000 baud, oversampling 16, 8N1 */
    USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;
    uart_tx_dma_init();
    NVIC_SetPriority(USART1_IRQn, 2); NVIC_EnableIRQ(USART1_IRQn);
    __enable_irq();
}
static void start_spi_dma(uint32_t now_ms) {
    prepare_spi_frame(&monitor, spi_dma_tx);
    DMA1_Channel2->CNDTR = FRAME_BYTES;
    DMA1_Channel3->CNDTR = FRAME_BYTES;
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
    } else if (error || (uint32_t)(now_ms - spi_dma_started_ms) >= SPI_DMA_TIMEOUT_MS) {
        stop_spi_dma();
        spi_reset(); /* Flush an incomplete transaction before the next sample. */
        monitor.valid = false;
        monitor.position_valid = false;
        monitor.previous_wire_valid = false;
        monitor.goal_transfers = 0;
        monitor.failures = ++spi_failures;
    }
}

int main(void) {
    board_init();
    uint32_t last_sample = TIM2->CNT - MAGLEV_SAMPLE_PERIOD_MS;
#if PRINT_TO_SEGGER
    uint32_t last_print_ms = TIM2->CNT - SEGGER_PRINT_PERIOD_MS;
#endif
    for (;;) {
        uint32_t now = TIM2->CNT;
        /* Check the DMA once per pass so UART processing continues during SPI. */
        service_spi_dma(now);
        service_setpoint_reply(&monitor, now);
        if (!spi_dma_active && (uint32_t)(now - last_sample) >= MAGLEV_SAMPLE_PERIOD_MS) {
            last_sample = now;
            start_spi_dma(now);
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
