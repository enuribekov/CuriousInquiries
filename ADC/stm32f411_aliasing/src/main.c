#include "stm32f4xx.h"
#include <stdio.h>

// 1. Ініціалізація USART1 (PA9 = TX, 115200 бод при тактуванні HSI = 16 МГц)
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

// 2. Генератор меандра 900 Гц на піні PA6 (TIM3_CH1)
static void tim3_pwm_900hz_init(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    // Переводимо PA6 у режим альтернативної функції (AF2 = TIM3_CH1)
    GPIOA->MODER  &= ~(3U << (6 * 2));
    GPIOA->MODER  |=  (2U << (6 * 2));
    GPIOA->AFR[0] &= ~(0xFU << (6 * 4));
    GPIOA->AFR[0] |=  (2U   << (6 * 4));

    TIM3->PSC  = 16 - 1;      // 16 МГц / 16 = 1 МГц (1 тик = 1 мкс)
    TIM3->ARR  = 1111 - 1;    // Період 1111 мкс -> Частота = 900.09 Гц
    TIM3->CCR1 = 555;         // Шпаруватість 50% (меандр 0..3.3 В)

    // Режим PWM Mode 1 на каналі 1 + дозвіл виходу
    TIM3->CCMR1 |= (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;
    TIM3->CCER  |= TIM_CCER_CC1E;
    TIM3->CR1   |= TIM_CR1_CEN;
}

// 3. Таймер дискретизації 1000 Гц (TIM2 -> тригер TRGO для АЦП)
static void tim2_trgo_1000hz_init(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    TIM2->PSC = 16 - 1;       // 16 МГц / 16 = 1 МГц (1 тик = 1 мкс)
    TIM2->ARR = 1000 - 1;     // Період 1000 мкс -> f_s = 1000 Гц (межа Найквіста f_N = 500 Гц)
    TIM2->CR2 |= TIM_CR2_MMS_1; // MMS = 010: подія оновлення (Update Event) генерує TRGO
    TIM2->CR1 |= TIM_CR1_CEN;
}

// 4. АЦП1 на каналі 0 (PA0) із жорстким апаратним запуском від TIM2_TRGO
static void adc1_ext_trig_init(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    // Переводимо PA0 в аналоговий режим (MODER = 0b11)
    GPIOA->MODER |= (3U << (0 * 2));

    // Переддільник тактування АЦП: PCLK2 / 2 (8 МГц)
    ADC->CCR &= ~ADC_CCR_ADCPRE;

    // Зовнішній тригер по наростаючому фронту від TIM2_TRGO (EXTSEL = 0110, EXTEN = 01)
    ADC1->CR2 |= (6U << ADC_CR2_EXTSEL_Pos) | ADC_CR2_EXTEN_0;
    ADC1->CR2 |= ADC_CR2_EOCS; // Прапорець EOC після кожного перетворення
    ADC1->SQR1 &= ~ADC_SQR1_L; // 1 перетворення в послідовності
    ADC1->SQR3 = 0;            // Канал 0 (PA0)
    ADC1->CR2 |= ADC_CR2_ADON; // Вмикаємо АЦП
}

int main(void) {
    char msg[16];
    uint16_t sample_idx = 0;

    uart1_init();
    tim3_pwm_900hz_init();
    adc1_ext_trig_init();
    tim2_trgo_1000hz_init();

    while (1) {
        // Чекаємо завершення чергового перетворення по апаратному таймеру (рівно 1000 разів/сек)
        if (ADC1->SR & ADC_SR_EOC) {
            uint16_t raw = (uint16_t)ADC1->DR; // Читання DR автоматично скидає прапорець EOC

            // Виводимо кожну вибірку в UART (1000 рядків/сек * ~6 байт = ~60 кбіт/с -> встигає на 115200)
            // Формат: номер_відліку, значення_АЦП (зручно аналізувати і в тексті, і в Python)
            snprintf(msg, sizeof(msg), "%u\t%u\r\n", sample_idx++, raw);
            uart1_print(msg);
        }
    }
}

