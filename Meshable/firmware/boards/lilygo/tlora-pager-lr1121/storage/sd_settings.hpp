#pragma once
#include "../app/preferences.hpp"
#include <limits>
namespace meshable::pager_storage {
using pager_app::SettingsBlob;
using pager_app::StorageRead;
// Two alternating records. The owner must provide a mounted, exclusive SD lease.
// No automatic mount, format, erase, SPI acquisition or fallback to internal flash.
using Record=std::array<std::uint8_t,24>;
enum class SlotState { missing, ok, invalid, unavailable };
// An unrecognized port result is not positive evidence of corruption or absence.
// Treat it as unavailable, so recovery cannot publish a potentially stale peer.
inline bool slot_read_uncertain(SlotState state) noexcept {
    return state!=SlotState::missing&&state!=SlotState::ok&&state!=SlotState::invalid;
}
// Default for single-caller in-memory/desktop ports; physical ports override both.
class JournalAccess {
public:
    virtual ~JournalAccess()=default;
    virtual bool begin() noexcept {return true;}
    virtual bool end() noexcept {return true;}
    // Once replacement was attempted, failed verification is not an ordinary
    // corrupt pre-existing record. Native mounted ports inhibit all clients.
    virtual void commit_uncertain() noexcept {}
};
class SlotIo : public JournalAccess {
public:
    virtual ~SlotIo()=default;
    virtual SlotState read(unsigned slot,Record& out) noexcept=0;
    virtual bool replace(unsigned slot,const Record& in) noexcept=0;
};
inline std::uint32_t word(const Record& r,unsigned offset) noexcept {
    std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=std::uint32_t(r[offset+i])<<(8*i);return v;
}
inline void put_word(Record& r,unsigned offset,std::uint32_t v) noexcept {
    for(unsigned i=0;i<4;++i)r[offset+i]=static_cast<std::uint8_t>(v>>(8*i));
}
inline std::uint32_t record_crc(const Record& r) noexcept {
    std::uint32_t crc=0xffffffffu;for(unsigned i=0;i<20;++i){crc^=r[i];for(unsigned b=0;b<8;++b)crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);}return ~crc;
}
inline Record encode(const SettingsBlob& b,std::uint32_t generation) noexcept {
    Record r{};for(unsigned i=0;i<b.size();++i)r[i]=b[i];put_word(r,16,generation);put_word(r,20,record_crc(r));return r;
}
inline bool decode(const Record& r,SettingsBlob& b) noexcept {
    if(!word(r,16)||word(r,20)!=record_crc(r))return false;
    SettingsBlob candidate{};for(unsigned i=0;i<candidate.size();++i)candidate[i]=r[i];
    pager_app::PreferencesState prefs{};if(!pager_app::decode_settings(candidate,prefs))return false;
    b=candidate;return true;
}
class SdSettings final:public pager_app::SettingsPort {
public:
    explicit SdSettings(SlotIo& io) noexcept:io_(io){}
    StorageRead read(SettingsBlob& out) noexcept override {
        if(!io_.begin()){observed_=false;return StorageRead::unavailable;}
        SettingsBlob candidate{};const auto result=read_locked(candidate);
        if(!io_.end()){observed_=false;return StorageRead::unavailable;}
        if(result==StorageRead::ok||result==StorageRead::recovered)out=candidate;
        return result;
    }
    bool write(const SettingsBlob& b) noexcept override {
        // Failed acquisition cannot distinguish contention from lost continuity.
        // A new verified observation is required even for a later no-op.
        if(!io_.begin()){observed_=false;return false;}
        const bool result=write_locked(b);
        const bool released=io_.end();if(!released||!result)observed_=false;return result&&released;
    }
private:
    StorageRead read_locked(SettingsBlob& out) noexcept {
        observed_=false;const auto scan=inspect();if(scan.uncertain)return StorageRead::unavailable;
        if(scan.conflict)return StorageRead::invalid;
        if(scan.latest<0){if(scan.invalid)return StorageRead::invalid;remember(scan);return StorageRead::missing;}
        if(!decode(scan.records[scan.latest],out))return StorageRead::invalid;
        if(scan.invalid)return StorageRead::recovered;
        remember(scan);return StorageRead::ok;
    }
    bool write_locked(const SettingsBlob& b) noexcept {
        pager_app::PreferencesState prefs{};if(!pager_app::decode_settings(b,prefs))return false;
        const auto scan=inspect();
        // Never overwrite a corrupt, unrecognized or inaccessible slot. Recovery
        // reads can use the surviving record; repair requires explicit owner action.
        if(scan.uncertain||scan.invalid||scan.conflict||!observed_||
           !same_slot(scan,0)||!same_slot(scan,1))return false;
        const auto generation=scan.latest<0?0u:word(scan.records[scan.latest],16);
        SettingsBlob current{};
        if(scan.latest>=0&&decode(scan.records[scan.latest],current)&&current==b)return true;
        if(generation==std::numeric_limits<std::uint32_t>::max())return false;
        const unsigned slot=scan.latest==0?1u:0u;const auto record=encode(b,generation+1);
        Record check{};if(!io_.replace(slot,record)||io_.read(slot,check)!=SlotState::ok||check!=record){io_.commit_uncertain();return false;}
        const auto final_scan=inspect();
        if(final_scan.uncertain||final_scan.invalid||final_scan.conflict||
           final_scan.latest!=static_cast<int>(slot)||final_scan.records[slot]!=record||
           !same_slot(final_scan,1u-slot)){io_.commit_uncertain();return false;}
        remember(final_scan);return true;
    }
private:
    struct Scan {Record records[2]{};SlotState states[2]{SlotState::missing,SlotState::missing};int latest{-1};bool uncertain{},invalid{},conflict{};};
    bool same_slot(const Scan& s,unsigned i)const noexcept{
        return baseline_states_[i]==s.states[i]&&
            (s.states[i]==SlotState::missing||(s.states[i]==SlotState::ok&&baseline_[i]==s.records[i]));
    }
    void remember(const Scan& s)noexcept{
        observed_=true;
        for(unsigned i=0;i<2;++i){baseline_states_[i]=s.states[i];baseline_[i]=s.records[i];}
    }
    Scan inspect() noexcept {
        Scan s{};for(unsigned i=0;i<2;++i){
            const auto state=io_.read(i,s.records[i]);s.states[i]=state;SettingsBlob b{};
            if(slot_read_uncertain(state)){s.uncertain=true;continue;}
            if(state==SlotState::missing)continue;
            if(state!=SlotState::ok||!decode(s.records[i],b)){s.invalid=true;continue;}
            if(s.latest<0||word(s.records[i],16)>word(s.records[s.latest],16))s.latest=static_cast<int>(i);
            else if(word(s.records[i],16)==word(s.records[s.latest],16)&&s.records[i]!=s.records[s.latest])s.conflict=true;
        }return s;
    }
    SlotIo& io_;Record baseline_[2]{};SlotState baseline_states_[2]{};bool observed_{};
};
}
