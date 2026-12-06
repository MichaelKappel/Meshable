#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace meshable::pager_app {
// User intent, never a physical power/codec/rail setting. Energy Saver is a persisted user intent; network ownership is not.
struct PreferencesState {
    std::uint8_t brightness{75}, volume{60};
    bool keyboard_light{true}, mute{false}, saver{false};
    bool valid() const noexcept {return brightness>=25 && brightness<=100 && brightness%25==0 && volume<=100 && volume%20==0;}
    bool operator==(const PreferencesState& b) const noexcept {return brightness==b.brightness&&volume==b.volume&&keyboard_light==b.keyboard_light&&mute==b.mute&&saver==b.saver;}
};
using SettingsBlob=std::array<std::uint8_t,16>;
inline std::uint32_t settings_crc(const SettingsBlob& blob) noexcept {
    std::uint32_t crc=0xffffffffu;
    for(std::size_t i=0;i<12;++i){crc^=blob[i];for(unsigned b=0;b<8;++b)crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);}
    return ~crc;
}
inline SettingsBlob encode_settings(const PreferencesState& state) noexcept {
    SettingsBlob blob{'M','S','P',1,state.brightness,state.volume,static_cast<std::uint8_t>((state.keyboard_light?1:0)|(state.mute?2:0)|(state.saver?4:0)),0,0,0,0,0,0,0,0,0};
    auto crc=settings_crc(blob);for(unsigned i=0;i<4;++i)blob[12+i]=static_cast<std::uint8_t>(crc>>(8*i));return blob;
}
inline bool decode_settings(const SettingsBlob& blob,PreferencesState& output) noexcept {
    if(blob[0]!='M'||blob[1]!='S'||blob[2]!='P'||blob[3]!=1||(blob[6]&0xf8u))return false;
    for(unsigned i=7;i<12;++i)if(blob[i])return false;
    std::uint32_t crc=0;for(unsigned i=0;i<4;++i)crc|=static_cast<std::uint32_t>(blob[12+i])<<(8*i);
    if(crc!=settings_crc(blob))return false;
    PreferencesState state{blob[4],blob[5],bool(blob[6]&1),bool(blob[6]&2),bool(blob[6]&4)};
    if(!state.valid())return false;
    output=state;return true;
}
enum class StorageRead { ok, recovered, missing, unavailable, invalid };
class SettingsPort {
public:
    virtual ~SettingsPort()=default;
    virtual StorageRead read(SettingsBlob&) noexcept=0;
    virtual bool write(const SettingsBlob&) noexcept=0;
};
enum class SettingsStatus { unsaved, loaded, dirty, load_requested, save_requested, saved, recovered, missing, unavailable, invalid, failed };
class DeviceSettings final {
public:
    const PreferencesState& value()const noexcept{return value_;}
    SettingsStatus status()const noexcept{return status_;}
    bool changes_pending()const noexcept{return dirty_;}
    bool replace(const PreferencesState& state)noexcept{
        if(!state.valid())return false;
        if(!(state==value_)){value_=state;dirty_=true;status_=SettingsStatus::dirty;}
        return true;
    }
    // Load only on explicit owner request. Invalid/unavailable storage never
    // changes live preferences; no auto-format or automatic overwrite.
    bool load(SettingsPort& port)noexcept{
        SettingsBlob blob{};const auto result=port.read(blob);
        if(result!=StorageRead::ok&&result!=StorageRead::recovered){status_=result==StorageRead::invalid?SettingsStatus::invalid:result==StorageRead::missing?SettingsStatus::missing:SettingsStatus::unavailable;return false;}
        PreferencesState state{};if(!decode_settings(blob,state)){status_=SettingsStatus::invalid;return false;}
        value_=state;dirty_=false;status_=result==StorageRead::recovered?SettingsStatus::recovered:SettingsStatus::loaded;return true;
    }
    // Storage owner loss never changes live user intent.
    void storage_unavailable()noexcept{status_=SettingsStatus::unavailable;}
    void request_load()noexcept{status_=SettingsStatus::load_requested;}
    bool service_load(SettingsPort& port)noexcept{return status_==SettingsStatus::load_requested&&load(port);}
    void request_save()noexcept{status_=SettingsStatus::save_requested;}
    // Explicitly serviced outside RX/audio/display loop by storage owner. A
    // successful readback is consistency evidence, not power-loss proof.
    bool service_save(SettingsPort& port)noexcept{
        if(status_!=SettingsStatus::save_requested)return false;
        const auto blob=encode_settings(value_);SettingsBlob check{};
        if(!port.write(blob)||port.read(check)!=StorageRead::ok||check!=blob){status_=SettingsStatus::failed;return false;}
        dirty_=false;status_=SettingsStatus::saved;return true;
    }
private:
    PreferencesState value_{};SettingsStatus status_{SettingsStatus::unsaved};bool dirty_{};
};
}
