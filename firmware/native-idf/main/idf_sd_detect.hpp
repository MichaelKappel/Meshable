#pragma once
#include "driver/i2c_master.h"
#include "bus/pager_pins.hpp"
namespace meshable::native_sd {
// Read-only XL9555 Port 1 snapshot. The sole verified I2C owner must call
// this under its exclusive bus/edge-capture policy: Input Port reads can
// acknowledge interrupts. A snapshot is not removal-edge continuity, a
// generation counter, proof of rail voltage, or permission to power/format.
class IdfSdDetect final {
public:
    enum class ActiveLevel { unknown, low, high };
    enum class Presence { unknown, absent, present };
    IdfSdDetect()=default;
    IdfSdDetect(i2c_master_dev_handle_t verified_expander,ActiveLevel verified_level)noexcept:device_(verified_expander),level_(verified_level){}
    IdfSdDetect(const IdfSdDetect&)=delete;
    IdfSdDetect& operator=(const IdfSdDetect&)=delete;
    Presence sample()noexcept {
        if(!device_||level_==ActiveLevel::unknown||fault_)return Presence::unknown;
        std::uint8_t direction{},polarity{},input{},direction_after{},polarity_after{};
        constexpr auto mask=pager_board::sd_detect.mask();
        // XL9555 rev 2.3: 07h configuration, 05h polarity, 01h input.
        if(!read(7,direction)||!read(5,polarity)||!(direction&mask)||
           !read(1,input)||!read(7,direction_after)||!read(5,polarity_after)||
           ((direction^direction_after)&mask)||((polarity^polarity_after)&mask)){
            fault_=true;return Presence::unknown;
        }
        const bool physical_high=((input^polarity)&mask)!=0;
        return physical_high==(level_==ActiveLevel::high)?Presence::present:Presence::absent;
    }
    bool faulted()const noexcept{return fault_;}
private:
    bool read(std::uint8_t reg,std::uint8_t& out)noexcept{
        return i2c_master_transmit_receive(device_,&reg,1,&out,1,20)==ESP_OK;
    }
    i2c_master_dev_handle_t device_{};ActiveLevel level_{ActiveLevel::unknown};bool fault_{};
};
}
