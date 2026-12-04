#pragma once

#include "vj/checked_component_program.hpp"
#include "vj/component_native_invocation.hpp"
#include "vj/component_native_image.hpp"
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include "vj/startup_trace_event.h"

namespace vj::engine::cpp {

class ComponentTracePlan;

// Immutable machine catalog. Entry addresses never cross the activation owner.
class ComponentBaselineCode final {
    friend class ComponentJobFrames;
    friend class ComponentNativeInvocationFixture;
    friend class ComponentExecutionTiers;
    struct Storage;
    std::shared_ptr<const CheckedComponentProgram> program_;
    const std::shared_ptr<const std::uint8_t> identity_;
    std::shared_ptr<Storage> storage_;
    explicit ComponentBaselineCode(std::shared_ptr<const CheckedComponentProgram> program);
    static std::shared_ptr<ComponentBaselineCode> create_owner(
        std::shared_ptr<const CheckedComponentProgram> program);
    static std::shared_ptr<const ComponentBaselineCode> admit_image(
        std::shared_ptr<const CheckedComponentProgram> program,
        const ComponentNativeImage& image, std::shared_ptr<const ComponentNativeImage> owner,
        std::string& error, VjCppStartupTraceEventFn trace, void* trace_context);
    bool ensure_compiled(std::uint32_t function, std::string& error) const;
    [[nodiscard]] std::string_view function_name(std::uint32_t function) const noexcept;
public:
    ~ComponentBaselineCode();
    ComponentBaselineCode(const ComponentBaselineCode&) = delete;
    ComponentBaselineCode& operator=(const ComponentBaselineCode&) = delete;
    static std::shared_ptr<const ComponentBaselineCode> compile(
        std::shared_ptr<const CheckedComponentProgram> program, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
        bool eager = false);
    static std::shared_ptr<const ComponentBaselineCode> create_worker_catalog(
        std::shared_ptr<const ComponentBaselineCode> shared_base, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr);
    class Version;
private:
    std::shared_ptr<const Version> prepare_version(std::uint32_t function,
        std::string& error, std::shared_ptr<const ComponentTracePlan> trace = {}) const;
    bool publish_version(std::uint32_t function,
        std::shared_ptr<const Version> version, bool* retryable = nullptr) const noexcept;
    static const CheckedComponentProgram::FunctionPlan* version_plan(const Version& version) noexcept;
public:
    std::uint64_t removed_scalar_loads(std::uint32_t function) const noexcept;
    static std::optional<ComponentNativeImage> emit_image(
        std::shared_ptr<const CheckedComponentProgram> program, std::string& error);
    static std::shared_ptr<const ComponentBaselineCode> load_image(
        std::shared_ptr<const CheckedComponentProgram> program,
        const ComponentNativeImage& image, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr);
    // The catalog may retain this immutable image. Use the borrowed overload
    // when a caller still owns a writable alias.
    static std::shared_ptr<const ComponentBaselineCode> load_image(
        std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentNativeImage> image, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr);
    bool run(std::uint32_t function, ComponentNativeFrame& frame,
        ComponentNativeCursor& cursor, ComponentNativeControl& control, std::string& error,
        ComponentNativeEntryTier tier,const CheckedComponentProgram::FunctionPlan& active_plan) const;
    const auto& program() const noexcept { return program_; }
    std::size_t code_bytes() const noexcept;
};

} // namespace vj::engine::cpp
