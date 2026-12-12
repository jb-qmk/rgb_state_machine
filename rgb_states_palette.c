#include "rgb_states_palette.h"

#define HALF_FRACTION 0x8000UL

static uint8_t scaled_distance(uint8_t distance, uint16_t fraction) {
    return ((uint32_t)distance * fraction + HALF_FRACTION) >> 16;
}

static uint8_t interpolate(uint8_t from, uint8_t to, uint16_t fraction) {
    if (to >= from) {
        return from + scaled_distance(to - from, fraction);
    }
    return from - scaled_distance(from - to, fraction);
}

static uint8_t interpolate_hue(uint8_t from, uint8_t to, uint16_t fraction) {
    const uint8_t upwards   = to - from;
    const uint8_t downwards = from - to;
    if (upwards <= 128) {
        return from + scaled_distance(upwards, fraction);
    }
    return from - scaled_distance(downwards, fraction);
}

uint16_t rgb_states_palette_phase_once(uint32_t elapsed_ms, uint32_t duration_ms) {
    if (elapsed_ms >= duration_ms) {
        return UINT16_MAX;
    }

    while (duration_ms > UINT16_MAX) {
        duration_ms >>= 1;
        elapsed_ms >>= 1;
    }

    const uint32_t phase = (elapsed_ms << 16) / duration_ms;
    return phase > UINT16_MAX ? UINT16_MAX : phase;
}

uint16_t rgb_states_palette_phase_loop(uint32_t elapsed_ms, uint16_t period_ms) {
    if (period_ms == 0) {
        return 0;
    }
    return ((elapsed_ms % period_ms) << 16) / period_ms;
}

hsv_t rgb_states_palette_sample(const hsv_t *points, uint8_t count, uint16_t phase, bool closed) {
    if (count == 1) {
        return points[0];
    }

    if (!closed && phase == UINT16_MAX) {
        return points[count - 1];
    }

    const uint8_t  segments = closed ? count : count - 1;
    const uint32_t position = (uint32_t)phase * segments;
    const uint8_t  index    = position >> 16;
    const uint16_t fraction = position;
    const hsv_t    from     = points[index];
    const hsv_t    to       = points[(index + 1) % count];

    return (hsv_t){
        .h = interpolate_hue(from.h, to.h, fraction),
        .s = interpolate(from.s, to.s, fraction),
        .v = interpolate(from.v, to.v, fraction),
    };
}

uint8_t rgb_states_palette_scale(uint8_t value, uint8_t scale) {
    return ((uint16_t)value * scale + 127) / 255;
}
