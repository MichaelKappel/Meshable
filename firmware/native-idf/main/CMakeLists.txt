set(FW "${CMAKE_CURRENT_LIST_DIR}/../..")
idf_component_register(SRCS "main.cpp" "${FW}/core/src/messaging.cpp" "${FW}/core/src/inbox.cpp" "${FW}/core/src/wire_frame.cpp"
    INCLUDE_DIRS "${FW}/core/include" "${FW}/boards/lilygo/tlora-pager-lr1121"
    REQUIRES log esp_timer esp_common esp_driver_i2c esp_driver_spi esp_driver_sdspi sdmmc fatfs)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror -Werror=date-time -fstack-usage)
