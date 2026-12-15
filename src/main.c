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
bool fans_state = false;

// Config page buttons
#define MIST_BTN_X 20
#define MIST_BTN_Y 8
#define MIST_BTN_W 100
#define MIST_BTN_H 32
#define MIST_TEST_MS 30000U

#define FANS_BTN_X 140
#define FANS_BTN_Y 8
#define FANS_BTN_W 100
#define FANS_BTN_H 32

// Config page target setpoint row layout (y increases bottom -> top)
#define SETPOINT_LABEL_X 4U
#define SETPOINT_VAL_X 66U
#define SETPOINT_UNIT_X 115U
#define SETPOINT_UP_X 142U
#define SETPOINT_DOWN_X 192U
#define SETPOINT_BTN_W 42U
#define SETPOINT_BTN_H 34U

typedef struct {
    const char *label;
    const char *unit;
    int value;
    int min_val;
    int max_val;
    int step;
    uint16_t y;
} ConfigSetpoint;

ConfigSetpoint temp_setpoint = {
    .label = "TEMP:",
    .unit = "C",
    .value = 24,
    .min_val = 10,
    .max_val = 40,
    .step = 1,
    .y = 186U,
};

ConfigSetpoint rh_setpoint = {
    .label = "RH:",
    .unit = "%",
    .value = 90,
    .min_val = 0,
    .max_val = 100,
    .step = 1,
    .y = 144U,
};

ConfigSetpoint co2_setpoint = {
    .label = "CO2:",
    .unit = "ppm",
    .value = 800,
    .min_val = 400,
    .max_val = 5000,
    .step = 50,
    .y = 102U,
};

ConfigSetpoint sm_setpoint = {
    .label = "SM:",
    .unit = "%",
    .value = 60,
    .min_val = 0,
    .max_val = 100,
    .step = 1,
    .y = 60U,
};

static ConfigSetpoint *const config_setpoints[] = {
    &temp_setpoint,
    &rh_setpoint,
    &co2_setpoint,
    &sm_setpoint,
};

static float latest_co2 = 0.0f;
static float latest_temp = 0.0f;
static float latest_rh = 0.0f;
static float latest_sm = 0.0f;
static bool scd_has_reading = false;
static bool rh_mist_active = false;

// Keep atomizer ON while measured RH is below the configured target;
// turn OFF once measured RH reaches or exceeds the target.
static void updateHumidityControl(void) {
    if (!scd_has_reading) {
        return;
    }

    if (latest_rh < (float)rh_setpoint.value) {
        if (!rh_mist_active) {
            rh_mist_active = true;
            Set_Atomizer(true);
        }
    } else {
        if (rh_mist_active) {
            rh_mist_active = false;
            Set_Atomizer(false);
        } else if (!Atomizer_IsTimedActive()) {
            Set_Atomizer(false);
        }
    }
}

static void drawArrowButton(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                            bool up, uint16_t bg, uint16_t fg) {
    LCD_FillRect(x, y, w, h, bg);

    uint16_t cx = x + (w / 2U);
    uint16_t arrow_h = 11U;
    uint16_t y_bot = y + ((h - arrow_h) / 2U);
    uint16_t y_top = y_bot + arrow_h - 1U;

    for (uint16_t i = 0U; i < arrow_h; i++) {
        uint16_t line_y = up ? (y_top - i) : (y_bot + i);
        LCD_DrawHLine(cx - i, line_y, (uint16_t)(2U * i + 1U), fg);
    }
}

static void drawSetpointValue(const ConfigSetpoint *sp) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%4d", sp->value);
    LCD_DrawString(SETPOINT_VAL_X, sp->y + 9U, buf, COLOR_WHITE, COLOR_BLACK,
                   2);
    LCD_DrawString(SETPOINT_UNIT_X, sp->y + 10U, sp->unit, COLOR_WHITE,
                   COLOR_BLACK, 1);
}

static void drawSetpointControl(const ConfigSetpoint *sp) {
    LCD_DrawString(SETPOINT_LABEL_X, sp->y + 9U, sp->label, COLOR_CYAN,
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
    LCD_DrawString(MIST_BTN_X + 26, MIST_BTN_Y + 8, "MIST", COLOR_WHITE,
                   COLOR_BLUE, 2);
}

static void drawFansButton(void) {
    LCD_FillRect(FANS_BTN_X, FANS_BTN_Y, FANS_BTN_W, FANS_BTN_H, COLOR_MAGENTA);
    LCD_DrawString(FANS_BTN_X + 26, FANS_BTN_Y + 8, "FANS", COLOR_WHITE,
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
            DisplayTelemetryValues(latest_co2, latest_temp, latest_rh,
                                   latest_sm, scd_has_reading,
                                   rh_setpoint.value,
                                   rh_mist_active || Atomizer_IsTimedActive());
        } else {
            // Make the "Config" button
            LCD_DrawString(LCD_WIDTH - 85, LCD_HEIGHT - 18,
                           "Page: ", COLOR_WHITE, COLOR_BLACK, 1);
            LCD_FillRect(LCD_WIDTH - 50, LCD_HEIGHT - 30, LCD_WIDTH, LCD_HEIGHT,
                         COLOR_RED);
            LCD_DrawString(LCD_WIDTH - 40, LCD_HEIGHT - 18, "Config",
                           COLOR_WHITE, COLOR_RED, 1);
            for (size_t i = 0; i < ARRAY_LEN(config_setpoints); i++) {
                drawSetpointControl(config_setpoints[i]);
            }
            drawMistButton();
            drawFansButton();
        }
    } else if (!telemetryPage) {
        for (size_t i = 0; i < ARRAY_LEN(config_setpoints); i++) {
            if (handleSetpointTouch(config_setpoints[i], x, y)) {
                if (config_setpoints[i] == &rh_setpoint) {
                    updateHumidityControl();
                }
                return;
            }
        }
        if (x >= MIST_BTN_X && x <= (MIST_BTN_X + MIST_BTN_W) &&
            y >= MIST_BTN_Y && y <= (MIST_BTN_Y + MIST_BTN_H)) {
            rh_mist_active = false;
            Activate_Atomizer(MIST_TEST_MS);
        } else if (x >= FANS_BTN_X && x <= (FANS_BTN_X + FANS_BTN_W) &&
                   y >= FANS_BTN_Y && y <= (FANS_BTN_Y + FANS_BTN_H)) {
            fans_state = !fans_state;
            Set_Fans(fans_state);
        }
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

        // Poll sensors and run control loop every 5 seconds (both pages)
        if ((now - last_scd_ms) >= 5000U) {
            last_scd_ms = now;

            float co2 = 0.0f;
            float temp = 0.0f;
            float rh = 0.0f;
            if (SCD41_ReadMeasurements(&co2, &temp, &rh) == 0) {
                latest_co2 = co2;
                latest_temp = temp;
                latest_rh = rh;
                scd_has_reading = true;
            }
            latest_sm = Get_Soil_Moisture_Percent_CSMS();

            updateHumidityControl();

            if (telemetryPage) {
                DisplayTelemetryValues(
                    latest_co2, latest_temp, latest_rh, latest_sm,
                    scd_has_reading, rh_setpoint.value,
                    rh_mist_active || Atomizer_IsTimedActive());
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
