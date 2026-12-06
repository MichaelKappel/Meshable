#pragma once
#include "dualmesh/regional_admission.hpp"
namespace meshable::simulator {
// In-memory synthetic-only dispatcher. Owns exactly one frame; no radio port,
// no actual transmit callback, no protocol authority. One explicit attempt.
class FixtureScheduler final {
public:
    enum class State { idle, waiting, admitted, rejected, stale, expired, canceled };
    struct Attempt { dualmesh::wire::Frame frame{};dualmesh::EmissionIntent intent{};std::uint64_t id{}; };
    explicit FixtureScheduler(dualmesh::SyntheticRadioRule rule) noexcept:gate_(rule){}
    bool configure(dualmesh::SyntheticRadioProfile profile,std::uint64_t now) noexcept {
        pending_.reset();return gate_.configure(profile)&&gate_.arm(now);
    }
    bool schedule(const dualmesh::wire::Frame& frame,dualmesh::EmissionIntent intent,std::uint64_t revision,
                  std::uint64_t now,std::uint64_t delay,std::uint64_t ttl) noexcept {
        if(!gate_.advance(now)||pending_||!gate_.epoch()||revision==UINT64_MAX||next_id_==UINT64_MAX||!ttl||delay>UINT64_MAX-now||ttl>UINT64_MAX-now-delay)return false;
        switch(intent){case dualmesh::EmissionIntent::user:case dualmesh::EmissionIntent::ack:case dualmesh::EmissionIntent::relay:case dualmesh::EmissionIntent::timer:break;default:return false;}
        dualmesh::wire::Envelope e{};if(dualmesh::wire::inspect(frame,e)!=dualmesh::wire::Status::ok)return false;
        Pending p{};if(dualmesh::wire::decode(frame.network,frame.bytes.data(),frame.length,p.attempt.frame)!=dualmesh::wire::Status::ok)return false;
        p.attempt.intent=intent;p.attempt.id=next_id_++;p.revision=revision;p.due=now+delay;p.expiry=p.due+ttl;p.epoch=gate_.epoch();pending_=p;return true;
    }
    State service(std::optional<dualmesh::Network> active,std::uint64_t revision,std::uint64_t now,bool sink_ready,Attempt& out) noexcept {
        if(!gate_.advance(now)){pending_.reset();return State::rejected;}
        if(!pending_)return State::idle;
        const auto p=*pending_;
        if(!active||*active!=p.attempt.frame.network||revision!=p.revision||revision==UINT64_MAX||p.epoch!=gate_.epoch()){pending_.reset();return State::stale;}
        if(now>=p.expiry){pending_.reset();return State::expired;}
        if(now<p.due||!sink_ready)return State::waiting;
        pending_.reset(); // no automatic retry, even if admission fails
        if(sequence_==UINT64_MAX){gate_.uncertain();return State::rejected;}
        if(gate_.admit_frame(p.epoch,p.attempt.intent,p.attempt.frame,now,{p.epoch,++sequence_,now})!=dualmesh::Error::none)return State::rejected;
        out=p.attempt;return State::admitted;
    }
    bool cancel() noexcept {const bool had=pending_.has_value();pending_.reset();return had;}
    bool pending()const noexcept{return pending_.has_value();}
    std::uint64_t remaining()const noexcept{return gate_.remaining();}
private:
    struct Pending {Attempt attempt{};std::uint64_t revision{},due{},expiry{};std::uint32_t epoch{};};
    dualmesh::SyntheticRegionalAdmission gate_;
    std::optional<Pending> pending_{};
    std::uint64_t next_id_{1},sequence_{};
};
// Deliberately fictitious band and synthetic policy; not real country rules.
inline dualmesh::SyntheticRadioRule group_rule() noexcept {return {1,2,3,4,5,6,7,dualmesh::Network::meshcore,1000000,2000000,125000,1000000,2000000,1000,1200,true,10000000,UINT64_MAX,100};}
inline dualmesh::SyntheticRadioProfile group_profile() noexcept {return {1,2,3,4,5,6,7,dualmesh::Network::meshcore,1062500,125000,125000,1000,300,100,true,true,8,7,1,false,true,false};}
}
