#include "../boards/lilygo/tlora-pager-lr1121/app/presentation.hpp"
#include "../boards/lilygo/tlora-pager-lr1121/audio/pcm_alert.hpp"
#include "../boards/lilygo/tlora-pager-lr1121/input/key_events.hpp"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return EXIT_FAILURE;}}while(false)
using namespace dualmesh;
using namespace meshable;
using namespace pager_app;
class Adapter final:public IProtocol{
public:
    // Explicit synthetic admission: this adapter cannot emit RF.
    std::uint32_t tx_epoch() const noexcept override { return 1; }
    Error admit_tx(const Message&) noexcept override { return Error::none; }

    Network n_;
public:
    explicit Adapter(Network n):n_(n){}
    bool active{},stop_fails{}; unsigned calls{},tx{}; ServiceState next{ServiceState::idle}; bool malformed{};
    Network network()const noexcept override{return n_;}
    bool start()noexcept override{active=true;return true;}
    bool stop()noexcept override{if(stop_fails)return false;active=false;return true;}
    Error submit(const Message&)noexcept override{++tx;return active?Error::none:Error::offline;}
    ServiceState service(DecodedMessage& d)noexcept override{++calls;const auto result=next;next=ServiceState::idle; if(result==ServiceState::received){d.sender.assign("peer");d.text.assign("Test message");if(malformed)d.text.length=max_text+1;}return result;}
};
class Power final:public pager_power::RegisterIo,public pager_gauge::WordReader{
public:bool read(std::uint8_t,std::uint8_t&)noexcept override{return false;} bool write(std::uint8_t,std::uint8_t)noexcept override{return false;} bool read(std::uint8_t,std::uint8_t&,std::uint8_t&)noexcept override{return false;}
};
class Panel final:public pager_display::PanelPort{
public:
    std::array<pager_display::Pixel,480*222> pixels{}; unsigned writes{},lights{}; bool shown{},fail{};
    bool brightness(unsigned percent) noexcept override {return percent>=25&&percent<=100;}
    bool visible(bool on)noexcept override{++lights;if(fail)return false;shown=on;return true;}
    bool write(std::size_t y,std::size_t h,const pager_display::Pixel* p)noexcept override{++writes;if(fail||y+h>222)return false;std::copy_n(p,h*480,pixels.begin()+y*480);return true;}
};
class Audio final:public pager_audio::PcmPort{
public:
    std::array<std::int16_t,3200> data{}; std::size_t samples{},limit{128}; unsigned starts{},aborts{},drains{};bool busy{},bad{},abort_fail{},drain_busy{},begin_fail{},unknown_offer{},unknown_drain{};
    bool begin()noexcept override{++starts;samples=0;return !begin_fail;}
    pager_audio::Io offer(const std::int16_t* p,std::size_t n,std::size_t& used)noexcept override{if(unknown_offer){used=1;return static_cast<pager_audio::Io>(99);}if(busy){used=0;return pager_audio::Io::busy;}if(bad){used=n+1;return pager_audio::Io::ready;}used=std::min(n,limit);if(samples+used>data.size())return pager_audio::Io::failed;std::copy_n(p,used,data.begin()+samples);samples+=used;return pager_audio::Io::ready;}
    pager_audio::Io drain()noexcept override{++drains;if(unknown_drain)return static_cast<pager_audio::Io>(99);return drain_busy?pager_audio::Io::busy:pager_audio::Io::ready;}
    bool abort()noexcept override{++aborts;return !abort_fail;}
};
int main(int argc,char** argv){
    static Panel panel;static pager_display::Presenter presenter(panel);
    Frame frame{};frame.put(0,"meshable. | ENERGY SAVER ON | MeshCore");frame.put(1,"Battery 64% | MT:0 MC:0 Inbox:1");frame.put(3,"> Networks",true);frame.put(4,"  Compose Meshtastic");frame.put(5,"  Compose MeshCore");frame.put(6,"  Inbox");frame.put(7,"  Power");frame.put(8,"  Diagnostics");frame.put(9,"  Energy Saver: ON (select to disable)");frame.put(11,"Saver shortcut: toggle | Screen off: shortcut");frame.put(12,"Messaging + message alerts independent of display");
    CHECK(presenter.service(frame)&&!panel.shown);for(unsigned i=0;i<15;++i)CHECK(presenter.service(frame));CHECK(panel.shown&&panel.writes==14);CHECK(std::count(panel.pixels.begin(),panel.pixels.end(),pager_display::amber)>0);CHECK(panel.pixels.back()==pager_display::background);
    if(argc==2){std::ofstream file(argv[1],std::ios::binary);file<<"P6\n480 222\n255\n";for(auto p:panel.pixels){char rgb[3]={static_cast<char>(((p>>11)&31)*255/31),static_cast<char>(((p>>5)&63)*255/63),static_cast<char>((p&31)*255/31)};file.write(rgb,3);}CHECK(file.good());}
    const auto writes=panel.writes;CHECK(presenter.service(frame)&&panel.writes==writes);frame.put(1,"Battery unknown");CHECK(presenter.service(frame)&&panel.writes==writes+1);frame.blank=true;CHECK(presenter.service(frame)&&!panel.shown);CHECK(presenter.service(frame)&&panel.writes==writes+1);frame.blank=false;for(unsigned i=0;i<16;++i)CHECK(presenter.service(frame));CHECK(panel.shown);
    for(unsigned c=33;c<=126;++c){pager_display::Tile tile{};Frame f{};char ch=static_cast<char>(c);f.put(2,std::string_view(&ch,1));pager_display::raster(f.lines[2],2,tile,f.focused[2]);CHECK(std::count(tile.begin(),tile.end(),pager_display::foreground)>0);}
    // Untrusted text cannot gain focus styling; same text with changed semantic
    // focus invalidates the cached strip and receives a geometric cue.
    {Frame f{};pager_display::Tile tile{};f.put(3,"> spoof");
     pager_display::raster(f.lines[3],3,tile,f.focused[3]);CHECK(tile[0]==pager_display::background&&std::count(tile.begin(),tile.end(),pager_display::accent)==0);
     f.put(3,"> spoof",true);pager_display::raster(f.lines[3],3,tile,f.focused[3]);CHECK(tile[0]==pager_display::accent&&tile[480+3]==pager_display::accent&&tile[15*480+479]==pager_display::accent);
     f.wrap(3,1,"> spoof");CHECK(!f.focused[3]);}
    {auto count=panel.writes;frame.put(3,"> Networks",false);CHECK(presenter.service(frame)&&panel.writes==count+1&&panel.pixels[3*16*480]==pager_display::background);frame.put(3,"> Networks",true);CHECK(presenter.service(frame)&&panel.writes==count+2&&panel.pixels[3*16*480]==pager_display::accent);}
    Adapter mt(Network::meshtastic),mc(Network::meshcore);MessagingService messages(mt,mc);Inbox inbox;Power power;pager_monitor::Monitor monitor(power,power);Shell shell(messages,inbox,monitor);Controller controls(shell);Audio audio;pager_audio::PcmAlert tone(audio);AlertQueue alert(tone);Runtime runtime(shell,controls,messages,inbox,alert);PresentationLoop loop(runtime,shell,controls,presenter,tone);
    for(auto n:{Network::meshtastic,Network::meshcore}){
        auto& adapter=n==Network::meshtastic?mt:mc;auto& other=n==Network::meshtastic?mc:mt;
        CHECK(messages.activate(n)==Error::none);controls.key(1,true,Action::toggle_saver);controls.key(1,false,Action::toggle_saver);controls.sleep();adapter.next=ServiceState::received;const auto count=other.calls;const auto queued=messages.enqueue(n,"peer","out");CHECK(queued.error==Error::none);
        auto result=loop.tick(n==Network::meshtastic?1000:2000);CHECK(result.runtime.protocol==ServiceState::received&&result.runtime.receive_error==Error::none&&result.runtime.processed&&other.calls==count&&alert.active()&&!panel.shown);
        audio.limit=37; audio.busy=true;loop.tick(n==Network::meshtastic?1000:2000);CHECK(audio.samples==0);audio.busy=false;
        for(unsigned i=0;i<100;++i)loop.tick(n==Network::meshtastic?1000:2000);
        CHECK(audio.samples==3200&&!alert.active());CHECK(*std::min_element(audio.data.begin(),audio.data.end())<0&&*std::max_element(audio.data.begin(),audio.data.end())>0);CHECK(audio.data.front()==0);IncomingMessage incoming{};CHECK(inbox.pop(incoming)&&incoming.network==n);controls.key(2,true,Action::select);controls.key(2,false,Action::select);
    }
    // Adapter-driven RX and complete PCM drain in all eight network/mode/display combinations.
    for(auto n:{Network::meshtastic,Network::meshcore})for(auto mode:{EnergyMode::normal,EnergyMode::saver})for(bool screen:{false,true}){
        auto& active=n==Network::meshtastic?mt:mc;auto& inactive=n==Network::meshtastic?mc:mt;
        CHECK(messages.activate(n)==Error::none);
        if(!controls.awake()){controls.key(2,true,Action::select);controls.key(2,false,Action::select);}
        if(controls.energy().mode!=mode){controls.key(1,true,Action::toggle_saver);controls.key(1,false,Action::toggle_saver);}
        if(!screen)controls.sleep();
        CHECK(controls.energy().screen==screen&&controls.energy().mode==mode);
        active.next=ServiceState::received;auto inactive_calls=inactive.calls;auto starts=audio.starts;
        const auto step=loop.tick(2500);CHECK(step.runtime.protocol==ServiceState::received&&step.runtime.receive_error==Error::none&&audio.starts==starts+1);
        for(unsigned i=0;i<100;++i)loop.tick(2500);
        CHECK(inactive.calls==inactive_calls&&audio.samples==3200&&!alert.active()&&controls.awake()==screen);
        IncomingMessage rx{};CHECK(inbox.pop(rx)&&rx.network==n);
    }
    for(unsigned i=0;i<inbox_capacity;++i)CHECK(inbox.receive(Network::meshcore,"peer","full")==Error::none);
    const auto starts=audio.starts;mc.next=ServiceState::received;
    const auto overflow=loop.tick(2500);CHECK(overflow.runtime.receive_error==Error::full&&overflow.runtime.receive_alert_accepted&&inbox.pending()==inbox_capacity&&inbox.rejected()==1&&audio.starts==starts+1);
    for(unsigned i=0;i<100;++i)loop.tick(2500);
    CHECK(audio.samples==3200&&!alert.active());
    IncomingMessage removed{};while(inbox.pop(removed)){}
    // Explicit mute affects audio only; it does not depend on Saver or suppress RX.
    auto prefs=controls.settings().value();prefs.mute=true;prefs.volume=80;prefs.brightness=25;prefs.keyboard_light=false;
    CHECK(controls.settings().replace(prefs));const auto muted_starts=audio.starts;mc.next=ServiceState::received;
    CHECK(loop.tick(2500).runtime.receive_error==Error::none);for(unsigned i=0;i<3;++i)loop.tick(2500);
    CHECK(!alert.active()&&audio.starts==muted_starts&&inbox.pending()==1&&!controls.energy().message_sound&&!controls.energy().keyboard_light);
    CHECK(inbox.pop(removed));
    for(unsigned i=0;i<inbox_capacity;++i)CHECK(inbox.receive(Network::meshcore,"peer","fill muted")==Error::none);
    mc.next=ServiceState::received;const auto muted_full=loop.tick(2500);
    CHECK(muted_full.runtime.receive_error==Error::full&&!muted_full.runtime.receive_alert_accepted&&muted_full.runtime.receive_alert_suppressed&&inbox.rejected()==2);
    for(unsigned i=0;i<100;++i)loop.tick(2500);
    CHECK(audio.starts==muted_starts&&!alert.active());while(inbox.pop(removed)){}
    prefs.mute=false;CHECK(controls.settings().replace(prefs));
    CHECK(controls.energy().message_sound);mc.next=ServiceState::received;CHECK(loop.tick(2500).runtime.receive_error==Error::none);
    for(unsigned i=0;i<100;++i)loop.tick(2500);
    CHECK(audio.starts==muted_starts+1&&audio.samples==3200&&!alert.active()&&inbox.pop(removed));
    // Mute cancels an in-progress PCM lease, discards queued alerts, and
    // never replays suppressed messages after unmute. RX still retained.
    mc.next=ServiceState::received;CHECK(loop.tick(2500).runtime.receive_alert_accepted&&alert.active());
    loop.tick(2500);CHECK(audio.samples>0);
    mc.next=ServiceState::received;CHECK(loop.tick(2500).runtime.receive_alert_accepted&&alert.pending()==1);
    auto before_abort=audio.aborts;auto before_start=audio.starts;auto before_failure=runtime.alert_failures();
    prefs.mute=true;CHECK(controls.settings().replace(prefs));mc.next=ServiceState::received;
    CHECK(loop.tick(2500).runtime.receive_alert_suppressed&&audio.aborts==before_abort+1&&!alert.active()&&!alert.pending());
    CHECK(runtime.suppressed_alerts()==3&&runtime.alert_failures()==before_failure);
    prefs.mute=false;CHECK(controls.settings().replace(prefs));for(unsigned i=0;i<10;++i)loop.tick(2500);CHECK(audio.starts==before_start);
    prefs.volume=0;CHECK(controls.settings().replace(prefs));mc.next=ServiceState::received;CHECK(loop.tick(2500).runtime.receive_alert_suppressed&&!alert.active()&&audio.starts==before_start);
    prefs.volume=80;CHECK(controls.settings().replace(prefs));while(inbox.pop(removed)){}
    {Audio a;pager_audio::PcmAlert t(a);AlertQueue q(t);CHECK(q.request(Network::meshcore));q.service();CHECK(q.active());CHECK(q.request(Network::meshtastic));
     a.abort_fail=true;q.set_muted(true);q.set_muted(false);q.service();CHECK(q.blocked()&&q.failures()==1&&t.fault()&&a.aborts==1&&!q.request(Network::meshcore));q.service();CHECK(a.aborts==1);}
    {Audio a;pager_audio::PcmAlert t(a);CHECK(t.start(Network::meshcore));for(unsigned i=0;i<25;++i)CHECK(t.poll()==ToneState::playing);
     CHECK(a.samples==3200);a.drain_busy=true;CHECK(t.poll()==ToneState::playing);t.mute(true);t.mute(false);
     CHECK(t.poll()==ToneState::finished&&a.aborts==1&&a.drains==1&&!t.fault());}
    CHECK(shell.open(Screen::diagnostics));if(!controls.awake()){controls.key(2,true,Action::select);controls.key(2,false,Action::select);}
    CHECK(std::string_view(make_frame(shell,controls,2500,runtime.alert_failures(),alert.failures(),runtime.suppressed_alerts()).lines[8].data())=="RX alerts suppressed: 4");
    // Renderer failure is isolated from RX/alert processing.
    controls.sleep();panel.fail=true;mc.next=ServiceState::received;auto result=loop.tick(3000);CHECK(!result.panel_ok&&result.runtime.protocol==ServiceState::received&&inbox.pending()==1);for(unsigned i=0;i<100;++i)loop.tick(3000);CHECK(audio.samples==3200&&!alert.active());
    mc.next=ServiceState::received;mc.malformed=true;mc.stop_fails=true;const auto q=messages.enqueue(Network::meshcore,"peer","keep");CHECK(q.error==Error::none);result=loop.tick(3000);CHECK(result.runtime.protocol==ServiceState::fault&&messages.release_pending()&&messages.pending()==1);const auto calls=mc.calls;loop.tick(3000);CHECK(mc.calls==calls);mc.stop_fails=false;CHECK(messages.shutdown()==Error::none);
    CHECK(!tone.volume(101)&&tone.volume(0));CHECK(tone.start(Network::meshcore));for(unsigned i=0;i<100;++i){if(tone.poll()!=ToneState::playing)break;}CHECK(audio.samples==3200&&std::all_of(audio.data.begin(),audio.data.end(),[](auto x){return x==0;}));CHECK(tone.volume(60));
    CHECK(tone.start(Network::meshcore));audio.busy=true;for(unsigned i=0;i<255;++i)CHECK(tone.poll()==ToneState::playing);CHECK(tone.poll()==ToneState::failed&&audio.aborts==before_abort+2);audio.busy=false;CHECK(tone.start(Network::meshcore));audio.bad=true;audio.abort_fail=true;CHECK(tone.poll()==ToneState::uncertain&&tone.fault()&&!tone.start(Network::meshcore));
    // Poll failures with unconfirmed release quarantine the whole queue, not just PCM.
    for(bool drain:{false,true}) {
        Audio a;pager_audio::PcmAlert t(a);AlertQueue q(t);
        CHECK(q.request_timer());q.service();CHECK(q.active());CHECK(q.request(Network::meshcore));
        if(drain){for(unsigned i=0;i<25;++i)q.service();a.unknown_drain=true;}
        else a.unknown_offer=true;
        a.abort_fail=true;q.service();
        CHECK(q.blocked()&&!q.active()&&!q.pending()&&q.failures()==1&&t.fault()&&a.aborts==1);
        q.set_muted(true);q.set_muted(false);CHECK(!q.request_timer()&&!q.request(Network::meshtastic));
        for(unsigned i=0;i<20;++i){q.service();}CHECK(a.starts==1&&a.aborts==1&&q.failures()==1);
    }
    // An unknown offer with confirmed abort is a definite failure, not success;
    // the next independent alert may still start.
    {Audio a;pager_audio::PcmAlert t(a);AlertQueue q(t);CHECK(q.request_timer());q.service();
     CHECK(q.request(Network::meshcore));a.unknown_offer=true;q.service();
     CHECK(!q.blocked()&&!q.active()&&q.pending()==1&&q.failures()==1&&a.aborts==1);
     a.unknown_offer=false;q.service();CHECK(q.active()&&a.starts==2);}
    // Direct mute cancellation with unknown release must propagate uncertainty.
    {Audio a;pager_audio::PcmAlert t(a);CHECK(t.start_timer());t.mute(true);a.abort_fail=true;
     CHECK(t.poll()==ToneState::uncertain&&t.poll()==ToneState::uncertain&&a.aborts==1);}
    // Unknown TonePort result cannot be treated as a successful release.
    {struct UnknownTone final:TonePort{unsigned starts{};bool start(Network)noexcept override{++starts;return true;}
      ToneState poll()noexcept override{return static_cast<ToneState>(99);}bool cancel()noexcept override{return false;}} t;
     AlertQueue q(t);CHECK(q.request(Network::meshcore));q.service();CHECK(q.request_timer());q.service();
     CHECK(q.blocked()&&!q.pending()&&q.failures()==1&&!q.request_timer());q.service();CHECK(t.starts==1);}
    // Countdown tone is a distinct generated PCM waveform, not RF or a fake network.
    {Audio a;pager_audio::PcmAlert t(a);CHECK(t.start_timer());for(unsigned i=0;i<25;++i)CHECK(t.poll()==ToneState::playing);
     CHECK(t.poll()==ToneState::finished&&a.samples==3200&&a.drains==1);const auto timer_pcm=a.data;
     CHECK(t.start(Network::meshcore));for(unsigned i=0;i<25;++i)CHECK(t.poll()==ToneState::playing);
     CHECK(t.poll()==ToneState::finished&&a.data!=timer_pcm);}
    // Synthetic binding only; actual Pager matrix remains unverified.
    pager_input::KeyMap map{};map[0]={true,Action::confirm,0};map[1]={true,Action::toggle_saver,0};pager_input::Events keys(controls,map);
    CHECK(shell.compose(Network::meshcore)&&shell.set_destination("peer")&&shell.set_text("review")&&shell.review());
    const auto pending=messages.pending();controls.sleep();CHECK(keys.keyboard(0x81)==ActionResult::consumed&&controls.awake());CHECK(keys.keyboard(1)==ActionResult::consumed&&messages.pending()==pending);
    CHECK(keys.keyboard(0)==ActionResult::consumed&&!keys.fault());CHECK(keys.keyboard(0xff)==ActionResult::rejected&&keys.fault());CHECK(keys.keyboard(0x81)==ActionResult::consumed&&!keys.recover(false)&&messages.pending()==pending);CHECK(keys.recover(true));
    CHECK(keys.keyboard(0x81)==ActionResult::accepted&&messages.pending()==pending+1);CHECK(keys.keyboard(0x81)==ActionResult::consumed);keys.keyboard(1);
    const auto mode=controls.energy().mode;CHECK(keys.keyboard(0x82)==ActionResult::accepted&&controls.energy().mode!=mode);keys.keyboard(2);
    // Raw phase input uses the same existing wake/navigation gates. No GPIO assumed.
    CHECK(shell.open(Screen::home));const auto focus=controls.focus_index();
    CHECK(!keys.attach_encoder(0,true,0,10,false)&&!keys.attach_encoder(0,true,0,0,true)&&keys.attach_encoder(0,true,0,10,true));
    CHECK(keys.detent(true)==ActionResult::rejected&&controls.focus_index()==focus);
    CHECK(keys.encoder_sample(1,0)==ActionResult::consumed&&keys.encoder_sample(0,0)==ActionResult::consumed&&controls.focus_index()==focus);
    for(auto phase:{1,3,2})CHECK(keys.encoder_sample(static_cast<std::uint8_t>(phase),0)==ActionResult::consumed);
    CHECK(keys.encoder_sample(0,0)==ActionResult::accepted&&controls.focus_index()!=focus);
    const auto first=controls.focus_index();
    for(auto phase:{1,3,2})CHECK(keys.encoder_sample(static_cast<std::uint8_t>(phase),0)==ActionResult::consumed);
    CHECK(keys.encoder_sample(0,0)==ActionResult::accepted&&controls.focus_index()!=first);
    const auto second=controls.focus_index();
    CHECK(keys.encoder_sample(1,0)==ActionResult::consumed);controls.sleep();
    for(auto phase:{3,2,0,1,3,2,0})CHECK(keys.encoder_sample(static_cast<std::uint8_t>(phase),0)==ActionResult::consumed);
    CHECK(!controls.awake()&&controls.focus_index()==second);
    CHECK(keys.encoder_button(true)==ActionResult::consumed&&controls.awake());keys.encoder_button(false);
    CHECK(keys.encoder_sample(0,0)==ActionResult::consumed);
    for(auto phase:{2,3,1})CHECK(keys.encoder_sample(static_cast<std::uint8_t>(phase),0)==ActionResult::consumed);
    CHECK(keys.encoder_sample(0,0)==ActionResult::accepted&&controls.focus_index()==first);
    CHECK(keys.encoder_sample(7,0)==ActionResult::rejected&&keys.fault()&&!keys.recover(false));
    CHECK(keys.recover(true)&&keys.encoder_sample(1,0)==ActionResult::consumed&&keys.attach_encoder(0,true,0,10,true));
    // Raw button only wakes after a qualified press; bounce and legacy bypass
    // cannot select the focused item. Release remains mandatory.
    controls.sleep();CHECK(!keys.attach_button(0,5,10,false)&&keys.attach_button(0,5,10,true));
    CHECK(keys.encoder_button(true)==ActionResult::rejected&&!controls.awake());
    CHECK(keys.button_sample(true,1)==ActionResult::consumed&&!controls.awake());
    CHECK(keys.button_sample(false,2)==ActionResult::consumed&&!controls.awake());
    CHECK(keys.button_sample(true,3)==ActionResult::consumed&&!controls.awake());
    CHECK(keys.button_sample(true,8)==ActionResult::consumed&&controls.awake());
    CHECK(keys.button_sample(false,9)==ActionResult::consumed);
    CHECK(keys.button_sample(false,14)==ActionResult::consumed);
    CHECK(keys.button_sample(true,15)==ActionResult::consumed);controls.sleep();
    CHECK(keys.button_sample(true,20)==ActionResult::consumed&&!controls.awake());
    CHECK(keys.button_sample(true,25)==ActionResult::consumed&&!controls.awake());
    CHECK(keys.button_sample(false,26)==ActionResult::consumed);
    CHECK(keys.button_sample(false,31)==ActionResult::consumed);
    CHECK(keys.button_sample(true,32)==ActionResult::consumed);
    CHECK(keys.button_sample(true,37)==ActionResult::consumed&&controls.awake());
    CHECK(keys.button_sample(false,std::nullopt)==ActionResult::rejected&&keys.fault());
    CHECK(keys.button_sample(false,38)==ActionResult::consumed&&!keys.recover(false));
    CHECK(keys.recover(true)&&keys.attach_button(40,5,10,true));
    // Fault injection at each of four phase positions, including final anchor.
    // A fault in either raw stream quarantines both until verified recovery.
    for(unsigned cut=0;cut<4;++cut)for(unsigned kind=0;kind<3;++kind){
        CHECK(keys.recover(true));CHECK(keys.attach_encoder(0,true,100,10,true));
        CHECK(keys.attach_button(100,5,10,true));
        const auto before=controls.focus_index();
        constexpr std::array<std::uint8_t,4> path{1,3,2,0};
        for(unsigned i=0;i<cut;++i)CHECK(keys.encoder_sample(path[i],100+i)==ActionResult::consumed);
        const auto last=cut?99+cut:100u;
        std::optional<std::uint64_t> bad;
        if(kind==1)bad=last-1;
        if(kind==2)bad=last+11;
        CHECK(keys.encoder_sample(path[cut],bad)==ActionResult::rejected&&keys.fault());
        CHECK(keys.button_sample(true,110)==ActionResult::consumed);
        CHECK(keys.detent(true)==ActionResult::consumed&&controls.focus_index()==before);
        CHECK(!keys.recover(false));
    }
    CHECK(keys.recover(true)&&keys.attach_encoder(0,true,UINT64_MAX-40,10,true));
    CHECK(keys.encoder_sample(1,UINT64_MAX-30)==ActionResult::consumed);
    CHECK(keys.encoder_sample(3,UINT64_MAX-20)==ActionResult::consumed);
    CHECK(keys.encoder_sample(2,UINT64_MAX-10)==ActionResult::consumed);
    CHECK(keys.encoder_sample(0,UINT64_MAX)==ActionResult::accepted);
    std::cout<<"Raster/PCM/adapter service integration passed\n";return EXIT_SUCCESS;
}
