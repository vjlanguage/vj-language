#pragma once
#include <filesystem>

inline bool vj_binary_stdlib(const std::filesystem::path& root) {
    namespace fs = std::filesystem;
    std::error_code error;
    const auto dir = root.parent_path();
    return root.filename() == "std" && !fs::exists(root, error) && !error &&
        fs::is_regular_file(dir / "stdlib.vjsi", error) &&
        fs::is_regular_file(dir / "stdlib.vjp", error);
}
