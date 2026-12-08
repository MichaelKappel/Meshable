#pragma once
#include "sd_settings.hpp"
#include <cstring>
#include "../app/workspace.hpp"
namespace meshable::pager_storage {
// Fixed canonical wire format, independent of C++ padding/ABI. No auto restore to TX.
using pager_app::Workspace;
constexpr std::size_t history_wire=244, contact_wire=115, draft_wire=243;
constexpr std::size_t workspace_size=16+pager_app::history_capacity*history_wire+pager_app::contact_capacity*contact_wire+draft_wire+4;
static_assert(dualmesh::max_address==80 && dualmesh::max_text==160 && pager_app::label_capacity==32,"Change workspace schema before changing field lengths");
using WorkspaceRecord=std::array<std::uint8_t,workspace_size>;
class WorkspaceSlots : public JournalAccess {
public:
    virtual ~WorkspaceSlots()=default;
    virtual SlotState read(unsigned,WorkspaceRecord&)noexcept=0;
    virtual bool replace(unsigned,const WorkspaceRecord&)noexcept=0;
};
inline std::uint32_t workspace_word(const WorkspaceRecord& r,std::size_t p)noexcept{
    std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=std::uint32_t(r[p+i])<<(8*i);return v;
}
inline void workspace_put_word(WorkspaceRecord& r,std::size_t p,std::uint32_t v)noexcept{
    for(unsigned i=0;i<4;++i)r[p+i]=static_cast<std::uint8_t>(v>>(8*i));
}
inline std::uint32_t workspace_crc(const WorkspaceRecord& r)noexcept{
    std::uint32_t c=0xffffffffu;for(std::size_t i=0;i<r.size()-4;++i){c^=r[i];for(unsigned b=0;b<8;++b)c=(c>>1)^((c&1u)?0xedb88320u:0u);}return ~c;
}
// Field helpers operate only on the payload, never the trailing CRC. Use
// subtraction after checking the cursor to avoid wraparound on invalid offsets.
inline bool field_fits(std::size_t p,std::size_t max)noexcept{
    constexpr auto end=workspace_size-4;
    return p<end&&max<=UINT8_MAX&&max<=end-p-1;
}
inline bool field_write(WorkspaceRecord& r,std::size_t& p,std::size_t max,std::string_view s)noexcept{
    if(!field_fits(p,max)||s.size()>max||s.find('\0')!=std::string_view::npos)return false;
    // Copy first so a source view into this record may overlap the destination.
    if(!s.empty())std::memmove(r.data()+p+1,s.data(),s.size());
    r[p]=static_cast<std::uint8_t>(s.size());
    for(std::size_t i=s.size();i<max;++i)r[p+1+i]=0;
    p+=1+max;return true;
}
inline bool field_read(const WorkspaceRecord& r,std::size_t& p,std::size_t max,std::string_view& s)noexcept{
    if(!field_fits(p,max))return false;
    const auto n=r[p];if(n>max)return false;
    for(std::size_t i=0;i<max;++i)if((i<n&&r[p+1+i]==0)||(i>=n&&r[p+1+i]!=0))return false;
    s={reinterpret_cast<const char*>(r.data()+p+1),n};p+=1+max;return true;
}
inline bool zero_range(const WorkspaceRecord& r,std::size_t p,std::size_t n)noexcept{
    if(p>r.size()-4||n>r.size()-4-p)return false;
    for(std::size_t i=0;i<n;++i)if(r[p+i])return false;
    return true;
}
inline bool encode_workspace(const Workspace& w,std::uint32_t generation,WorkspaceRecord& r)noexcept{
    if(!generation||w.history_size()>pager_app::history_capacity||w.contact_size()>pager_app::contact_capacity)return false;
    r.fill(0);r[0]='M';r[1]='S';r[2]='W';r[3]=1;r[4]=w.recording();r[5]=static_cast<std::uint8_t>(w.history_size());r[6]=static_cast<std::uint8_t>(w.contact_size());r[7]=w.draft().has_value();workspace_put_word(r,8,generation);
    std::size_t p=16;
    for(std::size_t i=0;i<pager_app::history_capacity;++i){if(auto e=w.history(i)){r[p++]=static_cast<std::uint8_t>(e->kind);r[p++]=static_cast<std::uint8_t>(e->network);if(pager_app::fixture_history(e->kind))r[3]=2;if(!pager_app::valid_history_origin(e->kind,e->network,e->peer.view())||!e->peer.valid_nonempty()||!e->body.valid_nonempty()||!field_write(r,p,80,e->peer.view())||!field_write(r,p,160,e->body.view()))return false;}else p+=history_wire;}
    for(std::size_t i=0;i<pager_app::contact_capacity;++i){if(auto e=w.contact(i)){r[p++]=static_cast<std::uint8_t>(e->network);if(!dualmesh::valid_network(e->network)||!e->peer.valid_nonempty()||!e->label.valid_nonempty()||!pager_app::workspace_printable(e->peer.view())||!pager_app::workspace_printable(e->label.view()))return false;
        // Decoder rejects duplicate network-qualified contact identities.
        for(std::size_t j=0;j<i;++j){const auto previous=w.contact(j);if(previous->network==e->network&&previous->peer.view()==e->peer.view())return false;}
        if(!field_write(r,p,80,e->peer.view())||!field_write(r,p,32,e->label.view()))return false;}else p+=contact_wire;}
    if(w.draft()){auto& d=*w.draft();r[p++]=static_cast<std::uint8_t>(d.network);if(!dualmesh::valid_network(d.network)||d.peer.length>dualmesh::max_address||d.body.length>dualmesh::max_text||!pager_app::workspace_printable(d.peer.view())||!pager_app::workspace_printable(d.body.view())||!field_write(r,p,80,d.peer.view())||!field_write(r,p,160,d.body.view()))return false;}else p+=draft_wire;
    workspace_put_word(r,p,workspace_crc(r));return true;
}
// Scratch is deliberately caller-owned, to avoid multi-kilobyte stack use on ESP32.
inline bool decode_workspace(const WorkspaceRecord& r,Workspace& scratch)noexcept{
    if(r[0]!='M'||r[1]!='S'||r[2]!='W'||(r[3]!=1&&r[3]!=2)||r[4]>1||r[5]>pager_app::history_capacity||r[6]>pager_app::contact_capacity||r[7]>1||!workspace_word(r,8)||!zero_range(r,12,4)||workspace_word(r,r.size()-4)!=workspace_crc(r))return false;
    scratch.reset();scratch.set_recording(r[4]!=0);std::size_t p=16;std::string_view peer,body;bool has_fixture=false;
    for(std::size_t i=0;i<pager_app::history_capacity;++i){if(i>=r[5]){if(!zero_range(r,p,history_wire))return false;p+=history_wire;continue;}auto k=static_cast<pager_app::HistoryKind>(r[p++]);auto n=static_cast<dualmesh::Network>(r[p++]);if(pager_app::fixture_history(k))has_fixture=true;if(!field_read(r,p,80,peer)||!field_read(r,p,160,body)||!scratch.append_history(k,n,peer,body))return false;}
    if(has_fixture!=(r[3]==2))return false;
    for(std::size_t i=0;i<pager_app::contact_capacity;++i){if(i>=r[6]){if(!zero_range(r,p,contact_wire))return false;p+=contact_wire;continue;}auto n=static_cast<dualmesh::Network>(r[p++]);if(!field_read(r,p,80,peer)||!field_read(r,p,32,body)||!scratch.put_contact(n,peer,body)||scratch.contact_size()!=i+1)return false;}
    if(r[7]){auto n=static_cast<dualmesh::Network>(r[p++]);if(!field_read(r,p,80,peer)||!field_read(r,p,160,body)||!scratch.save_draft(n,peer,body))return false;}else if(!zero_range(r,p,draft_wire))return false;
    return true;
}
inline bool unsupported_workspace_record(const WorkspaceRecord& r)noexcept{
    return r[0]=='M'&&r[1]=='S'&&r[2]=='W'&&r[3]!=1&&r[3]!=2&&workspace_word(r,8)&&workspace_word(r,r.size()-4)==workspace_crc(r);
}
class SdWorkspace final {
public:
    explicit SdWorkspace(WorkspaceSlots& io)noexcept:io_(io){}
    void invalidate_observation()noexcept{observed_=false;}
    void forget_baseline()noexcept{observed_=known_=false;}
    StorageRead load(Workspace& live)noexcept{
        forget_baseline();
        if(!io_.begin()){observed_=false;return StorageRead::unavailable;}
        const auto result=load_locked();
        if(!io_.end()){forget_baseline();return StorageRead::unavailable;}
        if(result==StorageRead::ok||result==StorageRead::recovered)live=scratch_;
        return result;
    }
    BaselineCheck revalidate()noexcept{
        observed_=false;
        if(!known_)return BaselineCheck::no_baseline;
        if(!io_.begin())return BaselineCheck::unavailable;
        const auto s=scan();const auto result=s.uncertain?BaselineCheck::unavailable:s.unsupported?BaselineCheck::unsupported:
            s.invalid||s.conflict?BaselineCheck::invalid:!matches(s)?BaselineCheck::changed:BaselineCheck::matched;
        if(!io_.end()){forget_baseline();return BaselineCheck::unavailable;}
        observed_=result==BaselineCheck::matched;return result;
    }
    bool save(const Workspace& live)noexcept{
        // Failed acquisition cannot distinguish contention from lost continuity.
        // A new verified observation is required even for a later no-op.
        if(!io_.begin()){observed_=false;return false;}
        const bool result=save_locked(live);
        const bool released=io_.end();
        if(!released)forget_baseline();else if(!result)observed_=false;
        return released&&result;
    }
private:
    StorageRead load_locked()noexcept{
        observed_=false;auto s=scan();if(s.uncertain)return StorageRead::unavailable;if(s.unsupported)return StorageRead::unsupported;if(s.conflict)return StorageRead::invalid;
        if(s.latest<0){if(s.invalid)return StorageRead::invalid;remember(s);return StorageRead::missing;}
        if(!decode_workspace(records_[s.latest],scratch_))return StorageRead::invalid;
        if(s.invalid){scratch_.set_recording(false);return StorageRead::recovered;}
        remember(s);return StorageRead::ok;
    }
    bool save_locked(const Workspace& live)noexcept{
        const auto s=scan();if(s.uncertain||s.unsupported||s.invalid||s.conflict||!observed_||!matches(s))return false;
        const auto generation=s.latest<0?0u:workspace_word(records_[s.latest],8);
        if(s.latest>=0){if(!encode_workspace(live,generation,buffer_))return false;if(buffer_==records_[s.latest])return true;}
        if(generation==UINT32_MAX)return false;
        if(!encode_workspace(live,generation+1,buffer_))return false;
        const unsigned slot=s.latest==0?1:0;
        if(!io_.replace(slot,buffer_)||io_.read(slot,records_[slot])!=SlotState::ok||records_[slot]!=buffer_){io_.commit_uncertain();forget_baseline();return false;}
        // Verify the complete final scan, not merely a generation/CRC pair.
        const auto final_scan=scan();
        if(final_scan.uncertain||final_scan.unsupported||final_scan.invalid||final_scan.conflict||
           final_scan.latest!=static_cast<int>(slot)||records_[slot]!=buffer_||
           !same_slot(final_scan,1u-slot)){
            io_.commit_uncertain();forget_baseline();return false;
        }
        remember(final_scan);return true;
    }
private:
    struct Scan {int latest{-1};bool uncertain{},invalid{},conflict{},unsupported{};SlotState states[2]{SlotState::missing,SlotState::missing};};
    // Full observed slot inventory, not a checksum-only identity, MAC or media lease.
    bool same_slot(const Scan& s,unsigned i)const noexcept{
        return baseline_states_[i]==s.states[i]&&
            (s.states[i]==SlotState::missing||(s.states[i]==SlotState::ok&&baseline_[i]==records_[i]));
    }
    bool matches(const Scan& s)const noexcept{return same_slot(s,0)&&same_slot(s,1);}
    void remember(const Scan& s)noexcept{
        observed_=known_=!s.uncertain&&!s.unsupported&&!s.invalid&&!s.conflict;
        for(unsigned i=0;i<2;++i){baseline_states_[i]=s.states[i];if(s.states[i]==SlotState::ok)baseline_[i]=records_[i];else baseline_[i].fill(0);}
    }
    Scan scan()noexcept{
        Scan s{};for(unsigned i=0;i<2;++i){auto state=io_.read(i,records_[i]);s.states[i]=state;if(state==SlotState::missing)continue;if(slot_read_uncertain(state)){s.uncertain=true;continue;}if(state==SlotState::ok&&unsupported_workspace_record(records_[i])){s.unsupported=true;continue;}if(state!=SlotState::ok||!decode_workspace(records_[i],scratch_)){s.invalid=true;continue;}
            if(s.latest<0||workspace_word(records_[i],8)>workspace_word(records_[s.latest],8))s.latest=static_cast<int>(i);
            else if(workspace_word(records_[i],8)==workspace_word(records_[s.latest],8)&&records_[i]!=records_[s.latest])s.conflict=true;
        }return s;
    }
    WorkspaceSlots& io_;WorkspaceRecord records_[2]{},buffer_{},baseline_[2]{};Workspace scratch_{};bool observed_{},known_{};SlotState baseline_states_[2]{};
};
}
