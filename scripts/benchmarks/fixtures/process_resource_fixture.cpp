// Observer qualification only: explicit release and live/terminated thread CPU.
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>
#include <sys/mman.h>
#include <sys/resource.h>

namespace {
constexpr std::size_t allocation_bytes = 64 * 1024 * 1024;
class Mapping final {
public:
    Mapping() = default;
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    ~Mapping() { release(); }
    bool allocate() {
        if (data_ != MAP_FAILED) return false;
        data_ = mmap(nullptr, allocation_bytes, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANON, -1, 0);
        if (data_ == MAP_FAILED) return false;
        auto* bytes = static_cast<volatile unsigned char*>(data_);
        for (std::size_t i = 0; i < allocation_bytes; i += 4096) bytes[i] = 0x5a;
        return true;
    }
    bool release() {
        if (data_ == MAP_FAILED) return true;
        if (munmap(data_, allocation_bytes) != 0) return false;
        data_ = MAP_FAILED;
        return true;
    }
private:
    void* data_{MAP_FAILED};
};

void consume_cpu() {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
    std::atomic<std::uint64_t> counter{};
    while (std::chrono::steady_clock::now() < until) counter.fetch_add(1, std::memory_order_relaxed);
}
} // namespace

int main() {
    Mapping memory;
    std::atomic<bool> ready{false};
    std::jthread worker;
    std::string phase;
    while (std::getline(std::cin, phase)) {
        if (phase == "exit") break;
        if (phase == "allocate") {
            if (!memory.allocate()) return 1;
        } else if (phase == "release") {
            if (!memory.release()) return 1;
        } else if (phase == "spin") {
            consume_cpu();
        } else if (phase == "thread") {
            if (worker.joinable()) return 1;
            ready.store(false);
            worker = std::jthread([&](std::stop_token stop) {
                consume_cpu();
                ready.store(true);
                while (!stop.stop_requested()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            });
            while (!ready.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        } else if (phase == "join") {
            if (!worker.joinable()) return 1;
            worker.request_stop();
            worker.join();
        } else if (phase != "initial") {
            return 2;
        }
        rusage own{};
        if (getrusage(RUSAGE_SELF, &own) != 0) return 1;
        const double cpu_ms = static_cast<double>(own.ru_utime.tv_sec + own.ru_stime.tv_sec) * 1000 +
            static_cast<double>(own.ru_utime.tv_usec + own.ru_stime.tv_usec) / 1000;
#if defined(__APPLE__)
        const auto peak_bytes = static_cast<unsigned long long>(own.ru_maxrss);
#else
        const auto peak_bytes = static_cast<unsigned long long>(own.ru_maxrss) * 1024;
#endif
        std::printf("{\"phase\":\"%s\",\"cpuMs\":%.6f,\"selfPeakBytes\":%llu}\n",
                    phase.c_str(), cpu_ms, peak_bytes);
        if (std::fflush(stdout) != 0) return 1;
    }
    return std::cin.bad() ? 1 : 0;
}
