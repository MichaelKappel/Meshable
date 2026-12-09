# Compile the actual native entry translation unit against the host doubles.
# Require the intended compiler diagnostic rather than any arbitrary failure.
function(expect_reject option expected)
  execute_process(COMMAND "${COMPILER}" -std=c++17 -fsyntax-only
    "-I${ROOT}/firmware/tests/idf_stub" "-I${ROOT}/firmware/core/include"
    "-I${ROOT}/firmware/boards/lilygo/tlora-pager-lr1121" "-D${option}"
    "${ROOT}/firmware/native-idf/main/main.cpp"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
  if(NOT rc MATCHES "^[1-9][0-9]*$" OR NOT err MATCHES "${expected}")
    message(FATAL_ERROR "Wrong negative compile outcome: ${option}; ${rc}; ${out}; ${err}")
  endif()
  message(STATUS "Expected configuration rejection: ${option}")
endfunction()
expect_reject("CONFIG_IDF_TARGET_ESP32S3=0" "Wrong target or SDK")
expect_reject("ESP_IDF_VERSION=0" "Wrong target or SDK")
expect_reject("CONFIG_SPIRAM=0" "requires QUAD PSRAM")
expect_reject("CONFIG_SPIRAM_MODE_QUAD=0" "requires QUAD PSRAM")
expect_reject("CONFIG_SPIRAM_MODE_OCT=1" "requires QUAD PSRAM")
expect_reject("CONFIG_ESPTOOLPY_FLASHSIZE_16MB=0" "requires 16MB flash")
expect_reject("CONFIG_APP_REPRODUCIBLE_BUILD=0" "requires 16MB flash")
expect_reject("CONFIG_FATFS_LFN_HEAP=0" "requires heap LFN")
expect_reject("CONFIG_FATFS_MAX_LFN=12" "requires heap LFN")
expect_reject("CONFIG_FATFS_VOLUME_COUNT=2" "requires heap LFN")
expect_reject("CONFIG_MBEDTLS_AES_C=0" "requires AES, GCM and HKDF")
expect_reject("CONFIG_MBEDTLS_GCM_C=0" "requires AES, GCM and HKDF")
expect_reject("CONFIG_MBEDTLS_HKDF_C=0" "requires AES, GCM and HKDF")
