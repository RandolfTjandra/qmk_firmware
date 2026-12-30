#pragma once
// Just enough of QMK to run oled_user.c on a desktop (tools/preview/dance_sync.py). The test sets these.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define MATRIX_ROWS 8
#define TAPPING_TERM 200
#define RPC_M2S_BUFFER_SIZE 32
typedef struct { uint8_t row, col; } keypos_t;
typedef struct { keypos_t key; bool pressed; uint16_t time; } keyevent_t;
typedef struct { keyevent_t event; struct { uint8_t count; } tap; } keyrecord_t;
typedef void (*rpc_fn)(uint8_t, const void *, uint8_t, void *);
extern uint32_t stub_now, stub_last_key, layer_state;
extern bool     stub_master;
extern uint8_t  stub_oled[512];
extern rpc_fn   stub_handler, stub_other; // this half's handler; the other half's
enum { KC_A = 4, KC_Z = 29, KC_BSPC = 42, KC_SPC = 44, RPC_ID_USER_IDLE_SCREEN = 1, MOD_MASK_CTRL = 1, MOD_MASK_SHIFT = 2, MOD_MASK_ALT = 4, MOD_MASK_GUI = 8 };
#define MO(n) (0x5220 | (n))
#define IS_QK_MOD_TAP(k) false
#define IS_QK_LAYER_TAP(k) false
#define QK_MOD_TAP_GET_TAP_KEYCODE(k) (k)
#define QK_LAYER_TAP_GET_TAP_KEYCODE(k) (k)
#define IS_MODIFIER_KEYCODE(k) ((k) >= 0xE0)
#define IS_QK_MOMENTARY(k) (((k) & 0xFFE0) == 0x5220)
#define TIMER_DIFF_16(a, b) ((uint16_t)((a) - (b)))
static inline uint32_t timer_read32(void) { return stub_now; }
static inline uint32_t timer_elapsed32(uint32_t t) { return stub_now - t; }
static inline uint32_t last_input_activity_time(void) { return stub_last_key; }
static inline uint32_t last_input_activity_elapsed(void) { return stub_now - stub_last_key; }
static inline bool     is_keyboard_master(void) { return stub_master; }
static inline uint8_t  get_current_wpm(void) { return 0; }
static inline uint8_t  get_mods(void) { return 0; }
static inline uint8_t  get_oneshot_mods(void) { return 0; }
static inline uint8_t  get_highest_layer(uint32_t s) { return 0; }
static inline void     oled_write_raw(const char *b, uint16_t n) { memcpy(stub_oled, b, n); }
static inline void     transaction_register_rpc(int id, rpc_fn f) { stub_handler = f; }
static inline bool     transaction_rpc_exec(int id, uint8_t n, const void *b, uint8_t rn, void *r) { if (stub_other) stub_other(n, b, rn, r); return stub_other != 0; }
