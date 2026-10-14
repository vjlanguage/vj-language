#ifndef VJ_CPP_SQLITE_STORAGE_POLICY_HPP
#define VJ_CPP_SQLITE_STORAGE_POLICY_HPP

#include <array>
#include <string_view>

namespace vj::engine::cpp {
enum class SqliteStorageProfile { RollbackFull, WalFullLocal, RollbackPersistFull };

struct SqliteStoragePolicy {
    SqliteStorageProfile profile;
    std::string_view name;
    std::string_view journal_mode;
    const char* setup_sql;
    int autocheckpoint_pages;
    bool requires_local_storage;
};

inline constexpr std::array sqlite_storage_policies{
    SqliteStoragePolicy{SqliteStorageProfile::RollbackFull, "rollback-full",
        "delete", "PRAGMA journal_mode=DELETE", 0, false},
    SqliteStoragePolicy{SqliteStorageProfile::WalFullLocal, "wal-full-local",
        "wal", "PRAGMA journal_mode=WAL", 1000, true},
    SqliteStoragePolicy{SqliteStorageProfile::RollbackPersistFull, "rollback-persist-full",
        "persist", "PRAGMA journal_mode=PERSIST", 0, false},
};

inline constexpr const SqliteStoragePolicy* sqlite_storage_policy(
    SqliteStorageProfile profile) noexcept {
    for (const auto& policy : sqlite_storage_policies)
        if (policy.profile == profile) return &policy;
    return nullptr;
}
}
#endif
