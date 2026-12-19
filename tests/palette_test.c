#include <stdio.h>
#include <stdlib.h>
#include "rgb_states_palette.h"

static int failures;

#define EXPECT_EQ(actual, expected)                                                                               \
    do {                                                                                                          \
        const long actual_value = (actual);                                                                       \
        const long expected_value = (expected);                                                                   \
        if (actual_value != expected_value) {                                                                     \
            printf("%s:%d: %s = %ld, expected %ld\n", __FILE__, __LINE__, #actual, actual_value, expected_value); \
            ++failures;                                                                                           \
        }                                                                                                         \
    } while (0)

#define EXPECT_NEAR(actual, expected, tolerance)                                                                                      \
    do {                                                                                                                              \
        const long actual_value = (actual);                                                                                           \
        const long expected_value = (expected);                                                                                       \
        if (labs(actual_value - expected_value) > (tolerance)) {                                                                      \
            printf("%s:%d: %s = %ld, expected %ld +/- %d\n", __FILE__, __LINE__, #actual, actual_value, expected_value, (tolerance)); \
            ++failures;                                                                                                               \
        }                                                                                                                             \
    } while (0)

#define EXPECT_HSV(actual, expected_h, expected_s, expected_v) \
    do {                                                       \
        const hsv_t color = (actual);                          \
        EXPECT_EQ(color.h, expected_h);                        \
        EXPECT_EQ(color.s, expected_s);                        \
        EXPECT_EQ(color.v, expected_v);                        \
    } while (0)

static void test_single_point(void) {
    static const hsv_t points[] = {{85, 255, 200}};

    EXPECT_HSV(rgb_states_palette_sample(points, 1, 0, false), 85, 255, 200);
    EXPECT_HSV(rgb_states_palette_sample(points, 1, UINT16_MAX, false), 85, 255, 200);
    EXPECT_HSV(rgb_states_palette_sample(points, 1, 0x8000, true), 85, 255, 200);
}

static void test_open_traversal(void) {
    static const hsv_t two[] = {{0, 255, 255}, {0, 55, 0}};
    static const hsv_t three[] = {{0, 0, 0}, {40, 100, 200}, {80, 200, 100}};

    EXPECT_HSV(rgb_states_palette_sample(two, 2, 0, false), 0, 255, 255);
    EXPECT_HSV(rgb_states_palette_sample(two, 2, UINT16_MAX, false), 0, 55, 0);
    EXPECT_NEAR(rgb_states_palette_sample(two, 2, 0x8000, false).v, 128, 1);
    EXPECT_NEAR(rgb_states_palette_sample(two, 2, 0x8000, false).s, 155, 1);

    EXPECT_HSV(rgb_states_palette_sample(three, 3, 0, false), 0, 0, 0);
    EXPECT_HSV(rgb_states_palette_sample(three, 3, 0x8000, false), 40, 100, 200);
    EXPECT_HSV(rgb_states_palette_sample(three, 3, UINT16_MAX, false), 80, 200, 100);
    EXPECT_NEAR(rgb_states_palette_sample(three, 3, 0x4000, false).v, 100, 1);
    EXPECT_NEAR(rgb_states_palette_sample(three, 3, 0xC000, false).v, 150, 1);
}

static void test_closed_loop(void) {
    static const hsv_t two[] = {{0, 255, 0}, {0, 255, 200}};
    static const hsv_t three[] = {{0, 255, 255}, {85, 255, 255}, {170, 255, 255}};

    EXPECT_HSV(rgb_states_palette_sample(two, 2, 0, true), 0, 255, 0);
    EXPECT_HSV(rgb_states_palette_sample(two, 2, 0x8000, true), 0, 255, 200);
    EXPECT_NEAR(rgb_states_palette_sample(two, 2, 0x4000, true).v, 100, 1);
    EXPECT_NEAR(rgb_states_palette_sample(two, 2, 0xC000, true).v, 100, 1);
    EXPECT_NEAR(rgb_states_palette_sample(two, 2, UINT16_MAX, true).v, 0, 1);

    EXPECT_NEAR(rgb_states_palette_sample(three, 3, 0x5555, true).h, 85, 1);
    EXPECT_NEAR(rgb_states_palette_sample(three, 3, 0xAAAA, true).h, 170, 1);
    EXPECT_NEAR(rgb_states_palette_sample(three, 3, 0xD555, true).h, 213, 1);
}

static void test_hue_wrapping(void) {
    static const hsv_t up_through_zero[] = {{250, 255, 255}, {10, 255, 255}};
    static const hsv_t down_through_zero[] = {{10, 255, 255}, {250, 255, 255}};
    static const hsv_t opposite_from_0[] = {{0, 255, 255}, {128, 255, 255}};
    static const hsv_t opposite_from_128[] = {{128, 255, 255}, {0, 255, 255}};
    static const hsv_t longer_way_down[] = {{0, 255, 255}, {129, 255, 255}};

    EXPECT_EQ(rgb_states_palette_sample(up_through_zero, 2, 0x8000, false).h, 2);
    EXPECT_EQ(rgb_states_palette_sample(up_through_zero, 2, 0x4000, false).h, 254);
    EXPECT_EQ(rgb_states_palette_sample(up_through_zero, 2, UINT16_MAX, false).h, 10);

    EXPECT_EQ(rgb_states_palette_sample(down_through_zero, 2, 0x8000, false).h, 2);
    EXPECT_EQ(rgb_states_palette_sample(down_through_zero, 2, UINT16_MAX, false).h, 250);

    EXPECT_EQ(rgb_states_palette_sample(opposite_from_0, 2, 0x8000, false).h, 64);
    EXPECT_EQ(rgb_states_palette_sample(opposite_from_128, 2, 0x8000, false).h, 192);
    EXPECT_NEAR(rgb_states_palette_sample(longer_way_down, 2, 0x8000, false).h, 192, 1);
}

static void test_phase_once(void) {
    EXPECT_EQ(rgb_states_palette_phase_once(0, 120), 0);
    EXPECT_EQ(rgb_states_palette_phase_once(60, 120), 0x8000);
    EXPECT_EQ(rgb_states_palette_phase_once(120, 120), UINT16_MAX);
    EXPECT_EQ(rgb_states_palette_phase_once(5000, 120), UINT16_MAX);
    EXPECT_EQ(rgb_states_palette_phase_once(0, 0), UINT16_MAX);
    EXPECT_EQ(rgb_states_palette_phase_once(0, 1), 0);

    EXPECT_NEAR(rgb_states_palette_phase_once(1500000000UL, 3000000000UL), 0x8000, 2);
    EXPECT_EQ(rgb_states_palette_phase_once(131070, 131071), UINT16_MAX);
    EXPECT_EQ(rgb_states_palette_phase_once(UINT32_MAX - 1, UINT32_MAX), UINT16_MAX);

    uint16_t previous = 0;
    for (uint32_t elapsed = 0; elapsed <= 70000; ++elapsed) {
        const uint16_t phase = rgb_states_palette_phase_once(elapsed, 70000);
        if (phase < previous) {
            printf("phase_once is not monotonic at %lu\n", (unsigned long)elapsed);
            ++failures;
            break;
        }
        previous = phase;
    }
}

static void test_phase_loop(void) {
    EXPECT_EQ(rgb_states_palette_phase_loop(123, 0), 0);
    EXPECT_EQ(rgb_states_palette_phase_loop(0, 1000), 0);
    EXPECT_EQ(rgb_states_palette_phase_loop(250, 1000), 0x4000);
    EXPECT_EQ(rgb_states_palette_phase_loop(1000, 1000), 0);
    EXPECT_EQ(rgb_states_palette_phase_loop(3250, 1000), 0x4000);
    EXPECT_NEAR(rgb_states_palette_phase_loop(65534, UINT16_MAX), UINT16_MAX, 1);
    EXPECT_EQ(rgb_states_palette_phase_loop(UINT32_MAX, UINT16_MAX), 0);
}

static void test_scale(void) {
    EXPECT_EQ(rgb_states_palette_scale(255, 255), 255);
    EXPECT_EQ(rgb_states_palette_scale(200, 255), 200);
    EXPECT_EQ(rgb_states_palette_scale(255, 90), 90);
    EXPECT_EQ(rgb_states_palette_scale(200, 0), 0);
    EXPECT_EQ(rgb_states_palette_scale(0, 200), 0);
    EXPECT_NEAR(rgb_states_palette_scale(200, 128), 100, 1);
}

int main(void) {
    test_single_point();
    test_open_traversal();
    test_closed_loop();
    test_hue_wrapping();
    test_phase_once();
    test_phase_loop();
    test_scale();

    if (failures > 0) {
        printf("%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    printf("all checks passed\n");
    return EXIT_SUCCESS;
}
