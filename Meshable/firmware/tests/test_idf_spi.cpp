#include "../native-idf/main/idf_spi.hpp"
#include <cstdlib>
#include <iostream>
using namespace meshable::pager_bus;
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed line "<<__LINE__<<'\n';return EXIT_FAILURE;}}while(false)
int main(){
    using Result=IdfSpi::Result;
    IdfSpi transport;SpiGate gate;FakeSpiDevice dev;std::uint8_t tx[]={1,2,3},rx[]={0,0,0};
    CHECK(transport.poll(0,rx,3)==Result::rejected);
    CHECK(transport.start(gate,SpiClient::sd,&dev,tx,3,1,100)==Result::rejected&&dev.queues==0);
    CHECK(transport.start(gate,SpiClient::radio,&dev,tx,3,2,100)==Result::pending&&gate.busy());
    CHECK(dev.pending&&dev.pending->tx_buffer!=tx&&dev.pending->rx_buffer!=rx);
    tx[0]=99;CHECK(transport.poll(3,rx,3)==Result::pending&&rx[0]==0);
    CHECK(transport.start(gate,SpiClient::display,&dev,tx,3,4,100)==Result::rejected);
    dev.ready=true;CHECK(transport.poll(5,rx,3)==Result::complete&&rx[0]==254&&rx[1]==253&&rx[2]==252&&gate.may_suspend());
    CHECK(transport.start(gate,SpiClient::radio,&dev,tx,3,6,10)==Result::pending);dev.ready=false;
    CHECK(transport.poll(17,rx,3)==Result::fault&&gate.busy()&&dev.pending);
    dev.ready=true;CHECK(transport.poll(18,rx,3)==Result::fault&&!gate.busy()&&!dev.pending&&gate.faulted());
    CHECK(transport.start(gate,SpiClient::radio,&dev,tx,3,19,100)==Result::rejected);
    IdfSpi fail;SpiGate fail_gate;FakeSpiDevice bad;bad.queue_error=ESP_ERR_TIMEOUT;
    CHECK(fail.start(fail_gate,SpiClient::radio,&bad,tx,3,1,10)==Result::fault&&fail_gate.busy()&&fail_gate.faulted());
    CHECK(fail.start(fail_gate,SpiClient::radio,&bad,tx,3,2,10)==Result::rejected);
    IdfSpi wrong;SpiGate wrong_gate;FakeSpiDevice wrong_dev;
    CHECK(wrong.start(wrong_gate,SpiClient::nfc,&wrong_dev,tx,3,1,10)==Result::pending);
    wrong_dev.ready=true;wrong_dev.wrong_descriptor=true;
    CHECK(wrong.poll(2,rx,3)==Result::fault&&wrong_gate.busy()&&wrong_dev.pending);
    return EXIT_SUCCESS;
}
