# Run from this directory, or use make -C rev-d/simulator.
LVGL_DIR ?= build/lvgl
BUILD ?= build
CXX = clang++
CC = clang
CPPFLAGS += -DLV_CONF_INCLUDE_SIMPLE -I. -I../shared -I$(LVGL_DIR)
CFLAGS += -O1 -std=c99
CXXFLAGS += -O1 -std=c++17 -Wall -Wextra

ifeq ($(wildcard $(LVGL_DIR)/lvgl.h),)
$(error Set LVGL_DIR to a local checkout of LVGL v9.5.0)
endif
SOURCES := $(shell cd "$(LVGL_DIR)" && find src -name '*.c' ! -path '* *' | sort)
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(SOURCES)) $(BUILD)/display_test.o $(BUILD)/mac.o

$(BUILD)/rev-d-sim: $(OBJECTS)
	$(CXX) $^ -framework Cocoa -framework ImageIO -framework CoreGraphics -o $@

$(BUILD)/%.o: $(LVGL_DIR)/%.c lv_conf.h
	@mkdir -p "$(@D)"
	@$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/display_test.o: ../shared/display_test.cpp lv_conf.h
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/mac.o: mac.mm lv_conf.h
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fobjc-arc -MMD -MP -c "$<" -o "$@"

.PHONY: test
test: $(BUILD)/rev-d-sim
	$< --test "$(BUILD)/diagnostic.png"

-include $(OBJECTS:.o=.d)
