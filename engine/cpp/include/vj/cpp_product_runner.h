#ifndef VJ_CPP_PRODUCT_RUNNER_H
#define VJ_CPP_PRODUCT_RUNNER_H

struct SemanticAnalyzer;
struct Arena;
#include "vj/startup_trace_event.h"
#include "vj/cpp_product_options.hpp"

#include <cstddef>
#include <cstdint>
#include <array>
#include <span>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>

namespace vj::engine::cpp { class CheckedSourceProgram; class CheckedComponentProgram; class ComponentProductResult; struct ComponentNativeImage; }

// Read-only results retain their exact checked shape and managed roots.
class VjCppProductResult;
struct VjCppProductResultDeleter {
    void operator()(VjCppProductResult* result) const noexcept;
};
using VjCppProductResultOwner = std::unique_ptr<VjCppProductResult, VjCppProductResultDeleter>;
const vj::engine::cpp::ComponentProductResult* vj_cpp_product_result_value(
    const VjCppProductResult* result, char* error_buffer, std::size_t error_buffer_size);

// Publishes an immutable generation after complete semantic graph admission.
// The returned owner retains no frontend session or runtime instance.
std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> vj_cpp_product_compile(
    const SemanticAnalyzer* analyzer,
    const char* entry_name,
    const char* executable_path,
    char* error_buffer,
    std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    std::shared_ptr<const void> source_generation = {});

// Product artifact I/O belongs to the engine; CLI callers retain only opaque
// immutable program owners and never import runtime value representations.
bool vj_cpp_product_write_artifact(
    const vj::engine::cpp::CheckedSourceProgram& program,
    const char* entry_source_path, const char* executable_path,
    const char* output_path, char* error_buffer, std::size_t error_buffer_size,
    bool aot_package = false, bool executable = false);

// Freeze a freshly compiled source program once for the current process. The
// returned component is the execution owner; the optional native image is
// reused both by the current session and by artifact publication.
std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> vj_cpp_product_prepare_component(
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> program,
    char* error_buffer, std::size_t error_buffer_size,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage>* native_image = nullptr,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool aot_package = false);

// Publish an already prepared component without freezing or lowering it a
// second time. This is the source-cold handoff used by ordinary `vj run`.
bool vj_cpp_product_write_component_artifact(
    const vj::engine::cpp::CheckedComponentProgram& component,
    const char* entry_source_path, const char* executable_path,
    const char* output_path, char* error_buffer, std::size_t error_buffer_size,
    bool aot_package = false,
    const vj::engine::cpp::ComponentNativeImage* native_image = nullptr);

std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> vj_cpp_product_read_artifact(
    const char* input_path, const char* executable_path,
    std::string& entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool* aot_package = nullptr,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage>* native_image = nullptr,
    const std::array<std::uint8_t, 32>* trusted_artifact_digest = nullptr,
    std::span<const std::uint8_t> embedded_program = {});

// A deployment runner supplies the producer identity bound into its build.
std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> vj_cpp_product_read_paired_artifact(
    const char* input_path, const std::array<std::uint8_t, 32>& paired_producer,
    std::string& entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool* aot_package = nullptr,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage>* native_image = nullptr,
    const std::array<std::uint8_t, 32>* trusted_artifact_digest = nullptr,
    std::span<const std::uint8_t> embedded_program = {});

// One serialized owner thread creates, drives, closes and destroys the session.
// Trace context, when provided, outlives the session. Creation admits/binds code
// and services but executes no initializer or user function. Returned result
// owners remain rooted across later drives and session destruction.
class VjCppProductSession;
struct VjCppProductSessionDeleter {
    void operator()(VjCppProductSession* session) const noexcept;
};
using VjCppProductSessionOwner = std::unique_ptr<VjCppProductSession, VjCppProductSessionDeleter>;

VjCppProductSessionOwner vj_cpp_product_session_create(
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> checked_program,
    const char* entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool standalone_signal_shutdown = false,
    VjCppSqliteProfile sqlite_profile = VjCppSqliteProfile::RollbackFull,
    std::FILE* output = stdout,
    bool aot_package = false);

VjCppProductSessionOwner vj_cpp_product_session_create_component(
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> checked_program,
    const char* entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool standalone_signal_shutdown = false,
    VjCppSqliteProfile sqlite_profile = VjCppSqliteProfile::RollbackFull,
    std::FILE* output = stdout,
    bool aot_package = false,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image = {});

// Execute the initial entry once. Failure returns no partial result owner.
VjCppProductResultOwner vj_cpp_product_session_execute(VjCppProductSession* session,
    char* error_buffer, std::size_t error_buffer_size);

// Execute an already admitted, zero-argument ordinary entry after the preceding
// root settles. Globals and host services persist; module initializers do not
// replay. Incremental source admission is a separate, still-unimplemented owner.
VjCppProductResultOwner vj_cpp_product_session_submit(VjCppProductSession* session,
    std::uint32_t function_index,
    char* error_buffer, std::size_t error_buffer_size);

// Close before destruction to observe shutdown failures. RAII also retires all
// resources when a caller abandons a session or creation fails.
int vj_cpp_product_session_close(VjCppProductSession* session,
    char* error_buffer, std::size_t error_buffer_size);

VjCppProductResultOwner vj_cpp_product_run(
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> checked_program,
    const char* entry_source_path,
    char* error_buffer,
    std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool standalone_signal_shutdown = false,
    VjCppSqliteProfile sqlite_profile = VjCppSqliteProfile::RollbackFull,
    bool aot_package = false);

VjCppProductResultOwner vj_cpp_product_run_component(
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> checked_program,
    const char* entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool standalone_signal_shutdown = false,
    VjCppSqliteProfile sqlite_profile = VjCppSqliteProfile::RollbackFull,
    bool aot_package = false,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image = {});

// Standalone processes admit void/int completion before user effects. After
// acknowledged shutdown, void maps to zero and int must be in [0, 255].
// Embedding callers keep the general retained-result/session interfaces above.
std::optional<int> vj_cpp_product_run_process(
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> checked_program,
    const char* entry_source_path, char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event = nullptr,
    void* startup_trace_context = nullptr,
    bool standalone_signal_shutdown = false,
    VjCppSqliteProfile sqlite_profile = VjCppSqliteProfile::RollbackFull,
    bool aot_package = false,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image = {},
    bool source_launch = false);

#endif
