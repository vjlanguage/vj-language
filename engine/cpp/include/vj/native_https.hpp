#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

namespace vj::engine::cpp {

/// Perform one verified HTTPS transfer using scope-owned, precreated files.
bool native_https_transfer(std::string_view metadata_path,
    std::span<const std::uint8_t> options, const std::function<bool()>& cancelled);

}
