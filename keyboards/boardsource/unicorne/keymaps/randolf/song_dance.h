#pragma once
#include <stdint.h>
#include "idle_screens.h"

// Songs with a dance: while one plays in Apple Music, the right screen shows the dance in time with it.
// The helper (qmk-now-playing) says which song it is and how far in it is (NP_POSITION in now_playing.h).
//
// id        `qmk-now-playing id "TITLE — ARTIST"` prints it
// first_ms  how far into the song the dance's first frame is
//
// Only a dance that's switched on can show (IDLE_MEGA: one at a time). Before its first frame the stage is empty.
// WANNABE: the traced video starts 2.55 s in and the song about 2.05 s in; all three recordings run 191.24 s.
// How You Like That: the video plays the song from 0:00 and the traced part starts 6 s in; both run 180.96 s.
// DDD: the traced part starts 3.9 s into the video and the song about 4.1 s in (first sound 4.14 s); the song runs 205.82 s.
// Love Options: the song starts with the video; it runs 192 s (the single is listed as 194 s).
// Abracadabra: the first beat is 8.8 s into the video, where the traced part starts; the song runs 184.19 s.
typedef struct {
    uint32_t id;
    int32_t  first_ms;
    uint8_t  screens[2]; // the screens with this dance; the one that's switched on is shown
} song_dance_t;

#define WANNABE_DANCE 500, {IDLE_BALANCED, IDLE_BALANCED}
#define LIKETHAT_DANCE 6000, {IDLE_LIKETHAT, IDLE_LIKETHAT}
#define DDD_DANCE -200, {IDLE_DDD, IDLE_DDD}
#define LOVEOPTIONS_DANCE 0, {IDLE_LOVEOPTIONS, IDLE_LOVEOPTIONS}
#define ABRACADABRA_DANCE 0, {IDLE_ABRACADABRA, IDLE_ABRACADABRA}
static const song_dance_t song_dances[] = {
    {0xeeb45841, 1319, {IDLE_BALANCED, IDLE_BALANCED}}, // WANNABE — ITZY
    {0xda91fa70, 1319, {IDLE_BALANCED, IDLE_BALANCED}}, // WANNABE (English Version) — ITZY
    {0x9e5a515a, 1319, {IDLE_BALANCED, IDLE_BALANCED}}, // WANNABE (Inst.) — ITZY
    {0xe99f5563, LIKETHAT_DANCE}, // How You Like That — BLACKPINK
    {0x425147c0, LIKETHAT_DANCE}, // How You Like That (Japan Version) — BLACKPINK
    {0xe1d0378f, DDD_DANCE},      // DDD — EXID
    {0x3759b513, 552, {IDLE_LOVEOPTIONS, IDLE_LOVEOPTIONS}}, // Love Options — BESTie
    {0x289fa4a8, 552, {IDLE_LOVEOPTIONS, IDLE_LOVEOPTIONS}}, // Love Options (Instrumental) — BESTie
    {0x001148bc, 552, {IDLE_LOVEOPTIONS, IDLE_LOVEOPTIONS}}, // Love Options (inst) — BESTie
    {0x85f4a363, ABRACADABRA_DANCE}, // Abracadabra — Brown Eyed Girls
    {0x2e794214, ABRACADABRA_DANCE}, // Abracadabra (Instrumental) — Brown Eyed Girls
};

static inline const song_dance_t *song_dance_find(uint32_t id) {
    for (unsigned i = 0; i < sizeof(song_dances) / sizeof(*song_dances); i++)
        if (song_dances[i].id == id) return &song_dances[i];
    return 0;
}
