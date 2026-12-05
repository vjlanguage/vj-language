#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace vj::engine::cpp {

std::optional<std::string> sha1Base64(std::string_view message, std::string& error);

} // namespace vj::engine::cpp
