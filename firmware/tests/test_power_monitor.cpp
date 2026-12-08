#include "../boards/lilygo/tlora-pager-lr1121/power/power_monitor.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace meshable;
using namespace pager_monitor;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed: " #x << " at " << __LINE__ << '\n'; return EXIT_FAILURE; } } while (false)
class Charger final : public pager_power::RegisterIo {
public:
    unsigned reads{}, writes{};
    bool fail{};
    std::uint8_t current{pager_power::candidate_code};
    bool read(std::uint8_t reg, std::uint8_t& value) noexcept override {
        ++reads;
        if (fail) return false;
        value = reg == pager_power::identity_register ? 2 :
                reg == pager_power::current_register ? current : 0;
        return true;
    }
    bool write(std::uint8_t, std::uint8_t) noexcept override { ++writes; return false; }
};
class Gauge final : public pager_gauge::WordReader {
public:
    std::array<std::uint16_t,256> regs{};
    unsigned reads{};
    bool fail{};
    Gauge() { using namespace pager_gauge; regs[battery_status]=8; regs[operation_status]=0x20;
        regs[voltage]=3900; regs[current]=0xff9c; regs[temperature]=2981;
        regs[remaining]=750; regs[full]=1500; regs[soc]=50;
        regs[time_empty]=420; regs[time_full]=0xffff; }
    bool read(std::uint8_t cmd, std::uint8_t& lo, std::uint8_t& hi) noexcept override {
        ++reads; if (fail) return false;
        lo=static_cast<std::uint8_t>(regs[cmd]); hi=static_cast<std::uint8_t>(regs[cmd]>>8U); return true;
    }
};
// Drive a bounded capture at one synthetic instant; check per-step read limit.
static Poll capture(Monitor& m,Charger& c,Gauge& g,Millis now){
    for(unsigned i=0;i<15;++i){auto before=c.reads+g.reads;auto r=m.poll(now);if(c.reads+g.reads-before>1)std::abort();if(r!=Poll::sampling)return r;}
    return Poll::sampling;
}
int main() {
    Charger c; Gauge g; Monitor m(c,g);
    CHECK(m.view(0).gauge_state==State::unpolled && !m.view(0).battery);
    CHECK(capture(m,c,g,0)==Poll::sampled && c.reads==3 && g.reads==12);
    auto v=m.view(0);
    CHECK(v.gauge_state==State::fresh && v.charger_state==State::fresh && v.battery && v.battery->percent==50);
    CHECK(v.flow()==Flow::out_of_battery && !v.gauge_error && c.writes==0);
    for (Millis i=1;i<poll_interval_ms;++i) CHECK(m.poll(i)==Poll::not_due);
    CHECK(c.reads==3 && g.reads==12);
    CHECK(m.view(freshness_ms-1).battery);
    v=m.view(freshness_ms); CHECK(v.gauge_state==State::stale && v.charger_state==State::stale && !v.battery && !v.flow() && !v.charger_observation);
    g.fail=true; CHECK(capture(m,c,g,6000)==Poll::sampled); v=m.view(6000);
    CHECK(v.gauge_state==State::failed && v.gauge_error==pager_gauge::Error::io && !v.battery && v.charger_state==State::fresh);
    g.fail=false; c.fail=true; g.regs[pager_gauge::current]=640;
    CHECK(capture(m,c,g,7000)==Poll::sampled); v=m.view(7000);
    CHECK(v.charger_state==State::failed && v.charger_observation==pager_power::Result::io_error && v.flow()==Flow::into_battery);
    c.fail=false; c.current=32; g.regs[pager_gauge::current]=0;
    CHECK(capture(m,c,g,8000)==Poll::sampled); v=m.view(8000);
    CHECK(v.charger_observation==pager_power::Result::current_mismatch && v.flow()==Flow::zero && v.battery);
    g.regs[pager_gauge::soc]=101; CHECK(capture(m,c,g,9000)==Poll::sampled);
    CHECK(m.view(9000).gauge_error==pager_gauge::Error::invalid_value && !m.view(9000).battery);
    CHECK(m.view(8999).gauge_state==State::clock_error);
    auto reads=c.reads; CHECK(m.poll(8999)==Poll::clock_error && m.poll(10000)==Poll::clock_error && c.reads==reads);
    CHECK(m.view(10000).gauge_state==State::clock_error && !m.view(10000).charger_observation && c.writes==0);
    Charger c2; Gauge g2; Monitor large(c2,g2); auto end=std::numeric_limits<Millis>::max();
    CHECK(capture(large,c2,g2,end-1000)==Poll::sampled && capture(large,c2,g2,end)==Poll::sampled);
    CHECK(large.poll(0)==Poll::clock_error && !large.view(0).battery && c2.writes==0);
    Charger c3; Gauge g3; Monitor rollback(c3,g3);
    CHECK(capture(rollback,c3,g3,10)==Poll::sampled && rollback.view(5010).gauge_state==State::stale);
    CHECK(rollback.view(1000).gauge_state==State::clock_error && rollback.poll(6000)==Poll::clock_error);
    Charger c4; Gauge g4; Monitor skipped(c4,g4);
    CHECK(capture(skipped,c4,g4,10)==Poll::sampled && skipped.poll(20)==Poll::not_due);
    CHECK(skipped.poll(19)==Poll::clock_error && !skipped.view(1000).battery && c4.reads==3);
    // Complete pair publication only, exact observed time limit, retry as a
    // new capture (never continue stale partial commands), no writes.
    {Charger ch;Gauge ga;Monitor pending(ch,ga);for(unsigned i=0;i<14;++i){
        CHECK(pending.poll(i)==Poll::sampling&&ch.reads+ga.reads==i+1);
        auto sample=pending.view(i);CHECK(sample.gauge_state==State::sampling&&!sample.battery&&!sample.charger_observation);}
     CHECK(pending.poll(14)==Poll::sampled&&pending.view(14).battery);
     CHECK(pending.poll(1000)==Poll::sampling&&!pending.view(1000).battery);
     CHECK(pending.poll(1999)==Poll::sampling);auto reads=ch.reads+ga.reads;
     CHECK(pending.view(2000).gauge_state==State::stale&&!pending.view(2000).battery);
     CHECK(pending.poll(2000)==Poll::timed_out&&ch.reads+ga.reads==reads);
     auto failed=pending.view(2000);CHECK(failed.gauge_error==pager_gauge::Error::sample_timeout&&failed.charger_observation==pager_power::Result::sample_timeout);
     CHECK(capture(pending,ch,ga,2001)==Poll::sampled&&pending.view(2001).battery&&ch.writes==0);}
    {Charger ch;Gauge ga;Monitor partial(ch,ga);CHECK(partial.poll(10)==Poll::sampling);partial.invalidate_clock();
     CHECK(partial.poll(11)==Poll::clock_error&&ch.reads==1&&ga.reads==0&&!partial.view(11).battery);}
    // Inject an overrun, missing time and rollback after each read position.
    for(unsigned position=0;position<15;++position){
        for(unsigned mode=0;mode<3;++mode){
            Charger ch;Gauge ga;Monitor checked(ch,ga);
            for(unsigned i=0;i<position;++i)CHECK(checked.poll(10+i)==Poll::sampling);
            const Millis before=10+position;
            unsigned samples=0;
            const auto result=checked.poll_checked(before,[&]() -> std::optional<Millis>{
                ++samples;
                if(mode==1)return {};
                if(mode==2)return before-1;
                return 1010;
            });
            CHECK(samples==1&&ch.reads+ga.reads==position+1);
            CHECK(result==(mode==0?Poll::timed_out:Poll::clock_error));
            CHECK(!checked.view(1010).battery);
            if(mode==0)CHECK(checked.view(1010).gauge_error==pager_gauge::Error::sample_timeout);
            else CHECK(checked.poll(1011)==Poll::clock_error&&ch.reads+ga.reads==position+1);
            CHECK(ch.writes==0);
        }
    }
    {Charger ch;Gauge ga;Monitor checked(ch,ga);
     for(unsigned i=0;i<14;++i)CHECK(checked.poll(10+i)==Poll::sampling);
     CHECK(checked.poll_checked(24,[]()->std::optional<Millis>{return 1009;})==Poll::sampled);
     CHECK(checked.view(1009).battery);}
    return EXIT_SUCCESS;
}
