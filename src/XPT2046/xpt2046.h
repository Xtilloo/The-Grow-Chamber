#ifndef XPT2046_H
#define XPT2046_H

#include "ILI9341.h"
#include "spiDriver.h"
#include "stdbool.h"
#include "stdint.h"
#include "stm32l476xx.h"

// Pin assignments (Nucleo-L476RG Arduino header):
//   T_CS  (CS2) -> D7 (PA8), active low, idle high
//   T_IRQ       -> D8 (PA9), active low, EXTI9 falling edge
#define XPT2046_CS_PIN 8U  // PA8 (D7)
#define XPT2046_IRQ_PIN 9U // PA9 (D8)

// Control bytes: S=1, MODE=0 (12-bit), SER/DFR=0 (differential), PD1=0.
// PD0=1 keeps panel drivers ON during grouped settling bursts (datasheet p.17).
// Final conversion must use PD0=0 so PENIRQ automatically re-enables.
#define XPT2046_CMD_X 0xD0U    // A2:A0 = 101 (X-Position, PD0=0)
#define XPT2046_CMD_X_ON 0xD1U // A2:A0 = 101 (X-Position, PD0=1 drivers on)
#define XPT2046_CMD_Y 0x90U    // A2:A0 = 001 (Y-Position, PD0=0)
#define XPT2046_CMD_Y_ON 0x91U // A2:A0 = 001 (Y-Position, PD0=1 drivers on)
#define XPT2046_CMD_Z1 0xB0U   // A2:A0 = 011 (Z1 pressure)
#define XPT2046_CMD_Z2 0xC0U   // A2:A0 = 100 (Z2 pressure)

// Number of samples per axis for median filtering (must be odd)
#define XPT2046_SAMPLES 5U

// Calibration constants for 320x240 landscape (MADCTL = 0xA8, rotated 180 deg
// from 0x68: screen x = 0..319 left->right, screen y = 0..239 bottom->top).
// Raw Y maps inverted to screen X; Raw X maps directly to screen Y.
#define XPT2046_SWAP_XY 1
#define XPT2046_INVERT_X 1
#define XPT2046_INVERT_Y 0
#define XPT2046_X_MIN 100U  // Left edge (tuned from 4-corner + crosshair test)
#define XPT2046_X_MAX 3740U // Right edge (raw_y avg of TR=3710, BR=3771)
#define XPT2046_Y_MIN 491U  // Top edge (raw_x avg of TL=566, TR=416)
#define XPT2046_Y_MAX 3710U // Bottom edge (raw_x avg of BL=3678, BR=3743)

// Initialize PA8 (T_CS), PA9 (T_IRQ + EXTI9), and arm PENIRQ on XPT2046.
// Call after configure_SPI_pins() and SPI_Init(SPI1).
void XPT2046_Init(void);

// Returns true if T_IRQ (PA9) is currently pulled LOW (screen being touched).
bool XPT2046_IsPressed(void);

// Returns true if the EXTI9 ISR flagged a new touch event.
bool XPT2046_TouchPending(void);

// Manually clears the touch_pending flag.
void XPT2046_ClearPending(void);

// Reads median-filtered 12-bit raw ADC coordinates (0..4095) over shared SPI1.
// Safely switches SPI1 to 1.25 MHz, masks/unmasks EXTI9, and restores 10 MHz.
// Returns true if a valid touch reading was captured.
bool XPT2046_ReadRaw(uint16_t *raw_x, uint16_t *raw_y);

// Maps raw 12-bit coordinates into screen pixels [0..319] x [0..239].
void XPT2046_MapPoint(uint16_t raw_x, uint16_t raw_y, uint16_t *x, uint16_t *y);

// Reads and maps a touch into screen pixel coordinates [0..319] x [0..239].
// Returns true if a valid touch reading was captured.
bool XPT2046_ReadPoint(uint16_t *x, uint16_t *y);

int XPT2046_GetTouchPosition(uint16_t *x, uint16_t *y);

#endif // XPT2046_H
