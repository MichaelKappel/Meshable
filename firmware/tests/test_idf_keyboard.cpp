#include "../native-idf/main/idf_keyboard.hpp"
#include "../native-idf/main/native_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <initializer_list>
using namespace meshable;
using namespace dualmesh;
using namespace pager_app;
using native_input::IdfKeyboard;
using Result=IdfKeyboard::Result;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return EXIT_FAILURE;}}while(false)
struct Graph {
    native_probe::Adapter mt{Network::meshtastic},mc{Network::meshcore};
    MessagingService messaging{mt,mc};Inbox inbox;native_probe::UnattachedPower power;
    pager_monitor::Monitor monitor{power,power};Shell shell{messaging,inbox,monitor};Controller controls{shell};
    native_probe::Alert alert;Runtime runtime{shell,controls,messaging,inbox,alert};
    static pager_input::KeyMap map(){pager_input::KeyMap m{};m[0]={true,Action::toggle_saver,0};m[1]={true,Action::confirm,0};return m;}
    pager_input::Events events{controls,map()};FakeI2cDevice dev;IdfKeyboard keys;
    Graph(){dev.keyboard=true;dev.registers[1]=0x28;}
    std::uint64_t time{}; unsigned sample_calls{},missing_at{},backward_at{},late_at{};
    std::optional<std::uint64_t> sample(){++sample_calls;if(sample_calls==missing_at)return {};if(sample_calls==backward_at)return 0;if(sample_calls==late_at)time+=25;return ++time;}
    Result step(){const auto n=dev.calls;auto result=keys.poll_checked([&]() noexcept{return sample();},20);if(dev.calls-n>1)std::abort();return result;}
    bool init(){if(!keys.attach(&dev,events,true))return false;for(int i=0;i<4;++i)if(step()!=Result::pending)return false;return step()==Result::idle;}
    void load(std::initializer_list<std::uint8_t> bytes){dev.head=0;dev.count=bytes.size();std::copy(bytes.begin(),bytes.end(),dev.fifo.begin());dev.registers[2]=1;}
    Result batch(){for(unsigned i=0;i<16;++i){auto r=step();if(r!=Result::pending)return r;}return Result::pending;}
};
int main(){
    {Graph g;CHECK(g.step()==Result::detached&&g.dev.calls==0);CHECK(!g.keys.attach(&g.dev,g.events,false));CHECK(g.init());
     const bool saver=g.controls.settings().value().saver;g.load({0x81,1});
     for(auto reg:{1,2,3,4,4,1}){CHECK(g.step()==Result::pending&&g.dev.last_reg==reg&&g.controls.settings().value().saver==saver);}
     CHECK(g.step()==Result::delivered&&g.dev.last_reg==2&&g.controls.settings().value().saver!=saver&&g.dev.count==0);
     CHECK(g.batch()==Result::idle);CHECK(g.controls.settings().value().saver!=saver);
     CHECK(g.messaging.activate(Network::meshcore)==Error::none);g.controls.sleep();
     // Sleep between batches is allowed; the first press only wakes.
     g.load({0x81,1});CHECK(g.batch()==Result::delivered&&g.controls.awake()&&!g.events.fault());
     g.load({0x81,1});for(int i=0;i<4;++i)CHECK(g.step()==Result::pending);g.controls.sleep();CHECK(g.step()==Result::fault&&g.events.fault());g.mc.incoming=true;CHECK(g.runtime.tick(1).receive_error==Error::none&&g.alert.requests==1);}
    {Graph g;g.controls.sleep();CHECK(g.init());const bool saver=g.controls.settings().value().saver;g.load({0x81,1});CHECK(g.batch()==Result::delivered&&g.controls.awake()&&g.controls.settings().value().saver==saver);g.load({0x81,1});CHECK(g.batch()==Result::delivered&&g.controls.settings().value().saver!=saver);}
    {Graph g;CHECK(g.init());CHECK(g.step()==Result::pending);g.controls.sleep();CHECK(g.step()==Result::pending&&!g.events.fault());CHECK(g.batch()==Result::idle);g.load({0x81,1});CHECK(g.batch()==Result::delivered&&g.controls.awake());}
    {Graph g;g.dev.registers[1]=8;CHECK(g.keys.attach(&g.dev,g.events,true)&&g.step()==Result::fault&&g.events.fault());}
    {Graph g;g.load({0x81});CHECK(g.keys.attach(&g.dev,g.events,true)&&g.batch()==Result::fault&&g.events.fault());}
    for(auto bad:{0u,0x80u,0xe1u,0x81u}){Graph g;CHECK(g.init());const auto saver=g.controls.settings().value().saver;g.load({0x81,static_cast<std::uint8_t>(bad)});CHECK(g.batch()==Result::fault&&g.controls.settings().value().saver==saver&&g.events.fault());}
    for(unsigned fail=1;fail<=7;++fail){Graph g;CHECK(g.init());const auto saver=g.controls.settings().value().saver;g.load({0x81,1});g.dev.fail_at=g.dev.calls+fail;CHECK(g.batch()==Result::fault&&g.events.fault()&&g.controls.settings().value().saver==saver);const auto n=g.dev.calls;CHECK(g.step()==Result::fault&&g.dev.calls==n);}
    {Graph g;CHECK(g.init());const auto saver=g.controls.settings().value().saver;g.load({0x81,1});for(int i=0;i<6;++i)CHECK(g.step()==Result::pending);g.dev.registers[2]=9;CHECK(g.step()==Result::fault&&g.controls.settings().value().saver==saver);}
    {Graph g;CHECK(g.init());g.load({0x81,1});for(int i=0;i<5;++i)CHECK(g.step()==Result::pending);g.dev.registers[1]=8;CHECK(g.step()==Result::fault&&g.events.fault());}
    {Graph g;CHECK(g.init());g.load({0x81,1});for(int i=0;i<4;++i)CHECK(g.step()==Result::pending);g.events.detent(true);CHECK(g.step()==Result::fault&&g.events.fault());}
    {Graph g;CHECK(g.init());g.dev.count=11;CHECK(g.batch()==Result::fault);}
    {Graph g;CHECK(g.init());g.dev.registers[3]=0x40;CHECK(g.batch()==Result::fault);}
    {Graph g;CHECK(g.init());g.load({0x81,1,0x81,1,0x81,1,0x81,1,0x81,1});CHECK(g.batch()==Result::delivered&&g.dev.count==0);}
    {Graph g;CHECK(g.init());g.load({0x81});CHECK(g.batch()==Result::delivered);g.load({1});CHECK(g.batch()==Result::delivered);g.keys.invalidate();CHECK(g.events.fault()&&g.step()==Result::fault);}
    // Each pre/post observation can fail; no staged key becomes a UI action.
    for(unsigned phase=1;phase<=14;++phase)for(unsigned fault=0;fault<3;++fault){
        Graph g;CHECK(g.init());const auto saver=g.controls.settings().value().saver;
        g.load({0x81,1});const auto at=g.sample_calls+phase;
        if(fault==0)g.missing_at=at;else if(fault==1)g.backward_at=at;else {
            if(phase%2)continue; // late completion is measured during I/O, not between polls
            g.late_at=at;
        }
        CHECK(g.batch()==Result::fault&&g.events.fault()&&g.controls.settings().value().saver==saver);
        const auto calls=g.dev.calls;CHECK(g.step()==Result::fault&&g.dev.calls==calls);
        CHECK(g.messaging.activate(Network::meshcore)==Error::none);g.mc.incoming=true;
        CHECK(g.runtime.tick(1).receive_error==Error::none&&g.alert.requests==1);
    }
    {Graph g;CHECK(g.init());auto calls=g.dev.calls;
     CHECK(g.keys.poll_checked([&]() noexcept{return g.sample();},0)==Result::fault&&g.dev.calls==calls);}
    std::cout<<"Keyboard FIFO tests: detached, clean startup, verified dispatch, wake, config/status, invalid/duplicate edges, all 7 read faults, stale input, full FIFO, split edges and recovery inhibition passed\n";
    return EXIT_SUCCESS;
}
