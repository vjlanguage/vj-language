#include "doctest/doctest.h"

#include "aot_preparation_profile.hpp"

#include <charconv>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

using vj::engine::cpp::AotPreparationProfile;

namespace {

std::uint64_t raw_number(const std::string& text, const char* name) {
    const auto prefix = std::string("\"") + name + "\":\"";
    const auto first = text.find(prefix);
    REQUIRE(first != std::string::npos);
    const auto start = first + prefix.size();
    const auto end = text.find('\"', start);
    REQUIRE(end != std::string::npos);
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(text.data() + start, text.data() + end, value);
    REQUIRE(parsed.ec == std::errc{});
    REQUIRE(parsed.ptr == text.data() + end);
    return value;
}

struct TemporaryPath final {
    const char* path;
    ~TemporaryPath() { if (path) ::unlink(path); }
};

} // namespace

TEST_CASE("AOT preparation profile records enabled scopes and rejects cross-thread use") {
    char path[] = "/tmp/vj-aot-cpu-profile-XXXXXX";
    TemporaryPath cleanup{path};
    const int descriptor = ::mkstemp(path);
    REQUIRE(descriptor >= 0);
    CHECK(::close(descriptor) == 0);
    CHECK(::unsetenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE") == 0);
    {
        AotPreparationProfile disabled("disabled");
        AotPreparationProfile::Scope scope(disabled, AotPreparationProfile::Phase::NativeEmission);
        disabled.complete();
    }
    CHECK(std::filesystem::file_size(path) == 0);
    CHECK(::setenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE", path, 1) == 0);
    {
        AotPreparationProfile enabled("component");
        {
            AotPreparationProfile::Scope scope(enabled, AotPreparationProfile::Phase::NativeEmission);
            volatile std::uint64_t sum = 0;
            for (std::uint64_t index = 0; index < 100000; ++index) sum = sum + index;
            CHECK(sum == 4999950000ULL);
        }
        enabled.complete();
    }
    std::ifstream input(path);
    const std::string text{std::istreambuf_iterator<char>(input), {}};
    CHECK(text.find("\"schema\":5") != std::string::npos);
    CHECK(text.find("\"completed\":true") != std::string::npos);
    CHECK(text.find("\"phase_thread_cpu_ms\":{") != std::string::npos);
    CHECK(text.find("\"native_emission\":{\"calls\":1,") != std::string::npos);
    CHECK(text.find("\"root_preparation\":{\"calls\":0,\"wall_ns\":\"0\",\"thread_cpu_ns\":\"0\"}") != std::string::npos);
    CHECK(raw_number(text, "end_ns") > raw_number(text, "start_ns"));
    CHECK(raw_number(text, "thread_cpu_ns") > 0);
    const auto size = std::filesystem::file_size(path);
    const auto child = ::fork();
    REQUIRE(child >= 0);
    if (child == 0) {
        std::signal(SIGABRT, SIG_DFL);
        const rlimit no_core{0, 0};
        if (::setrlimit(RLIMIT_CORE, &no_core) != 0) ::_exit(98);
        AotPreparationProfile owner("wrong-thread");
        std::thread other([&] {
            AotPreparationProfile::Scope scope(owner, AotPreparationProfile::Phase::NativeEmission);
        });
        other.join();
        ::_exit(99);
    }
    int status = 0;
    CHECK(::waitpid(child, &status, 0) == child);
    CHECK(WIFSIGNALED(status));
    CHECK(WTERMSIG(status) == SIGABRT);
    CHECK(std::filesystem::file_size(path) == size);
    CHECK(::unsetenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE") == 0);
    CHECK(::unlink(path) == 0);
    cleanup.path = nullptr;
}
