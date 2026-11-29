#include "i2cDriver.h"
// Enable GPIO and I2C clocks
// Configure SCL and SDA as open drain
// Configure timing
// Enable the peripheral and drive transfers
void i2c1_init_100khz_hsi16(void) {
    /* 1. Enable HSI16 and select it for I2C1 */
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {
    }
    RCC->CCIPR &= ~RCC_CCIPR_I2C1SEL;
    RCC->CCIPR |= (2U << 12); /* HSI16 */

    /* 2. Enable GPIOB and I2C1 clocks */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;

    /* 3. Configure PB8 (SCL) and PB9 (SDA) as AF4, Open-Drain */
    // Configure GPIOB8 to be an alternate function pin (page 303 in ref manual)
    GPIOB->MODER &= ~(0x3 << (8 * 2)); // Clear the bits we are about to change
                                       // (page 303 in reference manual)
    GPIOB->MODER |=
        (0x2 << (8 * 2)); // Set pin configuration to alternate function

    // Configure GPIOB8's alternate function as I2C (page 308 of ref manual and
    // 89 of datasheet)
    GPIOB->AFR[1] &=
        ~(0xF << (0 * 4)); // Clear the alternate function select bits
    GPIOB->AFR[1] |= (0x4 << (0 * 4)); // Set the alternate function to I2C

    // Configure GPIOB8 as open drain (page 304 of reference manual)
    GPIOB->OTYPER &= ~(0x1 << (8 * 1)); // clear pin 8's values
    GPIOB->OTYPER |= (0x1 << (8 * 1));  // Set pin 8 to open drain

    // Configure GPIOB8 as pull up
    GPIOB->PUPDR &= ~(0x3 << (8 * 2)); // clear pin 8's pupdr bits
    GPIOB->PUPDR |= (0x1 << (8 * 2));  // set pin 8's pupdr bits to pull up

    // Configure GPIOB9 to be an alternate function pin (page 303 in ref manual)
    GPIOB->MODER &= ~(0x3 << (9 * 2)); // Clear the bits we are about to change
                                       // (page 303 in reference manual)
    GPIOB->MODER |=
        (0x2 << (9 * 2)); // Set pin configuration to alternate function

    // Configure GPIOB9's alternate function as I2C (page 308 of ref manual and
    // 89 of datasheet)
    GPIOB->AFR[1] &=
        ~(0xF << (1 * 4)); // Clear the alternate function select bits
    GPIOB->AFR[1] |= (0x4 << (1 * 4)); // Set the alternate function to I2C

    // Configure GPIOB9 as open drain (page 304 of reference manual)
    GPIOB->OTYPER &= ~(0x1 << (9 * 1)); // clear pin 8's values
    GPIOB->OTYPER |= (0x1 << (9 * 1));  // Set pin 8 to open drain

    // Configure GPIOB9 as pull up
    GPIOB->PUPDR &= ~(0x3 << (9 * 2)); // clear pin 8's pupdr bits
    GPIOB->PUPDR |= (0x1 << (9 * 2));  // set pin 8's pupdr bits to pull up

    /* 4. Disable I2C1 before configuring timing */
    I2C1->CR1 &= ~I2C_CR1_PE; // (Page 1316-18 in ref manual)

    /* 5. Set TIMINGR (page 1324 in ref manual) */
    I2C1->TIMINGR = (0x3U << (7 * 4)) |  // Prescaler
                    (0x4U << (5 * 4)) |  // SCLDEL
                    (0x2U << (4 * 4)) |  // SDADEL
                    (0x0FU << (2 * 4)) | // SCLH
                    (0x13U << (0 * 4));  // SCLL

    /* 6. Enable I2C1 */
    I2C1->CR1 |= I2C_CR1_PE; // (Page 1316-18 in ref manual)
}

static void I2C_HandleNack(I2C_TypeDef *I2Cx) {
    // Hardware automatically generates a STOP on NACK in master mode; wait for
    // it, clear NACKF & STOPF, and flush any pending byte in TXDR.
    while ((I2Cx->ISR & I2C_ISR_STOPF) == 0)
        ;
    I2Cx->ICR = I2C_ICR_NACKCF | I2C_ICR_STOPCF;
    I2Cx->ISR |= I2C_ISR_TXE;
}

int8_t I2C_SendData(I2C_TypeDef *I2Cx, uint8_t slaveAddress, uint8_t *data,
                    uint8_t size) {

    int i;
    if (size <= 0 || data == NULL) {
        return -1;
    }

    I2C_WaitLineIdle(I2Cx);

    I2C_Start(I2Cx, slaveAddress, size, WRITE_TO_SLAVE);

    // Iterate over all the bytes in *data, send them
    for (i = 0; i < size; i++) {
        // Wait for TXIS (ready for next byte) or NACKF (slave NACKed)
        while ((I2Cx->ISR & (I2C_ISR_TXIS | I2C_ISR_NACKF)) == 0)
            ;

        if ((I2Cx->ISR & I2C_ISR_NACKF) != 0) {
            I2C_HandleNack(I2Cx);
            return -1;
        }

        // TXIS is cleared by writing to the TXDR register
        I2Cx->TXDR = data[i] & I2C_TXDR_TXDATA;
    }

    // Wait until TC flag is set or NACKF occurs on the final byte
    while ((I2Cx->ISR & (I2C_ISR_TC | I2C_ISR_NACKF)) == 0)
        ;

    if ((I2Cx->ISR & I2C_ISR_NACKF) != 0) {
        I2C_HandleNack(I2Cx);
        return -1;
    }

    I2C_Stop(I2Cx);

    return 0;
}

int8_t I2C_ReceiveData(I2C_TypeDef *I2Cx, uint8_t slaveAddress, uint8_t *data,
                       uint8_t size) {
    int i;
    if (size <= 0 || data == NULL) {
        return -1;
    }

    I2C_WaitLineIdle(I2Cx);

    I2C_Start(I2Cx, slaveAddress, size, READ_FROM_SLAVE);

    for (i = 0; i < size; i++) {
        // Wait for RXNE (byte received) or NACKF (slave NACKed address)
        while ((I2Cx->ISR & (I2C_ISR_RXNE | I2C_ISR_NACKF)) == 0)
            ;

        if ((I2Cx->ISR & I2C_ISR_NACKF) != 0) {
            I2C_HandleNack(I2Cx);
            return -1;
        }

        data[i] = I2Cx->RXDR & I2C_RXDR_RXDATA;
    }

    while ((I2Cx->ISR & I2C_ISR_TC) == 0)
        ;

    I2C_Stop(I2Cx);
    return 0;
}

void I2C_Start(I2C_TypeDef *I2Cx, uint32_t deviceAddress, uint8_t size,
               uint8_t direction) {
    // Direction = 0: Master requests a write transfer
    // Direction = 1: Master requests a read transfer

    uint32_t tmpreg = I2Cx->CR2;

    tmpreg &= (uint32_t)~((uint32_t)(I2C_CR2_SADD | I2C_CR2_NBYTES) |
                          I2C_CR2_RELOAD | I2C_CR2_AUTOEND | I2C_CR2_RD_WRN |
                          I2C_CR2_START | I2C_CR2_STOP);

    if (direction == READ_FROM_SLAVE) {
        tmpreg |= I2C_CR2_RD_WRN;
    } else {
        tmpreg &= ~I2C_CR2_RD_WRN;
    }

    tmpreg |= (uint32_t)((((uint32_t)deviceAddress << 1) & I2C_CR2_SADD) |
                         (((uint32_t)size << 16) & I2C_CR2_NBYTES));

    tmpreg |= I2C_CR2_START;
    I2Cx->CR2 = tmpreg;
}

void I2C_Stop(I2C_TypeDef *I2Cx) {
    I2Cx->CR2 |= I2C_CR2_STOP;

    while ((I2Cx->ISR & I2C_ISR_STOPF) == 0)
        ;
    I2Cx->ICR |= I2C_ICR_STOPCF;
}

void I2C_WaitLineIdle(I2C_TypeDef *I2Cx) {
    // If busy, wait
    while ((I2Cx->ISR & I2C_ISR_BUSY) == I2C_ISR_BUSY)
        ;
}