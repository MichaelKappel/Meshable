#pragma once
#include <DualMeshCore.h>
#include "workspace.hpp"
#include "archive_browser.hpp"
#include "../power/power_monitor.hpp"
#include <optional>
#include <string_view>
namespace meshable::pager_app {
// Flagship application controller; renderer and key mapper are separate.
// Single caller; no dynamic allocation, hardware access or background threads.
enum class Screen { home, networks, compose, review, inbox, power, diagnostics, settings, workspace, history, contacts, contact_edit, sd_initialize, outbox, countdown, workspace_remove, draft_replace, archive_shelf };
enum class DraftSave { rejected, captured, review };
enum class RemoveKind { contact, draft, history };
enum class Field { destination, body };
enum class ContactField { network, peer, label };
enum class ContactEditError { none, incomplete, duplicate, changed, full, invalid };
enum class ArchiveResult : std::uint8_t { not_attempted, unavailable, disabled, retained, rejected };
struct OutboxEditReview {std::uint32_t id{};std::uint64_t navigation{};};
struct InboxCleanupReview {std::array<std::uint32_t,dualmesh::inbox_capacity> ids{};std::size_t count{};std::uint64_t navigation{};};
struct InboxReview {std::uint32_t id{};std::uint64_t navigation{};bool unread{},unread_only{};};
struct Status {
    Screen screen;
    std::optional<dualmesh::Network> active;
    bool release_pending;
    std::size_t meshtastic_pending, meshcore_pending, inbox_pending;
    std::uint32_t inbox_rejected;
    std::optional<dualmesh::Outcome> last_tx_attempt;
    std::size_t mt_unread{},mc_unread{};
};
class Shell final {
public:
    Shell(dualmesh::MessagingService& messages, dualmesh::Inbox& inbox,
          pager_monitor::Monitor& power, Workspace* workspace=nullptr) noexcept : messages_(messages), inbox_(inbox), power_(power), workspace_(workspace) {}
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    Status status() const noexcept {
        return {screen_, messages_.active_network(), messages_.release_pending(),
            messages_.pending(dualmesh::Network::meshtastic), messages_.pending(dualmesh::Network::meshcore), inbox_.pending(), inbox_.rejected(), messages_.last_attempt(), inbox_.unread(dualmesh::Network::meshtastic), inbox_.unread(dualmesh::Network::meshcore)};
    }
    bool open(Screen screen) noexcept {
        if ((draft_network_&&!draft_paused_) || (draft_paused_&&(screen==Screen::workspace||screen==Screen::history||screen==Screen::contacts||screen==Screen::sd_initialize)) || (screen_==Screen::contact_edit || screen_==Screen::workspace_remove) || (screen != Screen::home && screen != Screen::networks &&
            screen != Screen::inbox && screen != Screen::power && screen != Screen::diagnostics && screen != Screen::settings && screen != Screen::workspace && screen != Screen::history && screen != Screen::contacts && screen != Screen::sd_initialize && screen != Screen::outbox && screen != Screen::countdown)) return false;
        close_archive();set_screen(screen);
        outbox_selection_=0;outbox_review_=false;
        if(screen==Screen::outbox){dualmesh::Message m{};if(messages_.queued_at(0,m))outbox_selection_=m.id;}
        reset_inbox_view();
        if (screen==Screen::inbox) select_first_match();
        history_query_={}; history_selection_=0; history_scope_network_.reset();history_scope_peer_={};history_saved_query_={};
        if(screen==Screen::history) select_first_history();
        return true;
    }
    // The caller owns the snapshot and must outlive the open view. The view
    // accepts only a fully captured read-only snapshot while offline.
    bool open_archive(ArchiveBrowser& browser)noexcept{
        if(!browser.ready()||archive_||draft_network_||messages_.active_network()||messages_.release_pending()||screen_==Screen::contact_edit||screen_==Screen::workspace_remove||screen_==Screen::draft_replace||screen_==Screen::sd_initialize||screen_==Screen::review)return false;
        archive_=&browser;set_screen(Screen::archive_shelf);return true;
    }
    ArchiveBrowser* archive_view()noexcept{return screen_==Screen::archive_shelf&&!messages_.active_network()&&!messages_.release_pending()?archive_:nullptr;}
    void close_archive()noexcept{if(archive_){archive_->close();archive_=nullptr;}if(screen_==Screen::archive_shelf)set_screen(Screen::workspace);}
    dualmesh::Error select(dualmesh::Network network) noexcept {
        return screen_ == Screen::networks ? messages_.activate(network) : dualmesh::Error::invalid;
    }
    dualmesh::Error offline() noexcept {
        return screen_ == Screen::networks ? messages_.shutdown() : dualmesh::Error::invalid;
    }
    std::uint64_t navigation_revision() const noexcept {return navigation_revision_;}
    bool navigation_current(std::uint64_t revision) const noexcept{return navigation_revision_!=UINT64_MAX&&revision==navigation_revision_;}
    std::uint64_t network_revision() const noexcept { return messages_.lifecycle_revision(); }
    bool network_current(std::uint64_t revision) const noexcept { return messages_.matches_lifecycle(revision); }
    // A reviewed logical action is independent of the underlying screen/editor.
    dualmesh::Error reviewed_network(std::uint64_t revision, std::optional<dualmesh::Network> target) noexcept {
        if (!network_current(revision)) return dualmesh::Error::invalid;
        close_archive();return target ? messages_.activate(*target) : messages_.shutdown();
    }
    bool compose(dualmesh::Network network) noexcept {
        if (draft_network_ || (screen_==Screen::contact_edit || screen_==Screen::workspace_remove) || !dualmesh::valid_network(network)) return false;
        close_archive();reset_inbox_view();
        draft_network_ = network; destination_ = {}; text_ = {}; field_ = Field::destination; set_screen(Screen::compose); return true;
    }
    std::optional<dualmesh::Network> draft_network() const noexcept { return draft_network_; }
    bool draft_paused() const noexcept {return draft_paused_;}
    bool pause_draft() noexcept {
        if(!draft_network_||draft_paused_||screen_!=Screen::compose)return false;
        draft_paused_=true;set_screen(Screen::home);return true;
    }
    bool resume_draft() noexcept {
        if(!draft_network_||!draft_paused_||screen_!=Screen::home)return false;
        draft_paused_=false;set_screen(Screen::compose);return true;
    }
    std::optional<std::uint64_t> review_draft_discard() const noexcept {
        if(!draft_network_||!(screen_==Screen::compose||screen_==Screen::review||(screen_==Screen::home&&draft_paused_))||!navigation_current(navigation_revision_))return {};
        return navigation_revision_;
    }
    bool draft_discard_current(std::uint64_t revision)const noexcept {
        const auto current=review_draft_discard();return current&&*current==revision;
    }
    bool discard_reviewed_draft(std::uint64_t revision)noexcept {
        if(!draft_discard_current(revision))return false;
        discard();return true;
    }
    std::string_view destination() const noexcept { return destination_.view(); }
    std::string_view text() const noexcept { return text_.view(); }
    bool set_destination(std::string_view text) noexcept {
        if(screen_!=Screen::compose||!printable(text)||!destination_.assign(text))return false;
        change_navigation();return true;
    }
    bool set_text(std::string_view text) noexcept {
        if(screen_!=Screen::compose||!printable(text)||!text_.assign(text))return false;
        change_navigation();return true;
    }
    Field field() const noexcept { return field_; }
    bool focus(Field field) noexcept {
        if (screen_ != Screen::compose || (field != Field::destination && field != Field::body)) return false;
        field_ = field; return true;
    }
    bool type(char c) noexcept {
        if (static_cast<unsigned char>(c) < 32 ||
            static_cast<unsigned char>(c) > 126) return false;
        if(auto* archive=archive_view())return archive->type(c);
        if (screen_==Screen::inbox) {
            if (!append(inbox_query_,c)) return false;
            select_first_match();change_navigation(); return true;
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
        const bool changed=field_ == Field::destination ? append(destination_, c) : append(text_, c);
        if(changed)change_navigation();
        return changed;
    }
    bool backspace() noexcept {
        if(auto* archive=archive_view())return archive->erase();
        if (screen_==Screen::inbox) {
            if (!erase_last(inbox_query_)) return false;
            select_first_match();change_navigation(); return true;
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
        const bool changed=field_ == Field::destination ? erase_last(destination_) : erase_last(text_);
        if(changed)change_navigation();
        return changed;
    }
    bool review() noexcept {
        if (screen_ != Screen::compose || !draft_network_ || destination().empty() || dualmesh::reserved_fixture_label(destination()) || text().empty()) return false;
        set_screen(Screen::review); return true;
    }
    bool edit() noexcept {
        if (screen_ != Screen::review) return false;
        set_screen(Screen::compose); return true;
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
    DraftSave prepare_draft_save()noexcept{
        if(!workspace_||!draft_network_||(screen_!=Screen::compose&&screen_!=Screen::review))return DraftSave::rejected;
        if(const auto& old=workspace_->draft();old&&(old->network!=*draft_network_||old->peer.view()!=destination()||old->body.view()!=text())){
            if(!workspace_->matches_revision(workspace_->revision()))return DraftSave::rejected;
            draft_replace_revision_=workspace_->revision();draft_replace_return_=screen_;set_screen(Screen::draft_replace);
            return DraftSave::review;
        }
        return capture_draft(*workspace_)?DraftSave::captured:DraftSave::rejected;
    }
    bool draft_replace_current()const noexcept{return screen_==Screen::draft_replace&&workspace_&&workspace_->matches_revision(draft_replace_revision_);}
    bool cancel_draft_replace()noexcept{
        if(screen_!=Screen::draft_replace)return false;
        set_screen(draft_replace_return_);draft_replace_revision_=0;return true;
    }
    bool confirm_draft_replace()noexcept{
        if(!draft_replace_current()||!draft_network_||!workspace_->save_draft(*draft_network_,destination(),text()))return false;
        return cancel_draft_replace();
    }
    bool reopen_saved_draft()noexcept{return workspace_&&restore_draft(*workspace_);}
    bool compose_contact(std::size_t i)noexcept{
        if(screen_!=Screen::contacts||!workspace_)return false;
        const auto* c=workspace_->contact(i);return c&&c->peer.valid_nonempty()&&printable(c->peer.view())&&compose(c->network)&&set_destination(c->peer.view())&&focus(Field::body);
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
        contact_error_=ContactEditError::none;set_screen(Screen::contact_edit);return true;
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
        contact_edit_={};contact_original_.reset();contact_error_=ContactEditError::none;set_screen(Screen::contacts);return true;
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
        if(!draft_network_||(screen_!=Screen::compose&&screen_!=Screen::review))return false;
        return store.save_draft(*draft_network_,destination(),text());
    }
    bool restore_draft(const Workspace& store)noexcept {
        if(draft_network_||!store.draft())return false;
        const auto& d=*store.draft();
        // Restore editor only, never review or queue.
        if(d.peer.length>dualmesh::max_address||d.body.length>dualmesh::max_text||!printable(d.peer.view())||!printable(d.body.view()))return false;
        if(!compose(d.network))return false;
        // Copy only validated logical bytes, not raw unused storage.
        if(!d.peer.view().empty())(void)destination_.assign(d.peer.view());
        if(!d.body.view().empty())(void)text_.assign(d.body.view());
        return true;
    }
    // Local RAM deletion only, never a disk erase or RF retract. A review
    // binds the live workspace revision; any intervening mutation/reload cancels.
    bool begin_remove(RemoveKind kind,std::size_t index=0)noexcept{
        if(!workspace_||draft_network_||!workspace_->matches_revision(workspace_->revision()))return false;
        if(kind==RemoveKind::contact){
            if(screen_!=Screen::contacts)return false;
            const auto* c=workspace_->contact(index);if(!c)return false;remove_contact_=*c;
        }else if(kind==RemoveKind::draft){if(screen_!=Screen::workspace||!workspace_->draft())return false;}
        else if(kind==RemoveKind::history){if(screen_!=Screen::history||!workspace_->history_size())return false;}
        else return false;
        remove_kind_=kind;remove_revision_=workspace_->revision();remove_count_=workspace_->history_size();
        remove_return_=screen_;set_screen(Screen::workspace_remove);return true;
    }
    RemoveKind remove_kind()const noexcept{return remove_kind_;}
    const Contact& remove_contact()const noexcept{return remove_contact_;}
    std::size_t remove_count()const noexcept{return remove_count_;}
    bool remove_current()const noexcept{return screen_==Screen::workspace_remove&&workspace_&&workspace_->matches_revision(remove_revision_);}
    bool cancel_remove()noexcept{
        if(screen_!=Screen::workspace_remove)return false;
        set_screen(remove_return_);remove_contact_={};remove_revision_=0;remove_count_=0;return true;
    }
    bool confirm_remove()noexcept{
        if(!remove_current())return false;
        bool ok=true;
        if(remove_kind_==RemoveKind::contact)ok=workspace_->remove_contact(remove_contact_.network,remove_contact_.peer.view());
        else if(remove_kind_==RemoveKind::draft)workspace_->clear_draft();
        else if(remove_kind_==RemoveKind::history)workspace_->clear_history();
        else return false;
        (void)cancel_remove();if(screen_==Screen::history)select_first_history();return ok;
    }
    ArchiveResult archive_received(dualmesh::Network n,std::string_view sender,std::string_view body,dualmesh::IngressOrigin origin=dualmesh::IngressOrigin::unverified)noexcept {
        if(!dualmesh::valid_ingress_origin(n,sender,origin))return ArchiveResult::rejected;
        if(!workspace_)return ArchiveResult::unavailable;
        if(!workspace_->recording())return ArchiveResult::disabled;
        return workspace_->add_history(history_kind(origin),n,sender,body)?ArchiveResult::retained:ArchiveResult::rejected;
    }
    void discard() noexcept { close_archive();draft_network_.reset(); draft_paused_=false; destination_ = {}; text_ = {}; set_screen(Screen::home); }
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
        outbox_selection_=m.id;change_navigation();return true;
    }
    // Copy only an exact, still-queued message back into the single RAM editor.
    // A review does not freeze dispatch. No saved draft or history mutation.
    std::optional<OutboxEditReview> review_outbox_edit() const noexcept {
        dualmesh::Message m{};
        if(draft_network_||outbox_review_||!navigation_current(navigation_revision_)||!read_outbox(m)||
           !m.destination.valid_nonempty()||!m.text.valid_nonempty()||!printable(m.destination.view())||!printable(m.text.view()))return {};
        return OutboxEditReview{m.id,navigation_revision_};
    }
    bool outbox_edit_current(OutboxEditReview review) const noexcept {
        const auto current=review_outbox_edit();return current&&current->id==review.id&&current->navigation==review.navigation;
    }
    bool return_outbox_to_draft(OutboxEditReview review) noexcept {
        dualmesh::Message m{};
        if(!outbox_edit_current(review)||!read_outbox(m)||m.id!=review.id)return false;
        // Single-owner event loop: exact ID removal and no-fail fixed-buffer
        // editor assignment are one local operation, with no adapter call.
        if(!messages_.cancel(m.id))return false;
        draft_network_=m.network;draft_paused_=false;destination_=m.destination;text_=m.text;field_=Field::body;
        outbox_selection_=0;outbox_review_=false;set_screen(Screen::compose);return true;
    }
    bool review_outbox_cancel() noexcept {
        dualmesh::Message m{};if(!read_outbox(m))return false;
        outbox_review_=true;change_navigation();return true;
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
    // A passive frame/read never changes local read state. Capture the exact
    // selected ID, navigation epoch and triage state before a reviewed action.
    std::optional<InboxReview> review_inbox() const noexcept {
        dualmesh::IncomingMessage message{};
        if (screen_!=Screen::inbox||!navigation_current(navigation_revision_)) return {};
        if(!read(message)){
            if(!inbox_unread_only_)return {};
            return InboxReview{0,navigation_revision_,false,true}; // filter exit only
        }
        return InboxReview{message.local_id,navigation_revision_,message.unread,inbox_unread_only_};
    }
    bool inbox_review_current(InboxReview review) const noexcept {
        dualmesh::IncomingMessage message{};
        if(screen_!=Screen::inbox||!navigation_current(review.navigation)||review.unread_only!=inbox_unread_only_)return false;
        if(!review.id)return inbox_unread_only_&&!read(message);
        return read(message)&&message.local_id==review.id&&message.unread==review.unread;
    }
    bool mark_inbox(InboxReview review) noexcept {
        if(!review.id||!inbox_review_current(review))return false;
        const auto position=inbox_position();
        if(!inbox_.set_unread(review.id,!review.unread))return false;
        if(inbox_unread_only_)select_match_at(position);
        change_navigation();return true;
    }
    // Snapshot exactly the read entries matching the current query and sender
    // scope; never admit unread entries or implicitly broaden the filter.
    std::optional<InboxCleanupReview> review_inbox_cleanup()const noexcept {
        if(screen_!=Screen::inbox||inbox_unread_only_||!navigation_current(navigation_revision_))return {};
        InboxCleanupReview review{};review.navigation=navigation_revision_;
        dualmesh::IncomingMessage message{};
        for(std::size_t i=0;inbox_.at(i,message);++i)
            if(!message.unread&&matches(message))review.ids[review.count++]=message.local_id;
        if(!review.count)return {};
        return review;
    }
    bool inbox_cleanup_current(const InboxCleanupReview& review)const noexcept {
        const auto current=review_inbox_cleanup();
        return current&&current->navigation==review.navigation&&current->count==review.count&&current->ids==review.ids;
    }
    bool cleanup_inbox(const InboxCleanupReview& review)noexcept {
        if(!inbox_cleanup_current(review))return false;
        const auto position=inbox_position();
        if(!inbox_.remove_read_batch(review.ids,review.count))return false;
        dualmesh::IncomingMessage message{};
        if(!read(message))select_match_at(position);
        change_navigation();return true;
    }
    bool inbox_unread_only()const noexcept{return inbox_unread_only_;}
    bool toggle_inbox_filter(InboxReview review)noexcept{
        if(!inbox_review_current(review))return false;
        inbox_unread_only_=!inbox_unread_only_;
        dualmesh::IncomingMessage message{};
        if(!read(message))select_first_match();
        change_navigation();return true;
    }
    bool dismiss(InboxReview review) noexcept {
        if (!review.id||!inbox_review_current(review)) return false;
        const auto position=inbox_position();
        dualmesh::IncomingMessage message{};
        if (!inbox_.remove(review.id,message)) return false;
        // Keep the next visible match, or the preceding one at the end.
        // Preserve query/sender scope; never jump to a different network scope.
        select_match_at(position);change_navigation();return true;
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
        inbox_selection_=ids[next];change_navigation(); return true;
    }
    // A decoded sender/network scope is not an authenticated conversation ID.
    bool sender_scope() const noexcept { return scope_network_.has_value(); }
    std::optional<dualmesh::Network> sender_scope_network()const noexcept{return scope_network_;}
    std::string_view sender_scope_peer()const noexcept{return scope_sender_.view();}
    dualmesh::IngressOrigin sender_scope_origin() const noexcept{return scope_origin_;}
    bool enter_sender_scope() noexcept {
        dualmesh::IncomingMessage msg{};
        if(sender_scope() || !read(msg))return false;
        scope_network_=msg.network; scope_sender_=msg.sender; scope_origin_=msg.origin;
        saved_query_=inbox_query_; saved_selection_=inbox_selection_;
        inbox_query_={};change_navigation(); return true;
    }
    bool leave_sender_scope() noexcept {
        if(screen_!=Screen::inbox || !sender_scope())return false;
        scope_network_.reset(); scope_sender_={};
        inbox_query_=saved_query_; inbox_selection_=saved_selection_;
        saved_query_={}; saved_selection_=0;change_navigation(); return true;
    }
    std::string_view history_query()const noexcept{return history_query_.view();}
    const HistoryEntry* read_history()const noexcept {
        if(screen_!=Screen::history||!workspace_||!workspace_->matches_revision(history_selection_revision_))return nullptr;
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
            if(i==history_selection_&&workspace_->matches_revision(history_selection_revision_))selected=count;
            indices[count++]=i;
        }
        if(!count){history_selection_=history_capacity;return false;}
        history_selection_=indices[selected>=count?(forward?0:count-1):(forward?(selected+1)%count:(selected+count-1)%count)];history_selection_revision_=workspace_->revision();return true;
    }
    bool history_scope()const noexcept{return history_scope_network_.has_value();}
    std::optional<dualmesh::Network> history_scope_network()const noexcept{return history_scope_network_;}
    std::string_view history_scope_peer()const noexcept{return history_scope_peer_.view();}
    dualmesh::IngressOrigin history_scope_origin() const noexcept{return history_scope_origin_;}
    bool enter_history_scope()noexcept{
        const auto* e=read_history();if(!e||history_scope())return false;
        history_scope_network_=e->network;history_scope_peer_=e->peer;history_scope_origin_=history_origin(e->kind);history_saved_query_=history_query_;history_query_={};return true;
    }
    bool leave_history_scope()noexcept{
        if(screen_!=Screen::history||!history_scope())return false;
        history_scope_network_.reset();history_scope_peer_={};history_query_=history_saved_query_;history_saved_query_={};select_first_history();return true;
    }
    bool reply_history()noexcept{
        const auto* e=read_history();
        if(!e||e->kind!=HistoryKind::received||!e->peer.valid_nonempty()||!dualmesh::replyable_origin(history_origin(e->kind),e->peer.view())||!printable(e->peer.view()))return false;
        // New empty draft to the recorded network/address, not a replay.
        return compose(e->network)&&set_destination(e->peer.view())&&focus(Field::body);
    }
    bool reply_inbox() noexcept {
        dualmesh::IncomingMessage msg{};
        if(!read(msg) || !dualmesh::replyable_origin(msg.origin,msg.sender.view()) || !printable(msg.sender.view())) return false;
        return compose(msg.network)&&set_destination(msg.sender.view())&&focus(Field::body);
    }
    void invalidate_clock() noexcept { power_.invalidate_clock(); }
    bool observe_time(pager_monitor::Millis now) noexcept { return power_.observe_time(now); }
    pager_monitor::Poll poll(pager_monitor::Millis now) noexcept { return power_.poll(now); }
    template<class Sample>
    pager_monitor::Poll poll_checked(pager_monitor::Millis now,Sample&& sample) noexcept { return power_.poll_checked(now,sample); }
    pager_monitor::View battery(pager_monitor::Millis now) noexcept { return power_.view(now); }
private:
    void change_navigation()noexcept{if(navigation_revision_!=UINT64_MAX)++navigation_revision_;}
    void set_screen(Screen value)noexcept{screen_=value;change_navigation();}
    std::uint64_t navigation_revision_{};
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
        inbox_query_={}; inbox_selection_=0; inbox_unread_only_=false; scope_network_.reset(); scope_sender_={}; saved_query_={}; saved_selection_=0;
    }
    bool history_matches(const HistoryEntry& e)const noexcept {
        if(history_scope_network_&&(e.network!=*history_scope_network_||e.peer.view()!=history_scope_peer_.view()||history_origin(e.kind)!=history_scope_origin_))return false;
        const auto q=history_query();
        return contains(e.peer.view(),q)||contains(e.body.view(),q)||contains(e.network==dualmesh::Network::meshcore?"MeshCore":"Meshtastic",q);
    }
    void select_first_history()noexcept {
        history_selection_=history_capacity;
        if(workspace_)history_selection_revision_=workspace_->revision();
        if(workspace_)for(std::size_t i=0;i<workspace_->history_size();++i)if(history_matches(*workspace_->history(i))){history_selection_=i;break;}
    }
    bool matches(const dualmesh::IncomingMessage& msg) const noexcept {
        if(inbox_unread_only_&&!msg.unread)return false;
        if(scope_network_ && (msg.network!=*scope_network_||msg.sender.view()!=scope_sender_.view()||msg.origin!=scope_origin_))return false;
        const auto query=inbox_query();
        return contains(msg.sender.view(),query)||contains(msg.text.view(),query)||
            contains(msg.network==dualmesh::Network::meshcore?"MeshCore":"Meshtastic",query);
    }
    void select_match_at(std::size_t position) noexcept {
        inbox_selection_=0;std::size_t n=0;dualmesh::IncomingMessage msg{};
        for(std::size_t i=0;inbox_.at(i,msg);++i)if(matches(msg)){
            inbox_selection_=msg.local_id;
            if(++n>=position)break;
        }
    }
    void select_first_match() noexcept {select_match_at(1);}
    template<std::size_t N> static bool append(dualmesh::FixedText<N>& field, char c) noexcept {
        if (field.length >= N) return false;
        field.bytes[field.length++] = c; return true;
    }
    template<std::size_t N> static bool erase_last(dualmesh::FixedText<N>& field) noexcept {
        if (!field.length || field.length>N) return false;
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
    ArchiveBrowser* archive_{};
    Screen screen_{Screen::home};
    dualmesh::FixedText<32> inbox_query_{};
    std::uint32_t inbox_selection_{},outbox_selection_{};
    bool inbox_unread_only_{};
    bool outbox_review_{};
    std::optional<dualmesh::Network> scope_network_;
    dualmesh::IngressOrigin scope_origin_{};
    dualmesh::FixedText<dualmesh::max_address> scope_sender_{};
    dualmesh::FixedText<32> saved_query_{}, history_query_{};
    std::uint32_t saved_selection_{};
    std::size_t history_selection_{history_capacity};
    std::uint64_t history_selection_revision_{};
    std::optional<dualmesh::Network> history_scope_network_{};
    dualmesh::IngressOrigin history_scope_origin_{};
    dualmesh::FixedText<dualmesh::max_address> history_scope_peer_{};
    dualmesh::FixedText<32> history_saved_query_{};
    std::uint64_t draft_replace_revision_{};
    Screen draft_replace_return_{Screen::compose};
    RemoveKind remove_kind_{RemoveKind::contact};
    Contact remove_contact_{};
    Screen remove_return_{Screen::workspace};
    std::uint64_t remove_revision_{};
    std::size_t remove_count_{};
    Contact contact_edit_{};
    std::optional<Contact> contact_original_;
    ContactField contact_field_{ContactField::network};
    ContactEditError contact_error_{ContactEditError::none};
    Field field_{Field::destination};
    std::optional<dualmesh::Network> draft_network_;
    bool draft_paused_{};
    dualmesh::FixedText<dualmesh::max_address> destination_;
    dualmesh::FixedText<dualmesh::max_text> text_;
};
} // namespace meshable::pager_app
