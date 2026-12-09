#pragma once
#include "idf_prepared_i2c.hpp"
#include "bus/pager_pins.hpp"
namespace meshable::native_sd {
// Read-only XL9555 Port 1 snapshot. The sole verified I2C owner must call
// this under its exclusive bus/edge-capture policy: Input Port reads can
// acknowledge interrupts. A snapshot is not removal-edge continuity, a
// generation counter, proof of rail voltage, or permission to power/format.
// The exact handle is bound lazily under an already prepared owner. Neither
// a changed epoch nor a semantic/transport fault may rebind this instance.
class IdfSdDetect final {
public:
    enum class ActiveLevel { unknown, low, high };
    enum class Presence { unknown, absent, present };
    IdfSdDetect()=default;
    IdfSdDetect(pager_bus::PreparedI2cOwner& owner,i2c_master_dev_handle_t verified_expander,ActiveLevel verified_level)noexcept:owner_(&owner),device_(verified_expander),level_(verified_level){}
    IdfSdDetect(const IdfSdDetect&)=delete;
    IdfSdDetect& operator=(const IdfSdDetect&)=delete;
    Presence sample()noexcept {return sample_checked([]()noexcept{return true;});}
    // The enclosing SD owner also checks generation, edge epoch, authorization
    // and monotonic time before and after EACH register read. This stops
    // further traffic even if the SD window fails while I2C remains prepared.
    template<class Current> Presence sample_checked(Current&& current)noexcept {
        if(!owner_||!device_||(level_!=ActiveLevel::low&&level_!=ActiveLevel::high)||fault_)return Presence::unknown;
        if(!current())return fail();
        if(!bound_){if(!session_.bind(*owner_,device_))return fail();bound_=true;}
        auto read=[&](std::uint8_t reg,std::uint8_t& out)noexcept{
            return current()&&session_.read(device_,reg,&out,1)&&current();
        };
        std::uint8_t direction{},polarity{},input{},direction_after{},polarity_after{};
        constexpr auto mask=pager_board::sd_detect.mask();
        // XL9555 rev 2.3: 07h configuration, 05h polarity, 01h input.
        if(!read(7,direction)||!read(5,polarity)||!(direction&mask)||
           !read(1,input)||!read(7,direction_after)||!read(5,polarity_after)||
           ((direction^direction_after)&mask)||((polarity^polarity_after)&mask)||!current()||!session_.current())return fail();
        const bool physical_high=((input^polarity)&mask)!=0;
        return physical_high==(level_==ActiveLevel::high)?Presence::present:Presence::absent;
    }
    // A clock or admission observation may need to check custody without
    // touching the expander or acknowledging its interrupt.
    bool prepared_current()noexcept{
        if(!bound_||fault_)return false;
        if(!session_.current()){(void)fail();return false;}
        return true;
    }
    bool faulted()const noexcept{return fault_;}
private:
    Presence fail()noexcept{fault_=true;session_.retire();return Presence::unknown;}
    pager_bus::PreparedI2cOwner* owner_{};i2c_master_dev_handle_t device_{};ActiveLevel level_{ActiveLevel::unknown};
    pager_bus::PreparedI2cSession session_;bool bound_{},fault_{};
};
}
