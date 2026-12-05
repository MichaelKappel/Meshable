#pragma once
#include "../app/controller.hpp"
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
        return fault_?pager_app::ActionResult::consumed:controller_.key(60,pressed,pager_app::Action::select);
    }
    pager_app::ActionResult detent(bool forward) noexcept {
        return fault_?pager_app::ActionResult::consumed:controller_.rotate(forward);
    }
    void invalidate() noexcept {fault_=true;controller_.input_fault();}
    bool recover(bool verified_all_released) noexcept {
        if(!controller_.recover_input(verified_all_released))return false;
        fault_=false;return true;
    }
    bool fault()const noexcept{return fault_;}
    std::uint64_t revision()const noexcept{return controller_.input_revision();}
private:
    pager_app::Controller& controller_;const KeyMap map_;bool fault_{};
};
}
