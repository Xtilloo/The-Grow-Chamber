#include "xpt2046.h"

static volatile bool touch_pending = false;

static void XPT2046_CS_Low(void) { GPIOA->BSRR = GPIO_BSRR_BR8; }

static void XPT2046_CS_High(void) { GPIOA->BSRR = GPIO_BSRR_BS8; }

// Guarantees >= 250 ns at 80 MHz for tCSS (>= 100 ns) and tTR (<= 200 ns).
static void XPT2046_ShortDelay(void) {
    for (volatile uint32_t i = 0; i < 24U; i++) {
        __NOP();
    }
}

// Performs one 24-clock (3-byte) transfer. Uses 0x00 TX padding so DIN stays
// low during read clocks (avoids triggering a false Start bit on the XPT2046).
static uint16_t XPT2046_ReadChannel(uint8_t cmd) {
    const uint8_t tx[3] = {cmd, 0x00U, 0x00U};
    uint8_t rx[3] = {0U, 0U, 0U};

    SPI_Transfer(SPI1, tx, rx, 3);

    // Figure 12: 1 BUSY bit (rx[1] bit 7), 12 data bits, 3 trailing zeros.
    return (uint16_t)(((((uint16_t)rx[1] << 8) | rx[2]) >> 3) & 0x0FFFU);
}

// Insertion sort for small sample arrays to pick the median sample.
static uint16_t XPT2046_Median(uint16_t *arr, uint32_t n) {
    for (uint32_t i = 1U; i < n; i++) {
        uint16_t key = arr[i];
        uint32_t j = i;
        while (j > 0U && arr[j - 1U] > key) {
            arr[j] = arr[j - 1U];
            j--;
        }
        arr[j] = key;
    }
    return arr[n / 2U];
}

void XPT2046_Init(void) {
    /* 1. Enable GPIOA and SYSCFG clocks */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR; // Read-back to ensure clock enable completes

    /* 2. Configure PA8 (D7, T_CS) as GPO, High speed, idle HIGH */
    GPIOA->MODER &= ~(0x3U << (XPT2046_CS_PIN * 2U));
    GPIOA->MODER |= (0x1U << (XPT2046_CS_PIN * 2U));
    GPIOA->OSPEEDR &= ~(0x3U << (XPT2046_CS_PIN * 2U));
    GPIOA->OSPEEDR |= (0x2U << (XPT2046_CS_PIN * 2U));
    XPT2046_CS_High();

    /* 3. Configure PA9 (D8, T_IRQ) as floating input (no STM32 pull-up;
     *    XPT2046 has an internal ~50 kOhm pull-up on PENIRQ). */
    GPIOA->MODER &= ~(0x3U << (XPT2046_IRQ_PIN * 2U));
    GPIOA->PUPDR &= ~(0x3U << (XPT2046_IRQ_PIN * 2U));

    /* 4. Send dummy conversion with PD1=0, PD0=0 to turn off internal VREF
     *    and arm PENIRQ (datasheet p. 15). */
    SPI_CS_High();                        // Ensure ILI9341 CS1 is deasserted
    SPI_SetBaudRate(SPI1, SPI_BR_DIV256); // 312.5 kHz @ 80 MHz PCLK2
    XPT2046_CS_Low();
    XPT2046_ShortDelay();
    (void)XPT2046_ReadChannel(XPT2046_CMD_X);
    XPT2046_CS_High();
    XPT2046_ShortDelay();
    SPI_SetBaudRate(SPI1, SPI_LCD_BR); // Restore LCD clock for ILI9341

    /* 5. Configure EXTI9 for PA9 falling-edge interrupt */
    SYSCFG->EXTICR[2] =
        (SYSCFG->EXTICR[2] & ~SYSCFG_EXTICR3_EXTI9) | SYSCFG_EXTICR3_EXTI9_PA;
    EXTI->FTSR1 |= EXTI_FTSR1_FT9;  // Trigger on falling edge (touch press)
    EXTI->RTSR1 &= ~EXTI_RTSR1_RT9; // Ignore rising edge
    EXTI->PR1 = EXTI_PR1_PIF9;      // Clear any stale pending flag
    touch_pending = false;
    EXTI->IMR1 |= EXTI_IMR1_IM9; // Unmask EXTI9

    NVIC_SetPriority(EXTI9_5_IRQn, 2);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
}

bool XPT2046_IsPressed(void) { return (GPIOA->IDR & GPIO_IDR_ID9) == 0U; }

bool XPT2046_TouchPending(void) { return touch_pending; }

void XPT2046_ClearPending(void) { touch_pending = false; }

bool XPT2046_ReadRaw(uint16_t *raw_x, uint16_t *raw_y) {
    if (raw_x == NULL || raw_y == NULL) {
        return false;
    }

    // 1. Mask EXTI9 so internal PENIRQ transitions during conversion do not
    //    fire false interrupts (datasheet p. 25).
    EXTI->IMR1 &= ~EXTI_IMR1_IM9;

    // Abort cleanly if the screen is no longer pressed
    if (!XPT2046_IsPressed()) {
        touch_pending = false;
        EXTI->PR1 = EXTI_PR1_PIF9;
        EXTI->IMR1 |= EXTI_IMR1_IM9;
        return false;
    }

    // 2. Ensure ILI9341 CS1 is HIGH and drop SPI1 to 312.5 kHz (gives ample
    //    acquisition time and DOUT edge settling for the 250 uA driver)
    SPI_CS_High();
    SPI_SetBaudRate(SPI1, SPI_BR_DIV256);

    // 3. Select XPT2046 (CS2 LOW)
    XPT2046_CS_Low();
    XPT2046_ShortDelay();

    // 4. Grouped X burst then Y burst with drivers held ON (PD0=1, Option 2
    //    on datasheet p.17-18) so panel capacitance settles without X/Y bleed.
    //    The final Y read uses PD0=0 (0x90) to power down & re-enable PENIRQ.
    uint16_t xs[XPT2046_SAMPLES];
    uint16_t ys[XPT2046_SAMPLES];

    (void)XPT2046_ReadChannel(XPT2046_CMD_X_ON);
    (void)XPT2046_ReadChannel(XPT2046_CMD_X_ON);
    for (uint32_t i = 0U; i < XPT2046_SAMPLES; i++) {
        xs[i] = XPT2046_ReadChannel(XPT2046_CMD_X_ON);
    }

    (void)XPT2046_ReadChannel(XPT2046_CMD_Y_ON);
    (void)XPT2046_ReadChannel(XPT2046_CMD_Y_ON);
    for (uint32_t i = 0U; i < XPT2046_SAMPLES; i++) {
        uint8_t cmd =
            (i == (XPT2046_SAMPLES - 1U)) ? XPT2046_CMD_Y : XPT2046_CMD_Y_ON;
        ys[i] = XPT2046_ReadChannel(cmd);
    }

    // 5. Deselect XPT2046 (CS2 HIGH) and restore SPI1 clock for ILI9341
    XPT2046_CS_High();
    XPT2046_ShortDelay();
    SPI_SetBaudRate(SPI1, SPI_LCD_BR);

    // 6. Clear spurious pending EXTI flag + software flag and unmask EXTI9
    EXTI->PR1 = EXTI_PR1_PIF9;
    touch_pending = false;
    EXTI->IMR1 |= EXTI_IMR1_IM9;

    uint16_t med_x = XPT2046_Median(xs, XPT2046_SAMPLES);
    uint16_t med_y = XPT2046_Median(ys, XPT2046_SAMPLES);

    // Reject open-circuit / rail readings
    if (med_x == 0U || med_x >= 4095U || med_y == 0U || med_y >= 4095U) {
        return false;
    }

    *raw_x = med_x;
    *raw_y = med_y;
    return true;
}

static uint16_t map_clamped(uint16_t val, uint16_t in_min, uint16_t in_max,
                            uint16_t out_max, bool invert) {
    if (val <= in_min) {
        val = in_min;
    } else if (val >= in_max) {
        val = in_max;
    }
    uint32_t scaled =
        ((uint32_t)(val - in_min) * (uint32_t)out_max) / (in_max - in_min);
    if (invert) {
        scaled = (uint32_t)out_max - scaled;
    }
    return (uint16_t)scaled;
}

void XPT2046_MapPoint(uint16_t raw_x, uint16_t raw_y, uint16_t *x,
                      uint16_t *y) {
    if (x == NULL || y == NULL) {
        return;
    }

    uint16_t rx = XPT2046_SWAP_XY ? raw_y : raw_x;
    uint16_t ry = XPT2046_SWAP_XY ? raw_x : raw_y;

    *x = map_clamped(rx, XPT2046_X_MIN, XPT2046_X_MAX, LCD_WIDTH - 1U,
                     XPT2046_INVERT_X != 0);
    *y = map_clamped(ry, XPT2046_Y_MIN, XPT2046_Y_MAX, LCD_HEIGHT - 1U,
                     XPT2046_INVERT_Y != 0);
}

bool XPT2046_ReadPoint(uint16_t *x, uint16_t *y) {
    if (x == NULL || y == NULL) {
        return false;
    }

    uint16_t raw_x = 0U;
    uint16_t raw_y = 0U;
    if (!XPT2046_ReadRaw(&raw_x, &raw_y)) {
        return false;
    }

    XPT2046_MapPoint(raw_x, raw_y, x, y);
    return true;
}

void EXTI9_5_IRQHandler(void) {
    if (EXTI->PR1 & EXTI_PR1_PIF9) {
        EXTI->PR1 = EXTI_PR1_PIF9; // Write 1 to clear pending bit
        touch_pending = true;
    }
}

int XPT2046_GetTouchPosition(uint16_t *x, uint16_t *y) {
    if (XPT2046_ReadPoint(x, y)) {
        return 0;
    }
    return -1;
}
