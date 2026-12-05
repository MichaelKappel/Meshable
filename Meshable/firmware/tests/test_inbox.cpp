#include "dualmesh/inbox.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
using namespace dualmesh;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed: " #x << '\n'; return EXIT_FAILURE; } } while (false)
int main() {
    Inbox inbox;
    IncomingMessage message{};
    CHECK(!inbox.pop(message));
    CHECK(inbox.receive(static_cast<Network>(9), "a", "b") == Error::invalid);
    CHECK(inbox.receive(Network::meshcore, "", "b") == Error::invalid);
    CHECK(inbox.receive(Network::meshcore, "a", std::string(161, 'x')) == Error::invalid);
    CHECK(inbox.receive(Network::meshcore, "a", std::string("a\0b", 3)) == Error::invalid);
    CHECK(inbox.receive(Network::meshtastic, "sender", "first") == Error::none);
    for (std::size_t i = 1; i < inbox_capacity; ++i)
        CHECK(inbox.receive(Network::meshcore, "peer", std::to_string(i)) == Error::none);
    CHECK(inbox.pending() == inbox_capacity);
    CHECK(inbox.receive(Network::meshcore, "peer", "overflow") == Error::full);
    CHECK(inbox.rejected()==1);
    CHECK(inbox.receive(Network::meshcore, "", "invalid") == Error::invalid && inbox.rejected()==1);
    CHECK(inbox.pop(message) && message.network == Network::meshtastic && message.text.view() == "first");
    CHECK(inbox.receive(Network::meshtastic, "peer", "wrap") == Error::none);
    for (std::size_t i = 1; i < inbox_capacity; ++i) {
        CHECK(inbox.pop(message));
        CHECK(message.network == Network::meshcore && message.sender.view() == "peer" && message.text.view() == std::to_string(i));
    }
    CHECK(inbox.pop(message) && message.network == Network::meshtastic && message.text.view() == "wrap");
    CHECK(!inbox.pop(message) && inbox.pending() == 0);
    // Remove a non-head entry in a wrapped ring without changing the other IDs.
    for(std::size_t i=0;i<inbox_capacity;++i) CHECK(inbox.receive(Network::meshcore,"p",std::to_string(i))==Error::none);
    CHECK(inbox.pop(message)&&message.text.view()=="0");
    CHECK(inbox.receive(Network::meshtastic,"p","tail")==Error::none);
    IncomingMessage keep{}, target{};
    CHECK(inbox.at(0,keep)&&inbox.at(5,target)&&keep.local_id!=target.local_id);
    CHECK(inbox.remove(target.local_id,message)&&message.text.view()=="6");
    CHECK(!inbox.remove(target.local_id,message)&&inbox.pending()==inbox_capacity-1);
    CHECK(inbox.find(keep.local_id,message)&&message.text.view()=="1");
    CHECK(!inbox.at(inbox.pending(),message)&&!inbox.find(0,message));
    for(std::size_t i=1;i<inbox_capacity;++i){if(i==6)continue;CHECK(inbox.pop(message)&&message.text.view()==std::to_string(i));}
    CHECK(inbox.pop(message)&&message.text.view()=="tail"&&inbox.pending()==0);
    return EXIT_SUCCESS;
}
