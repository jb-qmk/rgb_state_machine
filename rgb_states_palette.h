#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "color.h"

#ifdef __cplusplus
extern "C" {
#endif

uint16_t rgb_states_palette_phase_once(uint32_t elapsed_ms, uint32_t duration_ms);

uint16_t rgb_states_palette_phase_loop(uint32_t elapsed_ms, uint16_t period_ms);

hsv_t rgb_states_palette_sample(const hsv_t *points, uint8_t count, uint16_t phase, bool closed);

uint8_t rgb_states_palette_scale(uint8_t value, uint8_t scale);

#ifdef __cplusplus
}
#endif
