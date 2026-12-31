idf_component_register(SRCS "main.c" "voice.c" "control.c" "weather.c" "storage.c" "desktop.c" "provision.c" "ble_setup.c" "board_input.c" "sensor_manager.c"
                       INCLUDE_DIRS "."
                       EMBED_FILES "places.json.gz"
                       EMBED_TXTFILES "setup.html" "control.html" "location.html")
