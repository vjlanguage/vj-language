#ifndef VJ_CPP_STRING_UNICODE_HPP
#define VJ_CPP_STRING_UNICODE_HPP
#include <string>
#include <string_view>
namespace vj::engine::cpp {
// Unicode simple scalar mappings; no locale, normalization or case folding.
std::string unicode_simple_case(std::string_view text, bool upper);
std::string unicode_normalize(std::string_view text, std::string_view form);
std::string_view unicode_trim_space(std::string_view text);
const char* string_unicode_version() noexcept;
}
#endif
