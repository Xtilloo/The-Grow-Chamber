#include "GPIODriver.h"

// Simple function that initializes the relay GPIO pins (PA10, D2 on arduino
// connections on stm32l476)
void Init_Relay(void) {
    /* 1. Enable GPIOA for data/command pin*/
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    delay_ms(1);

    /* 2. Configure GPIO to be general purpose output */
    GPIOA->MODER &= ~(0x3 << (FAN_PIN * 2));
    GPIOA->MODER |= (0x1 << (FAN_PIN * 2)); // general purpose output
}

// set GPIO to high if mode = true, low if false
void Set_IN1_Relay(bool mode) {
    if (mode)
        GPIOA->BSRR = (1U << FAN_PIN);
    else
        GPIOA->BSRR = (1U << (FAN_PIN + 16));
}

// This function just enables/disabled the GPIO attached to the DC fan on the
// relay
void Set_Fan(bool mode) { Set_IN1_Relay(mode); }
