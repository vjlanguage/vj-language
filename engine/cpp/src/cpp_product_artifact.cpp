#include "vj/checked_program_artifact_file.hpp"
#include "vj/checked_storage_unit_capture.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/cpp_product_runner.h"
#include "cpp_product_diagnostics.hpp"
#include <exception>
#include <new>

using vj::engine::cpp::product_detail::set_error;
using vj::engine::cpp::product_detail::StartupPhaseTimer;

namespace {

bool write_component_artifact(
    const vj::engine::cpp::CheckedComponentProgram& component,
    const char* entry_source_path, const char* executable_path,
    const char* output_path, char* error_buffer, std::size_t error_buffer_size,
    bool aot_package, const vj::engine::cpp::ComponentNativeImage* native_image) {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedProgramArtifact::Digest producer{};
    if (!checked_artifact_producer_identity(executable_path, producer, error)) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    auto bytes = CheckedProgramArtifact::encode(component, entry_source_path, producer, {}, error,
        aot_package, native_image);
    const bool written = bytes && write_checked_artifact_file(output_path, *bytes, error);
    set_error(error_buffer, error_buffer_size, written ? std::string_view{} : error);
    return written;
}

} // namespace

// Keep the artifact admission translation unit sensitive to its inline codec
// headers; the repository Zig/C++ cache keys the compiled source unit.
// The admission profile is emitted only when startup tracing is requested.
// Untrusted artifact decoding retains nonallocating preflight passes.
// CFG admission tracing separates structural copying from graph validation.

bool vj_cpp_product_write_artifact(
    const vj::engine::cpp::CheckedSourceProgram& program,
    const char* entry_source_path, const char* executable_path,
    const char* output_path, char* error_buffer, std::size_t error_buffer_size,
    bool aot_package) try {
    using namespace vj::engine::cpp;
    std::string error;
    std::shared_ptr<const CheckedSourceProgram> borrowed(
        &program, [](const CheckedSourceProgram*) noexcept {});
    // Packages use the same body publisher as ordinary execution. Direct
    // source materialization omits its logical cross-package reference proofs.
    auto component = CheckedComponentProgram::freeze(std::move(borrowed), 16 * 1024 * 1024, error);
    if (!component) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    // Capture the original checked owners before any optimization changes
    // instruction placement. The new complete-unit publication owns all data
    // and bodies independently of compiler leaves and their private jobs.
    auto units = CheckedStorageUnitCapture::capture(*component, {}, error);
    if (!units) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    const auto primary = component->primary_package_unit()
        ? std::optional{component->primary_package_unit()->identity()} : std::nullopt;
    std::optional<CheckedSourceProgram::ExecutionOrder> order;
    if (const auto& closure=component->linked_program()) {
        const auto entry=closure->function_identity(program.entry_function());
        if (!entry) {set_error(error_buffer,error_buffer_size,"artifact source entry has no logical owner");return false;}
        order=CheckedSourceProgram::ExecutionOrder{*entry,{}};
        for (const auto row:program.initializers_snapshot()) {
            const auto id=closure->function_identity(row);
            if (!id) {set_error(error_buffer,error_buffer_size,"artifact initializer has no logical owner");return false;}
            order->initializers.push_back(*id);
        }
    }
    const auto& initialization=program.module_initialization();
    auto canonical = CheckedStorageUnit::link(*units,error,primary,order?&*order:nullptr,
        initialization?&initialization->graph():nullptr,initialization?&initialization->root():nullptr);
    if (!canonical) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    auto canonical_component = CheckedComponentProgram::freeze(canonical, 16 * 1024 * 1024, error);
    if (!canonical_component) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    component = std::move(canonical_component);
    if (aot_package) {
        // Optimize complete canonical bodies only after the shared publisher
        // has authenticated their references. Keep the original component
        // alive until its replacement generation has been admitted.
        if (!component->materialize_all_bodies_for_artifact(error)) {
            set_error(error_buffer, error_buffer_size, error); return false;
        }
        auto optimized = canonical->republish_optimized(error);
        if (!optimized) {
            set_error(error_buffer, error_buffer_size, error); return false;
        }
        auto replacement = CheckedComponentProgram::freeze(std::move(optimized), 16 * 1024 * 1024, error);
        if (!replacement) {
            set_error(error_buffer, error_buffer_size, error); return false;
        }
        component = std::move(replacement);
    }
    // Ordinary checked packages retain the typed-slot program and promote
    // native code through feedback after launch. Only explicit AOT packages
    // persist a complete native catalog; carrying one in every ordinary
    // artifact would bypass the same cold-start contract as source `run`.
    if (!aot_package)
        return write_component_artifact(*component, entry_source_path, executable_path, output_path,
            error_buffer, error_buffer_size, false, nullptr);
    auto native_image = ComponentBaselineCode::emit_image(component, error);
    if (!native_image) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    return write_component_artifact(*component, entry_source_path, executable_path, output_path,
        error_buffer, error_buffer_size, aot_package, &*native_image);
} catch (const std::bad_alloc&) {
    set_error(error_buffer, error_buffer_size, "C++ artifact publication allocation failed"); return false;
} catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what()); return false;
} catch (...) {
    set_error(error_buffer, error_buffer_size, "unexpected C++ artifact publication exception"); return false;
}

std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> vj_cpp_product_prepare_component(
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> program,
    char* error_buffer, std::size_t error_buffer_size,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage>* native_image,
    VjCppStartupTraceEventFn startup_trace_event,
    void* startup_trace_context, bool aot_package) try {
    using namespace vj::engine::cpp;
    if (native_image) native_image->reset();
    if (!program) {
        set_error(error_buffer, error_buffer_size, "source component preparation requires a program");
        return {};
    }
    std::string error;
    StartupPhaseTimer freeze_phase(startup_trace_event, startup_trace_context,
        "cpp.source-component.freeze");
    CheckedSourceProgram::LoweringProfile profile{startup_trace_event,startup_trace_context};
    auto component = CheckedComponentProgram::freeze(std::move(program), 16 * 1024 * 1024, error,
        startup_trace_event ? &profile : nullptr);
    freeze_phase.finish();
    if (!component) {
        set_error(error_buffer, error_buffer_size, error); return {};
    }
    // Ordinary source execution starts on the typed-slot tier. Native
    // baseline code is a feedback-driven promotion, so emitting and copying
    // a complete native image here only lengthens cold startup and repeats
    // work that the tier owner can perform asynchronously after hotness is
    // observed. Explicit AOT remains eager because its contract requires a
    // complete persisted native catalog.
    if (aot_package) {
        StartupPhaseTimer image_phase(startup_trace_event, startup_trace_context,
            "cpp.source-component.emit-native-image");
        auto image = ComponentBaselineCode::emit_image(component, error);
        image_phase.finish();
        if (!image) {
            set_error(error_buffer, error_buffer_size, error); return {};
        }
        if (native_image) *native_image = std::make_shared<const ComponentNativeImage>(std::move(*image));
    }
    set_error(error_buffer, error_buffer_size, {});
    return component;
} catch (const std::bad_alloc&) {
    set_error(error_buffer, error_buffer_size, "C++ source component preparation allocation failed"); return {};
} catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what()); return {};
} catch (...) {
    set_error(error_buffer, error_buffer_size, "unexpected C++ source component preparation exception"); return {};
}

bool vj_cpp_product_write_component_artifact(
    const vj::engine::cpp::CheckedComponentProgram& component,
    const char* entry_source_path, const char* executable_path,
    const char* output_path, char* error_buffer, std::size_t error_buffer_size,
    bool aot_package, const vj::engine::cpp::ComponentNativeImage* native_image) try {
    return write_component_artifact(component, entry_source_path, executable_path, output_path,
        error_buffer, error_buffer_size, aot_package, native_image);
} catch (const std::bad_alloc&) {
    set_error(error_buffer, error_buffer_size, "C++ component artifact publication allocation failed"); return false;
} catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what()); return false;
} catch (...) {
    set_error(error_buffer, error_buffer_size, "unexpected C++ component artifact publication exception"); return false;
}

std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> vj_cpp_product_read_artifact(
    const char* input_path, const char* executable_path,
    std::string& entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event, void* startup_trace_context,
    bool* aot_package,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage>* native_image,
    const std::array<std::uint8_t, 32>* trusted_artifact_digest) try {
    using namespace vj::engine::cpp;
    entry_source_path.clear();
    if (aot_package) *aot_package = false;
    if (native_image) native_image->reset();
    std::string error;
    CheckedProgramArtifact::Digest producer{};
    if (!checked_artifact_producer_identity(executable_path, producer, error)) {
        set_error(error_buffer, error_buffer_size, error); return {};
    }
    auto loaded = read_checked_artifact_file(input_path, producer, {}, error,
        startup_trace_event, startup_trace_context, trusted_artifact_digest);
    if (!loaded) { set_error(error_buffer, error_buffer_size, error); return {}; }
    entry_source_path = std::move(loaded->entry_source_path);
    if (aot_package) *aot_package = loaded->aot_package;
    if (native_image) *native_image = std::move(loaded->native_image);
    set_error(error_buffer, error_buffer_size, {});
    return std::move(loaded->component);
} catch (const std::bad_alloc&) {
    entry_source_path.clear();
    set_error(error_buffer, error_buffer_size, "C++ artifact admission allocation failed"); return {};
} catch (const std::exception& exception) {
    entry_source_path.clear();
    set_error(error_buffer, error_buffer_size, exception.what()); return {};
} catch (...) {
    entry_source_path.clear();
    set_error(error_buffer, error_buffer_size, "unexpected C++ artifact admission exception"); return {};
}
