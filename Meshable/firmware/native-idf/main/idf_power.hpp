#pragma once
#include "driver/i2c_master.h"
#include "power/power_monitor.hpp"
#include "bus/pager_pins.hpp"
namespace meshable::pager_bus {
// Native SDK read-only transport; externally owned device handles and exclusive
// bus session required. No bus allocation, pin writes, charger writes or attach
// in the compile-only target. The owner must recreate after a bus fault.
class IdfPower final:public pager_power::RegisterIo,public pager_gauge::WordReader {
public:
    IdfPower()=default;
    IdfPower(const IdfPower&)=delete;
    IdfPower& operator=(const IdfPower&)=delete;
    bool attach(i2c_master_dev_handle_t charger,i2c_master_dev_handle_t gauge)noexcept{
        if(fault_||charger_||gauge_||!charger||!gauge||charger==gauge)return false;
        charger_=charger;gauge_=gauge;return true;
    }
    void detach()noexcept{charger_=nullptr;gauge_=nullptr;}
    bool read(std::uint8_t reg,std::uint8_t& value)noexcept override{
        if(reg!=pager_power::identity_register&&reg!=pager_power::control_register&&reg!=pager_power::current_register)return false;
        std::uint8_t b{};if(!transfer(charger_,reg,&b,1))return false;value=b;return true;
    }
    bool write(std::uint8_t,std::uint8_t)noexcept override{return false;}
    bool read(std::uint8_t cmd,std::uint8_t& low,std::uint8_t& high)noexcept override{
        using namespace pager_gauge;
        switch(cmd){case battery_status:case operation_status:case voltage:case current:case temperature:
            case remaining:case full:case time_empty:case time_full:case soc:break;default:return false;}
        std::uint8_t b[2]{};if(!transfer(gauge_,cmd,b,2))return false;low=b[0];high=b[1];return true;
    }
private:
    bool transfer(i2c_master_dev_handle_t dev,std::uint8_t reg,std::uint8_t* out,std::size_t count)noexcept{
        if(!dev||fault_)return false;
        if(i2c_master_transmit_receive(dev,&reg,1,out,count,20)!=ESP_OK){fault_=true;return false;}return true;
    }
    i2c_master_dev_handle_t charger_{},gauge_{};bool fault_{};
};
}
