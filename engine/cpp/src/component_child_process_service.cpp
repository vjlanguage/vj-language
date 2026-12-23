#include "vj/component_child_process_service.hpp"

#if defined(__APPLE__) || defined(__linux__)
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace vj::engine::cpp {
namespace {
void close_descriptor(int& descriptor) noexcept {
    if (descriptor >= 0) { (void)::close(descriptor); descriptor = -1; }
}

bool make_pipe(int (&descriptors)[2], std::string& error) {
    if (::pipe(descriptors) != 0) { error = std::strerror(errno); return false; }
    for (int descriptor : descriptors) {
        if (::fcntl(descriptor, F_SETFD, FD_CLOEXEC) < 0) {
            error = std::strerror(errno);
            (void)::close(descriptors[0]); (void)::close(descriptors[1]);
            descriptors[0] = descriptors[1] = -1;
            return false;
        }
    }
    return true;
}

bool valid_argument(std::string_view value) {
    return value.find('\0') == value.npos;
}

bool await_descriptor(int descriptor, short events,
                      const std::function<bool()>& cancelled, std::string& error) {
    for (;;) {
        if (cancelled()) { error = "child process operation cancelled"; return false; }
        pollfd pending{descriptor, events, 0};
        const int ready = ::poll(&pending, 1, 50);
        if (ready > 0) return true;
        if (ready < 0 && errno != EINTR) { error = std::strerror(errno); return false; }
    }
}

int normalized_status(int status) {
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return -1;
}

struct SigpipeMask {
    sigset_t blocked{};
    sigset_t previous{};
    bool active = false;
    bool previously_pending = false;
    explicit SigpipeMask(std::string& error) {
        sigemptyset(&blocked);
        sigaddset(&blocked, SIGPIPE);
        const int result = pthread_sigmask(SIG_BLOCK, &blocked, &previous);
        if (result != 0) { error = std::strerror(result); return; }
        active = true;
        sigset_t pending{};
        if (sigpending(&pending) == 0)
            previously_pending = sigismember(&pending, SIGPIPE) == 1;
    }
    ~SigpipeMask() { if (active) (void)pthread_sigmask(SIG_SETMASK, &previous, nullptr); }
    void consume_generated() const {
        if (active && !previously_pending) {
            sigset_t pending{};
            if (sigpending(&pending) != 0 || sigismember(&pending, SIGPIPE) != 1) return;
            int signal_number = 0;
            (void)sigwait(&blocked, &signal_number);
        }
    }
};
} // namespace

ComponentChildProcess::ComponentChildProcess(int pid, int input, int output, int diagnostic) noexcept
    : pid_(pid), input_(input), output_(output), diagnostic_(diagnostic) {}

ComponentChildProcess::~ComponentChildProcess() { close(); }

std::unique_ptr<ComponentChildProcess> ComponentChildProcess::launch(
    std::string_view executable, std::span<const std::string> arguments,
    std::string_view working_directory, std::string& error) {
    error.clear();
    if (executable.empty() || !valid_argument(executable) ||
        !valid_argument(working_directory)) {
        error = "child executable and working directory must be nonempty, NUL-free paths";
        return {};
    }
    for (const auto& argument : arguments)
        if (!valid_argument(argument)) { error = "child argument contains NUL"; return {}; }
    int input[2]{-1, -1}, output[2]{-1, -1}, diagnostic[2]{-1, -1};
    if (!make_pipe(input, error) || !make_pipe(output, error) ||
        !make_pipe(diagnostic, error)) {
        for (auto* pair : {input, output, diagnostic}) {
            close_descriptor(pair[0]); close_descriptor(pair[1]);
        }
        return {};
    }
    const int input_flags = ::fcntl(input[1], F_GETFL);
    if (input_flags < 0 || ::fcntl(input[1], F_SETFL, input_flags | O_NONBLOCK) < 0) {
        error = std::strerror(errno);
        for (auto* pair : {input, output, diagnostic}) {
            close_descriptor(pair[0]); close_descriptor(pair[1]);
        }
        return {};
    }
    posix_spawn_file_actions_t actions;
    int result = ::posix_spawn_file_actions_init(&actions);
    if (result != 0) {
        error = std::strerror(result);
        for (auto* pair : {input, output, diagnostic}) {
            close_descriptor(pair[0]); close_descriptor(pair[1]);
        }
        return {};
    }
    const auto add = [&](int code) { if (result == 0) result = code; };
    add(::posix_spawn_file_actions_adddup2(&actions, input[0], STDIN_FILENO));
    add(::posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO));
    add(::posix_spawn_file_actions_adddup2(&actions, diagnostic[1], STDERR_FILENO));
    for (auto* pair : {input, output, diagnostic}) {
        add(::posix_spawn_file_actions_addclose(&actions, pair[0]));
        add(::posix_spawn_file_actions_addclose(&actions, pair[1]));
    }
    if (result == 0 && !working_directory.empty()) {
        const std::string directory(working_directory);
#if defined(__APPLE__) && defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
        result = ::posix_spawn_file_actions_addchdir_np(&actions, directory.c_str());
#if defined(__APPLE__) && defined(__clang__)
#pragma clang diagnostic pop
#endif
    }
    std::vector<std::string> owned;
    owned.reserve(arguments.size() + 1);
    owned.emplace_back(executable);
    owned.insert(owned.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv;
    argv.reserve(owned.size() + 1);
    for (auto& value : owned) argv.push_back(value.data());
    argv.push_back(nullptr);
    pid_t child = -1;
    if (result == 0)
        result = ::posix_spawnp(&child, owned[0].c_str(), &actions, nullptr,
                                argv.data(), environ);
    (void)::posix_spawn_file_actions_destroy(&actions);
    close_descriptor(input[0]); close_descriptor(output[1]); close_descriptor(diagnostic[1]);
    if (result != 0) {
        error = std::strerror(result);
        close_descriptor(input[1]); close_descriptor(output[0]); close_descriptor(diagnostic[0]);
        return {};
    }
    return std::unique_ptr<ComponentChildProcess>(new ComponentChildProcess(
        child, input[1], output[0], diagnostic[0]));
}

bool ComponentChildProcess::read_from(int& descriptor, std::size_t maximum,
    const std::function<bool()>& cancelled, Read& result, std::string& error) {
    error.clear(); result = {};
    if (descriptor < 0 || maximum == 0 || maximum > 65536) {
        error = "child stream is closed or read limit is invalid"; return false;
    }
    if (!await_descriptor(descriptor, POLLIN, cancelled, error)) return false;
    result.bytes.resize(maximum);
    ssize_t count;
    do { count = ::read(descriptor, result.bytes.data(), maximum); }
    while (count < 0 && errno == EINTR);
    if (count < 0) { error = std::strerror(errno); result.bytes.clear(); return false; }
    result.bytes.resize(static_cast<std::size_t>(count));
    if (count == 0) { result.eof = true; close_descriptor(descriptor); }
    return true;
}

bool ComponentChildProcess::read_stdout(std::size_t maximum,
    const std::function<bool()>& cancelled, Read& result, std::string& error) {
    return read_from(output_, maximum, cancelled, result, error);
}

bool ComponentChildProcess::read_stderr(std::size_t maximum,
    const std::function<bool()>& cancelled, Read& result, std::string& error) {
    return read_from(diagnostic_, maximum, cancelled, result, error);
}

bool ComponentChildProcess::write_stdin(std::span<const std::uint8_t> data,
    const std::function<bool()>& cancelled, std::string& error) {
    error.clear();
    if (input_ < 0) { error = "child stdin is closed"; return false; }
    SigpipeMask mask(error);
    if (!mask.active) return false;
    std::size_t written = 0;
    while (written < data.size()) {
        if (!await_descriptor(input_, POLLOUT, cancelled, error)) return false;
        const auto count = ::write(input_, data.data() + written, data.size() - written);
        if (count > 0) { written += static_cast<std::size_t>(count); continue; }
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        const int failure = errno;
        if (count < 0 && failure == EPIPE) mask.consume_generated();
        error = count < 0 ? std::strerror(failure) : "child stdin write made no progress";
        return false;
    }
    return true;
}

bool ComponentChildProcess::close_stdin(std::string& error) {
    error.clear();
    if (input_ < 0) return true;
    if (::close(input_) != 0) { error = std::strerror(errno); input_ = -1; return false; }
    input_ = -1; return true;
}

bool ComponentChildProcess::wait(const std::function<bool()>& cancelled,
                                 int& exit_status, std::string& error) {
    error.clear();
    if (reaped_) { exit_status = exit_status_; return true; }
    if (pid_ < 0) { error = "child process is closed"; return false; }
    for (;;) {
        if (cancelled()) { error = "child process wait cancelled"; return false; }
        int status = 0;
        const auto observed = ::waitpid(pid_, &status, WNOHANG);
        if (observed == pid_) {
            reaped_ = true; exit_status_ = normalized_status(status);
            exit_status = exit_status_; return true;
        }
        if (observed < 0 && errno != EINTR) { error = std::strerror(errno); return false; }
        (void)::poll(nullptr, 0, 50);
    }
}

bool ComponentChildProcess::terminate(std::string& error) {
    error.clear();
    if (reaped_ || pid_ < 0) return true;
    if (::kill(pid_, SIGTERM) == 0 || errno == ESRCH) return true;
    error = std::strerror(errno); return false;
}

void ComponentChildProcess::close() noexcept {
    close_descriptor(input_); close_descriptor(output_); close_descriptor(diagnostic_);
    if (pid_ < 0) return;
    if (!reaped_) {
        int status = 0;
        const auto observed = ::waitpid(pid_, &status, WNOHANG);
        if (observed == pid_) { reaped_ = true; exit_status_ = normalized_status(status); }
        else {
            (void)::kill(pid_, SIGTERM);
            for (int attempt = 0; attempt < 20; ++attempt) {
                const auto waited = ::waitpid(pid_, &status, WNOHANG);
                if (waited == pid_) { reaped_ = true; exit_status_ = normalized_status(status); break; }
                if (waited < 0 && errno == ECHILD) { reaped_ = true; break; }
                (void)::poll(nullptr, 0, 50);
            }
            if (!reaped_) {
                (void)::kill(pid_, SIGKILL);
                while (::waitpid(pid_, &status, 0) < 0 && errno == EINTR) {}
                reaped_ = true;
            }
        }
    }
    pid_ = -1;
}
} // namespace vj::engine::cpp

#else
namespace vj::engine::cpp {
ComponentChildProcess::ComponentChildProcess(int, int, int, int) noexcept {}
ComponentChildProcess::~ComponentChildProcess() = default;
std::unique_ptr<ComponentChildProcess> ComponentChildProcess::launch(
    std::string_view, std::span<const std::string>, std::string_view, std::string& error) {
    error = "child processes require macOS or Linux"; return {};
}
bool ComponentChildProcess::read_from(int&, std::size_t, const std::function<bool()>&,
    Read&, std::string& error) { error = "child processes require macOS or Linux"; return false; }
bool ComponentChildProcess::read_stdout(std::size_t, const std::function<bool()>&,
    Read&, std::string& error) { error = "child processes require macOS or Linux"; return false; }
bool ComponentChildProcess::read_stderr(std::size_t, const std::function<bool()>&,
    Read&, std::string& error) { error = "child processes require macOS or Linux"; return false; }
bool ComponentChildProcess::write_stdin(std::span<const std::uint8_t>,
    const std::function<bool()>&, std::string& error) {
    error = "child processes require macOS or Linux"; return false;
}
bool ComponentChildProcess::close_stdin(std::string& error) {
    error = "child processes require macOS or Linux"; return false;
}
bool ComponentChildProcess::wait(const std::function<bool()>&, int&, std::string& error) {
    error = "child processes require macOS or Linux"; return false;
}
bool ComponentChildProcess::terminate(std::string& error) {
    error = "child processes require macOS or Linux"; return false;
}
void ComponentChildProcess::close() noexcept {}
} // namespace vj::engine::cpp
#endif
