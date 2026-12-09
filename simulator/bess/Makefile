# v2026.2 app simulator. From repo root: make -C simulator/bess -j8 && simulator/bess/build/bess-sim
# Screenshots of every screen: make -C simulator/bess shots  (-> build/shots/*.png, build/shots_portrait/*.png)
# Interactive: Tab turns the screen (Auto, Landscape, Portrait, flipped ones), typing + Return scans.
LVGL_DIR ?= ../build/lvgl
APP      := ../../app
IDF_JSON ?= ../../firmware/build/esp-idf/components/json/cJSON
BUILD    ?= build
CXX = clang++
CC  = clang

ifeq ($(wildcard $(LVGL_DIR)/lvgl.h),)
$(error Set LVGL_DIR to a checkout of LVGL v9.5.0 (see ../README.md))
endif

# ZXing-C++ (barcode reader), built with its own CMake like the firmware's components/zxing.
# Writers are on here only so camera_test can make QR and Code 128 pictures.
ZXING_SRC := ../../third_party/zxing-cpp/core
ZXING_LIB := $(BUILD)/zxing/libZXing.a
CMAKE ?= $(firstword $(wildcard $(HOME)/.cache/rev-d-idf-tools/tools/cmake/*/CMake.app/Contents/bin/cmake) cmake)

INCLUDES := -I$(ZXING_SRC)/src -I$(BUILD)/zxing -DLV_CONF_INCLUDE_SIMPLE -I. -I$(LVGL_DIR) -I$(APP)/core -I$(APP)/services -I$(APP)/ui -I$(APP)/config \
            -I$(APP)/assets/generated -I$(IDF_JSON)
CFLAGS   := -O2 -std=c11 $(INCLUDES)
CXXFLAGS := -O2 -std=c++17 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers $(INCLUDES)

LVGL_SRC := $(shell cd "$(LVGL_DIR)" && find src -name '*.c' ! -path '* *' | sort)
APP_CXX  := $(wildcard $(APP)/core/*.cpp) $(wildcard $(APP)/ui/*.cpp)
APP_C    := $(APP)/assets/generated/assets.c $(wildcard $(APP)/assets/generated/fonts/*.c)

OBJS := $(patsubst %.c,$(BUILD)/lvgl/%.o,$(LVGL_SRC)) \
        $(patsubst $(APP)/%.cpp,$(BUILD)/app/%.o,$(APP_CXX)) \
        $(patsubst $(APP)/%.c,$(BUILD)/app/%.o,$(APP_C)) \
        $(BUILD)/app/assets.o $(BUILD)/cJSON.o $(BUILD)/sim_services.o $(BUILD)/main.o

$(BUILD)/bess-sim: $(OBJS) $(ZXING_LIB) $(BUILD)/data/inventory.json
	$(CXX) $(OBJS) $(ZXING_LIB) -framework Cocoa -framework ImageIO -framework CoreGraphics -lz -o $@

$(ZXING_LIB): $(ZXING_SRC)/CMakeLists.txt
	$(CMAKE) -S $(ZXING_SRC) -B $(BUILD)/zxing -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
	    -DZXING_READERS=ON -DZXING_WRITERS=OLD -DZXING_C_API=OFF -DZXING_ENABLE_1D=ON -DZXING_ENABLE_QRCODE=ON \
	    -DZXING_ENABLE_AZTEC=OFF -DZXING_ENABLE_DATAMATRIX=OFF -DZXING_ENABLE_MAXICODE=OFF -DZXING_ENABLE_PDF417=OFF > $(BUILD)/zxing.log
	$(CMAKE) --build $(BUILD)/zxing -j8 >> $(BUILD)/zxing.log

# App objects that include ZXing headers need its generated Version.h first
$(BUILD)/app/core/CodeReader.o: $(ZXING_LIB)

$(BUILD)/data/inventory.json: fixtures/inventory.json $(wildcard fixtures/items/*)
	@rm -rf $(BUILD)/data && mkdir -p $(BUILD)/data && cp -R fixtures/. $(BUILD)/data/

$(BUILD)/lvgl/%.o: $(LVGL_DIR)/%.c lv_conf.h
	@mkdir -p "$(@D)"
	@$(CC) $(CFLAGS) -w -MMD -MP -c "$<" -o "$@"

$(BUILD)/app/%.o: $(APP)/%.cpp lv_conf.h
	@mkdir -p "$(@D)"
	$(CXX) $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/app/%.o: $(APP)/%.c lv_conf.h
	@mkdir -p "$(@D)"
	@$(CC) $(CFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/app/assets.o: $(APP)/assets/generated/assets.S $(wildcard $(APP)/assets/generated/images/*.bin)
	@mkdir -p "$(@D)"
	$(CC) -I$(APP)/assets/generated/images -c "$<" -o "$@"

$(BUILD)/cJSON.o: $(IDF_JSON)/cJSON.c
	@mkdir -p "$(@D)"
	@$(CC) $(CFLAGS) -w -c "$<" -o "$@"

$(BUILD)/sim_services.o: sim_services.cpp sim.h
	$(CXX) $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/main.o: main.mm sim.h lv_conf.h
	$(CXX) $(CXXFLAGS) -fobjc-arc -MMD -MP -c "$<" -o "$@"

.PHONY: test
test: $(BUILD)/battery_test $(BUILD)/rotation_test $(BUILD)/camera_test
	$(BUILD)/battery_test
	$(BUILD)/rotation_test $(BUILD)
	$(BUILD)/camera_test

$(BUILD)/camera_test: camera_test.cpp Ean13.h $(APP)/core/CodeReader.cpp $(APP)/core/CameraView.cpp $(APP)/core/CameraFeed.cpp $(ZXING_LIB)
	@mkdir -p "$(@D)"
	$(CXX) -O1 -std=c++17 -Wall -Wextra -I$(ZXING_SRC)/src -I$(BUILD)/zxing -I$(APP)/core -I$(APP)/services -I$(APP)/config \
	    camera_test.cpp $(APP)/core/CodeReader.cpp $(APP)/core/CameraView.cpp $(APP)/core/CameraFeed.cpp $(ZXING_LIB) -o $@

$(BUILD)/battery_test: battery_test.cpp $(APP)/core/Battery.cpp $(APP)/core/Battery.h $(APP)/config/Config.h
	@mkdir -p "$(@D)"
	$(CXX) -O1 -std=c++17 -Wall -Wextra -I$(APP)/core -I$(APP)/services -I$(APP)/config battery_test.cpp $(APP)/core/Battery.cpp -o $@

$(BUILD)/rotation_test: rotation_test.cpp $(APP)/core/Rotation.cpp $(APP)/core/Rotation.h
	@mkdir -p "$(@D)"
	$(CXX) -O1 -std=c++17 -Wall -Wextra -I$(APP)/core -I$(APP)/services rotation_test.cpp $(APP)/core/Rotation.cpp -o $@

.PHONY: shots
shots: $(BUILD)/bess-sim
	@rm -rf $(BUILD)/data && mkdir -p $(BUILD)/data && cp -R fixtures/. $(BUILD)/data/
	@mkdir -p $(BUILD)/shots $(BUILD)/shots_portrait
	$< --shots $(BUILD)/shots
	@rm -rf $(BUILD)/data && mkdir -p $(BUILD)/data && cp -R fixtures/. $(BUILD)/data/
	$< --shots-portrait $(BUILD)/shots_portrait

-include $(OBJS:.o=.d)
