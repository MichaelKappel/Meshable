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
    // Exact owned namespace/leaf check, pure and immutable during this session.
    virtual bool permits_path(const char*)const noexcept=0;
    // One explicit replacement window inside a read-only claim. The port
    // must deny data mutation outside this window; it is not a file-sector ACL.
    virtual bool authorize_replace(const char*)noexcept=0;
    virtual bool finish_replace()noexcept=0;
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
        held_=true;write_used_=writing_=false;
        if(!valid(lease)){release(lease);return false;}return true;
    }
    bool valid(std::uint64_t lease)noexcept override{
        if(!held_||invalid_||lease!=expected_.generation)return false;
        MountedIdentity current{};
        if(!port_.observe(current)||!expected_.same(current)){invalidate();return false;}return true;
    }
    bool release(std::uint64_t lease)noexcept override{
        if(!held_||lease!=expected_.generation)return false;
        if(writing_)invalidate();
        const bool current=valid(lease);const bool released=port_.relinquish();held_=writing_=false;
        if(!current||!released){invalidate();return false;}return true;
    }
    // Coordinator-only, after the executor has joined and all clients are
    // excluded. A fresh read-only claim/release is required before publishing
    // a delayed completion. This is point-in-time identity, not a media lock
    // over the subsequent UI update.
    bool verify_idle()noexcept{
        if(held_||!acquire(expected_.generation)){invalidate();return false;}
        return release(expected_.generation);
    }
    bool permits_path(const char* path)const noexcept{return path&&!invalid_&&expected_.usable()&&port_.permits_path(path);}
    bool authorize_replace(const char* path)noexcept{
        if(write_used_||writing_||!permits_path(path)||!valid(expected_.generation))return false;
        if(!port_.authorize_replace(path)){invalidate();return false;}
        writing_=write_used_=true;return valid(expected_.generation);
    }
    bool finish_replace()noexcept{
        if(!writing_||!valid(expected_.generation))return false;
        writing_=false;
        if(!port_.finish_replace()){invalidate();return false;}
        return valid(expected_.generation);
    }
    bool missing_verified(const char* path)noexcept override{
        if(!permits_path(path)||!valid(expected_.generation))return false;
        const bool result=port_.missing(path);return valid(expected_.generation)&&result;
    }
    // Called by a journal under its current claim on uncertain VFS I/O. The
    // shared session, not just the individual journal, becomes unusable.
    void report_uncertain(std::uint64_t lease)noexcept {
        if(held_&&lease==expected_.generation)invalidate();
    }
private:
    void invalidate()noexcept {if(!invalid_){invalid_=true;port_.recovery_required();}}
    MountedMediaPort& port_;const MountedIdentity expected_;bool held_{},invalid_{},write_used_{},writing_{};
};
}
