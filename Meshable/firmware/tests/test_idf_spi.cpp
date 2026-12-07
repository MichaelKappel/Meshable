#include "../native-idf/main/idf_spi.hpp"
#include "../native-idf/main/idf_panel.hpp"
#include "display/gated_panel.hpp"
#include <cstdlib>
#include <vector>
#include <iostream>
using namespace meshable::pager_bus;
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed line "<<__LINE__<<'\n';return EXIT_FAILURE;}}while(false)
using namespace meshable::native_display;
using namespace meshable::pager_display;
struct PanelOwner final:PreparedPanelOwner {
    FakeSpiDevice dev; bool allowed=true,lit=false,dc=false; unsigned level=0,dc_calls=0,fail_dc=0;
    bool current(spi_device_handle_t h) noexcept override{return allowed&&h==&dev;}
    bool data_mode(bool data) noexcept override{++dc_calls;dc=data;return dc_calls!=fail_dc;}
    bool light_visible(bool on) noexcept override{lit=on;return true;}
    bool light_level(unsigned p) noexcept override{level=p;return true;}
};
struct Clock final:PanelClock {std::uint64_t t{};std::optional<std::uint64_t> micros() noexcept override{return t++;}};
struct Transfer {bool data;std::vector<std::uint8_t> bytes;};
static PanelOwner* active{};static std::vector<Transfer> transfers;static unsigned fail_at{},lose_at{};
static esp_err_t panel_transfer(spi_device_handle_t h,spi_transaction_t* t){
    if(h!=&active->dev||!t->tx_buffer||!t->length||t->length%8||t->rx_buffer||t->rxlength)return ESP_ERR_INVALID_STATE;
    auto* data=static_cast<const std::uint8_t*>(t->tx_buffer);
    transfers.push_back({active->dc,{data,data+t->length/8}});
    if(transfers.size()==lose_at)active->allowed=false;
    return transfers.size()==fail_at?ESP_ERR_TIMEOUT:ESP_OK;
}
static int check_panel(){
    sdk_spi_stub::polling_hook=panel_transfer;
    Strip pixels{};pixels[0]=0xf800;pixels[1]=0x07e0;pixels[2]=0x001f;pixels.back()=0xabcd;
    PanelOwner owner;active=&owner;SpiGate gate;Clock clock;IdfPanel port(owner,&owner.dev,{0,49,480,320});GatedPanel panel(port,gate,clock,100);
    CHECK(panel.visible(false)&&panel.brightness(75)&&owner.level==75&&!owner.lit);
    gate.radio_pending(true);CHECK(panel.write(0,4,pixels.data())==PixelWrite::deferred&&transfers.empty()&&!port.faulted());gate.radio_pending(false);
    CHECK(panel.write(0,4,pixels.data())==PixelWrite::complete&&gate.may_suspend()&&transfers.size()==6);
    const std::vector<Transfer> expected{{false,{0x2a}},{true,{0,0,1,0xdf}},{false,{0x2b}},{true,{0,49,0,52}},{false,{0x2c}}};
    for(unsigned i=0;i<expected.size();++i)CHECK(transfers[i].data==expected[i].data&&transfers[i].bytes==expected[i].bytes);
    CHECK(transfers[5].data&&transfers[5].bytes.size()==3840);
    for(std::size_t i=0;i<pixels.size();++i)CHECK(transfers[5].bytes[2*i]==(pixels[i]>>8)&&transfers[5].bytes[2*i+1]==(pixels[i]&255));
    transfers.clear();CHECK(panel.write(220,2,pixels.data())==PixelWrite::complete&&transfers.size()==6&&transfers.back().bytes.size()==1920);
    const std::vector<std::uint8_t> final_range{1,13,1,14};CHECK(transfers[3].bytes==final_range);
    CHECK(panel.visible(true)&&owner.lit);
    // End-to-end logical frame -> presenter -> shared gate -> SDK-double wire.
    {
        PanelOwner o;active=&o;SpiGate g;Clock c;IdfPanel p(o,&o.dev,{0,49,480,320});GatedPanel gp(p,g,c,100);Presenter presenter(gp);
        meshable::pager_app::Frame frame{};frame.brightness=75;frame.lines[0][0]='A';frame.lines[3][0]='>';frame.lines[3][1]='Z';frame.focused[3]=true;
        transfers.clear();for(unsigned i=0;i<Presenter::full_refresh_writes+1;++i)CHECK(presenter.service(frame));
        CHECK(o.lit&&presenter.visible()&&transfers.size()==Presenter::full_refresh_writes*6);
        for(std::size_t i=0;i<transfers.size();i+=6){
            const auto& range=transfers[i+3].bytes;CHECK(range.size()==4);
            auto y=(static_cast<unsigned>(range[0])*256+range[1])-49;auto end=(static_cast<unsigned>(range[2])*256+range[3])-49;
            CHECK(y<=end&&end<meshable::pager_app::Frame::height);
            const auto& data=transfers[i+5].bytes;CHECK(data.size()==(end-y+1)*meshable::pager_app::Frame::width*2);
            Tile tile{};if(y<frame.rows*16)raster(frame.lines[y/16],y/16,tile,frame.focused[y/16]);else raster_footer(y,end-y+1,tile.data());
            const auto offset=y<frame.rows*16?(y%16)*frame.width:0;
            for(std::size_t j=0;j<data.size()/2;++j)CHECK((static_cast<unsigned>(data[2*j])*256+data[2*j+1])==tile[offset+j]);
        }
        transfers.clear();frame.blank=true;CHECK(presenter.service(frame)&&!o.lit&&transfers.empty());
        frame.blank=false;g.radio_pending(true);CHECK(presenter.service(frame)&&transfers.empty()&&!o.lit);g.radio_pending(false);
        for(unsigned i=0;i<Presenter::full_refresh_writes+1;++i)CHECK(presenter.service(frame));
        CHECK(o.lit&&transfers.size()==Presenter::full_refresh_writes*6);
    }
    // Each command/data phase has independent transport, D/C and authority-loss injection.
    for(unsigned kind=0;kind<3;++kind)for(unsigned cut=1;cut<=6;++cut){
        PanelOwner o;active=&o;SpiGate g;Clock c;IdfPanel p(o,&o.dev,{0,49,480,320});GatedPanel gp(p,g,c,100);transfers.clear();
        fail_at=kind==0?cut:0;lose_at=kind==1?cut:0;o.fail_dc=kind==2?cut:0;
        CHECK(gp.write(0,4,pixels.data())==PixelWrite::fault&&p.faulted()&&g.faulted()&&g.busy());
        const auto n=transfers.size();CHECK(n==cut-(kind==2?1:0));
        CHECK(gp.write(0,4,pixels.data())==PixelWrite::fault&&transfers.size()==n);
        CHECK(gp.visible(false)&&!o.lit&&!gp.visible(true));
    }
    fail_at=lose_at=0;transfers.clear();PanelOwner o;active=&o;
    for(auto w:{PanelWindow{1,0,480,320},PanelWindow{0,99,480,320},PanelWindow{0,0,0,0}}){
        IdfPanel p(o,&o.dev,w);CHECK(p.write(0,1,pixels.data())==PixelWrite::fault&&transfers.empty());
    }
    IdfPanel detached;CHECK(detached.write(0,1,pixels.data())==PixelWrite::fault&&transfers.empty()&&!detached.visible(false));
    sdk_spi_stub::polling_hook=nullptr;return EXIT_SUCCESS;
}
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
    CHECK(check_panel()==EXIT_SUCCESS);
    return EXIT_SUCCESS;
}
