QMK_HOME ?= $(shell qmk env QMK_HOME)
BUILD_DIR ?= /tmp/rgb_states_tests

CFLAGS += -std=gnu11 -Wall -Wextra -Werror -I.. -I$(QMK_HOME)/quantum

.PHONY: test
test: $(BUILD_DIR)/palette_test
	$(BUILD_DIR)/palette_test

$(BUILD_DIR)/palette_test: palette_test.c ../rgb_states_palette.c ../rgb_states_palette.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) palette_test.c ../rgb_states_palette.c -o $@
