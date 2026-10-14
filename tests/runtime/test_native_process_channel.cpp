/**
 * @file test_native_process_channel.cpp
 * @brief Real POSIX child-process framed-channel verification.
 */

#include "runtime/vj_native_runtime.hpp"
#include "utils/vj_alloc.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

bool check(bool condition, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "FAIL: %s\n", message);
    return false;
}

}  // namespace

int main() {
#ifdef _WIN32
    return 0;
#else
    bool passed = true;
    VjNativeString* program = vj_string_from_bytes("/bin/cat", 8);
    int64_t const args = vj_array_new();
    passed = check(program != nullptr && args != 0,
                   "spawn inputs must be allocated") && passed;
    if (!program || args == 0) {
        if (program) vj_heap_free(program);
        return 1;
    }

    VjNativeProcessHandle const process = vj_process_spawn_channel(program, args);
    passed = check(process != VJ_NATIVE_PROCESS_HANDLE_INVALID,
                   "child process must spawn") && passed;
    passed = check(vj_process_has_channel(process),
                   "child process must expose a channel") && passed;

    VjNativeString* payload = vj_string_from_bytes("hello-worker", 12);
    passed = check(payload != nullptr && vj_process_channel_send_frame(process, payload),
                   "framed payload must send") && passed;
    if (payload) vj_heap_free(payload);

    int64_t const received_bits = vj_process_channel_receive_frame(process, 1000, 1024);
    VjNativeString* received = vj_unbox_string_value(received_bits);
    passed = check(received != nullptr && vj_native_string_length(received) == 12 &&
                       std::memcmp(vj_native_string_data(received), "hello-worker", 12) == 0,
                   "framed payload must round-trip through child stdin/stdout") && passed;
    if (received) vj_heap_free(received);
    vj_native_runtime_release_returned_value(received_bits);

    std::string oversized((1U << 20) + 1U, 'x');
    VjNativeString* oversized_payload = vj_string_from_bytes(
        oversized.data(), static_cast<int64_t>(oversized.size()));
    passed = check(oversized_payload != nullptr &&
                       !vj_process_channel_send_frame(process, oversized_payload),
                   "frames larger than 1 MiB must be rejected") && passed;
    if (oversized_payload) vj_heap_free(oversized_payload);

    passed = check(vj_process_close(process), "channel close must reap child") && passed;
    passed = check(!vj_process_has_channel(process),
                   "closed channel must release its descriptor") && passed;
    vj_heap_free(program);
    std::printf("native process channel: %s\n", passed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
#endif
}
