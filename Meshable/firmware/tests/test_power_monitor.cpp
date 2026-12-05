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
int main() {
    Charger c; Gauge g; Monitor m(c,g);
    CHECK(m.view(0).gauge_state==State::unpolled && !m.view(0).battery);
    CHECK(m.poll(0)==Poll::sampled && c.reads==3 && g.reads==12);
    auto v=m.view(0);
    CHECK(v.gauge_state==State::fresh && v.charger_state==State::fresh && v.battery && v.battery->percent==50);
    CHECK(v.flow()==Flow::out_of_battery && !v.gauge_error && c.writes==0);
    for (Millis i=1;i<poll_interval_ms;++i) CHECK(m.poll(i)==Poll::not_due);
    CHECK(c.reads==3 && g.reads==12);
    CHECK(m.view(freshness_ms-1).battery);
    v=m.view(freshness_ms); CHECK(v.gauge_state==State::stale && v.charger_state==State::stale && !v.battery && !v.flow() && !v.charger_observation);
    g.fail=true; CHECK(m.poll(6000)==Poll::sampled); v=m.view(6000);
    CHECK(v.gauge_state==State::failed && v.gauge_error==pager_gauge::Error::io && !v.battery && v.charger_state==State::fresh);
    g.fail=false; c.fail=true; g.regs[pager_gauge::current]=640;
    CHECK(m.poll(7000)==Poll::sampled); v=m.view(7000);
    CHECK(v.charger_state==State::failed && v.charger_observation==pager_power::Result::io_error && v.flow()==Flow::into_battery);
    c.fail=false; c.current=32; g.regs[pager_gauge::current]=0;
    CHECK(m.poll(8000)==Poll::sampled); v=m.view(8000);
    CHECK(v.charger_observation==pager_power::Result::current_mismatch && v.flow()==Flow::zero && v.battery);
    g.regs[pager_gauge::soc]=101; CHECK(m.poll(9000)==Poll::sampled);
    CHECK(m.view(9000).gauge_error==pager_gauge::Error::invalid_value && !m.view(9000).battery);
    CHECK(m.view(8999).gauge_state==State::clock_error);
    auto reads=c.reads; CHECK(m.poll(8999)==Poll::clock_error && m.poll(10000)==Poll::clock_error && c.reads==reads);
    CHECK(m.view(10000).gauge_state==State::clock_error && !m.view(10000).charger_observation && c.writes==0);
    Charger c2; Gauge g2; Monitor large(c2,g2); auto end=std::numeric_limits<Millis>::max();
    CHECK(large.poll(end-1000)==Poll::sampled && large.poll(end)==Poll::sampled);
    CHECK(large.poll(0)==Poll::clock_error && !large.view(0).battery && c2.writes==0);
    Charger c3; Gauge g3; Monitor rollback(c3,g3);
    CHECK(rollback.poll(10)==Poll::sampled && rollback.view(5010).gauge_state==State::stale);
    CHECK(rollback.view(1000).gauge_state==State::clock_error && rollback.poll(6000)==Poll::clock_error);
    Charger c4; Gauge g4; Monitor skipped(c4,g4);
    CHECK(skipped.poll(10)==Poll::sampled && skipped.poll(20)==Poll::not_due);
    CHECK(skipped.poll(19)==Poll::clock_error && !skipped.view(1000).battery && c4.reads==3);
    return EXIT_SUCCESS;
}
