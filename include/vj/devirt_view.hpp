#pragma once
/**
 * @file devirt_view.hpp
 * @brief C++20 views and RAII ownership for devirtualization analysis.
 */

#include "vj/devirt.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

class TypeInfoView {
   public:
    explicit TypeInfoView(const TypeInfo* type) noexcept : type_(type) {}

    [[nodiscard]] explicit operator bool() const noexcept { return type_ != nullptr; }
    [[nodiscard]] const TypeInfo* raw() const noexcept { return type_; }
    [[nodiscard]] std::string_view name() const noexcept {
        return type_ && type_->name ? std::string_view(type_->name) : std::string_view{};
    }
    [[nodiscard]] std::uint32_t id() const noexcept { return type_ ? type_->id : 0; }
    [[nodiscard]] bool final() const noexcept { return type_ && type_->is_final; }
    [[nodiscard]] bool abstract() const noexcept { return type_ && type_->is_abstract; }
    [[nodiscard]] std::size_t child_count() const noexcept {
        return type_ ? type_->child_count : 0;
    }
    [[nodiscard]] TypeInfoView parent() const noexcept {
        return TypeInfoView(type_ ? type_->parent : nullptr);
    }
    [[nodiscard]] TypeInfoView child(std::size_t index) const noexcept {
        return TypeInfoView(type_ && index < type_->child_count ? type_->children[index]
                                                                  : nullptr);
    }

   private:
    const TypeInfo* type_;
};

class ClassHierarchyView {
   public:
    explicit ClassHierarchyView(const ClassHierarchy* hierarchy) noexcept : hierarchy_(hierarchy) {}

    [[nodiscard]] explicit operator bool() const noexcept { return hierarchy_ != nullptr; }
    [[nodiscard]] const ClassHierarchy* raw() const noexcept { return hierarchy_; }
    [[nodiscard]] std::size_t type_count() const noexcept {
        return hierarchy_ ? hierarchy_->type_count : 0;
    }
    [[nodiscard]] TypeInfoView root() const noexcept {
        return TypeInfoView(hierarchy_ ? hierarchy_->root : nullptr);
    }
    [[nodiscard]] TypeInfoView type(std::size_t index) const noexcept {
        return TypeInfoView(hierarchy_ && index < hierarchy_->type_count
                                ? hierarchy_->types[index]
                                : nullptr);
    }
    [[nodiscard]] TypeInfoView find(std::string_view name) const {
        if (!hierarchy_ || name.find('\0') != std::string_view::npos) return TypeInfoView(nullptr);
        std::string copy(name);
        return TypeInfoView(class_hierarchy_find_type(const_cast<ClassHierarchy*>(hierarchy_),
                                                      copy.c_str()));
    }

   private:
    const ClassHierarchy* hierarchy_;
};

class DevirtConfigView {
   public:
    explicit DevirtConfigView(const DevirtConfig* config) noexcept : config_(config) {}

    [[nodiscard]] explicit operator bool() const noexcept { return config_ != nullptr; }
    [[nodiscard]] const DevirtConfig* raw() const noexcept { return config_; }
    [[nodiscard]] bool class_hierarchy_analysis() const noexcept {
        return config_ && config_->enable_cha;
    }
    [[nodiscard]] bool type_propagation() const noexcept {
        return config_ && config_->enable_type_prop;
    }
    [[nodiscard]] bool speculative() const noexcept { return config_ && config_->enable_speculative; }
    [[nodiscard]] bool interfaces() const noexcept { return config_ && config_->enable_interface; }
    [[nodiscard]] std::uint32_t max_targets() const noexcept {
        return config_ ? config_->max_targets : 0;
    }
    [[nodiscard]] std::uint32_t min_frequency() const noexcept {
        return config_ ? config_->min_frequency : 0;
    }

   private:
    const DevirtConfig* config_;
};

class DevirtStatsView {
   public:
    explicit DevirtStatsView(const DevirtStats* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const DevirtStats* raw() const noexcept { return stats_; }
    [[nodiscard]] std::uint32_t virtual_calls() const noexcept {
        return stats_ ? stats_->virtual_calls_found : 0;
    }
    [[nodiscard]] std::uint32_t devirtualized_calls() const noexcept {
        return stats_ ? stats_->calls_devirtualized : 0;
    }
    [[nodiscard]] std::uint32_t guards_inserted() const noexcept {
        return stats_ ? stats_->guards_inserted : 0;
    }

   private:
    const DevirtStats* stats_;
};

class ClassHierarchyGuard {
   public:
    explicit ClassHierarchyGuard(ClassHierarchy* hierarchy = nullptr) noexcept : hierarchy_(hierarchy) {}
    ~ClassHierarchyGuard() noexcept { reset(); }

    ClassHierarchyGuard(const ClassHierarchyGuard&) = delete;
    ClassHierarchyGuard& operator=(const ClassHierarchyGuard&) = delete;
    ClassHierarchyGuard(ClassHierarchyGuard&& other) noexcept : hierarchy_(other.release()) {}
    ClassHierarchyGuard& operator=(ClassHierarchyGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static ClassHierarchyGuard create() noexcept {
        return ClassHierarchyGuard(class_hierarchy_create());
    }
    [[nodiscard]] explicit operator bool() const noexcept { return hierarchy_ != nullptr; }
    [[nodiscard]] ClassHierarchy* raw() const noexcept { return hierarchy_; }
    [[nodiscard]] ClassHierarchyView view() const noexcept { return ClassHierarchyView(hierarchy_); }
    [[nodiscard]] ClassHierarchy* release() noexcept {
        ClassHierarchy* result = hierarchy_;
        hierarchy_ = nullptr;
        return result;
    }
    void reset(ClassHierarchy* hierarchy = nullptr) noexcept {
        if (hierarchy_) class_hierarchy_destroy(hierarchy_);
        hierarchy_ = hierarchy;
    }

   private:
    ClassHierarchy* hierarchy_;
};

class DevirtContextGuard {
   public:
    explicit DevirtContextGuard(DevirtContext* context = nullptr) noexcept : context_(context) {}
    ~DevirtContextGuard() noexcept { reset(); }

    DevirtContextGuard(const DevirtContextGuard&) = delete;
    DevirtContextGuard& operator=(const DevirtContextGuard&) = delete;
    DevirtContextGuard(DevirtContextGuard&& other) noexcept : context_(other.release()) {}
    DevirtContextGuard& operator=(DevirtContextGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static DevirtContextGuard create() noexcept {
        return DevirtContextGuard(devirt_context_create(nullptr));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return context_ != nullptr; }
    [[nodiscard]] DevirtContext* raw() const noexcept { return context_; }
    [[nodiscard]] ClassHierarchyView hierarchy() const noexcept {
        return ClassHierarchyView(context_ ? context_->hierarchy : nullptr);
    }
    [[nodiscard]] DevirtConfigView config() const noexcept {
        return DevirtConfigView(context_ ? &context_->config : nullptr);
    }
    [[nodiscard]] DevirtStatsView stats() const noexcept {
        return DevirtStatsView(context_ ? devirt_get_stats(context_) : nullptr);
    }
    [[nodiscard]] DevirtContext* release() noexcept {
        DevirtContext* result = context_;
        context_ = nullptr;
        return result;
    }
    void reset(DevirtContext* context = nullptr) noexcept {
        if (context_) devirt_context_destroy(context_);
        context_ = context;
    }

   private:
    DevirtContext* context_;
};

static_assert(!std::is_copy_constructible_v<ClassHierarchyGuard>);
static_assert(std::is_move_constructible_v<ClassHierarchyGuard>);
static_assert(!std::is_copy_constructible_v<DevirtContextGuard>);
static_assert(std::is_move_constructible_v<DevirtContextGuard>);

}  // namespace vj
