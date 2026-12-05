#pragma once
#include "charger_probe.hpp"
#include "fuel_gauge.hpp"
#include <cstdint>
#include <optional>

namespace meshable::pager_monitor {
// Cooperative, single-caller service. Host-only; transport and clock supplied
// by caller. Observations are NOT charge permission or electrical protection.
using Millis = std::uint64_t;
inline constexpr Millis poll_interval_ms = 1000;
inline constexpr Millis freshness_ms = 5000;
enum class State { unpolled, fresh, failed, stale, clock_error };
enum class Flow { into_battery, out_of_battery, zero };
enum class Poll { sampled, not_due, clock_error };
struct View {
    State gauge_state{State::unpolled}, charger_state{State::unpolled};
    std::optional<pager_gauge::Snapshot> battery;
    std::optional<pager_gauge::Error> gauge_error;
    std::optional<pager_power::Result> charger_observation;
    // Gauge current direction only: never implies USB presence or charge mode.
    std::optional<Flow> flow() const noexcept {
        if (!battery) return {};
        return battery->milliamps > 0 ? Flow::into_battery :
               battery->milliamps < 0 ? Flow::out_of_battery : Flow::zero;
    }
};
class Monitor {
public:
    Monitor(pager_power::RegisterIo& charger, pager_gauge::WordReader& gauge) noexcept
        : charger_(charger), gauge_(gauge) {}
    Monitor(const Monitor&) = delete;
    Monitor& operator=(const Monitor&) = delete;
    // now is the monotonic timestamp at the START of a poll. Transport must
    // bound its own blocking time; no scheduling or shared-bus locking here.
    Poll poll(Millis now) noexcept {
        if (!accept_time(now)) return Poll::clock_error;
        if (last_ && now - *last_ < poll_interval_ms) return Poll::not_due;
        last_ = now;
        charger_result_ = pager_power::inspect(charger_);
        gauge_result_ = pager_gauge::read_snapshot(gauge_);
        return Poll::sampled;
    }
    View view(Millis now) noexcept {
        View v;
        if (!accept_time(now)) {
            v.gauge_state = v.charger_state = State::clock_error;
            return v;
        }
        if (!last_) return v;
        if (now - *last_ >= freshness_ms) {
            v.gauge_state = v.charger_state = State::stale;
            return v;
        }
        v.gauge_state = gauge_result_.sample ? State::fresh : State::failed;
        v.battery = gauge_result_.sample;
        if (!v.battery) v.gauge_error = gauge_result_.error;
        v.charger_observation = charger_result_;
        v.charger_state = charger_result_ == pager_power::Result::observed_inhibited
            ? State::fresh : State::failed;
        return v;
    }
private:
    bool accept_time(Millis now) noexcept {
        if (last_call_ && now < *last_call_) clock_fault_ = true;
        if (clock_fault_) return false; // recreate after clock reset
        last_call_ = now;
        return true;
    }
    pager_power::RegisterIo& charger_;
    pager_gauge::WordReader& gauge_;
    std::optional<Millis> last_, last_call_;
    pager_power::Result charger_result_{pager_power::Result::io_error};
    pager_gauge::Reading gauge_result_{pager_gauge::Error::not_ready, {}};
    bool clock_fault_{};
};
} // namespace meshable::pager_monitor
