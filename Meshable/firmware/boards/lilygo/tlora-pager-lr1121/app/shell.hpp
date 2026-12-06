#pragma once
#include <DualMeshCore.h>
#include "workspace.hpp"
#include "../power/power_monitor.hpp"
#include <optional>
#include <string_view>
namespace meshable::pager_app {
// Flagship application controller; renderer and key mapper are separate.
// Single caller; no dynamic allocation, hardware access or background threads.
enum class Screen { home, networks, compose, review, inbox, power, diagnostics, settings, workspace, history, contacts, contact_edit, sd_initialize, outbox, countdown };
enum class Field { destination, body };
enum class ContactField { network, peer, label };
enum class ContactEditError { none, incomplete, duplicate, changed, full, invalid };
enum class ArchiveResult : std::uint8_t { not_attempted, unavailable, disabled, retained, rejected };
struct Status {
    Screen screen;
    std::optional<dualmesh::Network> active;
    bool release_pending;
    std::size_t meshtastic_pending, meshcore_pending, inbox_pending;
    std::uint32_t inbox_rejected;
    std::optional<dualmesh::Outcome> last_tx_attempt;
};
class Shell final {
public:
    Shell(dualmesh::MessagingService& messages, dualmesh::Inbox& inbox,
          pager_monitor::Monitor& power, Workspace* workspace=nullptr) noexcept : messages_(messages), inbox_(inbox), power_(power), workspace_(workspace) {}
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    Status status() const noexcept {
        return {screen_, messages_.active_network(), messages_.release_pending(),
            messages_.pending(dualmesh::Network::meshtastic), messages_.pending(dualmesh::Network::meshcore), inbox_.pending(), inbox_.rejected(), messages_.last_attempt()};
    }
    bool open(Screen screen) noexcept {
        if (draft_network_ || screen_==Screen::contact_edit || (screen != Screen::home && screen != Screen::networks &&
            screen != Screen::inbox && screen != Screen::power && screen != Screen::diagnostics && screen != Screen::settings && screen != Screen::workspace && screen != Screen::history && screen != Screen::contacts && screen != Screen::sd_initialize && screen != Screen::outbox && screen != Screen::countdown)) return false;
        screen_ = screen;
        outbox_selection_=0;outbox_review_=false;
        if(screen==Screen::outbox){dualmesh::Message m{};if(messages_.queued_at(0,m))outbox_selection_=m.id;}
        reset_inbox_view();
        if (screen==Screen::inbox) select_first_match();
        history_query_={}; history_selection_=0;
        if(screen==Screen::history) select_first_history();
        return true;
    }
    dualmesh::Error select(dualmesh::Network network) noexcept {
        return screen_ == Screen::networks ? messages_.activate(network) : dualmesh::Error::invalid;
    }
    dualmesh::Error offline() noexcept {
        return screen_ == Screen::networks ? messages_.shutdown() : dualmesh::Error::invalid;
    }
    bool compose(dualmesh::Network network) noexcept {
        if (draft_network_ || screen_==Screen::contact_edit || !dualmesh::valid_network(network)) return false;
        reset_inbox_view();
        draft_network_ = network; destination_ = {}; text_ = {}; field_ = Field::destination; screen_ = Screen::compose; return true;
    }
    std::optional<dualmesh::Network> draft_network() const noexcept { return draft_network_; }
    std::string_view destination() const noexcept { return destination_.view(); }
    std::string_view text() const noexcept { return text_.view(); }
    bool set_destination(std::string_view text) noexcept {
        return screen_ == Screen::compose && printable(text) && destination_.assign(text);
    }
    bool set_text(std::string_view text) noexcept {
        return screen_ == Screen::compose && printable(text) && text_.assign(text);
    }
    Field field() const noexcept { return field_; }
    bool focus(Field field) noexcept {
        if (screen_ != Screen::compose || (field != Field::destination && field != Field::body)) return false;
        field_ = field; return true;
    }
    bool type(char c) noexcept {
        if (static_cast<unsigned char>(c) < 32 ||
            static_cast<unsigned char>(c) > 126) return false;
        if (screen_==Screen::inbox) {
            if (!append(inbox_query_,c)) return false;
            select_first_match(); return true;
        }
        if (screen_==Screen::history) {
            if(!append(history_query_,c))return false;
            select_first_history(); return true;
        }
        if(screen_==Screen::contact_edit){
            if(contact_field_==ContactField::label)return append(contact_edit_.label,c);
            if(contact_field_==ContactField::peer&&!contact_original_)return append(contact_edit_.peer,c);
            return false;
        }
        if (screen_!=Screen::compose) return false;
        return field_ == Field::destination ? append(destination_, c) : append(text_, c);
    }
    bool backspace() noexcept {
        if (screen_==Screen::inbox) {
            if (!erase_last(inbox_query_)) return false;
            select_first_match(); return true;
        }
        if (screen_==Screen::history) {
            if(!erase_last(history_query_))return false;
            select_first_history(); return true;
        }
        if(screen_==Screen::contact_edit){
            if(contact_field_==ContactField::label)return erase_last(contact_edit_.label);
            if(contact_field_==ContactField::peer&&!contact_original_)return erase_last(contact_edit_.peer);
            return false;
        }
        if (screen_ != Screen::compose) return false;
        return field_ == Field::destination ? erase_last(destination_) : erase_last(text_);
    }
    bool review() noexcept {
        if (screen_ != Screen::compose || !draft_network_ || destination().empty() || text().empty()) return false;
        screen_ = Screen::review; return true;
    }
    bool edit() noexcept {
        if (screen_ != Screen::review) return false;
        screen_ = Screen::compose; return true;
    }
    dualmesh::Receipt confirm() noexcept {
        if (screen_ != Screen::review || !draft_network_) return {0, dualmesh::Error::invalid};
        // Network is captured when composing, never inferred from current RF mode.
        // No implicit bridge, activation, submission or retry.
        const auto receipt = messages_.enqueue(*draft_network_, destination(), text());
        if (receipt.error == dualmesh::Error::none) {
            if(workspace_)workspace_->add_history(HistoryKind::queued,*draft_network_,destination(),text());
            discard();
        }
        return receipt;
    }
    const Workspace* workspace()const noexcept{return workspace_;}
    bool archive_toggle()noexcept{if(!workspace_)return false;workspace_->set_recording(!workspace_->recording());return true;}
    bool save_current_draft()noexcept{return workspace_&&capture_draft(*workspace_);}
    bool reopen_saved_draft()noexcept{return workspace_&&restore_draft(*workspace_);}
    bool compose_contact(std::size_t i)noexcept{
        if(screen_!=Screen::contacts||!workspace_)return false;
        const auto* c=workspace_->contact(i);return c&&compose(c->network)&&set_destination(c->peer.view())&&focus(Field::body);
    }
    // Creation never overwrites an exact network/address. Rename retains it.
    bool begin_contact_edit(std::size_t i)noexcept {
        if(screen_!=Screen::contacts||!workspace_||draft_network_)return false;
        const auto* c=workspace_->contact(i);
        if(!c&&(i!=workspace_->contact_size()||i>=contact_capacity))return false;
        contact_original_=c?std::optional<Contact>(*c):std::nullopt;
        contact_edit_=c?*c:Contact{};
        if(!c)contact_edit_.network=dualmesh::Network::meshtastic;
        contact_field_=c?ContactField::label:ContactField::network;
        contact_error_=ContactEditError::none;screen_=Screen::contact_edit;return true;
    }
    const Contact& editing_contact()const noexcept{return contact_edit_;}
    ContactField contact_field()const noexcept{return contact_field_;}
    ContactEditError contact_error()const noexcept{return contact_error_;}
    bool renaming_contact()const noexcept{return contact_original_.has_value();}
    bool next_contact_field(bool forward)noexcept {
        if(screen_!=Screen::contact_edit||contact_original_)return false;
        contact_field_=static_cast<ContactField>((static_cast<unsigned>(contact_field_)+(forward?1u:2u))%3u);return true;
    }
    bool toggle_contact_network()noexcept {
        if(screen_!=Screen::contact_edit||contact_original_||contact_field_!=ContactField::network)return false;
        contact_edit_.network=contact_edit_.network==dualmesh::Network::meshtastic?dualmesh::Network::meshcore:dualmesh::Network::meshtastic;return true;
    }
    bool cancel_contact_edit()noexcept {
        if(screen_!=Screen::contact_edit)return false;
        contact_edit_={};contact_original_.reset();contact_error_=ContactEditError::none;screen_=Screen::contacts;return true;
    }
    bool commit_contact_edit()noexcept {
        if(screen_!=Screen::contact_edit||!workspace_)return false;
        if(contact_edit_.peer.view().empty()||contact_edit_.label.view().empty()){
            contact_error_=ContactEditError::incomplete;return false;
        }
        bool exists=false;
        for(std::size_t i=0;i<workspace_->contact_size();++i){
            const auto& c=*workspace_->contact(i);
            if(c.network!=contact_edit_.network||c.peer.view()!=contact_edit_.peer.view())continue;
            exists=true;
            if(!contact_original_){contact_error_=ContactEditError::duplicate;return false;}
            if(c.label.view()!=contact_original_->label.view()){contact_error_=ContactEditError::changed;return false;}
        }
        if(exists!=contact_original_.has_value()){contact_error_=ContactEditError::changed;return false;}
        if(!exists&&workspace_->contact_size()==contact_capacity){contact_error_=ContactEditError::full;return false;}
        if(!workspace_->put_contact(contact_edit_.network,contact_edit_.peer.view(),contact_edit_.label.view())){
            contact_error_=ContactEditError::invalid;return false;
        }
        return cancel_contact_edit();
    }
    bool capture_draft(Workspace& store)const noexcept {
        if(!draft_network_)return false;
        return store.save_draft(*draft_network_,destination(),text());
    }
    bool restore_draft(const Workspace& store)noexcept {
        if(draft_network_||!store.draft())return false;
        const auto& d=*store.draft();
        // Restore editor only, never review or queue.
        if(!compose(d.network))return false;
        destination_=d.peer;text_=d.body;return true;
    }
    ArchiveResult archive_received(dualmesh::Network n,std::string_view sender,std::string_view body)noexcept {
        if(!workspace_)return ArchiveResult::unavailable;
        if(!workspace_->recording())return ArchiveResult::disabled;
        return workspace_->add_history(HistoryKind::received,n,sender,body)?ArchiveResult::retained:ArchiveResult::rejected;
    }
    void discard() noexcept { draft_network_.reset(); destination_ = {}; text_ = {}; screen_ = Screen::home; }
    // Queue-only view. Copy-out access and stable IDs, no implicit activation.
    bool read_outbox(dualmesh::Message& message) const noexcept {
        return screen_==Screen::outbox&&messages_.find_queued(outbox_selection_,message);
    }
    std::size_t outbox_position() const noexcept {
        dualmesh::Message m{};
        for(std::size_t i=0;messages_.queued_at(i,m);++i)if(m.id==outbox_selection_)return i+1;
        return 0;
    }
    bool browse_outbox(bool forward) noexcept {
        if(screen_!=Screen::outbox)return false;
        outbox_review_=false;const auto count=messages_.pending();
        if(!count)return false;
        const auto position=outbox_position();
        const auto index=position?(forward?position%count:(position+count-2)%count):(forward?0:count-1);
        dualmesh::Message m{};if(!messages_.queued_at(index,m))return false;
        outbox_selection_=m.id;return true;
    }
    bool review_outbox_cancel() noexcept {
        dualmesh::Message m{};if(!read_outbox(m))return false;
        outbox_review_=true;return true;
    }
    bool outbox_cancel_armed()const noexcept{return screen_==Screen::outbox&&outbox_review_;}
    void abort_outbox_cancel()noexcept{outbox_review_=false;}
    bool confirm_outbox_cancel()noexcept{
        if(!outbox_cancel_armed())return false;
        outbox_review_=false;
        // No queue freeze: the item may have left while reviewing. Never
        // substitute another entry or claim to retract adapter/RF work.
        return messages_.cancel(outbox_selection_);
    }
    bool read(dualmesh::IncomingMessage& message) const noexcept {
        return screen_ == Screen::inbox && inbox_.find(inbox_selection_,message) && matches(message);
    }
    bool dismiss(dualmesh::IncomingMessage& message) noexcept {
        if (!read(message) || !inbox_.remove(inbox_selection_,message)) return false;
        select_first_match(); return true;
    }
    std::string_view inbox_query() const noexcept { return inbox_query_.view(); }
    std::size_t inbox_matches() const noexcept {
        std::size_t count=0; dualmesh::IncomingMessage msg{};
        for(std::size_t i=0;inbox_.at(i,msg);++i) if(matches(msg)) ++count;
        return count;
    }
    std::size_t inbox_position() const noexcept {
        std::size_t position=0; dualmesh::IncomingMessage msg{};
        for(std::size_t i=0;inbox_.at(i,msg);++i) if(matches(msg)) {
            ++position; if(msg.local_id==inbox_selection_) return position;
        }
        return 0;
    }
    bool browse_inbox(bool forward) noexcept {
        if(screen_!=Screen::inbox) return false;
        std::array<std::uint32_t,dualmesh::inbox_capacity> ids{};
        std::size_t count=0,selected=ids.size(); dualmesh::IncomingMessage msg{};
        for(std::size_t i=0;inbox_.at(i,msg);++i) if(matches(msg)) {
            if(msg.local_id==inbox_selection_) selected=count;
            ids[count++]=msg.local_id;
        }
        if(!count){inbox_selection_=0;return false;}
        const auto next=selected>=count?(forward?0:count-1):(forward?(selected+1)%count:(selected+count-1)%count);
        inbox_selection_=ids[next]; return true;
    }
    // A decoded sender/network scope is not an authenticated conversation ID.
    bool sender_scope() const noexcept { return scope_network_.has_value(); }
    std::optional<dualmesh::Network> sender_scope_network()const noexcept{return scope_network_;}
    std::string_view sender_scope_peer()const noexcept{return scope_sender_.view();}
    bool enter_sender_scope() noexcept {
        dualmesh::IncomingMessage msg{};
        if(sender_scope() || !read(msg))return false;
        scope_network_=msg.network; scope_sender_=msg.sender;
        saved_query_=inbox_query_; saved_selection_=inbox_selection_;
        inbox_query_={}; return true;
    }
    bool leave_sender_scope() noexcept {
        if(screen_!=Screen::inbox || !sender_scope())return false;
        scope_network_.reset(); scope_sender_={};
        inbox_query_=saved_query_; inbox_selection_=saved_selection_;
        saved_query_={}; saved_selection_=0; return true;
    }
    std::string_view history_query()const noexcept{return history_query_.view();}
    const HistoryEntry* read_history()const noexcept {
        if(screen_!=Screen::history||!workspace_)return nullptr;
        const auto* e=workspace_->history(history_selection_);
        return e&&history_matches(*e)?e:nullptr;
    }
    std::size_t history_matches_count()const noexcept {
        std::size_t count=0;
        if(workspace_)for(std::size_t i=0;i<workspace_->history_size();++i)if(history_matches(*workspace_->history(i)))++count;
        return count;
    }
    std::size_t history_position()const noexcept {
        if(!read_history())return 0;
        std::size_t count=0;
        for(std::size_t i=0;i<=history_selection_;++i)if(history_matches(*workspace_->history(i)))++count;
        return count;
    }
    bool browse_history(bool forward)noexcept {
        if(screen_!=Screen::history||!workspace_)return false;
        std::array<std::size_t,history_capacity> indices{};
        std::size_t count=0,selected=history_capacity;
        for(std::size_t i=0;i<workspace_->history_size();++i)if(history_matches(*workspace_->history(i))){
            if(i==history_selection_)selected=count;
            indices[count++]=i;
        }
        if(!count){history_selection_=history_capacity;return false;}
        history_selection_=indices[selected>=count?(forward?0:count-1):(forward?(selected+1)%count:(selected+count-1)%count)];return true;
    }
    bool reply_inbox() noexcept {
        dualmesh::IncomingMessage msg{};
        if(!read(msg) || !printable(msg.sender.view())) return false;
        return compose(msg.network)&&set_destination(msg.sender.view())&&focus(Field::body);
    }
    void invalidate_clock() noexcept { power_.invalidate_clock(); }
    bool observe_time(pager_monitor::Millis now) noexcept { return power_.observe_time(now); }
    pager_monitor::Poll poll(pager_monitor::Millis now) noexcept { return power_.poll(now); }
    template<class Sample>
    pager_monitor::Poll poll_checked(pager_monitor::Millis now,Sample&& sample) noexcept { return power_.poll_checked(now,sample); }
    pager_monitor::View battery(pager_monitor::Millis now) noexcept { return power_.view(now); }
private:
    static unsigned char fold(unsigned char c) noexcept { return c>='A'&&c<='Z'?static_cast<unsigned char>(c+('a'-'A')):c; }
    static bool contains(std::string_view value,std::string_view query) noexcept {
        if(query.size()>value.size()) return false;
        for(std::size_t i=0;i<=value.size()-query.size();++i){
            std::size_t j=0;while(j<query.size()&&fold(value[i+j])==fold(query[j]))++j;
            if(j==query.size()) return true;
        }
        return false;
    }
    void reset_inbox_view()noexcept {
        inbox_query_={}; inbox_selection_=0; scope_network_.reset(); scope_sender_={}; saved_query_={}; saved_selection_=0;
    }
    bool history_matches(const HistoryEntry& e)const noexcept {
        const auto q=history_query();
        return contains(e.peer.view(),q)||contains(e.body.view(),q)||contains(e.network==dualmesh::Network::meshcore?"MeshCore":"Meshtastic",q);
    }
    void select_first_history()noexcept {
        history_selection_=history_capacity;
        if(workspace_)for(std::size_t i=0;i<workspace_->history_size();++i)if(history_matches(*workspace_->history(i))){history_selection_=i;break;}
    }
    bool matches(const dualmesh::IncomingMessage& msg) const noexcept {
        if(scope_network_ && (msg.network!=*scope_network_||msg.sender.view()!=scope_sender_.view()))return false;
        const auto query=inbox_query();
        return contains(msg.sender.view(),query)||contains(msg.text.view(),query)||
            contains(msg.network==dualmesh::Network::meshcore?"MeshCore":"Meshtastic",query);
    }
    void select_first_match() noexcept {
        inbox_selection_=0;dualmesh::IncomingMessage msg{};
        for(std::size_t i=0;inbox_.at(i,msg);++i) if(matches(msg)){inbox_selection_=msg.local_id;break;}
    }
    template<std::size_t N> static bool append(dualmesh::FixedText<N>& field, char c) noexcept {
        if (field.length == N) return false;
        field.bytes[field.length++] = c; return true;
    }
    template<std::size_t N> static bool erase_last(dualmesh::FixedText<N>& field) noexcept {
        if (!field.length) return false;
        field.bytes[--field.length] = 0; return true;
    }
    static bool printable(std::string_view text) noexcept {
        // Initial physical-QWERTY ASCII editor only. No controls or fake Unicode support.
        for (unsigned char c : text) if (c < 32 || c > 126) return false;
        return true;
    }
    dualmesh::MessagingService& messages_;
    dualmesh::Inbox& inbox_;
    pager_monitor::Monitor& power_;
    Workspace* workspace_{};
    Screen screen_{Screen::home};
    dualmesh::FixedText<32> inbox_query_{};
    std::uint32_t inbox_selection_{},outbox_selection_{};
    bool outbox_review_{};
    std::optional<dualmesh::Network> scope_network_;
    dualmesh::FixedText<dualmesh::max_address> scope_sender_{};
    dualmesh::FixedText<32> saved_query_{}, history_query_{};
    std::uint32_t saved_selection_{};
    std::size_t history_selection_{history_capacity};
    Contact contact_edit_{};
    std::optional<Contact> contact_original_;
    ContactField contact_field_{ContactField::network};
    ContactEditError contact_error_{ContactEditError::none};
    Field field_{Field::destination};
    std::optional<dualmesh::Network> draft_network_;
    dualmesh::FixedText<dualmesh::max_address> destination_;
    dualmesh::FixedText<dualmesh::max_text> text_;
};
} // namespace meshable::pager_app
