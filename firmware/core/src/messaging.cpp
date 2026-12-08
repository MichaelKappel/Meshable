#include "dualmesh/messaging.hpp"
#include <limits>
namespace dualmesh {
MessagingService::MessagingService(IProtocol& a,IProtocol& b) noexcept : a_(a),b_(b) {}
IProtocol* MessagingService::find(Network n) const noexcept {
    if (!valid_network(n) || a_.network()==b_.network()) return nullptr;
    if (a_.network()==n) return &a_;
    if (b_.network()==n) return &b_;
    return nullptr;
}
Error MessagingService::activate(Network n) noexcept {
    auto* target=find(n);
    if (!target) return Error::invalid;
    if (release_pending_) return Error::transport;
    if (target==active_) return Error::none;
    if (shutdown()!=Error::none) return Error::transport;
    revise_lifecycle();
    active_=target;
    if (!target->start()) {
        // Partial startup may hold the radio or have started autonomous activity.
        target->tx_uncertain();
        (void)shutdown();
        return Error::transport;
    }
    return Error::none;
}
Error MessagingService::shutdown() noexcept {
    if (!active_) return Error::none;
    revise_lifecycle();
    if (!active_->stop()) {
        // Failed release cannot exclude autonomous protocol emissions.
        if (!release_pending_) active_->tx_uncertain();
        release_pending_=true;
        return Error::transport;
    }
    active_=nullptr;
    release_pending_=false;
    return Error::none;
}
Receipt MessagingService::enqueue(Network n,std::string_view address,std::string_view text) noexcept {
    Message m{}; m.network=n;
    if (!find(n) || reserved_fixture_label(address) || !m.destination.assign(address) || !m.text.assign(text)) return {0,Error::invalid};
    if (count_==queue_capacity) return {0,Error::full};
    if (next_id_==0) return {0,Error::exhausted};
    m.tx_epoch=find(n)->tx_epoch();
    m.id=next_id_++;
    queue_[count_++]=m;
    return {m.id,Error::none};
}
ServiceState MessagingService::service_active(Network& source, DecodedMessage& decoded) noexcept {
    if (!online()) return ServiceState::idle;
    DecodedMessage candidate{};
    const auto state=active_->service(candidate);
    if (state==ServiceState::idle) return state;
    if (state==ServiceState::received && candidate.sender.valid_nonempty() && candidate.text.valid_nonempty() &&
        valid_ingress_origin(active_->network(),candidate.sender.view(),candidate.origin)) {
        // Only validated logical content crosses the adapter boundary.
        // Canonicalize the unused tail even if the adapter supplied raw bytes.
        (void)candidate.sender.assign(candidate.sender.view());
        (void)candidate.text.assign(candidate.text.view());
        source=active_->network(); decoded=candidate; return state;
    }
    // Malformed adapter data or a fault is an adapter failure, not a packet to forward.
    // A service fault may also involve native timer/relay/ACK activity.
    active_->tx_uncertain();
    (void)shutdown(); return ServiceState::fault;
}
PumpState MessagingService::pump_step(Outcome& result) noexcept {
    if(!online()) return PumpState::idle;
    for(std::size_t i=0;i<count_;++i) {
        if(queue_[i].network!=active_->network()) continue;
        const auto id=queue_[i].id;
        const auto& message=queue_[i];
        // Stale or unset authorization is terminal, never upgraded in place.
        auto e=(!message.tx_epoch || message.tx_epoch!=active_->tx_epoch()) ? Error::invalid : active_->admit_tx(message);
        // Admission may itself discover a changed or revoked profile.
        if ((e==Error::none || e==Error::busy) && message.tx_epoch!=active_->tx_epoch())
            e=Error::invalid;
        if(e==Error::none) e=active_->submit(message);
        switch(e) {
            case Error::busy:
                result={id,Delivery::deferred,e};
                last_attempt_=result;
                return PumpState::deferred; // never bypass this network's head
            case Error::none:
                result={id,Delivery::submitted,e};break;
            case Error::invalid: case Error::offline: case Error::full:
            case Error::transport: case Error::exhausted:
                result={id,Delivery::failed,e};break;
            case Error::uncertain: default:
                result={id,Delivery::uncertain,Error::uncertain};break;
        }
        erase(i); // even uncertain: may already be accepted; no replay
        last_attempt_=result;
        if(result.delivery==Delivery::uncertain) { active_->tx_uncertain(); (void)shutdown(); }
        return PumpState::completed;
    }
    return PumpState::idle;
}
void MessagingService::erase(std::size_t index) noexcept {
    for(std::size_t j=index+1;j<count_;++j) queue_[j-1]=queue_[j];
    queue_[--count_]=Message{};
}
bool MessagingService::queued_at(std::size_t index, Message& result) const noexcept {
    if(index>=count_) return false;
    result=queue_[index];return true;
}
bool MessagingService::find_queued(std::uint32_t id, Message& result) const noexcept {
    if(!id) return false;
    for(std::size_t i=0;i<count_;++i) if(queue_[i].id==id){result=queue_[i];return true;}
    return false;
}
bool MessagingService::cancel(std::uint32_t id) noexcept {
    for(std::size_t i=0;i<count_;++i) {
        if(queue_[i].id==id) { erase(i); return true; }
    }
    return false;
}
std::size_t MessagingService::pending(Network n) const noexcept {
    std::size_t total=0;
    for(std::size_t i=0;i<count_;++i) if(queue_[i].network==n) ++total;
    return total;
}
} // namespace dualmesh
