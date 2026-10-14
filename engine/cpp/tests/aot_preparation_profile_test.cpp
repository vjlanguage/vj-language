#include "aot_preparation_profile.hpp"
#include <cassert>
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
std::uint64_t raw_number(const std::string& text, const char* name) {
    const auto prefix = std::string("\"") + name + "\":\"";
    const auto first = text.find(prefix);
    assert(first != std::string::npos);
    const auto start = first + prefix.size();
    const auto end = text.find('"', start);
    assert(end != std::string::npos);
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(text.data() + start, text.data() + end, value);
    assert(parsed.ec == std::errc{} && parsed.ptr == text.data() + end);
    return value;
}
int main() {
    char path[] = "/tmp/vj-aot-cpu-profile-XXXXXX";
    const int descriptor = ::mkstemp(path);
    assert(descriptor >= 0 && ::close(descriptor) == 0);
    assert(::unsetenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE") == 0);
    {
        AotPreparationProfile disabled("disabled");
        AotPreparationProfile::Scope scope(disabled, AotPreparationProfile::Phase::NativeEmission);
        disabled.complete();
    }
    assert(std::filesystem::file_size(path) == 0);
    assert(::setenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE", path, 1) == 0);
    {
        AotPreparationProfile enabled("component");
        {
            AotPreparationProfile::Scope scope(enabled, AotPreparationProfile::Phase::NativeEmission);
            volatile std::uint64_t sum = 0;
            for (std::uint64_t index = 0; index < 100000; ++index) sum = sum + index;
            assert(sum == 4999950000ULL);
        }
        enabled.complete();
    }
    std::ifstream input(path);
    const std::string text{std::istreambuf_iterator<char>(input), {}};
    assert(text.find("\"schema\":5") != std::string::npos);
    assert(text.find("\"completed\":true") != std::string::npos);
    assert(text.find("\"phase_thread_cpu_ms\":{") != std::string::npos);
    assert(text.find("\"native_emission\":{\"calls\":1,") != std::string::npos);
    assert(text.find("\"root_preparation\":{\"calls\":0,\"wall_ns\":\"0\",\"thread_cpu_ns\":\"0\"}") != std::string::npos);
    assert(raw_number(text, "end_ns") > raw_number(text, "start_ns"));
    assert(raw_number(text, "thread_cpu_ns") > 0);
    const auto size = std::filesystem::file_size(path);
    const auto child = ::fork();
    assert(child >= 0);
    if (child == 0) {
        const rlimit no_core{0, 0};
        assert(::setrlimit(RLIMIT_CORE, &no_core) == 0);
        AotPreparationProfile owner("wrong-thread");
        std::thread other([&] {
            AotPreparationProfile::Scope scope(owner, AotPreparationProfile::Phase::NativeEmission);
        });
        other.join();
        ::_exit(99);
    }
    int status = 0;
    assert(::waitpid(child, &status, 0) == child);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    assert(std::filesystem::file_size(path) == size);
    assert(::unsetenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE") == 0);
    assert(::unlink(path) == 0);
}
