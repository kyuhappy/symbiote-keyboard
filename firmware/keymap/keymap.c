/* Copyright 2022 ~ 2025 @ Keychron (https://www.keychron.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include QMK_KEYBOARD_H
#include "keychron_common.h"

enum layers{
  MAC_BASE,
  MAC_FN,
  WIN_BASE,
  WIN_FN,
};

#define FN_MAC MO(MAC_FN)
#define FN_WIN MO(WIN_FN)
// Keys above the numpad (Windows layer): 1 = F23 -> Claude app, 2 = F24 -> Downloads
// folder (both opened by hotkeys.py on the PC), 3 = Calculator, 4 = nothing.

// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [MAC_BASE] = LAYOUT_ansi_109(
        KC_ESC,   KC_BRID,  KC_BRIU,  KC_MCTL,  KC_LPAD,  UG_VALD,  UG_VALU,  KC_MPRV,  KC_MPLY,  KC_MNXT,  KC_MUTE,  KC_VOLD,  KC_VOLU,  KC_MUTE,  KC_SNAP,  KC_SIRI,  UG_NEXT,  KC_F13,   KC_F14,   KC_F15,   KC_F16,
        KC_GRV,   KC_1,     KC_2,     KC_3,     KC_4,     KC_5,     KC_6,     KC_7,     KC_8,     KC_9,     KC_0,     KC_MINS,  KC_EQL,   KC_BSPC,  KC_INS,   KC_HOME,  KC_PGUP,  KC_NUM,   KC_PSLS,  KC_PAST,  KC_PMNS,
        KC_TAB,   KC_Q,     KC_W,     KC_E,     KC_R,     KC_T,     KC_Y,     KC_U,     KC_I,     KC_O,     KC_P,     KC_LBRC,  KC_RBRC,  KC_BSLS,  KC_DEL,   KC_END,   KC_PGDN,  KC_P7,    KC_P8,    KC_P9,
        KC_CAPS,  KC_A,     KC_S,     KC_D,     KC_F,     KC_G,     KC_H,     KC_J,     KC_K,     KC_L,     KC_SCLN,  KC_QUOT,            KC_ENT,                                 KC_P4,    KC_P5,    KC_P6,    KC_PPLS,
        KC_LSFT,            KC_Z,     KC_X,     KC_C,     KC_V,     KC_B,     KC_N,     KC_M,     KC_COMM,  KC_DOT,   KC_SLSH,            KC_RSFT,            KC_UP,              KC_P1,    KC_P2,    KC_P3,
        KC_LCTL,  KC_LOPTN, KC_LCMMD,                               KC_SPC,                                 KC_RCMMD, KC_ROPTN, FN_MAC,   KC_RCTL,  KC_LEFT,  KC_DOWN,  KC_RGHT,  KC_P0,              KC_PDOT,  KC_PENT),

    [MAC_FN] = LAYOUT_ansi_109(
        _______,  KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6,    KC_F7,    KC_F8,    KC_F9,    KC_F10,   KC_F11,   KC_F12,   UG_TOGG,  _______,  _______,  UG_TOGG,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,
        UG_TOGG,  UG_NEXT,  UG_VALU,  UG_HUEU,  UG_SATU,  UG_SPDU,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  UG_PREV,  UG_VALD,  UG_HUED,  UG_SATD,  UG_SPDD,  _______,  _______,  _______,  _______,  _______,  _______,            _______,                                _______,  _______,  _______,  _______,
        _______,            _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,            _______,            _______,            _______,  _______,  _______,
        _______,  _______,  _______,                                _______,                                _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,            _______,  _______),

    [WIN_BASE] = LAYOUT_ansi_109(
        KC_ESC,   KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6,    KC_F7,    KC_F8,    KC_F9,    KC_F10,   KC_F11,   KC_F12,   KC_MUTE,  KC_PSCR,  KC_CTANA, UG_NEXT,  KC_F23,   KC_F24,   KC_CALC,  KC_NO,  
        KC_GRV,   KC_1,     KC_2,     KC_3,     KC_4,     KC_5,     KC_6,     KC_7,     KC_8,     KC_9,     KC_0,     KC_MINS,  KC_EQL,   KC_BSPC,  KC_INS,   KC_HOME,  KC_PGUP,  KC_NUM,   KC_PSLS,  KC_PAST,  KC_PMNS,
        KC_TAB,   KC_Q,     KC_W,     KC_E,     KC_R,     KC_T,     KC_Y,     KC_U,     KC_I,     KC_O,     KC_P,     KC_LBRC,  KC_RBRC,  KC_BSLS,  KC_DEL,   KC_END,   KC_PGDN,  KC_P7,    KC_P8,    KC_P9,
        KC_CAPS,  KC_A,     KC_S,     KC_D,     KC_F,     KC_G,     KC_H,     KC_J,     KC_K,     KC_L,     KC_SCLN,  KC_QUOT,            KC_ENT,                                 KC_P4,    KC_P5,    KC_P6,    KC_PPLS,
        KC_LSFT,            KC_Z,     KC_X,     KC_C,     KC_V,     KC_B,     KC_N,     KC_M,     KC_COMM,  KC_DOT,   KC_SLSH,            KC_RSFT,            KC_UP,              KC_P1,    KC_P2,    KC_P3,
        KC_LCTL,  KC_LWIN,  KC_LALT,                                KC_SPC,                                 KC_RALT,  KC_RWIN,  FN_WIN,   KC_RCTL,  KC_LEFT,  KC_DOWN,  KC_RGHT,  KC_P0,              KC_PDOT,  KC_PENT),

    [WIN_FN] = LAYOUT_ansi_109(
        _______,  KC_BRID,  KC_BRIU,  KC_TASK,  KC_FILE,  UG_VALD,  UG_VALU,  KC_MPRV,  KC_MPLY,  KC_MNXT,  KC_MUTE,  KC_VOLD,  KC_VOLU,  UG_TOGG,  _______,  _______,  UG_TOGG,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,
        UG_TOGG,  UG_NEXT,  UG_VALU,  UG_HUEU,  UG_SATU,  UG_SPDU,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  UG_PREV,  UG_VALD,  UG_HUED,  UG_SATD,  UG_SPDD,  _______,  _______,  _______,  _______,  _______,  _______,            _______,                                _______,  _______,  _______,  _______,
        _______,            _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,            _______,            _______,            _______,  _______,  _______,
        _______,  _______,  _______,                                _______,                                _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,            _______,  _______),
};

#if defined(ENCODER_MAP_ENABLE)
const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {
    [MAC_BASE] = {ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [MAC_FN]   = {ENCODER_CCW_CW(UG_VALD, UG_VALU) },
    [WIN_BASE] = {ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [WIN_FN]   = {ENCODER_CCW_CW(UG_VALD, UG_VALU) }
};
#endif// ENCODER_MAP_ENABLE

// ---------------------------------------------------------------------------
// Jump to the bootloader on request from the PC, so a new firmware can be
// flashed without unplugging the keyboard and holding Esc.
// Raw HID report: 07 00 B0 'B' 'O' 'O' 'T'  (VIA custom value, channel 0).
// The reply goes out first; the jump happens about 150 ms later.
static uint32_t boot_requested_at = 0;

// Notification overlay: 07 00 B1 from the PC starts a 3-second white ripple
// drawn over whatever effect is showing (rgb_matrix_user.inc, notice_amount).
uint32_t notice_at = 0;
uint8_t  notice_on = 0;
volatile uint8_t blob_ev_req = 0; // effect 32: start the "breakout" now (07 00 B8)
volatile uint8_t notice_kind_req = 0; // 0 Slack (white), 1 KakaoTalk (yellow)
// Requests from the PC / key handler. They only raise a flag; the lighting code
// stamps the start time once per frame (reading the clock per LED stalled the
// keyboard, see rgb_matrix_user.inc ov_frame).
volatile uint8_t notice_req = 0, ov_error_req = 0, ov_party_req = 0, clip_req = 0;

// More overlays set by the PC status light (07 00 B2..B7):
//   B2 s0 s1 s2 s3  session keys above the numpad (0 none, 1 working, 2 waiting, 3 done,
//                   4 hard orange blink - key 4 when any session needs approval)
//   B3 on           Korean input mode -> Korean/English key glows
//   B4 pct          usage gauge on F1..F12 (255 = hidden)
//   B5              red error flash      B6   fireworks (task done)
//   B7 on           night mode (darker, warmer)
uint8_t  ov_sessions[4] = {0, 0, 0, 0};
uint8_t  ov_ime = 0, ov_gauge = 255, ov_night = 0;
uint32_t ov_error_at = 0, ov_party_at = 0;
uint8_t  ov_error_on = 0, ov_party_on = 0;
uint8_t  typing_heat = 0; // rises with each key press, cools in the lighting code

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length >= 7 && data[1] == 0x00 && data[2] == 0xB2) { // session keys
        for (uint8_t s = 0; s < 4; s++) ov_sessions[s] = data[3 + s] <= 4 ? data[3 + s] : 0;
        return;
    }
    if (length >= 4 && data[1] == 0x00 && data[2] == 0xB3) { ov_ime = data[3] ? 1 : 0; return; }   // Korean mode
    if (length >= 4 && data[1] == 0x00 && data[2] == 0xB4) { ov_gauge = data[3]; return; }         // usage %, 255 off
    if (length >= 3 && data[1] == 0x00 && data[2] == 0xB5) { ov_error_req = 1; return; } // red flash
    if (length >= 3 && data[1] == 0x00 && data[2] == 0xB6) { ov_party_req = 1; return; } // fireworks
    if (length >= 3 && data[1] == 0x00 && data[2] == 0xB8) { blob_ev_req = 1; return; } // symbiote breakout
    if (length >= 4 && data[1] == 0x00 && data[2] == 0xB7) { ov_night = data[3] ? 1 : 0; return; } // night mode
    if (length >= 3 && data[1] == 0x00 && data[2] == 0xB1) {
        notice_kind_req = length >= 4 ? data[3] : 0;
        notice_req      = 1;
        return; // reply echoes the request
    }
    if (length >= 7 && data[1] == 0x00 && data[2] == 0xB0 && data[3] == 'B' && data[4] == 'O' && data[5] == 'O' && data[6] == 'T') {
        boot_requested_at = timer_read32() | 1; // never 0
        return;                                 // reply echoes the request
    }
    data[0] = id_unhandled;
}

void housekeeping_task_user(void) {
    if (boot_requested_at && timer_elapsed32(boot_requested_at) > 150) {
        reset_keyboard();
    }
}

// ---------------------------------------------------------------------------
// Ctrl+C / Ctrl+V light effect (Cmd+C / Cmd+V on the Mac layers too).
// Only records that the combo was pressed and where the key is; the lighting
// code (rgb_matrix_user.inc, clip_amount) draws it. Nothing is stored or sent.
uint32_t clip_at   = 0;
uint8_t  clip_kind = 0; // 0 none, 1 copy, 2 paste
uint8_t  clip_x = 0, clip_y = 0;

// Enter / numpad Enter: a small firework around the key (rgb_matrix_user.inc).
volatile uint8_t enter_req = 0;
volatile uint8_t blob_touch_req = 0; // effect 32 ORANGE_BLOB
volatile int8_t  blob_knob      = 0; // effect 32: knob turns (+ right, - left) not yet applied
volatile uint8_t blob_poke_req  = 0; // effect 32: knob pressed
uint8_t          blob_touch_x = 0, blob_touch_y = 0;
uint8_t          enter_x = 0, enter_y = 0;

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    // The knob. While the symbiote (effect 32) shows, turning drags it left /
    // right and pressing pokes it; otherwise it keeps its normal job (volume,
    // mute). Encoder events have no matrix position, so they stop here either way.
    bool blob_shown = rgb_matrix_get_mode() == RGB_MATRIX_CUSTOM_ORANGE_BLOB;
    if (IS_ENCODEREVENT(record->event)) {
        if (!blob_shown) return true;
        if (record->event.pressed) {
            int8_t d  = record->event.type == ENCODER_CW_EVENT ? 1 : -1;
            int8_t k  = blob_knob + d;
            blob_knob = k > 8 ? 8 : k < -8 ? -8 : k;
        }
        return false;
    }
    if (blob_shown && keycode == KC_MUTE) { // knob press (the only Mute key on the base layer)
        if (record->event.pressed) blob_poke_req = 1;
        return false;
    }
    if (record->event.pressed) typing_heat = typing_heat > 241 ? 255 : typing_heat + 14;
    if (record->event.pressed) { // effect 32: the orange drop comes to the pressed key
        uint8_t led = g_led_config.matrix_co[record->event.key.row][record->event.key.col];
        if (led != NO_LED) {
            blob_touch_x   = g_led_config.point[led].x;
            blob_touch_y   = g_led_config.point[led].y;
            blob_touch_req = 1;
        }
    }
    if (record->event.pressed && (keycode == KC_ENT || keycode == KC_PENT)) {
        uint8_t led = g_led_config.matrix_co[record->event.key.row][record->event.key.col];
        if (led != NO_LED) {
            enter_x   = g_led_config.point[led].x;
            enter_y   = g_led_config.point[led].y;
            enter_req = 1; // started by the lighting code
        }
    }
    if (record->event.pressed && (keycode == KC_C || keycode == KC_V)) {
        uint8_t mods = get_mods();
        if ((mods & MOD_MASK_CTRL) || (mods & MOD_MASK_GUI)) {
            uint8_t led = g_led_config.matrix_co[record->event.key.row][record->event.key.col];
            if (led != NO_LED) {
                clip_x = g_led_config.point[led].x;
                clip_y = g_led_config.point[led].y;
                clip_req = keycode == KC_C ? 1 : 2; // started by the lighting code
            }
        }
    }
    return true;
}
