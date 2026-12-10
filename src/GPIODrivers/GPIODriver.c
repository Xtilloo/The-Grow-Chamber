#include "GPIODriver.h"

// Simple function that initializes the relay GPIO pins:
// - IN1 (Intake fan):  PA10 (D2 on Arduino header on STM32L476)
// - IN2 (Exhaust fan): PB10 (D6 on Arduino header on STM32L476)
void Init_Relay(void) {
    /* 1. Enable GPIOA and GPIOB clocks */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN;
    delay_ms(1);

    /* 2. Configure PA10 (IN1 / Intake fan) as general purpose output */
    GPIOA->BSRR = (1U << (INTAKE_FAN_PIN + 16));
    GPIOA->MODER &= ~(0x3U << (INTAKE_FAN_PIN * 2));
    GPIOA->MODER |= (0x1U << (INTAKE_FAN_PIN * 2)); // general purpose output

    /* 3. Configure PB10 (IN2 / Exhaust fan) as general purpose output */
    GPIOB->BSRR = (1U << (EXHAUST_FAN_PIN + 16));
    GPIOB->MODER &= ~(0x3U << (EXHAUST_FAN_PIN * 2));
    GPIOB->MODER |= (0x1U << (EXHAUST_FAN_PIN * 2)); // general purpose output
}

// set IN1 GPIO (PA10) to high if mode = true, low if false
void Set_IN1_Relay(bool mode) {
    if (mode)
        GPIOA->BSRR = (1U << INTAKE_FAN_PIN);
    else
        GPIOA->BSRR = (1U << (INTAKE_FAN_PIN + 16));
}

// set IN2 GPIO (PB10) to high if mode = true, low if false
void Set_IN2_Relay(bool mode) {
    if (mode)
        GPIOB->BSRR = (1U << EXHAUST_FAN_PIN);
    else
        GPIOB->BSRR = (1U << (EXHAUST_FAN_PIN + 16));
}

// Enable/disable the GPIO attached to the intake DC fan on relay IN1
void Set_Intake_Fan(bool mode) { Set_IN1_Relay(mode); }

// Enable/disable the GPIO attached to the exhaust DC fan on relay IN2
void Set_Exhaust_Fan(bool mode) { Set_IN2_Relay(mode); }

// Control both intake and exhaust fans at once (true = on, false = off)
void Set_Fans(bool intake, bool exhaust) {
    Set_Intake_Fan(intake);
    Set_Exhaust_Fan(exhaust);
}

// Initializes D3 (PB3 on arduino connections on stm32l476) as a general purpose
// output that idles high
void Init_Atomizer(void) {
    /* 1. Enable GPIOB clock */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    delay_ms(1);

    /* 2. Preset output high before enabling output driver (no low glitch) */
    GPIOB->BSRR = (1U << ATOMIZER_PIN);

    /* 3. Push-pull output type */
    GPIOB->OTYPER &= ~(1U << ATOMIZER_PIN);

    /* 4. Configure as general purpose output */
    GPIOB->MODER &= ~(0x3U << (ATOMIZER_PIN * 2));
    GPIOB->MODER |= (0x1U << (ATOMIZER_PIN * 2));
}

// Atomizer 'S' pin is active LOW: low = misting, high = off
static void Atomizer_Pin(bool on) {
    if (on)
        GPIOB->BSRR = (1U << (ATOMIZER_PIN + 16));
    else
        GPIOB->BSRR = (1U << ATOMIZER_PIN);
}

static bool atomizer_active = false;
static bool atomizer_on_phase = false;
static uint32_t atomizer_start_ms = 0U;
static uint32_t atomizer_phase_ms = 0U;
static uint32_t atomizer_duration_ms = 0U;

static void Atomizer_Stop(void) {
    atomizer_active = false;
    Atomizer_Pin(false);
}

// Starts duty-cycled misting (ATOMIZER_ON_MS on / ATOMIZER_OFF_MS off) for
// duration_ms, then shuts off. Calling again restarts the timer.
// A duration of 0 stops the atomizer immediately.
// Atomizer_Update() must be called regularly from the main loop.
void Activate_Atomizer(uint32_t duration_ms) {
    if (duration_ms == 0U) {
        Atomizer_Stop();
        return;
    }
    atomizer_active = true;
    atomizer_on_phase = true;
    atomizer_start_ms = millis();
    atomizer_phase_ms = atomizer_start_ms;
    atomizer_duration_ms = duration_ms;
    Atomizer_Pin(true);
}

// Non-blocking duty cycle handler
void Atomizer_Update(void) {
    if (!atomizer_active)
        return;

    uint32_t now = millis();

    if ((now - atomizer_start_ms) >= atomizer_duration_ms) {
        Atomizer_Stop();
        return;
    }

    uint32_t phase_len = atomizer_on_phase ? ATOMIZER_ON_MS : ATOMIZER_OFF_MS;
    if ((now - atomizer_phase_ms) >= phase_len) {
        atomizer_on_phase = !atomizer_on_phase;
        atomizer_phase_ms = now;
        Atomizer_Pin(atomizer_on_phase);
    }
}
