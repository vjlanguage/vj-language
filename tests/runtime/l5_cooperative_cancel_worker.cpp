#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>

namespace {

bool cancel_requested(const char* path) {
    std::ifstream cancel(path, std::ios::binary);
    char value = 0;
    return cancel.good() && cancel.read(&value, 1) && value != 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 11 || !argv[10]) return 64;
    std::FILE* marker = std::fopen("tests/runtime/l5_cooperative_cancel_worker.started", "wb");
    if (!marker) return 65;
    std::fclose(marker);
    while (!cancel_requested(argv[10])) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return 77;
}
