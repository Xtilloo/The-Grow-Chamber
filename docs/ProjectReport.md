# The Grow Chamber — Design Document

ECE 3710 Final Project, Utah State University

---

## 1. Introduction

The Grow Chamber is an autonomous environmental chamber for colonizing and fruiting mycelium (mushrooms). Mycelium needs tightly controlled temperature, humidity, CO₂ and substrate moisture, and the targets change between growth stages. The system measures these values with sensors, shows them on a touch-screen display, and drives actuators (ultrasonic atomizer/fogger, DC intake/exhaust fans, and a planned heat pad) to hold the environment at user-chosen setpoints.

An STM32L476RG (Nucleo-64, Cortex-M4F, 80 MHz) is the controller. The firmware is bare-metal C. All peripheral drivers (SPI, I²C, ADC, GPIO, EXTI) were written manually from the reference manual.

![System Block Diagram](BlockDiagram.png)

## 2. Scope

**This document covers:**

- The firmware: peripheral drivers, device drivers, the UI, and the control loop.
- The hardware interface: pin assignments, buses, and the sensors and actuators connected to the MCU.
- How the design is verified against its requirements.

**This document does not cover:**

- Enclosure construction, mushroom cultivation procedure, or growth-stage recipes.
- Data sheets or vendor library internals.
- Features in the original proposal that are not yet implemented. These are listed as _Not implemented_ in Section 3.1 and Section 6.

## 3. Design Overview

### 3.1 Requirements

The requirements below are derived from the project proposal.

| ID  | Requirement                                                                                            | Status                                                                        |
| --- | ------------------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------- |
| R1  | Measure CO₂, temperature and relative humidity inside the chamber.                                     | Implemented (SCD41, I²C)                                                      |
| R2  | Measure soil/substrate moisture.                                                                       | Implemented (capacitive sensor, ADC)                                          |
| R3  | Show live telemetry on a 240×320 touch LCD.                                                            | Implemented                                                                   |
| R4  | Let the user set target temperature, RH, CO₂ and soil moisture on the touch screen.                    | Implemented (setpoints are stored and bounded)                                |
| R5  | Closed-loop humidity control: run the atomizer while RH is below the setpoint.                         | Implemented                                                                   |
| R6  | Let the user manually test the atomizer and fans from the UI.                                          | Implemented (MIST, FANS buttons)                                              |
| R7  | CO₂ regulation: run the exhaust fan when CO₂ exceeds the setpoint.                                     | **Not implemented.** The setpoint exists, but nothing drives the fan from it. |
| R8  | Temperature regulation: heat below the setpoint. Safety cutoff above 30 °C with a warning. Hysteresis. | **Not implemented.** No heater output or watchdog yet.                        |
| R9  | Soil-moisture-driven actuation.                                                                        | **Not implemented.** The value is measured and displayed only.                |
| R10 | Isolate MCU logic from 12 V loads with a relay module.                                                 | Implemented in hardware (fan relay)                                           |
| R11 | Firmware builds with the ARM GNU toolchain and flashes over ST-LINK.                                   | Implemented (`makefile`, CI)                                                  |

### 3.2 Dependencies

**Hardware**

- STM32 Nucleo-L476RG board with on-board ST-LINK, 3.3 V logic.
- Sensirion SCD41 CO₂/temperature/humidity sensor (I²C, address `0x62`).
- Capacitive Soil Moisture Sensor v1.2 (analog output).
- 2.8" ILI9341 240×320 TFT with XPT2046 resistive touch controller (shared SPI).
- Optoisolated 5 V relay module, 12 V DC fan(s), ultrasonic atomizer module, 12 V supply. (5V only can be used, with 12V fans running at lower speeds)
- Planned: 12 V silicone heat pad, Sensirion SHT40. (The SCD41 already reports temperature and RH, so the SHT40 is unused. See 3.4.)

**Software / tools**

- `arm-none-eabi-gcc`, GNU Make, `st-flash`/`st-util` (stlink-tools), `gdb-multiarch`.
- CMSIS device headers, startup file and linker script. Compiled with `-O0 -g3 -Wall -Wextra`, hard-float FPU.

### 3.3 Theory of Operation

The firmware is a single cooperative super-loop driven by a 1 ms SysTick timebase. The touch controller's interrupt is the only asynchronous event.

```mermaid
flowchart LR
  SCD41[SCD41 CO2/T/RH] -- I2C1 --> MCU
  CSMS[Soil moisture sensor] -- ADC1 CH5 --> MCU
  TOUCH[XPT2046 touch] -- SPI1 + EXTI9 --> MCU
  MCU[STM32L476 main loop] -- SPI1 --> LCD[ILI9341 LCD]
  MCU -- GPIO PB10 --> RELAY[Relay] --> FANS[12V fans]
  MCU -- GPIO PB3 --> ATOM[Ultrasonic atomizer]
```

Functional blocks:

1. **Clock/timebase**: The core runs at 80 MHz from the PLL. A SysTick interrupt provides a 1 ms millisecond counter, and a cycle-counter-based blocking delay is used during initialization.
2. **Sensing**: Every 5 s the main loop reads the SCD41 (CO₂, temperature, RH) over I²C and the soil sensor through ADC1, converting the raw value to a 0–100 % moisture figure.
3. **Control**: The humidity controller compares measured RH with the RH setpoint and starts or stops the atomizer.
4. **Actuation**: The atomizer runs on a non-blocking duty cycle (5 s on / 5 s off). The fan relay is a simple on/off output.
5. **User interface**: Two pages, _Telemetry_ and _Config_, switched by a button at the screen's upper-right corner. Touch events arrive via interrupt, are debounced (150 ms) and then dispatched according to the active page and the touched location.

### 3.4 Design Alternatives

| Alternative                                   | Why it was not used                                                                                                                                                    |
| --------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Nextion HMI smart display (original proposal) | The Nextion runs its own UI firmware and hides the pixel and touch interface. Raw ILI9341 + XPT2046 parts cost less and exercise SPI directly, which suits the course. |
| SHT40 for temperature/RH                      | The SCD41 already provides T and RH, so the SHT40 would add a second I²C device and no new information. It could later serve as an independent cross-check.            |
| Separate SPI buses for LCD and touch          | Using one SPI1 bus with two chip selects saves pins. The cost is a baud-rate switch before each device (10 MHz vs. 312.5 kHz).                                         |
| Polling the touch controller                  | An EXTI falling edge on `PENIRQ` lets the CPU ignore the touch controller until a press occurs.                                                                        |
| STM32 HAL/Cube                                | Direct register access was chosen to learn the peripherals and keep the binary small.                                                                                  |
| Constant fogger-on while RH < target          | Replaced by a 5 s on / 5 s off duty cycle, so the fogger does not dry out on long duration mists.                                                                      |

## 4. Design Details

### 4.1 Pin Map

| Function               | Pin                   | Notes                                                              |
| ---------------------- | --------------------- | ------------------------------------------------------------------ |
| SPI1 SCK / MISO / MOSI | PA5 / PA6 / PA7 (AF5) | Shared by LCD and touch                                            |
| LCD CS (CSX)           | PB6                   | Active low, software controlled                                    |
| LCD D/CX               | PB5                   | Low = command, high = data                                         |
| Touch CS               | PA8 (D7)              | Active low                                                         |
| Touch PENIRQ           | PA9 (D8)              | EXTI9, falling edge, NVIC priority 2                               |
| I²C1 SCL / SDA         | PB8 / PB9 (AF4)       | Open-drain, internal pull-ups, 100 kHz                             |
| Soil moisture          | PA0 (A0)              | ADC1 channel 5                                                     |
| Fan relay (IN2)        | PB10 (D6)             | High = fans on                                                     |
| Atomizer enable        | PB3 (D3)              | **Active low**, idles high. PB3 is also SWO, so SWO trace is lost. |

### 4.2 SPI Driver and Bus Sharing

SPI1 is configured as master, full-duplex, mode 0 (CPOL=0, CPHA=0), 8-bit MSB-first, with software-managed chip selects. All transactions are built on a single full-duplex byte transfer routine. Read and write operations wrap it, and a pipelined transmit-only path is used for bulk pixel data.

Because the two peripherals tolerate different clock rates, the baud-rate field (`CR1.BR`) is changed only after the bus is idle (`BSY = 0`) and the peripheral has been disabled (`SPE` cleared). `SPE` is then set again:

| Device  | Divider                      | Rate @ 80 MHz | Reason                                                                                        |
| ------- | ---------------------------- | ------------- | --------------------------------------------------------------------------------------------- |
| ILI9341 | `/32`                        | 2.5 MHz       | Lowered from 10 MHz (`/8`) to fix signal integrity on breadboard wiring                       |
| XPT2046 | `/256`                       | 312.5 kHz     | Allows settling time for the touch controller's weak `DOUT` driver on breadboard wiring       |

### 4.3 I²C Driver and SCD41

I²C1 runs from HSI16 at 100 kHz. The `TIMINGR` value is derived from the 16 MHz kernel clock, the target rate and the estimated rise/fall times. Send and receive operations report success or failure (NACK or timeout) to the caller.

SCD41 sequence:

1. `start_periodic_measurement` (`0x21B1`) after a 1 s power-up delay. The sensor then produces a new sample about every 5 s.
2. Every 5 s, send `read_measurement` (`0xEC05`), wait 5 ms, then read 9 bytes (3 words, each followed by a CRC byte).
3. Convert:
   - CO₂ [ppm] = word 0
   - T [°C] = −45 + 175 · raw / 2¹⁶
   - RH [%] = 100 · raw / 2¹⁶

The CRC bytes are currently **not verified** (see Section 6). A failed read leaves the previous value on screen.

### 4.4 Soil Moisture (ADC)

ADC1 channel 5 on PA0 samples in software-triggered single-conversion mode. Each reading starts a conversion, waits for end-of-conversion, and returns a 12-bit value. The sensor is a capacitive probe whose output voltage falls as moisture rises. Two-point calibration was measured empirically:

- Dry air: 2.68 V
- Water: 1.10 V

```c
V = raw * 3.3 / 4095;
moisture% = (V - 2.68) / (1.10 - 2.68) * 100;   // clamped to 0..100
```

### 4.5 Display and Touch

**ILI9341** : the init sequence follows the datasheet timing. Drawing primitives: filled rectangles, horizontal lines, circles, and a 5×7 bitmap font with integer scaling. Each primitive sets a window (`CASET`/`PASET`/`RAMWR`) and streams RGB565 pixels.

**XPT2046** : a touch pulls `PENIRQ` low, and the EXTI9 interrupt handler only sets a "touch pending" flag. No SPI traffic runs in the ISR. The main loop then:

1. Masks EXTI9, drops SPI to 312.5 kHz, and asserts the touch CS.
2. Reads X and Y with 12-bit differential commands. It discards 2 settling samples per axis, takes 5 samples, and uses the median. Rail readings (0 or 4095) are rejected.
3. Ends with a `PD0 = 0` command to re-arm `PENIRQ`, restores the LCD baud rate, clears the pending flag and unmasks EXTI9.
4. Maps raw values to screen coordinates by linear scale. Calibration constants: X 300–3740, Y 491–3710 were found by testing the coordinates of various physical touch positions.

The main loop ignores touches less than 150 ms after the previous one (debounce).

### 4.6 Control Logic

Run on each 5 s sensor cycle and whenever the RH setpoint changes:

```c
if (measured_rh < rh_setpoint)  start continuous duty-cycled mist (5 s on / 5 s off)
else                            stop mist
```

The atomizer state is updated every loop iteration. It flips the output between on and off phases using elapsed-time checks against the millisecond counter and never blocks. A manual MIST button starts a 30 s timed burst through the same duty-cycle code, and the control loop does not cancel a timed burst while RH is above target.

Each setpoint has a value, minimum, maximum and step size. It is edited with up/down arrow buttons and clamped to its limits:

| Setpoint      | Default | Range    | Step |
| ------------- | ------- | -------- | ---- |
| Temperature   | 24 °C   | 10–40    | 1    |
| RH            | 90 %    | 0–100    | 1    |
| CO₂           | 800 ppm | 400–5000 | 50   |
| Soil moisture | 60 %    | 0–100    | 1    |

The FANS button toggles the relay output. There is no automatic fan logic yet.

## 5. Testing

The procedures below are derived from the design. Each requirement is covered by at least one test.

| #   | Test                             | Procedure                                                           | Expected                                                                                                      | Observed                                                                                                                                                                                                                    | Reqs       |
| --- | -------------------------------- | ------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------- |
| T1  | Build                            | `make clean && make` with the ARM toolchain                         | Builds with no errors. Produces `firmware.bin`.                                                               | The makefile successfully builds and compiles the project.                                                                                                                                                                  | R11        |
| T2  | Flash/boot                       | `make flash`, power-cycle                                           | Telemetry page appears within a few seconds.                                                                  | Telemetry page appears, and within 5 seconds the telemetry values appear. This happens because of the 5 second I2C polling cycle.                                                                                           | R3, R11    |
| T3  | SCD41 readings                   | Read the telemetry page. Breathe near the sensor.                   | CO₂ rises above ambient (~400–500 ppm) when breathed on. T and RH are within the SCD41 spec of the reference. | Breathing into the chamber increases the C02 levels. Bringing the sensor outside (during winter) causes the temperature to decrease. Using a water spray bottle near the sensor causes humidity to increase.                | R1         |
| T4  | Soil moisture                    | Probe in dry air, then in water, then in damp soil.                 | ≈0 % in air, ≈100 % in water, intermediate in soil.                                                           | While in air, the sensor accurately reads 0%, and while in water it accurately reads 100%. While in moist soil however, various parts of the sensor are more moist than others, which can throw off the readings by 15-20%. | R2         |
| T5  | Display rendering                | Visually inspect both pages for artifacts at the current SPI rate.  | Text and buttons are legible, with no tearing or garbage.                                                     | Initial wiring causes SPI signals to become distorted which required reducing the SPI clock frequency, however after improved wiring, the maximum SPI clock frequency worked well.                                          | R3         |
| T6  | Touch accuracy                   | Touch each corner and each button. Observe the response.            | The intended button triggers. Page toggle works.                                                              | With a stylus, the touch screen is accurate. With fingers, the buttons may be too small and thus the position becomes innaccurate.                                                                                          | R3, R4     |
| T7  | Setpoint editing                 | Press up/down on each setpoint past its limit.                      | Value changes by one step and clamps at min/max.                                                              | Setpoints function as intended.                                                                                                                                                                                             | R4         |
| T8  | Manual actuators                 | Press MIST and FANS.                                                | Atomizer runs 30 s on a 5 s/5 s duty cycle, then stops. Fans toggle.                                          | Atomizer toggles on three times. Fan relay clicks and fans turn on/off.                                                                                                                                                     | R6, R10    |
| T9  | Closed-loop RH                   | Set RH target above the measured value. Observe. Then set it below. | Atomizer cycles while RH < target and stops once RH ≥ target (within one 5 s cycle).                          | The atomizer performs its cycle while the humidity levels are below the set point, then turns off once the setpoint is reached.                                                                                             | R5         |
| T10 | Responsiveness                   | Touch while the atomizer runs and sensors update.                   | Touches are handled with no missed presses or UI lockup.                                                      | Rapid touches work well, though on lower SPI clock speeds the touch frequency is reduced as the screen has to update in between touches.                                                                                    | R3, R5     |
| T11 | CO₂ / temperature / soil control | —                                                                   | Not testable: not implemented.                                                                                | n/a                                                                                                                                                                                                                         | R7, R8, R9 |

## 6. Conclusion

The platform is complete: clocking, SPI, I²C, ADC, GPIO and EXTI drivers, drivers for the SCD41, ILI9341 and XPT2046, a two-page touch UI, and one closed control loop (humidity turns on atomizer). CO₂ exhaust control, temperature regulation and safety cutoff, and soil-moisture actuation are specified but not implemented.

**Observations and lessons learned**

- _Signal integrity on breadboards drove the SPI design._ The LCD clock had to drop from 10 MHz to 2.5 MHz due to signal issues, and the touch controller needs about 312 kHz. Next time, use a short-wire or PCB layout, and plan per-device baud-rate switching from the start.
- _Sharing one SPI bus_ saved pins but required careful ordering (CS, baud rate, EXTI masking). The `PENIRQ` pin can fire during conversions unless it is masked.
- _Software hygiene._ SCD41 CRCs are unchecked. PB3 shares SWO. Setpoints and latest readings are held as global state and could be encapsulated in a module.

Next steps: implement the CO₂ and temperature loops with hysteresis and a thermal watchdog, add CRC checks and error indication on the display, verify the soil-moisture calibration in real substrate, and run a multi-day soak test.

## Appendices

### A. Repository Link

[Xtilloo - The-Grow-Chamber](https://github.com/Xtilloo/The-Grow-Chamber)

### B. Repository Layout

| Path                                                                           | Purpose                              |
| ------------------------------------------------------------------------------ | ------------------------------------ |
| `src/main.c`                                                                   | Init, UI state machine, control loop |
| `src/spiDrivers/`, `src/i2cDrivers/`, `src/AnalogDrivers/`, `src/GPIODrivers/` | Peripheral drivers                   |
| `src/ILI9341/`, `src/XPT2046/`, `src/SCD41/`                                   | Device drivers                       |
| `src/Display/`                                                                 | Telemetry page rendering             |
| `src/helpers/`                                                                 | Clock, SysTick, delays               |
| `docs/Design/PINS.md`, `src/*/sdd.md`                                          | Detailed per-module design notes     |
| `docs/Datasheets/`                                                             | Component data sheets                |
| `docs/HowToDeploy.md`                                                          | Build, flash, debug guide            |
| `Materials.md`                                                                 | Bill of materials                    |

### C. Source Listings

See the repository. Key files: `src/main.c`, `src/GPIODrivers/GPIODriver.c`, `src/XPT2046/xpt2046.c`.
