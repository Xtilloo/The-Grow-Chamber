#include "stm32l476xx.h"
#include "helpers.h"

#define VOLTAGE_AIR 2.68 // 2.68 V was measured for dry air
#define VOLTAGE_WATER 1.1 // 1.1 V was measured for water

void Init_ADC_A0(void);
uint16_t Read_ADC_A0(void) ;
float Get_Voltage_CSMS();
float Get_Soil_Moisture_Percent_CSMS();