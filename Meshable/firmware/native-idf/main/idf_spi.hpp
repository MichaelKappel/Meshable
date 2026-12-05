#pragma once
#include "driver/spi_master.h"
#include "bus/spi_gate.hpp"
#include <array>
#include <cstring>
namespace meshable::pager_bus {
// Compile-only candidate for one preconfigured full-duplex SPI device.
// All calls by ONE dispatcher task; static lifetime required while queued.
// No bus/device init, register writes, power control or radio commands here.
// Does not cover SDSPI/FAT or multi-phase display transfers. No bypass allowed.
class IdfSpi {
public:
    enum class Result { rejected, pending, complete, fault };
    IdfSpi()=default;
    IdfSpi(const IdfSpi&)=delete;
    IdfSpi& operator=(const IdfSpi&)=delete;
    static constexpr std::size_t capacity=512;
    Result start(SpiGate& gate,SpiClient client,spi_device_handle_t handle,const std::uint8_t* bytes,std::size_t size,std::uint64_t now,std::uint64_t budget)noexcept{
        if(handle_||!handle||!bytes||!size||size>capacity||client==SpiClient::sd)return Result::rejected;
        const auto grant=gate.begin(client,size,capacity,now,budget);if(!grant.id)return Result::rejected;
        std::memcpy(tx_.data(),bytes,size);rx_.fill(0);transaction_={};
        transaction_.length=size*8;transaction_.rxlength=size*8;transaction_.tx_buffer=tx_.data();transaction_.rx_buffer=rx_.data();
        gate_=&gate;grant_=grant;size_=size;handle_=handle;
        const auto err=spi_device_queue_trans(handle_,&transaction_,0);
        if(err!=ESP_OK){
            // Conservative lock on any error. No descriptor reuse or new grants;
            // the board owner must verify SDK/device state before reconstruction.
            gate_->complete(grant_,false,now);return Result::fault;
        }
        return Result::pending;
    }
    Result poll(std::uint64_t now,std::uint8_t* out,std::size_t size)noexcept{
        if(!handle_||!gate_)return Result::rejected;
        gate_->observe(now);
        spi_transaction_t* returned=nullptr;
        const auto err=spi_device_get_trans_result(handle_,&returned,0);
        if(err==ESP_ERR_TIMEOUT)return gate_->faulted()?Result::fault:Result::pending;
        if(err!=ESP_OK||returned!=&transaction_){gate_->complete(grant_,false,now);return Result::fault;}
        const bool valid=gate_->complete(grant_,true,now);
        handle_=nullptr;gate_=nullptr;
        if(!valid||!out||size!=size_)return Result::fault;
        std::memcpy(out,rx_.data(),size);return Result::complete;
    }
private:
    spi_device_handle_t handle_{};SpiGate* gate_{};SpiGrant grant_{};std::size_t size_{};
    spi_transaction_t transaction_{};alignas(4) std::array<std::uint8_t,capacity> tx_{},rx_{};
};
}
