set(pin_file "${CMAKE_CURRENT_BINARY_DIR}/control_pin.h")
if(NOT EXISTS "${pin_file}")
    string(RANDOM LENGTH 8 ALPHABET "0123456789" pin)
    file(WRITE "${pin_file}" "#define CONTROL_PIN \"${pin}\"\n")
endif()
idf_component_register(SRCS "main.c" "voice.c" "control.c" "weather.c" "storage.c" "desktop.c" "provision.c" "ble_setup.c" "board_input.c" "sensor_manager.c"
                       INCLUDE_DIRS "." PRIV_INCLUDE_DIRS "${CMAKE_CURRENT_BINARY_DIR}"
                       EMBED_FILES "places.json.gz"
                       EMBED_TXTFILES "setup.html" "control.html" "location.html")
