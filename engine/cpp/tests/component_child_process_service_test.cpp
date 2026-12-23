#include "vj/component_child_process_service.hpp"
#include "vj/component_child_process_operations.hpp"
#include "support/require.hpp"

#include <array>
#include <csignal>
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
    if (argc == 2 && std::strcmp(argv[1], "--ignore-term-child") == 0) {
        std::signal(SIGTERM, SIG_IGN);
        if (::write(STDOUT_FILENO, "ready", 5) != 5) return 10;
        (void)::sleep(10);
        return 0;
    }
    if (argc == 2 && std::strcmp(argv[1], "--exit-child") == 0) return 0;
    if (argc == 2 && std::strcmp(argv[1], "--eof-child") == 0) {
        std::array<char, 128> buffer{};
        for (;;) {
            const auto count = ::read(STDIN_FILENO, buffer.data(), buffer.size());
            if (count == 0) break;
            if (count < 0) return 8;
        }
        return ::write(STDOUT_FILENO, "done", 4) == 4 ? 0 : 9;
    }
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

    vj::engine::cpp::ComponentChildProcessOperations operations;
    auto scope = operations.create_scope(error);
    VJ_TEST_REQUIRE(scope);
    auto token = operations.launch(scope, executable, arguments, "", error);
    VJ_TEST_REQUIRE(token);
    auto pending_read = operations.submit(scope, *token,
        vj::engine::cpp::ComponentChildProcessOperations::Kind::ReadStdout, 64, {}, error);
    auto pending_diagnostic = operations.submit(scope, *token,
        vj::engine::cpp::ComponentChildProcessOperations::Kind::ReadStderr, 64, {}, error);
    auto pending_exit = operations.submit(scope, *token,
        vj::engine::cpp::ComponentChildProcessOperations::Kind::Wait, 0, {}, error);
    auto pending_write = operations.submit(scope, *token,
        vj::engine::cpp::ComponentChildProcessOperations::Kind::WriteStdin, 0, request, error);
    VJ_TEST_REQUIRE(pending_read && pending_diagnostic && pending_exit && pending_write);
    bool read_seen = false, diagnostic_seen = false, exit_seen = false, write_seen = false;
    for (int attempt = 0; attempt < 100 && !(read_seen && diagnostic_seen && exit_seen && write_seen); ++attempt) {
        (void)operations.wait_for(std::chrono::milliseconds(50), error);
        VJ_TEST_REQUIRE(error.empty());
        while (auto delivery = operations.pop(error)) {
            VJ_TEST_REQUIRE(delivery->outcome == decltype(operations)::Inbox::Outcome::Success);
            VJ_TEST_REQUIRE(delivery->payload && delivery->payload->error.empty());
            if (delivery->handle == *pending_read) {
                read_seen = true;
                VJ_TEST_REQUIRE(delivery->payload->bytes == std::vector<std::uint8_t>(request.begin(), request.end()));
            } else if (delivery->handle == *pending_diagnostic) {
                diagnostic_seen = true;
                VJ_TEST_REQUIRE(std::string(delivery->payload->bytes.begin(), delivery->payload->bytes.end()) == "diagnostic");
            } else if (delivery->handle == *pending_exit) {
                exit_seen = true;
                VJ_TEST_REQUIRE(delivery->payload->number == 17);
            } else if (delivery->handle == *pending_write) {
                write_seen = true;
                VJ_TEST_REQUIRE(delivery->payload->number == 3);
            } else VJ_TEST_REQUIRE(false);
        }
    }
    VJ_TEST_REQUIRE(read_seen && diagnostic_seen && exit_seen && write_seen);
    auto pending_eof = operations.submit(scope, *token,
        vj::engine::cpp::ComponentChildProcessOperations::Kind::ReadStdout, 64, {}, error);
    VJ_TEST_REQUIRE(pending_eof);
    VJ_TEST_REQUIRE(operations.wait_for(std::chrono::seconds(1), error));
    auto eof_delivery = operations.pop(error);
    VJ_TEST_REQUIRE(eof_delivery && eof_delivery->handle == *pending_eof &&
        eof_delivery->payload && eof_delivery->payload->eof);

    auto cancelled_scope = operations.create_scope(error);
    VJ_TEST_REQUIRE(cancelled_scope);
    auto idle_token = operations.launch(cancelled_scope, executable, idle_args, "", error);
    VJ_TEST_REQUIRE(idle_token);
    auto pending_cancel = operations.submit(cancelled_scope, *idle_token,
        vj::engine::cpp::ComponentChildProcessOperations::Kind::ReadStdout, 64, {}, error);
    VJ_TEST_REQUIRE(pending_cancel);
    VJ_TEST_REQUIRE(operations.cancel_scope(cancelled_scope, error));
    VJ_TEST_REQUIRE(operations.wait_for(std::chrono::seconds(1), error));
    auto cancelled_delivery = operations.pop(error);
    VJ_TEST_REQUIRE(cancelled_delivery && cancelled_delivery->handle == *pending_cancel &&
        cancelled_delivery->outcome == decltype(operations)::Inbox::Outcome::Cancelled);

    auto ready_scope = operations.create_scope(error);
    auto ready_token = operations.launch(ready_scope, executable, exit_args, "", error);
    VJ_TEST_REQUIRE(ready_token);
    auto ready_wait = operations.submit(ready_scope, *ready_token,
        decltype(operations)::Kind::Wait, 0, {}, error);
    VJ_TEST_REQUIRE(ready_wait && operations.wait_for(std::chrono::seconds(1), error));
    VJ_TEST_REQUIRE(operations.close_child(ready_scope, *ready_token, error));
    auto ready_cancelled = operations.pop(error);
    VJ_TEST_REQUIRE(ready_cancelled && ready_cancelled->handle == *ready_wait &&
        ready_cancelled->outcome == decltype(operations)::Inbox::Outcome::Cancelled);

    auto running_scope = operations.create_scope(error);
    auto running_token = operations.launch(running_scope, executable, idle_args, "", error);
    VJ_TEST_REQUIRE(running_token);
    auto running_read = operations.submit(running_scope, *running_token,
        decltype(operations)::Kind::ReadStdout, 64, {}, error);
    VJ_TEST_REQUIRE(running_read && operations.close_child(running_scope, *running_token, error));
    VJ_TEST_REQUIRE(operations.wait_for(std::chrono::seconds(1), error));
    auto running_cancelled = operations.pop(error);
    VJ_TEST_REQUIRE(running_cancelled && running_cancelled->handle == *running_read &&
        running_cancelled->outcome == decltype(operations)::Inbox::Outcome::Cancelled);

    auto eof_scope = operations.create_scope(error);
    const std::string eof_args[]{"--eof-child"};
    auto eof_token = operations.launch(eof_scope, executable, eof_args, "", error);
    VJ_TEST_REQUIRE(eof_token);
    auto write_before_close = operations.submit(eof_scope, *eof_token,
        decltype(operations)::Kind::WriteStdin, 0, request, error);
    VJ_TEST_REQUIRE(write_before_close && operations.wait_for(std::chrono::seconds(1), error));
    auto written = operations.pop(error);
    VJ_TEST_REQUIRE(written && written->handle == *write_before_close &&
        written->payload && written->payload->number == 3);
    auto close_input = operations.submit(eof_scope, *eof_token,
        decltype(operations)::Kind::CloseStdin, 0, {}, error);
    VJ_TEST_REQUIRE(close_input && operations.wait_for(std::chrono::seconds(1), error));
    auto input_closed = operations.pop(error);
    VJ_TEST_REQUIRE(input_closed && input_closed->handle == *close_input &&
        input_closed->payload && input_closed->payload->error.empty());
    auto eof_output = operations.submit(eof_scope, *eof_token,
        decltype(operations)::Kind::ReadStdout, 64, {}, error);
    VJ_TEST_REQUIRE(eof_output && operations.wait_for(std::chrono::seconds(1), error));
    auto output_done = operations.pop(error);
    VJ_TEST_REQUIRE(output_done && output_done->handle == *eof_output && output_done->payload &&
        std::string(output_done->payload->bytes.begin(), output_done->payload->bytes.end()) == "done");
    auto eof_exit = operations.submit(eof_scope, *eof_token,
        decltype(operations)::Kind::Wait, 0, {}, error);
    VJ_TEST_REQUIRE(eof_exit && operations.wait_for(std::chrono::seconds(1), error));
    auto exited = operations.pop(error);
    VJ_TEST_REQUIRE(exited && exited->handle == *eof_exit && exited->payload && exited->payload->number == 0);
    VJ_TEST_REQUIRE(operations.close_child(eof_scope, *eof_token, error));

    const std::string short_args[]{"--exit-child"};
    for (int index = 0; index < 17; ++index) {
        std::optional<std::uint64_t> short_child;
        for (int attempt = 0; attempt < 30 && !short_child; ++attempt) {
            short_child = operations.launch(scope, executable, short_args, "", error);
            if (!short_child) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        VJ_TEST_REQUIRE(short_child);
        VJ_TEST_REQUIRE(operations.close_child(scope, *short_child, error));
    }
    for (int index = 0; index < 17; ++index) {
        auto temporary_scope = operations.create_scope(error);
        std::optional<std::uint64_t> short_child;
        for (int attempt = 0; attempt < 30 && !short_child; ++attempt) {
            short_child = operations.launch(temporary_scope, executable, short_args, "", error);
            if (!short_child) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        VJ_TEST_REQUIRE(short_child);
        VJ_TEST_REQUIRE(operations.cancel_scope(temporary_scope, error));
    }
    vj::engine::cpp::ComponentChildProcessOperations bounded_operations;
    const auto bounded_scope = bounded_operations.create_scope(error);
    const std::string ignore_term_args[]{"--ignore-term-child"};
    std::array<std::uint64_t, 16> held_children{};
    for (int index = 0; index < 16; ++index) {
        const auto long_child = bounded_operations.launch(bounded_scope, executable, ignore_term_args, "", error);
        VJ_TEST_REQUIRE(long_child);
        held_children[index] = *long_child;
        auto ready = bounded_operations.submit(bounded_scope, *long_child,
            decltype(bounded_operations)::Kind::ReadStdout, 5, {}, error);
        VJ_TEST_REQUIRE(ready && bounded_operations.wait_for(std::chrono::seconds(1), error));
        auto delivery = bounded_operations.pop(error);
        VJ_TEST_REQUIRE(delivery && delivery->handle == *ready && delivery->payload &&
            std::string(delivery->payload->bytes.begin(), delivery->payload->bytes.end()) == "ready");
    }
    VJ_TEST_REQUIRE(bounded_operations.close_child(bounded_scope, held_children[0], error));
    VJ_TEST_REQUIRE(!bounded_operations.launch(bounded_scope, executable, ignore_term_args, "", error));
    VJ_TEST_REQUIRE(error == "child process capacity reached");
    std::optional<std::uint64_t> after_cleanup;
    for (int attempt = 0; attempt < 40 && !after_cleanup; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        after_cleanup = bounded_operations.launch(bounded_scope, executable, short_args, "", error);
    }
    VJ_TEST_REQUIRE(after_cleanup && bounded_operations.close_child(bounded_scope, *after_cleanup, error));
    for (std::size_t index = 1; index < held_children.size(); ++index) {
        VJ_TEST_REQUIRE(bounded_operations.close_child(bounded_scope, held_children[index], error));
    }
    VJ_TEST_REQUIRE(bounded_operations.close(error));
    VJ_TEST_REQUIRE(operations.close(error));
    std::cout << "raw child stdin/stdout/stderr, EOF, exit, cancellation, and close passed\n";
#else
    (void)argc; (void)argv;
    std::cout << "child process service is unavailable on this target\n";
#endif
}
