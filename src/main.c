#include "ILI9341.h"
#include "display.h"
#include "helpers.h"
#include "i2cDriver.h"
#include "scd41.h"
#include "spiDriver.h"
#include "stm32l476xx.h"
#include "xpt2046.h"
#include <stdio.h>

volatile uint8_t lcd_id[3];
volatile int lcd_id_ok;

int main(void) {
    enable_80mhz_clk();
    systick_init_1ms();
    configure_SPI_pins();
    SPI_Init(SPI1);

    i2c1_init_100khz_hsi16();
    LCD_Init();
    XPT2046_Init();

    LCD_FillScreen(COLOR_BLACK);

    LCD_FillRect(LCD_WIDTH - 60, LCD_HEIGHT - 60, LCD_WIDTH, LCD_HEIGHT,
                 COLOR_RED);
    LCD_DrawString(LCD_WIDTH - 60, LCD_HEIGHT - 60, "Telemetry", COLOR_GREEN,
                   COLOR_RED, 1);

    delay_ms(1000); // Wait for devices to power on

    SCD41_StartPeriodicMeasurement();

    bool SCD41_Display = false;
    uint32_t last_scd_ms = 0U;
    uint32_t last_touch_ms = 0U;
    bool first_scd_read = true;

    // Main loop
    while (1) {
        uint32_t now = millis();

        if (XPT2046_TouchPending()) {
            if ((now - last_touch_ms) >= 150U) {
                uint16_t raw_x = 0U;
                uint16_t raw_y = 0U;
                if (XPT2046_ReadRaw(&raw_x, &raw_y)) {
                    uint16_t px = 0U;
                    uint16_t py = 0U;
                    XPT2046_MapPoint(raw_x, raw_y, &px, &py);

                    // Draw a 5x5 red dot at the mapped touch position
                    uint16_t dx = (px >= 2U) ? (px - 2U) : 0U;
                    uint16_t dy = (py >= 2U) ? (py - 2U) : 0U;
                    if (dx > LCD_WIDTH - 5U) {
                        dx = LCD_WIDTH - 5U;
                    }
                    if (dy > LCD_HEIGHT - 5U) {
                        dy = LCD_HEIGHT - 5U;
                    }

                    LCD_FillRect(dx, dy, 5, 5, COLOR_RED);
                    // Here, we would perform some logic based
                    // on the location of the touch
                    // Example
                    if ((LCD_WIDTH - 60 <= dx && dx <= LCD_WIDTH) &&
                        (LCD_HEIGHT - 60 <= dy && dy <= LCD_HEIGHT)) {
                        SCD41_Display = ~SCD41_Display;
                        delay_ms(50);
                    }

                    last_touch_ms = now;
                }
            } else {
                XPT2046_ClearPending();
            }
        }

        if (SCD41_Display && (first_scd_read || (now - last_scd_ms) >= 5000U)) {
            SCD41_DisplayStats();
            last_scd_ms = now;
            first_scd_read = false;
        } else if (!SCD41_Display) {
            SCD41_ClearStats();
        }
    }
    return 0;
}

void SystemInit(void) {
    SCB->CPACR |= (0xFU << 20); // Enable FPU (CP10 and CP11 full access)
    __DSB();
    __ISB();
}