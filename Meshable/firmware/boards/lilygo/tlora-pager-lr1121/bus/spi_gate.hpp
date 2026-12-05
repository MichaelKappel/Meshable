#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
namespace meshable::pager_bus {
enum class SpiClient { radio, display, sd, nfc, expansion };
struct SpiGrant { std::uint64_t id{}; SpiClient client{}; };
// Serialized dispatcher-owned admission state; not a mutex, ISR API, scheduler,
// or electrical CS guarantee. One outstanding physical transaction or chunk.
// A fault locks further grants; only reconstruct after verified board recovery.
class SpiGate {
public:
    SpiGate()=default;
    SpiGate(const SpiGate&)=delete;
    SpiGate& operator=(const SpiGate&)=delete;
    void radio_pending(bool pending)noexcept{radio_pending_=pending;if(pending&&offline_lease_)fault_=true;}
    bool faulted()const noexcept{return fault_;}
    bool busy()const noexcept{return active_.id!=0;}
    bool may_suspend()const noexcept{return !offline_lease_&&!fault_&&!busy()&&!radio_pending_;}
    // An offline reservation is dispatcher-owned. It excludes every ordinary
    // client (including SD) until a clean release. No automatic fault recovery.
    bool reserve_sd(std::uint64_t lease)noexcept{
        if(!lease||!may_suspend())return false;
        offline_lease_=lease;return true;
    }
    bool sd_idle(std::uint64_t lease)const noexcept{return lease&&lease==offline_lease_&&!fault_&&!busy()&&!radio_pending_;}
    bool release_sd(std::uint64_t lease)noexcept{
        if(!sd_idle(lease)){fault_=true;return false;}
        offline_lease_=0;return true;
    }
    void inhibit()noexcept{fault_=true;}
    SpiGrant begin(SpiClient client,std::size_t bytes,std::size_t max_bytes,std::uint64_t now,std::uint64_t budget_us,std::uint64_t lease=0)noexcept{
        if(!clock(now)||fault_||busy()||!bytes||bytes>max_bytes||!budget_us||budget_us>std::numeric_limits<std::uint64_t>::max()-now)return {};
        if(lease!=offline_lease_||(offline_lease_&&client!=SpiClient::sd))return {};
        if(radio_pending_&&client!=SpiClient::radio)return {};
        if(sequence_==std::numeric_limits<std::uint64_t>::max()){fault_=true;return {};}
        active_={++sequence_,client};deadline_=now+budget_us;return active_;
    }
    bool observe(std::uint64_t now)noexcept{
        if(!clock(now))return false;
        if(busy()&&now>deadline_)fault_=true; // no forced revocation of in-flight DMA
        return !fault_;
    }
    bool complete(SpiGrant grant,bool driver_released,std::uint64_t now)noexcept{
        observe(now);
        if(!busy()||!grant.id||grant.id!=active_.id||grant.client!=active_.client||!driver_released){fault_=true;return false;}
        active_={};return !fault_;
    }
private:
    bool clock(std::uint64_t now)noexcept{if(now<last_){fault_=true;return false;}last_=now;return true;}
    SpiGrant active_{};std::uint64_t sequence_{},last_{},deadline_{},offline_lease_{};bool radio_pending_{},fault_{};
};
}
