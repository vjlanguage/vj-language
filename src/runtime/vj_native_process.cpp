/** @file vj_native_process.cpp */
#include "vj/runtime/vj_native_process_impl.hpp"
#include "vj/runtime/vj_process_channel.hpp"
#include "vj/runtime/vj_native_runtime_roots_runtime_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/process_args.hpp"

#include <chrono>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <signal.h>
#include <spawn.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace vj::runtime {

namespace {

constexpr uint64_t kQnan = 0x7FF8000000000000ULL;
constexpr uint64_t kTagShift = 48;
constexpr uint64_t kPayloadMask = 0x0000FFFFFFFFFFFFULL;
constexpr uint64_t kNullTag = 0;
constexpr uint64_t kBoolTag = 1;
constexpr uint64_t kObjectTag = 3;
constexpr int kProcessChannelSendTimeoutMs = 5000;

struct NativeProcessRecord {
    ProcessHandle handle = kInvalidProcessHandle;
    int64_t pid = -1;
    bool closed = false;
    bool reaped = false;
    bool terminate_requested = false;
    bool kill_requested = false;
    int exit_code = 0;
    int channel_fd = -1;
    char kind[16] = "unknown";
    char signal_name[32] = "";
};

static std::mutex& process_mutex() {
    // The aggregate native-runtime cleanup is an atexit owner. Keep the
    // registry synchronization object alive until that owner has drained it.
    static auto* mutex = new std::mutex();
    return *mutex;
}

static std::vector<std::unique_ptr<NativeProcessRecord>>& processes() {
    // The registry is drained by the same atexit owner; its container must
    // outlive C++ static destruction just like the mutex above.
    static auto* records = new std::vector<std::unique_ptr<NativeProcessRecord>>();
    return *records;
}

uint64_t g_next_process_handle = 1;

ProcessResult null_result() {
    return ProcessResult{static_cast<int64_t>(kQnan | (kNullTag << kTagShift))};
}

int64_t box_int(int64_t value) {
    return native_box_int_value_impl(value);
}

int64_t box_bool(bool value) {
    return static_cast<int64_t>(kQnan | (kBoolTag << kTagShift) | (value ? 1ULL : 0ULL));
}

NativeProcessRecord* find_process_locked(ProcessHandle handle) {
    for (std::unique_ptr<NativeProcessRecord> const& record : processes()) {
        if (record && record->handle == handle) return record.get();
    }
    return nullptr;
}

void apply_wait_status(NativeProcessRecord* process, int status);

static void process_release_locked(NativeProcessRecord* process) {
    if (!process || process->closed) return;
#ifndef _WIN32
    if (!process->reaped && process->pid > 0) {
        int status = 0;
        pid_t const waited = waitpid(static_cast<pid_t>(process->pid), &status, WNOHANG);
        if (waited == 0) {
            kill(static_cast<pid_t>(process->pid), SIGKILL);
            (void)waitpid(static_cast<pid_t>(process->pid), &status, 0);
            apply_wait_status(process, status);
        } else if (waited > 0) {
            apply_wait_status(process, status);
        }
    }
#endif
    process->closed = true;
#ifndef _WIN32
    if (process->channel_fd >= 0) {
        close(process->channel_fd);
        process->channel_fd = -1;
    }
#endif
    process->pid = -1;
}

ProcessResult process_status_object(const NativeProcessRecord* process) {
    int64_t const object = vj_rt_object_new(4);
    if (!object) return null_result();
    const char* const names[] = {"kind", "code", "signal", "success"};
    bool const success = std::strcmp(process->kind, "exited") == 0 && process->exit_code == 0;
    VjNativeString* kind = native_make_string_cstr_impl(process->kind);
    VjNativeString* signal = native_make_string_cstr_impl(process->signal_name);
    vj_rt_object_set_field_name(object, 0, names[0]);
    vj_rt_object_set_field(object, 0, vj_box_string_value(kind));
    vj_heap_free(kind);
    vj_rt_object_set_field_name(object, 1, names[1]);
    vj_rt_object_set_field(object, 1, box_int(process->exit_code));
    vj_rt_object_set_field_name(object, 2, names[2]);
    vj_rt_object_set_field(object, 2, vj_box_string_value(signal));
    vj_heap_free(signal);
    vj_rt_object_set_field_name(object, 3, names[3]);
    vj_rt_object_set_field(object, 3, box_bool(success));

    int64_t const tagged = static_cast<int64_t>(
        kQnan | (kObjectTag << kTagShift) |
        (static_cast<uint64_t>(object) & kPayloadMask));
    return ProcessResult{native_track_returned_aggregate_impl(tagged)};
}

ProcessResult timeout_status_object() {
    NativeProcessRecord process;
    std::snprintf(process.kind, sizeof(process.kind), "%s", "timeout");
    return process_status_object(&process);
}

void apply_wait_status(NativeProcessRecord* process, int status) {
    process->reaped = true;
#ifndef _WIN32
    if (WIFEXITED(status)) {
        std::snprintf(process->kind, sizeof(process->kind), "%s", "exited");
        process->exit_code = WEXITSTATUS(status);
        process->signal_name[0] = '\0';
        return;
    }
    if (WIFSIGNALED(status)) {
        std::snprintf(process->kind, sizeof(process->kind), "%s", "signaled");
        process->exit_code = 0;
        int const signal = WTERMSIG(status);
        const char* name = "unknown";
        if (signal == SIGTERM) name = "terminate";
        else if (signal == SIGKILL) name = "kill";
        else if (signal == SIGINT) name = "interrupt";
        else if (signal == SIGHUP) name = "hangup";
        std::snprintf(process->signal_name, sizeof(process->signal_name), "%s", name);
        return;
    }
#endif
    std::snprintf(process->kind, sizeof(process->kind), "%s", "unknown");
    process->exit_code = 0;
    process->signal_name[0] = '\0';
}

bool collect_argv(const VjNativeString* program, int64_t args_array,
                  std::vector<std::string>& storage, std::vector<char*>& argv) {
    if (!program || std::strlen(program->chars) != static_cast<size_t>(program->length)) return false;
    storage.clear();
    storage.emplace_back(program->chars, static_cast<size_t>(program->length));
    int64_t const count = vj_array_len(args_array);
    if (count < 0) return false;
    for (int64_t index = 0; index < count; ++index) {
        VjNativeString* arg = vj_unbox_string_value(vj_array_get_at(args_array, index));
        if (!arg || std::strlen(arg->chars) != static_cast<size_t>(arg->length)) return false;
        storage.emplace_back(arg->chars, static_cast<size_t>(arg->length));
    }
    argv.clear();
    argv.reserve(storage.size() + 1);
    for (std::string& item : storage) argv.push_back(item.data());
    argv.push_back(nullptr);
    return true;
}

int process_channel_fd(ProcessHandle handle) {
#ifdef _WIN32
    (void)handle;
    return -1;
#else
    std::lock_guard<std::mutex> const lock(process_mutex());
    NativeProcessRecord* process = find_process_locked(handle);
    if (!process || process->closed || process->channel_fd < 0) return -1;
    return process->channel_fd;
#endif
}

}  // namespace

ProcessHandle process_spawn_impl(const VjNativeString* program, int64_t args_array) {
#ifdef _WIN32
    (void)program;
    (void)args_array;
    return kInvalidProcessHandle;
#else
    std::vector<std::string> storage;
    std::vector<char*> argv;
    if (!collect_argv(program, args_array, storage, argv)) return kInvalidProcessHandle;
    pid_t child = 0;
    if (posix_spawn(&child, program->chars, nullptr, nullptr, argv.data(), environ) != 0) {
        return kInvalidProcessHandle;
    }
    std::unique_ptr<NativeProcessRecord> record{new (std::nothrow) NativeProcessRecord()};
    if (!record) {
        kill(child, SIGKILL);
        int status = 0;
        (void)waitpid(child, &status, 0);
        return kInvalidProcessHandle;
    }
    native_register_runtime_cleanup_impl();
    std::lock_guard<std::mutex> const lock(process_mutex());
    record->handle = ProcessHandle{g_next_process_handle++};
    if (record->handle == kInvalidProcessHandle) {
        record->handle = ProcessHandle{g_next_process_handle++};
    }
    record->pid = child;
    ProcessHandle const handle = record->handle;
    processes().push_back(std::move(record));
    return handle;
#endif
}

ProcessHandle process_spawn_channel_impl(const VjNativeString* program, int64_t args_array) {
#ifdef _WIN32
    (void)program;
    (void)args_array;
    return kInvalidProcessHandle;
#else
    std::vector<std::string> storage;
    std::vector<char*> argv;
    if (!collect_argv(program, args_array, storage, argv)) return kInvalidProcessHandle;

    int channel[2] = {-1, -1};
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, channel) != 0) return kInvalidProcessHandle;

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        close(channel[0]);
        close(channel[1]);
        return kInvalidProcessHandle;
    }
    bool actions_ok = posix_spawn_file_actions_adddup2(&actions, channel[1], STDIN_FILENO) == 0;
    actions_ok = actions_ok &&
        posix_spawn_file_actions_adddup2(&actions, channel[1], STDOUT_FILENO) == 0;
    actions_ok = actions_ok && posix_spawn_file_actions_addclose(&actions, channel[0]) == 0;
    if (channel[1] != STDIN_FILENO && channel[1] != STDOUT_FILENO) {
        actions_ok = actions_ok && posix_spawn_file_actions_addclose(&actions, channel[1]) == 0;
    }
    pid_t child = 0;
    int spawn_result = actions_ok
        ? posix_spawn(&child, program->chars, &actions, nullptr, argv.data(), environ)
        : EINVAL;
    posix_spawn_file_actions_destroy(&actions);
    close(channel[1]);
    if (spawn_result != 0) {
        close(channel[0]);
        return kInvalidProcessHandle;
    }

    if (!process_channel_set_nonblocking(channel[0])) {
        close(channel[0]);
        kill(child, SIGKILL);
        int status = 0;
        (void)waitpid(child, &status, 0);
        return kInvalidProcessHandle;
    }
    std::unique_ptr<NativeProcessRecord> record{new (std::nothrow) NativeProcessRecord()};
    if (!record) {
        close(channel[0]);
        kill(child, SIGKILL);
        int status = 0;
        (void)waitpid(child, &status, 0);
        return kInvalidProcessHandle;
    }
    native_register_runtime_cleanup_impl();
    std::lock_guard<std::mutex> const lock(process_mutex());
    record->handle = ProcessHandle{g_next_process_handle++};
    if (record->handle == kInvalidProcessHandle) {
        record->handle = ProcessHandle{g_next_process_handle++};
    }
    record->pid = child;
    record->channel_fd = channel[0];
    ProcessHandle const handle = record->handle;
    processes().push_back(std::move(record));
    return handle;
#endif
}

ProcessResult process_run_impl(const VjNativeString* program, int64_t args_array) {
    ProcessHandle const handle = process_spawn_impl(program, args_array);
    if (handle == kInvalidProcessHandle) return null_result();
    ProcessResult const status = process_wait_for_impl(handle, 1 << 30);
    (void)process_close_impl(handle);
    return status;
}

ProcessResult process_wait_for_impl(ProcessHandle handle, int64_t timeout_ms) {
    if (timeout_ms < 0) return null_result();
#ifdef _WIN32
    (void)handle;
    return null_result();
#else
    NativeProcessRecord* process = nullptr;
    {
        std::lock_guard<std::mutex> const lock(process_mutex());
        process = find_process_locked(handle);
        if (!process || process->closed) return null_result();
        if (process->reaped) return process_status_object(process);
    }
    int status = 0;
    if (timeout_ms == 0) {
        pid_t const waited = waitpid(static_cast<pid_t>(process->pid), &status, WNOHANG);
        if (waited == 0) return timeout_status_object();
        if (waited < 0) return null_result();
        std::lock_guard<std::mutex> const lock(process_mutex());
        apply_wait_status(process, status);
        return process_status_object(process);
    }
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (true) {
        pid_t const waited = waitpid(static_cast<pid_t>(process->pid), &status, WNOHANG);
        if (waited > 0) {
            std::lock_guard<std::mutex> const lock(process_mutex());
            apply_wait_status(process, status);
            return process_status_object(process);
        }
        if (waited < 0) return null_result();
        if (std::chrono::steady_clock::now() >= deadline) return timeout_status_object();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
#endif
}

bool process_channel_send_impl(ProcessHandle handle, const VjNativeString* data) {
#ifdef _WIN32
    (void)handle;
    (void)data;
    return false;
#else
    if (!data || data->length < 0 ||
        std::strlen(data->chars) != static_cast<size_t>(data->length)) return false;
    int fd = -1;
    {
        std::lock_guard<std::mutex> const lock(process_mutex());
        NativeProcessRecord* process = find_process_locked(handle);
        if (!process || process->closed || process->channel_fd < 0) return false;
        fd = process->channel_fd;
    }
    size_t offset = 0;
    while (offset < static_cast<size_t>(data->length)) {
        ssize_t const written = write(fd, data->chars + offset,
                                      static_cast<size_t>(data->length) - offset);
        if (written > 0) {
            offset += static_cast<size_t>(written);
            continue;
        }
        if (written < 0 && errno == EINTR) continue;
        return false;
    }
    return true;
#endif
}

bool process_channel_send_frame_impl(ProcessHandle handle, const VjNativeString* data) {
#ifdef _WIN32
    (void)handle;
    (void)data;
    return false;
#else
    if (!data || data->length < 0 ||
        static_cast<size_t>(data->length) > kProcessChannelMaxFrame ||
        std::strlen(data->chars) != static_cast<size_t>(data->length)) return false;
    int const fd = process_channel_fd(handle);
    if (fd < 0) return false;
    return process_channel_send_frame_fd(
        fd, data->chars, static_cast<size_t>(data->length), kProcessChannelSendTimeoutMs);
#endif
}

ProcessResult process_channel_receive_impl(ProcessHandle handle, int64_t timeout_ms,
                                           int64_t max_bytes) {
#ifdef _WIN32
    (void)handle;
    (void)timeout_ms;
    (void)max_bytes;
    return null_result();
#else
    if (timeout_ms < 0 || max_bytes <= 0 || max_bytes > (1 << 20)) return null_result();
    int fd = -1;
    {
        std::lock_guard<std::mutex> const lock(process_mutex());
        NativeProcessRecord* process = find_process_locked(handle);
        if (!process || process->closed || process->channel_fd < 0) return null_result();
        fd = process->channel_fd;
    }
    pollfd descriptor{fd, POLLIN | POLLHUP | POLLERR, 0};
    int ready = 0;
    do {
        ready = poll(&descriptor, 1, static_cast<int>(timeout_ms));
    } while (ready < 0 && errno == EINTR);
    if (ready <= 0) return null_result();

    std::string bytes(static_cast<size_t>(max_bytes), '\0');
    ssize_t received = 0;
    do {
        received = read(fd, bytes.data(), bytes.size());
    } while (received < 0 && errno == EINTR);
    if (received < 0) return null_result();
    VjNativeString* result = native_make_string_impl(
        bytes.data(), static_cast<size_t>(received));
    if (!result) return null_result();
    int64_t const value = vj_box_string_value(result);
    vj_heap_free(result);
    return ProcessResult{value};
#endif
}

ProcessResult process_channel_receive_frame_impl(ProcessHandle handle, int64_t timeout_ms,
                                                 int64_t max_bytes) {
#ifdef _WIN32
    (void)handle;
    (void)timeout_ms;
    (void)max_bytes;
    return null_result();
#else
    if (timeout_ms < 0 || max_bytes <= 0 ||
        max_bytes > static_cast<int64_t>(kProcessChannelMaxFrame)) return null_result();
    int const fd = process_channel_fd(handle);
    if (fd < 0) return null_result();
    std::string bytes;
    if (!process_channel_receive_frame_fd(fd, timeout_ms, max_bytes, bytes)) {
        return null_result();
    }
    VjNativeString* result = native_make_string_impl(bytes.data(), bytes.size());
    if (!result) return null_result();
    int64_t const value = vj_box_string_value(result);
    vj_heap_free(result);
    return ProcessResult{value};
#endif
}

bool process_has_channel_impl(ProcessHandle handle) {
    if (handle == kInvalidProcessHandle) return false;
    std::lock_guard<std::mutex> const lock(process_mutex());
    NativeProcessRecord* process = find_process_locked(handle);
    return process != nullptr && !process->closed && process->channel_fd >= 0;
}

bool process_close_impl(ProcessHandle handle) {
#ifdef _WIN32
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(process_mutex());
    NativeProcessRecord* process = find_process_locked(handle);
    if (!process) return false;
    if (process->closed) return true;
    process_release_locked(process);
    return true;
#endif
}

void process_cleanup_impl(void) {
    std::lock_guard<std::mutex> const lock(process_mutex());
    for (std::unique_ptr<NativeProcessRecord> const& process : processes()) {
        process_release_locked(process.get());
    }
    processes().clear();
}

bool process_terminate_impl(ProcessHandle handle) {
#ifdef _WIN32
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(process_mutex());
    NativeProcessRecord* process = find_process_locked(handle);
    if (!process || process->closed || process->reaped || process->pid <= 0) return false;
    if (process->terminate_requested || process->kill_requested) return true;
    if (kill(static_cast<pid_t>(process->pid), SIGTERM) != 0) return false;
    process->terminate_requested = true;
    return true;
#endif
}

bool process_kill_impl(ProcessHandle handle) {
#ifdef _WIN32
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(process_mutex());
    NativeProcessRecord* process = find_process_locked(handle);
    if (!process || process->closed || process->reaped || process->pid <= 0) return false;
    if (process->kill_requested) return true;
    if (kill(static_cast<pid_t>(process->pid), SIGKILL) != 0) return false;
    process->kill_requested = true;
    return true;
#endif
}

bool process_is_process_impl(ProcessHandle handle) {
    if (handle == kInvalidProcessHandle) return false;
    std::lock_guard<std::mutex> const lock(process_mutex());
    return find_process_locked(handle) != nullptr;
}

int64_t process_exit_impl(int64_t code) {
    vj_process_exit_current(static_cast<int>(code));
    return 0;
}

}  // namespace vj::runtime
