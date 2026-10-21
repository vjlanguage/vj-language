#pragma once

#include "vj/semantic_body_store.hpp"
#include <algorithm>
#include <cstdint>
#include <unordered_set>

namespace vj::semantic {
inline constexpr std::size_t semantic_dependency_limit = 1u << 20;

inline bool semantic_dependency_valid(const SemanticModuleDependency& row) {
    return !row.module.empty() && row.module.size() <= semantic_dependency_limit &&
        row.module.find('\0') == std::string::npos && row.generation.size() == 64 &&
        std::all_of(row.generation.begin(), row.generation.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        });
}

// Reader/Writer supply the semantic pack's bounded little-endian primitives.
// Failed decoding never replaces an accepted table or spends its shared budget.
template<class Reader>
bool read_semantic_dependencies(Reader& in,
                                std::vector<SemanticModuleDependency>& output,
                                std::size_t& remaining_rows) {
    const auto count = in.u32();
    if (!in.count(count) || count > semantic_dependency_limit || count > remaining_rows) return false;
    std::vector<SemanticModuleDependency> rows;
    std::unordered_set<std::string> identities;
    rows.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        SemanticModuleDependency row{in.string(), in.string()};
        if (!in.ok || !semantic_dependency_valid(row) || !identities.emplace(row.module).second) return false;
        rows.push_back(std::move(row));
    }
    output = std::move(rows);
    remaining_rows -= count;
    return true;
}

template<class Writer>
bool write_semantic_dependencies(Writer& out,
                                 const std::vector<SemanticModuleDependency>& rows) {
    if (rows.size() > semantic_dependency_limit) return false;
    std::unordered_set<std::string> identities;
    for (const auto& row : rows)
        if (!semantic_dependency_valid(row) || !identities.emplace(row.module).second) return false;
    out.u32(static_cast<std::uint32_t>(rows.size()));
    for (const auto& row : rows) {
        out.string(row.module.data(), row.module.size());
        out.string(row.generation.data(), row.generation.size());
    }
    return true;
}
} // namespace vj::semantic
