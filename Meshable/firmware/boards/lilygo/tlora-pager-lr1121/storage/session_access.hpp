#pragma once
#include "media_access.hpp"
#include <array>
namespace meshable::pager_storage {
// Physical implementation must supply positive fresh observations (including
// insertion generation and CID), exclusive mount ownership and missing proof.
// This logical session does not hold a physical SPI mutex over FAT operations.
struct MountedIdentity {
    std::uint64_t generation{};
    std::array<std::uint8_t,16> cid{};
    bool mounted{};
    bool usable()const noexcept{if(!generation||!mounted)return false;bool nonzero=false,not_ff=false;for(auto b:cid){nonzero|=b!=0;not_ff|=b!=0xff;}return nonzero&&not_ff;}
    bool same(const MountedIdentity& other)const noexcept{return usable()&&other.usable()&&generation==other.generation&&cid==other.cid;}
};
class MountedMediaPort {
public:
    virtual ~MountedMediaPort()=default;
    virtual bool claim()noexcept=0; // nonblocking exclusive logical ownership
    virtual bool observe(MountedIdentity&)noexcept=0; // positive fresh evidence, not cached presence
    virtual bool missing(const char*)noexcept=0; // positive directory scan, under claim
    // Logical claim release only; must not resume clients after recovery_required.
    virtual bool relinquish()noexcept=0;
    // Inhibit mounted-media operations across all clients, even after a failed
    // relinquish. No reset, unmount, rail change or automatic cleanup here.
    virtual void recovery_required()noexcept=0;
};
// One storage worker; recreate this object and journals after any media change.
class SessionAccess final:public MediaAccess {
public:
    SessionAccess(MountedMediaPort& port,const MountedIdentity& expected)noexcept:port_(port),expected_(expected){}
    SessionAccess(const SessionAccess&)=delete;
    SessionAccess& operator=(const SessionAccess&)=delete;
    ~SessionAccess(){if(held_)invalidate();} // logical inhibition only; owner must outlive session
    bool acquire(std::uint64_t lease)noexcept override{
        if(held_||invalid_||!expected_.usable()||lease!=expected_.generation||!port_.claim())return false;
        held_=true;
        if(!valid(lease)){release(lease);return false;}return true;
    }
    bool valid(std::uint64_t lease)noexcept override{
        if(!held_||invalid_||lease!=expected_.generation)return false;
        MountedIdentity current{};
        if(!port_.observe(current)||!expected_.same(current)){invalidate();return false;}return true;
    }
    bool release(std::uint64_t lease)noexcept override{
        if(!held_||lease!=expected_.generation)return false;
        const bool current=valid(lease);const bool released=port_.relinquish();held_=false;
        if(!current||!released){invalidate();return false;}return true;
    }
    bool missing_verified(const char* path)noexcept override{
        if(!path||!valid(expected_.generation))return false;
        const bool result=port_.missing(path);return valid(expected_.generation)&&result;
    }
    // Called by a journal under its current claim on uncertain VFS I/O. The
    // shared session, not just the individual journal, becomes unusable.
    void report_uncertain(std::uint64_t lease)noexcept {
        if(held_&&lease==expected_.generation)invalidate();
    }
private:
    void invalidate()noexcept {if(!invalid_){invalid_=true;port_.recovery_required();}}
    MountedMediaPort& port_;const MountedIdentity expected_;bool held_{},invalid_{};
};
}
