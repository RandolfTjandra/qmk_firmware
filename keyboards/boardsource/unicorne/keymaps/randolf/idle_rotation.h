#pragma once
// Which right-screen idle screens are in the rotation (the half-hourly change, and typing "kai"),
// and the order they play in. false = still built into the firmware, but skipped.
// Rewritten by tools/screens.py when you click Build; editing it by hand is fine too.
// Keep at least one screen on, and list every screen exactly once in idle_order.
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
    [IDLE_DRIVE] = true,
    [IDLE_SKYLINE] = true,
};

// Play order; after boot the keyboard starts on the first one that's switched on.
static const uint8_t idle_order[] = {
    IDLE_CHIIKAWA,
    IDLE_ECHO,
    IDLE_TRAIN,
    IDLE_SYNTH,
    IDLE_NEON,
    IDLE_RAIN,
    IDLE_HANKO,
    IDLE_REACTIVE,
    IDLE_CASSETTE,
    IDLE_DAY,
    IDLE_SAKURA,
    IDLE_LAVA,
    IDLE_SCOPE,
    IDLE_PACHINKO,
    IDLE_WANTED,
    IDLE_MISSION,
    IDLE_DRIVE,
    IDLE_SKYLINE,
};
_Static_assert(sizeof(idle_order) == IDLE_SCREENS, "idle_order must list every screen once");
