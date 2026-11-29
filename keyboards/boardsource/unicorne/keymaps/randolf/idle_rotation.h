#pragma once
// Which right-screen idle screens are in the rotation (the hourly change, and typing "kai").
// false = still built into the firmware, but skipped. Rewritten by tools/screens.py when
// you click Build; editing it by hand is fine too. Keep at least one screen on.
static const bool idle_screen_on[IDLE_SCREENS] = {
    [IDLE_CHIIKAWA] = true,
    [IDLE_ECHO] = true,
    [IDLE_TRAIN] = true,
    [IDLE_SYNTH] = true,
    [IDLE_NEON] = true,
    [IDLE_RAIN] = true,
    [IDLE_HANKO] = true,
    [IDLE_REACTIVE] = true,
    [IDLE_CASSETTE] = true,
    [IDLE_DAY] = true,
    [IDLE_SAKURA] = true,
    [IDLE_LAVA] = true,
    [IDLE_SCOPE] = true,
    [IDLE_PACHINKO] = true,
    [IDLE_WANTED] = true,
    [IDLE_MISSION] = true,
    [IDLE_DRIVE] = false,
    [IDLE_SKYLINE] = true,
};
