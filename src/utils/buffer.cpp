/**
 * @file buffer.cpp
 * @brief C++20 buffer implementation layer (no direct C ABI exports)
 */

#include "vj/utils/buffer.hpp"

#include "vj_alloc.hpp"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace vj::utils {

class StringBuffer {
   public:
    void reserve(size_t capacity) {
        if (capacity > 0) {
            str_.reserve(capacity - 1);
        }
    }

    void append(const char* str) {
        if (str) {
            str_.append(str);
        }
    }

    void append_char(char c) {
        str_.push_back(c);
    }

    void append_length(const char* str, size_t length) {
        if (length > 0) {
            str_.append(str, length);
        }
    }

    void vappend_format(const char* format, va_list args) {
        va_list args_copy;
        va_copy(args_copy, args);
        const int needed = std::vsnprintf(nullptr, 0, format, args_copy);
        va_end(args_copy);

        if (needed <= 0) {
            return;
        }

        std::vector<char> formatted(static_cast<size_t>(needed) + 1, '\0');
        std::vsnprintf(formatted.data(), formatted.size(), format, args);
        str_.append(formatted.data(), static_cast<size_t>(needed));
    }

    [[nodiscard]] const char* cstr() const {
        return str_.c_str();
    }

    [[nodiscard]] size_t length() const {
        return str_.size();
    }

    [[nodiscard]] bool empty() const {
        return str_.empty();
    }

    void clear() {
        str_.clear();
    }

    [[nodiscard]] char* copy_to_heap() const {
        char* result = static_cast<char*>(vj_heap_alloc(str_.size() + 1));
        if (result) {
            str_.copy(result, str_.size());
            result[str_.size()] = '\0';
        }
        return result;
    }

    void sync_legacy_header(Buffer* header) const {
        header->data = const_cast<char*>(str_.data());
        header->length = str_.size();
        header->capacity = str_.capacity() + 1;
    }

   private:
    std::string str_;
};

namespace {

StringBuffer* storage(Buffer* buf) {
    return reinterpret_cast<StringBuffer*>(buf + 1);
}

const StringBuffer* storage(const Buffer* buf) {
    return reinterpret_cast<const StringBuffer*>(buf + 1);
}

}  // namespace

StringBuffer* buffer_storage(Buffer* buf) {
    return storage(buf);
}

const StringBuffer* buffer_storage(const Buffer* buf) {
    return storage(buf);
}

Buffer* buffer_create_impl(void) {
    return buffer_create_with_capacity_impl(64);
}

Buffer* buffer_create_with_capacity_impl(size_t capacity) {
    void* raw = vj_heap_alloc(sizeof(Buffer) + sizeof(StringBuffer));
    if (!raw) {
        return nullptr;
    }

    Buffer* buf = static_cast<Buffer*>(raw);
    new (storage(buf)) StringBuffer{};
    storage(buf)->reserve(capacity > 0 ? capacity : 64);
    storage(buf)->sync_legacy_header(buf);
    return buf;
}

void buffer_destroy_impl(Buffer* buf) {
    if (!buf) {
        return;
    }
    storage(buf)->~StringBuffer();
    vj_heap_free(buf);
}

void buffer_append_impl(Buffer* buf, const char* str) {
    if (!buf || !str) {
        return;
    }
    StringBuffer* backing = storage(buf);
    backing->append(str);
    backing->sync_legacy_header(buf);
}

void buffer_append_char_impl(Buffer* buf, char c) {
    assert(buf != nullptr);
    StringBuffer* backing = storage(buf);
    backing->append_char(c);
    backing->sync_legacy_header(buf);
}

void buffer_append_length_impl(Buffer* buf, const char* str, size_t length) {
    assert(buf != nullptr);
    assert(str != nullptr);
    if (length == 0) {
        return;
    }
    StringBuffer* backing = storage(buf);
    backing->append_length(str, length);
    backing->sync_legacy_header(buf);
}

void buffer_vappend_format_impl(Buffer* buf, const char* format, va_list args) {
    assert(buf != nullptr);
    assert(format != nullptr);
    StringBuffer* backing = storage(buf);
    backing->vappend_format(format, args);
    backing->sync_legacy_header(buf);
}

// C ABI variadic entry point required by the public buffer API.
// NOLINTNEXTLINE(cert-dcl50-cpp)
void buffer_append_format_impl(Buffer* buf, const char* format, ...) {
    va_list args;
    va_start(args, format);
    buffer_vappend_format_impl(buf, format, args);
    va_end(args);
}

const char* buffer_cstr_impl(const Buffer* buf) {
    if (!buf) {
        return "";
    }
    return storage(buf)->cstr();
}

char* buffer_to_string_impl(Buffer* buf) {
    if (!buf) {
        return nullptr;
    }
    StringBuffer* backing = storage(buf);
    char* result = backing->copy_to_heap();
    buffer_destroy_impl(buf);
    return result;
}

size_t buffer_length_impl(const Buffer* buf) {
    return buf ? storage(buf)->length() : 0;
}

void buffer_clear_impl(Buffer* buf) {
    if (!buf) {
        return;
    }
    StringBuffer* backing = storage(buf);
    backing->clear();
    backing->sync_legacy_header(buf);
}

bool buffer_is_empty_impl(const Buffer* buf) {
    return buf ? storage(buf)->empty() : true;
}

void buffer_reserve_impl(Buffer* buf, size_t capacity) {
    assert(buf != nullptr);
    StringBuffer* backing = storage(buf);
    backing->reserve(capacity);
    backing->sync_legacy_header(buf);
}

}  // namespace vj::utils
