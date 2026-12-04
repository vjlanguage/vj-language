#include "vj/component_baseline_code.hpp"

namespace vj::engine::cpp {

// Linux release packaging currently has the checked typed-slot path but no
// qualified direct-code emitter.  Keep that boundary explicit: callers get a
// normal capability failure and can fall back through the shared checked
// runtime contract, while the product remains link-complete for the target.
struct ComponentBaselineCode::Storage {};
class ComponentBaselineCode::Version {};
const CheckedComponentProgram::FunctionPlan* ComponentBaselineCode::version_plan(const Version&) noexcept { return nullptr; }

ComponentBaselineCode::ComponentBaselineCode(
    std::shared_ptr<const CheckedComponentProgram> program)
    : program_(std::move(program)), identity_(std::make_shared<const std::uint8_t>(0)),
      storage_(std::make_shared<Storage>()) {}

ComponentBaselineCode::~ComponentBaselineCode() = default;

bool ComponentBaselineCode::ensure_compiled(std::uint32_t, std::string& error) const {
    error = "component baseline native code is unavailable for this target";
    return false;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::compile(
    std::shared_ptr<const CheckedComponentProgram>, std::string& error,
    VjCppStartupTraceEventFn, void*, bool) {
    error = "component baseline native code is unavailable for this target";
    return {};
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::create_worker_catalog(
    std::shared_ptr<const ComponentBaselineCode>, std::string& error,
    VjCppStartupTraceEventFn, void*) {
    error = "component baseline native code is unavailable for this target";
    return {};
}

std::shared_ptr<const ComponentBaselineCode::Version>
ComponentBaselineCode::prepare_version(std::uint32_t, std::string& error,
    std::shared_ptr<const ComponentTracePlan>) const {
    error = "component optimized native code is unavailable for this target";
    return {};
}

bool ComponentBaselineCode::publish_version(std::uint32_t,
    std::shared_ptr<const Version>, bool* retryable) const noexcept {
    if (retryable) *retryable = false;
    return false;
}

std::uint64_t ComponentBaselineCode::removed_scalar_loads(std::uint32_t) const noexcept {
    return 0;
}

std::optional<ComponentNativeImage> ComponentBaselineCode::emit_image(
    std::shared_ptr<const CheckedComponentProgram>, std::string& error) {
    error = "component native image emission is unavailable for this target";
    return std::nullopt;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::load_image(
    std::shared_ptr<const CheckedComponentProgram> program,
    std::shared_ptr<const ComponentNativeImage> image, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context) {
    if (!image) {
        error = "component native image has no owner";
        return {};
    }
    return load_image(std::move(program), *image, error, trace, trace_context);
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::load_image(
    std::shared_ptr<const CheckedComponentProgram>, const ComponentNativeImage&,
    std::string& error, VjCppStartupTraceEventFn, void*) {
    error = "component native image loading is unavailable for this target";
    return {};
}

bool ComponentBaselineCode::run(std::uint32_t, ComponentNativeFrame&,
    ComponentNativeCursor&, ComponentNativeControl&, std::string& error,
    ComponentNativeEntryTier,const CheckedComponentProgram::FunctionPlan&) const {
    error = "component baseline native execution is unavailable for this target";
    return false;
}

std::size_t ComponentBaselineCode::code_bytes() const noexcept { return 0; }

} // namespace vj::engine::cpp
