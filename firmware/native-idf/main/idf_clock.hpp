#pragma once
#include "esp_timer.h"
#include <cstdint>
#include <optional>
namespace meshable::native_time {
// Single-owner, boot-relative local runtime clock. Do not infer RF authorization,
// RTC accuracy, retained time across reboot, or sleep/wake scheduling from this.
class IdfClock final {
public:
    IdfClock()=default;
    IdfClock(const IdfClock&)=delete;
    IdfClock& operator=(const IdfClock&)=delete;
    std::optional<std::uint64_t> sample() noexcept {
        if(fault_)return {};
        const std::int64_t now=esp_timer_get_time();
        // Check at native precision, before truncating to milliseconds.
        if(now<0||(last_&&now<*last_)){fault_=true;return {};}
        last_=now;
        return static_cast<std::uint64_t>(now)/1000;
    }
    bool fault() const noexcept {return fault_;}
private:
    std::optional<std::int64_t> last_;
    bool fault_{};
};
}
