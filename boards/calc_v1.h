// -----------------------------------------------------
// NOTE: THIS HEADER IS ALSO INCLUDED BY ASSEMBLER SO
//       SHOULD ONLY CONSIST OF PREPROCESSOR DIRECTIVES
// -----------------------------------------------------

// pico-calc main board, v1 (RP2354A: RP2350A with 2 MB stacked flash).

#ifndef _BOARDS_CALC_V1_H
#define _BOARDS_CALC_V1_H

pico_board_cmake_set(PICO_PLATFORM, rp2350)

// For board detection
#define PICO_CALC_V1

// --- RP2350 VARIANT ---
#define PICO_RP2350A 1

// --- FLASH (stacked in the RP2354A package) ---
#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif

pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (2 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#endif

pico_board_cmake_set_default(PICO_RP2350_A2_SUPPORTED, 1)
#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

// --- LED ---
// Green status LED, driven through Q1 (high = on).
#ifndef PICO_DEFAULT_LED_PIN
#define PICO_DEFAULT_LED_PIN 2
#endif
#ifndef PICO_DEFAULT_WS2812_PIN
#define PICO_DEFAULT_WS2812_PIN 3
#endif

// No default UART: every GPIO is in use. stdio goes over USB.

// --- Pin map ---
// Power and charging (see kicad/power-and-charging.md)
#define PIN_CHARGE 0 // BQ24075 ~CHG, open drain, low = charging
#define PIN_PGOOD 1 // BQ24075 ~PGOOD, open drain, low = USB power present
#define PIN_PWR_SW 26 // SW4 position, low = ON
#define PIN_PWR_KEEP 28 // high = hold SYSOFF low (stay powered)
#define PIN_BATT2 29 // ADC3, battery voltage / 2

// LEDs
#define PIN_STATUS_LED 2
#define PIN_RGB_LED 3 // WS2812

// FRAM (FM25V02A, SPI0)
#define PIN_FRAM_MISO 4
#define PIN_FRAM_SCS 5
#define PIN_FRAM_SCK 6
#define PIN_FRAM_MOSI 7

// Display (SPI1)
#define PIN_DISP_RES 8
#define PIN_DISP_CS 9
#define PIN_DISP_SCL 10
#define PIN_DISP_SDA 11
// DISP_BL drives the CAT4104 EN/PWM input. It is dimmed with hardware PWM
// (slice 6, channel A), at whatever frequency the CAT4104 likes (100 Hz-5 kHz).
// Channel B of the same slice is GPIO13 (AUDIO_PWM), which is a PIO pin, so the
// audio does not use or share this slice; just never give GPIO13 the PWM
// function.
#define PIN_DISP_BL 12

// Audio: a PIO state machine (libraries/audio) -> RC filter -> PAM8302A. The
// amp enables itself while this pin toggles (D2/R26/C33/R25); there is no
// separate SD pin.
#define PIN_AUDIO_PWM 13

// Keyboard matrix: 7 rows x 5 columns
#define PIN_KBD_ROW_0 14
#define PIN_KBD_ROW_COUNT 7 // rows are GPIO14..GPIO20
#define PIN_KBD_COL_0 21
#define PIN_KBD_COL_COUNT 5 // columns are GPIO21..GPIO25

// RUN switch
#define PIN_RUN_SW 27

#endif
