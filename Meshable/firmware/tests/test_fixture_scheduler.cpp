#include "fixture_scheduler.hpp"
#include "mc_group_fixture.hpp"
#include <cstdlib>
#include <iostream>
using namespace dualmesh;
using namespace meshable::simulator;
#define CHECK(x) do{if(!(x)){std::cerr<<"CHECK failed: " #x " line "<<__LINE__<<'\n';std::abort();}}while(false)
int main(){
    using S=FixtureScheduler::State;wire::Frame frame{};CHECK(mc_group::encode(1,"F: x",frame)==mc_group::Status::accepted);
    FixtureScheduler gate(group_rule());FixtureScheduler::Attempt out{};out.id=99;const auto budget=gate.remaining();
    CHECK(!gate.schedule(frame,EmissionIntent::user,1,0,10,100));CHECK(gate.configure(group_profile(),0));
    CHECK(!gate.schedule(frame,static_cast<EmissionIntent>(255),1,0,10,100));
    CHECK(!gate.schedule(frame,EmissionIntent::user,UINT64_MAX,0,10,100));
    CHECK(!gate.schedule(frame,EmissionIntent::user,1,0,UINT64_MAX,100));
    CHECK(gate.schedule(frame,EmissionIntent::user,1,0,10,100));CHECK(!gate.schedule(frame,EmissionIntent::user,1,0,0,100));
    CHECK(gate.service(Network::meshcore,1,9,true,out)==S::waiting&&out.id==99&&gate.remaining()==budget);
    CHECK(gate.service(Network::meshcore,1,10,false,out)==S::waiting&&out.id==99);
    CHECK(gate.service(Network::meshcore,3,10,true,out)==S::stale&&out.id==99&&!gate.pending());
    CHECK(gate.schedule(frame,EmissionIntent::user,3,10,0,1));CHECK(gate.service(Network::meshcore,3,11,true,out)==S::expired&&out.id==99);
    CHECK(gate.schedule(frame,EmissionIntent::user,3,11,0,1)&&gate.cancel()&&!gate.cancel());
    std::uint64_t now=1000;const auto exact=model_lora_airtime_us({static_cast<std::uint16_t>(frame.length),8,125000,7,1,false,true,false});CHECK(exact);
    for(auto intent:{EmissionIntent::user,EmissionIntent::ack,EmissionIntent::relay,EmissionIntent::timer}){
        auto mutable_frame=frame;CHECK(gate.schedule(mutable_frame,intent,3,now,0,100));mutable_frame.bytes.fill(0);const auto before=gate.remaining();
        CHECK(gate.service(Network::meshcore,3,now,true,out)==S::admitted&&out.frame.bytes==frame.bytes&&out.frame.length==frame.length&&out.intent==intent&&gate.remaining()==before-*exact);
        CHECK(gate.service(Network::meshcore,3,now,true,out)==S::idle);
        CHECK(gate.schedule(frame,intent,3,now,0,100));CHECK(gate.service(Network::meshcore,3,now,true,out)==S::rejected&&!gate.pending());now+=*exact;
    }
    CHECK(gate.schedule(frame,EmissionIntent::user,3,now,0,100));CHECK(gate.service(Network::meshtastic,3,now,true,out)==S::stale);
    CHECK(gate.schedule(frame,EmissionIntent::user,3,now,0,100));CHECK(gate.configure(group_profile(),now)&&!gate.pending());
    CHECK(gate.service(Network::meshcore,3,now-1,true,out)==S::rejected&&!gate.configure(group_profile(),now));
    std::cout<<"Exact owned frame, all four synthetic labels, one-shot charge, no retry, stale/cancel/expiry/rollback passed\n";
}
