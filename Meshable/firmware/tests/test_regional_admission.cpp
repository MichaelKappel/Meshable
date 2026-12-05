#include "dualmesh/regional_admission.hpp"
#include "dualmesh/lora_airtime.hpp"
#include <cstdlib>
#include <iostream>
using namespace dualmesh;
#define CHECK(x) do { if(!(x)){std::cerr<<"Failed " #x <<" line "<<__LINE__<<'\n';return 1;} }while(false)
struct Fake final : IProtocol {
    SyntheticRegionalAdmission* gate{}; unsigned sent{}, serviced{}; Network n; bool ambiguous{}, fail_stop{};
    explicit Fake(Network network):n(network){}
    Network network() const noexcept override{return n;}
    bool start() noexcept override{return true;}
    bool stop() noexcept override{return !fail_stop;}
    std::uint32_t tx_epoch() const noexcept override{return gate?gate->epoch():0;}
    Error admit_tx(const Message& m) noexcept override{return gate?gate->admit(m.tx_epoch,m.network,10,true):Error::invalid;}
    Error submit(const Message&) noexcept override{++sent;return ambiguous?Error::uncertain:Error::none;}
    void tx_uncertain() noexcept override { if(gate)gate->uncertain(); }
    ServiceState service(DecodedMessage& m) noexcept override{++serviced;m.sender.assign("peer");m.text.assign("rx");return ServiceState::received;}
};
int main(){
    CHECK(model_lora_airtime_us({33,8,125000,12,1,false,true,true})==1810432);
    CHECK(model_lora_airtime_us({33,8,125000,7,1,false,true,false})==71936);
    CHECK(model_lora_airtime_us({24,8,125000,10,1,false,true,false})==370688);
    CHECK(model_lora_airtime_us({235,8,500000,8,1,false,true,false})==163968);
    CHECK(model_lora_airtime_us({40,16,250000,11,1,false,true,false})==559104);
    CHECK(model_lora_airtime_us({40,16,500000,11,4,false,true,false})==377856);
    CHECK(!model_lora_airtime_us({33,8,125000,12,1,false,true,false}));
    CHECK(!model_lora_airtime_us({33,8,125000,5,1,false,true,false}));
    CHECK(!model_lora_airtime_us({33,8,0,7,1,false,true,false}));
    // Deliberately fictitious units/band, not a radio plan.
    SyntheticRadioRule r{1,2,3,4,5,6,7,Network::meshcore,1000,2000,200,20,30,1000,1200,true};
    SyntheticRadioProfile p{1,2,3,4,5,6,7,Network::meshcore,1100,200,200,1000,300,100,true,true};
    SyntheticRegionalAdmission gate(r); CHECK(!gate.arm()); CHECK(gate.configure(p)); CHECK(gate.arm());
    auto epoch=gate.epoch(); CHECK(gate.admit(epoch,Network::meshcore,21,true)==Error::invalid);
    CHECK(gate.admit(epoch,Network::meshcore,10,false)==Error::invalid);
    auto bad=p; bad.center_hz=1099; CHECK(!gate.configure(bad)); CHECK(!gate.arm());
    bad=p; bad.center_hz=UINT64_MAX; CHECK(!gate.configure(bad));
    bad=p; bad.hardware=99; CHECK(!gate.configure(bad));
    bad=p; bad.rule_revision=3; CHECK(!gate.configure(bad));
    bad=p; bad.occupied_evidence=false; CHECK(!gate.configure(bad));
    bad=p; bad.gain_mdbi=301; CHECK(!gate.configure(bad));
    bad=p; bad.jurisdiction=0; CHECK(!gate.configure(bad));
    CHECK(gate.configure(p)); CHECK(gate.arm()); CHECK(gate.admit(epoch,Network::meshcore,10,true)==Error::invalid);
    Fake mc(Network::meshcore), mt(Network::meshtastic); MessagingService service(mc,mt); Outcome out{};
    CHECK(service.activate(Network::meshcore)==Error::none);
    CHECK(service.enqueue(Network::meshcore,"peer","unset").error==Error::none);
    mc.gate=&gate; CHECK(service.pump(out)&&out.delivery==Delivery::failed&&mc.sent==0);
    CHECK(service.enqueue(Network::meshcore,"peer","stale").error==Error::none);
    CHECK(gate.configure(p)); CHECK(gate.arm()); CHECK(service.pump(out)&&out.delivery==Delivery::failed&&mc.sent==0);
    for(unsigned i=0;i<3;i++){CHECK(service.enqueue(Network::meshcore,"peer","new").error==Error::none);CHECK(service.pump(out)&&out.delivery==Delivery::submitted);}
    CHECK(gate.remaining()==0); CHECK(service.enqueue(Network::meshcore,"peer","exhausted").error==Error::none);
    CHECK(service.pump(out)&&out.delivery==Delivery::failed&&mc.sent==3);
    CHECK(gate.configure(p)); CHECK(gate.arm()); CHECK(gate.remaining()==0);
    gate.uncertain(); CHECK(!gate.arm()); CHECK(gate.configure(p)); CHECK(!gate.arm());
    Network n{}; DecodedMessage decoded{}; CHECK(service.service_active(n,decoded)==ServiceState::received&&decoded.text.view()=="rx");
    CHECK(service.pending()==0); CHECK(service.shutdown()==Error::none);
    SyntheticRegionalAdmission fresh(r); CHECK(fresh.configure(p)); CHECK(fresh.arm()); mc.gate=&fresh;
    CHECK(service.activate(Network::meshcore)==Error::none);
    CHECK(service.enqueue(Network::meshcore,"peer","ambiguous").error==Error::none);
    CHECK(service.enqueue(Network::meshcore,"peer","no replay").error==Error::none);
    mc.ambiguous=true; mc.fail_stop=true; CHECK(service.pump(out)&&out.delivery==Delivery::uncertain);
    CHECK(service.release_pending()&&!fresh.arm()&&service.pending()==1);
    CHECK(service.activate(Network::meshtastic)==Error::transport);
    mc.fail_stop=false; mc.ambiguous=false; CHECK(service.shutdown()==Error::none);
    CHECK(service.activate(Network::meshcore)==Error::none); CHECK(service.pump(out)&&out.delivery==Delivery::failed);
    CHECK(service.pending()==0); CHECK(service.shutdown()==Error::none);
}
