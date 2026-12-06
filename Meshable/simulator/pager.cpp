// Terminal renderer of the actual flagship Shell. All I/O and adapters synthetic.
#include "app/shell.hpp"
#include "app/runtime.hpp"
#include "app/frame.hpp"
#include "app/alert_queue.hpp"
#include <iostream>
#include <string>
#include <sstream>
#include <limits>
#include <filesystem>
#if defined(__linux__)
#include "mounted_state.hpp"
#else
#include "sd_directory.hpp"
#endif
#include "storage/sd_initialize.hpp"
#ifdef MESHABLE_HOST_PKI_FIXTURE
#include "mt_pki_fixture.hpp"
#include "pki_replay_file.hpp"
#include "fixture_vault_file.hpp"
#include "mc_group_fixture.hpp"
#include "fixture_scheduler.hpp"
#endif
using namespace dualmesh;
using namespace meshable;
using namespace pager_app;
const char* name(Network n) { return n==Network::meshcore?"MeshCore":"Meshtastic"; }
std::optional<Network> parse_network(std::string_view s) {
    if (s=="mt") return Network::meshtastic;
    if (s=="mc") return Network::meshcore;
    return {};
}
// Render untrusted incoming bytes visibly, without terminal control sequences.
void print_safe(std::string_view s) {
    for (unsigned char c:s) std::cout << (c>=32 && c<=126?static_cast<char>(c):'?');
}
class SimAdapter final : public IProtocol {
public:
    // Explicit synthetic admission: this adapter cannot emit RF.
    std::uint32_t tx_epoch() const noexcept override { return 1; }
    Error admit_tx(const Message&) noexcept override { return Error::none; }

    Network n_; bool active_{};
public:
    bool fail_stop{};
    Error next_submit{Error::none};
    explicit SimAdapter(Network n):n_(n){}
    Network network() const noexcept override { return n_; }
    bool start() noexcept override { return active_=true; }
    bool stop() noexcept override { pending_rx_.reset();if(fail_stop)return false;active_=false;return true; }
    std::optional<DecodedMessage> pending_rx_;
    ServiceState service(DecodedMessage& out) noexcept override {
        if(!active_||!pending_rx_)return ServiceState::idle;
        out=*pending_rx_;pending_rx_.reset();return ServiceState::received;
    } // synthetic adapter
    Error submit(const Message& m) noexcept override {
        if(!active_)return Error::offline;
        if(next_submit!=Error::none){const auto e=next_submit;next_submit=Error::none;return e;}
        std::cout << "SIMULATED adapter accepted " << name(n_) << " #" << m.id << '\n'; return Error::none;
    }
};
class SimPower final : public pager_power::RegisterIo, public pager_gauge::WordReader {
public:
    bool gauge_fail{}, charger_fail{};
    bool read(std::uint8_t reg,std::uint8_t& value) noexcept override {
        if(charger_fail)return false;
        value=reg==0x14?2:reg==4?10:0; return true;
    }
    bool write(std::uint8_t,std::uint8_t) noexcept override {return false;}
    bool read(std::uint8_t reg,std::uint8_t& lo,std::uint8_t& hi) noexcept override {
        if(gauge_fail)return false;
        unsigned value=0;
        switch(reg) {
            case 0x0a:value=8;break; case 0x3a:value=32;break; case 8:value=3900;break;
            case 0x0c:value=65436;break; case 6:value=2981;break; case 0x10:value=750;break;
            case 0x12:value=1500;break;case 0x2c:value=50;break;case 0x16:value=420;break;
            case 0x18:value=65535;break;
        }
        lo=value&255;hi=value>>8;return true;
    }
};
const char* screen_name(Screen s) {
    switch(s){case Screen::home:return "HOME";case Screen::networks:return "NETWORKS";
    case Screen::compose:return "COMPOSE";case Screen::review:return "REVIEW (queue only)";
    case Screen::inbox:return "INBOX";case Screen::power:return "POWER";case Screen::diagnostics:return "DIAGNOSTICS";case Screen::settings:return "SETTINGS";case Screen::workspace:return "WORKSPACE";case Screen::history:return "HISTORY";case Screen::contacts:return "CONTACTS";case Screen::contact_edit:return "CONTACT EDIT";case Screen::sd_initialize:return "SD INITIALIZATION REVIEW";case Screen::outbox:return "OUTBOX";case Screen::countdown:return "COUNTDOWN";case Screen::workspace_remove:return "LOCAL REMOVE REVIEW";case Screen::draft_replace:return "SAVED DRAFT REPLACEMENT REVIEW";}
    return "UNKNOWN";
}
void render(Shell& ui,pager_monitor::Millis now) {
    auto s=ui.status();auto p=ui.battery(now);
    std::cout << "\nmeshable. [SIMULATION] " << screen_name(s.screen) << " | "
              << (s.release_pending?"RADIO RELEASE PENDING":s.active?name(*s.active):"OFFLINE") << " | Battery ";
    if(p.battery)std::cout << unsigned(p.battery->percent) << "% (synthetic)";else std::cout << "unknown";
    std::cout << "\nQueued MT:" << s.meshtastic_pending << " MC:" << s.meshcore_pending << " | Inbox pending:" << s.inbox_pending << '\n';
    if(ui.draft_network()) {
        std::cout << "Draft " << name(*ui.draft_network()) << " to ";print_safe(ui.destination());
        std::cout << "\n";print_safe(ui.text());std::cout << '\n';
    }
    if(s.screen==Screen::inbox){IncomingMessage m{};std::cout<<"Matches "<<ui.inbox_position()<<"/"<<ui.inbox_matches()<<" | Filter: ";print_safe(ui.inbox_query());std::cout<<'\n';if(ui.read(m)){
        std::cout << name(m.network) << " from ";print_safe(m.sender.view());std::cout << ": ";print_safe(m.text.view());std::cout << '\n';
    }else std::cout << (s.inbox_pending?"No selected match\n":"Inbox empty\n");}
    if(s.screen==Screen::power||s.screen==Screen::diagnostics){
        if(p.battery)std::cout << "Synthetic gauge: " << p.battery->millivolts << " mV, " << p.battery->milliamps << " mA, " << p.battery->remaining_mah << '/' << p.battery->full_mah << " mAh\n";
        else std::cout << "Gauge unavailable or expired\n";
        std::cout << "Charger observation: " << (p.charger_state==pager_monitor::State::fresh?"candidate inhibited configuration (synthetic)":"unavailable/mismatch") << '\n';
    }
}
class SimTone final : public TonePort {
public:
    bool fail{};
    bool start(Network n) noexcept override {
        std::cout << "SIMULATED tone start " << name(n) << (fail?" rejected":" accepted") << '\n';return !fail;
    }
    bool start_timer() noexcept override {std::cout << "SIMULATED timer tone " << (fail?"rejected":"accepted") << '\n';return !fail;}
    ToneState poll() noexcept override {return ToneState::finished;}
    bool cancel() noexcept override {return true;}
};
void help(){std::cout << "Commands: home, timer, control-center, networks, mt, mc, offline, compose mt|mc, to ADDRESS, text MESSAGE, focus to|text, type CHAR, backspace, review, edit, confirm, discard, inbox, dismiss, receive mt|mc SENDER TEXT, pki-fixture HEX (Linux public test identity only), mc-group-fixture HEX, mc-group-schedule DELAY_MS TIMESTAMP NAME: TEXT, mc-group-status, mc-group-cancel (public local loopback only), pki-provider, vault-status, vault-init INITIALIZE PUBLIC VAULT, vault-open PUBLIC FIXTURE, vault-edit mt|mc NUMBER, vault-save, vault-lock [DISCARD PUBLIC EDITS], pki-ledger-status, pki-ledger-init INITIALIZE PUBLIC FIXTURE, power, diagnostics, poll, advance MS, pump, gauge-fail, charger-fail, outbox, stop-fail mt|mc, tx-busy mt|mc, tx-uncertain mt|mc, saver, screen-off, wake, tick, frame, alert-fail, settings, next, select, back, save, reload, archive-on, archive-off, history, contact mt|mc PEER LABEL, contacts, draft-save, draft-open, draft-clear, workspace, history-view, contacts-view, draft-save-key, workspace-save, workspace-status, history-clear, sd-demo unsupported|unformatted|error|corrupt|ready|absent, sd-review, sd-cancel, sd-confirm ERASE SD, quit\n";}
int main(int argc,char** argv){
    if(argc!=1&&(argc!=3||std::string_view(argv[1])!="--state-dir"||!std::filesystem::is_directory(argv[2]))){std::cerr<<"Use --state-dir EXISTING_PRIVATE_DIRECTORY\n";return 2;}
#if defined(__linux__)
    std::optional<meshable::simulator::MountedDirectory> owner;
    std::optional<pager_storage::SessionAccess> session;
    std::optional<pager_storage::VfsSdSlots> slots;
    std::optional<pager_storage::VfsWorkspaceSlots> workspace_slots;
    if(argc==3){
        owner.emplace(argv[2]);
        if(!owner->ready()){std::cerr<<"State directory ownership unavailable; no fallback\n";return 2;}
        session.emplace(*owner,owner->identity());
        slots.emplace(*session,owner->identity().generation,owner->path());
        workspace_slots.emplace(*session,owner->identity().generation,owner->path());
    }
#else
    std::optional<meshable::simulator::DirectorySlots> slots;
    std::optional<meshable::simulator::DirectoryWorkspaceSlots> workspace_slots;
    if(argc==3){slots.emplace(argv[2]);workspace_slots.emplace(argv[2]);}
#endif
    std::optional<pager_storage::SdSettings> storage;
    if(slots)storage.emplace(*slots);
    Workspace workspace;
    std::optional<pager_storage::SdWorkspace> workspace_disk;
    StorageRead workspace_status=StorageRead::missing;bool workspace_save_failed=false;
    if(workspace_slots){workspace_disk.emplace(*workspace_slots);workspace_status=workspace_disk->load(workspace);}
    SimAdapter mt(Network::meshtastic),mc(Network::meshcore);MessagingService messages(mt,mc);Inbox inbox;SimPower ports;
    pager_monitor::Monitor monitor(ports,ports);Shell ui(messages,inbox,monitor,&workspace);Controller controls(ui);SimTone tone;AlertQueue alert(tone);Runtime runtime(ui,controls,messages,inbox,alert);pager_monitor::Millis now=0;
    if(storage)controls.settings().load(*storage);
    controls.workspace_loaded(workspace_disk?workspace_status:StorageRead::unavailable);
    auto tap=[&](Action action){auto r=controls.key(1,true,action);controls.key(1,false,action);return r;};
    std::cout << "Meshable Pager application simulator; no device access or RF.\n";help();
    auto sample_power=[&]{auto result=ui.poll(now);for(unsigned i=1;i<15&&result==pager_monitor::Poll::sampling;++i)result=ui.poll(now);return result;};
    sample_power();render(ui,now);
    pager_storage::InitializeOffer initialize; pager_storage::MediaObservation media{}; std::uint64_t lease=0;
#ifdef MESHABLE_HOST_PKI_FIXTURE
    std::optional<meshable::simulator::pki::ReplayFile> replay_file;
    if(owner)replay_file.emplace(*owner,*session);
    meshable::simulator::pki::Receiver pki_receiver(replay_file?&*replay_file:nullptr);
    std::optional<meshable::simulator::vault::File> fixture_vault;
    if(owner)fixture_vault.emplace(*owner,*session);
    meshable::simulator::mc_group::Receiver mc_group_receiver;
    meshable::simulator::FixtureScheduler mc_scheduler(meshable::simulator::group_rule());
    const bool mc_scheduler_ready=mc_scheduler.configure(meshable::simulator::group_profile(),0);
    auto stage_mc_group=[&](const wire::Frame& frame){
        meshable::simulator::mc_group::Result result{};
        const auto status=mc_group_receiver.accept(frame,result);
        std::cout<<"MC group fixture: "<<meshable::simulator::mc_group::status_name(status)<<'\n';
        if(status!=meshable::simulator::mc_group::Status::accepted)return false;
        mc.pending_rx_=result.message;return true;
    };

#endif
    auto poll_state=[&]{
#if defined(__linux__)
        if(owner&&!owner->poll()){
#ifdef MESHABLE_HOST_PKI_FIXTURE
            pki_receiver.inhibit();mt.pending_rx_.reset();mc.pending_rx_.reset();mc_scheduler.cancel();
            if(fixture_vault){if(fixture_vault->dirty())std::cout<<"Public vault edits discarded on storage loss\n";fixture_vault->block();}
#endif
            workspace_status=StorageRead::unavailable;
            controls.settings().storage_unavailable();
            media={pager_storage::MediaKind::io_error,owner->identity().generation};
            initialize.observe(media);controls.observe_media(media);
            std::cout<<"State directory inhibited; restart after inspection; no automatic recovery\n";
        }
#endif
    };
    std::string line;
    while(std::getline(std::cin,line)){
        if(line.size()>512 && !(line.size()<=527&&(line.rfind("pki-fixture ",0)==0||line.rfind("mc-group-fixture ",0)==0))){std::cout << "Rejected: command too long\n";continue;}
        std::istringstream input(line);std::string cmd,arg;input>>cmd;bool ok=false;
        if(cmd=="quit")break;
        if(cmd=="help"){help();continue;}
        poll_state();
        // UI commands cannot bypass the wake guard. Synthetic background inputs
        // and service calls remain available while display is off.
        if(!controls.awake() && cmd!="wake" && cmd!="receive" && cmd!="pki-fixture" && cmd!="mc-group-fixture" && cmd!="tick" && cmd!="poll" && cmd!="advance" && cmd!="pump" && cmd!="frame" && cmd!="gauge-fail" && cmd!="charger-fail" && cmd!="alert-fail" && cmd!="stop-fail" && cmd!="tx-busy" && cmd!="tx-uncertain"){
            std::cout << "Screen off: wake first\n";continue;
        }
        if(controls.overlay()!=Overlay::none && cmd!="select" && cmd!="confirm" && cmd!="next" && cmd!="back" && cmd!="control-center" && cmd!="saver" && cmd!="screen-off" && cmd!="wake" && cmd!="frame" && cmd!="tick" && cmd!="receive" && cmd!="pki-fixture" && cmd!="mc-group-fixture" && cmd!="advance" && cmd!="pump" && cmd!="poll" && cmd!="stop-fail" && cmd!="tx-busy" && cmd!="tx-uncertain" && cmd!="alert-fail" && cmd!="gauge-fail" && cmd!="charger-fail"){
            std::cout<<"Close overlay before direct diagnostic command\n";continue;
        }
#ifdef MESHABLE_HOST_PKI_FIXTURE
        const auto prior_lifecycle=messages.lifecycle_revision();
#endif
        if(cmd=="confirm"&&controls.overlay()!=Overlay::none)ok=tap(Action::confirm)==ActionResult::accepted;
        else if(cmd=="sd-demo"){
            input>>arg;using K=pager_storage::MediaKind;
            auto kind=arg=="unsupported"?K::unsupported:arg=="unformatted"?K::unformatted:arg=="error"?K::io_error:arg=="corrupt"?K::corrupt_state:arg=="ready"?K::supported:K::absent;
            media={kind,++lease};initialize.observe(media);controls.observe_media(media);ok=true;
            std::cout<<(initialize.offered()?"SIMULATED SD: Initialize card? (erases data)":"SIMULATED SD: No initialization offered")<<'\n';
        }
        else if(cmd=="sd-review"){ok=initialize.review();if(ok)std::cout<<"Back up first. Initialization erases ALL card data. Type sd-confirm ERASE SD or sd-cancel. No physical formatter enabled.\n";}
        else if(cmd=="sd-cancel"){initialize.cancel();ok=true;}
        else if(cmd=="sd-confirm"){std::getline(input>>std::ws,arg);ok=initialize.confirm(arg,media,controls.awake(),!messages.active_network()&&!messages.release_pending()).has_value();if(ok)std::cout<<"SIMULATED initialization request accepted; no card or files changed\n";}
        else if(cmd=="home")ok=ui.open(Screen::home);
        else if(cmd=="timer")ok=ui.open(Screen::countdown);
        else if(cmd=="networks")ok=ui.open(Screen::networks);
        else if(cmd=="mt"||cmd=="mc")ok=ui.select(*parse_network(cmd))==Error::none;
        else if(cmd=="offline")ok=ui.offline()==Error::none;
        else if(cmd=="compose"){input>>arg;auto n=parse_network(arg);ok=n&&ui.compose(*n);}
        else if(cmd=="to"||cmd=="text"){std::getline(input>>std::ws,arg);ok=cmd=="to"?ui.set_destination(arg):ui.set_text(arg);}
        else if(cmd=="focus"){input>>arg;ok=(arg=="to"||arg=="text")&&ui.focus(arg=="to"?Field::destination:Field::body);}
        else if(cmd=="type"){
            std::getline(input>>std::ws,arg);if(ui.status().screen==Screen::sd_initialize){ok=true;for(char c:arg){auto r=controls.key(1,true,Action::character,c);controls.key(1,false,Action::character,c);if(r!=ActionResult::accepted)ok=false;}}
            else ok=arg.size()==1&&ui.type(arg[0]);}
        else if(cmd=="backspace")ok=ui.backspace();
        else if(cmd=="review")ok=ui.review();
        else if(cmd=="edit")ok=ui.edit();
        else if(cmd=="confirm"&&(ui.status().screen==Screen::sd_initialize||ui.status().screen==Screen::inbox||ui.status().screen==Screen::contacts||ui.status().screen==Screen::contact_edit||ui.status().screen==Screen::outbox||ui.status().screen==Screen::countdown||ui.status().screen==Screen::history||ui.status().screen==Screen::workspace_remove||ui.status().screen==Screen::draft_replace))ok=tap(Action::confirm)==ActionResult::accepted;
        else if(cmd=="confirm"){auto r=ui.confirm();ok=r.error==Error::none;if(ok)std::cout << "Queued #" << r.id << " (not delivered)\n";}
        else if(cmd=="discard")ok=tap(Action::discard)==ActionResult::accepted;
        else if(cmd=="inbox")ok=ui.open(Screen::inbox);
        else if(cmd=="outbox")ok=ui.open(Screen::outbox);
        else if(cmd=="dismiss")ok=tap(Action::dismiss)==ActionResult::accepted;
        else if(cmd=="receive"){std::string peer,body;input>>arg>>peer;std::getline(input>>std::ws,body);auto n=parse_network(arg);if(n&&peer.rfind("PKI-test:",0)!=0&&peer.rfind("public-mc-fixture",0)!=0){auto r=runtime.receive(*n,peer,body);ok=r.error==Error::none;if(ok||r.error==Error::full||r.error==Error::exhausted)std::cout << "SIMULATED alert request " << name(*n) << (r.alert_suppressed?" suppressed":r.alert_accepted?" accepted":" rejected") << '\n';}}
#ifdef MESHABLE_HOST_PKI_FIXTURE
        else if(cmd=="vault-status"||cmd=="vault-init"||cmd=="vault-open"||cmd=="vault-edit"||cmd=="vault-save"||cmd=="vault-lock"){
            using namespace meshable::simulator::vault;
            const auto screen=ui.status().screen;
            const bool offline=!messages.active_network()&&!messages.release_pending()&&screen!=Screen::sd_initialize&&screen!=Screen::workspace_remove&&screen!=Screen::draft_replace&&screen!=Screen::review;
            if(!fixture_vault)std::cout<<"Public vault unavailable: mounted state directory required\n";
            else if(cmd=="vault-status"){
                std::cout<<"Public vault: "<<(fixture_vault->blocked()?"blocked":fixture_vault->unlocked()?"unlocked":"locked");
                if(fixture_vault->unlocked()){const auto p=fixture_vault->profile();std::cout<<" | generation "<<fixture_vault->generation()<<" | MT fixture "<<p.mt<<" | MC fixture "<<p.mc<<(fixture_vault->dirty()?" | unsaved":" | saved");}
                std::cout<<" | production disabled\n";ok=true;
            }else if(!offline)std::cout<<"Public vault maintenance requires awake offline non-review state\n";
            else if(cmd=="vault-init"||cmd=="vault-open"||cmd=="vault-lock"){
                std::getline(input>>std::ws,arg);
                if(cmd=="vault-init")ok=arg=="INITIALIZE PUBLIC VAULT"&&fixture_vault->initialize();
                else if(cmd=="vault-open")ok=fixture_vault->unlock(arg);
                else if((arg.empty()&&!fixture_vault->dirty())||arg=="DISCARD PUBLIC EDITS"){fixture_vault->lock();ok=true;}
            }else if(cmd=="vault-edit"){
                std::string number,extra;input>>arg>>number;const auto network=parse_network(arg);
                if(network&&!number.empty()&&number.size()<=4&&number.find_first_not_of("0123456789")==std::string::npos&&!(input>>extra)){
                    unsigned n=0;for(char c:number)n=n*10+static_cast<unsigned>(c-'0');auto profile=fixture_vault->profile();
                    if(*network==Network::meshtastic)profile.mt=n;else profile.mc=n;ok=fixture_vault->edit(profile);
                }
            }else {std::string extra;if(!(input>>extra)){ok=fixture_vault->save();if(!ok&&fixture_vault->blocked())std::cout<<"Public vault save rejected; locked and blocked, inspect offline\n";}}
        }
        else if(cmd=="pki-provider"){
            using namespace meshable::simulator::pki;
            std::cout<<"PKI provider headers: "<<provider_headers()<<" | loaded: "<<provider_runtime()<<" | "<<(provider_versions_match()?"version numbers match":"version mismatch")<<" | public fixtures only; production disabled\n";ok=true;
        }
        else if(cmd=="pki-ledger-status"){
            std::cout<<"PKI fixture ledger: "<<pki_receiver.storage_status()<<" | accepted "<<pki_receiver.accepted()<<"/64\n";ok=true;
        }
        else if(cmd=="pki-ledger-init"){
            std::getline(input>>std::ws,arg);
            if(arg=="INITIALIZE PUBLIC FIXTURE"&&!messages.active_network()&&!messages.release_pending())ok=pki_receiver.initialize();
            std::cout<<"PKI fixture ledger: "<<pki_receiver.storage_status()<<"; no production trust or rollback protection\n";
        }
        else if(cmd=="mc-group-status"){
            std::cout<<"MC group fixture ledger: volatile | accepted "<<mc_group_receiver.count()<<"/64 | local schedule "<<(mc_scheduler.pending()?"pending":"empty")<<" | sender unverified; no RF\n";ok=true;
        }
        else if(cmd=="mc-group-cancel")ok=mc_scheduler.cancel();
        else if(cmd=="mc-group-fixture"){
            std::string extra;input>>arg;wire::Frame f{};
            if(messages.active_network()!=Network::meshcore||mc.pending_rx_||(input>>extra))std::cout<<"MC group fixture blocked: active MC and empty receive slot required\n";
            else if(wire::decode_hex(Network::meshcore,arg,f)!=wire::Status::ok)std::cout<<"MC group fixture rejected: invalid frame\n";
            else ok=stage_mc_group(f);
        }
        else if(cmd=="mc-group-schedule"){
            std::string delay_arg,stamp_arg,body;input>>delay_arg>>stamp_arg;std::getline(input>>std::ws,body);
            auto number=[](const std::string& str,std::uint64_t max,std::uint64_t& out){
                if(str.empty())return false;
                std::uint64_t n=0;for(char c:str){if(c<'0'||c>'9'||n>(max-static_cast<unsigned>(c-'0'))/10)return false;n=n*10+static_cast<unsigned>(c-'0');}out=n;return true;
            };
            std::uint64_t delay=0,stamp=0;wire::Frame f{};
            if(mc_scheduler_ready&&messages.active_network()==Network::meshcore&&now<=UINT64_MAX/1000&&number(delay_arg,60000,delay)&&number(stamp_arg,UINT32_MAX,stamp)&&
               meshable::simulator::mc_group::encode(static_cast<std::uint32_t>(stamp),body,f)==meshable::simulator::mc_group::Status::accepted){
                ok=mc_scheduler.schedule(f,EmissionIntent::user,messages.lifecycle_revision(),now*1000,delay*1000,5000000);
            }
            if(ok)std::cout<<"Public MC local loopback scheduled; no RF or delivery promise\n";
        }
        else if(cmd=="pki-fixture"){
            using namespace meshable::simulator::pki;
            std::string extra;input>>arg;
            wire::Frame frame{};Result result{};
            if(messages.active_network()!=Network::meshtastic||mt.pending_rx_||(input>>extra))std::cout<<"PKI fixture blocked: active MT and empty fixture slot required\n";
            else if(wire::decode_hex(Network::meshtastic,arg,frame)!=wire::Status::ok)std::cout<<"PKI fixture rejected: invalid frame\n";
            else {
                const auto status=pki_receiver.accept(frame,result);
                std::cout<<"PKI fixture: "<<status_name(status)<<'\n';
                if(status==meshable::simulator::pki::Status::text){mt.pending_rx_=result.text;ok=true;}
                else if(status==meshable::simulator::pki::Status::routing){std::cout<<"Request "<<result.routing.request_id<<" | reason "<<unsigned(result.routing.reason)<<" | no delivery update\n";ok=true;}
            }
        }
#endif
        else if(cmd=="control-center")ok=tap(Action::control_center)==ActionResult::accepted;
        else if(cmd=="saver")ok=tap(Action::toggle_saver)==ActionResult::accepted;
        else if(cmd=="screen-off"){initialize.cancel();ok=tap(Action::screen_off)==ActionResult::accepted;}
        else if(cmd=="wake"){tap(Action::select);ok=controls.awake();}
        else if(cmd=="tick"){
#ifdef MESHABLE_HOST_PKI_FIXTURE
            using S=meshable::simulator::FixtureScheduler;
            S::Attempt attempt{};
            if(now>UINT64_MAX/1000){mc_scheduler.cancel();}
            else {const auto state=mc_scheduler.service(messages.active_network(),messages.lifecycle_revision(),now*1000,!mc.pending_rx_,attempt);
                if(state==S::State::admitted){std::cout<<"Public MC local loopback admitted #"<<attempt.id<<" | "<<attempt.frame.length<<" bytes; no RF\n";(void)stage_mc_group(attempt.frame);}
                else if(state==S::State::stale||state==S::State::expired||state==S::State::rejected)std::cout<<"Public MC local loopback canceled or rejected\n";
            }
#endif
            auto t=runtime.tick(now);ok=true;if(t.transmit!=PumpState::idle)std::cout << "Runtime TX #" << t.outcome.id << ": " << frame_delivery(t.outcome.delivery) << "\n";}
        else if(cmd=="alert-fail"){tone.fail=!tone.fail;ok=true;}
        else if(cmd=="frame"){auto f=make_frame(ui,controls,now,runtime.alert_failures(),alert.failures(),runtime.suppressed_alerts());if(f.blank)std::cout << "[SCREEN OFF]\n";else for(auto& row:f.lines)std::cout << row.data() << '\n';ok=true;}
        else if(cmd=="settings")ok=ui.open(Screen::settings);
        else if(cmd=="workspace")ok=ui.open(Screen::workspace);
        else if(cmd=="history-view")ok=ui.open(Screen::history);
        else if(cmd=="contacts-view")ok=ui.open(Screen::contacts);
        else if(cmd=="draft-save-key")ok=tap(Action::save_draft)==ActionResult::accepted;
        else if(cmd=="next")ok=controls.rotate(true)==ActionResult::accepted;
        else if(cmd=="select")ok=tap(Action::select)==ActionResult::accepted;
        else if(cmd=="back")ok=tap(Action::back)==ActionResult::accepted;
        else if(cmd=="save"){controls.settings().request_save();ok=storage&&controls.settings().service_save(*storage);}
        else if(cmd=="reload"){controls.settings().request_load();ok=storage&&controls.settings().service_load(*storage);}
        else if(cmd=="archive-on"||cmd=="archive-off"){workspace.set_recording(cmd=="archive-on");ok=true;}
        else if(cmd=="history"){
            for(std::size_t i=0;i<workspace.history_size();++i){auto e=workspace.history(i);std::cout<<(e->kind==HistoryKind::received?"Archived RX ":"Archived queued (not delivered) ")<<name(e->network)<<" ";print_safe(e->peer.view());std::cout<<": ";print_safe(e->body.view());std::cout<<'\n';}ok=true;
        }
        else if(cmd=="history-clear"){ok=ui.open(Screen::history)&&tap(Action::dismiss)==ActionResult::accepted;}
        else if(cmd=="contact"){std::string peer,label;input>>arg>>peer;std::getline(input>>std::ws,label);auto n=parse_network(arg);ok=n&&workspace.put_contact(*n,peer,label);}
        else if(cmd=="contacts"){for(std::size_t i=0;i<workspace.contact_size();++i){auto c=workspace.contact(i);std::cout<<"Contact "<<name(c->network)<<" ";print_safe(c->peer.view());std::cout<<" ";print_safe(c->label.view());std::cout<<'\n';}ok=true;}
        else if(cmd=="draft-save")ok=tap(Action::save_draft)==ActionResult::accepted;
        else if(cmd=="draft-open")ok=ui.restore_draft(workspace);
        else if(cmd=="draft-clear"){if(ui.open(Screen::workspace)){for(unsigned i=0;i<workspace_items&&controls.focus_index()!=2;++i)controls.rotate(true);ok=tap(Action::dismiss)==ActionResult::accepted;}}
        else if(cmd=="workspace-save"){
            ok=controls.request_workspace_save();
        }
        else if(cmd=="workspace-status"){
            const char* state=workspace_status==StorageRead::ok?"loaded/saved":workspace_status==StorageRead::recovered?"recovered; writes locked":workspace_status==StorageRead::invalid?"invalid; writes locked":workspace_status==StorageRead::unavailable?"unavailable":"missing";
            std::cout<<"Workspace disk: "<<state<<(workspace_save_failed?" | Last save failed":"")<<" | Archive "<<(workspace.recording()?"ON":"OFF")<<" | History "<<workspace.history_size()<<" | Contacts "<<workspace.contact_size()<<" | Dropped "<<workspace.dropped()<<" | Saved draft "<<(workspace.draft()?"yes":"no")<<'\n';ok=true;
        }
        else if(cmd=="power")ok=ui.open(Screen::power);
        else if(cmd=="diagnostics")ok=ui.open(Screen::diagnostics);
        else if(cmd=="poll")ok=sample_power()==pager_monitor::Poll::sampled;
        else if(cmd=="advance"){std::uint64_t ms{}; if(input>>arg && arg.find_first_not_of("0123456789")==std::string::npos){std::istringstream number(arg);if(number>>ms && ms<=std::numeric_limits<std::uint64_t>::max()-now){now+=ms;ok=true;}}}
        else if(cmd=="pump"){Outcome o{};const auto state=messages.pump_step(o);ok=state!=PumpState::idle;if(ok)std::cout << "Outcome #" << o.id << ": " << frame_delivery(o.delivery) << '\n';}
        else if(cmd=="gauge-fail"){ports.gauge_fail=!ports.gauge_fail;ok=true;}
        else if(cmd=="charger-fail"){ports.charger_fail=!ports.charger_fail;ok=true;}
        else if(cmd=="stop-fail"){input>>arg;auto n=parse_network(arg);if(n){auto& a=*n==Network::meshcore?mc:mt;a.fail_stop=!a.fail_stop;ok=true;}}
        else if(cmd=="tx-busy"||cmd=="tx-uncertain"){input>>arg;auto n=parse_network(arg);if(n){auto& a=*n==Network::meshcore?mc:mt;a.next_submit=cmd=="tx-busy"?Error::busy:Error::uncertain;ok=true;}}
        if(controls.initialization_requested()){
            const auto request=controls.take_initialization(media,!messages.active_network()&&!messages.release_pending());
            std::cout<<(request?"SIMULATED native initialization request; no media changed":"Native initialization rejected")<<'\n';
        }
        if(const auto request=controls.workspace_save_request()){
            const bool saved=controls.workspace_save_current(*request)&&workspace_disk&&workspace_disk->save(workspace);
            (void)controls.workspace_saved(*request,saved);workspace_save_failed=!saved;
            if(saved)workspace_status=StorageRead::ok;
            std::cout<<(saved?"Workspace saved and read back":"Workspace not saved; RAM data retained")<<'\n';
        }
        if(storage&&controls.settings().status()==SettingsStatus::save_requested)controls.settings().service_save(*storage);
        if(storage&&controls.settings().status()==SettingsStatus::load_requested)controls.settings().service_load(*storage);
#ifdef MESHABLE_HOST_PKI_FIXTURE
        if(prior_lifecycle!=messages.lifecycle_revision()&&mc_scheduler.cancel())std::cout<<"Public MC local loopback canceled on network transition\n";
        if(fixture_vault&&fixture_vault->unlocked()&&(!controls.awake()||messages.active_network()||messages.release_pending()||controls.overlay()!=Overlay::none||ui.status().screen==Screen::sd_initialize||ui.status().screen==Screen::workspace_remove||ui.status().screen==Screen::draft_replace||ui.status().screen==Screen::review)){
            if(fixture_vault->dirty())std::cout<<"Public vault edits discarded on automatic lock\n";
            fixture_vault->lock();std::cout<<"Public vault automatically locked\n";
        }
#endif
        poll_state();
        if(!ok)std::cout << "Rejected or not due\n";
        std::cout << (controls.energy().mode==EnergyMode::saver?"ENERGY SAVER ON":"Energy Saver OFF") << " | " << (controls.awake()?"Screen on":"Screen off") << '\n';
        if(controls.awake())render(ui,now);
    }
    if(messages.shutdown()!=Error::none){std::cout << "Simulated release remains uncertain\n";return 1;}
    return 0;
}
