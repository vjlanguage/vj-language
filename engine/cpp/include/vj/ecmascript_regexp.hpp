#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vj::engine::cpp {

struct RegExpSpan final {
    int start;
    int end;
};

struct RegExpText final {
    std::string display;
    std::vector<std::uint64_t> code_units;
};

struct RegExpMatch final {
    std::u16string input;
    // Element zero is the entire match. Unmatched groups have no span.
    std::vector<std::optional<RegExpSpan>> spans;

    RegExpText text(RegExpSpan span) const;
};

class EcmascriptRegExp final {
public:
    static std::unique_ptr<EcmascriptRegExp> compile(
        std::string_view source, std::string_view flags, std::string& error);
    ~EcmascriptRegExp();

    const std::string& source() const noexcept { return source_; }
    const std::string& flags() const noexcept { return flags_; }
    const std::vector<std::string>& names() const noexcept { return names_; }

    std::int64_t last_index() const noexcept { return last_index_; }
    void set_last_index(std::int64_t index) noexcept { last_index_ = index; }
    bool tracks_last_index() const noexcept;
    std::optional<RegExpMatch> exec(std::string_view input, std::string& error) const;

private:
    struct BytecodeDeleter { void operator()(std::uint8_t* value) const noexcept; };
    explicit EcmascriptRegExp(std::uint8_t* bytecode, std::string source, std::string flags);
    std::unique_ptr<std::uint8_t, BytecodeDeleter> bytecode_;
    std::string source_;
    std::string flags_;
    std::vector<std::string> names_;
    std::int64_t last_index_ = 0;
};
} // namespace vj::engine::cpp
