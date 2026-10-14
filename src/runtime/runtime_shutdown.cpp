#include "vj/runtime_shutdown.hpp"

#include <csignal>
#include <cstdlib>
#include <mutex>

#if !defined(_WIN32)
#include <cerrno>
#include <execinfo.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {

volatile std::sig_atomic_t g_runtime_shutdown_requested = 0;
volatile std::sig_atomic_t g_runtime_shutdown_signal = 0;

#if !defined(_WIN32)
int g_runtime_shutdown_wakeup_pipe[2] = {-1, -1};
std::once_flag g_runtime_shutdown_wakeup_once;

void set_nonblocking_close_on_exec(int fd) {
    int const flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
    int const fd_flags = fcntl(fd, F_GETFD, 0);
    if (fd_flags >= 0) {
        (void)fcntl(fd, F_SETFD, fd_flags | FD_CLOEXEC);
    }
}

void initialize_shutdown_wakeup_pipe() {
    int descriptors[2] = {-1, -1};
    if (pipe(descriptors) != 0) {
        return;
    }
    set_nonblocking_close_on_exec(descriptors[0]);
    set_nonblocking_close_on_exec(descriptors[1]);
    g_runtime_shutdown_wakeup_pipe[0] = descriptors[0];
    g_runtime_shutdown_wakeup_pipe[1] = descriptors[1];
}

void drain_shutdown_wakeup_pipe() {
    if (g_runtime_shutdown_wakeup_pipe[0] < 0) {
        return;
    }
    char buffer[64];
    while (read(g_runtime_shutdown_wakeup_pipe[0], buffer, sizeof(buffer)) > 0) {
    }
}
#endif

void runtime_shutdown_signal_handler(int signal_number) {
    g_runtime_shutdown_requested = 1;
    g_runtime_shutdown_signal = signal_number;
#if !defined(_WIN32)
    if (g_runtime_shutdown_wakeup_pipe[1] >= 0) {
        char const marker = 1;
        // write() is async-signal-safe. A full non-blocking pipe already has
        // a pending wakeup, so EAGAIN needs no further handling.
        (void)write(g_runtime_shutdown_wakeup_pipe[1], &marker, 1);
    }
#endif
}

#if !defined(_WIN32)
void runtime_crash_trace_handler(int signal_number) {
    static const char prefix[] = "[VJ_CRASH] fatal signal; native backtrace follows\n";
    (void)write(STDERR_FILENO, prefix, sizeof(prefix) - 1);
    void* frames[128] = {};
    const int frame_count = backtrace(frames, 128);
    if (frame_count > 0) {
        backtrace_symbols_fd(frames, frame_count, STDERR_FILENO);
    }
    signal(signal_number, SIG_DFL);
    raise(signal_number);
}
#endif

} // namespace

extern "C" void vj_runtime_install_shutdown_handlers(void) {
#if !defined(_WIN32)
    std::call_once(g_runtime_shutdown_wakeup_once, initialize_shutdown_wakeup_pipe);
    struct sigaction action {};
    action.sa_handler = runtime_shutdown_signal_handler;
    sigemptyset(&action.sa_mask);
    // Do not request SA_RESTART: a termination signal must break a blocking
    // poll so the VM can consume the shutdown request at its next safe point.
    action.sa_flags = 0;
    (void)sigaction(SIGINT, &action, nullptr);
    (void)sigaction(SIGTERM, &action, nullptr);
    const char* crash_trace = std::getenv("VJ_CRASH_TRACE");
    if (crash_trace && crash_trace[0] != '\0' && crash_trace[0] != '0') {
        struct sigaction crash_action {};
        crash_action.sa_handler = runtime_crash_trace_handler;
        sigemptyset(&crash_action.sa_mask);
        crash_action.sa_flags = 0;
        (void)sigaction(SIGSEGV, &crash_action, nullptr);
        (void)sigaction(SIGBUS, &crash_action, nullptr);
        (void)sigaction(SIGABRT, &crash_action, nullptr);
    }
#else
    std::signal(SIGINT, runtime_shutdown_signal_handler);
    std::signal(SIGTERM, runtime_shutdown_signal_handler);
#endif
}

extern "C" bool vj_runtime_shutdown_requested(void) {
    return g_runtime_shutdown_requested != 0;
}

extern "C" void vj_runtime_clear_shutdown_request(void) {
    g_runtime_shutdown_requested = 0;
    g_runtime_shutdown_signal = 0;
#if !defined(_WIN32)
    drain_shutdown_wakeup_pipe();
#endif
}

extern "C" int vj_runtime_shutdown_signal(void) {
    return static_cast<int>(g_runtime_shutdown_signal);
}

extern "C" int vj_runtime_shutdown_wakeup_fd(void) {
#if !defined(_WIN32)
    return g_runtime_shutdown_wakeup_pipe[0];
#else
    return -1;
#endif
}
