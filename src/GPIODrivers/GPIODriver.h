#ifndef GPIODRIVER_H
#define GPIODRIVER_H

#include <stdint.h>
#include "stm32l476xx.h"
#include "stdbool.h" // For bool

#include "helpers.h"
#define FAN_PIN 10 // PA10
#define ATOMIZER_PIN 3 // PB3
#define ATOMIZER_ON_MS 5000U  // duty cycle: mist time
#define ATOMIZER_OFF_MS 5000U // duty cycle: rest time

/* Function prototype: Initialize D2 pin as a general purpose output pin */
void Init_Relay(void);

// set GPIO to high if mode = true, low if false
void Set_IN1_Relay(bool mode);

/* Initialize D3 (PB3) as a general purpose output that idles high */
void Init_Atomizer(void);

// Fan usage
void Set_Fan(bool mode);

// Run duty-cycled misting for duration_ms, then shut off (pin is active low).
// duration_ms = 0 stops the atomizer.
void Activate_Atomizer(uint32_t duration_ms);

// Call from the main loop to run the duty cycle
void Atomizer_Update(void);

#endif /* GPIODRIVER_H */
