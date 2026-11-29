#include "ILI9341.h"
#include "display.h"
#include "helpers.h"
#include "i2cDriver.h"
#include "scd41.h"
#include "spiDriver.h"
#include "stm32l476xx.h"

volatile uint8_t lcd_id[3];
volatile int lcd_id_ok;

int main(void) {
    enable_80mhz_clk();
    configure_SPI_pins();
    SPI_Init(SPI1);

    i2c1_init_100khz_hsi16();
    LCD_Init();

    LCD_FillScreen(COLOR_BLACK);

    delay_ms(1000); // Wait for devices to power on

    SCD41_StartPeriodicMeasurement();

    bool SCD41_Display = true;

    // Main loop
    while (1) {
        if (SCD41_Display) {
            SCD41_DisplayStats();
            delay_ms(5000);
        }
    }
    return 0;
}

void SystemInit(void) {
    SCB->CPACR |= (0xFU << 20); // Enable FPU (CP10 and CP11 full access)
    __DSB();
    __ISB();
}