# The app (app/core, app/ui, generated assets) is shared with the Mac simulator.
set(APP ${CMAKE_CURRENT_LIST_DIR}/../../../app)
# CONFIGURE_DEPENDS: a new app file is picked up without a manual reconfigure. IDF also
# reads this file in script mode, where that option isn't allowed.
if(CMAKE_SCRIPT_MODE_FILE)
    set(GLOB_DEPENDS "")
else()
    set(GLOB_DEPENDS CONFIGURE_DEPENDS)
endif()
file(GLOB APP_SRCS ${GLOB_DEPENDS} ${APP}/core/*.cpp ${APP}/ui/*.cpp)
file(GLOB FONT_SRCS ${GLOB_DEPENDS} ${APP}/assets/generated/fonts/*.c)

idf_component_register(
    SRCS "main.cpp" "Device.cpp" "Network.cpp" "Cloud.cpp" "Scanner.cpp" "PhotoDecode.cpp" "Camera.cpp"
         ${APP_SRCS} ${FONT_SRCS} ${APP}/assets/generated/assets.c ${APP}/assets/generated/assets.S
    INCLUDE_DIRS "." ${APP}/core ${APP}/services ${APP}/ui ${APP}/config ${APP}/assets/generated
    REQUIRES nvs_flash esp_timer esp_wifi esp_netif esp_event esp_http_client esp-tls mbedtls json
             esp_adc esp_driver_i2c esp_driver_jpeg esp_driver_tsens zxing
)
# assets.S pulls the baked images in with .incbin
set_source_files_properties(${APP}/assets/generated/assets.S PROPERTIES
    COMPILE_OPTIONS "-Wa,-I${APP}/assets/generated/images"
    OBJECT_DEPENDS "${APP}/assets/generated/images/bg_app.bin")
# LVGL selectors are written part | state, which C++20 calls a deprecated enum mix: harmless
target_compile_options(${COMPONENT_LIB} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wno-missing-field-initializers -Wno-deprecated-enum-enum-conversion>)
