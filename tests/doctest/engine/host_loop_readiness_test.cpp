#include "vj/host_loop.hpp"
#include "Loop.h"
#include "isolated_doctest.hpp"
#include "support/isolated_module_runner.hpp"
#include "doctest/doctest.h"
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
    REQUIRE_UNARY(timer);
    *static_cast<HostLoop**>(us_timer_ext(timer)) = &loop;
    loop.retain_work();
    us_timer_set(timer, unrelated_timer, 1, 0);
    loop.run();
    REQUIRE_UNARY(state.drains == 0 && state.ready_drains == 0);

    loop.retain_work();
    std::thread worker([&] {
        state.ready = true;
        loop.wake();
    });
    worker.join();
    REQUIRE_UNARY(loop.has_pending_wake());
    loop.run();
    REQUIRE_UNARY(!loop.has_pending_wake());
    REQUIRE_UNARY(state.ready_drains == 1 && state.drains == 1);

    loop.retain_work();
    state.ready = true;
    loop.arm_wakeup(&state, std::chrono::milliseconds(1));
    loop.run();
    REQUIRE_UNARY(state.ready_drains == 2 && state.drains == 2);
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
        REQUIRE_UNARY(generation == 2);
        us_timer_close(state.timeout);
        state.timeout = nullptr;
        loop.release_work();
        loop.release_work();
    });

    auto* native_loop = reinterpret_cast<us_loop_t*>(uWS::Loop::get());
    state.timeout = us_create_timer(native_loop, 0, sizeof(WakeRaceState*));
    REQUIRE_UNARY(state.timeout);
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
    REQUIRE_UNARY(state.drained == 2);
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

    REQUIRE_UNARY(order == std::vector<unsigned>({1, 2, 3}));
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
        REQUIRE_UNARY(value != nullptr &&
            std::filesystem::path(value) == root / relative &&
            std::filesystem::is_directory(value));
    }
}

void output_files_are_module_scoped(std::string_view module) {
    for (const char* variable : vj::test::module_output_variables) {
        const char* value = std::getenv(variable);
        REQUIRE_UNARY(value != nullptr);
        const auto path = std::filesystem::path(value);
        REQUIRE_UNARY(path.parent_path().filename() == variable);
        REQUIRE_UNARY(path.parent_path().parent_path().parent_path().filename() == module);
        REQUIRE_UNARY(path.parent_path().parent_path().parent_path().parent_path().filename() == "modules");
        REQUIRE_UNARY(path.lexically_normal().string().starts_with(
            vj::test::module_temp_root().string() + std::string(1, std::filesystem::path::preferred_separator)));
        REQUIRE_UNARY(std::filesystem::is_directory(path.parent_path()));
    }
}

void failed_module_does_not_skip_following_module() {
    home_and_xdg_state_are_module_scoped();
    const auto marker = vj::test::module_temp_root() / "following-module-ran";
    std::error_code error;
    std::filesystem::remove(marker, error);
    REQUIRE_UNARY(::unsetenv("VJ_GA_TEST_MODULE") == 0);

    vj::test::IsolatedModuleRunner nested;
    const std::string shared_output = "shared-output.json";
    for (const char* variable : vj::test::module_output_variables)
        REQUIRE_UNARY(::setenv(variable, shared_output.c_str(), 1) == 0);
    char executable[] = "nested-module-runner";
    char* arguments[]{executable};
    REQUIRE_UNARY(nested.configure(1, arguments, "nested runner" ) == 0);
    nested.run("intentional_failure", [] { ::_exit(1); });
    nested.run("following_module", [&] {
        home_and_xdg_state_are_module_scoped();
        output_files_are_module_scoped("following_module");
        std::ofstream output(marker);
        REQUIRE_UNARY(output.good());
        output << "ran\n";
        REQUIRE_UNARY(output.good());
    });
    const auto first_output = vj::test::module_temp_root() / "first-output-path";
    const auto second_output = vj::test::module_temp_root() / "second-output-path";
    nested.run("following_module", [&] {
        output_files_are_module_scoped("following_module");
        const char* value = std::getenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE");
        REQUIRE_UNARY(value != nullptr);
        std::ofstream output(first_output);
        REQUIRE_UNARY(output.good());
        output << value << '\n';
        REQUIRE_UNARY(output.good());
    });
    nested.run("following_module", [&] {
        output_files_are_module_scoped("following_module");
        const char* value = std::getenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE");
        REQUIRE_UNARY(value != nullptr);
        std::ofstream output(second_output);
        REQUIRE_UNARY(output.good());
        output << value << '\n';
        REQUIRE_UNARY(output.good());
    });
    REQUIRE_UNARY(nested.finish() == 1);
    REQUIRE_UNARY(std::filesystem::exists(marker));
    std::ifstream first(first_output), second(second_output);
    std::string first_path, second_path;
    REQUIRE_UNARY(std::getline(first, first_path) && std::getline(second, second_path));
    REQUIRE_UNARY(first_path != second_path);
    std::filesystem::remove(first_output, error);
    REQUIRE_UNARY(!error);
    std::filesystem::remove(second_output, error);
    REQUIRE_UNARY(!error);
    std::filesystem::remove(marker, error);
    REQUIRE_UNARY(!error);
}
}

TEST_CASE("source_drain_requires_readiness_signal") {
    source_drain_requires_readiness_signal();
}

TEST_CASE("wake_during_owner_drain_is_not_lost") {
    wake_during_owner_drain_is_not_lost();
}

TEST_CASE("wake_handlers_precede_deferred_callbacks") {
    wake_handlers_precede_deferred_callbacks();
}

TEST_CASE("failed_module_does_not_skip_following_module") {
    failed_module_does_not_skip_following_module();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "host-loop readiness");
}
