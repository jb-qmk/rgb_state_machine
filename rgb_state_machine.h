#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "color.h"
#include "keyboard.h"
#include "util.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint8_t rgb_states_token_t;

#define RGB_STATES_TOKEN_NONE 0

#define RGB_STATES_MAX_COUNT UINT16_MAX
#define RGB_STATES_MAX_DURATION_MS (UINT32_MAX / 2)

typedef struct {
    const hsv_t *points;
    uint8_t      count;
    uint16_t     period_ms;
} rgb_states_animation_t;

typedef struct {
    const uint16_t *keycodes;
    uint8_t         count;
} rgb_states_keycodes_t;

#define RGB_STATES_ANIMATION(name, period_ms, ...)      \
    static const hsv_t name##_points[] = {__VA_ARGS__}; \
    static const rgb_states_animation_t name = {name##_points, ARRAY_SIZE(name##_points), (period_ms)}

#define RGB_STATES_KEYCODES(name, ...)                       \
    static const uint16_t name##_keycodes[] = {__VA_ARGS__}; \
    static const rgb_states_keycodes_t name = {name##_keycodes, ARRAY_SIZE(name##_keycodes)}

rgb_states_token_t rgb_states_allocate_keycodes(const rgb_states_keycodes_t *keycodes, const rgb_states_animation_t *animation);

rgb_states_token_t rgb_states_allocate_position(keypos_t position, const rgb_states_animation_t *animation);

void rgb_states_set_position(rgb_states_token_t token, keypos_t position);

void rgb_states_on(rgb_states_token_t token);

void rgb_states_off(rgb_states_token_t token);

// Timing: a duration or on_ms of 0 turns the token off. A positive duration shorter than RGB_STATES_TICK_MS counts as
// one tick. off_ms is never 0 in effect: it is at least one tick. The longest duration is RGB_STATES_MAX_DURATION_MS
// (about 25 days). A count of 0 means the largest count, RGB_STATES_MAX_COUNT: the longest blink.
void rgb_states_flash(rgb_states_token_t token);

void rgb_states_flash_with(rgb_states_token_t token, uint32_t duration_ms);

void rgb_states_blink(rgb_states_token_t token, uint16_t count);

void rgb_states_blink_with(rgb_states_token_t token, uint16_t count, uint32_t on_ms, uint32_t off_ms);

#ifdef __cplusplus
}
#endif
