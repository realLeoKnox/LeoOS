file(GLOB_RECURSE LV_SOURCES "src/*.c")
idf_component_register(SRCS ${LV_SOURCES} INCLUDE_DIRS ".")
target_compile_definitions(${COMPONENT_LIB} PUBLIC LV_KCONFIG_IGNORE LV_CONF_INCLUDE_SIMPLE)
