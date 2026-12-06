#pragma once
#include "../app/controller.hpp"
#include "quadrature.hpp"
#include "button_debounce.hpp"
#include <array>
namespace meshable::pager_input {
// TCA8418 keyboard event byte: bit 7 press/release, bits 0..6 event code.
// Matrix dimensions, actual positions and modifiers are intentionally NOT guessed.
struct Binding { bool mapped{}; pager_app::Action action{}; char character{}; };
using KeyMap=std::array<Binding,60>;
class Events final {
public:
    Events(pager_app::Controller& controller,const KeyMap& verified_map) noexcept:controller_(controller),map_(verified_map){}
    pager_app::ActionResult keyboard(std::uint8_t raw) noexcept {
        using namespace pager_app;
        if(fault_)return ActionResult::consumed;
        const unsigned code=raw&0x7fu;const bool press=(raw&0x80u)!=0;
        if(raw==0)return ActionResult::consumed; // empty FIFO sentinel, not a key
        // Only the possible 6x10 event range; all other events require recovery.
        if(code==0||code>map_.size()){invalidate();return ActionResult::rejected;}
        const auto& b=map_[code-1];
        if(!b.mapped){ // unassigned keys still take part in held-key/wake protection
            controller_.key(code-1,press,Action::character,0);return ActionResult::consumed;
        }
        return controller_.key(code-1,press,b.action,b.character);
    }
    pager_app::ActionResult encoder_button(bool pressed) noexcept {
        if(fault_)return pager_app::ActionResult::consumed;
        if(button_.attached())return pager_app::ActionResult::rejected;
        legacy_button_held_=pressed;
        return controller_.key(60,pressed,pager_app::Action::select);
    }
    bool attach_button(std::uint64_t now,std::uint32_t stable_ms,std::uint32_t max_gap_ms,
                       bool verified_released) noexcept {
        return !fault_&&!legacy_button_held_&&button_.attach(now,revision(),stable_ms,max_gap_ms,verified_released);
    }
    pager_app::ActionResult button_sample(bool pressed,std::optional<std::uint64_t> now) noexcept {
        using namespace pager_app;
        if(fault_)return ActionResult::consumed;
        const auto edge=button_.sample(pressed,now,revision());
        if(edge==ButtonDebounce::Edge::fault){invalidate();return ActionResult::rejected;}
        if(edge==ButtonDebounce::Edge::none)return ActionResult::consumed;
        const auto result=controller_.key(60,edge==ButtonDebounce::Edge::press,Action::select);
        button_.dispatched(revision());return result;
    }
    // Legacy detents are synthetic-only once raw capture is attached.
    pager_app::ActionResult detent(bool forward) noexcept {
        if(fault_)return pager_app::ActionResult::consumed;
        if(encoder_.attached())return pager_app::ActionResult::rejected;
        return controller_.rotate(forward);
    }
    // Caller verifies detent phase, direction, sample clock and continuity.
    bool attach_encoder(std::uint8_t phase,bool increasing_forward,std::uint64_t now,
                        std::uint32_t max_gap_ms,bool verified) noexcept {
        if(fault_||!max_gap_ms||!encoder_.attach(phase,increasing_forward,revision(),verified))return false;
        encoder_last_=now;encoder_gap_=max_gap_ms;return true;
    }
    pager_app::ActionResult encoder_sample(std::uint8_t phase,std::optional<std::uint64_t> now) noexcept {
        using namespace pager_app;
        if(fault_||!encoder_.attached())return ActionResult::consumed;
        if(!now||*now<encoder_last_||*now-encoder_last_>encoder_gap_){invalidate();return ActionResult::rejected;}
        encoder_last_=*now;
        const auto step=encoder_.sample(phase,revision());
        if(step==Quadrature::Step::fault){invalidate();return ActionResult::rejected;}
        if(step==Quadrature::Step::none)return ActionResult::consumed;
        const auto result=controller_.rotate(step==Quadrature::Step::forward);
        // Rebase at the just-observed anchor without treating it as new input.
        (void)encoder_.sample(phase,revision());
        return result;
    }
    void invalidate() noexcept {encoder_.invalidate();button_.invalidate();legacy_button_held_=false;fault_=true;controller_.input_fault();}
    bool recover(bool verified_all_released) noexcept {
        if(!controller_.recover_input(verified_all_released))return false;
        encoder_.invalidate();button_.invalidate();legacy_button_held_=false;fault_=false;return true;
    }
    bool fault()const noexcept{return fault_;}
    std::uint64_t revision()const noexcept{return controller_.input_revision();}
private:
    pager_app::Controller& controller_;const KeyMap map_;Quadrature encoder_;ButtonDebounce button_;bool legacy_button_held_{},fault_{};
    std::uint64_t encoder_last_{};std::uint32_t encoder_gap_{};
};
}
