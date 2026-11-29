#include "display.h"

void SCD41_DisplayStats() {
    float co2;
    float temp;
    float rh;

    char *str = "Temp:";
    LCD_DrawString(0, LCD_HEIGHT - 30, str, COLOR_CYAN, COLOR_BLACK, 2);
    str = "c02:";
    LCD_DrawString(0, LCD_HEIGHT - 60, str, COLOR_CYAN, COLOR_BLACK, 2);
    str = "rh:";
    LCD_DrawString(0, LCD_HEIGHT - 90, str, COLOR_CYAN, COLOR_BLACK, 2);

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
}

void SCD41_ClearStats() {
    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 30, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);

    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 60, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);

    LCD_DrawString(LCD_WIDTH / 4, LCD_HEIGHT - 90, "00000000000", COLOR_BLACK,
                   COLOR_BLACK, 2);
}