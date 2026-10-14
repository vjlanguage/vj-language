#ifndef VJ_CPP_PRODUCT_OPTIONS_HPP
#define VJ_CPP_PRODUCT_OPTIONS_HPP

#include "vj/sqlite_storage_policy.hpp"

#include <cstring>
#include <string_view>

using VjCppSqliteProfile = vj::engine::cpp::SqliteStorageProfile;

// Runtime options precede the source token. Application arguments are untouched.
inline bool vj_cpp_parse_storage_option(int& argc, char** argv,
    VjCppSqliteProfile& profile, const char*& error) noexcept {
    error = nullptr;
    if (argc < 2 || std::strcmp(argv[1], "run") != 0) return true;
    bool seen = false;
    int i = 2;
    for (; i < argc;) {
        const std::string_view token(argv[i]);
        if (token == "--no-cache") { ++i; continue; }
        if (!token.starts_with("--sqlite-profile")) {
            if (seen && token.starts_with("-")) {
                error = "SQLite profiles require a direct source run";
                return false;
            }
            break;
        }
        constexpr std::string_view prefix = "--sqlite-profile=";
        if (seen || !token.starts_with(prefix)) {
            error = "Expected one --sqlite-profile=auto|rollback-full|rollback-persist-full|wal-full-local before the source file";
            return false;
        }
        const auto value = token.substr(prefix.size());
        bool recognized = value == "auto";
        if (recognized) profile = VjCppSqliteProfile::RollbackFull;
        for (const auto& policy : vj::engine::cpp::sqlite_storage_policies) {
            if (value == policy.name) { profile = policy.profile; recognized = true; break; }
        }
        if (!recognized) {
            error = "Unknown SQLite profile; expected auto, rollback-full, rollback-persist-full or wal-full-local";
            return false;
        }
        seen = true;
        for (int j = i; j + 1 < argc; ++j) argv[j] = argv[j + 1];
        argv[--argc] = nullptr;
    }
    if (seen && i == argc) {
        error = "SQLite profiles require a direct source file";
        return false;
    }
    return true;
}
#endif
