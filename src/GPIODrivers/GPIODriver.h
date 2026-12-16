#ifndef GPIODRIVER_H
#define GPIODRIVER_H

#include <stdint.h>
#include "stm32l476xx.h"
#include "stdbool.h" // For bool

#include "helpers.h"
#define FAN_PIN 10     // PB10 (D6)
#define ATOMIZER_PIN 3 // PB3 (D3)
#define ATOMIZER_ON_MS 5000U  // duty cycle: mist time
#define ATOMIZER_OFF_MS 5000U // duty cycle: rest time

/* Function prototype: Initialize relay pin D6 (PB10) as a general purpose
 * output pin */
void Init_Relay(void);

// set GPIO to high if mode = true, low if false
void Set_IN2_Relay(bool mode);

/* Initialize D3 (PB3) as a general purpose output that idles high */
void Init_Atomizer(void);

// Fan usage (true = fans on, false = fans off)
void Set_Fans(bool mode);

// Enable (true) or disable (false) continuous duty-cycled misting
// (ATOMIZER_ON_MS on / ATOMIZER_OFF_MS off) until turned off.
void Set_Atomizer(bool on);

// Returns true if a timed Activate_Atomizer() pulse is currently running.
bool Atomizer_IsTimedActive(void);

// Run duty-cycled misting for duration_ms, then shut off (pin is active low).
// duration_ms = 0 stops the atomizer.
void Activate_Atomizer(uint32_t duration_ms);

// Call from the main loop to run the duty cycle
void Atomizer_Update(void);

#endif /* GPIODRIVER_H */
