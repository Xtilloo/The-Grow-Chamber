#include "stddef.h" // For NULL
#include "stm32l476xx.h"

#define READ_FROM_SLAVE 1
#define WRITE_TO_SLAVE 0

void i2c1_init_100khz_hsi16(void);
int8_t I2C_SendData(I2C_TypeDef *I2Cx, uint8_t slaveAddress, uint8_t *data,
                    uint8_t size);
int8_t I2C_ReceiveData(I2C_TypeDef *I2Cx, uint8_t slaveAddress, uint8_t *data,
                       uint8_t size);
void I2C_Start(I2C_TypeDef *I2Cx, uint32_t deviceAddress, uint8_t size,
               uint8_t direction);
void I2C_Stop(I2C_TypeDef *I2Cx);
void I2C_WaitLineIdle(I2C_TypeDef *I2Cx);