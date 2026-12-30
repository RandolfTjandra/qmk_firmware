#pragma once
#include <stdbool.h>
#include <stdint.h>

// Right-screen idle screens. The right screen rotates through these (every so often: idle_rotation.h, or when
// you type "kai"); the glitch effect and the ID-card swap run on top of whichever is shown.
// Pure C (no QMK headers) so it can also be compiled on a desktop for previews.

enum {
    IDLE_CHIIKAWA, // the katakana logo with a living Chiikawa face
    IDLE_ECHO,     // ランドルフ slides in with 80s echoes; a light sweeps over now and then
    IDLE_TRAIN,    // station departure board: ランドルフ / RANDOLF ticker, 急行, 11:26
    IDLE_SYNTH,    // synthwave: striped sun, scrolling grid, stars
    IDLE_NEON,     // neon-tube sign with a bad tube
    IDLE_RAIN,     // katakana rain that resolves into ランドルフ
    IDLE_HANKO,    // ランドルフ stamped as a seal, glitching apart and re-stamping
    IDLE_REACTIVE, // echo trail + level meter driven by your typing
    IDLE_CASSETTE, // cassette with ランドルフ on the label; reels turn, flips sides with a glitch
    IDLE_DAY,      // Chiikawa walks in, watches a shooting star, waves, walks off
    IDLE_SAKURA,   // petals drift down past ランドルフ, pile up, a gust blows them away
    IDLE_LAVA,     // lava lamp: blobs rise and merge, ランドルフ shows through reversed
    IDLE_SCOPE,    // oscilloscope: a Lissajous trace pulls itself into ランドルフ and back
    IDLE_PACHINKO, // balls bounce down the pins; the jackpot slot flashes 大当り
    IDLE_WANTED,   // six stars climb, flash and drain under a police light bar
    IDLE_MISSION,  // MISSION PASSED stamp and rolling cash, or now and then WASTED
    IDLE_DRIVE,    // sunset drive: palms passing on a road toward a striped sun
    IDLE_SKYLINE,  // neon towers, a helicopter searchlight, ランドルフ on a news ticker
    IDLE_POND,     // ripple pond: every key drops a stone, fast typing makes bigger rings
    IDLE_FIREWORKS, // fireworks: every key launches a rocket that bursts into sparks
    IDLE_SAND,     // sand timer: keys pour sand from a spout that sweeps side to side; full, the floor opens and drains
    IDLE_WARP,     // warp: stars stream past at your typing speed
    IDLE_TAPE,     // punch tape: every key punches a row spelling RANDOLF; chads fill a bin
    IDLE_SEISMO,   // seismograph: every key is a tremor on the scrolling paper
    IDLE_SODA,     // soda: keys send bubbles up the glass to pop at the surface
    IDLE_STORM,    // thunderstorm: typing rains and charges the cloud until lightning strikes
    IDLE_SCRATCH,  // scratch card: a coin scratches the foil off the logo, key by key
    IDLE_GARDEN,   // garden: every key grows the plant; it flowers, drops its petals, regrows
    IDLE_SNOW,     // snow shake: snow settles on the logo, keys shake it loose
    IDLE_BLOCKS,   // ランドルフ as 3D blocks: tumble one by one, line up, hold
    IDLE_TERRAIN,  // terrain flyover: wireframe hills rushing past under a small moon
    IDLE_TORII,    // torii tunnel: flying through gates on a path that bends one way, then the other
    IDLE_KAI,      // 開 in 3D: a solid kai turning back and forth
    IDLE_LANTERNS, // paper lanterns swaying on their cords and slowly turning
    IDLE_CRANE,    // origami crane: a wireframe paper crane flapping as it turns
    IDLE_BALLBOX,  // ball in a box: a shaded ball bouncing in a slowly turning wireframe box
    IDLE_HEATMAP,  // key heatmap: your keys shaded by how much you press them; total below
    IDLE_STATS,    // session stats: keys, peak WPM and time typing, in digits that roll like an odometer
    IDLE_FLOCK,    // flock: little birds swirling together; typing startles them
    IDLE_LIFE,     // life: Game of Life; every key drops a glider in
    IDLE_VI,       // VI: a pen traces a big VI round its corners up close, then pulls back to reveal it
    IDLE_SHOOTER,   // space shooter: every key fires; bugs swoop in loops, a cleared wave flies back in
    IDLE_SKYSCRAPER, // skyscraper: a crane builds a floor per few keys; zoom out to a night skyline, demolish, rebuild
    IDLE_SHISHI,    // shishi-odoshi: keys fill the bamboo tube; it tips, pours and clacks back (カン)
    IDLE_CANDLE,    // candle: the flame flickers, leans when you type, and slowly burns down
    IDLE_CAT,       // sleepy cat on ランドルフ: wakes to watch you type, yawns and sleeps when you stop
    IDLE_ECG,       // heart monitor: typing speed is the heart rate; flatlines when you stop, a key shocks it back
    IDLE_BOUNCE,    // ランドルフ name tag bouncing like the DVD logo; a corner hit celebrates
    IDLE_RAMEN,     // ramen: steam curls up; typing lifts noodles with the chopsticks
    IDLE_BOOT,      // old-PC boot screen sped up by typing; a CRT switch-off into the logo
    IDLE_ANTFARM,   // ant farm: every key digs; the tunnels spell ランドルフ
    IDLE_KNITTING,  // knitting: a stitch per key; the scarf knits ランドルフ, then hearts
    IDLE_AQUARIUM,  // aquarium: keys drop food and the fish race to it
    IDLE_PENDULUM,  // pendulum wave: fourteen pendulums drift into waves and line up again
    IDLE_BALANCED,  // WANNABE · Split keyboard, made with fan-cam
    IDLE_LIKETHAT,  // BLACKPINK How You Like That, following whoever dances the most, with quick pans
    IDLE_DDD,       // EXID DDD, following whoever dances the most, with quick pans
    IDLE_LOVEOPTIONS, // BESTie Love Options, following whoever dances the most, with quick pans
    IDLE_ABRACADABRA, // Brown Eyed Girls Abracadabra, a lead in every shot, cutting where the video cuts
    IDLE_ITZYCAKEDANCEPRACTICEK, // ITZY "CAKE" Dance Practice (4K) · Balanced, made with fan-cam
    IDLE_SCREENS
};

// Mega screens take most of the flash (about 1.4 MB each), so only one of them can be switched on.
#define IDLE_MEGA(X) X(IDLE_BALANCED) X(IDLE_LIKETHAT) X(IDLE_DDD) X(IDLE_LOVEOPTIONS) X(IDLE_ABRACADABRA) X(IDLE_ITZYCAKEDANCEPRACTICEK)

// The dances with a side for each half (screens/<name>/left and right). fan-cam keeps this up to date.
#define IDLE_TWO(X) X(IDLE_BALANCED)

#define IDLE_BUF_SIZE 512 // 128x32 raw OLED buffer

typedef struct {
    uint32_t t;    // ms since this screen was shown
    uint32_t idle; // ms since the last keypress (either half)
    uint8_t  wpm;  // current typing speed
    bool     key;  // a key was pressed since the previous frame
    bool     rest; // idle long enough that the screen should hold still (so it can time out)
    uint32_t now;  // a running ms clock (for the stats: time spent typing)
    uint8_t  nkeys;       // keys pressed since the previous frame (for the heatmap and stats),
    const uint8_t *keys;  // each an IDLE_KEY(); 0 if not known
    bool    song;         // a dance's song is playing: show the frame for song_ms
    int32_t song_ms;      // how far into the dance the music is (negative: it hasn't started)
} idle_in_t;

// A key's place on the keyboard as you look at it: half 0 = left, 1 = right; row 0..3 (3 = the
// thumb keys); col 0..5 from the left on both halves (left thumbs are cols 3..5, right 0..2).
#define IDLE_KEY(half, row, col) ((uint8_t)((half) << 7 | (row) << 3 | (col)))

// Call once with the katakana logo (raw 512-byte buffer); its art is reused by most screens.
void idle_init(const uint8_t *logo);

// The ID card swaps in when you type "ran". Pachinko also asks for it right after a
// 大当り has played (idle_wants_card returns true once), and holds still until
// idle_resume() is called as the card goes away; then it starts a fresh round.
// idle_resume() on any other screen does nothing.
bool idle_wants_card(uint8_t screen);
void idle_resume(uint8_t screen);

// Mix some entropy into the random screens (rain, sakura, pachinko), e.g. the time.
void idle_seed(uint32_t seed);

// The screen just drawn is in the middle of something it should finish (a dance), so don't rest yet.
extern bool idle_playing;

// Draw a frame of `screen` into raw (512 bytes, right-screen orientation). Call it every
// frame (~50 ms) for the screen being shown; some screens keep state between frames.
void idle_render(uint8_t screen, const idle_in_t *in, uint8_t *raw);
