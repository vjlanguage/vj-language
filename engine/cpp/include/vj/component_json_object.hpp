#pragma once

#include "vj/value_store.hpp"
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace vj::engine::cpp {

// Dynamic JSON objects retain JSON encodings rather than VJ handles, so their
// lifetime is owned entirely by the component heap resource entry.
class ComponentJsonObjectResource final : public NativeResource {
public:
    struct Field final {
        std::string key;
        std::string encoded_value;
        std::size_t nesting_depth;
    };
private:
    std::uint32_t kind_;
    std::vector<Field> fields_;
    std::size_t nesting_depth_ = 1;

    static std::size_t json_nesting_depth(std::string_view json) noexcept {
        std::size_t depth = 0;
        std::size_t maximum = 0;
        bool in_string = false;
        bool escaped = false;
        for (const char ch : json) {
            if (in_string) {
                if (escaped) escaped = false;
                else if (ch == '\\') escaped = true;
                else if (ch == '"') in_string = false;
                continue;
            }
            if (ch == '"') in_string = true;
            else if (ch == '{' || ch == '[') maximum = std::max(maximum, ++depth);
            else if (ch == '}' || ch == ']') --depth;
        }
        return maximum;
    }
public:
    explicit ComponentJsonObjectResource(std::uint32_t kind) noexcept : kind_(kind) {}

    std::uint32_t kind() const noexcept override { return kind_; }

    const auto& fields() const noexcept { return fields_; }
    std::size_t nesting_depth() const noexcept { return nesting_depth_; }

    bool remove(std::string_view key) {
        const auto found = std::find_if(fields_.begin(), fields_.end(),
            [key](const auto& field) { return field.key == key; });
        if (found == fields_.end()) return false;
        fields_.erase(found);
        nesting_depth_ = 1;
        for (const auto& field : fields_)
            nesting_depth_ = std::max(nesting_depth_, 1 + field.nesting_depth);
        return true;
    }

    bool set(std::string_view key, std::string value) {
        const auto child_depth = json_nesting_depth(value);
        const auto found = std::find_if(fields_.begin(), fields_.end(),
            [key](const auto& field) { return field.key == key; });
        if (found != fields_.end()) {
            found->encoded_value = std::move(value);
            found->nesting_depth = child_depth;
        } else {
            fields_.push_back({std::string(key), std::move(value), child_depth});
        }
        nesting_depth_ = 1;
        for (const auto& field : fields_)
            nesting_depth_ = std::max(nesting_depth_, 1 + field.nesting_depth);
        return true;
    }
};

} // namespace vj::engine::cpp
