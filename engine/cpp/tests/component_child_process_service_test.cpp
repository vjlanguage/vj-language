#include "vj/component_child_process_service.hpp"
#include "support/require.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif

using vj::engine::cpp::ComponentChildProcess;

int main(int argc, char** argv) {
#if defined(__APPLE__) || defined(__linux__)
    if (argc == 2 && std::strcmp(argv[1], "--echo-child") == 0) {
        std::array<std::uint8_t, 3> input{};
        std::size_t collected = 0;
        while (collected < input.size()) {
            const auto count = ::read(STDIN_FILENO, input.data() + collected, input.size() - collected);
            if (count <= 0) return 4;
            collected += static_cast<std::size_t>(count);
        }
        if (::write(STDOUT_FILENO, input.data(), input.size()) != static_cast<ssize_t>(input.size()) ||
            ::write(STDERR_FILENO, "diagnostic", 10) != 10) return 5;
        return 17;
    }
    if (argc == 2 && std::strcmp(argv[1], "--idle-child") == 0) {
        (void)::sleep(10);
        return 0;
    }
    if (argc == 2 && std::strcmp(argv[1], "--exit-child") == 0) return 0;
    if (argc == 2 && std::strcmp(argv[1], "--cwd-child") == 0) {
        std::array<char, 4096> directory{};
        if (!::getcwd(directory.data(), directory.size())) return 6;
        const auto length = std::strlen(directory.data());
        return ::write(STDOUT_FILENO, directory.data(), length) == static_cast<ssize_t>(length) ? 0 : 7;
    }

    std::string error;
    const auto executable = std::filesystem::canonical(argv[0]).string();
    const std::string arguments[]{"--echo-child"};
    auto child = ComponentChildProcess::launch(executable, arguments,
        std::filesystem::current_path().string(), error);
    VJ_TEST_REQUIRE(child && error.empty());
    const std::array<std::uint8_t, 3> request{'a', 0, 'b'};
    VJ_TEST_REQUIRE(child->write_stdin(request, [] { return false; }, error));
    VJ_TEST_REQUIRE(child->close_stdin(error));
    std::vector<std::uint8_t> response;
    ComponentChildProcess::Read part;
    while (response.size() < request.size()) {
        VJ_TEST_REQUIRE(child->read_stdout(2, [] { return false; }, part, error));
        VJ_TEST_REQUIRE(!part.eof);
        response.insert(response.end(), part.bytes.begin(), part.bytes.end());
    }
    VJ_TEST_REQUIRE(response == std::vector<std::uint8_t>(request.begin(), request.end()));
    VJ_TEST_REQUIRE(child->read_stdout(2, [] { return false; }, part, error));
    VJ_TEST_REQUIRE(part.eof && part.bytes.empty());
    VJ_TEST_REQUIRE(child->read_stderr(64, [] { return false; }, part, error));
    VJ_TEST_REQUIRE(std::string(part.bytes.begin(), part.bytes.end()) == "diagnostic");
    int status = 0;
    VJ_TEST_REQUIRE(child->wait([] { return false; }, status, error) && status == 17);
    VJ_TEST_REQUIRE(child->wait([] { return false; }, status, error) && status == 17);
    child->close();

    const std::string idle_args[]{"--idle-child"};
    auto idle = ComponentChildProcess::launch(executable, idle_args, "", error);
    VJ_TEST_REQUIRE(idle);
    int checks = 0;
    VJ_TEST_REQUIRE(!idle->read_stdout(64, [&] { return ++checks > 1; }, part, error));
    VJ_TEST_REQUIRE(error == "child process operation cancelled");
    VJ_TEST_REQUIRE(idle->terminate(error));
    VJ_TEST_REQUIRE(idle->wait([] { return false; }, status, error) && status >= 128);

    auto blocked_writer = ComponentChildProcess::launch(executable, idle_args, "", error);
    VJ_TEST_REQUIRE(blocked_writer);
    const std::vector<std::uint8_t> large_request(1024 * 1024, 'x');
    checks = 0;
    VJ_TEST_REQUIRE(!blocked_writer->write_stdin(large_request,
        [&] { return ++checks > 5; }, error));
    VJ_TEST_REQUIRE(error == "child process operation cancelled");
    VJ_TEST_REQUIRE(blocked_writer->terminate(error));
    VJ_TEST_REQUIRE(blocked_writer->wait([] { return false; }, status, error) && status >= 128);

    const std::string cwd_args[]{"--cwd-child"};
    auto changed_directory = ComponentChildProcess::launch(executable, cwd_args, "/", error);
    VJ_TEST_REQUIRE(changed_directory);
    VJ_TEST_REQUIRE(changed_directory->read_stdout(64, [] { return false; }, part, error));
    VJ_TEST_REQUIRE(std::string(part.bytes.begin(), part.bytes.end()) == "/");
    VJ_TEST_REQUIRE(changed_directory->wait([] { return false; }, status, error) && status == 0);

    const std::string exit_args[]{"--exit-child"};
    auto closed_writer = ComponentChildProcess::launch(executable, exit_args, "", error);
    VJ_TEST_REQUIRE(closed_writer);
    VJ_TEST_REQUIRE(closed_writer->wait([] { return false; }, status, error) && status == 0);
    VJ_TEST_REQUIRE(!closed_writer->write_stdin(request, [] { return false; }, error));
    VJ_TEST_REQUIRE(!error.empty());

    auto missing = ComponentChildProcess::launch("/vj-no-such-child", {}, "", error);
    VJ_TEST_REQUIRE(!missing && !error.empty());
    std::cout << "raw child stdin/stdout/stderr, EOF, exit, cancellation, and close passed\n";
#else
    (void)argc; (void)argv;
    std::cout << "child process service is unavailable on this target\n";
#endif
}
