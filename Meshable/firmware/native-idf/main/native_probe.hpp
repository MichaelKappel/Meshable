#pragma once
#include "app/presentation.hpp"
#include "storage/vfs_sd.hpp"
#include "storage/session_access.hpp"
#include "input/key_events.hpp"
namespace meshable::native_probe {
class Adapter final:public dualmesh::IProtocol {
public:
    // Explicit synthetic admission: this adapter cannot emit RF.
    std::uint32_t tx_epoch() const noexcept override { return 1; }
    dualmesh::Error admit_tx(const dualmesh::Message&) noexcept override { return dualmesh::Error::none; }

    dualmesh::Network n_;bool active_{};
public:
    bool incoming{}; dualmesh::Error next_submit{dualmesh::Error::none};
    explicit Adapter(dualmesh::Network n):n_(n){}
    dualmesh::Network network()const noexcept override{return n_;}
    bool start()noexcept override{active_=true;return true;}
    bool stop()noexcept override{active_=false;return true;}
    dualmesh::ServiceState service(dualmesh::DecodedMessage& d)noexcept override{
        if(!active_||!incoming)return dualmesh::ServiceState::idle;
        incoming=false;d.sender.assign("native-probe");d.text.assign("synthetic");return dualmesh::ServiceState::received;
    }
    dualmesh::Error submit(const dualmesh::Message&)noexcept override{if(!active_)return dualmesh::Error::offline;auto e=next_submit;next_submit=dualmesh::Error::none;return e;}
};
class UnattachedPower final:public pager_power::RegisterIo,public pager_gauge::WordReader {
public:
    bool read(std::uint8_t,std::uint8_t&)noexcept override{return false;}
    bool write(std::uint8_t,std::uint8_t)noexcept override{return false;}
    bool read(std::uint8_t,std::uint8_t&,std::uint8_t&)noexcept override{return false;}
};
class Alert final:public pager_app::MessageAlert {
public:
    unsigned requests{},services{};
    bool request(dualmesh::Network)noexcept override{++requests;return true;}
    void service()noexcept override{++services;}
    void set_muted(bool)noexcept override{}
};
// The complete graph is static: large workspace/inbox buffers must not consume
// the app_main stack. One-shot synthetic verification; no real peripherals.
inline bool run_once() noexcept {
    using namespace dualmesh;using namespace pager_app;
    static Adapter mt(Network::meshtastic),mc(Network::meshcore);
    static MessagingService messages(mt,mc);static Inbox inbox;static UnattachedPower power;
    static pager_monitor::Monitor monitor(power,power);static Workspace workspace;
    static Shell shell(messages,inbox,monitor,&workspace);static Controller controls(shell);
    static Alert alert;static Runtime runtime(shell,controls,messages,inbox,alert);
    workspace.set_recording(true);
    if(!shell.open(Screen::networks)||shell.select(Network::meshcore)!=Error::none)return false;
    if(controls.key(1,true,Action::toggle_saver)!=ActionResult::accepted)return false;
    controls.key(1,false,Action::toggle_saver);controls.sleep();mc.incoming=true;
    const auto queued=messages.enqueue(Network::meshcore,"peer","synthetic");
    const auto tick=runtime.tick(0);
    const auto frame=make_frame(shell,controls,0);
    const bool ok=queued.error==Error::none&&tick.protocol==ServiceState::received&&tick.receive_error==Error::none&&
        tick.processed&&tick.outcome.id==queued.id&&tick.outcome.delivery==Delivery::submitted&&frame.blank&&
        controls.energy().messaging&&controls.energy().message_sound&&alert.requests==1&&alert.services==1&&workspace.history_size()==1;
    // Exercise the same UI path in the compile-only native graph. The wake
    // key is consumed; filtering and reply open an editor, not radio work.
    controls.key(2,true,Action::select);controls.key(2,false,Action::select);
    const bool browsed=shell.open(Screen::inbox)&&shell.type('N')&&shell.inbox_matches()==1&&
        shell.enter_sender_scope()&&shell.sender_scope()&&shell.leave_sender_scope()&&shell.inbox_query()=="N"&&shell.reply_inbox()&&shell.draft_network()==Network::meshcore&&shell.destination()=="native-probe"&&messages.pending()==0;
    shell.discard();
    const bool contact=shell.open(Screen::contacts)&&shell.begin_contact_edit(0)&&shell.toggle_contact_network()&&
        shell.next_contact_field(true)&&shell.type('p')&&shell.next_contact_field(true)&&shell.type('L')&&
        controls.key(3,true,Action::confirm)==ActionResult::accepted&&workspace.contact_size()==1&&
        workspace.contact(0)->network==Network::meshcore&&controls.contact_changes_pending()&&!controls.workspace_save_requested()&&messages.pending()==0;
    controls.key(3,false,Action::confirm);
    // Saturation of presentation storage is not a gate for decoded RX alerts.
    for(std::size_t i=inbox.pending();i<inbox_capacity;++i)
        if(inbox.receive(Network::meshcore,"probe","fill")!=Error::none)return false;
    controls.sleep();mc.incoming=true;
    const auto overflow=runtime.tick(1);
    const bool independent=overflow.receive_error==Error::full&&overflow.receive_archive==ArchiveResult::retained&&
        overflow.receive_alert_accepted&&inbox.rejected()==1&&workspace.history_size()==2&&alert.requests==2&&!controls.awake();
    auto prefs=controls.settings().value();prefs.mute=true;
    if(!controls.settings().replace(prefs))return false;
    mc.incoming=true;const auto muted=runtime.tick(2);
    const bool suppressed=muted.receive_error==Error::full&&muted.receive_alert_suppressed&&!muted.receive_alert_accepted&&
        runtime.suppressed_alerts()==1&&alert.requests==2&&workspace.history_size()==3&&!controls.awake();
    const auto pending=messages.enqueue(Network::meshcore,"peer","deferred candidate");
    mc.next_submit=Error::busy;const auto deferred=runtime.tick(3);
    const bool retained=pending.error==Error::none&&deferred.transmit==PumpState::deferred&&!deferred.processed&&deferred.outcome.id==pending.id&&messages.pending()==1;
    mc.next_submit=Error::uncertain;const auto uncertain=runtime.tick(4);
    const bool no_replay=uncertain.processed&&uncertain.outcome.delivery==Delivery::uncertain&&uncertain.outcome.id==pending.id&&messages.pending()==0&&!messages.online()&&runtime.tick(5).transmit==PumpState::idle;
    const auto cancel=messages.enqueue(Network::meshtastic,"peer","cancel only");
    Message selected{};
    const bool queue_view=cancel.error==Error::none&&shell.open(Screen::outbox)&&shell.read_outbox(selected)&&selected.id==cancel.id&&
        shell.review_outbox_cancel()&&shell.confirm_outbox_cancel()&&messages.pending()==0&&!messages.online();
    return messages.shutdown()==Error::none&&ok&&browsed&&contact&&independent&&suppressed&&retained&&no_replay&&queue_view;
}
}
