#include "arduino_stub/MediaAccessStub.hpp"
#include "../boards/lilygo/tlora-pager-lr1121/storage/arduino_sd.hpp"
#include "../boards/lilygo/tlora-pager-lr1121/app/shell.hpp"
#include "../boards/lilygo/tlora-pager-lr1121/app/frame.hpp"
#include <cstdlib>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return EXIT_FAILURE;}}while(false)
using namespace meshable::pager_app;
using namespace meshable::pager_storage;
using namespace dualmesh;
class Slots final:public WorkspaceSlots{
public:
    WorkspaceRecord data[2]{};SlotState state[2]{SlotState::missing,SlotState::missing};unsigned writes{},uncertainties{};bool busy{},torn{},lose_peer{},change_peer{};
    bool begin()noexcept override{return !busy;}
    void commit_uncertain()noexcept override{++uncertainties;}
    SlotState read(unsigned i,WorkspaceRecord& out)noexcept override{if(state[i]==SlotState::ok)out=data[i];return state[i];}
    bool replace(unsigned i,const WorkspaceRecord& r)noexcept override{++writes;data[i]=r;state[i]=SlotState::ok;if(lose_peer)state[1-i]=SlotState::missing;if(change_peer){data[1-i][4]^=1;workspace_put_word(data[1-i],workspace_size-4,workspace_crc(data[1-i]));}if(torn){data[i][0]^=1;return false;}return true;}
};
class Adapter final:public IProtocol{
public:
    // Explicit synthetic admission: this adapter cannot emit RF.
    std::uint32_t tx_epoch() const noexcept override { return 1; }
    Error admit_tx(const Message&) noexcept override { return Error::none; }

    Network n_;
public:
    explicit Adapter(Network n):n_(n){} Network network()const noexcept override{return n_;}
    bool start()noexcept override{return true;}bool stop()noexcept override{return true;}
    Error submit(const Message&)noexcept override{return Error::none;}ServiceState service(DecodedMessage&)noexcept override{return ServiceState::idle;}
};
class Power final:public meshable::pager_power::RegisterIo,public meshable::pager_gauge::WordReader{
public:bool read(std::uint8_t,std::uint8_t&)noexcept override{return false;}bool write(std::uint8_t,std::uint8_t)noexcept override{return false;}bool read(std::uint8_t,std::uint8_t&,std::uint8_t&)noexcept override{return false;}
};
int main(){
    Workspace w,restored,scratch;CHECK(w.add_history(HistoryKind::received,Network::meshcore,"p","not archived")&&w.history_size()==0);
    w.set_recording(true);CHECK(w.add_history(HistoryKind::received,Network::meshcore,"p","hello"));CHECK(w.add_history(HistoryKind::queued,Network::meshtastic,"p","not delivered"));
    CHECK(w.put_contact(Network::meshcore,"p","M Core")&&w.put_contact(Network::meshtastic,"p","M T")&&w.contact_size()==2);
    CHECK(w.put_contact(Network::meshcore,"p","Renamed")&&w.contact_size()==2);CHECK(!w.put_contact(Network::meshcore,"p","bad\nlabel"));
    CHECK(w.save_draft(Network::meshcore,"p","draft"));CHECK(!w.save_draft(Network::meshcore,"p","\x1b"));
    WorkspaceRecord r{};encode_workspace(w,1,r);CHECK(decode_workspace(r,scratch)&&scratch.history_size()==2&&scratch.contact_size()==2&&scratch.draft()->body.view()=="draft");
    // Mutate each byte once (CRC); separately create valid-CRC malformed records.
    for(std::size_t i=0;i<r.size();++i){auto bad=r;bad[i]^=1;CHECK(!decode_workspace(bad,scratch));}
    for(std::size_t i:{3u,4u,5u,6u,7u,12u,16u,17u,18u,20u}){auto bad=r;bad[i]=255;workspace_put_word(bad,bad.size()-4,workspace_crc(bad));CHECK(!decode_workspace(bad,scratch));}
    Slots slots;SdWorkspace disk(slots);CHECK(disk.load(restored)==StorageRead::missing);CHECK(disk.save(w)&&slots.writes==1);CHECK(disk.save(w)&&slots.writes==1);
    CHECK(disk.load(restored)==StorageRead::ok&&restored.history(1)->kind==HistoryKind::queued&&restored.recording());
    slots.busy=true;CHECK(!disk.save(w));slots.busy=false;CHECK(!disk.save(w)&&slots.writes==1);
    CHECK(disk.load(restored)==StorageRead::ok&&disk.save(w)&&slots.writes==1);
    CHECK(w.save_draft(Network::meshtastic,"","partial"));CHECK(disk.save(w)&&slots.writes==2);CHECK(disk.load(restored)==StorageRead::ok&&restored.draft()->peer.view().empty());
    slots.torn=true;w.clear_draft();CHECK(!disk.save(w));slots.torn=false;CHECK(disk.load(restored)==StorageRead::recovered&&restored.draft()->body.view()=="partial"&&!restored.recording());auto writes=slots.writes;CHECK(!disk.save(w)&&slots.writes==writes);
    slots.state[0]=SlotState::unavailable;CHECK(disk.load(restored)==StorageRead::unavailable&&restored.draft()->body.view()=="partial");
    slots.state[0]=SlotState::ok;encode_workspace(w,2,slots.data[0]);CHECK(disk.load(restored)==StorageRead::invalid);CHECK(!disk.save(w));
    encode_workspace(w,UINT32_MAX,slots.data[0]);CHECK(disk.load(restored)==StorageRead::ok);CHECK(!disk.save(scratch));
    Slots swap;SdWorkspace swapped(swap);CHECK(swapped.load(restored)==StorageRead::missing);encode_workspace(w,5,swap.data[0]);swap.state[0]=SlotState::ok;CHECK(!swapped.save(w)&&swap.writes==0);CHECK(swapped.load(restored)==StorageRead::ok&&swapped.save(w)&&swap.writes==0);
    {
    Workspace test_restore;
    // Equal-generation CRC32 collision between distinct canonical workspace records.
    Workspace first,second;CHECK(first.save_draft(Network::meshcore,"peer","0DwN8b1hAdnK"));CHECK(second.save_draft(Network::meshcore,"peer","NoY91fwN4XuG"));
    WorkspaceRecord one{},two{};encode_workspace(first,7,one);encode_workspace(second,7,two);
    CHECK(one!=two&&workspace_crc(one)==workspace_crc(two)&&decode_workspace(one,test_restore)&&decode_workspace(two,test_restore));
    Slots collision;collision.data[0]=one;collision.state[0]=SlotState::ok;SdWorkspace collision_disk(collision);
    CHECK(collision_disk.load(test_restore)==StorageRead::ok);collision.data[0]=two;
    CHECK(!collision_disk.save(first)&&collision.writes==0&&collision.uncertainties==0);
    collision.data[0]=one;CHECK(!collision_disk.save(first)&&collision.writes==0);
    CHECK(collision_disk.load(test_restore)==StorageRead::ok&&collision_disk.save(first)&&collision.writes==0);
    Slots old;SdWorkspace old_disk(old);CHECK(old_disk.load(test_restore)==StorageRead::missing&&old_disk.save(first)&&old_disk.save(second));
    old.state[0]=SlotState::missing;CHECK(!old_disk.save(second)&&old.writes==2&&old.uncertainties==0);
    CHECK(old_disk.load(test_restore)==StorageRead::ok);old.lose_peer=true;
    CHECK(!old_disk.save(first)&&old.writes==3&&old.uncertainties==1);
    CHECK(!old_disk.save(first)&&old.writes==3);
    Slots altered;SdWorkspace altered_disk(altered);CHECK(altered_disk.load(test_restore)==StorageRead::missing&&altered_disk.save(first));
    altered.change_peer=true;CHECK(!altered_disk.save(second)&&altered.uncertainties==1);
    }
    // Restored state is archive only; explicitly reopen into editor, never TX.
    Adapter mt(Network::meshtastic),mc(Network::meshcore);MessagingService messages(mt,mc);Inbox inbox;Power power;meshable::pager_monitor::Monitor monitor(power,power);Shell shell(messages,inbox,monitor,&restored);
    CHECK(!messages.active_network()&&messages.pending()==0&&inbox.pending()==0);CHECK(!shell.restore_draft(restored));
    CHECK(restored.save_draft(Network::meshcore,"p","editor"));CHECK(shell.restore_draft(restored)&&shell.status().screen==Screen::compose&&messages.pending()==0);CHECK(shell.confirm().error==Error::invalid);CHECK(shell.review()&&shell.confirm().error==Error::none&&messages.pending()==1);
    while(restored.history_size()<history_capacity)CHECK(restored.add_history(HistoryKind::received,Network::meshcore,"p","q"));
    CHECK(!restored.add_history(HistoryKind::received,Network::meshcore,"p","full")&&restored.dropped()==1&&restored.history_size()==history_capacity);restored.clear_history();CHECK(restored.history_size()==0);
    fs::FS fs;FakeMediaAccess owner(fs);ArduinoWorkspaceSlots port(fs,owner,1);SdWorkspace sdk(port);CHECK(sdk.load(restored)==StorageRead::unavailable&&fs.opens==0);owner.current=1;CHECK(sdk.load(restored)==StorageRead::missing);CHECK(sdk.save(w)&&sdk.load(restored)==StorageRead::ok);CHECK(owner.acquisitions==3&&owner.releases==3);
    // Release failure may not publish staged data or report a successful write.
    CHECK(restored.save_draft(Network::meshcore,"p","keep RAM"));owner.lose_on_release=true;
    CHECK(sdk.load(restored)==StorageRead::unavailable&&restored.draft()->body.view()=="keep RAM");
    CHECK(!sdk.save(w)&&owner.acquisitions==owner.releases);port.detach();CHECK(!sdk.save(w));
    // Real controller and frame path, without queue replay or network activation.
    Workspace app_state;CHECK(app_state.put_contact(Network::meshcore,"same","Core")&&app_state.put_contact(Network::meshtastic,"same","Tastic"));
    Shell app(messages,inbox,monitor,&app_state);Controller controls(app);auto tap=[&](Action a){auto r=controls.key(1,true,a);controls.key(1,false,a);return r;};
    // Home gained a countdown between workspace and Saver.
    CHECK(controls.rotate(false)==ActionResult::accepted&&controls.rotate(false)==ActionResult::accepted&&controls.rotate(false)==ActionResult::accepted&&tap(Action::select)==ActionResult::accepted&&app.status().screen==Screen::workspace);
    CHECK(std::string_view(make_frame(app,controls,0).lines[2].data()).find("plaintext")!=std::string_view::npos);
    CHECK(controls.rotate(true)==ActionResult::accepted&&tap(Action::select)==ActionResult::accepted&&app.status().screen==Screen::contacts);
    CHECK(controls.rotate(true)==ActionResult::accepted&&tap(Action::select)==ActionResult::accepted&&app.draft_network()==Network::meshtastic&&app.destination()=="same");
    CHECK(app.set_text("draft from contact")&&tap(Action::save_draft)==ActionResult::accepted&&controls.workspace_save_requested());controls.workspace_saved(false);
    CHECK(app_state.draft()&&app_state.draft()->body.view()=="draft from contact"&&controls.workspace_status()==WorkspaceStatus::failed);
    const auto pending=messages.pending();app.discard();CHECK(app.open(Screen::workspace));CHECK(controls.rotate(true)==ActionResult::accepted&&controls.rotate(true)==ActionResult::accepted&&tap(Action::select)==ActionResult::accepted&&app.status().screen==Screen::compose&&messages.pending()==pending);
    CHECK(app.draft_network()==Network::meshtastic);app.discard();CHECK(app.open(Screen::workspace));
    CHECK(controls.rotate(true)==ActionResult::accepted&&controls.rotate(true)==ActionResult::accepted&&controls.rotate(true)==ActionResult::accepted&&tap(Action::select)==ActionResult::accepted&&app_state.recording());
    CHECK(app_state.add_history(HistoryKind::received,Network::meshcore,"p","archived"));CHECK(app.open(Screen::history));CHECK(controls.rotate(true)==ActionResult::accepted);
    CHECK(std::string_view(make_frame(app,controls,0).lines[7].data())=="archived"&&messages.pending()==pending);
    CHECK(app_state.add_history(HistoryKind::queued,Network::meshtastic,"p","queued sample"));
    CHECK(app.open(Screen::history)&&app.history_matches_count()==2&&app.history_position()==1);
    for(char c:std::string_view("TASTIC"))CHECK(app.type(c));
    CHECK(app.history_matches_count()==1&&app.history_position()==1&&app.read_history()->kind==HistoryKind::queued);
    CHECK(std::string_view(make_frame(app,controls,0).lines[4].data()).find("Queued (not delivered)")!=std::string_view::npos);
    CHECK(tap(Action::select)==ActionResult::rejected&&tap(Action::confirm)==ActionResult::rejected&&tap(Action::dismiss)==ActionResult::rejected);
    CHECK(messages.pending()==pending&&!app.draft_network());
    CHECK(app.type('z')&&!app.read_history()&&app.history_matches_count()==0);
    CHECK(app.backspace()&&app.read_history()&&controls.rotate(false)==ActionResult::accepted);
    for(unsigned i=app.history_query().size();i<32;++i)CHECK(app.type('x'));
    CHECK(!app.type('x')&&app.history_query().size()==32);
    CHECK(app.open(Screen::history)&&app.history_query().empty());
    // Standalone contact editor: exact network/address, explicit RAM commit.
    CHECK(app.open(Screen::contacts));
    // Direct shell entry validates index; controller handles input and commit.
    CHECK(app.begin_contact_edit(app_state.contact_size()));
    CHECK(tap(Action::confirm)==ActionResult::rejected&&app.contact_error()==ContactEditError::incomplete);
    CHECK(tap(Action::select)==ActionResult::accepted&&app.editing_contact().network==Network::meshcore);
    CHECK(controls.rotate(true)==ActionResult::accepted);
    for(char c:std::string_view("new-peer"))CHECK(app.type(c));
    CHECK(controls.rotate(true)==ActionResult::accepted);
    for(char c:std::string_view("New label"))CHECK(app.type(c));
    CHECK(app_state.contact_size()==2&&tap(Action::confirm)==ActionResult::accepted);
    CHECK(app_state.contact_size()==3&&app_state.contact(2)->network==Network::meshcore&&controls.contact_changes_pending()&&controls.workspace_status()==WorkspaceStatus::failed);
    CHECK(!controls.workspace_save_requested()&&messages.pending()==pending);
    CHECK(app.begin_contact_edit(2)&&!app.toggle_contact_network()&&!app.next_contact_field(true));
    CHECK(app.backspace()&&app.type('X'));
    CHECK(tap(Action::back)==ActionResult::accepted&&app_state.contact(2)->label.view()=="New label");
    CHECK(app.begin_contact_edit(2)&&app.backspace()&&app.type('X'));
    CHECK(app_state.put_contact(Network::meshcore,"new-peer","Concurrent edit"));
    CHECK(tap(Action::confirm)==ActionResult::rejected&&app.contact_error()==ContactEditError::changed&&tap(Action::back)==ActionResult::accepted);
    CHECK(app.begin_contact_edit(2)&&app.type('!')&&tap(Action::confirm)==ActionResult::accepted);
    CHECK(app_state.contact(2)->label.view()=="Concurrent edit!"&&app_state.contact(0)->label.view()=="Core");
    CHECK(app.begin_contact_edit(3)&&app.next_contact_field(true));
    for(char c:std::string_view("same"))CHECK(app.type(c));
    CHECK(app.next_contact_field(true)&&app.type('x')&&!app.commit_contact_edit()&&app.contact_error()==ContactEditError::duplicate&&app.cancel_contact_edit());
    CHECK(app_state.contact_size()==3&&app_state.contact(1)->label.view()=="Tastic");
    Slots contact_slots;SdWorkspace contact_disk(contact_slots);Workspace contact_restore;
    CHECK(contact_disk.load(contact_restore)==StorageRead::missing&&contact_disk.save(app_state)&&contact_disk.load(contact_restore)==StorageRead::ok);
    CHECK(contact_restore.contact_size()==3&&contact_restore.contact(2)->label.view()=="Concurrent edit!"&&messages.pending()==pending);
    controls.workspace_loaded(StorageRead::invalid);CHECK(controls.contact_changes_pending()&&controls.workspace_status()==WorkspaceStatus::invalid);
    controls.workspace_saved(false);CHECK(controls.contact_changes_pending());
    controls.workspace_saved(true);CHECK(!controls.contact_changes_pending());
    // Wake consumes Confirm, not a contact mutation.
    CHECK(app.begin_contact_edit(2)&&app.type('?'));controls.sleep();
    CHECK(tap(Action::confirm)==ActionResult::consumed&&app_state.contact(2)->label.view()=="Concurrent edit!");
    CHECK(tap(Action::back)==ActionResult::accepted);
    // At capacity, add is unavailable but rename remains possible.
    for(unsigned i=3;i<contact_capacity;++i){char addr[2]={static_cast<char>('a'+i),0};CHECK(app_state.put_contact(Network::meshcore,addr,"label"));}
    CHECK(!app.begin_contact_edit(contact_capacity)&&app.begin_contact_edit(0)&&app.cancel_contact_edit());
    // UI erase flow: only explicit same-card, awake and offline maintenance.
    CHECK(app.open(Screen::workspace));for(unsigned i=0;i<6;++i)controls.rotate(true); // normalize below
    for(unsigned i=0;i<6&&controls.focus_index()!=5;++i){controls.rotate(true);}
    using K=MediaKind;controls.observe_media({K::unsupported,10});CHECK(tap(Action::select)==ActionResult::accepted&&app.status().screen==Screen::sd_initialize);
    auto type_phrase=[&](){for(char c:std::string_view("ERASE SD")){controls.key(2,true,Action::character,c);controls.key(2,false,Action::character,c);}};
    type_phrase();CHECK(tap(Action::confirm)==ActionResult::accepted&&controls.initialization_requested());CHECK(!controls.take_initialization({K::unsupported,11},true));
    CHECK(tap(Action::back)==ActionResult::accepted);for(unsigned i=0;i<6&&controls.focus_index()!=5;++i){controls.rotate(true);}CHECK(tap(Action::select)==ActionResult::accepted);type_phrase();
    CHECK(tap(Action::confirm)==ActionResult::accepted);controls.sleep();CHECK(!controls.take_initialization({K::unsupported,11},true));tap(Action::select);CHECK(tap(Action::back)==ActionResult::accepted);
    for(unsigned i=0;i<6&&controls.focus_index()!=5;++i){controls.rotate(true);}CHECK(tap(Action::select)==ActionResult::accepted);type_phrase();CHECK(tap(Action::confirm)==ActionResult::accepted);CHECK(!controls.take_initialization({K::unsupported,11},false));
    CHECK(tap(Action::back)==ActionResult::accepted);for(unsigned i=0;i<6&&controls.focus_index()!=5;++i){controls.rotate(true);}CHECK(tap(Action::select)==ActionResult::accepted);type_phrase();CHECK(tap(Action::confirm)==ActionResult::accepted);CHECK(controls.take_initialization({K::unsupported,11},true)==11&&!controls.take_initialization({K::unsupported,11},true));
    std::cout<<"Workspace codec, archive, contact, draft, journal and detached FS contracts passed\n";return EXIT_SUCCESS;
}
