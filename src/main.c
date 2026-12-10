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
bool intake_fan_state = false;
bool exhaust_fan_state = false;

// Config page buttons
#define MIST_BTN_X 20
#define MIST_BTN_Y 20
#define MIST_BTN_W 100
#define MIST_BTN_H 40
#define MIST_TEST_MS 30000U

#define INTAKE_FAN_BTN_X 140
#define INTAKE_FAN_BTN_Y 20
#define INTAKE_FAN_BTN_W 100
#define INTAKE_FAN_BTN_H 40

#define EXHAUST_FAN_BTN_X 140
#define EXHAUST_FAN_BTN_Y 70
#define EXHAUST_FAN_BTN_W 100
#define EXHAUST_FAN_BTN_H 40

// Config page target setpoint row layout (y increases bottom -> top)
#define SETPOINT_LABEL_X 12U
#define SETPOINT_VAL_X 56U
#define SETPOINT_UP_X 122U
#define SETPOINT_DOWN_X 176U
#define SETPOINT_BTN_W 44U
#define SETPOINT_BTN_H 36U

typedef struct {
    const char *label;
    const char *unit;
    int value;
    int min_val;
    int max_val;
    int step;
    uint16_t y;
} ConfigSetpoint;

ConfigSetpoint rh_setpoint = {
    .label = "RH:",
    .unit = "%",
    .value = 90,
    .min_val = 0,
    .max_val = 100,
    .step = 1,
    .y = 175U,
};

static void drawArrowButton(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                            bool up, uint16_t bg, uint16_t fg) {
    LCD_FillRect(x, y, w, h, bg);

    uint16_t cx = x + (w / 2U);
    uint16_t arrow_h = 12U;
    uint16_t y_bot = y + ((h - arrow_h) / 2U);
    uint16_t y_top = y_bot + arrow_h - 1U;

    for (uint16_t i = 0U; i < arrow_h; i++) {
        uint16_t line_y = up ? (y_top - i) : (y_bot + i);
        LCD_DrawHLine(cx - i, line_y, (uint16_t)(2U * i + 1U), fg);
    }
}

static void drawSetpointValue(const ConfigSetpoint *sp) {
    char buf[12];
    snprintf(buf, sizeof(buf), "%3d%s", sp->value, sp->unit);
    LCD_DrawString(SETPOINT_VAL_X, sp->y + 10U, buf, COLOR_WHITE, COLOR_BLACK,
                   2);
}

static void drawSetpointControl(const ConfigSetpoint *sp) {
    LCD_DrawString(SETPOINT_LABEL_X, sp->y + 10U, sp->label, COLOR_CYAN,
                   COLOR_BLACK, 2);
    drawSetpointValue(sp);
    drawArrowButton(SETPOINT_UP_X, sp->y, SETPOINT_BTN_W, SETPOINT_BTN_H, true,
                    COLOR_GREEN, COLOR_BLACK);
    drawArrowButton(SETPOINT_DOWN_X, sp->y, SETPOINT_BTN_W, SETPOINT_BTN_H,
                    false, COLOR_RED, COLOR_WHITE);
}

static bool handleSetpointTouch(ConfigSetpoint *sp, uint16_t x, uint16_t y) {
    if (y < sp->y || y > (sp->y + SETPOINT_BTN_H)) {
        return false;
    }

    if (x >= SETPOINT_UP_X && x <= (SETPOINT_UP_X + SETPOINT_BTN_W)) {
        if (sp->value + sp->step <= sp->max_val) {
            sp->value += sp->step;
        } else {
            sp->value = sp->max_val;
        }
        drawSetpointValue(sp);
        return true;
    }

    if (x >= SETPOINT_DOWN_X && x <= (SETPOINT_DOWN_X + SETPOINT_BTN_W)) {
        if (sp->value - sp->step >= sp->min_val) {
            sp->value -= sp->step;
        } else {
            sp->value = sp->min_val;
        }
        drawSetpointValue(sp);
        return true;
    }

    return false;
}

static void drawMistButton(void) {
    LCD_FillRect(MIST_BTN_X, MIST_BTN_Y, MIST_BTN_W, MIST_BTN_H, COLOR_BLUE);
    LCD_DrawString(MIST_BTN_X + 28, MIST_BTN_Y + 14, "MIST", COLOR_WHITE,
                   COLOR_BLUE, 2);
}

static void drawIntakeFanButton(void) {
    LCD_FillRect(INTAKE_FAN_BTN_X, INTAKE_FAN_BTN_Y, INTAKE_FAN_BTN_W,
                 INTAKE_FAN_BTN_H, COLOR_MAGENTA);
    LCD_DrawString(INTAKE_FAN_BTN_X + 14, INTAKE_FAN_BTN_Y + 14, "INTAKE",
                   COLOR_WHITE, COLOR_MAGENTA, 2);
}

static void drawExhaustFanButton(void) {
    LCD_FillRect(EXHAUST_FAN_BTN_X, EXHAUST_FAN_BTN_Y, EXHAUST_FAN_BTN_W,
                 EXHAUST_FAN_BTN_H, COLOR_CYAN);
    LCD_DrawString(EXHAUST_FAN_BTN_X + 8, EXHAUST_FAN_BTN_Y + 14, "EXHAUST",
                   COLOR_BLACK, COLOR_CYAN, 2);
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
            drawSetpointControl(&rh_setpoint);
            drawMistButton();
            drawIntakeFanButton();
            drawExhaustFanButton();
        }
    } else if (!telemetryPage && handleSetpointTouch(&rh_setpoint, x, y)) {
        // RH setpoint updated
    } else if (!telemetryPage && x >= MIST_BTN_X &&
               x <= (MIST_BTN_X + MIST_BTN_W) && y >= MIST_BTN_Y &&
               y <= (MIST_BTN_Y + MIST_BTN_H)) {
        Activate_Atomizer(MIST_TEST_MS);
    } else if (!telemetryPage && x >= INTAKE_FAN_BTN_X &&
               x <= (INTAKE_FAN_BTN_X + INTAKE_FAN_BTN_W) &&
               y >= INTAKE_FAN_BTN_Y &&
               y <= (INTAKE_FAN_BTN_Y + INTAKE_FAN_BTN_H)) {
        intake_fan_state = !intake_fan_state;
        Set_Fans(intake_fan_state, exhaust_fan_state);
    } else if (!telemetryPage && x >= EXHAUST_FAN_BTN_X &&
               x <= (EXHAUST_FAN_BTN_X + EXHAUST_FAN_BTN_W) &&
               y >= EXHAUST_FAN_BTN_Y &&
               y <= (EXHAUST_FAN_BTN_Y + EXHAUST_FAN_BTN_H)) {
        exhaust_fan_state = !exhaust_fan_state;
        Set_Fans(intake_fan_state, exhaust_fan_state);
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
        }
    }
    return 0;
}

void SystemInit(void) {
    SCB->CPACR |= (0xFU << 20); // Enable FPU (CP10 and CP11 full access)
    __DSB();
    __ISB();
}
