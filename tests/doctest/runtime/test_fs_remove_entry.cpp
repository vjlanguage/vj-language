#include "doctest/doctest.h"
#include "runtime/fs_remove_entry.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("filesystem remove entry") {
    namespace fs = std::filesystem;
    using vj::runtime::FsRemoveEntryResult;

    fs::path const root = fs::temp_directory_path() /
        ("vj-fs-remove-entry-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{root};

    fs::path const missing = root / "missing";
    CHECK(vj::runtime::fs_remove_entry(missing.c_str(), missing.string().size()) ==
          static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing));

    fs::path const directory = root / "directory";
    REQUIRE(fs::create_directory(directory));
    CHECK_MESSAGE(vj::runtime::fs_remove_entry(directory.c_str(), directory.string().size()) ==
                      static_cast<int64_t>(FsRemoveEntryResult::NotRemovableFileEntry),
                  "removeFile must reject and preserve directories");
    CHECK(fs::is_directory(directory));

    fs::path const file = root / "file";
    {
        std::ofstream output(file);
        output << "target";
    }
    CHECK_MESSAGE(vj::runtime::fs_remove_entry(file.c_str(), file.string().size()) ==
                      static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing),
                  "regular files must be removed");
    CHECK_FALSE(fs::exists(file));

#ifndef _WIN32
    fs::path const directory_link = root / "directory-link";
    fs::create_directory_symlink(directory, directory_link);
    CHECK_MESSAGE(vj::runtime::fs_remove_entry(
                      directory_link.c_str(), directory_link.string().size()) ==
                      static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing),
                  "removing a directory symlink must preserve its target");
    CHECK(fs::is_directory(directory));
    CHECK_FALSE(fs::exists(directory_link));

    {
        std::ofstream output(file);
        output << "target";
    }
    fs::path const file_link = root / "file-link";
    fs::create_symlink(file, file_link);
    CHECK_MESSAGE(vj::runtime::fs_remove_entry(file_link.c_str(), file_link.string().size()) ==
                      static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing),
                  "removing a file symlink must preserve its target");
    CHECK(fs::is_regular_file(file));
    CHECK_FALSE(fs::exists(file_link));
#endif

    std::string const embedded_nul = (root / "prefix").string() + '\0' + "suffix";
    CHECK_MESSAGE(vj::runtime::fs_remove_entry(embedded_nul.c_str(), embedded_nul.size()) ==
                      static_cast<int64_t>(FsRemoveEntryResult::InvalidPath),
                  "paths containing embedded NUL bytes must be rejected");
    CHECK(vj::runtime::fs_remove_entry("", 0) ==
          static_cast<int64_t>(FsRemoveEntryResult::InvalidPath));
    CHECK(vj::runtime::fs_remove_entry("file", 100) ==
          static_cast<int64_t>(FsRemoveEntryResult::InvalidPath));
}
