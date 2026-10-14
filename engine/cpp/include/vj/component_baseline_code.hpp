#pragma once

#include "vj/checked_component_program.hpp"
#include "vj/component_native_invocation.hpp"
#include "vj/component_native_image.hpp"
#include <optional>
#include <string>
#include "vj/startup_trace_event.h"

namespace vj::engine::cpp {

// Immutable machine catalog. Entry addresses never cross the activation owner.
class ComponentBaselineCode final {
    friend class ComponentJobFrames;
    friend class ComponentNativeInvocationFixture;
    friend class ComponentExecutionTiers;
    struct Storage;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::unique_ptr<Storage> storage_;
    explicit ComponentBaselineCode(std::shared_ptr<const CheckedComponentProgram> program);
    bool ensure_compiled(std::uint32_t function, std::string& error) const;
public:
    ~ComponentBaselineCode();
    ComponentBaselineCode(const ComponentBaselineCode&) = delete;
    ComponentBaselineCode& operator=(const ComponentBaselineCode&) = delete;
    static std::shared_ptr<const ComponentBaselineCode> compile(
        std::shared_ptr<const CheckedComponentProgram> program, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
        bool eager = false);
    // Create a separate feedback-driven JIT catalog and materialize only the
    // function that crossed the promotion threshold. The catalog deliberately
    // shares the checked program but owns independent executable memory, so a
    // JIT publication can evolve without aliasing or invalidating baseline
    // code. Additional optimizing lowering belongs behind this boundary.
    static std::shared_ptr<const ComponentBaselineCode> compile_jit(
        std::shared_ptr<const CheckedComponentProgram> program, std::uint32_t function,
        std::string& error, VjCppStartupTraceEventFn trace = nullptr,
        void* trace_context = nullptr);
    static std::optional<ComponentNativeImage> emit_image(
        std::shared_ptr<const CheckedComponentProgram> program, std::string& error);
    static std::shared_ptr<const ComponentBaselineCode> load_image(
        std::shared_ptr<const CheckedComponentProgram> program,
        const ComponentNativeImage& image, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr);
    bool run(std::uint32_t function, ComponentNativeFrame& frame,
        ComponentNativeCursor& cursor, ComponentNativeControl& control, std::string& error) const;
    const auto& program() const noexcept { return program_; }
    std::size_t code_bytes() const noexcept;
};

} // namespace vj::engine::cpp
