#pragma once

// Share keypress activity with the right half, so its logo glitches
// while you type on either side and calms down when you stop.
#define SPLIT_ACTIVITY_ENABLE

// Sync typing speed to the right half (for the typing-reactive idle screen).
#define SPLIT_WPM_ENABLE

// Message from the left half telling the right half which idle screen to show.
#define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_IDLE_SCREEN

// OLED brightness, 0-255 (QMK's default is 255). 75%, to slow burn-in on both screens.
#define OLED_BRIGHTNESS 191
