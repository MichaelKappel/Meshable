#pragma once
#include "runtime.hpp"
#include "../audio/pcm_alert.hpp"
#include "../display/raster.hpp"
namespace meshable::pager_app {
// Runtime always runs before the optional display step. Display failures do not
// inhibit RX, timers, TX, alerts or power observation. Not a physical task scheduler.
struct LoopResult { TickResult runtime; bool panel_ok; };
class PresentationLoop final {
public:
    PresentationLoop(Runtime& runtime,Shell& shell,Controller& controls,pager_display::Presenter& panel,pager_audio::PcmAlert& audio,Frame& frame) noexcept
        :runtime_(runtime),shell_(shell),controls_(controls),panel_(panel),audio_(audio),frame_(frame){}
    LoopResult tick(pager_monitor::Millis now,std::uint32_t tone_failures=0) noexcept {
        const auto& prefs=controls_.settings().value();
        audio_.volume(prefs.volume);audio_.mute(prefs.mute);
        const auto result=runtime_.tick(now);
        render_frame(frame_,shell_,controls_,now,runtime_.alert_failures(),tone_failures,runtime_.suppressed_alerts());
        return {result,panel_.service(frame_)};
    }
private:
    Runtime& runtime_;Shell& shell_;Controller& controls_;pager_display::Presenter& panel_;pager_audio::PcmAlert& audio_;
    Frame& frame_; // caller-owned scratch, exclusively used by the presentation owner during tick
};
}
