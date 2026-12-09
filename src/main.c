#include "AnalogDriver.h"
#include "GPIODriver.h"
#include "GPIODrivers/GPIODriver.h"
#include "ILI9341.h"
#include "ILI9341/ILI9341.h"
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
bool telemetryPage = true;
bool fan_state = false;

// Config page buttons
#define MIST_BTN_X 20
#define MIST_BTN_Y 40
#define MIST_BTN_W 100
#define MIST_BTN_H 40
#define MIST_TEST_MS 3000U

#define FAN_BTN_X 140
#define FAN_BTN_Y 40
#define FAN_BTN_W 100
#define FAN_BTN_H 40

static void drawMistButton(void) {
    LCD_FillRect(MIST_BTN_X, MIST_BTN_Y, MIST_BTN_W, MIST_BTN_H, COLOR_BLUE);
    LCD_DrawString(MIST_BTN_X + 28, MIST_BTN_Y + 14, "MIST", COLOR_WHITE,
                   COLOR_BLUE, 2);
}

static void drawFanButton(void) {
    LCD_FillRect(FAN_BTN_X, FAN_BTN_Y, FAN_BTN_W, FAN_BTN_H, COLOR_MAGENTA);
    LCD_DrawString(FAN_BTN_X + 34, FAN_BTN_Y + 14, "FAN", COLOR_WHITE,
                   COLOR_MAGENTA, 2);
}

void resetTelemetryPage() {
    LCD_FillScreen(COLOR_BLACK);

    LCD_DrawString(LCD_WIDTH - 85, LCD_HEIGHT - 18, "Page: ", COLOR_WHITE,
                   COLOR_BLACK, 1);
    LCD_FillRect(LCD_WIDTH - 50, LCD_HEIGHT - 30, LCD_WIDTH, LCD_HEIGHT,
                 COLOR_GREEN);
    LCD_DrawString(LCD_WIDTH - 40, LCD_HEIGHT - 18, "Telem", COLOR_WHITE,
                   COLOR_GREEN, 1);
}

// if telemetryPage = true: handle things for telemetry page
// if telemetryPage = false: handle things for configuration page
void handleTouch(uint16_t x, uint16_t y) {
    if ((LCD_WIDTH - 80 <= x) && (x <= LCD_WIDTH) && (LCD_HEIGHT - 80 <= y) &&
        (y <= LCD_HEIGHT)) {
        telemetryPage = !telemetryPage;
        LCD_FillScreen(COLOR_BLACK);
        if (telemetryPage) {
            // Make the "Telem" button
            LCD_DrawString(LCD_WIDTH - 85, LCD_HEIGHT - 18,
                           "Page: ", COLOR_WHITE, COLOR_BLACK, 1);
            LCD_FillRect(LCD_WIDTH - 50, LCD_HEIGHT - 30, LCD_WIDTH, LCD_HEIGHT,
                         COLOR_GREEN);

            LCD_DrawString(LCD_WIDTH - 40, LCD_HEIGHT - 18, "Telem",
                           COLOR_WHITE, COLOR_GREEN, 1);
        } else {
            // Make the "Config" button
            LCD_DrawString(LCD_WIDTH - 85, LCD_HEIGHT - 18,
                           "Page: ", COLOR_WHITE, COLOR_BLACK, 1);
            LCD_FillRect(LCD_WIDTH - 50, LCD_HEIGHT - 30, LCD_WIDTH, LCD_HEIGHT,
                         COLOR_RED);
            LCD_DrawString(LCD_WIDTH - 40, LCD_HEIGHT - 18, "Config",
                           COLOR_WHITE, COLOR_RED, 1);
            drawMistButton();
            drawFanButton();
        }
    } else if (!telemetryPage && x >= MIST_BTN_X &&
               x <= (MIST_BTN_X + MIST_BTN_W) && y >= MIST_BTN_Y &&
               y <= (MIST_BTN_Y + MIST_BTN_H)) {
        Activate_Atomizer(MIST_TEST_MS);
    } else if (!telemetryPage && x >= FAN_BTN_X &&
               x <= (FAN_BTN_X + FAN_BTN_W) && y >= MIST_BTN_Y &&
               y <= (FAN_BTN_Y + FAN_BTN_H)) {
        fan_state = !fan_state;
        Set_Fan(fan_state);
    }
}

int main(void) {
    enable_80mhz_clk();
    systick_init_1ms();
    configure_SPI_pins();
    SPI_Init(SPI1);

    i2c1_init_100khz_hsi16();
    LCD_Init();
    XPT2046_Init();

    resetTelemetryPage();

    Init_Relay();

    Init_ADC_A0();

    Init_Atomizer();

    delay_ms(1000); // Wait for devices to power on

    SCD41_StartPeriodicMeasurement();

    uint32_t last_scd_ms = 0U;
    uint32_t last_touch_ms = 0U;

    uint16_t x;
    uint16_t y;

    Activate_Atomizer(1000U); // 1 s of misting

    // Main loop
    while (1) {
        uint32_t now = millis();

        Atomizer_Update();

        // Check if there was a touch interrupt
        if (XPT2046_TouchPending()) {
            // Check if it has been 150ms since the last touch was detected
            if ((now - last_touch_ms) >= 150U) {
                x = 0;
                y = 0;

                XPT2046_GetTouchPosition(&x, &y);

                handleTouch(x, y);

                last_touch_ms = now;

            } else {
                XPT2046_ClearPending();
            }
        }

        if (telemetryPage) {
            if ((now - last_scd_ms) >= 5000) {
                // It has been 5 seconds since we last displayed data
                last_scd_ms = now;
                DisplayTelemetry();
            }
        } else {
            LCD_DrawString(20, LCD_HEIGHT / 2,
                           "This is some configuration input", COLOR_WHITE,
                           COLOR_BLACK, 1);
        }
    }
    return 0;
}

void SystemInit(void) {
    SCB->CPACR |= (0xFU << 20); // Enable FPU (CP10 and CP11 full access)
    __DSB();
    __ISB();
}
