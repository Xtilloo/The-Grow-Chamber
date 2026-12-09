#include "display.h"

void DisplayTelemetry() {
    float co2;
    float temp;
    float rh;
    float soil_moisture;

    char *str = "TEMP:";
    LCD_DrawString(0, LCD_HEIGHT - 30, str, COLOR_CYAN, COLOR_BLACK, 2);
    str = "C02:";
    LCD_DrawString(0, LCD_HEIGHT - 60, str, COLOR_CYAN, COLOR_BLACK, 2);
    str = "RH:";
    LCD_DrawString(0, LCD_HEIGHT - 90, str, COLOR_CYAN, COLOR_BLACK, 2);
    str = "SM:";
    LCD_DrawString(0, LCD_HEIGHT - 120, str, COLOR_CYAN, COLOR_BLACK, 2);

    char buffer[12];

    if (SCD41_ReadMeasurements(&co2, &temp, &rh) == 0) {
        snprintf(buffer, sizeof(buffer), "%.2f C", temp);
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 30, buffer, COLOR_CYAN,
                       COLOR_BLACK, 2);

        snprintf(buffer, sizeof(buffer), "%.2f PPM", co2);
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 60, buffer, COLOR_CYAN,
                       COLOR_BLACK, 2);

        snprintf(buffer, sizeof(buffer), "%.2f %%", rh);
        LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 90, buffer, COLOR_CYAN,
                       COLOR_BLACK, 2);
    }

    soil_moisture = Get_Soil_Moisture_Percent_CSMS();
    snprintf(buffer, sizeof(buffer), "%.2f %%", soil_moisture);
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 120, buffer, COLOR_CYAN,
                   COLOR_BLACK, 2);
}

void ClearTelemetry() {
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 30, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);

    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 60, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);

    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 90, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 120, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);
}