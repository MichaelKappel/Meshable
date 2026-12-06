#pragma once
#include "session_access.hpp"
#include "sd_settings.hpp"
#include "sd_workspace.hpp"
#include <array>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <type_traits>
namespace meshable::pager_storage {
// ESP-IDF FAT VFS candidate. Only an already-mounted, positively identified FAT
// volume can be supplied by the future physical owner. No mount or format here.
// Single storage worker only; never execute in the radio/UI/audio task.
template<class Port,class Blob> class VfsJournalSlots final:public Port {
public:
    VfsJournalSlots(SessionAccess& owner,std::uint64_t lease,const char* mount) noexcept:owner_(owner),lease_(lease) {
        if(!mount||mount[0]!='/'||!mount[1]){lease_=0;return;}
        for(unsigned i=0;i<2;++i){
            const char* leaf=std::is_same_v<Blob,Record>? (i?"meshable-prefs-b.bin":"meshable-prefs-a.bin"):
                (i?"meshable-workspace-b.bin":"meshable-workspace-a.bin");
            const int n=std::snprintf(paths_[i].data(),paths_[i].size(),"%s/%s",mount,leaf);
            if(n<0||static_cast<std::size_t>(n)>=paths_[i].size())lease_=0;
        }
    }
    VfsJournalSlots(const VfsJournalSlots&)=delete;
    VfsJournalSlots& operator=(const VfsJournalSlots&)=delete;
    ~VfsJournalSlots(){if(held_)uncertain();} // no automatic release or physical recovery
    bool begin() noexcept override {
        if(held_||!lease_||!owner_.acquire(lease_))return false;
        held_=true;fault_=false;return true;
    }
    bool end() noexcept override {
        if(!held_)return false;
        const bool current=owner_.valid(lease_);const bool released=owner_.release(lease_);held_=false;
        if(!current||!released||fault_){lease_=0;return false;}return true;
    }
    void commit_uncertain() noexcept override {if(held_)uncertain();}
    SlotState read(unsigned slot,Blob& out) noexcept override {
        if(slot>1||!usable())return SlotState::unavailable;
        const char* path=paths_[slot].data();
        #if defined(__linux__) && !defined(ESP_PLATFORM)
        const int fd=::open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
#else
        const int fd=::open(path,O_RDONLY);
#endif
        if(fd<0){
            const bool missing=errno==ENOENT&&owner_.missing_verified(path);
            if(usable()&&missing)return SlotState::missing;
            uncertain();return SlotState::unavailable;
        }
        struct stat info{};SlotState state=SlotState::unavailable;
        if(usable()&&::fstat(fd,&info)==0){
            if(!S_ISREG(info.st_mode)||info.st_size<0||static_cast<std::uintmax_t>(info.st_size)!=candidate_.size())state=SlotState::invalid;
            else if(usable()&&::read(fd,candidate_.data(),candidate_.size())==static_cast<ssize_t>(candidate_.size()))state=SlotState::ok;
        }
        if(::close(fd)!=0)state=SlotState::unavailable;
        if(!usable()||state==SlotState::unavailable){uncertain();return SlotState::unavailable;}
        if(state==SlotState::ok)out=candidate_;
        return state;
    }
    bool replace(unsigned slot,const Blob& in) noexcept override {
        if(slot>1||!usable())return false;
        // Only invoked after the journal's scan and baseline checks, under the same lease.
        // The FAT owner must prevent external writes and media swaps within the lease.
#if defined(__linux__) && !defined(ESP_PLATFORM)
        // Host surrogate: do not truncate a symlink, hard link or special file.
        // The directory owner must still exclude uncooperative path mutations.
        const int fd=::open(paths_[slot].data(),O_WRONLY|O_CREAT|O_NOFOLLOW|O_NONBLOCK,0600);
#else
        const int fd=::open(paths_[slot].data(),O_WRONLY|O_CREAT|O_TRUNC,0600);
#endif
        if(fd<0){uncertain();return false;}
#if defined(__linux__) && !defined(ESP_PLATFORM)
        struct stat info{};
        const bool writable=usable()&&::fstat(fd,&info)==0&&S_ISREG(info.st_mode)&&info.st_nlink==1&&::ftruncate(fd,0)==0;
#else
        const bool writable=true;
#endif
        const bool written=writable&&usable()&&::write(fd,in.data(),in.size())==static_cast<ssize_t>(in.size());
        const bool synced=written&&usable()&&::fsync(fd)==0;
        const bool closed=::close(fd)==0;
        if(!usable()||!synced||!closed){uncertain();return false;}
        return true;
    }
private:
    void uncertain()noexcept {fault_=true;owner_.report_uncertain(lease_);}
    bool usable() noexcept {if(!held_||fault_)return false;if(!owner_.valid(lease_)){fault_=true;return false;}return true;}
    SessionAccess& owner_;std::uint64_t lease_;Blob candidate_{};std::array<std::array<char,128>,2> paths_{};bool held_{},fault_{};
};
using VfsSdSlots=VfsJournalSlots<SlotIo,Record>;
using VfsWorkspaceSlots=VfsJournalSlots<WorkspaceSlots,WorkspaceRecord>;
}
