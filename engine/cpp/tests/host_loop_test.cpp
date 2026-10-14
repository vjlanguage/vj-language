#include "vj/host_loop.hpp"
#include "vj/http_transport.hpp"
#include "vj/process_shutdown.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <limits>
using namespace vj::engine::cpp;
void test_process_signal_ownership() {
    struct sigaction before_int{}, before_term{};
    assert(sigaction(SIGINT, nullptr, &before_int) == 0);
    assert(sigaction(SIGTERM, nullptr, &before_term) == 0);
    HostLoop loop;
    const auto owner = std::this_thread::get_id();
    for (int signal : {SIGTERM, SIGINT}) {
        bool completed = false;
        loop.retain_work();
        {
            ProcessShutdown shutdown(loop, [&] {
                assert(std::this_thread::get_id() == owner);
                if (!completed) { completed = true; loop.release_work(); }
            });
            bool rejected = false;
            try { ProcessShutdown duplicate(loop, [] {}); }
            catch (const std::runtime_error&) { rejected = true; }
            assert(rejected);
            // A burst of requests arriving before run must
            // remain latched and never block the signal handler.
            for (unsigned i = 0; i < 20000; ++i) assert(raise(signal) == 0);
            loop.run();
            assert(completed && shutdown.requested() && !shutdown.failed());
        }
        struct sigaction after_int{}, after_term{};
        assert(sigaction(SIGINT, nullptr, &after_int) == 0);
        assert(sigaction(SIGTERM, nullptr, &after_term) == 0);
        assert(after_int.sa_handler == before_int.sa_handler);
        assert(after_term.sa_handler == before_term.sa_handler);
        assert(after_int.sa_flags == before_int.sa_flags);
        assert(after_term.sa_flags == before_term.sa_flags);
        for (int member = 1; member < NSIG; ++member) {
            assert(sigismember(&after_int.sa_mask, member) == sigismember(&before_int.sa_mask, member));
            assert(sigismember(&after_term.sa_mask, member) == sigismember(&before_term.sa_mask, member));
        }
    }
}
void test_worker_completion_without_listener() {
    HostLoop loop;
    bool rejected = false;
    try { HostLoop duplicate; } catch (const std::logic_error&) { rejected = true; }
    assert(rejected);
    const auto owner = std::this_thread::get_id();
    unsigned completed = 0;
    constexpr unsigned workers = 4, jobs = 100;
    for (unsigned i = 0; i < workers * jobs; ++i) loop.retain_work();
    std::array<std::thread,workers> producers;
    for (auto& producer : producers) producer = std::thread([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        for (unsigned i = 0; i < jobs; ++i) loop.post([&] {
            assert(std::this_thread::get_id() == owner);
            ++completed; loop.release_work();
        });
    });
    loop.run();
    for (auto& producer : producers) producer.join();
    assert(completed == workers * jobs);
    rejected = false;
    try { loop.release_work(); } catch (const std::logic_error&) { rejected = true; }
    assert(rejected);
    loop.retain_work();
    loop.post([&] {
        bool recursive = false;
        try { loop.run(); } catch (const std::logic_error&) { recursive = true; }
        assert(recursive); ++completed; loop.release_work();
    });
    loop.run();
    assert(completed == workers * jobs + 1);
    loop.retain_work();
    loop.retain_work();
    loop.post([&] {
        struct Retire { HostLoop& loop; ~Retire() { loop.release_work(); } } retire{loop};
        throw std::runtime_error("completion failure");
    });
    loop.post([&] { ++completed; loop.release_work(); });
    bool propagated = false;
    try { loop.run(); } catch (const std::runtime_error& error) {
        propagated = std::string(error.what()) == "completion failure";
    }
    assert(propagated && completed == workers * jobs + 2);
    loop.retain_work();
    loop.post([&] { ++completed; loop.release_work(); });
    loop.run();
    assert(completed == workers * jobs + 3);
}
void test_services_borrow_loop() {
    HostLoop loop;
    std::string error;
    HttpTransport remaining(loop, [](auto,auto) {}, [](auto) {});
    assert(remaining.listen("127.0.0.1",0,1024,error));
    {
        HttpTransport temporary(loop, [](auto,auto) {}, [](auto) {});
        assert(temporary.listen("127.0.0.1",0,1024,error));
        temporary.close();
        // Destroy without running deferred close; the weak callback must not
        // access the destroyed service or free another service's loop.
    }
    loop.retain_work();
    bool settled = false;
    std::thread worker([&] { loop.post([&] {
        settled = true; remaining.close(); loop.release_work();
    }); });
    loop.run(); worker.join(); assert(settled);
}
void test_sources_mutate_during_run() {
    HostLoop loop;
    int first = 0, removed = 0;
    std::array<int, 100> added{};
    unsigned completed = 0;
    loop.retain_work();
    loop.post([&] {
        loop.watch(&first, [&] {
            loop.unwatch(&first);
            loop.unwatch(&removed);
            for (auto& key : added) {
                auto* identity = &key;
                loop.watch(identity, [&, identity] {
                    loop.unwatch(identity);
                    if (++completed == added.size()) loop.release_work();
                });
            }
            loop.wake();
        });
        loop.watch(&removed, [] { assert(false); });
    });
    loop.run();
    assert(completed == added.size());
}

void test_source_wakeup_timer() {
    HostLoop loop;
    int key = 0;
    bool expired = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(5);
    loop.retain_work();
    loop.watch(&key, [&] {
        if (std::chrono::steady_clock::now() < deadline) {
            loop.arm_wakeup(&key, std::chrono::milliseconds(1));
            return;
        }
        expired = true;
        // Removal during dispatch retires the timer before callback storage.
        loop.unwatch(&key);
        loop.release_work();
    });
    loop.arm_wakeup(&key, std::chrono::milliseconds(100));
    loop.arm_wakeup(&key, std::chrono::milliseconds(5));
    loop.run();
    assert(expired);

    loop.watch(&key, [] {});
    loop.arm_wakeup(&key, std::chrono::milliseconds(100));
    loop.cancel_wakeup(&key);
    // A disarmed timer cannot keep an otherwise idle program alive.
    loop.run();
    loop.arm_wakeup(&key, std::chrono::milliseconds(100));
    loop.unwatch(&key);
    loop.run();
    bool rejected = false;
    try { loop.arm_wakeup(&key, std::chrono::milliseconds(1)); }
    catch (const std::logic_error&) { rejected = true; }
    assert(rejected);
    loop.watch(&key, [] {});
    rejected = false;
    try { loop.arm_wakeup(&key, std::chrono::milliseconds(0)); }
    catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    rejected = false;
    try { loop.arm_wakeup(&key, std::chrono::milliseconds(static_cast<long long>(std::numeric_limits<int>::max()) + 1)); }
    catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    std::thread other([&] {
        bool owner_rejected = false;
        try { loop.arm_wakeup(&key, std::chrono::milliseconds(1)); }
        catch (const std::logic_error&) { owner_rejected = true; }
        assert(owner_rejected);
        owner_rejected = false;
        try { loop.cancel_wakeup(&key); }
        catch (const std::logic_error&) { owner_rejected = true; }
        assert(owner_rejected);
    });
    other.join();
    loop.unwatch(&key);
}

int main() {
    test_source_wakeup_timer();
    test_process_signal_ownership();
    test_sources_mutate_during_run();
    test_worker_completion_without_listener();
    test_services_borrow_loop();
    test_worker_completion_without_listener();
}
