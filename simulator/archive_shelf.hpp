#pragma once
// Linux diagnostic history-only exports. Plaintext with CRC, not authentication.
// Immutable fixed leaves, cooperative mounted owner, no automatic removal/replay.
#include "mounted_state.hpp"
#include "storage/sd_workspace.hpp"
#include "app/archive_browser.hpp"
namespace meshable::simulator::archive {
using pager_storage::WorkspaceRecord;
using pager_app::Workspace;
constexpr unsigned capacity=MountedDirectory::archive_slots, page_size=8;
constexpr unsigned max_entries=capacity*pager_app::history_capacity;
static_assert(capacity==pager_app::shelf_segments);
using Status=pager_app::ArchiveSeal;
inline const char* status_name(Status s)noexcept{return pager_app::archive_seal_text(s);}
// MSA distinguishes exports from live MSW journals. The same validated field
// layout is reused, with a slot-bound ordinal instead of a workspace generation.
inline bool encode(const Workspace& source,unsigned slot,WorkspaceRecord& out)noexcept {
    if(slot>=capacity||!source.history_size())return false;
    Workspace only{};for(std::size_t i=0;i<source.history_size();++i){const auto* e=source.history(i);if(!only.append_history(e->kind,e->network,e->peer.view(),e->body.view()))return false;}
    WorkspaceRecord candidate{};if(!pager_storage::encode_workspace(only,slot+1,candidate))return false;
    candidate[2]='A';pager_storage::workspace_put_word(candidate,candidate.size()-4,pager_storage::workspace_crc(candidate));out=candidate;return true;
}
inline bool decode(const WorkspaceRecord& record,unsigned slot,Workspace& out)noexcept {
    if(slot>=capacity||record[2]!='A'||record[4]||!record[5]||record[6]||record[7]||pager_storage::workspace_word(record,8)!=slot+1||pager_storage::workspace_word(record,record.size()-4)!=pager_storage::workspace_crc(record))return false;
    auto candidate=record;candidate[2]='W';pager_storage::workspace_put_word(candidate,candidate.size()-4,pager_storage::workspace_crc(candidate));
    Workspace scratch{};if(!pager_storage::decode_workspace(candidate,scratch))return false;
    WorkspaceRecord canonical{};if(!encode(scratch,slot,canonical)||canonical!=record)return false;
    out=scratch;return true;
}
struct Match {unsigned segment{},entry{};pager_app::HistoryEntry message{};};
struct Page {unsigned segments{},entries{},matches{},number{},count{};std::array<Match,page_size> rows{};};
class Shelf final : public pager_app::ArchiveCapturePort {
    struct Catalog {unsigned count{};std::array<WorkspaceRecord,capacity> records{};};
    MountedDirectory& owner_;pager_storage::SessionAccess& access_;const std::uint64_t lease_;
    static bool read_exact(int fd,WorkspaceRecord& bytes)noexcept {
        struct stat st{};unsigned char tail{};
        return ::fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_size==static_cast<off_t>(bytes.size())&&::pread(fd,bytes.data(),bytes.size(),0)==static_cast<ssize_t>(bytes.size())&&::pread(fd,&tail,1,static_cast<off_t>(bytes.size()))==0;
    }
    Status scan(Catalog& catalog)noexcept {
        bool gap=false;Workspace scratch{};
        for(unsigned i=0;i<capacity;++i){
            const int fd=owner_.open_archive(i,O_RDONLY);
            if(fd<0){if(errno!=ENOENT||!owner_.archive_missing(i))return Status::unavailable;gap=true;continue;}
            const bool read=read_exact(fd,catalog.records[i]);const bool closed=::close(fd)==0;
            if(!closed)return Status::unavailable;
            if(!read||gap||!decode(catalog.records[i],i,scratch))return Status::invalid;
            ++catalog.count;
        }
        return catalog.count?Status::ok:Status::missing;
    }
    Status finish(Status result,bool dispatched=false)noexcept {
        if(dispatched&&result!=Status::ok)access_.report_uncertain(lease_);
        const bool released=access_.release(lease_);
        return released?result:dispatched?Status::uncertain:Status::unavailable;
    }
public:
    Shelf(MountedDirectory& owner,pager_storage::SessionAccess& access)noexcept:owner_(owner),access_(access),lease_(owner.identity().generation){}
    Shelf(const Shelf&)=delete;Shelf& operator=(const Shelf&)=delete;
    // Private unpublished builder: one record at a time, no full Catalog or
    // second browser object. Clear partial results on EVERY failure.
    pager_app::ArchiveRead capture_closed(pager_app::ArchiveBrowser& output)noexcept override {
        using R=pager_app::ArchiveRead;
        if(output.ready())return R::unavailable;
        output.close();
        if(!access_.acquire(lease_))return R::unavailable;
        const auto fail=[&](Status why){output.close();return finish(why)==Status::invalid?R::invalid:R::unavailable;};
        bool gap=false;unsigned count=0;WorkspaceRecord record{};Workspace scratch{};
        for(unsigned i=0;i<capacity;++i){
            const int fd=owner_.open_archive(i,O_RDONLY);
            if(fd<0){if(errno!=ENOENT||!owner_.archive_missing(i))return fail(Status::unavailable);gap=true;continue;}
            const bool read=read_exact(fd,record);const bool closed=::close(fd)==0;
            if(!closed)return fail(Status::unavailable);
            if(!read||gap||!decode(record,i,scratch)||!output.append_segment(scratch))return fail(Status::invalid);
            ++count;
        }
        if(finish(Status::ok)!=Status::ok){output.close();return R::unavailable;}
        output.finish();return count?R::verified:R::empty;
    }
    // Capture all validated entries atomically with respect to the cooperative
    // media owner. Failure leaves output untouched; no cached result from disk
    // is published before the checked release.
    Status snapshot(pager_app::ArchiveBrowser& output)noexcept {
        pager_app::ArchiveBrowser candidate{};const auto result=capture_closed(candidate);
        using R=pager_app::ArchiveRead;
        if(result==R::verified||result==R::empty){output=candidate;return result==R::verified?Status::ok:Status::missing;}
        return result==R::invalid?Status::invalid:Status::unavailable;
    }
    Status find(std::optional<dualmesh::Network> network,std::string_view query,unsigned page,Page& output)noexcept {
        if((network&&!dualmesh::valid_network(*network))||query.size()>32||!pager_app::workspace_printable(query)||page>=max_entries/page_size)return Status::bad_query;
        pager_app::ArchiveBrowser browser{};const auto read=capture_closed(browser);using R=pager_app::ArchiveRead;
        const auto result=read==R::verified?Status::ok:read==R::empty?Status::missing:read==R::invalid?Status::invalid:Status::unavailable;
        if(result!=Status::ok&&result!=Status::missing)return result;
        if(!browser.filter(network,query))return Status::bad_query;
        Page candidate{};candidate.segments=browser.segments();candidate.entries=browser.entries();candidate.number=page;candidate.matches=browser.matches();
        for(unsigned i=page*page_size;i<browser.matches()&&candidate.count<page_size;++i){const auto& row=*browser.match(i);candidate.rows[candidate.count++]={row.segment,row.entry,row.message};}
        output=candidate;return result;
    }
    Status seal_history(const Workspace& source)noexcept override{return seal(source);}
    Status seal(const Workspace& source)noexcept {
        if(!source.history_size())return Status::empty;
        if(!access_.acquire(lease_))return Status::unavailable;
        Catalog before{};const auto state=scan(before);if(state!=Status::ok&&state!=Status::missing)return finish(state);
        WorkspaceRecord candidate{};
        for(unsigned i=0;i<before.count;++i){if(!encode(source,i,candidate))return finish(Status::invalid);if(candidate==before.records[i])return finish(Status::duplicate);}
        if(before.count==capacity)return finish(Status::full);
        const unsigned slot=before.count;if(!encode(source,slot,candidate)||!owner_.archive_missing(slot)||!access_.valid(lease_))return finish(Status::unavailable);
        const int fd=owner_.open_archive(slot,O_RDWR|O_CREAT|O_EXCL);if(fd<0)return finish(Status::unavailable);
        WorkspaceRecord readback{};const bool ok=::write(fd,candidate.data(),candidate.size())==static_cast<ssize_t>(candidate.size())&&::fsync(fd)==0&&read_exact(fd,readback)&&readback==candidate;
        const bool closed=::close(fd)==0;
        if(!ok||!closed||!owner_.sync_directory())return finish(Status::uncertain,true);
        // Verify every leaf against the exact retained bytes, without a second
        // full Catalog. Missing suffix must still be positively absent.
        for(unsigned i=0;i<capacity;++i){
            if(i>slot){if(!owner_.archive_missing(i))return finish(Status::uncertain,true);continue;}
            const int check=owner_.open_archive(i,O_RDONLY);if(check<0)return finish(Status::uncertain,true);
            const bool read=read_exact(check,readback);const bool closed_check=::close(check)==0;
            if(!read||!closed_check||readback!=(i==slot?candidate:before.records[i]))return finish(Status::uncertain,true);
        }
        return finish(Status::ok,true);
    }
};
}
