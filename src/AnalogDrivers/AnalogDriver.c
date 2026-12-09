#include "AnalogDriver.h"

#include "stm32l476xx.h"

void Init_ADC_A0(void) {
    /* 1. Enable GPIOA and ADC peripheral clocks */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->AHB2ENR |= RCC_AHB2ENR_ADCEN;

    /* 2. Configure PA0 (A0) as Analog mode (MODER = 0b11) and disable pull-ups
     */
    GPIOA->MODER |= (0x3U << (0 * 2));
    GPIOA->PUPDR &= ~(0x3U << (0 * 2));

    /* 3. Connect PA0 analog switch to ADC input (required on STM32L4) */
    GPIOA->ASCR |= GPIO_ASCR_ASC0;

    /* 4. Exit Deep-Power-Down mode and enable ADC voltage regulator */
    ADC1->CR &= ~ADC_CR_DEEPPWD;
    ADC1->CR |= ADC_CR_ADVREGEN;
    delay_ms(1); // Regulator startup time is ~20us; 1ms is plenty safe

    /* 5. Select ADC clock source (Synchronous HCLK/1 or HCLK/2) */
    ADC123_COMMON->CCR &= ~ADC_CCR_CKMODE;
    ADC123_COMMON->CCR |=
        ADC_CCR_CKMODE_1; // HCLK / 2 (works with any AHB prescaler)

    /* 6. Run single-ended ADC calibration before enabling */
    ADC1->CR &= ~ADC_CR_ADCALDIF;
    ADC1->CR |= ADC_CR_ADCAL;
    while (ADC1->CR & ADC_CR_ADCAL)
        ; // Wait for calibration to finish

    /* 7. Configure regular sequence: 1 conversion, Channel 5 (PA0) */
    ADC1->SQR1 &= ~ADC_SQR1_L; // 0 = 1 conversion in sequence
    ADC1->SQR1 &= ~ADC_SQR1_SQ1;
    ADC1->SQR1 |= (ADC_SQR1_SQ1_2 | ADC_SQR1_SQ1_0); // 4 + 1 = Channel 5 (PA0)

    /* 8. Set sampling time for Channel 5 (e.g., 47.5 ADC cycles for stable
     * reads) */
    ADC1->SMPR1 &= ~ADC_SMPR1_SMP5;
    ADC1->SMPR1 |= (ADC_SMPR1_SMP5_2);

    /* 9. Enable ADC1 and wait until ready */
    ADC1->ISR |= ADC_ISR_ADRDY; // Clear ADRDY flag by writing 1
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY))
        ;
}

uint16_t Read_ADC_A0(void) {
    ADC1->CR |= ADC_CR_ADSTART; // Start conversion
    while (!(ADC1->ISR & ADC_ISR_EOC))
        ;                        // Wait for End of Conversion
    return (uint16_t)(ADC1->DR); // Return 12-bit result (0 to 4095)
}

// dry air was measured as 2.68 V
// water was measured as 1.1 V
float Get_Voltage_CSMS() { return (Read_ADC_A0() * 3.3f) / 4095.0f; }

float Get_Soil_Moisture_Percent_CSMS() {
    float voltage = Get_Voltage_CSMS();

    float moisture =
        ((voltage - VOLTAGE_AIR) / (VOLTAGE_WATER - VOLTAGE_AIR)) * 100;

    // Bound measurements at 0% and 100%
    if (moisture > 100) {
        moisture = 100;
    }

    if (moisture < 0) {
        moisture = 0;
    }

    return moisture;
}
