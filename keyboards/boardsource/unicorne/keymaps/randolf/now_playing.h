#pragma once
#include <stdbool.h>
#include <stdint.h>

// Now playing on the left screen, fed by qmk-now-playing (a small Mac program in its own
// repo, ~/Dev/qmk-now-playing) over QMK's Raw HID. The helper draws the track title itself
// and sends it as two 1-bit strips (column by column, bit y of a column = pixel row y):
//   card    the big strip (23 px tall) that sweeps the whole screen once on a new track,
//           turned 180 degrees: it enters at the top and reads bottom to top
//   ticker  the small strip (16 px tall) that then scrolls in the WPM graph's box
//
// Messages are 32 bytes, byte 0 = command; the keyboard answers every one (32 bytes).
//   0x01 ping                           -> 01 'N' 'P' <protocol> <uptime ms, 4 bytes LE>
//   0x02 begin  <kind> <width 2B LE> <height>      kind: 0 = card, 1 = ticker
//   0x03 data   <kind> <offset 2B LE> <n> <n bytes, n <= 27>
//   0x04 show   (both strips sent: play the card, then the ticker)
//   0x05 clear  (paused / stopped: back to the WPM graph)
//   0x06 position <playing 0/1> <ms into the song, 4B LE> <song id, 4B LE>
//                                       id: FNV-1a (32 bit) of "title — artist" in lower case, UTF-8
// Answer to 02-06: <command> <status>, status 0 = ok, 1 = bad message. 06 also answers in byte 2:
// 1 = this song has a dance (song_dance.h), so keep the positions coming.
// Any message counts as a heartbeat; after NP_TIMEOUT_MS without one, the screen goes back
// to the WPM graph (helper quit, or the keyboard was plugged into another computer).
//
// Pure C (no QMK headers) so it can be compiled on a desktop for previews and tests.

#define NP_PROTOCOL 2
#define NP_TIMEOUT_MS 10000
#define NP_HOLD_MS 25000 // less than OLED_TIMEOUT, so the usual screens are back before a still picture switches them off
#define NP_MAX_BYTES 3072 // per strip: 1024 columns at up to 24 px tall
#define NP_CARD_PX_PER_S 40
#define NP_TICKER_PX_PER_S 20

enum { NP_PING = 0x01, NP_BEGIN, NP_DATA, NP_SHOW, NP_CLEAR, NP_POSITION };
enum { NP_CARD = 0, NP_TICKER = 1 };
enum { NP_OFF, NP_DRAWING_CARD, NP_DRAWING_TICKER }; // what np_draw did

// Handle one 32-byte message from the helper and fill the 32-byte reply.
void np_receive(const uint8_t *msg, uint8_t *reply, uint32_t now);

// Draw into the left screen's 512-byte raw buffer (sideways panel; upright (r, c) = panel
// (127 - r, c)). `idle` = no typing for a while (the ticker holds still so the screen can time
// out, and a new card waits). A card always plays to the end, even if you change layers.
// Returns NP_OFF (nothing drawn: draw the WPM graph), NP_DRAWING_CARD (the whole screen was
// replaced) or NP_DRAWING_TICKER (only the graph's area at the top was used).
uint8_t np_draw(uint8_t *buf, uint32_t now, bool idle);

// The song that's playing and how far into it we are, if the helper has said so.
bool np_song(uint32_t now, uint32_t *id, uint32_t *ms);

// The song that was playing when the music paused, and where it stopped, for NP_HOLD_MS after that.
bool np_held(uint32_t now, uint32_t *id, uint32_t *ms);

// Play the current track's sweep again from the start (double-tap EX). Does nothing if no
// track is showing.
void np_replay(void);
