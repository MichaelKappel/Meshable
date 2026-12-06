#pragma once
#include "shell.hpp"
#include "input_gate.hpp"
#include "energy.hpp"
#include "countdown.hpp"
#include "preferences.hpp"
#include "../storage/sd_initialize.hpp"
namespace meshable::pager_app {
// Board key-map and display renderer remain external. This controller consumes
// debounced logical actions with stable key IDs; no guessed keyboard matrix.
enum class Action { previous, next, select, back, confirm, discard, dismiss, character, erase, toggle_saver, screen_off, save_draft };
enum class ActionResult { consumed, accepted, rejected };
inline constexpr std::size_t home_items = 10, network_items = 4, settings_items = 6, workspace_items = 6;
enum class WorkspaceStatus { unavailable, missing, loaded, recovered, invalid, requested, saved, failed };
class Controller final {
public:
    explicit Controller(Shell& shell) noexcept : shell_(shell) {}
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;
    void sleep() noexcept { if(awake())++input_revision_;cancel_initialization();shell_.abort_outbox_cancel();gate_.sleep(); }
    bool awake() const noexcept { return gate_.awake(); }
    EnergyIntent energy() const noexcept { auto intent=energy_.intent(awake(),mode());intent.keyboard_light=intent.keyboard_light&&settings_.value().keyboard_light;intent.message_sound=!settings_.value().mute&&settings_.value().volume>0;return intent; }
    DeviceSettings& settings() noexcept {return settings_;}
    const DeviceSettings& settings() const noexcept {return settings_;}
    WorkspaceStatus workspace_status()const noexcept{return workspace_status_;}
    bool contact_changes_pending()const noexcept{return contact_dirty_;}
    void workspace_loaded(StorageRead state)noexcept{
        if(state==StorageRead::ok||state==StorageRead::recovered)contact_dirty_=false;
        workspace_status_=state==StorageRead::ok?WorkspaceStatus::loaded:state==StorageRead::missing?WorkspaceStatus::missing:state==StorageRead::recovered?WorkspaceStatus::recovered:state==StorageRead::invalid?WorkspaceStatus::invalid:WorkspaceStatus::unavailable;
    }
    void request_workspace_save()noexcept{workspace_status_=WorkspaceStatus::requested;}
    bool workspace_save_requested()const noexcept{return workspace_status_==WorkspaceStatus::requested;}
    void workspace_saved(bool ok)noexcept{workspace_status_=ok?WorkspaceStatus::saved:WorkspaceStatus::failed;if(ok)contact_dirty_=false;}
    void observe_media(pager_storage::MediaObservation media)noexcept{
        if(media.lease!=media_.lease||media.kind!=media_.kind){cancel_initialization();if(media.lease!=media_.lease)workspace_status_=WorkspaceStatus::unavailable;}
        media_=media;initialize_.observe(media);
    }
    bool initialization_offered()const noexcept{return initialize_.offered();}
    bool initialization_armed()const noexcept{return initialize_.armed();}
    bool initialization_requested()const noexcept{return init_requested_;}
    std::string_view initialization_phrase()const noexcept{return {phrase_.data(),phrase_length_};}
    // Only a verified owner may consume a UI request, once, with fresh media
    // observation and exclusive maintenance readiness. No formatter is called.
    std::optional<std::uint64_t> take_initialization(pager_storage::MediaObservation current,bool exclusive_ready)noexcept{
        if(!init_requested_)return {};
        auto status=shell_.status();
        auto result=initialize_.confirm(initialization_phrase(),current,awake()&&status.screen==Screen::sd_initialize,
            exclusive_ready&&!status.active&&!status.release_pending);
        cancel_initialization();observe_media(current);return result;
    }
    const Countdown& countdown()const noexcept{return countdown_;}
    bool finish_countdown_alert(CountdownAlert result)noexcept{return countdown_.finish_alert(result);}
    bool energy_clock_fault() const noexcept { return energy_.clock_fault(); }
    void invalidate_clock() noexcept { countdown_.invalidate_clock(); energy_.invalidate_clock(); }
    // Call on every cooperative loop, independent of display and network state.
    void tick(std::uint64_t now) noexcept {
        countdown_.observe(now);
        if (energy_.idle(now, activity_,mode())) sleep();
        activity_ = false;
    }
    std::uint64_t input_revision() const noexcept {return input_revision_;}
    void input_fault() noexcept {++input_revision_;cancel_initialization();shell_.abort_outbox_cancel();gate_.invalidate();}
    bool recover_input(bool verified_all_released) noexcept {++input_revision_;return gate_.recover(verified_all_released);}
    std::size_t focus_index() const noexcept { return focus_; }
    // Encoder rotation is a discrete navigation event, not a press. When
    // asleep it is ignored; a verified wake-capable key must wake first.
    ActionResult rotate(bool forward) noexcept {
        ++input_revision_;
        if (!gate_.navigation_allowed()) return ActionResult::consumed;
        activity_ = true;
        return move(forward) ? ActionResult::accepted : ActionResult::rejected;
    }
    ActionResult key(unsigned id, bool pressed, Action action, char character = 0) noexcept {
        ++input_revision_;
        const bool was_awake = awake();
        const bool allowed = gate_.edge(id, pressed);
        if (!was_awake && awake()) activity_ = true;
        if (!allowed) return ActionResult::consumed;
        activity_ = true;
        bool ok=false;
        switch (action) {
            case Action::previous: ok=move(false); break;
            case Action::next: ok=move(true); break;
            case Action::select: ok=select(); break;
            case Action::back: ok=back(); break;
            case Action::confirm:
                if(shell_.status().screen==Screen::sd_initialize){
                    const auto status=shell_.status();
                    ok=initialize_.armed()&&initialization_phrase()=="ERASE SD"&&!status.active&&!status.release_pending;
                    init_requested_=ok;if(!ok)cancel_initialization();
                }else if(shell_.status().screen==Screen::countdown){ok=countdown_.cancel_or_acknowledge();}
                else if(shell_.status().screen==Screen::inbox){ok=shell_.enter_sender_scope();}
                else if(shell_.status().screen==Screen::outbox){ok=shell_.confirm_outbox_cancel();}
                else if(shell_.status().screen==Screen::contacts){ok=shell_.begin_contact_edit(focus_);}
                else if(shell_.status().screen==Screen::contact_edit){ok=shell_.commit_contact_edit();if(ok){focus_=0;contact_dirty_=true;}}
                else{ok=shell_.confirm().error==dualmesh::Error::none;if(ok)focus_=0;}break;
            case Action::discard:
                if(shell_.draft_network()) {shell_.discard();focus_=0;ok=true;} break;
            case Action::dismiss: {dualmesh::IncomingMessage msg{};ok=shell_.dismiss(msg);break;}
            case Action::character:
                if(shell_.status().screen==Screen::sd_initialize){if(initialize_.armed()&&!init_requested_&&phrase_length_<phrase_.size()&&character>=32&&character<=126){phrase_[phrase_length_++]=character;ok=true;}else if(phrase_length_==phrase_.size()&&!init_requested_)cancel_initialization();}
                else {ok=shell_.type(character);}
                break;
            case Action::erase:
                if(shell_.status().screen==Screen::sd_initialize){if(initialize_.armed()&&!init_requested_&&phrase_length_){--phrase_length_;ok=true;}}
                else {ok=shell_.backspace();}
                break;
            case Action::toggle_saver: toggle_energy(); ok=true; break;
            case Action::screen_off: sleep(); ok=true; break;
            case Action::save_draft: ok=shell_.save_current_draft();if(ok)request_workspace_save();break;
        }
        return ok ? ActionResult::accepted : ActionResult::rejected;
    }
private:
    void cancel_initialization()noexcept{initialize_.cancel();phrase_.fill(0);phrase_length_=0;init_requested_=false;}
    EnergyMode mode() const noexcept{return settings_.value().saver?EnergyMode::saver:EnergyMode::normal;}
    void toggle_energy()noexcept{auto value=settings_.value();value.saver=!value.saver;settings_.replace(value);}
    bool move(bool forward) noexcept {
        const auto screen=shell_.status().screen;
        if(screen==Screen::countdown) return countdown_.choose(forward);
        if(screen==Screen::inbox) return shell_.browse_inbox(forward);
        if(screen==Screen::outbox) return shell_.browse_outbox(forward);
        if(screen==Screen::history) return shell_.browse_history(forward);
        if(screen==Screen::contact_edit) return shell_.next_contact_field(forward);
        const auto count=screen==Screen::home?home_items:screen==Screen::networks?network_items:screen==Screen::settings?settings_items:screen==Screen::workspace?workspace_items:
            screen==Screen::contacts&&shell_.workspace()?shell_.workspace()->contact_size()+(shell_.workspace()->contact_size()<contact_capacity?1u:0u):0;
        if(!count)return false;
        focus_ %= count;
        focus_ = forward ? (focus_+1)%count : (focus_+count-1)%count;
        return true;
    }
    bool select() noexcept {
        using dualmesh::Network;
        switch(shell_.status().screen) {
            case Screen::home: {
                const auto choice=focus_%home_items;focus_=0;
                switch(choice){
                    case 0:return shell_.open(Screen::networks);
                    case 1:return shell_.compose(Network::meshtastic);
                    case 2:return shell_.compose(Network::meshcore);
                    case 3:return shell_.open(Screen::inbox);
                    case 4:return shell_.open(Screen::power);
                    case 5:return shell_.open(Screen::diagnostics);
                    case 6:return shell_.open(Screen::settings);
                    case 7:return shell_.open(Screen::workspace);
                    case 8:return shell_.open(Screen::countdown);
                    case 9:toggle_energy();focus_=9;return true;
                }
                return false;
            }
            case Screen::networks:
                if(focus_%network_items==3){focus_=0;return shell_.open(Screen::outbox);}
                if(focus_%network_items==2)return shell_.offline()==dualmesh::Error::none;
                return shell_.select(focus_%network_items==0?Network::meshtastic:Network::meshcore)==dualmesh::Error::none;
            case Screen::settings: {
                auto state=settings_.value();
                switch(focus_%settings_items){
                    case 0:state.brightness=state.brightness==100?25:static_cast<std::uint8_t>(state.brightness+25);break;
                    case 1:state.volume=state.volume==100?0:static_cast<std::uint8_t>(state.volume+20);break;
                    case 2:state.keyboard_light=!state.keyboard_light;break;
                    case 3:state.mute=!state.mute;break;
                    case 4:settings_.request_save();return true;
                    case 5:settings_.request_load();return true;
                }
                return settings_.replace(state);
            }
            case Screen::workspace: {
                const auto choice=focus_%workspace_items;focus_=0;
                switch(choice){
                    case 0:return shell_.open(Screen::history);
                    case 1:return shell_.open(Screen::contacts);
                    case 2:return shell_.reopen_saved_draft();
                    case 3:focus_=3;return shell_.archive_toggle();
                    case 4:focus_=4;request_workspace_save();return true;
                    case 5:cancel_initialization();return initialize_.offered()&&shell_.open(Screen::sd_initialize)&&initialize_.review();
                }return false;
            }
            case Screen::contacts: {
                if(shell_.workspace()&&focus_==shell_.workspace()->contact_size())return shell_.begin_contact_edit(focus_);
                const bool ok=shell_.compose_contact(focus_);if(ok)focus_=0;return ok;
            }
            case Screen::countdown:return countdown_.request_start();
            case Screen::contact_edit:return shell_.toggle_contact_network();
            case Screen::inbox: return shell_.reply_inbox();
            case Screen::outbox: return shell_.review_outbox_cancel();
            case Screen::compose:
                return shell_.field()==Field::destination ? shell_.focus(Field::body) : shell_.review();
            // Selection never queues a message, and never dismisses inbox data.
            default:return false;
        }
    }
    bool back() noexcept {
        if(shell_.status().screen==Screen::sd_initialize){cancel_initialization();focus_=0;return shell_.open(Screen::workspace);}
        if(shell_.status().screen==Screen::outbox){if(shell_.outbox_cancel_armed()){shell_.abort_outbox_cancel();return true;}focus_=0;return shell_.open(Screen::networks);}
        if(shell_.status().screen==Screen::review)return shell_.edit();
        if(shell_.status().screen==Screen::contact_edit){focus_=0;return shell_.cancel_contact_edit();}
        if(shell_.status().screen==Screen::compose)return false; // explicit discard only
        if(shell_.status().screen==Screen::home)return false;
        if(shell_.status().screen==Screen::inbox&&shell_.sender_scope())return shell_.leave_sender_scope();
        const auto screen=shell_.status().screen;focus_=0;return shell_.open(screen==Screen::history||screen==Screen::contacts?Screen::workspace:Screen::home);
    }
    Shell& shell_;
    InputGate gate_;
    EnergyPolicy energy_;
    Countdown countdown_;
    DeviceSettings settings_;
    bool activity_{true};
    std::uint64_t input_revision_{};
    std::size_t focus_{};
    pager_storage::InitializeOffer initialize_;
    pager_storage::MediaObservation media_{};
    std::array<char,8> phrase_{};std::size_t phrase_length_{};bool init_requested_{};
    bool contact_dirty_{};
    WorkspaceStatus workspace_status_{WorkspaceStatus::unavailable};
};
} // namespace meshable::pager_app
