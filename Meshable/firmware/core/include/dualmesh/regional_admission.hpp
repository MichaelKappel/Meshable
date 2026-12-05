#pragma once
#include "messaging.hpp"
#include <cstdint>
#include <limits>
namespace dualmesh {
// Synthetic host contract only. No national rules or physical authorization.
// All frequency bounds are Hz; power is milli-dBm, gain/loss milli-dB.
struct SyntheticRadioProfile {
    std::uint32_t jurisdiction{}, rule_revision{}, hardware{}, radio{}, antenna{}, protocol_revision{}, profile_revision{};
    Network network{};
    std::uint64_t center_hz{}, nominal_bw_hz{}, occupied_bw_hz{};
    std::int32_t conducted_mdbm{}, gain_mdbi{}, loss_mdb{};
    bool occupied_evidence{}, access_evidence{};
};
struct SyntheticRadioRule {
    std::uint32_t jurisdiction{}, revision{}, hardware{}, radio{}, antenna{}, protocol_revision{}, profile_revision{};
    Network network{};
    std::uint64_t lower_hz{}, upper_hz{}, max_bw_hz{}, dwell_us{}, budget_us{};
    std::int32_t max_conducted_mdbm{}, max_eirp_mdbm{};
    bool require_access_evidence{};
};
// Dispatcher-owned; no physical permit. Budget is a non-refilling conservative
// test ledger, not a sliding duty-cycle/hopping implementation. No reset on
// profile change or uncertain attempt. An entirely new instance is test-only.
class SyntheticRegionalAdmission final {
public:
    explicit SyntheticRegionalAdmission(SyntheticRadioRule r) noexcept : rule_(r), remaining_(r.budget_us) {}
    bool configure(SyntheticRadioProfile p) noexcept {
        armed_=false;
        if(epoch_==std::numeric_limits<std::uint32_t>::max()) { exhausted_=true; return false; }
        ++epoch_; profile_=p;
        return valid();
    }
    bool arm() noexcept { armed_=valid()&&!uncertain_&&!exhausted_; return armed_; }
    std::uint32_t epoch() const noexcept { return armed_&&!uncertain_&&!exhausted_ ? epoch_ : 0; }
    void uncertain() noexcept { uncertain_=true; armed_=false; }
    std::uint64_t remaining() const noexcept { return remaining_; }
    Error admit(std::uint32_t epoch, Network network, std::uint64_t airtime_us, bool fresh_access_evidence) noexcept {
        if(!epoch || epoch!=this->epoch() || network!=profile_.network || !valid() || !airtime_us ||
           airtime_us>rule_.dwell_us || airtime_us>remaining_ || (rule_.require_access_evidence&&!fresh_access_evidence)) return Error::invalid;
        remaining_-=airtime_us; // conservatively reserve before any attempt; no refund
        return Error::none;
    }
private:
    bool valid() const noexcept {
        const auto& p=profile_; const auto& r=rule_;
        if(!r.jurisdiction||!r.revision||!r.hardware||!r.radio||!r.antenna||!r.protocol_revision||!r.profile_revision||
           !valid_network(r.network)||p.network!=r.network||p.jurisdiction!=r.jurisdiction||p.rule_revision!=r.revision||
           p.hardware!=r.hardware||p.radio!=r.radio||p.antenna!=r.antenna||p.protocol_revision!=r.protocol_revision||p.profile_revision!=r.profile_revision||
           !p.occupied_evidence||!p.nominal_bw_hz||!p.occupied_bw_hz||p.occupied_bw_hz>r.max_bw_hz||
           p.nominal_bw_hz>r.max_bw_hz||!r.lower_hz||r.lower_hz>=r.upper_hz||!r.dwell_us||!r.budget_us||
           (r.require_access_evidence&&!p.access_evidence)||p.loss_mdb<0||p.conducted_mdbm>r.max_conducted_mdbm) return false;
        // Conservative symmetric bound, rounding odd bandwidth outward. Avoid overflow.
        const auto half=p.occupied_bw_hz/2+p.occupied_bw_hz%2;
        if(p.center_hz<r.lower_hz||p.center_hz>r.upper_hz||half>p.center_hz-r.lower_hz||half>r.upper_hz-p.center_hz) return false;
        const auto eirp=static_cast<std::int64_t>(p.conducted_mdbm)+p.gain_mdbi-p.loss_mdb;
        return eirp<=r.max_eirp_mdbm;
    }
    SyntheticRadioRule rule_; SyntheticRadioProfile profile_{};
    std::uint64_t remaining_; std::uint32_t epoch_{}; bool armed_{},uncertain_{},exhausted_{};
};
}
