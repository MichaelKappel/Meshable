#include "dualmesh/messaging.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
using namespace dualmesh;
#define CHECK(x) do { if(!(x)){std::cerr << "Failed: " #x << " at " << __LINE__ << '\n';std::exit(1);} }while(false)
struct Fake final:IProtocol {
public:
    // Explicit synthetic admission: this adapter cannot emit RF.
    std::uint32_t tx_epoch() const noexcept override { return epoch; }
    Error admit_tx(const Message&) noexcept override { if (revoke_on_admit) ++epoch; return next_admit; }
    void tx_uncertain() noexcept override { ++uncertainties; if (revoke_on_fault) epoch=0; }
    std::uint32_t epoch{1}; unsigned uncertainties{};
    bool revoke_on_admit{}, revoke_on_fault{}; Error next_admit{Error::none};

    explicit Fake(Network n,int& owners):n(n),owners(owners){}
    Network n; int& owners; bool fail_start{},partial_start{},fail_stop{},running{},fail_send{}; unsigned sends{},starts{},stops{}; Error next_submit{Error::none}; std::uint32_t last_id{};
    Network network() const noexcept override{return n;}
    bool start() noexcept override{CHECK(owners==0);++starts;if(fail_start && !partial_start)return false;running=true;++owners;return !fail_start;}
    bool stop() noexcept override{++stops;if(fail_stop)return false;if(running){running=false;--owners;}return true;}
    ServiceState next_service{ServiceState::idle}; DecodedMessage next_decoded{};
    ServiceState service(DecodedMessage& d) noexcept override {d=next_decoded;return next_service;} // synthetic adapter
    Error submit(const Message& m) noexcept override{CHECK(running && m.network==n);++sends;last_id=m.id;if(next_submit!=Error::none){auto e=next_submit;next_submit=Error::none;return e;}return fail_send?Error::transport:Error::none;}
};
int main(){
    // All accepted lengths canonicalize the complete tail, including aliased views.
    FixedText<max_text> field{};
    for(std::size_t n=1;n<=max_text;++n){
        CHECK(field.assign(std::string(max_text,'x')));
        CHECK(field.assign(field.view().substr(max_text-n)));
        CHECK(field.length==n && field.view()==std::string(n,'x'));
        for(std::size_t i=n;i<max_text;++i) CHECK(field.bytes[i]==0);
    }
    CHECK(field.assign("longer label"));
    CHECK(field.assign(field.view().substr(7)) && field.view()=="label");
    const auto snapshot=field;
    CHECK(!field.assign("") && !field.assign(std::string(max_text+1,'a')) && !field.assign(std::string("a\0b",3)));
    CHECK(field.length==snapshot.length && field.bytes==snapshot.bytes);
    // Malformed raw metadata must not create an out-of-bounds view.
    for (auto bad : {max_text+1, static_cast<std::size_t>(-1)}) {
        field.length=bad;
        CHECK(field.view().empty() && !field.valid_nonempty());
    }
    field.length=0; CHECK(field.view().empty() && !field.valid_nonempty());
    CHECK(field.assign(std::string(max_text,'x')) && field.valid_nonempty());
    for (std::size_t i=0;i<max_text;++i) {
        field.bytes[i]=0; CHECK(!field.valid_nonempty()); field.bytes[i]='x';
    }
    int owners=0; Fake mt(Network::meshtastic,owners),mc(Network::meshcore,owners);
    {
        MessagingService s(mt,mc); CHECK(s.activate(Network::meshcore)==Error::none);
        mc.next_decoded.sender.bytes.fill('s'); mc.next_decoded.sender.length=1;
        mc.next_decoded.text.bytes.fill('t'); mc.next_decoded.text.length=2;
        mc.next_service=ServiceState::received;
        Network source=Network::meshtastic; DecodedMessage d{};
        CHECK(s.service_active(source,d)==ServiceState::received && source==Network::meshcore);
        CHECK(d.sender.view()=="s" && d.text.view()=="tt");
        for(std::size_t i=1;i<max_address;++i) CHECK(d.sender.bytes[i]==0);
        for(std::size_t i=2;i<max_text;++i) CHECK(d.text.bytes[i]==0);
        mc.next_service=ServiceState::idle;
        CHECK(s.shutdown()==Error::none);
    }
    // Every malformed sender/body position faults and leaves caller outputs intact.
    for (bool sender : {false,true}) {
        const auto cap=sender?max_address:max_text;
        for (std::size_t which=0;which<cap+3;++which) {
            MessagingService s(mt,mc);
            CHECK(s.activate(Network::meshcore)==Error::none);
            mc.next_decoded.sender.assign(std::string(max_address,'a'));
            mc.next_decoded.text.assign(std::string(max_text,'b'));
            auto corrupt=[&](auto& f){
                if(which<cap) f.bytes[which]=0;
                else f.length=which==cap?0:which==cap+1?cap+1:static_cast<std::size_t>(-1);
            };
            if(sender) corrupt(mc.next_decoded.sender); else corrupt(mc.next_decoded.text);
            mc.next_service=ServiceState::received;
            Network source=Network::meshtastic; DecodedMessage d{};
            CHECK(d.sender.assign("unchanged") && d.text.assign("previous"));
            const auto before=mc.uncertainties;
            CHECK(s.service_active(source,d)==ServiceState::fault);
            CHECK(source==Network::meshtastic && d.sender.view()=="unchanged" && d.text.view()=="previous");
            CHECK(mc.uncertainties==before+1 && !s.online() && owners==0);
        }
    }
    mc.next_service=ServiceState::idle;
    {
        MessagingService s(mt,mc); Outcome o{};
        CHECK(!s.pump(o)); CHECK(s.enqueue(Network::meshcore,"","hi").error==Error::invalid);
        CHECK(s.enqueue(Network::meshcore,"a",std::string(161,'x')).error==Error::invalid);
        CHECK(s.enqueue(static_cast<Network>(9),"a","b").error==Error::invalid);
        CHECK(s.enqueue(Network::meshcore,"a",std::string("a\0b",3)).error==Error::invalid);
        auto a=s.enqueue(Network::meshcore,"a","first"),b=s.enqueue(Network::meshtastic,"b","second");
        CHECK(a.error==Error::none && b.error==Error::none && a.id!=b.id);
        CHECK(s.activate(Network::meshtastic)==Error::none && owners==1);
        CHECK(s.activate(Network::meshtastic)==Error::none && owners==1);
        CHECK(s.pump(o) && o.id==b.id && o.delivery==Delivery::submitted);
        CHECK(!s.pump(o) && s.pending()==1);
        mc.fail_start=true; CHECK(s.activate(Network::meshcore)==Error::transport && !s.online() && owners==0);
        mc.fail_start=false; CHECK(s.activate(Network::meshcore)==Error::none && owners==1);
        mc.fail_send=true; CHECK(s.pump(o) && o.id==a.id && o.delivery==Delivery::failed);
        for(std::size_t i=0;i<queue_capacity;i++) CHECK(s.enqueue(Network::meshcore,"a","m").error==Error::none);
        CHECK(s.enqueue(Network::meshcore,"a","overflow").error==Error::full);
        CHECK(s.pending()==queue_capacity);
        CHECK(s.pending(Network::meshcore)==queue_capacity);
        CHECK(s.pending(Network::meshtastic)==0);
        CHECK(!s.cancel(a.id) && !s.cancel(0));
        // Full queue: cancel the second pending item, preserve FIFO and reclaim capacity.
        CHECK(s.cancel(b.id+2));
        CHECK(!s.cancel(b.id+2) && s.pending()==queue_capacity-1);
        auto last=s.enqueue(Network::meshtastic,"a","replacement");
        CHECK(last.error==Error::none && s.pending(Network::meshtastic)==1);
        mc.fail_send=false;
        CHECK(s.pump(o) && o.id==b.id+1);
        CHECK(s.pump(o) && o.id==b.id+3);
        CHECK(s.cancel(last.id) && s.pending(Network::meshtastic)==0);
    }
    CHECK(owners==0);
    {
        MessagingService s(mt,mc); Outcome out{};
        auto queued=s.enqueue(Network::meshtastic,"a","preserve");
        auto other=s.enqueue(Network::meshcore,"b","preserve too");
        CHECK(s.activate(Network::meshtastic)==Error::none);
        mt.fail_stop=true;
        const auto starts=mc.starts, stops=mt.stops, sends=mt.sends;
        CHECK(s.activate(Network::meshcore)==Error::transport);
        CHECK(!s.online() && s.release_pending() && owners==1 && mt.running);
        CHECK(mc.starts==starts && mt.stops==stops+1);
        CHECK(s.activate(Network::meshtastic)==Error::transport);
        CHECK(s.activate(Network::meshcore)==Error::transport);
        CHECK(!s.pump(out) && mt.sends==sends && s.pending()==2);
        CHECK(mt.stops==stops+1 && mc.starts==starts);
        CHECK(s.shutdown()==Error::transport && s.release_pending() && owners==1);
        mt.fail_stop=false;
        CHECK(s.shutdown()==Error::none && !s.release_pending() && !s.online() && owners==0);
        CHECK(s.shutdown()==Error::none);
        CHECK(s.activate(Network::meshtastic)==Error::none);
        CHECK(s.pump(out) && out.id==queued.id);
        CHECK(s.activate(Network::meshcore)==Error::none);
        CHECK(s.pump(out) && out.id==other.id);
        CHECK(s.shutdown()==Error::none && owners==0);
    }
    {
        MessagingService s(mt,mc); Outcome out{};
        mc.fail_start=true; mc.partial_start=true; mc.fail_stop=true;
        auto queued=s.enqueue(Network::meshcore,"a","pending");
        const auto starts=mt.starts;
        CHECK(s.activate(Network::meshcore)==Error::transport);
        CHECK(s.release_pending() && !s.online() && owners==1 && mc.running);
        CHECK(s.activate(Network::meshtastic)==Error::transport && mt.starts==starts);
        CHECK(!s.pump(out) && s.pending()==1);
        mc.fail_stop=false;
        CHECK(s.shutdown()==Error::none && !s.release_pending() && owners==0);
        // Failed start with a partial lease that can be cleaned up immediately.
        CHECK(s.activate(Network::meshcore)==Error::transport && !s.release_pending() && owners==0);
        mc.fail_start=false; mc.partial_start=false;
        CHECK(s.activate(Network::meshcore)==Error::none);
        CHECK(s.pump(out) && out.id==queued.id);
        CHECK(s.shutdown()==Error::none);
    }
    CHECK(owners==0);
    {
        MessagingService s(mt,mc); Outcome out{};
        CHECK(!s.last_attempt());
        auto first=s.enqueue(Network::meshcore,"p","first");
        auto other=s.enqueue(Network::meshtastic,"p","other");
        auto second=s.enqueue(Network::meshcore,"p","second");
        CHECK(s.activate(Network::meshcore)==Error::none);
        for(int i=0;i<3;++i){
            mc.next_submit=Error::busy;
            CHECK(s.pump_step(out)==PumpState::deferred && out.id==first.id && out.delivery==Delivery::deferred && out.error==Error::busy);
            CHECK(s.pending()==3 && mc.last_id==first.id && s.online() && s.last_attempt()->id==first.id);
        }
        // Busy means not accepted; cancellation is safe and does not submit the next item.
        CHECK(s.cancel(first.id)&&s.pending()==2);
        mc.next_submit=Error::busy;CHECK(!s.pump(out)&&out.id==second.id&&s.pending()==2);
        mc.next_submit=Error::uncertain;mc.fail_stop=true;
        CHECK(s.pump_step(out)==PumpState::completed&&out.id==second.id&&out.delivery==Delivery::uncertain&&out.error==Error::uncertain);
        CHECK(!s.cancel(second.id)&&s.pending()==1&&s.release_pending()&&!s.online()&&owners==1);
        const auto sent=mc.sends;
        CHECK(s.pump_step(out)==PumpState::idle&&out.id==second.id&&mc.sends==sent);
        CHECK(s.activate(Network::meshtastic)==Error::transport);
        mc.fail_stop=false;CHECK(s.shutdown()==Error::none&&owners==0);
        CHECK(s.activate(Network::meshtastic)==Error::none&&s.pump(out)&&out.id==other.id&&out.delivery==Delivery::submitted);
        CHECK(s.activate(Network::meshcore)==Error::none&&!s.pump(out)&&mc.sends==sent);
        // Invalid adapter results are uncertain, not successful or retriable.
        auto invalid=s.enqueue(Network::meshcore,"p","invalid");
        mc.next_submit=static_cast<Error>(255);
        CHECK(s.pump_step(out)==PumpState::completed&&out.id==invalid.id&&out.delivery==Delivery::uncertain&&out.error==Error::uncertain);
        CHECK(!s.online()&&!s.release_pending()&&owners==0&&s.pending()==0);
        CHECK(s.last_attempt()->id==invalid.id);
        CHECK(s.activate(Network::meshcore)==Error::none);
        auto retriable=s.enqueue(Network::meshcore,"p","deferred then accepted");
        mc.next_submit=Error::busy;CHECK(s.pump_step(out)==PumpState::deferred);
        CHECK(s.pump_step(out)==PumpState::completed&&out.id==retriable.id&&out.delivery==Delivery::submitted&&s.pending()==0);
    }
    CHECK(owners==0);
    // Independent synthetic adapters whose authorization really disarms on fault.
    {
        Fake a(Network::meshtastic,owners), b(Network::meshcore,owners);
        a.revoke_on_fault=true; b.revoke_on_fault=true;
        MessagingService s(a,b); Outcome out{};
        auto old=s.enqueue(Network::meshtastic,"p","old");
        auto other=s.enqueue(Network::meshcore,"p","other");
        a.fail_start=true; a.partial_start=true; a.fail_stop=true;
        CHECK(s.activate(Network::meshtastic)==Error::transport && a.epoch==0);
        CHECK(a.uncertainties==2 && s.release_pending() && owners==1);
        CHECK(s.shutdown()==Error::transport && a.uncertainties==2);
        a.fail_stop=false; a.fail_start=false;
        CHECK(s.shutdown()==Error::none && owners==0);
        a.epoch=2; CHECK(s.activate(Network::meshtastic)==Error::none);
        CHECK(s.pump_step(out)==PumpState::completed && out.id==old.id && out.delivery==Delivery::failed && a.sends==0);
        auto stale=s.enqueue(Network::meshtastic,"p","revoked busy");
        a.revoke_on_admit=true; a.next_admit=Error::busy;
        CHECK(s.pump_step(out)==PumpState::completed && out.id==stale.id && out.error==Error::invalid && a.sends==0);
        a.revoke_on_admit=false; a.next_admit=Error::none;
        auto pending=s.enqueue(Network::meshtastic,"p","failed release");
        a.fail_stop=true; CHECK(s.activate(Network::meshcore)==Error::transport && a.epoch==0 && a.uncertainties==3);
        CHECK(b.starts==0 && s.release_pending());
        a.fail_stop=false; CHECK(s.shutdown()==Error::none);
        a.epoch=4; CHECK(s.activate(Network::meshtastic)==Error::none);
        CHECK(s.pump_step(out)==PumpState::completed && out.id==pending.id && out.delivery==Delivery::failed && a.sends==0);
        CHECK(s.activate(Network::meshcore)==Error::none);
        CHECK(s.pump_step(out)==PumpState::completed && out.id==other.id && out.delivery==Delivery::submitted && b.sends==1);
        // Uncertain admission must never be downgraded by a concurrent epoch change.
        auto uncertain=s.enqueue(Network::meshcore,"p","uncertain");
        b.revoke_on_admit=true; b.next_admit=Error::uncertain;
        CHECK(s.pump_step(out)==PumpState::completed && out.id==uncertain.id && out.delivery==Delivery::uncertain);
        CHECK(b.epoch==0 && b.uncertainties==1 && b.sends==1 && !s.online());
    }
    CHECK(owners==0); std::cout<<"Messaging contract checks passed\n";
}
