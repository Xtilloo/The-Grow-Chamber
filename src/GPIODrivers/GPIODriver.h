#ifndef GPIODRIVER_H
#define GPIODRIVER_H

#include <stdint.h>
#include "stm32l476xx.h"
#include "stdbool.h" // For bool

#include "helpers.h"
#define FAN_PIN 10

/* Function prototype: Initialize D2 pin as a general purpose output pin */
void Init_Relay(void);

// set GPIO to high if mode = true, low if false
void Set_IN1_Relay(bool mode);

// Fan usage
void Set_Fan(bool mode);

#endif /* GPIODRIVER_H */
