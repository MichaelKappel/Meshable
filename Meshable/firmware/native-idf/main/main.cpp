#include "sdkconfig.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "native_probe.hpp"
#include "idf_clock.hpp"
#include "idf_power.hpp"
#include "idf_keyboard.hpp"
#include "idf_spi.hpp"
#include "idf_raw_sd.hpp"
#include "idf_sd_session.hpp"
#include "idf_offline_sd_board.hpp"
#include "idf_sd_detect.hpp"
#include "idf_prepared_sd_platform.hpp"
#include "idf_mounted_fat.hpp"
#if !CONFIG_IDF_TARGET_ESP32S3 || ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(5,5,6)
#error "Wrong target or SDK: require ESP32-S3 and ESP-IDF 5.5.6"
#endif
#if !CONFIG_SPIRAM || !CONFIG_SPIRAM_MODE_QUAD || CONFIG_SPIRAM_MODE_OCT
#error "Native probe requires QUAD PSRAM and forbids OCT PSRAM"
#endif
#if !CONFIG_ESPTOOLPY_FLASHSIZE_16MB || !CONFIG_APP_REPRODUCIBLE_BUILD
#error "Native probe requires 16MB flash and reproducible build configuration"
#endif
#if !CONFIG_FATFS_LFN_HEAP || CONFIG_FATFS_MAX_LFN != 64 || CONFIG_FATFS_VOLUME_COUNT != 1
#error "Native probe requires heap LFN, 64 character limit and one FAT volume"
#endif
// Explicitly instantiate both native VFS adapters for actual compiler checking.
template class meshable::pager_storage::VfsJournalSlots<meshable::pager_storage::SlotIo,meshable::pager_storage::Record>;
template class meshable::pager_storage::VfsJournalSlots<meshable::pager_storage::WorkspaceSlots,meshable::pager_storage::WorkspaceRecord>;
extern "C" void app_main(){
    meshable::native_time::IdfClock clock;
    meshable::pager_bus::IdfPower detached;
    meshable::native_input::IdfKeyboard keyboard;
    std::uint8_t value{};
    static meshable::pager_bus::IdfSpi spi;
    const bool spi_detached=spi.poll(0,nullptr,0)==meshable::pager_bus::IdfSpi::Result::rejected;
    meshable::native_sd::IdfRawReader raw;
    meshable::native_sd::IdfSdSession session;
    static meshable::native_sd::IdfMountedFat fat;
    meshable::native_sd::IdfOfflineSdBoard board;
    meshable::native_sd::IdfSdDetect detect;
    meshable::native_sd::IdfPreparedSdPlatform platform;
    meshable::pager_storage::Sector512 scratch{};
    const bool ok=!fat.mount_public(1,"/meshable")&&!fat.close()&&keyboard.poll()==meshable::native_input::IdfKeyboard::Result::detached&&!platform.claim(1)&&detect.sample()==meshable::native_sd::IdfSdDetect::Presence::unknown&&!board.reserve(1)&&!session.acquire(1)&&!raw.read_sector(0,scratch)&&spi_detached&&!detached.read(meshable::pager_power::identity_register,value)&&meshable::native_probe::run_with_clock([&]{return clock.sample();});
    ESP_LOGI("meshable", "COMPILE-ONLY synthetic self-test %s; RF and board I/O disabled",ok?"PASS":"FAIL");
}
