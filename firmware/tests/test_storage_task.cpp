// Real Linux filesystem, deterministic rendezvous at existing VFS operations.
// The only concurrent application access is to the owned mailbox/controller.
#include "../../simulator/mounted_state.hpp"
#include "storage/storage_worker.hpp"
#include "app/runtime.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>
#include <cstdlib>
#include <iostream>
using namespace dualmesh;
using namespace meshable;
using namespace pager_app;
using namespace pager_storage;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";std::abort();}}while(false)
class Gate {
public:
    void arm(){std::lock_guard<std::mutex> lock(m_);armed_=true;entered_=released_=false;}
    void visit(){std::unique_lock<std::mutex> lock(m_);if(!armed_)return;armed_=false;entered_=true;cv_.notify_all();cv_.wait(lock,[&]{return released_;});}
    void wait(){std::unique_lock<std::mutex> lock(m_);CHECK(cv_.wait_for(lock,std::chrono::seconds(5),[&]{return entered_;}));}
    void release(){std::lock_guard<std::mutex> lock(m_);released_=true;cv_.notify_all();}
private:std::mutex m_;std::condition_variable cv_;bool armed_{},entered_{},released_{};
};
template<class Port,class Blob> class GatedSlots final:public Port{
public:
    explicit GatedSlots(Port& inner):inner_(inner){}
    bool begin()noexcept override{return inner_.begin();}
    bool end()noexcept override{return inner_.end();}
    SlotState read(unsigned slot,Blob& blob)noexcept override{read_gate.visit();return inner_.read(slot,blob);}
    bool replace(unsigned slot,const Blob& blob)noexcept override{write_gate.visit();return inner_.replace(slot,blob);}
    void commit_uncertain()noexcept override{inner_.commit_uncertain();}
    Gate read_gate,write_gate;
private:Port& inner_;
};
class Radio final:public IProtocol{
public:
    explicit Radio(Network n):n_(n){}
    Network network()const noexcept override{return n_;}
    bool start()noexcept override{return true;}bool stop()noexcept override{return true;}
    Error submit(const Message&)noexcept override{return Error::none;}
    ServiceState service(DecodedMessage& d)noexcept override{++ticks;if(!rx)return ServiceState::idle;rx=false;d.sender.assign("peer");d.text.assign("during blocked write");return ServiceState::received;}
    bool rx{};unsigned ticks{};
private:Network n_;
};
class Power final:public pager_power::RegisterIo,public pager_gauge::WordReader{
public:bool read(std::uint8_t,std::uint8_t&)noexcept override{return false;}bool write(std::uint8_t,std::uint8_t)noexcept override{return false;}bool read(std::uint8_t,std::uint8_t&,std::uint8_t&)noexcept override{return false;}
};
class Alert final:public MessageAlert{
public:bool request(Network)noexcept override{++requests;return true;}void set_muted(bool)noexcept override{}void service()noexcept override{++services;}unsigned requests{},services{};
};
int main(){
    char tmp[]="/tmp/meshable-task-XXXXXX";CHECK(::mkdtemp(tmp));const fs::path base(tmp),root=base/"state",old=base/"old";
    struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{base};CHECK(fs::create_directory(root));
    simulator::MountedDirectory owner(root);CHECK(owner.ready());SessionAccess access(owner,owner.identity());VfsSdSlots pref_slots(access,1,owner.path());VfsWorkspaceSlots work_slots(access,1,owner.path());
    GatedSlots<SlotIo,Record> ps(pref_slots);GatedSlots<WorkspaceSlots,WorkspaceRecord> ws(work_slots);SdSettings prefs(ps);SdWorkspace disk(ws);
    Radio mt(Network::meshtastic),mc(Network::meshcore);MessagingService messages(mt,mc);Inbox inbox;Power power;Alert alert;pager_monitor::Monitor monitor(power,power);Workspace w;
    Shell shell(messages,inbox,monitor,&w);Controller c(shell);Runtime runtime(shell,c,messages,inbox,alert);StorageWorker worker(&prefs,&disk,nullptr,nullptr,&access);using Phase=StorageWorker::Phase;
    CHECK(!c.settings().load(prefs)&&c.settings().status()==SettingsStatus::missing);CHECK(disk.load(w)==StorageRead::missing);c.workspace_loaded(StorageRead::missing);
    CHECK(!worker.execute(1)&&!worker.authorize(c)&&!worker.publish(c));
    // A revoked authorization cannot write even when the executor runs later.
    CHECK(c.settings().request_save()&&worker.capture(c)&&!worker.execute(1)&&worker.authorize(c)&&worker.phase()==Phase::authorized);
    const auto revoked=*worker.authorized_ticket();
    c.storage_unavailable();CHECK(worker.discard()&&!worker.execute(revoked)&&worker.phase()==Phase::idle&&!fs::exists(root/"meshable-prefs-a.bin"));
    CHECK(!c.settings().load(prefs)&&c.settings().status()==SettingsStatus::missing);CHECK(disk.load(w)==StorageRead::missing);c.workspace_loaded(StorageRead::missing);
    auto state=c.settings().value();state.volume=80;CHECK(c.settings().replace(state)&&c.settings().request_save()&&worker.capture(c)&&worker.dispatch(c)&&worker.publish(c)->verified);
    // Explicitly stall within the real workspace VFS transaction. Controller
    // service, RX and alert activity are not merely between completed operations.
    w.set_recording(true);CHECK(c.request_workspace_save()&&worker.capture(c)&&worker.authorize(c));const auto first=*worker.authorized_ticket();CHECK(first>revoked&&!worker.execute(revoked)&&!worker.execute(0)&&!worker.execute(UINT32_MAX)&&worker.phase()==Phase::authorized);ws.write_gate.arm();
    std::thread task([&]{CHECK(worker.execute(first));});ws.write_gate.wait();CHECK(worker.phase()==Phase::executing&&!worker.execute(first)&&!worker.capture(c)&&!worker.dispatch(c)&&!worker.publish(c));
    CHECK(messages.activate(Network::meshcore)==Error::none);c.sleep();mc.rx=true;CHECK(runtime.tick(1).receive_error==Error::none);
    for(unsigned i=2;i<=100;++i)runtime.tick(i);
    CHECK(!c.awake()&&alert.requests==1&&alert.services==100&&mc.ticks==100&&w.history_size()==1&&c.workspace_changes_pending());
    ws.write_gate.release();task.join();CHECK(worker.phase()==Phase::completed);auto done=worker.publish(c);CHECK(done&&done->verified&&c.workspace_changes_pending());
    Workspace saved;CHECK(disk.load(saved)==StorageRead::ok&&saved.recording()&&saved.history_size()==0);
    CHECK(c.request_workspace_save()&&worker.capture(c)&&worker.dispatch(c)&&worker.publish(c)->verified&&!c.workspace_changes_pending());
    CHECK(disk.load(saved)==StorageRead::ok&&saved.history_size()==1);
    // Stale settings load in flight: newer RAM and request survive; discarded
    // observation does not authorize the later save.
    CHECK(c.settings().request_load()&&worker.capture(c)&&worker.authorize(c));const auto second=*worker.authorized_ticket();CHECK(second>first&&!worker.execute(first));ps.read_gate.arm();
    task=std::thread([&]{CHECK(worker.execute(second));});ps.read_gate.wait();state.volume=40;CHECK(c.settings().replace(state)&&c.settings().request_save());
    ps.read_gate.release();task.join();done=worker.publish(c);CHECK(done&&!done->published&&c.settings().value().volume==40&&c.settings().changes_pending());
    CHECK(worker.capture(c)&&worker.dispatch(c)&&!worker.publish(c)->verified);CHECK(c.settings().request_load()&&worker.capture(c)&&worker.dispatch(c)&&worker.publish(c)->verified&&c.settings().value().volume==80);
    // Same-pair recheck runs on the existing executor without touching RAM.
    // A later edit while its read is blocked suppresses completion/authority.
    CHECK(c.settings().request_revalidation()&&worker.capture(c)&&worker.authorize(c));const auto verify_ticket=*worker.authorized_ticket();ps.read_gate.arm();
    task=std::thread([&]{CHECK(worker.execute(verify_ticket));});ps.read_gate.wait();state=c.settings().value();state.volume=20;CHECK(c.settings().replace(state));
    ps.read_gate.release();task.join();done=worker.publish(c);CHECK(done&&!done->published&&c.settings().changes_pending()&&c.settings().value().volume==20);
    CHECK(c.settings().request_save()&&worker.capture(c)&&worker.dispatch(c)&&!worker.publish(c)->verified);
    CHECK(c.settings().request_revalidation()&&worker.capture(c)&&worker.authorize(c));const auto recheck=*worker.authorized_ticket();
    task=std::thread([&]{CHECK(worker.execute(recheck));});task.join();done=worker.publish(c);CHECK(done&&done->verified&&done->baseline==BaselineCheck::matched&&c.settings().changes_pending()&&c.settings().value().volume==20);
    CHECK(c.settings().request_save()&&worker.capture(c)&&worker.dispatch(c)&&worker.publish(c)->verified&&!c.settings().changes_pending());
    // Competing cancellation/acquisition on actual settings A/B files. Both
    // linearizations are legal: a revoked ticket writes nothing, an acquired
    // ticket may commit its owned snapshot, but neither publishes stale RAM.
    unsigned acquired=0,revoked_races=0;
    for(unsigned i=0;i<128;++i){
        CHECK(c.settings().load(prefs));const auto before=c.settings().value();
        auto next=before;next.volume=before.volume==80?40:80;CHECK(c.settings().replace(next)&&c.settings().request_save()&&worker.capture(c)&&worker.authorize(c));
        const auto ticket=*worker.authorized_ticket();std::atomic<bool> start{false};bool executed=false;
        task=std::thread([&]{while(!start.load(std::memory_order_acquire))std::this_thread::yield();executed=worker.execute(ticket);});
        start.store(true,std::memory_order_release);c.storage_unavailable();const bool drained=worker.discard();task.join();
        if(!drained)CHECK(!worker.publish(c));
        CHECK(worker.phase()==Phase::idle&&!worker.execute(ticket)&&c.settings().changes_pending()&&!c.settings().request());
        SettingsBlob exact{};CHECK(prefs.read(exact)==StorageRead::ok);PreferencesState observed{};CHECK(decode_settings(exact,observed));
        CHECK(observed==(executed?next:before));if(executed)++acquired;else ++revoked_races;
        CHECK(disk.load(saved)==StorageRead::ok);
    }
    CHECK(acquired+revoked_races==128);
    CHECK(disk.load(saved)==StorageRead::ok);
    // Discard after acquisition is deferred. A pathname change while the write
    // is stalled must not redirect the actual VFS operation to a new directory.
    CHECK(w.put_contact(Network::meshcore,"new","label")&&c.request_workspace_save()&&worker.capture(c)&&worker.authorize(c));const auto third=*worker.authorized_ticket();CHECK(third>second&&!worker.execute(second));ws.write_gate.arm();
    task=std::thread([&]{CHECK(worker.execute(third));});ws.write_gate.wait();CHECK(!worker.retire_media(c)&&worker.retired()&&!worker.discard()&&!worker.publish(c)&&!worker.capture(c));
    fs::rename(root,old); // replaced below; no owner method called concurrently
    CHECK(fs::create_directory(root));ws.write_gate.release();task.join();CHECK(!worker.publish(c)&&worker.phase()==Phase::idle&&!owner.ready()&&fs::is_empty(root)&&c.workspace_changes_pending());
    CHECK(fs::exists(old/"meshable-workspace-a.bin")&&fs::exists(old/"meshable-workspace-b.bin"));
    CHECK(!c.request_workspace_save()&&!c.settings().request_save()&&!worker.capture(c)&&!c.workspace_save_requested()&&c.storage_retired());
    // A separate prepared graph: actual I/O completed under the old lease,
    // then path identity changes before publication. Suppress the stale ack.
    const auto late=base/"late", displaced=base/"displaced";CHECK(fs::create_directory(late));
    simulator::MountedDirectory next_owner(late);CHECK(next_owner.ready());
    SessionAccess next_access(next_owner,next_owner.identity());VfsWorkspaceSlots next_slots(next_access,1,next_owner.path());SdWorkspace next_disk(next_slots);
    StorageWorker next_worker(nullptr,&next_disk,nullptr,nullptr,&next_access);
    Controller fresh(shell);CHECK(next_disk.load(saved)==StorageRead::missing);fresh.workspace_loaded(StorageRead::missing);
    CHECK(fresh.request_workspace_save()&&next_worker.capture(fresh)&&next_worker.dispatch(fresh)&&next_worker.phase()==Phase::completed);
    CHECK(fs::exists(late/"meshable-workspace-a.bin"));fs::rename(late,displaced);CHECK(fs::create_directory(late));
    CHECK(!next_worker.publish(fresh)&&next_worker.retired()&&next_worker.phase()==Phase::idle&&!next_owner.ready()&&fresh.workspace_changes_pending()&&fresh.storage_retired());
    CHECK(fs::is_empty(late)&&fs::exists(displaced/"meshable-workspace-a.bin"));
    CHECK(!fresh.request_workspace_save()&&!fresh.settings().request_load()&&!next_worker.capture(fresh)&&!fresh.workspace_save_requested());
    // A delayed settings reload cannot replace live values after lease loss.
    const auto settings_root=base/"late-settings",settings_old=base/"old-settings";CHECK(fs::create_directory(settings_root));
    simulator::MountedDirectory prefs_owner(settings_root);CHECK(prefs_owner.ready());SessionAccess prefs_access(prefs_owner,prefs_owner.identity());
    VfsSdSlots late_slots(prefs_access,1,prefs_owner.path());SdSettings late_prefs(late_slots);SettingsBlob initial{};CHECK(late_prefs.read(initial)==StorageRead::missing);
    PreferencesState saved_pref{};saved_pref.volume=80;CHECK(late_prefs.write(encode_settings(saved_pref)));
    Controller reload(shell);StorageWorker reload_worker(&late_prefs,nullptr,nullptr,nullptr,&prefs_access);
    CHECK(reload.settings().request_load()&&reload_worker.capture(reload)&&reload_worker.dispatch(reload));
    fs::rename(settings_root,settings_old);CHECK(fs::create_directory(settings_root));
    CHECK(!reload_worker.publish(reload)&&reload_worker.retired()&&reload.settings().value().volume==60&&!reload.settings().request_load());
    CHECK(fs::is_empty(settings_root)&&fs::exists(settings_old/"meshable-prefs-a.bin"));
    CHECK(messages.shutdown()==Error::none);
    std::cout<<"128 competing cancellation/acquisition outcomes: "<<acquired<<" acquired, "<<revoked_races<<" revoked\n";
    std::cout<<"Storage task: revoked authorization, 100 live runtime ticks during real gated VFS write, stale load, deferred discard, delayed save/reload publication and replaced-directory inhibition passed\n";return EXIT_SUCCESS;
}
