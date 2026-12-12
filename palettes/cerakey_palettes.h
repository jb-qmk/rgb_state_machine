#pragma once

// Colour palettes based on an informal, highly individual assessment of colour perception
// using Cerakey ceramic keycaps, which attenuate and diffuse RGB backlighting.

#include "rgb_state_machine.h"

#define CERAKEY_RED_CYAN(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_RED}, {HSV_CYAN})

#define CERAKEY_YELLOW_RED(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_YELLOW}, {HSV_RED})

#define CERAKEY_GREEN_BLUE(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_GREEN}, {HSV_BLUE})

#define CERAKEY_BLUE_WHITE(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_BLUE}, {170, 0, 255})

#define CERAKEY_RED_WHITE(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_RED}, {0, 0, 255})

#define CERAKEY_GREEN_WHITE(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_GREEN}, {85, 0, 255})

#define CERAKEY_BLUE_MAGENTA(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_BLUE}, {HSV_MAGENTA})

#define CERAKEY_GREEN_BREATHING(name, period) \
    RGB_STATES_ANIMATION(name, period, {HSV_GREEN}, {85, 255, 96})
