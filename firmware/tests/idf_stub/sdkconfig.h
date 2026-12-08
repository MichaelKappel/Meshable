#pragma once
// Host test double, not target-generated configuration. Override for negative tests.
#ifndef CONFIG_IDF_TARGET_ESP32S3
#define CONFIG_IDF_TARGET_ESP32S3 1
#endif
#ifndef CONFIG_SPIRAM
#define CONFIG_SPIRAM 1
#endif
#ifndef CONFIG_SPIRAM_MODE_QUAD
#define CONFIG_SPIRAM_MODE_QUAD 1
#endif
#ifndef CONFIG_SPIRAM_MODE_OCT
#define CONFIG_SPIRAM_MODE_OCT 0
#endif
#ifndef CONFIG_ESPTOOLPY_FLASHSIZE_16MB
#define CONFIG_ESPTOOLPY_FLASHSIZE_16MB 1
#endif
#ifndef CONFIG_APP_REPRODUCIBLE_BUILD
#define CONFIG_APP_REPRODUCIBLE_BUILD 1
#endif

#ifndef CONFIG_FATFS_LFN_HEAP
#define CONFIG_FATFS_LFN_HEAP 1
#endif
#ifndef CONFIG_FATFS_MAX_LFN
#define CONFIG_FATFS_MAX_LFN 64
#endif

#ifndef CONFIG_FATFS_VOLUME_COUNT
#define CONFIG_FATFS_VOLUME_COUNT 1
#endif
