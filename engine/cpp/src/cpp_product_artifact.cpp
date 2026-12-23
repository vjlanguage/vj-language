#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_program_artifact_file.hpp"
#include "vj/checked_storage_unit_capture.hpp"
#include "vj/checked_optimized_generation.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/cpp_product_runner.h"
#include "vj/standalone_program.hpp"
#include <filesystem>
#include "cpp_product_diagnostics.hpp"
#include <exception>
#include <new>
#if defined(__linux__) && defined(__aarch64__)
#include <sched.h>
#endif
#ifdef __APPLE__
#include <crt_externs.h>
#include <spawn.h>
#include <sys/wait.h>
#endif

using vj::engine::cpp::product_detail::set_error;
using vj::engine::cpp::product_detail::StartupPhaseTimer;

namespace {

#ifdef __APPLE__
bool codesign(char* const arguments[]) {
    pid_t child{};
    if (::posix_spawn(&child, "/usr/bin/codesign", nullptr, nullptr, arguments, *_NSGetEnviron()) != 0)
        return false;
    int status = 0;
    pid_t waited;
    do { waited = ::waitpid(child, &status, 0); } while (waited < 0 && errno == EINTR);
    return waited == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool sign_executable(const char* path, const char* output, std::string& error) {
    auto stage = std::filesystem::absolute(path).string();
    auto identifier = std::filesystem::path(output).filename().string();
    char command[] = "codesign";
    char force[] = "--force";
    char sign[] = "--sign";
    char adhoc[] = "-";
    char identifier_option[] = "--identifier";
    char verify[] = "--verify";
    char strict[] = "--strict";
    char* sign_args[]{command, force, sign, adhoc, identifier_option, identifier.data(), stage.data(), nullptr};
    char* verify_args[]{command, verify, strict, stage.data(), nullptr};
    if (!codesign(sign_args) || !codesign(verify_args)) {
        error = "cannot sign and verify the standalone Mach-O executable";
        return false;
    }
    return true;
}

bool embed_macho(std::vector<std::uint8_t>& image, std::span<const std::uint8_t> payload, std::string& error) {
    auto layout = vj::standalone::macho_layout(image);
    if (!layout) {
        error = "standalone template must be a thin Mach-O executable";
        return false;
    }
    auto& [symbols, signature, linkedit, symbols_offset, signature_offset, linkedit_offset] = *layout;
    const std::uint64_t strings_end = static_cast<std::uint64_t>(symbols.stroff) + symbols.strsize;
    const std::uint64_t insertion = signature_offset ? signature.dataoff : image.size();
    // Preserve all existing symbol indexes and LINKEDIT offsets. Extend the
    // string table's tail and relocate only the old signature before signing.
    if (strings_end > insertion || insertion > image.size() || insertion - strings_end >= 16 ||
        linkedit.fileoff > symbols.stroff ||
        linkedit.filesize != image.size() - linkedit.fileoff ||
        (signature_offset && signature.datasize != image.size() - insertion) ||
        !std::all_of(image.begin() + static_cast<std::ptrdiff_t>(strings_end),
            image.begin() + static_cast<std::ptrdiff_t>(insertion),
            [](std::uint8_t byte) { return byte == 0; })) {
        error = "unsupported standalone Mach-O link-edit layout";
        return false;
    }
    const auto padding = (16 - (insertion + payload.size() + vj::standalone::footer_size) % 16) % 16;
    const auto growth = padding + payload.size() + vj::standalone::footer_size;
    if (insertion + growth > UINT32_MAX) {
        error = "standalone Mach-O link-edit data exceeds format limits";
        return false;
    }
    std::vector<std::uint8_t> body(padding);
    vj::standalone::append(body, payload);
    image.insert(image.begin() + static_cast<std::ptrdiff_t>(insertion), body.begin(), body.end());
    symbols.strsize = static_cast<std::uint32_t>(insertion + growth - symbols.stroff);
    if (signature_offset) {
        signature.dataoff += static_cast<std::uint32_t>(growth);
        std::memcpy(image.data() + signature_offset, &signature, sizeof(signature));
    }
    linkedit.filesize += growth;
    const auto header = vj::standalone::macho_command<mach_header_64>(image, 0);
    const std::uint64_t page = header.cputype == CPU_TYPE_ARM64 ? 16384 : 4096;
    linkedit.vmsize = (linkedit.filesize + page - 1) & ~(page - 1);
    std::memcpy(image.data() + symbols_offset, &symbols, sizeof(symbols));
    std::memcpy(image.data() + linkedit_offset, &linkedit, sizeof(linkedit));
    return true;
}
#endif

#if defined(__linux__) || defined(__APPLE__)
bool write_executable(const char* executable_path, const char* output_path,
    std::span<const std::uint8_t> payload, const vj::engine::cpp::CheckedProgramArtifact::Digest& producer,
    bool aot, std::string& error) {
    const std::filesystem::path compiler(executable_path);
    const auto runner = aot ? compiler : compiler.parent_path() / "vj-run";
    std::error_code equivalent_error;
    if (std::filesystem::equivalent(runner, output_path, equivalent_error) ||
        std::filesystem::equivalent(compiler, output_path, equivalent_error)) {
        error = "standalone output would overwrite the compiler or runner";
        return false;
    }
    std::ifstream input(runner, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0) {
        error = "cannot read standalone runner template; build vj and vj-run together";
        return false;
    }
    std::vector<std::uint8_t> image(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(image.data()), image.size())) {
        error = "cannot read standalone executable template";
        return false;
    }
    if (!aot && std::search(image.begin(), image.end(), producer.begin(), producer.end()) == image.end()) {
        error = "vj-run template is incompatible with this vj build";
        return false;
    }
#ifdef __APPLE__
    return embed_macho(image, payload, error) &&
        vj::engine::cpp::write_checked_artifact_file(output_path, image, error, true, sign_executable);
#else
    vj::standalone::append(image, payload);
    return vj::engine::cpp::write_checked_artifact_file(output_path, image, error, true);
#endif
}
#endif

bool write_component_artifact(
    const vj::engine::cpp::CheckedComponentProgram& component,
    const char* entry_source_path, const char* executable_path,
    const char* output_path, char* error_buffer, std::size_t error_buffer_size,
    bool aot_package, const vj::engine::cpp::ComponentNativeImage* native_image,
    bool executable = false) {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedProgramArtifact::Digest producer{};
    if (!checked_artifact_producer_identity(executable_path, producer, error)) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    auto bytes = CheckedProgramArtifact::encode(component, entry_source_path, producer, {}, error,
        aot_package, native_image);
    const bool written = bytes && (executable
#if defined(__linux__) || defined(__APPLE__)
        ? write_executable(executable_path, output_path, *bytes, producer, aot_package, error)
#else
        ? (error = "standalone executable emission requires a Linux or macOS build", false)
#endif
        : write_checked_artifact_file(output_path, *bytes, error));
    set_error(error_buffer, error_buffer_size, written ? std::string_view{} : error);
    return written;
}

std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> canonical_component(
    const vj::engine::cpp::CheckedComponentProgram& component,
    const vj::engine::cpp::CheckedSourceProgram& program, std::string& error) {
    using namespace vj::engine::cpp;
    auto units = CheckedStorageUnitCapture::capture(component, {}, error);
    if (!units) return {};
    const auto primary = component.primary_package_unit()
        ? std::optional{component.primary_package_unit()->identity()} : std::nullopt;
    std::optional<CheckedSourceProgram::ExecutionOrder> order;
    if (const auto& closure = component.linked_program()) {
        const auto entry = closure->function_identity(program.entry_function());
        if (!entry) { error = "artifact entry has no logical owner"; return {}; }
        order = CheckedSourceProgram::ExecutionOrder{*entry, {}};
        for (const auto row : program.initializers_snapshot()) {
            const auto id = closure->function_identity(row);
            if (!id) { error = "artifact initializer has no logical owner"; return {}; }
            order->initializers.push_back(*id);
        }
    }
    const auto& initialization = program.module_initialization();
    auto linked = CheckedStorageUnit::link(*units, error, primary, order ? &*order : nullptr,
        initialization ? &initialization->graph() : nullptr,
        initialization ? &initialization->root() : nullptr,
        nullptr,nullptr,{},program.storage_type_path_relocations().get());
    if (!linked) return {};
    return CheckedComponentProgram::freeze(std::move(linked), 16 * 1024 * 1024, error);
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
    bool aot_package, bool executable) try {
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
    if (aot_package) {
        // The native image and persisted tables must share the canonical
        // complete-unit layout. Canonicalize before deriving either artifact
        // so code generation cannot bind to the pre-link function ordering.
        auto canonical = canonical_component(*component, program, error);
        if (!canonical) {
            set_error(error_buffer, error_buffer_size, error); return false;
        }
        auto optimized = CheckedOptimizedGeneration::derive(canonical, 16 * 1024 * 1024, error);
        if (!optimized) {
            set_error(error_buffer, error_buffer_size, error); return false;
        }
        auto native_image = ComponentBaselineCode::emit_image(optimized, error);
        if (!native_image) {
            set_error(error_buffer, error_buffer_size, error); return false;
        }
        return write_component_artifact(*optimized, entry_source_path, executable_path, output_path,
            error_buffer, error_buffer_size, true, &*native_image, executable);
    }
    // Capture the original checked owners before any optimization changes
    // instruction placement. The new complete-unit publication owns all data
    // and bodies independently of compiler leaves and their private jobs.
    auto canonicalized = canonical_component(*component, program, error);
    if (!canonicalized) {
        set_error(error_buffer, error_buffer_size, error); return false;
    }
    component = std::move(canonicalized);
    // Ordinary checked packages retain the typed-slot program and promote
    // native code through feedback after launch. Only explicit AOT packages
    // persist a complete native catalog; carrying one in every ordinary
    // artifact would bypass the same cold-start contract as source `run`.
    return write_component_artifact(*component, entry_source_path, executable_path, output_path,
        error_buffer, error_buffer_size, false, nullptr, executable);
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
#if defined(__linux__) && defined(__aarch64__)
        // Preserve body-and-plan order while removing per-body handoffs
        // when the process can actually schedule on more than one CPU.
        cpu_set_t available{};
        if (::sched_getaffinity(0, sizeof(available), &available) == 0 &&
            CPU_COUNT(&available) > 1 && !component->prepare_deferred_source_aot_plans(error)) {
            set_error(error_buffer, error_buffer_size, error);
            return {};
        }
#endif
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
    const std::array<std::uint8_t, 32>* trusted_artifact_digest,
    std::span<const std::uint8_t> embedded_program) try {
    using namespace vj::engine::cpp;
    entry_source_path.clear();
    if (aot_package) *aot_package = false;
    if (native_image) native_image->reset();
    std::string error;
    CheckedProgramArtifact::Digest producer{};
    if (!checked_artifact_producer_identity(executable_path, producer, error)) {
        set_error(error_buffer, error_buffer_size, error); return {};
    }
    return vj_cpp_product_read_paired_artifact(input_path, producer, entry_source_path,
        error_buffer, error_buffer_size, startup_trace_event, startup_trace_context,
        aot_package, native_image, trusted_artifact_digest, embedded_program);
} catch (const std::bad_alloc&) {
    set_error(error_buffer, error_buffer_size, "C++ artifact admission allocation failed"); return {};
} catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what()); return {};
} catch (...) {
    set_error(error_buffer, error_buffer_size, "unexpected C++ artifact admission exception"); return {};
}
