#include "quantum.h"
#include "rgb_state_machine.h"
#include "rgb_states_palette.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 0);

#ifndef RGB_MATRIX_ENABLE
#    error "rgb_state_machine requires RGB Matrix"
#endif

_Static_assert(RGB_STATES_MAX_TOKENS > 0 && RGB_STATES_MAX_TOKENS < UINT8_MAX, "Invalid RGB_STATES_MAX_TOKENS");
_Static_assert(RGB_STATES_TICK_MS > 0, "RGB_STATES_TICK_MS must be positive");

#define LED_BITMAP_BYTES ((RGB_MATRIX_LED_COUNT + 7) / 8)

typedef enum {
    VISIBILITY_OFF,
    VISIBILITY_ON,
    VISIBILITY_PULSES,
} visibility_t;

typedef struct {
    const rgb_states_animation_t *animation;
    const rgb_states_keycodes_t *keycodes;
    visibility_t visibility;
    bool lit;
    uint16_t pulses_left;
    uint32_t on_ms;
    uint32_t off_ms;
    uint32_t phase_started_at;
    uint8_t leds[LED_BITMAP_BYTES];
} token_state_t;

static token_state_t tokens[RGB_STATES_MAX_TOKENS];
static uint8_t token_count;
static bool keycode_targets_stale;
static layer_state_t resolved_layer_state;
static layer_state_t resolved_default_layer_state;
static uint32_t advanced_at;

static token_state_t *find_token(rgb_states_token_t token) {
    if (token == RGB_STATES_TOKEN_NONE || token > token_count) {
        return NULL;
    }
    return &tokens[token - 1];
}

static bool has_led(const token_state_t *state, uint8_t led) {
    return state->leds[led / 8] & (1 << (led % 8));
}

static void clear_leds(token_state_t *state) {
    memset(state->leds, 0, sizeof(state->leds));
}

static void add_position_leds(token_state_t *state, keypos_t position) {
    if (position.row >= MATRIX_ROWS || position.col >= MATRIX_COLS) {
        return;
    }

    uint8_t leds[LED_HITS_TO_REMEMBER];
    const uint8_t count = rgb_matrix_map_row_column_to_led(position.row, position.col, leds);
    for (uint8_t i = 0; i < count; ++i) {
        if (leds[i] < RGB_MATRIX_LED_COUNT) {
            state->leds[leds[i] / 8] |= 1 << (leds[i] % 8);
        }
    }
}

static bool selects_keycode(const rgb_states_keycodes_t *keycodes, uint16_t keycode) {
    for (uint8_t i = 0; i < keycodes->count; ++i) {
        if (keycodes->keycodes[i] == keycode) {
            return true;
        }
    }
    return false;
}

static void resolve_keycode_targets(void) {
    for (uint8_t i = 0; i < token_count; ++i) {
        if (tokens[i].keycodes) {
            clear_leds(&tokens[i]);
        }
    }

    for (uint8_t row = 0; row < MATRIX_ROWS; ++row) {
        for (uint8_t col = 0; col < MATRIX_COLS; ++col) {
            const keypos_t position = {.row = row, .col = col};
            const uint16_t keycode = keymap_key_to_keycode(layer_switch_get_layer(position), position);
            for (uint8_t i = 0; i < token_count; ++i) {
                if (tokens[i].keycodes && selects_keycode(tokens[i].keycodes, keycode)) {
                    add_position_leds(&tokens[i], position);
                }
            }
        }
    }
}

static void refresh_keycode_targets(void) {
    if (!keycode_targets_stale && resolved_layer_state == layer_state && resolved_default_layer_state ==
        default_layer_state) {
        return;
    }

    keycode_targets_stale = false;
    resolved_layer_state = layer_state;
    resolved_default_layer_state = default_layer_state;
    resolve_keycode_targets();
}

static void advance(token_state_t *state, uint32_t now) {
    if (state->visibility == VISIBILITY_ON) {
        const uint16_t period_ms = state->animation->period_ms;
        if (period_ms > 0) {
            const uint32_t elapsed = TIMER_DIFF_32(now, state->phase_started_at);
            state->phase_started_at += elapsed - elapsed % period_ms;
        }
        return;
    }

    while (state->visibility == VISIBILITY_PULSES) {
        const uint32_t phase_ms = state->lit ? state->on_ms : state->off_ms;
        if (TIMER_DIFF_32(now, state->phase_started_at) < phase_ms) {
            return;
        }

        state->phase_started_at += phase_ms;
        if (state->lit && --state->pulses_left == 0) {
            state->visibility = VISIBILITY_OFF;
        }
        state->lit = !state->lit;
    }
}

static void advance_all(void) {
    advanced_at = timer_read32();
    for (uint8_t i = 0; i < token_count; ++i) {
        advance(&tokens[i], advanced_at);
    }
}

static hsv_t current_color(const token_state_t *state) {
    const rgb_states_animation_t *animation = state->animation;
    const uint32_t elapsed = TIMER_DIFF_32(advanced_at, state->phase_started_at);

    if (state->visibility == VISIBILITY_ON) {
        const uint16_t phase = rgb_states_palette_phase_loop(elapsed, animation->period_ms);
        return rgb_states_palette_sample(animation->points, animation->count, phase, true);
    }

    const uint16_t phase = rgb_states_palette_phase_once(elapsed, state->on_ms);
    return rgb_states_palette_sample(animation->points, animation->count, phase, false);
}

static void render(const token_state_t *state, uint8_t brightness) {
    hsv_t hsv = current_color(state);
    hsv.v = rgb_states_palette_scale(hsv.v, brightness);
    const uint8_t flags = rgb_matrix_get_flags();

#ifdef RGB_STATES_NO_CIE
    const rgb_t rgb = hsv_to_rgb_nocie(hsv);
#else
    const rgb_t rgb = hsv_to_rgb(hsv);
#endif

    for (uint8_t led = 0; led < RGB_MATRIX_LED_COUNT; ++led) {
        if (has_led(state, led) &&
            HAS_ANY_FLAGS(g_led_config.flags[led], flags)) {
            rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
        }
    }
}

static token_state_t *allocate(const rgb_states_animation_t *animation) {
    if (!animation || !animation->points || animation->count == 0 || token_count >= RGB_STATES_MAX_TOKENS) {
        return NULL;
    }

    token_state_t *state = &tokens[token_count++];
    state->animation = animation;
    return state;
}

rgb_states_token_t rgb_states_allocate_keycodes(const rgb_states_keycodes_t *keycodes,
                                                const rgb_states_animation_t *animation) {
    if (!keycodes || !keycodes->keycodes || keycodes->count == 0) {
        return RGB_STATES_TOKEN_NONE;
    }

    token_state_t *state = allocate(animation);
    if (!state) {
        return RGB_STATES_TOKEN_NONE;
    }

    state->keycodes = keycodes;
    keycode_targets_stale = true;
    return token_count;
}

rgb_states_token_t rgb_states_allocate_position(keypos_t position, const rgb_states_animation_t *animation) {
    token_state_t *state = allocate(animation);
    if (!state) {
        return RGB_STATES_TOKEN_NONE;
    }

    add_position_leds(state, position);
    return token_count;
}

void rgb_states_set_position(rgb_states_token_t token, keypos_t position) {
    token_state_t *state = find_token(token);
    if (!state || state->keycodes) {
        return;
    }

    clear_leds(state);
    add_position_leds(state, position);
}

void rgb_states_on(rgb_states_token_t token) {
    token_state_t *state = find_token(token);
    if (!state || state->visibility == VISIBILITY_ON) {
        return;
    }

    state->visibility = VISIBILITY_ON;
    state->lit = true;
    state->phase_started_at = timer_read32();
}

void rgb_states_off(rgb_states_token_t token) {
    token_state_t *state = find_token(token);
    if (!state) {
        return;
    }

    state->visibility = VISIBILITY_OFF;
    state->lit = false;
}

static uint32_t at_least_one_tick_not_too_long(uint32_t duration_ms) {
    return (duration_ms > RGB_STATES_MAX_DURATION_MS ? RGB_STATES_MAX_DURATION_MS : duration_ms) < RGB_STATES_TICK_MS
               ? RGB_STATES_TICK_MS
               : duration_ms > RGB_STATES_MAX_DURATION_MS
                     ? RGB_STATES_MAX_DURATION_MS
                     : duration_ms;
}

static void start_pulses(rgb_states_token_t token, uint16_t count, uint32_t on_ms, uint32_t off_ms) {
    token_state_t *state = find_token(token);
    if (!state) {
        return;
    }

    if (on_ms == 0) {
        rgb_states_off(token);
        return;
    }
    if (count == 0) {
        count = RGB_STATES_MAX_COUNT;
    }

    state->visibility = VISIBILITY_PULSES;
    state->lit = true;
    state->pulses_left = count;
    state->on_ms = at_least_one_tick_not_too_long(on_ms);
    state->off_ms = at_least_one_tick_not_too_long(off_ms);
    state->phase_started_at = timer_read32();
}

void rgb_states_flash(rgb_states_token_t token) {
    start_pulses(token, 1, RGB_STATES_DEFAULT_FLASH_MS, 0);
}

void rgb_states_flash_with(rgb_states_token_t token, uint32_t duration_ms) {
    start_pulses(token, 1, duration_ms, 0);
}

void rgb_states_blink(rgb_states_token_t token, uint16_t count) {
    start_pulses(token, count, RGB_STATES_DEFAULT_BLINK_ON_MS, RGB_STATES_DEFAULT_BLINK_OFF_MS);
}

void rgb_states_blink_with(rgb_states_token_t token, uint16_t count, uint32_t on_ms, uint32_t off_ms) {
    start_pulses(token, count, on_ms, off_ms);
}

void housekeeping_task_rgb_state_machine(void) {
    housekeeping_task_rgb_state_machine_kb();

    if (timer_elapsed32(advanced_at) >= RGB_STATES_TICK_MS) {
        advance_all();
    }
}

bool rgb_matrix_indicators_rgb_state_machine(void) {
    if (!rgb_matrix_indicators_rgb_state_machine_kb()) {
        return false;
    }

    refresh_keycode_targets();
    advance_all();

    const uint8_t brightness = rgb_matrix_get_val();
    for (uint8_t i = 0; i < token_count; ++i) {
        if (tokens[i].lit) {
            render(&tokens[i], brightness);
        }
    }
    return true;
}
