#include "vj/host_loop.hpp"
#include "Loop.h"
#include "support/isolated_module_runner.hpp"
#include "support/require.hpp"
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>
#include <utility>
#include <vector>

using namespace vj::engine::cpp;

namespace {
struct SourceState {
    HostLoop* loop = nullptr;
    bool ready = false;
    unsigned drains = 0;
    unsigned ready_drains = 0;
};

void unrelated_timer(us_timer_t* timer) {
    auto* loop = *static_cast<HostLoop**>(us_timer_ext(timer));
    us_timer_close(timer);
    loop->release_work();
}

void source_drain_requires_readiness_signal() {
    HostLoop loop;
    SourceState state{&loop};
    loop.watch(&state, [&] {
        ++state.drains;
        if (!state.ready) return;
        state.ready = false;
        ++state.ready_drains;
        loop.release_work();
    });

    auto* native_loop = reinterpret_cast<us_loop_t*>(uWS::Loop::get());
    auto* timer = us_create_timer(native_loop, 0, sizeof(HostLoop*));
    VJ_TEST_REQUIRE(timer);
    *static_cast<HostLoop**>(us_timer_ext(timer)) = &loop;
    loop.retain_work();
    us_timer_set(timer, unrelated_timer, 1, 0);
    loop.run();
    VJ_TEST_REQUIRE(state.drains == 0 && state.ready_drains == 0);

    loop.retain_work();
    std::thread worker([&] {
        state.ready = true;
        loop.wake();
    });
    worker.join();
    VJ_TEST_REQUIRE(loop.has_pending_wake());
    loop.run();
    VJ_TEST_REQUIRE(!loop.has_pending_wake());
    VJ_TEST_REQUIRE(state.ready_drains == 1 && state.drains == 1);

    loop.retain_work();
    state.ready = true;
    loop.arm_wakeup(&state, std::chrono::milliseconds(1));
    loop.run();
    VJ_TEST_REQUIRE(state.ready_drains == 2 && state.drains == 2);
    loop.unwatch(&state);
}

struct WakeRaceState {
    HostLoop* loop = nullptr;
    std::atomic<unsigned> ready{0};
    std::atomic<bool> first_drain{false};
    unsigned drained = 0;
    us_timer_t* timeout = nullptr;
};

void wake_race_timeout(us_timer_t* timer) {
    auto* state = *static_cast<WakeRaceState**>(us_timer_ext(timer));
    state->timeout = nullptr;
    us_timer_close(timer);
    state->first_drain.store(true, std::memory_order_release);
    state->loop->release_work();
    state->loop->release_work();
}

void wake_during_owner_drain_is_not_lost() {
    HostLoop loop;
    WakeRaceState state{&loop};
    loop.watch(&state, [&] {
        const auto generation = state.ready.exchange(0, std::memory_order_acq_rel);
        if (generation == 0) return;
        ++state.drained;
        if (generation == 1) {
            state.first_drain.store(true, std::memory_order_release);
            return;
        }
        VJ_TEST_REQUIRE(generation == 2);
        us_timer_close(state.timeout);
        state.timeout = nullptr;
        loop.release_work();
        loop.release_work();
    });

    auto* native_loop = reinterpret_cast<us_loop_t*>(uWS::Loop::get());
    state.timeout = us_create_timer(native_loop, 0, sizeof(WakeRaceState*));
    VJ_TEST_REQUIRE(state.timeout);
    *static_cast<WakeRaceState**>(us_timer_ext(state.timeout)) = &state;
    loop.retain_work();
    loop.retain_work();
    us_timer_set(state.timeout, wake_race_timeout, 100, 0);

    std::thread worker([&] {
        state.ready.store(1, std::memory_order_release);
        loop.wake();
        while (!state.first_drain.load(std::memory_order_acquire))
            std::this_thread::yield();
        state.ready.store(2, std::memory_order_release);
        loop.wake();
    });
    loop.run();
    worker.join();
    VJ_TEST_REQUIRE(state.drained == 2);
    loop.unwatch(&state);
}

void wake_handlers_precede_deferred_callbacks() {
    HostLoop loop;
    std::vector<unsigned> order;
    int source_key = 0;
    auto* native_loop = uWS::Loop::get();
    loop.watch(&source_key, [&] {
        order.push_back(1);
        loop.retain_work();
        native_loop->defer([&] {
            order.push_back(3);
            loop.release_work();
        });
    });
    loop.retain_work();
    native_loop->defer([&] {
        order.push_back(2);
        loop.release_work();
    });
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(order == std::vector<unsigned>({1, 2, 3}));
    loop.unwatch(&source_key);
}

void home_and_xdg_state_are_module_scoped() {
    const auto root = vj::test::module_temp_root();
    const std::pair<const char*, const char*> directories[] = {
        {"HOME", "home"},
        {"XDG_CACHE_HOME", "xdg/cache"},
        {"XDG_CONFIG_HOME", "xdg/config"},
        {"XDG_DATA_HOME", "xdg/data"},
        {"XDG_STATE_HOME", "xdg/state"},
        {"XDG_RUNTIME_DIR", "xdg/runtime"},
        {"TMPDIR", "tmp"},
        {"TMP", "tmp"},
        {"TEMP", "tmp"},
    };
    for (const auto& [variable, relative] : directories) {
        const char* value = std::getenv(variable);
        VJ_TEST_REQUIRE(value != nullptr &&
            std::filesystem::path(value) == root / relative &&
            std::filesystem::is_directory(value));
    }
}

void output_files_are_module_scoped(std::string_view module) {
    for (const char* variable : vj::test::module_output_variables) {
        const char* value = std::getenv(variable);
        VJ_TEST_REQUIRE(value != nullptr);
        const auto path = std::filesystem::path(value);
        VJ_TEST_REQUIRE(path.parent_path().filename() == variable);
        VJ_TEST_REQUIRE(path.parent_path().parent_path().parent_path().filename() == module);
        VJ_TEST_REQUIRE(path.parent_path().parent_path().parent_path().parent_path().filename() == "modules");
        VJ_TEST_REQUIRE(path.lexically_normal().string().starts_with(
            vj::test::module_temp_root().string() + std::string(1, std::filesystem::path::preferred_separator)));
        VJ_TEST_REQUIRE(std::filesystem::is_directory(path.parent_path()));
    }
}

void failed_module_does_not_skip_following_module() {
    home_and_xdg_state_are_module_scoped();
    const auto marker = vj::test::module_temp_root() / "following-module-ran";
    std::error_code error;
    std::filesystem::remove(marker, error);
    VJ_TEST_REQUIRE(::unsetenv("VJ_GA_TEST_MODULE") == 0);

    vj::test::IsolatedModuleRunner nested;
    const std::string shared_output = "shared-output.json";
    for (const char* variable : vj::test::module_output_variables)
        VJ_TEST_REQUIRE(::setenv(variable, shared_output.c_str(), 1) == 0);
    char executable[] = "nested-module-runner";
    char* arguments[]{executable};
    VJ_TEST_REQUIRE(nested.configure(1, arguments, "nested runner" ) == 0);
    nested.run("intentional_failure", [] { ::_exit(1); });
    nested.run("following_module", [&] {
        home_and_xdg_state_are_module_scoped();
        output_files_are_module_scoped("following_module");
        std::ofstream output(marker);
        VJ_TEST_REQUIRE(output.good());
        output << "ran\n";
        VJ_TEST_REQUIRE(output.good());
    });
    const auto first_output = vj::test::module_temp_root() / "first-output-path";
    const auto second_output = vj::test::module_temp_root() / "second-output-path";
    nested.run("following_module", [&] {
        output_files_are_module_scoped("following_module");
        const char* value = std::getenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE");
        VJ_TEST_REQUIRE(value != nullptr);
        std::ofstream output(first_output);
        VJ_TEST_REQUIRE(output.good());
        output << value << '\n';
        VJ_TEST_REQUIRE(output.good());
    });
    nested.run("following_module", [&] {
        output_files_are_module_scoped("following_module");
        const char* value = std::getenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE");
        VJ_TEST_REQUIRE(value != nullptr);
        std::ofstream output(second_output);
        VJ_TEST_REQUIRE(output.good());
        output << value << '\n';
        VJ_TEST_REQUIRE(output.good());
    });
    VJ_TEST_REQUIRE(nested.finish() == 1);
    VJ_TEST_REQUIRE(std::filesystem::exists(marker));
    std::ifstream first(first_output), second(second_output);
    std::string first_path, second_path;
    VJ_TEST_REQUIRE(std::getline(first, first_path) && std::getline(second, second_path));
    VJ_TEST_REQUIRE(first_path != second_path);
    std::filesystem::remove(first_output, error);
    VJ_TEST_REQUIRE(!error);
    std::filesystem::remove(second_output, error);
    VJ_TEST_REQUIRE(!error);
    std::filesystem::remove(marker, error);
    VJ_TEST_REQUIRE(!error);
}
}

int main(int argc, char** argv) {
    vj::test::IsolatedModuleRunner modules;
    const int configured = modules.configure(argc, argv, "host-loop readiness");
    if (configured != 0) return configured;
    modules.run("source_drain_requires_readiness_signal", source_drain_requires_readiness_signal);
    modules.run("wake_during_owner_drain_is_not_lost", wake_during_owner_drain_is_not_lost);
    modules.run("wake_handlers_precede_deferred_callbacks", wake_handlers_precede_deferred_callbacks);
    modules.run("failed_module_does_not_skip_following_module", failed_module_does_not_skip_following_module);
    return modules.finish();
}
