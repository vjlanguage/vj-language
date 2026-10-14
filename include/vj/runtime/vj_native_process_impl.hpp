#pragma once

#include <cstdint>

struct VjNativeString;

namespace vj::runtime {

class ProcessHandle final {
public:
    constexpr ProcessHandle() noexcept = default;
    explicit constexpr ProcessHandle(std::uint64_t raw) noexcept : raw_(raw) {}

    [[nodiscard]] constexpr std::uint64_t value() const noexcept { return raw_; }

    friend constexpr bool operator==(ProcessHandle, ProcessHandle) noexcept = default;

private:
    std::uint64_t raw_ = 0;
};

inline constexpr ProcessHandle kInvalidProcessHandle{};

class ProcessResult final {
public:
    explicit constexpr ProcessResult(std::int64_t bits) noexcept : bits_(bits) {}

    [[nodiscard]] constexpr std::int64_t value() const noexcept { return bits_; }

private:
    std::int64_t bits_ = 0;
};

ProcessHandle process_spawn_impl(const VjNativeString* program, std::int64_t args_array);
// Spawn a child with an owned bidirectional byte channel connected to its
// stdin/stdout. Message framing is intentionally a higher-level contract.
ProcessHandle process_spawn_channel_impl(const VjNativeString* program,
                                         std::int64_t args_array);
ProcessResult process_run_impl(const VjNativeString* program, int64_t args_array);
ProcessResult process_wait_for_impl(ProcessHandle handle, int64_t timeout_ms);
bool process_channel_send_impl(ProcessHandle handle, const VjNativeString* data);
ProcessResult process_channel_receive_impl(ProcessHandle handle, int64_t timeout_ms,
                                           int64_t max_bytes);
bool process_channel_send_frame_impl(ProcessHandle handle, const VjNativeString* data);
ProcessResult process_channel_receive_frame_impl(ProcessHandle handle, int64_t timeout_ms,
                                                 int64_t max_bytes);
bool process_has_channel_impl(ProcessHandle handle);
bool process_close_impl(ProcessHandle handle);
void process_cleanup_impl(void);
bool process_terminate_impl(ProcessHandle handle);
bool process_kill_impl(ProcessHandle handle);
bool process_is_process_impl(ProcessHandle handle);
int64_t process_exit_impl(int64_t code);

}  // namespace vj::runtime
