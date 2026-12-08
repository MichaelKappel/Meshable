#pragma once
// Pinned Arduino 3.3.0 variant fixture, not SDK or physical evidence.
#ifndef SDA
#define SDA (3)
#endif
#ifndef SCL
#define SCL (2)
#endif
#ifndef MISO
#define MISO (33)
#endif
#ifndef MOSI
#define MOSI (34)
#endif
#ifndef SCK
#define SCK (35)
#endif
#ifndef SD_CS
#define SD_CS (21)
#endif
#ifndef LORA_CS
#define LORA_CS (36)
#endif
#ifndef DISP_CS
#define DISP_CS (38)
#endif
#ifndef NFC_CS
#define NFC_CS (39)
#endif
#ifndef LORA_IRQ
#define LORA_IRQ (14)
#endif
#ifndef LORA_RST
#define LORA_RST (47)
#endif
#ifndef LORA_BUSY
#define LORA_BUSY (48)
#endif
#ifndef KB_INT
#define KB_INT (6)
#endif
#ifndef KB_BACKLIGHT
#define KB_BACKLIGHT (46)
#endif
#ifndef ROTARY_A
#define ROTARY_A (40)
#endif
#ifndef ROTARY_B
#define ROTARY_B (41)
#endif
#ifndef ROTARY_C
#define ROTARY_C (7)
#endif
#ifndef DISP_DC
#define DISP_DC (37)
#endif
#ifndef DISP_BL
#define DISP_BL (42)
#endif
#ifndef DISP_RST
#define DISP_RST (-1)
#endif
#ifndef GPS_TX
#define GPS_TX (12)
#endif
#ifndef GPS_RX
#define GPS_RX (4)
#endif
#ifndef GPS_PPS
#define GPS_PPS (13)
#endif
#ifndef I2S_MCLK
#define I2S_MCLK (10)
#endif
#ifndef I2S_SCK
#define I2S_SCK (11)
#endif
#ifndef I2S_WS
#define I2S_WS (18)
#endif
#ifndef I2S_SDOUT
#define I2S_SDOUT (45)
#endif
#ifndef I2S_SDIN
#define I2S_SDIN (17)
#endif
#ifndef RTC_INT
#define RTC_INT (1)
#endif
#ifndef NFC_INT
#define NFC_INT (5)
#endif
#ifndef SENSOR_INT
#define SENSOR_INT (8)
#endif
#ifndef EXPANDS_DRV_EN
#define EXPANDS_DRV_EN (0)
#endif
#ifndef EXPANDS_AMP_EN
#define EXPANDS_AMP_EN (1)
#endif
#ifndef EXPANDS_KB_RST
#define EXPANDS_KB_RST (2)
#endif
#ifndef EXPANDS_LORA_EN
#define EXPANDS_LORA_EN (3)
#endif
#ifndef EXPANDS_GPS_EN
#define EXPANDS_GPS_EN (4)
#endif
#ifndef EXPANDS_NFC_EN
#define EXPANDS_NFC_EN (5)
#endif
#ifndef EXPANDS_GPS_RST
#define EXPANDS_GPS_RST (7)
#endif
#ifndef EXPANDS_KB_EN
#define EXPANDS_KB_EN (8)
#endif
#ifndef EXPANDS_GPIO_EN
#define EXPANDS_GPIO_EN (9)
#endif
#ifndef EXPANDS_SD_DET
#define EXPANDS_SD_DET (10)
#endif
#ifndef EXPANDS_SD_PULLEN
#define EXPANDS_SD_PULLEN (11)
#endif
#ifndef EXPANDS_SD_EN
#define EXPANDS_SD_EN (12)
#endif
