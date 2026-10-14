#pragma once

/**
 * @file xml_view.hpp
 * @brief C++20 views and ownership contracts for the XML ABI.
 */

#include "vj/xml.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace vj {

enum class XmlNodeType : int {
    element = VJ_XML_ELEMENT,
    text = VJ_XML_TEXT,
    comment = VJ_XML_COMMENT,
    cdata = VJ_XML_CDATA,
    document = VJ_XML_DOCUMENT,
};

template <typename T, void (*Destroy)(T*)>
class XmlHandleGuard {
   public:
    explicit XmlHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~XmlHandleGuard() noexcept { reset(); }

    XmlHandleGuard(const XmlHandleGuard&) = delete;
    XmlHandleGuard& operator=(const XmlHandleGuard&) = delete;
    XmlHandleGuard(XmlHandleGuard&& other) noexcept : handle_(other.release()) {}

    XmlHandleGuard& operator=(XmlHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    T* handle_;
};

class XmlNodeView {
   public:
    explicit XmlNodeView(const VjXmlNode* node) noexcept : node_(node) {}

    [[nodiscard]] explicit operator bool() const noexcept { return node_ != nullptr; }
    [[nodiscard]] const VjXmlNode* get() const noexcept { return node_; }
    [[nodiscard]] XmlNodeType type() const noexcept {
        return node_ ? static_cast<XmlNodeType>(node_->type) : XmlNodeType::document;
    }
    [[nodiscard]] const char* name() const noexcept { return node_ ? node_->name : nullptr; }
    [[nodiscard]] const char* content() const noexcept {
        return node_ ? node_->content : nullptr;
    }
    [[nodiscard]] std::size_t child_count() const noexcept { return vj_xml_child_count(node_); }
    [[nodiscard]] const char* attribute(const char* name) const noexcept {
        return vj_xml_get_attr(node_, name);
    }
    [[nodiscard]] bool has_attribute(const char* name) const noexcept {
        return vj_xml_has_attr(node_, name);
    }
    [[nodiscard]] XmlNodeView root() const noexcept { return XmlNodeView(vj_xml_root(node_)); }
    [[nodiscard]] XmlNodeView find_child(const char* name) const noexcept {
        return XmlNodeView(vj_xml_find_child(node_, name));
    }
    [[nodiscard]] XmlNodeView find_path(const char* path) const noexcept {
        return XmlNodeView(vj_xml_find_path(node_, path));
    }

   private:
    const VjXmlNode* node_;
};

class XmlResultGuard {
   public:
    explicit XmlResultGuard(VjXmlResult result) noexcept : result_(result) {}
    ~XmlResultGuard() noexcept { reset(); }

    XmlResultGuard(const XmlResultGuard&) = delete;
    XmlResultGuard& operator=(const XmlResultGuard&) = delete;
    XmlResultGuard(XmlResultGuard&& other) noexcept : result_(other.result_) {
        other.result_ = {};
    }

    XmlResultGuard& operator=(XmlResultGuard&& other) noexcept {
        if (this != &other) {
            reset();
            result_ = other.result_;
            other.result_ = {};
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return result_.document != nullptr; }
    [[nodiscard]] VjXmlResult* raw() noexcept { return &result_; }
    [[nodiscard]] const VjXmlResult* raw() const noexcept { return &result_; }
    [[nodiscard]] VjXmlNode* document() const noexcept { return result_.document; }
    [[nodiscard]] const char* error() const noexcept { return result_.error; }
    [[nodiscard]] std::size_t error_line() const noexcept { return result_.error_line; }
    [[nodiscard]] std::size_t error_column() const noexcept { return result_.error_col; }
    [[nodiscard]] XmlNodeView view() const noexcept { return XmlNodeView(result_.document); }

    void reset(VjXmlResult result = {}) noexcept {
        vj_xml_result_free(&result_);
        result_ = result;
    }

   private:
    VjXmlResult result_;
};

using XmlNodeGuard = XmlHandleGuard<VjXmlNode, &vj_xml_free>;

static_assert(!std::is_copy_constructible_v<XmlNodeGuard>);
static_assert(std::is_move_constructible_v<XmlNodeGuard>);
static_assert(!std::is_copy_constructible_v<XmlResultGuard>);
static_assert(std::is_move_constructible_v<XmlResultGuard>);
static_assert(std::is_trivially_copyable_v<XmlNodeView>);

}  // namespace vj
