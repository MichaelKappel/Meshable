#pragma once
#include <DualMeshCore.h>
namespace meshable::pager_app {
// User-selected archive of decoded messages, not a delivery ledger. No credentials.
// Bounded append-only history until explicit export/clear (not automatic eviction).
constexpr std::size_t history_capacity=16, contact_capacity=8, label_capacity=32;
enum class HistoryKind : std::uint8_t { received=1, queued=2 };
struct HistoryEntry { HistoryKind kind{}; dualmesh::Network network{}; dualmesh::FixedText<dualmesh::max_address> peer; dualmesh::FixedText<dualmesh::max_text> body; };
struct Contact {dualmesh::Network network{};dualmesh::FixedText<dualmesh::max_address> peer;dualmesh::FixedText<label_capacity> label;};
struct SavedDraft {dualmesh::Network network{};dualmesh::FixedText<dualmesh::max_address> peer;dualmesh::FixedText<dualmesh::max_text> body;};
class Workspace final {
public:
    bool recording()const noexcept{return recording_;}
    void set_recording(bool enabled)noexcept{recording_=enabled;}
    std::size_t history_size()const noexcept{return history_count_;}
    std::size_t contact_size()const noexcept{return contact_count_;}
    std::uint32_t dropped()const noexcept{return dropped_;}
    const HistoryEntry* history(std::size_t i)const noexcept{return i<history_count_?&history_[i]:nullptr;}
    const Contact* contact(std::size_t i)const noexcept{return i<contact_count_?&contacts_[i]:nullptr;}
    const std::optional<SavedDraft>& draft()const noexcept{return draft_;}
    bool add_history(HistoryKind kind,dualmesh::Network n,std::string_view peer,std::string_view body)noexcept{
        if(!recording_)return true;
        if(append_history(kind,n,peer,body))return true;
        if(dropped_!=UINT32_MAX)++dropped_;
        return false;
    }
    // Separate decode path; no recorder enable or loss-counter side effect.
    bool append_history(HistoryKind kind,dualmesh::Network n,std::string_view peer,std::string_view body)noexcept{
        HistoryEntry entry{};entry.kind=kind;entry.network=n;
        if(history_count_==history_capacity||(kind!=HistoryKind::received&&kind!=HistoryKind::queued)||!dualmesh::valid_network(n)||!entry.peer.assign(peer)||!entry.body.assign(body))return false;
        history_[history_count_++]=entry;return true;
    }
    bool put_contact(dualmesh::Network n,std::string_view peer,std::string_view label)noexcept{
        Contact entry{};entry.network=n;
        if(!dualmesh::valid_network(n)||!entry.peer.assign(peer)||!entry.label.assign(label)||!printable(peer)||!printable(label))return false;
        for(std::size_t i=0;i<contact_count_;++i)if(contacts_[i].network==n&&contacts_[i].peer.view()==peer){contacts_[i]=entry;return true;}
        if(contact_count_==contact_capacity)return false;
        contacts_[contact_count_++]=entry;return true;
    }
    bool save_draft(dualmesh::Network n,std::string_view peer,std::string_view body)noexcept{
        SavedDraft d{};d.network=n;
        if(!dualmesh::valid_network(n)||!printable(peer)||!printable(body)||(!peer.empty()&&!d.peer.assign(peer))||(!body.empty()&&!d.body.assign(body)))return false;
        draft_=d;return true;
    }
    void clear_draft()noexcept{draft_.reset();}
    // Explicit local clear only; disk remains unchanged until a later save.
    void clear_history()noexcept{for(auto& e:history_)e=HistoryEntry{};history_count_=0;dropped_=0;}
    void reset()noexcept{clear_history();for(auto& e:contacts_)e=Contact{};contact_count_=0;draft_.reset();recording_=false;}
private:
    static bool printable(std::string_view v)noexcept{for(unsigned char c:v)if(c<32||c>126)return false;return true;}
    std::array<HistoryEntry,history_capacity> history_{};
    std::array<Contact,contact_capacity> contacts_{};
    std::size_t history_count_{},contact_count_{};
    std::optional<SavedDraft> draft_;
    bool recording_{};std::uint32_t dropped_{};
};
}
