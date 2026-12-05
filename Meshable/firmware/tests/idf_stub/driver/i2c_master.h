#pragma once
#include "spi_master.h"
#include <array>
struct FakeI2cDevice {
    std::array<std::uint8_t,8> registers{};unsigned calls{},fail_at{},change_at{};std::uint8_t change_reg{},change_value{},last_reg{};
    bool keyboard{};std::array<std::uint8_t,10> fifo{};std::size_t head{},count{};
};
using i2c_master_dev_handle_t=FakeI2cDevice*;
inline esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t dev,const std::uint8_t* tx,std::size_t txlen,std::uint8_t* rx,std::size_t rxlen,int timeout){
    if(!dev||txlen!=1||rxlen!=1||timeout!=20||*tx>=8)return ESP_ERR_INVALID_STATE;
    dev->last_reg=*tx;++dev->calls;if(dev->calls==dev->fail_at)return ESP_ERR_TIMEOUT;
    if(dev->calls==dev->change_at)dev->registers[dev->change_reg]=dev->change_value;
    if(dev->keyboard&&*tx==3){*rx=static_cast<std::uint8_t>((dev->registers[3]&0xf0u)|dev->count);return ESP_OK;}
    if(dev->keyboard&&*tx==4){*rx=dev->count?dev->fifo[dev->head++]:0;if(dev->count)--dev->count;return ESP_OK;}
    *rx=dev->registers[*tx];return ESP_OK;
}
