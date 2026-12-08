#include "../native-idf/main/idf_prepared_sd_platform.hpp"
#include <cstdlib>
#include <iostream>
using namespace meshable::native_sd;
using namespace meshable::pager_bus;
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed line "<<__LINE__<<'\n';return EXIT_FAILURE;}}while(false)
struct Owner final:PreparedSdOwner {
    PreparedSdConditions evidence{7,12,1,true,true,true,true,true,true,true};
    bool held{},allow{true},release_ok{true},inhibited{};SpiGate* during_finish{};unsigned claims{},snapshots{},finishes{},faults{},change_at{};
    bool claim_prepared(std::uint64_t g)noexcept override{++claims;if(!allow||held||g!=evidence.generation)return false;held=true;return true;}
    PreparedSdConditions snapshot()noexcept override{if(++snapshots==change_at)++evidence.edge_epoch;return evidence;}
    bool finish_prepared(std::uint64_t g,std::uint64_t e)noexcept override{++finishes;if(!held||!release_ok||g!=evidence.generation||e!=evidence.edge_epoch)return false;held=false;if(during_finish)during_finish->radio_pending(true);return true;}
    void latch_recovery()noexcept override{++faults;inhibited=true;}
};
struct Fixture {
    FakeI2cDevice dev;Owner owner;
    IdfSdDetect detector{&dev,IdfSdDetect::ActiveLevel::low};
    IdfPreparedSdPlatform platform{owner,detector};
    SpiGate gate;IdfOfflineSdBoard board{platform};IdfSdSession session{board,gate};
    Fixture(){dev.registers[7]=4;}
};
int main(){
    using S=IdfPreparedSdPlatform::State;
    IdfPreparedSdPlatform detached;CHECK(!detached.claim(7)&&!detached.observe().valid(7));
    {Fixture f;f.owner.allow=false;CHECK(!f.session.acquire(7)&&!f.owner.held&&!f.dev.calls&&f.gate.may_suspend());}
    {Fixture f;CHECK(f.session.acquire(7)&&f.owner.held&&f.platform.state()==S::held&&f.dev.calls>0);
     CHECK(f.session.inspect(7).result==meshable::pager_storage::LayoutResult::unknown);
     CHECK(f.session.release(7)&&f.platform.state()==S::closed&&!f.owner.held&&f.owner.finishes==1&&!f.owner.faults&&f.gate.may_suspend());
     CHECK(!f.gate.begin(SpiClient::sd,16,16,1,100,7).id);CHECK(f.gate.begin(SpiClient::display,16,16,1,100).id);}
    {Fixture f;f.owner.evidence.continuity=false;CHECK(!f.session.acquire(7)&&f.owner.held&&f.owner.faults==1&&!f.dev.calls&&f.gate.faulted());}
    {Fixture f;f.owner.evidence.sole_i2c=false;CHECK(!f.session.acquire(7)&&f.owner.held&&f.owner.faults==1&&!f.dev.calls);}
    {Fixture f;f.owner.change_at=3;CHECK(!f.session.acquire(7)&&f.owner.held&&f.owner.faults==1&&f.dev.calls==5);}
    {Fixture f;CHECK(f.session.acquire(7));++f.owner.evidence.edge_epoch;CHECK(!f.session.valid(7)&&f.owner.held&&f.owner.faults==1&&f.gate.faulted());}
    {Fixture f;CHECK(f.session.acquire(7));f.dev.registers[1]=4;CHECK(!f.session.valid(7)&&f.owner.held&&f.owner.faults==1);}
    {Fixture f;CHECK(f.session.acquire(7));f.owner.evidence.authorized=false;CHECK(!f.session.release(7)&&f.owner.held&&!f.owner.finishes&&f.owner.faults==1);}
    {Fixture f;CHECK(f.session.acquire(7));f.owner.evidence.now_us=0;CHECK(!f.session.valid(7)&&f.owner.held&&f.owner.faults==1);}
    {Fixture f;CHECK(f.session.acquire(7));f.owner.change_at=f.owner.snapshots+3;CHECK(!f.session.valid(7)&&f.owner.held&&f.owner.faults==1);}
    {Fixture f;CHECK(f.session.acquire(7));f.owner.release_ok=false;CHECK(!f.session.release(7)&&f.owner.held&&f.owner.finishes==1&&f.owner.faults==1&&f.gate.faulted());}
    {Fixture f;CHECK(f.session.acquire(7));f.dev.fail_at=f.dev.calls+1;CHECK(!f.session.valid(7)&&f.owner.held&&f.owner.faults==1);const auto n=f.dev.calls;CHECK(!f.platform.observe().valid(7)&&f.dev.calls==n);}
    // The final gate release may fail after the electrical finish returned
    // success. Recovery must reach the owner even from closed, exactly once.
    {Fixture f;CHECK(f.session.acquire(7));f.owner.during_finish=&f.gate;
     CHECK(!f.session.release(7)&&!f.owner.held&&f.owner.finishes==1);
     CHECK(f.session.state()==IdfSdSession::State::fault&&f.session.stage()==IdfSdSession::Stage::gate_release);
     CHECK(f.board.state()==IdfOfflineSdBoard::State::fault&&f.board.stage()==IdfOfflineSdBoard::Stage::closed);
     CHECK(f.platform.state()==S::fault&&f.owner.inhibited&&f.owner.faults==1);
     f.gate.radio_pending(false);CHECK(f.gate.faulted()&&!f.gate.may_suspend()&&!f.gate.begin(SpiClient::radio,1,1,1,10).id);
     f.board.recovery_required();f.platform.latch_recovery();CHECK(!f.session.release(7)&&f.owner.faults==1);}
    return EXIT_SUCCESS;
}
