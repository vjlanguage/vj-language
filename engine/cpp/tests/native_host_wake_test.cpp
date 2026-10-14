#include "vj/native_host_wake.hpp"
#include <atomic>
#include <cassert>
#include <future>
#include <iostream>
using namespace vj::engine::cpp;
struct Receiver final:NativeCompletionWake{std::atomic<unsigned> calls{0};void notify() noexcept override{++calls;}};
int main(){
    NativeHostWake wake;auto receiver=std::make_shared<Receiver>();
    wake.notify();wake.set_target(receiver);assert(receiver->calls==1);
    auto pending=std::async(std::launch::async,[&]{wake.wait({});});
    assert(pending.wait_for(std::chrono::seconds(2))==std::future_status::ready);pending.get();
    for(unsigned i=0;i<128;++i){
        wake.begin_drain();auto waiting=std::async(std::launch::async,[&]{wake.wait({});});
        wake.notify();wake.notify();assert(waiting.wait_for(std::chrono::seconds(2))==std::future_status::ready);waiting.get();
    }
    assert(receiver->calls==257);wake.set_target({});wake.notify();assert(receiver->calls==257);
    wake.begin_drain();wake.wait(NativeHostWake::Clock::now()-std::chrono::seconds(1));
    auto waiting=std::async(std::launch::async,[&]{wake.wait({});});wake.close();
    assert(waiting.wait_for(std::chrono::seconds(2))==std::future_status::ready);waiting.get();
    wake.notify();assert(receiver->calls==257);
    std::cout<<"Coalesced wake, notification races, deadline and shutdown passed\n";
}
