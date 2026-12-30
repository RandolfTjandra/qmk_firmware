#pragma once
#include "song_dance.h"
#include "choc_screens.h"

// Songs with a 64x128 dance of this keyboard's own. The one that's switched on goes before the shared 32x128 one of the
// same song (song_dance.h, which also explains the numbers). fan-cam writes the lines.
#define OWN_DANCES

// The ones with a side for each half (dances/<name>/left and right).
#define OWN_TWO(X) X(IDLE_WIDEWANNABE)

static const song_dance_t own_dances[] = {
    {0xeeb45841, 1319, {IDLE_WIDEWANNABE, IDLE_WIDEWANNABE}}, // WANNABE — ITZY
    {0xda91fa70, 1319, {IDLE_WIDEWANNABE, IDLE_WIDEWANNABE}}, // WANNABE (English Version) — ITZY
    {0x9e5a515a, 1319, {IDLE_WIDEWANNABE, IDLE_WIDEWANNABE}}, // WANNABE (Inst.) — ITZY
    {0, 0, {0, 0}}, // no song (the list can't be empty)
};
