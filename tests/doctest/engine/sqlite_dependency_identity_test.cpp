#include "doctest/doctest.h"

#include "sqlite3.h"

#include <cstring>

TEST_CASE("vendored SQLite identity and runtime options match the engine build") {
    constexpr const char* version = "3.53.4";
    constexpr const char* source_id =
        "2026-07-24 19:02:57 bf7c7f30031888f4e796e429ab3978879485813aaca6f641c7b33e4e09459bcc";
    static_assert(SQLITE_VERSION_NUMBER == 3053004);
    CHECK(std::strcmp(SQLITE_VERSION, version) == 0);
    CHECK(std::strcmp(SQLITE_SOURCE_ID, source_id) == 0);
    CHECK(sqlite3_libversion_number() == SQLITE_VERSION_NUMBER);
    CHECK(std::strcmp(sqlite3_libversion(), version) == 0);
    CHECK(std::strcmp(sqlite3_sourceid(), source_id) == 0);
    CHECK(sqlite3_threadsafe() == 1);
    CHECK(sqlite3_compileoption_used("OMIT_WAL") == 0);
    CHECK(sqlite3_compileoption_used("DEFAULT_MEMSTATUS=0") == 1);
    CHECK(sqlite3_compileoption_used("DEFAULT_MEMSTATUS=1") == 0);

    sqlite3* database = nullptr;
    REQUIRE(sqlite3_open_v2(":memory:", &database,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr) == SQLITE_OK);
    sqlite3_stmt* statement = nullptr;
    REQUIRE(sqlite3_prepare_v2(database, "SELECT sqlite_version(), sqlite_source_id()",
        -1, &statement, nullptr) == SQLITE_OK);
    REQUIRE(sqlite3_step(statement) == SQLITE_ROW);
    CHECK(std::strcmp(reinterpret_cast<const char*>(sqlite3_column_text(statement, 0)), version) == 0);
    CHECK(std::strcmp(reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)), source_id) == 0);
    CHECK(sqlite3_step(statement) == SQLITE_DONE);
    CHECK(sqlite3_finalize(statement) == SQLITE_OK);
    CHECK(sqlite3_close(database) == SQLITE_OK);
}
