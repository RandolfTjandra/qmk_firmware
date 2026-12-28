#pragma once

// Share keypress activity with the right half, so its logo glitches
// while you type on either side and calms down when you stop.
#define SPLIT_ACTIVITY_ENABLE

// Sync typing speed to the right half (for the typing-reactive idle screen).
#define SPLIT_WPM_ENABLE

// Message from the left half telling the right half which idle screen to show.
#define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_IDLE_SCREEN

// Screens turn off this long after their picture last changed. They animate for 60 s after
// your last key (GLITCH_IDLE_MS, LANIM_STOP_MS), so they go dark at about 90 s.
#define OLED_TIMEOUT 30000

// OLED brightness, 0-255 (QMK's default is 255). 75%, to slow burn-in on both screens.
#define OLED_BRIGHTNESS 191

// Send pictures to the screens four times as fast (QMK's default is 100000). A full picture then takes
// about 15 ms instead of 60, so big movements fit in the 50 ms between frames. Take this out if a screen glitches.
#define I2C1_CLOCK_SPEED 400000
