# PINS

This file describes all of the pin selects for each component in the system, across GPIO, SPI, I2C, and ADC/DAC.

## GPIO / SPI Pins

### Display (ILI9341) via SPI
All pins configured in `configure_SPI_pins()` in `src/spiDrivers/spiDriver.c`:

#### SPI Data Pins (SPI1 - AF5)
| Pin | Function | Port | Pin Number | Alternate Function |
|-----|----------|------|------------|-------------------|
| PA5 | SCK (Clock)      | GPIOA | 5  | AF5 (SPI1_SCK) |
| PA6 | MISO (Input)     | GPIOA | 6  | AF5 (SPI1_MISO) |
| PA7 | MOSI (Output)    | GPIOA | 7  | AF5 (SPI1_MOSI) |

#### Display Control Pins
- **DC (Data/Command)**: PB5 - Pin 5
  - Controls whether the display interprets data as a command or data
  - LOW = command mode, HIGH = data mode
- **CSX (Chip Select)**: PB6 - Pin 6
  - Software-controlled chip select for display interface

### Touchscreen (XPT2046) via SPI
All pins configured in `XPT2046_Init()` in `src/XPT2046/xpt2046.c`:

| Pin | Function | Port | Pin Number | Configuration |
|-----|----------|------|------------|---------------|
| PA8 (D7) | CS (Chip Select)  | GPIOA | 8  | General Purpose Output, Idle High |
| PA9 (D8) | IRQ (Interrupt)   | GPIOA | 9  | Floating Input + EXTI9 Falling-Edge Interrupt |

#### Touchscreen SPI Pins (Shared with Display)
The XPT2046 touchscreen shares the SPI1 bus with the display:
- Uses same SCK (PA5), MISO (PA6), MOSI (PA7) lines
- CS line is PA8 (D7), active low when selected
- IRQ on PA9 triggers touch events via EXTI9 interrupt

#### Interrupt Configuration (EXTI9):
- Connected to EXTI Line 9 (PA9 pin)
- Configured for falling-edge trigger (touch press)
- Interrupt handler: `EXTI9_5_IRQHandler()`
- NVIC priority set to 2 for touchscreen interrupts

### Relay / Fans (GPIODriver)
Configured in `Init_Relay()` in `src/GPIODrivers/GPIODriver.c`:

| Pin | Function | Port | Pin Number | Configuration |
|-----|----------|------|------------|---------------|
| PA10 (D2) | Relay IN1 / Intake DC fan | GPIOA | 10 | General Purpose Output |
| PB10 (D6) | Relay IN2 / Exhaust DC fan | GPIOB | 10 | General Purpose Output |

### General Purpose Output D3 (GPIODriver)
Configured in `Init_D3()` in `src/GPIODrivers/GPIODriver.c`:

| Pin | Function | Port | Pin Number | Configuration |
|-----|----------|------|------------|---------------|
| PB3 (D3) | General purpose output | GPIOB | 3  | General Purpose Output, Push-Pull, Idle High |

Note: PB3 is also the SWO trace pin; using it as GPIO disables SWO.

## SPI

### Display Interface (SPI1)
All pins configured via `configure_SPI_pins()` in `src/spiDrivers/spiDriver.c`:

| Pin | Function | Port | Pin Number | Alternate Function |
|-----|----------|------|------------|-------------------|
| PA5 | SCK (Clock)      | GPIOA | 5  | AF5 (SPI1_SCK) |
| PA6 | MISO (Input)     | GPIOA | 6  | AF5 (SPI1_MISO) |
| PA7 | MOSI (Output)    | GPIOA | 7  | AF5 (SPI1_MOSI) |
| PB6 | CSX (Chip Select)| GPIOB | 6  | GPIO Output (Active High, Idle High) |

### Initialization Notes:
- SPI initialized with 10 MHz baud rate (fPCLK/8)
- Clock polarity = 0, phase = 0 (CK low when idle)
- Motorola mode enabled
- Software slave management with SSI bit set
- Full duplex mode for bidirectional communication

## I2C

### I2C1 Interface
All pins configured via `i2c1_init_100khz_hsi16()` in `src/i2cDrivers/i2cDriver.c`:

| Pin | Function | Port | Pin Number | Configuration |
|-----|----------|------|------------|---------------|
| PB8 | SCL (Clock)      | GPIOB | 8  | Alternate Function 4, Open-Drain, Pull-Up |
| PB9 | SDA (Data)       | GPIOB | 9  | Alternate Function 4, Open-Drain, Pull-Up |

### Configuration Notes:
- I2C1 clocked by HSI16 (16 MHz)
- Operating frequency: 100 kHz
- Open-drain output mode for both pins
- Internal pull-up resistors enabled
- Timing configured for standard-mode I2C operation (100 kHz)

### SCD41 Gas Sensor
The SCD41 CO2 gas sensor is connected to I2C1:
- Uses I2C1 (PB8/SCL, PB9/SDA) as the primary interface

## ADC/DAC

### Soil Moisture Sensor (ADC1)
Configured in `src/AnalogDrivers/AnalogDriver.c`:

| Pin | Function | Port | Pin Number | Configuration |
|-----|----------|------|------------|---------------|
| PA0 (A0) | Soil moisture analog input | GPIOA | 0 | Analog mode, ADC1 Channel 5 (analog switch closed via ASCR) |

No DAC pins currently utilized in this system.
