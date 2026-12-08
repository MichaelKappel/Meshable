#include "../native-idf/main/idf_sd_detect.hpp"
#include <cstdlib>
#include <iostream>
using meshable::native_sd::IdfSdDetect;
using A=IdfSdDetect::ActiveLevel;using P=IdfSdDetect::Presence;
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed line "<<__LINE__<<'\n';return EXIT_FAILURE;}}while(false)
int main(){
    IdfSdDetect detached;CHECK(detached.sample()==P::unknown);
    FakeI2cDevice dev;dev.registers[7]=4;
    IdfSdDetect unspecified(&dev,A::unknown);CHECK(unspecified.sample()==P::unknown&&!dev.calls);
    IdfSdDetect low(&dev,A::low);CHECK(low.sample()==P::present&&dev.calls==5);
    dev.registers[1]=4;CHECK(low.sample()==P::absent);
    dev.registers[5]=4;CHECK(low.sample()==P::present); // undo hardware inversion
    IdfSdDetect high(&dev,A::high);CHECK(high.sample()==P::absent);
    dev.registers[7]=0;CHECK(low.sample()==P::unknown&&low.faulted());
    dev.registers[7]=4;const auto n=dev.calls;CHECK(low.sample()==P::unknown&&dev.calls==n);
    FakeI2cDevice unstable;unstable.registers[7]=4;unstable.change_at=4;unstable.change_reg=7;unstable.change_value=0;
    IdfSdDetect changed(&unstable,A::low);CHECK(changed.sample()==P::unknown&&changed.faulted());
    for(unsigned i=1;i<=5;++i){FakeI2cDevice fail;fail.registers[7]=4;fail.fail_at=i;IdfSdDetect d(&fail,A::low);CHECK(d.sample()==P::unknown&&d.faulted()&&fail.calls==i);}
    return EXIT_SUCCESS;
}
