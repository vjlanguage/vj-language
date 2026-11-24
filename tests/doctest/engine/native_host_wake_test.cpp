#include "vj/native_host_wake.hpp"
#include <atomic>
#include "doctest/doctest.h"
#include <future>
#include <iostream>
using namespace vj::engine::cpp;
struct Receiver final:NativeCompletionWake{std::atomic<unsigned> calls{0};void notify() noexcept override{++calls;}};
TEST_CASE("native host wake coalescing and shutdown") {
    NativeHostWake wake;auto receiver=std::make_shared<Receiver>();
    wake.notify();wake.set_target(receiver);REQUIRE(receiver->calls==1);
    auto pending=std::async(std::launch::async,[&]{wake.wait({});});
    const auto pending_status = pending.wait_for(std::chrono::seconds(2));
    if (pending_status != std::future_status::ready) wake.close();
    REQUIRE(pending_status == std::future_status::ready);pending.get();
    for(unsigned i=0;i<128;++i){
        wake.begin_drain();auto waiting=std::async(std::launch::async,[&]{wake.wait({});});
        wake.notify();wake.notify();REQUIRE(waiting.wait_for(std::chrono::seconds(2))==std::future_status::ready);waiting.get();
    }
    REQUIRE(receiver->calls==257);wake.set_target({});wake.notify();REQUIRE(receiver->calls==257);
    wake.begin_drain();wake.wait(NativeHostWake::Clock::now()-std::chrono::seconds(1));
    auto waiting=std::async(std::launch::async,[&]{wake.wait({});});wake.close();
    REQUIRE(waiting.wait_for(std::chrono::seconds(2))==std::future_status::ready);waiting.get();
    wake.notify();REQUIRE(receiver->calls==257);
    std::cout<<"Coalesced wake, notification races, deadline and shutdown passed\n";
}
