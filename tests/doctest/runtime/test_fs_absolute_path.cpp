#include "runtime/fs_absolute_path.hpp"

#include "doctest/doctest.h"

#include <filesystem>
#include <string>

TEST_CASE("absolute_path_is_lexical_and_does_not_resolve_symlinks") {
    const auto root = std::filesystem::current_path() / "fs-absolute-path";
    std::filesystem::create_directories(root / "real" / "deep");

#ifndef _WIN32
    std::error_code symlink_error;
    std::filesystem::create_directory_symlink(root / "real" / "deep", root / "link", symlink_error);
    REQUIRE_FALSE(symlink_error);

    const std::string through_symlink = "link/../marker";
    const auto resolved = vj::runtime::fs_absolute_path(
        root,
        through_symlink.data(),
        through_symlink.size()
    );
    REQUIRE(resolved.has_value());
    CHECK(*resolved == (root / "marker").lexically_normal());
#endif

    const std::string trailing_separator = "nested/";
    const auto trailing = vj::runtime::fs_absolute_path(
        root,
        trailing_separator.data(),
        trailing_separator.size()
    );
    REQUIRE(trailing.has_value());
    CHECK(trailing->string() == (root / "nested").string());

    const std::string nonexistent = "new/../future/file.vj";
    const auto normalized = vj::runtime::fs_absolute_path(
        root,
        nonexistent.data(),
        nonexistent.size()
    );
    REQUIRE(normalized.has_value());
    CHECK(*normalized == (root / "future" / "file.vj").lexically_normal());

    CHECK_FALSE(vj::runtime::fs_absolute_path(root, "", 0).has_value());
}
