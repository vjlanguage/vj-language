// Read-only same-user process accounting for benchmark boundaries.
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string_view>

#if defined(__APPLE__)
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/resource.h>

namespace {
class TaskName final {
public:
    TaskName() = default;
    TaskName(const TaskName&) = delete;
    TaskName& operator=(const TaskName&) = delete;
    ~TaskName() {
        if (port != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), port);
    }
    mach_port_t port{MACH_PORT_NULL};
};

bool same_process(const rusage_info_v0& before, const rusage_info_v0& after) {
    return before.ri_proc_start_abstime == after.ri_proc_start_abstime &&
        std::memcmp(before.ri_uuid, after.ri_uuid, sizeof(before.ri_uuid)) == 0 &&
        before.ri_proc_exit_abstime == 0 && after.ri_proc_exit_abstime == 0;
}
} // namespace
#endif

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Expected one positive process ID\n");
        return 2;
    }
    const std::string_view argument{argv[1]};
    unsigned int parsed{};
    const auto result = std::from_chars(argument.data(), argument.data() + argument.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != argument.data() + argument.size() ||
        parsed == 0 || parsed > static_cast<unsigned int>(std::numeric_limits<int>::max())) {
        std::fprintf(stderr, "Invalid process ID\n");
        return 2;
    }
#if defined(__APPLE__)
    const auto pid = static_cast<int>(parsed);
    const auto begin = mach_absolute_time();
    rusage_info_v0 before{}, after{};
    if (proc_pid_rusage(pid, RUSAGE_INFO_V0, reinterpret_cast<rusage_info_t*>(&before)) != 0) {
        std::fprintf(stderr, "Cannot read process start identity\n");
        return 1;
    }
    TaskName task;
    if (task_name_for_pid(mach_task_self(), pid, &task.port) != KERN_SUCCESS) {
        std::fprintf(stderr, "Cannot obtain task-name port\n");
        return 1;
    }
    task_absolutetime_info_data_t cpu{};
    mach_msg_type_number_t cpu_count = TASK_ABSOLUTETIME_INFO_COUNT;
    if (task_info(task.port, TASK_ABSOLUTETIME_INFO, reinterpret_cast<task_info_t>(&cpu),
                  &cpu_count) != KERN_SUCCESS || cpu_count != TASK_ABSOLUTETIME_INFO_COUNT) {
        std::fprintf(stderr, "Cannot read absolute task CPU time\n");
        return 1;
    }
    mach_task_basic_info_data_t memory{};
    mach_msg_type_number_t memory_count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(task.port, MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&memory),
                  &memory_count) != KERN_SUCCESS || memory_count != MACH_TASK_BASIC_INFO_COUNT) {
        std::fprintf(stderr, "Cannot read task resident high-water mark\n");
        return 1;
    }
    if (proc_pid_rusage(pid, RUSAGE_INFO_V0, reinterpret_cast<rusage_info_t*>(&after)) != 0 ||
        !same_process(before, after)) {
        std::fprintf(stderr, "Process identity changed or process exited during observation\n");
        return 1;
    }
    mach_timebase_info_data_t timebase{};
    if (mach_timebase_info(&timebase) != KERN_SUCCESS || timebase.numer == 0 || timebase.denom == 0 ||
        memory.resident_size > memory.resident_size_max) {
        std::fprintf(stderr, "Invalid task accounting or Mach timebase\n");
        return 1;
    }
    const auto end = mach_absolute_time();
    std::printf("{\"schema\":\"darwin-task-info/v1\",\"pid\":%d,"
                "\"processStartTicks\":\"%llu\",\"snapshotBeginTicks\":\"%llu\","
                "\"snapshotEndTicks\":\"%llu\",\"userTicks\":\"%llu\","
                "\"systemTicks\":\"%llu\",\"timebaseNumer\":%u,\"timebaseDenom\":%u,"
                "\"residentSetBytes\":\"%llu\",\"peakResidentSetBytes\":\"%llu\"}\n",
                pid, static_cast<unsigned long long>(before.ri_proc_start_abstime),
                static_cast<unsigned long long>(begin), static_cast<unsigned long long>(end),
                static_cast<unsigned long long>(cpu.total_user), static_cast<unsigned long long>(cpu.total_system),
                timebase.numer, timebase.denom, static_cast<unsigned long long>(memory.resident_size),
                static_cast<unsigned long long>(memory.resident_size_max));
    return std::fflush(stdout) == 0 && !std::ferror(stdout) ? 0 : 1;
#else
    std::fprintf(stderr, "Darwin task accounting is unavailable on this platform\n");
    return 1;
#endif
}
