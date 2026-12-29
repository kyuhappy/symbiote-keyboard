// RIPPLE_OUT: deep-orange rings spreading out from the keyboard center.
//
// Same geometry as QMK's CYCLE_OUT_IN (effect 8 on this board), but instead of
// rotating the hue it is always one fixed deep orange (the color picked in VIA
// is ignored) and a bright band of *brightness* moves outward over a dim base.
// Brightness and speed follow the normal settings.
//
// Listed after Keychron's PER_KEY_RGB (23) and MIXED_RGB (24), so it is effect 25.

RGB_MATRIX_EFFECT(RIPPLE_OUT)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#    ifndef RIPPLE_OUT_FLOOR_DIV
#        define RIPPLE_OUT_FLOOR_DIV 5 // dim base = 1/5 of the set brightness
#    endif
#    ifndef RIPPLE_OUT_SPACING
#        define RIPPLE_OUT_SPACING 3 // larger = rings closer together
#    endif
#    ifndef RIPPLE_OUT_HUE
#        define RIPPLE_OUT_HUE 4 // deep orange (QMK hue 0-255), picked on the keyboard 2026-12-07
#    endif

static HSV RIPPLE_OUT_math(HSV hsv, int16_t dx, int16_t dy, uint8_t dist, uint8_t time) {
    hsv.h = RIPPLE_OUT_HUE; // fixed color, VIA color setting ignored
    hsv.s = 255;

    // phase falls with distance and rises with time -> crests travel outward
    uint8_t wave = sin8((uint8_t)(RIPPLE_OUT_SPACING * dist / 2) - time);
    wave         = scale8(wave, wave); // narrower, brighter crest

    uint8_t floor_v = hsv.v / RIPPLE_OUT_FLOOR_DIV;
    hsv.v           = floor_v + scale8(hsv.v - floor_v, wave);
    return hsv;
}

static void status_put(effect_params_t *params, uint8_t i, uint8_t h, uint8_t s, uint8_t v); // below

bool RIPPLE_OUT(effect_params_t *params) {
    // same as effect_runner_dx_dy_dist, but drawn through status_put so the
    // LED color fix and the Ctrl+C / Ctrl+V overlay apply here too
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint8_t time = scale16by8(g_rgb_timer, rgb_matrix_config.speed / 2);
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        int16_t dx   = g_led_config.point[i].x - k_rgb_matrix_center.x;
        int16_t dy   = g_led_config.point[i].y - k_rgb_matrix_center.y;
        uint8_t dist = sqrt16(dx * dx + dy * dy);
        HSV     hsv  = RIPPLE_OUT_math(rgb_matrix_config.hsv, dx, dy, dist, time);
        status_put(params, i, hsv.h, hsv.s, hsv.v);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#endif

// ===========================================================================
// Status-light effects, 26-30. Keep this order: the PC script uses the numbers.
//   26 BLUE_RAIN          working    blue drops falling with trails
//   27 GREEN_SWEEP        done       green wave flowing left -> right
//   28 WHITE_DIAG_RIPPLE  notice     white rings from just past the top-right
//                                    corner, fading out by mid-keyboard
//   29 IDLE_RAINDROP      idle       soft white shimmer; each key press drops an
//                                    orange ring that spreads ~2 keys and fades
//   30 WINE_GLASS         usage      dark red wine sloshing in a glass; the
//                                    *speed* setting is the fill level (0-255)
//   31 ORANGE_WHITE_SPLIT idle (2nd) orange | white, split by a diagonal
//                                    through the center, soft gradient between;
//                                    an orange "Claude" key wanders the numpad
//   32 ORANGE_BLOB        idle (3rd) white board, one lump of orange jelly
//                                    roaming on curving diagonals with a soft
//                                    trail, flattening on edges, following keys
//   33 VOICE_WAVE         working    a talking voice: a blue line through the
//               (2nd)                middle that swells up and down with speech
// Colors are fixed in code (the VIA color is ignored). Brightness follows the
// normal setting. Board coordinates: x 0..224 (left->right), y 0..64 (top->bottom).
// ===========================================================================

RGB_MATRIX_EFFECT(BLUE_RAIN)
RGB_MATRIX_EFFECT(GREEN_SWEEP)
RGB_MATRIX_EFFECT(WHITE_DIAG_RIPPLE)
RGB_MATRIX_EFFECT(IDLE_RAINDROP)
RGB_MATRIX_EFFECT(WINE_GLASS)
RGB_MATRIX_EFFECT(ORANGE_WHITE_SPLIT)
RGB_MATRIX_EFFECT(ORANGE_BLOB)
RGB_MATRIX_EFFECT(VOICE_WAVE)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#    define STATUS_HUE_BLUE 170
#    define STATUS_HUE_GREEN 85
#    define STATUS_HUE_ORANGE RIPPLE_OUT_HUE
#    define STATUS_HUE_WINE 0 // pure red

// Color fix for one LED whose own tint is off: on this board the I key (LED 49)
// looks purple in white, so its red and blue are turned down a little.
// Applied to effects 26-30 only. Set LED_FIX_INDEX to 255 to turn it off.
#    ifndef LED_FIX_INDEX
#        define LED_FIX_INDEX 49
#    endif
#    ifndef LED_FIX_R
#        define LED_FIX_R 190 // 255 = unchanged
#    endif
#    ifndef LED_FIX_G
#        define LED_FIX_G 255
#    endif
#    ifndef LED_FIX_B
#        define LED_FIX_B 165
#    endif
// ---- Ctrl+C / Ctrl+V overlay ------------------------------------------------
// keymap.c records the press (time, which, key position). For CLIP_MS after it,
// every custom effect gets a white ring blended over its own colors:
//   copy  (1): a ring closes in from the edges onto the C key, which then flashes
//   paste (2): the V key flashes and a ring bursts outward from it
extern uint32_t clip_at;
extern uint8_t  clip_kind, clip_x, clip_y;
// Elapsed ms of each timed overlay, computed once per frame in ov_frame()
static uint32_t ov_t_clip, ov_t_notice, ov_t_error, ov_t_party;
#    ifndef CLIP_MS
#        define CLIP_MS 650
#    endif
#    ifndef CLIP_REACH
#        define CLIP_REACH 120 // ring travel (board units)
#    endif
#    ifndef CLIP_WIDTH
#        define CLIP_WIDTH 14 // ring half-width
#    endif
static uint32_t status_isqrt32(uint32_t n); // below

static uint8_t clip_amount(uint8_t i) {
    if (!clip_kind) return 0;
    uint32_t t = ov_t_clip;
    if (t >= CLIP_MS) return 0;
    uint8_t  p    = t * 255 / CLIP_MS;
    int32_t  dx   = g_led_config.point[i].x - clip_x;
    int32_t  dy   = g_led_config.point[i].y - clip_y;
    uint32_t dist = status_isqrt32((uint32_t)(dx * dx + dy * dy) * 256); // 1/16 units
    uint32_t r;
    uint8_t  amp, spot = 0;
    if (clip_kind == 1) { // copy: closing in, the key lights up at the end
        r   = (uint32_t)CLIP_REACH * 16 * (255 - ease8InOutQuad(p)) / 255;
        amp = p < 64 ? p * 4 : 255;
        if (p > 170 && dist < 12 * 16) spot = 255 - (p > 220 ? (p - 220) * 7 : (220 - p) * 5);
    } else { // paste: flash on the key, then a ring bursts out and fades
        r   = (uint32_t)CLIP_REACH * 16 * ease8InOutQuad(p) / 255;
        amp = 255 - p;
        if (p < 64 && dist < 12 * 16) spot = 255 - p * 4;
    }
    int32_t off = (int32_t)dist - (int32_t)r;
    if (off < 0) off = -off;
    uint8_t k = 0;
    if (off < CLIP_WIDTH * 16) k = scale8(ease8InOutQuad(255 - off * 255 / (CLIP_WIDTH * 16)), amp);
    return k > spot ? k : spot;
}

// ---- notification overlay (Slack / KakaoTalk) -------------------------------
// Started by the PC (07 00 B1, see keymap.c). For NOTICE_MS the area near the
// top-right corner dims a little and white rings sweep through it from just
// off the board, so it shows on any effect, white ones included.
#    ifndef WHITE_RIPPLE_CX
#        define WHITE_RIPPLE_CX 244 // shared with effect 28
#    endif
#    ifndef WHITE_RIPPLE_CY
#        define WHITE_RIPPLE_CY -18
#    endif
#    ifndef WHITE_RIPPLE_RADIUS
#        define WHITE_RIPPLE_RADIUS 150
#    endif
extern uint32_t notice_at;
extern uint8_t  notice_on;
extern volatile uint8_t notice_kind_req;
static uint8_t notice_kind; // 0 white (Slack), 1 yellow (KakaoTalk)
#    ifndef NOTICE_MS
#        define NOTICE_MS 3000
#    endif
#    ifndef NOTICE_DIM
#        define NOTICE_DIM 170 // how much the area under the ripple is darkened (0-255)
#    endif
// returns ring brightness (0-255); *dim gets how much to darken the base
static uint8_t notice_amount(uint8_t i, uint8_t *dim) {
    *dim = 0;
    if (!notice_on) return 0;
    uint32_t t = ov_t_notice;
    if (t >= NOTICE_MS) return 0;
    // envelope: quick fade-in, slow fade-out over the last 700 ms
    uint8_t env = t < 150 ? t * 255 / 150 : (t > NOTICE_MS - 700 ? (NOTICE_MS - t) * 255 / 700 : 255);
    int32_t dx = g_led_config.point[i].x - WHITE_RIPPLE_CX;
    int32_t dy = g_led_config.point[i].y - WHITE_RIPPLE_CY;
    uint32_t d2 = dx * dx + dy * dy;
    if (d2 >= (uint32_t)WHITE_RIPPLE_RADIUS * WHITE_RIPPLE_RADIUS) return 0;
    uint16_t dist = sqrt16((uint16_t)d2);
    uint8_t  fade = 255 - dist * 255 / WHITE_RIPPLE_RADIUS;
    fade          = ((uint16_t)fade + scale8(fade, fade)) / 2;
    fade          = scale8(qadd8(fade, fade / 2), env);
    uint8_t time  = (t * 80) >> 8; // same pace as effect 28 at speed 160
    uint8_t wave  = sin8((uint8_t)(dist * 2) - time);
    wave          = scale8(wave, wave);
    *dim          = scale8(NOTICE_DIM, fade);
    return scale8(wave, fade);
}

// ---- more overlays, set by the PC (see keymap.c, 07 00 B2..B7) ---------------
extern uint8_t  ov_sessions[4]; // 0 none, 1 working, 2 waiting, 3 done
extern uint8_t  ov_ime;         // 1 = Korean input mode
extern uint8_t  ov_gauge;       // usage % (0-100), 255 = hidden
extern uint8_t  ov_night;       // 1 = night mode
extern uint32_t ov_error_at, ov_party_at;
extern uint8_t  ov_error_on, ov_party_on;

#    ifndef OV_ERROR_MS
#        define OV_ERROR_MS 700
#    endif
// Fireworks shells: center (board units, x 0-224, y 0-64), start and length
// (ms), final ring radius, color. Ends with one big golden burst.
typedef struct {
    uint8_t  x, y;
    uint16_t at, life;
    uint8_t  size, hue, sat;
} ov_shell_t;
static const ov_shell_t ov_shells[] = {
    {112, 28, 60, 900, 70, 28, 170},    // gold, center
    {40, 18, 380, 850, 55, 0, 230},     // red, left
    {185, 22, 620, 850, 55, 150, 220},  // blue, right
    {75, 46, 880, 850, 50, 213, 200},   // pink, lower left
    {150, 44, 1100, 850, 50, 85, 220},  // green, lower right
    {205, 50, 1300, 800, 45, 43, 230},  // yellow, numpad
    {112, 32, 1550, 1250, 150, 30, 150} // finale: big gold
};
#    define OV_SHELLS (sizeof(ov_shells) / sizeof(ov_shells[0]))
#    ifndef OV_PARTY_MS
#        define OV_PARTY_MS 2800
#    endif
#    ifndef OV_GAUGE_MIX
#        define OV_GAUGE_MIX 150 // how strongly the function-row gauge tints its keys
#    endif
#    ifndef OV_NIGHT_LEVEL
#        define OV_NIGHT_LEVEL 100 // night brightness (of 255)
#    endif

// key positions, looked up once from the matrix
static uint8_t ov_led_slot[4] = {255, 255, 255, 255}; // 4 keys above the numpad
static uint8_t ov_led_ime     = 255;                  // right Alt = Korean/English key
static uint8_t ov_fn_x0, ov_fn_x1;                    // F1 .. F12 span (x)
static bool    ov_ready = false;

static void ov_init(void) {
    for (uint8_t s = 0; s < 4; s++) ov_led_slot[s] = g_led_config.matrix_co[s][19]; // rows 0-3, col 19
    ov_led_ime = g_led_config.matrix_co[5][10];
    ov_fn_x0   = g_led_config.point[g_led_config.matrix_co[0][1]].x;
    ov_fn_x1   = g_led_config.point[g_led_config.matrix_co[0][12]].x;
    ov_ready   = true;
}

static void ov_mix(uint8_t *r, uint8_t *g, uint8_t *b, rgb_t c, uint8_t k) {
    uint8_t keep = 255 - k;
    *r = scale8(*r, keep) + scale8(c.r, k);
    *g = scale8(*g, keep) + scale8(c.g, k);
    *b = scale8(*b, keep) + scale8(c.b, k);
}

static uint8_t ov_hash(uint8_t a, uint8_t b) {
    uint8_t h = (uint8_t)(a * 167u + b * 89u + 41u);
    h ^= h >> 3;
    h = (uint8_t)(h * 53u + 11u);
    return h ^ (h >> 5);
}

// Once per frame: start requested overlays, update their elapsed times, end
// finished ones. Uses g_rgb_timer (set once per frame by the lighting task) -
// calling timer_read32() for every LED made the keyboard stall for seconds.
extern volatile uint8_t notice_req, ov_error_req, ov_party_req, clip_req;
static uint32_t         ov_frame_at = 0xFFFFFFFF;

// Enter key: a small firework bursts around the key that was pressed. Up to
// ENTER_SLOTS run at once (fast typing just reuses the oldest), so the work per
// frame stays the same however often Enter is hit.
extern volatile uint8_t enter_req;
extern uint8_t          enter_x, enter_y;
#    ifndef ENTER_MS
#        define ENTER_MS 700 // length of one burst
#    endif
#    ifndef ENTER_SIZE
#        define ENTER_SIZE 34 // final ring radius (board units; a key is about 15)
#    endif
#    define ENTER_SLOTS 3
typedef struct {
    uint32_t at;
    uint8_t  x, y, hue, on;
} enter_burst_t;
static enter_burst_t enter_bursts[ENTER_SLOTS];
static uint8_t       enter_next;

static void ov_frame(void) {
    uint32_t now = g_rgb_timer;
    if (now == ov_frame_at) return;
    ov_frame_at = now;
    if (enter_req) {
        static const uint8_t hues[] = {28, 0, 150, 213, 85, 43, 120}; // gold red blue pink green yellow cyan
        enter_burst_t       *e      = &enter_bursts[enter_next];
        enter_next                  = (enter_next + 1) % ENTER_SLOTS;
        e->at                       = now;
        e->x                        = enter_x;
        e->y                        = enter_y;
        e->hue                      = hues[(uint8_t)(now >> 4) % sizeof(hues)];
        e->on                       = 1;
        enter_req                   = 0;
    }
    for (uint8_t s = 0; s < ENTER_SLOTS; s++) {
        if (enter_bursts[s].on && now - enter_bursts[s].at >= ENTER_MS) enter_bursts[s].on = 0;
    }
    if (clip_req) {
        clip_kind = clip_req;
        clip_at   = now;
        clip_req  = 0;
    }
    if (notice_req) {
        notice_at   = now;
        notice_on   = 1;
        notice_kind = notice_kind_req;
        notice_req = 0;
    }
    if (ov_error_req) {
        ov_error_at  = now;
        ov_error_on  = 1;
        ov_error_req = 0;
    }
    if (ov_party_req) {
        ov_party_at  = now;
        ov_party_on  = 1;
        ov_party_req = 0;
    }
    ov_t_clip   = now - clip_at;
    ov_t_notice = now - notice_at;
    ov_t_error  = now - ov_error_at;
    ov_t_party  = now - ov_party_at;
    if (clip_kind && ov_t_clip >= CLIP_MS) clip_kind = 0;
    if (notice_on && ov_t_notice >= NOTICE_MS) notice_on = 0;
    if (ov_error_on && ov_t_error >= OV_ERROR_MS) ov_error_on = 0;
    if (ov_party_on && ov_t_party >= OV_PARTY_MS) ov_party_on = 0;
}

static void status_set(effect_params_t *params, uint8_t i, uint8_t r, uint8_t g, uint8_t b) {
    ov_frame();
    if (!ov_ready) ov_init();
    uint8_t top = rgb_matrix_config.hsv.v;
    bool    row = g_led_config.point[i].y < 6; // top row (y = 0)

    // usage gauge on F1..F12: green -> yellow -> red as it fills
    if (ov_gauge <= 100 && row && g_led_config.point[i].x + 4 >= ov_fn_x0 && g_led_config.point[i].x <= ov_fn_x1 + 4) {
        int16_t span = ov_fn_x1 - ov_fn_x0 + 16;                   // 12 keys incl. key width
        int16_t fill = (int16_t)ov_gauge * span / 100;             // filled length
        int16_t pos  = g_led_config.point[i].x - (ov_fn_x0 - 8);   // left edge of this key
        uint8_t part = pos + 16 <= fill ? 255 : (pos >= fill ? 0 : (fill - pos) * 255 / 16);
        if (part) {
            uint8_t hue = ov_gauge < 50 ? 85 : (ov_gauge < 80 ? 43 : 0);
            ov_mix(&r, &g, &b, rgb_matrix_hsv_to_rgb((hsv_t){hue, 255, top}), scale8(OV_GAUGE_MIX, part));
        }
    }

    // one key per Claude session above the numpad
    for (uint8_t s = 0; s < 4; s++) {
        if (i != ov_led_slot[s] || !ov_sessions[s]) continue;
        uint8_t st = ov_sessions[s], hue, v;
        if (st == 1) { // working: slow breathing blue
            hue = STATUS_HUE_BLUE;
            v   = 120 + scale8(135, sin8((uint8_t)(g_rgb_timer >> 4)));
        } else if (st == 2) { // waiting: quicker orange pulse
            hue = STATUS_HUE_ORANGE;
            v   = 90 + scale8(165, sin8((uint8_t)(g_rgb_timer >> 2)));
        } else if (st == 3) { // done: steady green
            hue = STATUS_HUE_GREEN;
            v   = 255;
        } else { // 4 = approval needed: hard on/off orange blink (400 ms each)
            hue = STATUS_HUE_ORANGE;
            v   = (g_rgb_timer / 400) & 1 ? 0 : 255;
        }
        rgb_t c = rgb_matrix_hsv_to_rgb((hsv_t){hue, 255, scale8(top, v)});
        r = c.r, g = c.g, b = c.b;
    }

    // Korean input mode: the Korean/English key glows orange
    if (ov_ime && i == ov_led_ime) {
        rgb_t c = rgb_matrix_hsv_to_rgb((hsv_t){STATUS_HUE_ORANGE, 255, top});
        r = c.r, g = c.g, b = c.b;
    }

    // error: one red flash over the whole board
    if (ov_error_on) {
        uint32_t t = ov_t_error;
        if (t < OV_ERROR_MS) {
            uint8_t k = t < 90 ? t * 255 / 90 : 255 - (t - 90) * 255 / (OV_ERROR_MS - 90);
            ov_mix(&r, &g, &b, (rgb_t){top, 0, 0}, scale8(k, 210));
        }
    }

    // done: a fireworks show - a white launch flash, then shells burst one after
    // another across the board (each a bright expanding ring in its own color
    // with glitter twinkling inside), ending in one big golden burst
    if (ov_party_on) {
        uint32_t t = ov_t_party;
        if (t < OV_PARTY_MS) {
            if (t < 90) { // launch flash
                uint8_t k = t < 30 ? t * 150 / 30 : 150 - (t - 30) * 150 / 60;
                ov_mix(&r, &g, &b, (rgb_t){top, top, top}, k);
            }
            uint8_t best = 0;
            rgb_t   col  = {0, 0, 0};
            for (uint8_t s = 0; s < OV_SHELLS; s++) {
                const ov_shell_t *sh = &ov_shells[s];
                if (t < sh->at || t >= sh->at + sh->life) continue;
                uint16_t age  = t - sh->at;
                uint8_t  p    = age * 255 / sh->life;          // 0 -> 255 over its life
                uint8_t  grow = 255 - scale8(255 - p, 255 - p); // fast out, slowing down
                uint8_t  fade = scale8(255 - p, 255 - p) / 2 + (255 - p) / 2;
                int32_t  dx   = g_led_config.point[i].x - sh->x;
                int32_t  dy   = (g_led_config.point[i].y - sh->y) * 2; // rounder on a wide board
                int32_t  dist = status_isqrt32((uint32_t)(dx * dx + dy * dy)) ;
                int32_t  rad  = (int32_t)sh->size * grow / 255;
                int32_t  off  = dist - rad;
                uint8_t  k    = 0;
                if (off > -14 && off < 10) { // the ring, brightest at its edge
                    uint8_t e = off < 0 ? 255 - (-off) * 255 / 14 : 255 - off * 255 / 10;
                    k         = scale8(e, fade);
                }
                if (off <= -14 + 2 && p > 40) { // glitter inside the ring
                    uint8_t h  = ov_hash(i, s * 31 + (uint8_t)(ov_party_at >> 3));
                    uint8_t tw = sin8((uint8_t)(age / 2 + h * 3));
                    if (h < 110 && tw > 170) {
                        uint8_t gk = scale8((tw - 170) * 3, fade);
                        if (gk > k) k = gk;
                    }
                }
                if (k > best) {
                    best = k;
                    col  = rgb_matrix_hsv_to_rgb((hsv_t){sh->hue, sh->sat, top});
                }
            }
            if (best) ov_mix(&r, &g, &b, col, best);
        }
    }

    // Enter: small firework around the key - a white pop on the key, then a
    // colored ring opens and its sparks twinkle out
    {
        uint8_t best = 0, hue = 0, sat = 255;
        for (uint8_t s = 0; s < ENTER_SLOTS; s++) {
            const enter_burst_t *e = &enter_bursts[s];
            if (!e->on) continue;
            uint16_t age  = ov_frame_at - e->at;
            if (age >= ENTER_MS) continue;
            uint8_t  p    = age * 255 / ENTER_MS;
            uint8_t  grow = 255 - scale8(255 - p, 255 - p); // fast out, slowing down
            uint8_t  fade = scale8(255 - p, 255 - p);
            int16_t  dx   = g_led_config.point[i].x - e->x;
            int16_t  dy   = (g_led_config.point[i].y - e->y) * 2; // rounder on a wide board
            uint32_t d2   = (uint32_t)(dx * dx + dy * dy);
            if (d2 > (uint32_t)(ENTER_SIZE + 10) * (ENTER_SIZE + 10)) continue; // outside the burst
            int16_t dist = status_isqrt32(d2);
            int16_t rad  = (int16_t)ENTER_SIZE * grow / 255;
            int16_t off  = dist - rad;
            uint8_t k = 0, s_ = 255;
            if (dist < 6 && age < 160) { // the pop on the key itself
                k  = 255 - age * 255 / 160;
                s_ = 0;
            } else if (off > -10 && off < 7) { // the ring
                uint8_t edge = off < 0 ? 255 - (-off) * 255 / 10 : 255 - off * 255 / 7;
                k            = scale8(edge, fade);
            } else if (off <= -10 && p > 60) { // sparks twinkling inside
                uint8_t h  = ov_hash(i, (uint8_t)(e->at >> 2));
                uint8_t tw = sin8((uint8_t)(age + h * 5));
                if (h < 140 && tw > 160) k = scale8((tw - 160) * 2, fade);
            }
            if (k > best) best = k, hue = e->hue, sat = s_ ? 220 : 0;
        }
        if (best) ov_mix(&r, &g, &b, rgb_matrix_hsv_to_rgb((hsv_t){hue, sat, top}), best);
    }

    // notification ripple (dims the area, then white crests)
    uint8_t dim, k = notice_amount(i, &dim);
    if (dim) {
        r = scale8(r, 255 - dim);
        g = scale8(g, 255 - dim);
        b = scale8(b, 255 - dim);
    }
    if (k && notice_kind == 1) { // KakaoTalk: yellow crests
        uint8_t keep = 255 - k;
        r = scale8(r, keep) + scale8(top, k);
        g = scale8(g, keep) + scale8(scale8(top, 190), k);
        b = scale8(b, keep);
        k = 0;
    }
    // Ctrl+C / Ctrl+V rings
    uint8_t c = clip_amount(i);
    if (c > k) k = c;
    if (k) { // blend toward white
        uint8_t white = scale8(top, k), keep = 255 - k;
        r = scale8(r, keep) + white;
        g = scale8(g, keep) + white;
        b = scale8(b, keep) + white;
    }

    if (i == LED_FIX_INDEX) {
        r = scale8(r, LED_FIX_R);
        g = scale8(g, LED_FIX_G);
        b = scale8(b, LED_FIX_B);
    }
    if (ov_night) { // darker and warmer
        r = scale8(r, OV_NIGHT_LEVEL);
        g = scale8(scale8(g, OV_NIGHT_LEVEL), 220);
        b = scale8(scale8(b, OV_NIGHT_LEVEL), 150);
    }
    rgb_matrix_region_set_color(params->region, i, r, g, b);
}

static void status_put(effect_params_t *params, uint8_t i, uint8_t h, uint8_t s, uint8_t v) {
    hsv_t hsv = {h, s, v};
    rgb_t rgb = rgb_matrix_hsv_to_rgb(hsv);
    status_set(params, i, rgb.r, rgb.g, rgb.b);
}

static uint32_t status_isqrt32(uint32_t n) {
    uint32_t root = 0, bit = 1UL << 30;
    while (bit > n) bit >>= 2;
    while (bit) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

static uint8_t status_hash8(uint8_t n) {
    uint8_t h = (uint8_t)(n * 97u + 31u);
    h ^= h >> 3;
    h = (uint8_t)(h * 29u + 7u);
    return h ^ (h >> 4);
}

// ---- 26 BLUE_RAIN ----------------------------------------------------------
// Each ~1-key-wide lane carries two independent streams of drops, each with
// its own speed and short gaps, so the board is always busy with falling code
// ("hard at work") yet nothing lines up. Purely time-based: no state.
#    ifndef BLUE_RAIN_TRAIL
#        define BLUE_RAIN_TRAIL 34 // trail length behind a drop head (~2.5 rows)
#    endif
// Brightness (0-255) of one stream at height y; *head is set when y is at the
// drop's bright head.
static uint8_t blue_rain_stream(uint8_t seed, uint16_t spd, int16_t y, bool *head) {
    uint8_t  h      = status_hash8(seed);
    uint32_t rate   = (uint32_t)spd * (170u + (h & 127u)) / 256u; // per-stream speed
    uint16_t period = 78 + (status_hash8(seed + 101) & 47);       // short gaps: busy
    uint32_t pos    = (uint32_t)(((uint64_t)g_rgb_timer * rate) >> 11) + h * 5u;
    int16_t  d      = (int16_t)(pos % period) - 10 - y; // >=0 trail, <0 ahead
    uint16_t drop   = 0;
    if (d >= 0 && d < BLUE_RAIN_TRAIL) {
        drop = 255 - (uint16_t)d * 255 / BLUE_RAIN_TRAIL;
    } else if (d < 0 && d > -5) {
        drop = (uint16_t)(5 + d) * 255 / 5; // head entering this row
    }
    if (d > -5 && d < 5) *head = true;
    return ((uint16_t)drop + scale8((uint8_t)drop, (uint8_t)drop)) / 2; // gentle fade
}

bool BLUE_RAIN(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint8_t  top   = rgb_matrix_config.hsv.v;
    uint8_t  floor = top / 10;
    uint16_t spd   = 40 + rgb_matrix_config.speed * 3 / 4; // brisk fall
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t lane = g_led_config.point[i].x / 11;
        int16_t y    = g_led_config.point[i].y;
        bool    head = false;
        uint8_t a    = blue_rain_stream(lane, spd, y, &head);
        uint8_t b    = blue_rain_stream(lane + 64, spd, y, &head);
        uint8_t w    = a > b ? a : b;
        uint8_t sat  = head ? 110 : 255; // bright, whitish heads
        status_put(params, i, STATUS_HUE_BLUE, sat, floor + scale8(top - floor, w));
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 27 GREEN_SWEEP --------------------------------------------------------
// Bright bands travel left -> right; rows wobble a little so it reads as water.
bool GREEN_SWEEP(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint8_t top   = rgb_matrix_config.hsv.v;
    uint8_t floor = top / 5;
    uint8_t time  = scale16by8(g_rgb_timer, rgb_matrix_config.speed / 2);
    // half-speed clock for the wobble. Must wrap on its own: time / 2 would
    // jump back by half a cycle every time `time` wraps (a visible hitch).
    uint8_t slow  = scale16by8(g_rgb_timer, rgb_matrix_config.speed / 4);
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t x      = g_led_config.point[i].x;
        uint8_t y      = g_led_config.point[i].y;
        uint8_t wobble = sin8((uint8_t)(y * 4 + slow)) >> 3; // 0..31
        uint8_t wave   = sin8((uint8_t)(time - x * 3 / 2 + wobble));
        wave           = scale8(wave, wave);
        status_put(params, i, STATUS_HUE_GREEN, 255, floor + scale8(top - floor, wave));
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 28 WHITE_DIAG_RIPPLE --------------------------------------------------
// White rings from a source just *outside* the keyboard, past the top-right
// corner. Only the moving crests light up (nothing stays on), and they fade
// with distance until they die out around mid-keyboard.
#    ifndef WHITE_RIPPLE_CX
#        define WHITE_RIPPLE_CX 244 // source center, off the board (x max 224)
#    endif
#    ifndef WHITE_RIPPLE_CY
#        define WHITE_RIPPLE_CY -18 // above the top row (y min 0)
#    endif
#    ifndef WHITE_RIPPLE_RADIUS
#        define WHITE_RIPPLE_RADIUS 150 // rings die out here (from the source)
#    endif
bool WHITE_DIAG_RIPPLE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint8_t top  = rgb_matrix_config.hsv.v;
    uint8_t time = scale16by8(g_rgb_timer, rgb_matrix_config.speed / 2);
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        int16_t  dx   = g_led_config.point[i].x - WHITE_RIPPLE_CX;
        int16_t  dy   = g_led_config.point[i].y - WHITE_RIPPLE_CY;
        uint32_t d2   = (int32_t)dx * dx + (int32_t)dy * dy; // can exceed 16 bits far from the source
        uint8_t  v    = 0;
        if (d2 < (uint32_t)WHITE_RIPPLE_RADIUS * WHITE_RIPPLE_RADIUS) {
            uint16_t dist = sqrt16((uint16_t)d2);
            uint8_t wave = sin8((uint8_t)(dist * 2) - time);
            wave         = scale8(wave, wave); // dark between crests
            uint8_t fade = 255 - dist * 255 / WHITE_RIPPLE_RADIUS;
            fade         = ((uint16_t)fade + scale8(fade, fade)) / 2; // soft, natural ending
            v            = scale8(scale8(top, wave), qadd8(fade, fade / 2));
        }
        status_put(params, i, 0, 0, v);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 29 IDLE_RAINDROP ------------------------------------------------------
#    ifndef IDLE_RAINDROP_RADIUS
#        define IDLE_RAINDROP_RADIUS 40 // ring stops at ~4 keys from the key
#    endif
#    ifndef IDLE_RAINDROP_RING_SPEED
#        define IDLE_RAINDROP_RING_SPEED 65 // board units per second
#    endif
#    ifndef IDLE_RAINDROP_RING_WIDTH
#        define IDLE_RAINDROP_RING_WIDTH 16
#    endif
bool IDLE_RAINDROP(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint8_t top  = rgb_matrix_config.hsv.v;
    uint8_t base = top / 3; // calm white level
    uint8_t time = scale16by8(g_rgb_timer, qadd8(rgb_matrix_config.speed / 4, 6));
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t x = g_led_config.point[i].x;
        uint8_t y = g_led_config.point[i].y;

        // gentle shimmer: two slow waves crossing, about +-20% of the base level
        uint8_t shim = (sin8((uint8_t)(x * 2 + time)) >> 1) + (sin8((uint8_t)(y * 5 - time + x / 2)) >> 1);
        uint8_t v    = scale8(base, 200) + scale8(base, scale8(shim, 110));

        // orange rings from recent key presses
        uint8_t ring = 0;
#    ifdef RGB_MATRIX_KEYREACTIVE_ENABLED
        for (uint8_t j = 0; j < g_last_hit_tracker.count; j++) {
            // all distances in 1/16 board units, so the ring moves smoothly
            // between keys instead of jumping from one LED to the next
            uint32_t r = (uint32_t)g_last_hit_tracker.tick[j] * IDLE_RAINDROP_RING_SPEED * 16 / 1000;
            if (r >= IDLE_RAINDROP_RADIUS * 16) continue;
            int32_t  dx   = x - g_last_hit_tracker.x[j];
            int32_t  dy   = y - g_last_hit_tracker.y[j];
            uint32_t dist = status_isqrt32((uint32_t)(dx * dx + dy * dy) * 256);
            int32_t  off  = (int32_t)dist - (int32_t)r;
            if (off < 0) off = -off;
            if (off >= IDLE_RAINDROP_RING_WIDTH * 16) continue;
            // soft bell-shaped band: full orange in the middle, eased edges
            uint8_t k    = ease8InOutQuad(255 - off * 255 / (IDLE_RAINDROP_RING_WIDTH * 16));
            k            = qadd8(k, k / 3);
            uint8_t edge = r * 255 / (IDLE_RAINDROP_RADIUS * 16);
            uint8_t fade = 255 - ease8InOutQuad(edge); // strong, then a smooth fade-out
            k            = scale8(k, fade);
            if (k > ring) ring = k;
        }
#    endif
        // white -> the same deep orange as RIPPLE_OUT (approval waiting) as the
        // ring passes. Mixed in RGB so the crest is fully that orange, with no
        // pale/pinkish in-between color.
        rgb_t orange = rgb_matrix_hsv_to_rgb((hsv_t){STATUS_HUE_ORANGE, 255, top});
        uint8_t inv  = 255 - ring;
        status_set(params, i,
                   scale8(v, inv) + scale8(orange.r, ring),
                   scale8(v, inv) + scale8(orange.g, ring),
                   scale8(v, inv) + scale8(orange.b, ring));
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 30 WINE_GLASS ---------------------------------------------------------
// Fill level comes from the speed setting (0 empty .. 255 full) so the PC can
// show the real usage percentage. The surface sloshes: a slow tilt plus a
// small travelling ripple, with a brighter line where the wine meets the air.
bool WINE_GLASS(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint8_t  top   = rgb_matrix_config.hsv.v;
    uint8_t  level = rgb_matrix_config.speed;
    uint16_t t     = g_rgb_timer >> 4;                              // ~62 steps/s, independent of the level
    int16_t  base  = 64 - (int16_t)level * 64 / 255;                // surface y at rest
    int16_t  tilt  = ((int16_t)sin8((uint8_t)(g_rgb_timer / 48)) - 128) / 16; // -8..+7 units at the edges (t / 3, wrap-safe)
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        int16_t x = g_led_config.point[i].x;
        int16_t y = g_led_config.point[i].y;

        int16_t ripple  = ((int16_t)sin8((uint8_t)(x * 2 - t)) - 128) / 40; // -3..+3
        int16_t surface = base + tilt * (x - 112) / 112 + ripple;
        int16_t depth   = y - surface; // >0 inside the wine

        uint8_t h = STATUS_HUE_WINE, s = 255, v;
        if (depth >= 6) {
            // body: deep red, a little darker toward the bottom, slow inner glow
            uint8_t glow = sin8((uint8_t)(x + y * 3 + t / 2)) >> 3; // 0..31
            uint8_t dim  = depth > 40 ? 40 : (uint8_t)depth;
            v            = scale8(top, 150 - dim + glow);
        } else if (depth > -6) {
            // surface line: brighter red
            uint8_t k = 255 - (uint8_t)((depth < 0 ? -depth : depth) * 40);
            // full saturation: brighter, never paler (paler red reads as pink)
            v         = scale8(top, 150 + scale8(105, k));
        } else {
            // empty glass above: barely-there red glow
            v = top / 18;
        }
        status_put(params, i, h, s, v);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 31 ORANGE_WHITE_SPLIT -------------------------------------------------
// A second idle look: the approval-waiting orange on the left, white on the
// right, divided by a 45-degree line "/" through the board center with a soft
// gradient across it. On the numpad a little "Claude" - one orange key with a
// faint glow around it - wanders from key to key, gliding (crossfade) between
// keys and pausing for irregular lengths of time.
#    ifndef SPLIT_GRADIENT
#        define SPLIT_GRADIENT 40 // half-width of the gradient band (board units)
#    endif
#    ifndef WANDER_X_MIN
#        define WANDER_X_MIN 174 // numpad area: x >= this ...
#    endif
#    ifndef WANDER_Y_MIN
#        define WANDER_Y_MIN 10 // ... and below the top row
#    endif
#    ifndef WANDER_NEAR
#        define WANDER_NEAR 18 // neighbor keys (incl. diagonals) are within this
#    endif
#    ifndef WANDER_STEP_MIN
#        define WANDER_STEP_MIN 700 // ms between hops: 700 .. 700 + 1020
#    endif
#    ifndef WANDER_FADE
#        define WANDER_FADE 280 // ms to glide from one key to the next
#    endif
#    ifndef WANDER_HALO
#        define WANDER_HALO 70 // glow on keys next to it (0-255)
#    endif

extern uint8_t typing_heat; // keymap.c: rises with each key press
#    ifndef WANDER_SLEEP_MS
#        define WANDER_SLEEP_MS 600000 // no input for 10 min -> Claude dozes off
#    endif
static bool wander_asleep(void) {
    return last_input_activity_elapsed() > WANDER_SLEEP_MS;
}

static uint8_t  wander_cur = 255, wander_prev = 255;
static uint32_t wander_at, wander_next_at;

static bool wander_area(uint8_t i) {
    return g_led_config.point[i].x >= WANDER_X_MIN && g_led_config.point[i].y >= WANDER_Y_MIN;
}

static uint16_t wander_d2(uint8_t a, uint8_t b) {
    int16_t dx = g_led_config.point[a].x - g_led_config.point[b].x;
    int16_t dy = g_led_config.point[a].y - g_led_config.point[b].y;
    return dx * dx + dy * dy;
}

static void wander_update(bool init) {
    if (init || wander_cur >= RGB_MATRIX_LED_COUNT) {
        uint8_t n = 0, pick = 0;
        for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) {
            if (wander_area(i) && random8_max(++n) == 0) pick = i; // random key in the area
        }
        wander_cur = wander_prev = pick;
        wander_at = wander_next_at = g_rgb_timer;
        return;
    }
    // typing heat cools down over time
    static uint32_t cooled_at;
    if (g_rgb_timer - cooled_at >= 100) {
        cooled_at   = g_rgb_timer;
        uint8_t dec = 1 + typing_heat / 12;
        typing_heat = typing_heat > dec ? typing_heat - dec : 0;
    }
    if (wander_asleep()) return; // stays put and breathes
    if ((int32_t)(g_rgb_timer - wander_next_at) < 0) return;
    // hop to a random neighbor, preferably not straight back
    uint8_t n = 0, pick = wander_prev;
    for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) {
        if (i == wander_cur || i == wander_prev || !wander_area(i)) continue;
        if (wander_d2(i, wander_cur) > WANDER_NEAR * WANDER_NEAR) continue;
        if (random8_max(++n) == 0) pick = i;
    }
    wander_prev    = wander_cur;
    wander_cur     = pick;
    wander_at      = g_rgb_timer;
    // the more you type, the livelier it gets: shorter, steadier pauses
    uint8_t calm   = 255 - typing_heat;
    wander_next_at = g_rgb_timer + 150 + (uint32_t)(WANDER_STEP_MIN - 150) * calm / 255 + scale8(random8(), calm) * 4;
}

bool ORANGE_WHITE_SPLIT(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    if (led_min == 0) wander_update(params->init); // once per frame
    uint8_t top    = rgb_matrix_config.hsv.v;
    rgb_t   orange = rgb_matrix_hsv_to_rgb((hsv_t){STATUS_HUE_ORANGE, 255, top});
    uint32_t since = g_rgb_timer - wander_at;
    uint8_t  glide = since >= WANDER_FADE ? 255 : ease8InOutQuad(since * 255 / WANDER_FADE);
    bool     asleep = wander_asleep();
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        // signed distance from the "/" line through (112, 32), times sqrt(2)
        int16_t s = (g_led_config.point[i].x - 112) + (g_led_config.point[i].y - 32);
        int16_t d = s * 181 / 256; // / sqrt(2) -> real distance
        uint8_t w; // 0 = orange, 255 = white
        if (d <= -SPLIT_GRADIENT) {
            w = 0;
        } else if (d >= SPLIT_GRADIENT) {
            w = 255;
        } else {
            w = ease8InOutQuad((uint8_t)((d + SPLIT_GRADIENT) * 255 / (2 * SPLIT_GRADIENT)));
        }

        // the wanderer: fades in on its new key, out on the old one
        uint8_t k = 0;
        if (asleep) { // slow breathing in place, no glow around
            if (i == wander_cur) k = 40 + scale8(215, sin8((uint8_t)(g_rgb_timer >> 5)));
        } else if (i == wander_cur) {
            k = glide;
        } else if (wander_d2(i, wander_cur) <= WANDER_NEAR * WANDER_NEAR) {
            k = scale8(qadd8(WANDER_HALO, typing_heat / 2), glide); // warmer glow when typing fast
        }
        if (!asleep && i == wander_prev && wander_prev != wander_cur) {
            uint8_t old = 255 - glide;
            if (old > k) k = old;
        }
        w = scale8(w, 255 - k); // pull this key toward orange

        uint8_t o = 255 - w;
        status_set(params, i, scale8(orange.r, o) + scale8(top, w), scale8(orange.g, o) + scale8(top, w),
                   scale8(orange.b, o) + scale8(top, w));
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 32 ORANGE_BLOB --------------------------------------------------------
// A white board with one lump of orange jelly (about 9-11 keys wide) that seems
// alive:
//  - the lump is a few soft balls stuck together (metaballs). Each ball hangs
//    on the center by its own wobbly spring and slowly drifts around it, so the
//    outline is never round and never the same twice; when the lump speeds up
//    or stops, the balls lag and slosh like jelly;
//  - it roams on curving diagonals, sometimes darting, sometimes flowing, and
//    rests now and then;
//  - at the edges the balls are stopped by the "wall" and spread along it, so
//    the lump flattens against it and wobbles back;
//  - it leaves a soft fading trail behind;
//  - with no key pressed for a few seconds it calms down: short slow drifts,
//    long rests, rare arms; typing livens it up again;
//  - a session key above the numpad lighting up catches its interest: it
//    drifts over and pokes an arm at it (waiting-for-approval keys most);
//  - the knob: turning drags it left/right (it sloshes after the tug),
//    pressing pokes it - it bristles with spikes, and now and then (at most
//    once a minute) the poke makes it try to break out;
//  - very rarely it tries to break out of the glass (see "breakout" below);
//  - every key press calls it: an arm reaches out first, then the lump rushes
//    to that key and stays a moment;
//  - now and then an arm (pseudopod) shoots out and snaps back, like a living
//    symbiote seen through frosted glass.
// The speed setting scales how lively it is.
#    define BLOB_N 5              // balls in the lump
#    define BLOB_XL (-3.0f)       // walls, just outside the outer LEDs
#    define BLOB_XR (227.0f)
#    define BLOB_YT (-3.0f)
#    define BLOB_YB (67.0f)
#    ifndef BLOB_TRAIL_MS
#        define BLOB_TRAIL_MS 650 // how long the trail takes to fade
#    endif
extern volatile uint8_t blob_touch_req;
extern volatile int8_t  blob_knob;
extern volatile uint8_t blob_poke_req;
extern uint8_t          blob_touch_x, blob_touch_y;

typedef struct {
    float   x, y, vx, vy; // position, velocity per ms
    uint8_t ph, rate;     // drift phase/speed around the center
    int8_t  spin;
    uint32_t reach_at;    // pseudopod: when this ball started reaching out
    uint16_t reach_len;   // ms, 0 = not reaching
    float    rx, ry;      // reach direction (unit)
} blob_ball_t;
static float blob_reach[BLOB_N]; // 0..1 how far each ball is reaching now
static blob_ball_t blob_b[BLOB_N];
static float       blob_x, blob_y, blob_vx, blob_vy; // the lump's center
static float       blob_cx, blob_cy;                 // middle of the balls (colors)
static float       blob_tx, blob_ty;                 // where it is heading
static float       blob_wx, blob_wy, blob_z;         // spring per axis (curved paths)
static uint32_t    blob_last, blob_next_at;
static uint16_t    blob_dt;                          // ms since the last frame
static bool        blob_moving;
static uint8_t     blob_trail[RGB_MATRIX_LED_COUNT];

static float blob_rand(float lo, float hi) {
    return lo + (hi - lo) * (float)random8() / 255.0f;
}
static float blob_sin(uint8_t a) { // -1..1
    return ((float)sin8(a) - 128.0f) / 128.0f;
}

static float blob_clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static void blob_set_spring(float w, float z) {
    float bend = blob_rand(-0.35f, 0.35f); // x and y at different pace -> arcs
    blob_wx = w * (1.0f + bend), blob_wy = w * (1.0f - bend), blob_z = z;
}

// ---- the breakout event ----------------------------------------------------
// Very rarely (every 15-60 min, at random, or right away on 07 00 B8 from the
// PC) the symbiote tries to break out of the glass:
//   0.0-3.2 s  the room darkens; it thrashes and rams the glass - each hit
//              leaves white, spider-web cracks
//   3.2-3.9 s  the glass shatters: a white flash, then shards glittering down
//   3.9-4.5 s  a blue-white lightning bolt strikes it, the board flickers twice
//   4.5-7.0 s  stunned, it dims, then slowly glows back; the room lightens,
//              and it is calm again
#    define BLOB_EV_AGIT 3200
#    define BLOB_EV_SHATTER 3900
#    define BLOB_EV_BOLT 4500
#    define BLOB_EV_END 7000
#    define BLOB_EV_HITS 5
extern volatile uint8_t blob_ev_req;
static bool     blob_ev_on;
static uint32_t blob_ev_at, blob_ev_next;
static uint8_t  blob_ev_hits, blob_ev_seed;
static float    blob_hit_x[BLOB_EV_HITS], blob_hit_y[BLOB_EV_HITS];
static uint32_t blob_hit_at[BLOB_EV_HITS];
static const uint16_t blob_hit_ms[BLOB_EV_HITS] = {500, 1150, 1750, 2300, 2800};

static uint32_t blob_ev_t(void) { // ms into the event, or a big number if none
    return blob_ev_on ? g_rgb_timer - blob_ev_at : 0xFFFFFFFF;
}
static bool blob_thrashing(void) {
    return blob_ev_t() < BLOB_EV_AGIT;
}
static bool blob_recovering(void) {
    uint32_t t = blob_ev_t();
    return t >= BLOB_EV_SHATTER && t < BLOB_EV_END;
}
static void blob_ev_schedule(uint32_t now) {
    blob_ev_next = now + 900000UL + (uint32_t)random8() * 14000UL; // 15-75 min
}

#    ifndef BLOB_CALM_MS
#        define BLOB_CALM_MS 4000 // no key press for this long -> calm, slow moves
#    endif
static bool blob_calm(void) {
    if (blob_recovering()) return true;
    return last_input_activity_elapsed() > BLOB_CALM_MS;
}

// Session keys (above the numpad) catch its interest: it drifts over and
// pokes an arm at the key. Waiting-for-approval keys interest it most.
static void blob_reach_to(float x, float y, uint32_t now, uint16_t len);
static bool blob_look_at_key(uint32_t now, int8_t only) {
    uint8_t pick = 255, n = 0;
    for (uint8_t s = 0; s < 4; s++) {
        if (only >= 0 && s != only) continue;
        if (!ov_sessions[s] || ov_led_slot[s] >= RGB_MATRIX_LED_COUNT) continue;
        uint8_t wgt = ov_sessions[s] == 4 || ov_sessions[s] == 2 ? 3 : 1; // waiting: 3x
        for (uint8_t w = 0; w < wgt; w++)
            if (random8_max(++n) == 0) pick = s;
    }
    if (pick == 255) return false;
    float kx = g_led_config.point[ov_led_slot[pick]].x, ky = g_led_config.point[ov_led_slot[pick]].y;
    blob_tx = blob_clampf(kx - 30, 55, 169); // sit close, then reach for it
    blob_ty = blob_clampf(ky + 8, 8, 56);
    blob_set_spring(blob_rand(0.004f, 0.006f), 0.7f);
    blob_reach_to(kx, ky, now + 900, 900);
    blob_moving  = true;
    blob_next_at = now + 4000;
    return true;
}

static void blob_pick(uint32_t now) {
    bool sleepy = wander_asleep();
    bool calm   = blob_calm();
    // mostly diagonal: an angle 25-65 degrees off the axes, toward the side
    // with more room; the board is wide and flat, so x moves farther
    float dist = calm ? blob_rand(20, 60) : blob_rand(40, 120); // calm: short drifts
    float ang  = blob_rand(0.45f, 1.15f); // radians from the x axis
    float c = 1.0f - ang * ang / 2 + ang * ang * ang * ang / 24, s = ang - ang * ang * ang / 6;
    float sx = blob_x > 112 ? -1 : 1, sy = blob_y > 32 ? -1 : 1;
    if (random8() < 80) sx = -sx; // not always toward the middle
    if (random8() < 60) sy = -sy;
    blob_tx = blob_x + sx * dist * c;
    blob_ty = blob_y + sy * dist * s * 0.7f;
    // now and then run into a wall on purpose; otherwise stay on the board
    if (random8() < (calm ? 240 : 190)) {
        blob_tx = blob_clampf(blob_tx, 55, 169);
        blob_ty = blob_clampf(blob_ty, 8, 56);
    } else {
        blob_tx = blob_clampf(blob_tx, BLOB_XL - 12, BLOB_XR + 12);
        blob_ty = blob_clampf(blob_ty, BLOB_YT - 12, BLOB_YB + 12);
    }
    if (!blob_thrashing() && random8() < 45 && blob_look_at_key(now, -1)) return;
    if (blob_thrashing()) { // anywhere, fast, hard - it slams into walls too
        blob_tx = blob_rand(BLOB_XL - 20, BLOB_XR + 20);
        blob_ty = blob_rand(BLOB_YT - 15, BLOB_YB + 15);
        blob_set_spring(blob_rand(0.018f, 0.026f), 0.35f);
        blob_moving  = true;
        blob_next_at = now + 160 + random8();
        return;
    }
    if (!calm && !sleepy && random8() < 100) {
        blob_set_spring(blob_rand(0.008f, 0.012f), 0.55f); // dart
    } else {
        blob_set_spring(blob_rand(0.0025f, 0.004f) * (sleepy ? 0.5f : calm ? 0.7f : 1.0f), 0.85f); // flow
    }
    blob_moving  = true;
    blob_next_at = now + 6000; // give up on a target after a while
}

static void blob_step(float sp, const float *ox, const float *oy) {
    float wx = blob_wx * sp, wy = blob_wy * sp, z = blob_z;
    blob_vx += (blob_tx - blob_x) * wx * wx - 2.0f * z * wx * blob_vx;
    blob_vy += (blob_ty - blob_y) * wy * wy - 2.0f * z * wy * blob_vy;
    blob_x += blob_vx;
    blob_y += blob_vy;
    // the center may get close to a wall; the balls then pile up against it
    if (blob_x < BLOB_XL + 28) { blob_x = BLOB_XL + 28; if (blob_vx < 0) blob_vx = -blob_vx * 0.25f; }
    if (blob_x > BLOB_XR - 28) { blob_x = BLOB_XR - 28; if (blob_vx > 0) blob_vx = -blob_vx * 0.25f; }
    if (blob_y < BLOB_YT + 4) { blob_y = BLOB_YT + 4; if (blob_vy < 0) blob_vy = -blob_vy * 0.25f; }
    if (blob_y > BLOB_YB - 4) { blob_y = BLOB_YB - 4; if (blob_vy > 0) blob_vy = -blob_vy * 0.25f; }

    // balls: wobbly springs toward center + their own offset
    // loose, lightly damped springs, each ball a little different, so every
    // start and stop sets the lump sloshing, its parts swinging out of step

    for (uint8_t n = 0; n < BLOB_N; n++) {
        blob_ball_t *b = &blob_b[n];
        float tx = blob_x + ox[n], ty = blob_y + oy[n];
        // a wall stops the ball; what it can't go into, it spreads along
        float over;
        if ((over = BLOB_XL - tx) > 0 || (over = tx - BLOB_XR) > 0) ty += (oy[n] >= 0 ? over : -over) * 0.9f;
        if ((over = BLOB_YT - ty) > 0 || (over = ty - BLOB_YB) > 0) tx += (ox[n] >= 0 ? over : -over) * 1.3f;
        float jw = 0.0075f + n * 0.0016f, jz = 0.09f + n * 0.015f;
        b->vx += (tx - b->x) * jw * jw - 2.0f * jz * jw * b->vx;
        b->vy += (ty - b->y) * jw * jw - 2.0f * jz * jw * b->vy;
        b->x += b->vx;
        b->y += b->vy;
        if (b->x < BLOB_XL) { b->x = BLOB_XL; if (b->vx < 0) b->vx = -b->vx * 0.3f; }
        if (b->x > BLOB_XR) { b->x = BLOB_XR; if (b->vx > 0) b->vx = -b->vx * 0.3f; }
        if (b->y < BLOB_YT) { b->y = BLOB_YT; if (b->vy < 0) b->vy = -b->vy * 0.3f; }
        if (b->y > BLOB_YB) { b->y = BLOB_YB; if (b->vy > 0) b->vy = -b->vy * 0.3f; }
    }
}

// one ball (the nearest) shoots an arm toward (x, y), starting at `at`
static void blob_reach_to(float x, float y, uint32_t at, uint16_t len) {
    uint8_t best = 0;
    float   bd   = 1e9f;
    for (uint8_t n = 0; n < BLOB_N; n++) {
        float dx = x - blob_b[n].x, dy = y - blob_b[n].y, d = dx * dx + dy * dy;
        if (d < bd) bd = d, best = n;
    }
    float dx = x - blob_cx, dy = y - blob_cy, d = sqrtf(dx * dx + dy * dy);
    if (d < 4.0f) return;
    blob_ball_t *b = &blob_b[best];
    b->rx = dx / d, b->ry = dy / d;
    b->reach_at = at, b->reach_len = len;
}

static uint8_t blob_seen_sessions[4];

static void blob_update(bool init) {
    uint32_t now = g_rgb_timer;
    if (init) {
        blob_x = 112, blob_y = 32, blob_vx = blob_vy = 0;
        for (uint8_t n = 0; n < BLOB_N; n++) {
            blob_ball_t *b = &blob_b[n];
            b->x = blob_x, b->y = blob_y, b->vx = b->vy = 0;
            b->ph   = n * (256 / BLOB_N) + random8_max(30);
            b->rate = 3 + random8_max(5);
            b->spin = (n & 1) ? 1 : -1;
        }
        for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) blob_trail[i] = 0;
        blob_last = now;
        blob_pick(now);
    }
    if (init) blob_ev_on = false, blob_ev_schedule(now);
    if (blob_ev_req || (!blob_ev_on && !wander_asleep() && (int32_t)(now - blob_ev_next) >= 0)) {
        blob_ev_req  = 0;
        blob_ev_on   = true;
        blob_ev_at   = now;
        blob_ev_hits = 0;
        blob_ev_seed = random8();
        blob_ev_schedule(now);
        blob_pick(now);
    }
    if (blob_ev_on) {
        uint32_t et = now - blob_ev_at;
        if (et >= BLOB_EV_END) {
            blob_ev_on = false;
        } else if (blob_ev_hits < BLOB_EV_HITS && et >= blob_hit_ms[blob_ev_hits]) {
            blob_hit_x[blob_ev_hits]  = blob_cx; // it rams the glass right where it is
            blob_hit_y[blob_ev_hits]  = blob_cy;
            blob_hit_at[blob_ev_hits] = now;
            blob_ev_hits++;
        } else if (et >= BLOB_EV_AGIT && et < BLOB_EV_AGIT + 40 && blob_moving) {
            blob_pick(now); // stop thrashing: calm targets from here
        }
    }
    if (blob_thrashing()) blob_touch_req = 0; // it is not listening now
    if (blob_knob) { // knob turned: a tug that way; it sloshes after it
        int8_t k  = blob_knob;
        blob_knob = 0;
        if (!blob_thrashing()) {
            blob_vx += k * 0.18f;
            blob_tx = blob_clampf(blob_cx + k * 26.0f, BLOB_XL - 12, BLOB_XR + 12);
            blob_ty = blob_clampf(blob_y, 8, 56);
            blob_set_spring(0.009f, 0.45f);
            blob_moving  = false; // stays where it was dragged for a while
            blob_next_at = now + 2500;
        }
    }
    if (blob_poke_req) { // knob pressed: a poke - it bristles with spikes,
        blob_poke_req = 0; // and once in a while it loses its temper
        static uint32_t last_rage;
        if (!blob_ev_on) {
            if (random8() < 26 && (last_rage == 0 || now - last_rage > 60000)) {
                last_rage   = now | 1;
                blob_ev_req = 1;
            } else {
                for (uint8_t n = 0; n < BLOB_N; n++) {
                    blob_ball_t *b = &blob_b[n];
                    float dx = b->x - blob_cx, dy = b->y - blob_cy, d = sqrtf(dx * dx + dy * dy);
                    if (d < 2.0f) {
                        uint8_t a = random8();
                        dx = blob_sin(a + 64), dy = blob_sin(a), d = 1.0f;
                    }
                    b->rx = dx / d, b->ry = dy / d;
                    b->reach_at = now + random8_max(60), b->reach_len = 320 + random8();
                    b->vx += blob_rand(-0.35f, 0.35f), b->vy += blob_rand(-0.25f, 0.25f); // shiver
                }
            }
        }
    }
    for (uint8_t sk = 0; sk < 4; sk++) { // a session key lit up or changed: go see
        if (ov_sessions[sk] != blob_seen_sessions[sk]) {
            blob_seen_sessions[sk] = ov_sessions[sk];
            if (ov_sessions[sk] && !init && !blob_thrashing()) blob_look_at_key(now, sk);
        }
    }
    if (blob_touch_req) { // a key was pressed: come here, one arm first
        blob_touch_req = 0;
        {
            float dx = blob_touch_x - blob_cx, dy = blob_touch_y - blob_cy;
            float d  = sqrtf(dx * dx + dy * dy);
            if (d > 6.0f) {
                blob_ball_t *b = &blob_b[random8_max(BLOB_N)];
                b->rx = dx / d, b->ry = dy / d;
                b->reach_at = now, b->reach_len = 500;
            }
        }
        blob_tx = blob_touch_x, blob_ty = blob_touch_y;
        blob_set_spring(0.012f, 0.6f);
        blob_moving  = false; // already "arrived" - rest here a while
        blob_next_at = now + 1500;
    }
    uint32_t dt = now - blob_last;
    blob_last   = now;
    if (dt > 60) dt = 60;
    blob_dt = dt;

    // now and then one ball shoots out like a pseudopod and snaps back
    if (random8() < (blob_thrashing() ? 60 : blob_calm() ? 1 : 4) && (!wander_asleep() || random8() < 128)) {
        blob_ball_t *b = &blob_b[random8_max(BLOB_N)];
        if (!b->reach_len) {
            uint8_t a   = random8();
            b->rx       = blob_sin(a + 64) * 1.3f;
            b->ry       = blob_sin(a) * 0.8f;
            b->reach_at = now;
            b->reach_len = blob_thrashing() ? 220 + random8() : 450 + random8() * 3;
        }
    }
    for (uint8_t n = 0; n < BLOB_N; n++) { // out fast, back slower
        blob_ball_t *b = &blob_b[n];
        blob_reach[n]  = 0;
        if (!b->reach_len) continue;
        if ((int32_t)(now - b->reach_at) < 0) continue; // starts a bit later
        uint32_t e = now - b->reach_at;
        if (e >= b->reach_len) { b->reach_len = 0; continue; }
        uint8_t ph = e * 255 / b->reach_len;
        blob_reach[n] = ph < 70 ? (float)ease8InOutQuad(ph * 255 / 70) / 255.0f
                                : (float)(255 - ease8InOutQuad((ph - 70) * 255 / 185)) / 255.0f;
    }
    // each ball drifts around the center at its own pace; the offsets swell
    // and shrink, so the lump keeps changing shape
    float   ox[BLOB_N], oy[BLOB_N];
    uint8_t t = now >> 5;
    for (uint8_t n = 0; n < BLOB_N; n++) {
        blob_ball_t *b = &blob_b[n];
        uint8_t a = b->ph + (uint8_t)(b->spin * (int16_t)((now / (b->rate * 7)) & 0xFF));
        float   r = 20.0f + 10.0f * blob_sin((uint8_t)(t * b->rate / 3 + n * 50));
        ox[n] = r * blob_sin(a + 64) * 1.26f; // wider than tall (the board is flat)
        oy[n] = r * blob_sin(a) * 0.55f;
        ox[n] += blob_reach[n] * 40.0f * b->rx; // pseudopod
        oy[n] += blob_reach[n] * 25.0f * b->ry;
    }
    float sp = 0.6f + rgb_matrix_config.speed / 320.0f;
    while (dt--) blob_step(sp, ox, oy);
    blob_cx = blob_cy = 0;
    for (uint8_t n = 0; n < BLOB_N; n++) blob_cx += blob_b[n].x, blob_cy += blob_b[n].y;
    blob_cx /= BLOB_N, blob_cy /= BLOB_N;

    float dx = blob_tx - blob_x, dy = blob_ty - blob_y;
    float v2 = blob_vx * blob_vx + blob_vy * blob_vy;
    bool  outside = blob_tx < BLOB_XL + 28 || blob_tx > BLOB_XR - 28 || blob_ty < BLOB_YT + 4 || blob_ty > BLOB_YB - 4;
    if (blob_moving && ((dx * dx + dy * dy < 9.0f && v2 < 0.002f) || (outside && v2 < 0.0006f))) { // arrived: rest
        blob_moving  = false;
        blob_next_at = now + 300 + random8() * 8 + (blob_calm() ? 1500 + random8() * 12 : 0) + (wander_asleep() ? 2500 : 0);
    }
    if ((int32_t)(now - blob_next_at) >= 0) blob_pick(now);
}

// One orange (the approval-waiting orange), a wide feathered edge and a light
// shimmering grain, as if seen through frosted glass.
bool ORANGE_BLOB(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    if (led_min == 0) blob_update(params->init); // once per frame
    uint8_t  top = rgb_matrix_config.hsv.v;
    uint32_t now = g_rgb_timer;
    uint8_t  t   = now >> 6;
    // ball sizes breathe a little, each on its own beat
    float s2[BLOB_N];
    for (uint8_t n = 0; n < BLOB_N; n++) {
        float s = 22.0f + 4.0f * blob_sin((uint8_t)(t * (n + 2) + n * 40));
        s *= 1.0f - 0.35f * blob_reach[n]; // a reaching arm thins out
        s2[n]   = s * s;
    }
    rgb_t orange = rgb_matrix_hsv_to_rgb((hsv_t){STATUS_HUE_ORANGE, 255, top});
    // breakout event: room light, blob brightness, flashes
    uint32_t et   = blob_ev_t();
    uint8_t  room = 255, glow = 255, flash = 0, bolt = 0;
    if (et < BLOB_EV_END) {
        const uint8_t dark = 45;
        if (et < BLOB_EV_SHATTER) { // darken over 0.5 s
            room = et < 500 ? 255 - scale8(255 - dark, ease8InOutQuad(et * 255 / 500)) : dark;
        } else if (et < BLOB_EV_BOLT) {
            room = dark;
        } else { // lighten again
            room = dark + scale8(255 - dark, ease8InOutQuad((et - BLOB_EV_BOLT) * 255 / (BLOB_EV_END - BLOB_EV_BOLT)));
        }
        // a thud on the board at each hit
        for (uint8_t h = 0; h < blob_ev_hits; h++) {
            uint32_t a = now - blob_hit_at[h];
            if (a < 90) flash = qadd8(flash, 70 - a * 70 / 90);
        }
        if (et >= BLOB_EV_AGIT && et < BLOB_EV_AGIT + 110) flash = 255; // shatter flash
        if (et >= BLOB_EV_SHATTER) {
            uint32_t b = et - BLOB_EV_SHATTER; // lightning: on, off, on, afterglow
            if (b < 70 || (b >= 130 && b < 230)) bolt = 255, flash = qadd8(flash, 110);
            else if (b >= 230 && b < 600) bolt = 255 - (b - 230) * 255 / 370;
            // stunned: dark right after, glowing back to full
            if (b >= 230) glow = b < 600 ? 60 : 60 + scale8(195, ease8InOutQuad((et - BLOB_EV_BOLT) * 255 / (BLOB_EV_END - BLOB_EV_BOLT)));
        }
    }
    uint8_t bg = scale8(top, room);
    orange.r = scale8(orange.r, glow), orange.g = scale8(orange.g, glow), orange.b = scale8(orange.b, glow);
    // where the bolt comes down: from above, to the lump
    float bolt_x0 = blob_cx + (float)((int8_t)(blob_ev_seed ^ 0x55)) / 4.0f;
    uint8_t fade = blob_dt * 255 / BLOB_TRAIL_MS;
    if (!fade && blob_dt) fade = 1;
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        float px = g_led_config.point[i].x, py = g_led_config.point[i].y;
        float f  = 0; // metaball field: 1 = on the outline
        for (uint8_t n = 0; n < BLOB_N; n++) {
            float dx = px - blob_b[n].x, dy = py - blob_b[n].y;
            float ey = dy * 1.7f; // each ball is a flat oval -> the lump is a long oval
            float ex = dx * 1.11f; // 10% narrower
            f += s2[n] / (ex * ex + ey * ey + 20.0f);
        }
        uint8_t k; // 255 = full color, 0 = white; a wide, feathered edge
        if (f >= 1.8f) {
            k = 255;
        } else if (f <= 0.3f) {
            k = 0;
        } else {
            k = ease8InOutQuad((uint8_t)((f - 0.3f) * 255.0f / 1.5f));
        }
        // trail: what the lump just left fades out slowly
        uint8_t tr = blob_trail[i];
        tr = tr > fade ? tr - fade : 0;
        if (k > tr) tr = k;
        blob_trail[i] = tr;
        uint8_t ghost = scale8(ease8InOutQuad(tr), 140);
        if (ghost > k) k = ghost;
        // grain: a faint, shimmering speckle inside the color
        if (k) {
            int16_t kk = k + ((int16_t)(ov_hash(i, (uint8_t)(now >> 7)) & 31) - 16) * k / 200;
            k = kk < 0 ? 0 : kk > 255 ? 255 : kk;
        }

        rgb_t   col = orange;
        uint8_t w   = 255 - k;
        uint8_t r = scale8(col.r, k) + scale8(bg, w), g = scale8(col.g, k) + scale8(bg, w), b = scale8(col.b, k) + scale8(bg, w);

        if (et < BLOB_EV_END) {
            uint8_t white = 0; // cracks and shards
            if (et < BLOB_EV_AGIT) {
                for (uint8_t h = 0; h < blob_ev_hits; h++) {
                    float   hx = px - blob_hit_x[h], hy = py - blob_hit_y[h];
                    uint8_t sd = blob_ev_seed + h * 71;
                    float   grow = (float)(now - blob_hit_at[h]) / 260.0f;
                    if (grow > 1.0f) grow = 1.0f;
                    if (hx * hx + hy * hy < 30.0f) white = 255; // the impact point
                    for (uint8_t j = 0; j < 6; j++) { // spider-web rays
                        uint8_t a  = sd + j * 43 + (ov_hash(h, j) & 15);
                        float   ux = blob_sin(a + 64), uy = blob_sin(a);
                        float   along = hx * ux + hy * uy;
                        float   len   = (28.0f + (ov_hash(j, h + sd) & 31)) * grow;
                        if (along < 0 || along > len) continue;
                        float perp = hx * uy - hy * ux;
                        perp -= 3.0f * blob_sin((uint8_t)(int16_t)(along * 9.0f) + sd); // jagged
                        if (perp < 0) perp = -perp;
                        if (perp < 4.0f) {
                            uint8_t c = (uint8_t)(255.0f * (1.0f - perp / 4.0f) * (1.0f - 0.5f * along / (len + 1.0f)));
                            if (c > white) white = c;
                        }
                    }
                }
            } else if (et < BLOB_EV_SHATTER + 300) { // shards glitter and fall
                uint32_t sh = et - BLOB_EV_AGIT;
                if (ov_hash(i, 7) < 150) {
                    uint32_t d = (ov_hash(i, 3) & 127) + (uint32_t)py * 4;
                    if (sh > d && sh - d < 380) {
                        uint8_t f2 = 255 - (sh - d) * 255 / 380;
                        white      = scale8(f2, (ov_hash(i, (uint8_t)(now >> 5)) & 1) ? 255 : 120);
                    }
                }
            }
            if (bolt && py <= blob_cy + 4) { // lightning: a jagged line down to the lump
                float yy  = py < 0 ? 0 : py;
                float lx  = bolt_x0 + (blob_cx - bolt_x0) * yy / (blob_cy + 1.0f);
                lx += 7.0f * blob_sin((uint8_t)(int16_t)(yy * 11.0f) + blob_ev_seed);
                float dd = px - lx;
                if (dd < 0) dd = -dd;
                if (dd < 7.0f) {
                    uint8_t lv = scale8(bolt, (uint8_t)(255.0f * (1.0f - dd / 7.0f)));
                    rgb_t   bc = rgb_matrix_hsv_to_rgb((hsv_t){160, 110, top});
                    r = qadd8(scale8(r, 255 - lv), scale8(bc.r, lv));
                    g = qadd8(scale8(g, 255 - lv), scale8(bc.g, lv));
                    b = qadd8(scale8(b, 255 - lv), scale8(bc.b, lv));
                }
            }
            uint8_t add = qadd8(scale8(top, white), scale8(top, flash));
            if (add) { // toward (blue-)white
                uint8_t keep = 255 - add;
                r = scale8(r, keep) + scale8(add, bolt ? 200 : 255);
                g = scale8(g, keep) + scale8(add, bolt ? 225 : 255);
                b = scale8(b, keep) + add;
            }
        }
        status_set(params, i, r, g, b);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

// ---- 33 VOICE_WAVE ---------------------------------------------------------
// An AI talking while it works. There is no sound: a tiny "speaker" makes up
// the loudness of speech - syllables grouped in words, words in sentences, a
// voice that drops toward the end of a sentence, now and then a one-word
// answer - and pauses to think between sentences. The sound leaves the middle
// of the board and runs out to both sides, swelling the center line up and
// down. While it thinks only the line is left, with a glow wandering along it.
#    define VOICE_STEP 16 // ms per step of the voice
#    define VOICE_HIST 32 // steps kept: the time sound needs to reach the edge
#    ifndef VOICE_MID
#        define VOICE_MID 33 // height of the center line (between the two middle rows)
#    endif
#    ifndef VOICE_HEIGHT
#        define VOICE_HEIGHT 66.0f // half height of the loudest sound (board units)
#    endif
enum { VOICE_THINK, VOICE_GAP, VOICE_SYL };
static float    voice_hist[VOICE_HIST]; // loudness 0..1, newest at voice_head
static uint8_t  voice_head, voice_phase, voice_left, voice_total, voice_word;
static float    voice_lv, voice_loud, voice_peak;
static uint32_t voice_t, voice_from, voice_until; // voice clock (ms)

static void voice_begin(uint8_t phase, uint16_t lo, uint16_t hi) {
    voice_phase = phase;
    voice_from  = voice_t;
    voice_until = voice_t + (uint16_t)blob_rand(lo, hi);
}

static void voice_syllable(bool stress) {
    float fall = 0.72f + 0.28f * (float)voice_left / voice_total; // sentence melody
    voice_peak = voice_loud * fall * (stress ? blob_rand(0.85f, 1.0f) : blob_rand(0.45f, 0.85f));
    if (voice_left == 1) {
        voice_begin(VOICE_SYL, 230, 340); // the last syllable is drawn out
    } else {
        voice_begin(VOICE_SYL, 105, 215);
    }
}

static void voice_step(void) {
    voice_t += VOICE_STEP;
    if ((int32_t)(voice_t - voice_until) >= 0) {
        if (voice_phase == VOICE_THINK) { // a new sentence
            voice_total = random8() < 50 ? 1 + random8_max(3) : 7 + random8_max(14);
            voice_left  = voice_total;
            voice_word  = 2 + random8_max(3);
            voice_loud  = blob_rand(0.8f, 1.0f);
            voice_syllable(true);
        } else if (voice_phase == VOICE_GAP) { // a new word
            voice_word = 1 + random8_max(4);
            voice_syllable(true);
        } else if (--voice_left == 0) {
            voice_begin(VOICE_THINK, 450, 1500);
        } else if (--voice_word == 0) {
            voice_begin(VOICE_GAP, 50, 150);
        } else {
            voice_syllable(false);
        }
    }
    float target = 0.0f;
    if (voice_phase == VOICE_SYL) { // quick start, then it dies down
        float p = (float)(voice_t - voice_from) / (float)(voice_until - voice_from);
        target  = voice_peak * (p < 0.35f ? 1.0f : 1.0f - 0.8f * (p - 0.35f) / 0.65f);
    }
    voice_lv += (target - voice_lv) * (target > voice_lv ? 0.5f : 0.24f);
    voice_head             = (voice_head + 1) % VOICE_HIST;
    voice_hist[voice_head] = voice_lv;
}

static void voice_update(bool init) {
    static uint32_t last;
    if (init) {
        for (uint8_t n = 0; n < VOICE_HIST; n++) voice_hist[n] = 0.0f;
        voice_lv = 0.0f;
        last     = g_rgb_timer;
        voice_begin(VOICE_THINK, 150, 300); // starts talking right away
    }
    for (uint8_t n = 0; n < 8 && g_rgb_timer - last >= VOICE_STEP; n++) {
        last += VOICE_STEP;
        voice_step();
    }
    if (g_rgb_timer - last >= VOICE_STEP) last = g_rgb_timer; // after a long stall
}

// Smooth noise 0..1 over x and time: the timbre, so neighbouring columns differ.
static float voice_noise(uint8_t x, uint32_t t) {
    uint8_t cx = x / 12, ct = t / 84;
    float   fx = (float)(x % 12) / 12.0f, ft = (float)(t % 84) / 84.0f;
    float   a = ov_hash(cx, ct) * (1.0f - fx) + ov_hash(cx + 1, ct) * fx;
    float   b = ov_hash(cx, ct + 1) * (1.0f - fx) + ov_hash(cx + 1, ct + 1) * fx;
    return blob_clampf((a + (b - a) * ft) / 255.0f * 1.7f - 0.35f, 0.0f, 1.0f); // more contrast
}

bool VOICE_WAVE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    if (led_min == 0) voice_update(params->init); // once per frame
    uint8_t top = rgb_matrix_config.hsv.v;
    // the thinking glow: fades in, wanders along the line
    float glow = 0.0f, gx = 112.0f;
    if (voice_phase == VOICE_THINK) {
        uint32_t a = voice_t - voice_from;
        glow       = a < 300 ? a / 300.0f : 1.0f;
        gx += 92.0f * blob_sin((uint8_t)(a >> 3));
    }
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t x  = g_led_config.point[i].x;
        uint8_t d  = x > 112 ? x - 112 : 112 - x;
        float   dy = g_led_config.point[i].y - VOICE_MID;
        if (dy < 0) dy = -dy;
        // the sound that left the middle d*4 ms ago
        uint8_t ago = d / 4;
        float   lv  = voice_hist[(voice_head + VOICE_HIST - ago) % VOICE_HIST];
        float   far = (float)d / 112.0f;
        float   h   = lv * (0.2f + 0.8f * voice_noise(x, voice_t - ago * VOICE_STEP)) * (1.0f - 0.5f * far * far) * VOICE_HEIGHT;
        float   v   = blob_clampf((h - dy + 9.0f) / 11.0f, 0.0f, 1.0f); // soft tips
        float   ice = blob_clampf((h - dy) / 30.0f, 0.0f, 1.0f);        // whiter where it is loud
        if (dy < 12.0f) { // the center line is always at full brightness (bright office)
            float line = 0.22f; // a little toward ice: pure blue looks dark in daylight
            if (glow > 0.0f) { // the thinking glow is whiter, not brighter
                float g = 1.0f - ((float)x > gx ? (float)x - gx : gx - (float)x) / 38.0f;
                if (g > 0.0f) line += 0.78f * glow * g;
            }
            v = 1.0f;
            if (line > ice) ice = line;
        }
        v = 0.035f + 0.965f * v * v; // even steps for the eye, faint blue room
        status_put(params, i, STATUS_HUE_BLUE - (uint8_t)(ice * 22.0f), 255 - (uint8_t)(ice * 130.0f), (uint8_t)(top * v));
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
