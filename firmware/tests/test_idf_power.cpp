#include "../native-idf/main/idf_power.hpp"
#include "prepared_i2c_fixture.hpp"
#include <cstdlib>
#include <iostream>
using namespace meshable;
using namespace pager_monitor;
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return EXIT_FAILURE;}}while(false)
struct Graph {
    FakeI2cDevice charger,gauge;
    FakePreparedI2c owner;pager_bus::IdfPower port;
    Monitor monitor{port,port};
    Graph(){owner.handles={&charger,&gauge,nullptr};using namespace pager_gauge;charger.power_registers=gauge.power_registers=true;
        charger.power_words[pager_power::identity_register]=2;charger.power_words[pager_power::current_register]=pager_power::candidate_code;
        gauge.power_words[battery_status]=8;gauge.power_words[operation_status]=0x20;gauge.power_words[voltage]=3900;
        gauge.power_words[current]=0xff9c;gauge.power_words[temperature]=2981;gauge.power_words[remaining]=750;
        gauge.power_words[full]=1500;gauge.power_words[soc]=50;gauge.power_words[time_empty]=420;gauge.power_words[time_full]=0xffff;}
    unsigned calls()const{return charger.calls+gauge.calls;}
    Poll cycle(Millis now){for(unsigned i=0;i<15;++i){auto before=calls();auto r=monitor.poll(now);if(calls()-before>1)std::abort();if(r!=Poll::sampling)return r;}return Poll::sampling;}
};
int main(){
    {Graph g;CHECK(g.cycle(0)==Poll::unavailable&&g.calls()==0&&!g.monitor.view(0).battery);CHECK(!g.port.attach(g.owner,&g.charger,&g.charger));
     CHECK(g.port.attach(g.owner,&g.charger,&g.gauge));std::uint8_t lo=17,hi=19;
     CHECK(!g.port.read(0xff,lo)&&lo==17&&!g.port.read(0xff,lo,hi)&&lo==17&&hi==19&&!g.port.write(pager_power::control_register,0)&&g.calls()==0);
     for(unsigned i=0;i<15;++i){CHECK(g.monitor.poll(1000+i)==(i==14?Poll::sampled:Poll::sampling));CHECK(g.calls()==i+1);
         CHECK(g.monitor.view(1000+i).battery.has_value()==(i==14));}
     const auto v=g.monitor.view(1014);CHECK(g.charger.calls==3&&g.gauge.calls==12&&v.battery->milliamps==-100&&v.battery->percent==50&&v.charger_state==State::fresh);}
    // Inject failure at every SDK call. Shared transport fault prevents
    // subsequent device transactions, even after detach/reattach.
    for(unsigned fail=1;fail<=15;++fail){Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge));
        if(fail<=3)g.charger.fail_at=fail;else g.gauge.fail_at=fail-3;
        CHECK(g.cycle(0)==Poll::unavailable&&g.calls()==fail);auto v=g.monitor.view(0);CHECK(!v.battery&&v.gauge_error==pager_gauge::Error::io);
        CHECK(v.charger_state==State::failed&&g.owner.losses==1);g.port.detach();CHECK(!g.port.attach(g.owner,&g.charger,&g.gauge));
        CHECK(g.cycle(1000)==Poll::unavailable&&g.calls()==fail&&!g.monitor.view(1000).battery);}
    {Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge));CHECK(g.monitor.poll(0)==Poll::sampling);auto n=g.calls();
     CHECK(g.monitor.poll(1000)==Poll::timed_out&&g.calls()==n&&!g.monitor.view(1000).battery);g.monitor.invalidate_clock();CHECK(g.monitor.poll(1001)==Poll::clock_error&&g.calls()==n);}
    // Refuse unknown/zero/mismatched initial preparation and exact handle aliases.
    {Graph g;g.owner.unknown=true;CHECK(!g.port.attach(g.owner,&g.charger,&g.gauge));g.owner.unknown=false;
     g.owner.epoch=0;CHECK(!g.port.attach(g.owner,&g.charger,&g.gauge));g.owner.epoch=1;
     FakeI2cDevice alien;CHECK(!g.port.attach(g.owner,&g.charger,&alien)&&g.calls()==0);}
    for(unsigned phase=1;phase<=15;++phase)for(unsigned mode=0;mode<2;++mode){
        Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge));
        g.owner.change_at=phase;if(mode)g.owner.changed_handle=&g.gauge;
        CHECK(g.cycle(0)==Poll::unavailable&&g.calls()==phase&&g.owner.losses==1);
        CHECK(!g.monitor.view(0).battery&&g.monitor.view(0).charger_state==State::failed);
        g.owner.change_at=0;g.owner.latched=false; // even erroneous external restoration cannot resurrect this graph
        CHECK(g.monitor.poll(1)==Poll::unavailable&&g.calls()==phase&&g.owner.losses==1);
    }
    // Loss after an otherwise successful complete capture must immediately
    // suppress cached battery and charger observations, even before next poll.
    {Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge)&&g.cycle(0)==Poll::sampled);
     CHECK(g.monitor.view(1).battery);++g.owner.epoch;
     CHECK(!g.monitor.view(2).battery&&g.monitor.view(2).charger_state==State::failed);
     CHECK(g.monitor.poll(3)==Poll::unavailable&&g.calls()==15);}
    {Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge)&&g.cycle(0)==Poll::sampled);
     g.port.detach();CHECK(!g.monitor.view(1).battery&&!g.port.attach(g.owner,&g.charger,&g.gauge));}
    {Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge));std::uint8_t lo=17,hi=19;
     g.owner.change_at=1;CHECK(!g.port.read(pager_gauge::voltage,lo,hi)&&lo==17&&hi==19&&g.calls()==1);}
    {Graph g;CHECK(g.port.attach(g.owner,&g.charger,&g.gauge));
     CHECK(g.monitor.poll_checked(0,[&]() -> std::optional<Millis>{g.owner.unknown=true;return 1;})==Poll::unavailable);
     CHECK(!g.monitor.view(1).battery&&g.calls()==1);}
    std::cout<<"Native I2C power SDK-stub contract: read-only bounded sample, all 15 failure positions, timeout and sticky transport quarantine\n";
    return EXIT_SUCCESS;
}
