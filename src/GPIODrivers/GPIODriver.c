#include "GPIODriver.h"

// Simple function that initializes the fan relay GPIO pin:
// - IN2 (Fans): PB10 (D6 on Arduino header on STM32L476)
void Init_Relay(void) {
    /* 1. Enable GPIOB clock */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    delay_ms(1);

    /* 2. Configure PB10 (IN2 / Fans) as general purpose output */
    GPIOB->BSRR = (1U << (FAN_PIN + 16));
    GPIOB->MODER &= ~(0x3U << (FAN_PIN * 2));
    GPIOB->MODER |= (0x1U << (FAN_PIN * 2)); // general purpose output
}

// set IN2 GPIO (PB10) to high if mode = true, low if false
void Set_IN2_Relay(bool mode) {
    if (mode)
        GPIOB->BSRR = (1U << FAN_PIN);
    else
        GPIOB->BSRR = (1U << (FAN_PIN + 16));
}

// Turn fans on (true) or off (false) via relay IN2 (PB10 / D6)
void Set_Fans(bool mode) { Set_IN2_Relay(mode); }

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
static bool atomizer_continuous = false;
static bool atomizer_on_phase = false;
static uint32_t atomizer_start_ms = 0U;
static uint32_t atomizer_phase_ms = 0U;
static uint32_t atomizer_duration_ms = 0U;

static void Atomizer_Stop(void) {
    atomizer_active = false;
    atomizer_continuous = false;
    Atomizer_Pin(false);
}

// Enable or disable continuous duty-cycled misting (ATOMIZER_ON_MS on /
// ATOMIZER_OFF_MS off) until Set_Atomizer(false) is called.
// Atomizer_Update() must be called regularly from the main loop.
void Set_Atomizer(bool on) {
    if (!on) {
        Atomizer_Stop();
        return;
    }
    if (atomizer_active && atomizer_continuous) {
        return; // Already running continuous duty cycle; preserve current phase
    }
    atomizer_active = true;
    atomizer_continuous = true;
    atomizer_on_phase = true;
    atomizer_phase_ms = millis();
    Atomizer_Pin(true);
}

bool Atomizer_IsTimedActive(void) {
    return atomizer_active && !atomizer_continuous;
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
    atomizer_continuous = false;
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

    if (!atomizer_continuous &&
        (now - atomizer_start_ms) >= atomizer_duration_ms) {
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
