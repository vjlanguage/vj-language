#include "doctest/doctest.h"
#include "vj/native_filesystem.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(__unix__) || defined(__APPLE__)
#include <csignal>
#include <sys/resource.h>
#endif

TEST_CASE("write_bytes_new_removes_partial_file_after_write_failure") {
#if defined(__unix__) || defined(__APPLE__)
    namespace fs = std::filesystem;
    using namespace vj::engine::cpp;

    const auto root = fs::temp_directory_path() /
        ("vj-write-bytes-new-failure-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } root_cleanup{root};

    struct RestoreProcessLimits {
        rlimit file_size{};
        using SignalHandler = decltype(std::signal(SIGXFSZ, SIG_IGN));
        SignalHandler file_size_signal = SIG_DFL;
        bool limit_changed = false;
        bool signal_changed = false;
        ~RestoreProcessLimits() {
            if (limit_changed) (void)::setrlimit(RLIMIT_FSIZE, &file_size);
            if (signal_changed) (void)std::signal(SIGXFSZ, file_size_signal);
        }
    } restore;

    REQUIRE(::getrlimit(RLIMIT_FSIZE, &restore.file_size) == 0);
    restore.file_size_signal = std::signal(SIGXFSZ, SIG_IGN);
    REQUIRE(restore.file_size_signal != SIG_ERR);
    restore.signal_changed = true;
    rlimit restricted = restore.file_size;
    restricted.rlim_cur = 0;
    REQUIRE(::setrlimit(RLIMIT_FSIZE, &restricted) == 0);
    restore.limit_changed = true;

    const auto destination = root / "partial";
    const auto path = destination.string();
    const std::array<std::uint8_t, 4> payload{1, 2, 3, 4};
    const auto result = native_filesystem_call(
        NativeFilesystemOperation::WriteBytesNew, root, path, payload);

    CHECK(std::holds_alternative<std::error_code>(result));
    CHECK_FALSE(fs::exists(destination));
#endif
}
