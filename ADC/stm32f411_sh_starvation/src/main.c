#include "stm32f4xx.h"
#include <stdio.h>

// Проста програмна затримка (~1 мс при частоті HSI = 16 МГц)
static void delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        for (volatile uint32_t j = 0; j < 2000; j++);
    }
}

// 1. Ініціалізація USART1 (PA9 = TX, 115200 бод при тактуванні 16 МГц)
static void uart1_init(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

    // Переводимо PA9 у режим альтернативної функції (MODER = 0b10), AF7 (USART1)
    GPIOA->MODER  &= ~(3U << (9 * 2));
    GPIOA->MODER  |=  (2U << (9 * 2));
    GPIOA->AFR[1] &= ~(0xFU << ((9 - 8) * 4));
    GPIOA->AFR[1] |=  (7U   << ((9 - 8) * 4));

    // Розрахунок дільника швидкості: 16 000 000 / 115 200 = 138.88 -> 139
    USART1->BRR = 139;
    USART1->CR1 = USART_CR1_TE | USART_CR1_UE;
}

static void uart1_print(const char *str) {
    while (*str) {
        while (!(USART1->SR & USART_SR_TXE));
        USART1->DR = *str++;
    }
}

// 2. Ініціалізація ADC1 (PA0 = CH0, PA1 = CH1)
static void adc1_init(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    // Переводимо PA0 та PA1 в аналоговий режим (MODER = 0b11)
    GPIOA->MODER |= (3U << (0 * 2)) | (3U << (1 * 2));

    // Переддільник тактування АЦП: PCLK2 / 2 (16 МГц / 2 = 8 МГц)
    ADC->CCR &= ~ADC_CCR_ADCPRE;

    // Вмикаємо АЦП
    ADC1->CR2 |= ADC_CR2_ADON;
    delay_ms(1); // Час стабілізації АЦП після ввімкнення
}

/**
 * Читання одного каналу АЦП із заданим часом вибірки
 * @param channel     номер каналу АЦП (0..9)
 * @param sample_time код тривалості вибірки:
 *                    0 = 3 такти    (0.375 мкс при 8 МГц) — жорстке «голодування» S&H
 *                    7 = 480 тактів (60.0 мкс при 8 МГц)  — повний заряд C_sample
 */
static uint16_t adc1_read(uint8_t channel, uint8_t sample_time) {
    // Налаштовуємо час вибірки (біти SMPx у регістрі SMPR2)
    ADC1->SMPR2 &= ~(7U << (channel * 3));
    ADC1->SMPR2 |=  ((sample_time & 7U) << (channel * 3));

    // Обираємо канал на 1-шу позицію регулярної послідовності
    ADC1->SQR1 &= ~ADC_SQR1_L; // Довжина послідовності = 1 перетворення
    ADC1->SQR3 = (channel & 0x1FU);

    // Програмний запуск перетворення
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while (!(ADC1->SR & ADC_SR_EOC)); // Чекаємо завершення перетворення

    return (uint16_t)ADC1->DR;
}

int main(void) {
    char msg[128];

    uart1_init();
    adc1_init();

    uart1_print("\r\n--- STM32F411 S&H Capacitor Starvation Lab ---\r\n");

    while (1) {
        // Крок 1: Читаємо PA1 (опорний рівень 3.3 В або GND)
        uint16_t ch1_ref = adc1_read(1, 0);

        // Крок 2: Читаємо PA0 (дільник 1 МОм + 1 МОм) з мінімальною вибіркою (3 такти)
        uint16_t ch0_fast = adc1_read(0, 0);

        // Знову заряджаємо C_sample від PA1
        (void)adc1_read(1, 0);

        // Крок 3: Читаємо PA0 з максимальною вибіркою (480 тактів)
        uint16_t ch0_slow = adc1_read(0, 7);

        // Перерахунок у мілівольти (при Vref = 3300 мВ)
        unsigned int mv_fast = (unsigned int)((ch0_fast * 3300UL) / 4095UL);
        unsigned int mv_slow = (unsigned int)((ch0_slow * 3300UL) / 4095UL);

        snprintf(msg, sizeof(msg),
                 "CH1(Ref): %4u | CH0_FAST(3 cyc): %4u (%4u mV) | CH0_SLOW(480 cyc): %4u (%4u mV)\r\n",
                 ch1_ref, ch0_fast, mv_fast, ch0_slow, mv_slow);

        uart1_print(msg);
        delay_ms(500);
    }
}

