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
        if(!io_.begin())return false;
        const bool result=write_locked(b);
        const bool released=io_.end();if(!released||!result)observed_=false;return result&&released;
    }
private:
    StorageRead read_locked(SettingsBlob& out) noexcept {
        observed_=false;const auto scan=inspect();if(scan.uncertain)return StorageRead::unavailable;
        if(scan.conflict)return StorageRead::invalid;
        if(scan.latest<0){if(scan.invalid)return StorageRead::invalid;observed_=true;has_record_=false;return StorageRead::missing;}
        if(!decode(scan.records[scan.latest],out))return StorageRead::invalid;
        if(scan.invalid)return StorageRead::recovered;
        baseline_=scan.records[scan.latest];observed_=has_record_=true;return StorageRead::ok;
    }
    bool write_locked(const SettingsBlob& b) noexcept {
        pager_app::PreferencesState prefs{};if(!pager_app::decode_settings(b,prefs))return false;
        const auto scan=inspect();
        // Never overwrite a corrupt, unrecognized or inaccessible slot. Recovery
        // reads can use the surviving record; repair requires explicit owner action.
        if(scan.uncertain||scan.invalid||scan.conflict||!observed_||
           has_record_!=(scan.latest>=0)||(has_record_&&baseline_!=scan.records[scan.latest]))return false;
        const auto generation=scan.latest<0?0u:word(scan.records[scan.latest],16);
        SettingsBlob current{};
        if(scan.latest>=0&&decode(scan.records[scan.latest],current)&&current==b)return true;
        if(generation==std::numeric_limits<std::uint32_t>::max())return false;
        const unsigned slot=scan.latest==0?1u:0u;const auto record=encode(b,generation+1);
        Record check{};if(!io_.replace(slot,record)||io_.read(slot,check)!=SlotState::ok||check!=record){io_.commit_uncertain();return false;}
        baseline_=record;has_record_=true;return true;
    }
private:
    struct Scan {Record records[2]{};int latest{-1};bool uncertain{},invalid{},conflict{};};
    Scan inspect() noexcept {
        Scan s{};for(unsigned i=0;i<2;++i){
            const auto state=io_.read(i,s.records[i]);SettingsBlob b{};
            if(state==SlotState::unavailable){s.uncertain=true;continue;}
            if(state==SlotState::missing)continue;
            if(state!=SlotState::ok||!decode(s.records[i],b)){s.invalid=true;continue;}
            if(s.latest<0||word(s.records[i],16)>word(s.records[s.latest],16))s.latest=static_cast<int>(i);
            else if(word(s.records[i],16)==word(s.records[s.latest],16)&&s.records[i]!=s.records[s.latest])s.conflict=true;
        }return s;
    }
    SlotIo& io_;Record baseline_{};bool observed_{},has_record_{};
};
}
