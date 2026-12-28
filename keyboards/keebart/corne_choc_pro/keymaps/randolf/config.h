#pragma once

#include "../../../../boardsource/unicorne/keymaps/randolf/config.h" // settings shared with the Unicorne

#define RP2040_BOOTLOADER_DOUBLE_TAP_RESET
#define TAPPING_TERM 160
#undef RGB_MATRIX_DEFAULT_VAL
#define RGB_MATRIX_DEFAULT_VAL 0 // lights off until they're turned up

// The 1.3" 64x128 screens (values from Keebart's own firmware)
#define OLED_IC OLED_IC_SSD1312
#define OLED_DISPLAY_128X64
#define OLED_FLIP_SEGMENT
#define OLED_DISPLAY_ADDRESS 0x3C
#define OLED_CHARGE_PUMP_VALUE 0x72
#undef OLED_BRIGHTNESS
#define OLED_BRIGHTNESS 64

// 16 MB of flash (rules.mk has it too), so more than one of the big dances fits
#define WEAR_LEVELING_RP2040_FLASH_SIZE (16 * 1024 * 1024)
#define IDLE_MEGAS_FIT

#define SELECT_SOFT_SERIAL_SPEED 2
#define SPLIT_WATCHDOG_TIMEOUT 4000

// keyboard.json says 0x0004, but QMK lets the shared info.json (0x0000) win. The now-playing helper looks for this one.
#undef PRODUCT_ID
#define PRODUCT_ID 0x0004
