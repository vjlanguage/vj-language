#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_program_artifact_file.hpp"
#include "vj/cpp_product_runner.h"
#include "cpp_product_diagnostics.hpp"

#include <exception>
#include <new>

using vj::engine::cpp::product_detail::set_error;

std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> vj_cpp_product_read_paired_artifact(
    const char* input_path, const std::array<std::uint8_t, 32>& paired_producer,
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
    auto loaded = embedded_program.empty()
        ? read_checked_artifact_file(input_path, paired_producer, {}, error,
            startup_trace_event, startup_trace_context, trusted_artifact_digest)
        : CheckedProgramArtifact::decode(embedded_program, paired_producer, {}, error,
            startup_trace_event, startup_trace_context);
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
