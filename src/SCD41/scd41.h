#include "helpers.h"
#include "i2cDriver.h"
#include "stddef.h" // For NULL
#include "stm32l476xx.h"

#define SCD41_ADDRESS 0x62
#define INVALID_READING 0xFF

int SCD41_ReadMeasurements(float *co2, float *temp, float *rh);
void SCD41_StartPeriodicMeasurement(void);