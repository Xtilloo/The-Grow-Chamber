#include "display.h"

void DisplayTelemetryValues(float co2, float temp, float rh,
                            float soil_moisture, bool scd_ok, int target_rh,
                            bool atomizer_on) {
    LCD_DrawString(0, LCD_HEIGHT - 30, "TEMP:", COLOR_CYAN, COLOR_BLACK, 2);
    LCD_DrawString(0, LCD_HEIGHT - 60, "CO2:", COLOR_CYAN, COLOR_BLACK, 2);
    LCD_DrawString(0, LCD_HEIGHT - 90, "RH:", COLOR_CYAN, COLOR_BLACK, 2);
    LCD_DrawString(0, LCD_HEIGHT - 120, "SM:", COLOR_CYAN, COLOR_BLACK, 2);

    char buffer[16];

    if (scd_ok) {
        snprintf(buffer, sizeof(buffer), "%5.1f C   ", temp);
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 30, buffer, COLOR_CYAN,
                       COLOR_BLACK, 2);

        snprintf(buffer, sizeof(buffer), "%6.0f PPM", co2);
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 60, buffer, COLOR_CYAN,
                       COLOR_BLACK, 2);

        snprintf(buffer, sizeof(buffer), "%5.1f %%   ", rh);
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 90, buffer, COLOR_CYAN,
                       COLOR_BLACK, 2);
    }

    snprintf(buffer, sizeof(buffer), "%5.1f %%   ", soil_moisture);
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 120, buffer, COLOR_CYAN,
                   COLOR_BLACK, 2);

    snprintf(buffer, sizeof(buffer), "TGT RH:%3d%%", target_rh);
    LCD_DrawString(0, LCD_HEIGHT - 165, buffer, COLOR_WHITE, COLOR_BLACK, 2);

    LCD_DrawString(0, LCD_HEIGHT - 195, "MIST:", COLOR_WHITE, COLOR_BLACK, 2);
    if (atomizer_on) {
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 195, "ON ", COLOR_GREEN,
                       COLOR_BLACK, 2);
    } else {
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 195, "OFF", COLOR_RED,
                       COLOR_BLACK, 2);
    }
}

void DisplayTelemetry(void) {
    float co2 = 0.0f;
    float temp = 0.0f;
    float rh = 0.0f;
    bool scd_ok = (SCD41_ReadMeasurements(&co2, &temp, &rh) == 0);
    float soil_moisture = Get_Soil_Moisture_Percent_CSMS();

    DisplayTelemetryValues(co2, temp, rh, soil_moisture, scd_ok, 0, false);
}

void ClearTelemetry(void) {
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 30, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);

    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 60, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);

    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 90, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 120, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);
}