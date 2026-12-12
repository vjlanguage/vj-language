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

namespace vj::engine::cpp {
class CheckedSourceProgram;
class CheckedComponentProgram;
class ComponentProductResult;
class ComponentHttpLiveResponseExchange;
class HttpTransportRequestBodyStream;
class ValueConstruction;
class NativeResource;
struct ComponentNativeImage;
struct HttpRequestValueInput;
}

// Read-only results retain their exact checked shape and managed roots.
class VjCppProductResult;
class VjCppProductArgument;
struct VjCppProductResultDeleter {
    void operator()(VjCppProductResult* result) const noexcept;
};
using VjCppProductResultOwner = std::unique_ptr<VjCppProductResult, VjCppProductResultDeleter>;
using VjCppProductExternalLiveWakeup = void (*)(void*) noexcept;
enum VjCppProductTaskState {
    VJ_CPP_PRODUCT_TASK_PENDING = 0,
    VJ_CPP_PRODUCT_TASK_FULFILLED = 1,
    VJ_CPP_PRODUCT_TASK_REJECTED = 2,
    VJ_CPP_PRODUCT_TASK_CANCELLED = 3,
};
enum VjCppProductTaskFailureKind {
    VJ_CPP_PRODUCT_TASK_FAILURE_NONE = 0,
    VJ_CPP_PRODUCT_TASK_FAILURE_EXECUTION = 1,
    VJ_CPP_PRODUCT_TASK_FAILURE_OUT_OF_MEMORY = 2,
};
enum VjCppProductExternalEffectDecision {
    VJ_CPP_PRODUCT_EXTERNAL_EFFECT_DEFAULT = 0,
    VJ_CPP_PRODUCT_EXTERNAL_EFFECT_PARK = 1,
    VJ_CPP_PRODUCT_EXTERNAL_EFFECT_REJECT = 2,
};
struct VjCppProductExternalEffectInfo {
    std::uint64_t ticket;
    std::uint32_t function_index;
    std::uint32_t instruction_index;
    std::uint32_t host_module_index;
    std::uint32_t host_function_ordinal;
    std::uint32_t result_type_word; // Zero when the checked host call returns void.
    std::uint32_t argument_count;
    std::uint64_t live_request_id;
};
using VjCppProductExternalEffectHandler = VjCppProductExternalEffectDecision (*) (
    const VjCppProductExternalEffectInfo* info,
    VjCppProductArgument* const* arguments,
    void* context,
    char* error_buffer,
    std::size_t error_buffer_size);
enum VjCppProductSynchronousExternalEffectDecision {
    VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_DEFAULT = 0,
    VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE = 1,
    VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_STRING = 2,
    VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_THROW_NODE_VALUE = 3,
};
using VjCppProductSynchronousExternalEffectHandler =
    VjCppProductSynchronousExternalEffectDecision (*) (
        const VjCppProductExternalEffectInfo* info,
        VjCppProductArgument* const* arguments,
        std::shared_ptr<vj::engine::cpp::NativeResource>* node_value,
        std::string* string_value,
        void* context,
        char* error_buffer,
        std::size_t error_buffer_size);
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
// Submit a synchronous root while dispatching NodeValue intrinsics inline on the
// owner thread. Promise-returning calls must be rejected by the handler.
VjCppProductResultOwner vj_cpp_product_session_submit_with_synchronous_external_effect(
    VjCppProductSession* session, std::uint32_t function_index,
    std::span<vj::engine::cpp::ValueConstruction* const> arguments,
    VjCppProductSynchronousExternalEffectHandler handler, void* context,
    char* error_buffer, std::size_t error_buffer_size);

class VjCppProductArgument;
struct VjCppProductArgumentDeleter { void operator()(VjCppProductArgument*) const noexcept; };
using VjCppProductArgumentOwner = std::unique_ptr<VjCppProductArgument, VjCppProductArgumentDeleter>;
// Argument owners are confined to the creating session thread. Keep each owner
// alive through submit_values; the span borrows its values for that call.
VjCppProductArgumentOwner vj_cpp_product_argument_create(VjCppProductSession*, std::uint32_t type_word,
    std::span<const std::uint64_t> words, char* error_buffer, std::size_t error_buffer_size);
// Copy a retained value into a rooted argument for a later call in the same
// embedded session. Foreign sessions and owner threads are rejected.
VjCppProductArgumentOwner vj_cpp_product_result_argument_create(VjCppProductSession*,
    const VjCppProductResult*, char* error_buffer, std::size_t error_buffer_size);
vj::engine::cpp::ValueConstruction* vj_cpp_product_argument_value(VjCppProductArgument*) noexcept;
bool vj_cpp_product_argument_string(const VjCppProductArgument*, std::string* output,
    char* error_buffer, std::size_t error_buffer_size);
// Construct an authenticated std.nodeTypes.Value argument in this session.
// The resource remains rooted by the argument and subsequent Task/result roots.
VjCppProductArgumentOwner vj_cpp_product_node_value_argument_create(VjCppProductSession*,
    std::shared_ptr<vj::engine::cpp::NativeResource> resource,
    char* error_buffer, std::size_t error_buffer_size);

// An external Task keeps its checked Task value and resolver rooted in one
// product session. Its owner thread may fulfill or reject it with an exact
// session-owned value, such as a NodeValue from a Promise callback.
class VjCppProductExternalTask;
struct VjCppProductExternalTaskDeleter {
    void operator()(VjCppProductExternalTask*) const noexcept;
};
using VjCppProductExternalTaskOwner =
    std::unique_ptr<VjCppProductExternalTask, VjCppProductExternalTaskDeleter>;
VjCppProductExternalTaskOwner vj_cpp_product_session_create_external_task(
    VjCppProductSession*, std::uint32_t task_type_word,
    char* error_buffer, std::size_t error_buffer_size);
vj::engine::cpp::ValueConstruction* vj_cpp_product_external_task_value(
    VjCppProductExternalTask*) noexcept;
bool vj_cpp_product_external_task_fulfill(VjCppProductExternalTask*,
    vj::engine::cpp::ValueConstruction* value,
    char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_external_task_reject_value(VjCppProductExternalTask*,
    vj::engine::cpp::ValueConstruction* value,
    char* error_buffer, std::size_t error_buffer_size);

// Arguments remain registered with this session throughout the synchronous call.
VjCppProductResultOwner vj_cpp_product_session_submit_values(VjCppProductSession* session,
    std::uint32_t function_index, std::span<vj::engine::cpp::ValueConstruction* const> arguments,
    char* error_buffer, std::size_t error_buffer_size);
// Inspect the checked function target so an embedding host can choose the
// synchronous result path or the scheduler-backed async Task path.
int vj_cpp_product_session_function_is_async(VjCppProductSession* session,
    std::uint32_t function_index, char* error_buffer, std::size_t error_buffer_size);

// Prepare module initializers without executing the application entry. The
// embedded host can then admit async handler roots and pump one bounded turn.
bool vj_cpp_product_session_prepare_embedded(VjCppProductSession* session,
    char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_session_set_external_live_wakeup(VjCppProductSession* session,
    VjCppProductExternalLiveWakeup wakeup, void* context,
    char* error_buffer, std::size_t error_buffer_size);
// Prepare the session's shared HTTP coordinator from a retained function
// result produced by this same session.
bool vj_cpp_product_session_prepare_embedded_http(VjCppProductSession* session,
    const VjCppProductResult* handler, char* error_buffer, std::size_t error_buffer_size);
// Admit a live request into that coordinator. The body stream and response
// exchange stay owned by the embedding host for the request lifetime.
std::optional<std::uint64_t> vj_cpp_product_session_admit_external_live_request(
    VjCppProductSession* session, vj::engine::cpp::HttpRequestValueInput input,
    std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream> body_stream,
    std::shared_ptr<vj::engine::cpp::ComponentHttpLiveResponseExchange> response,
    char* error_buffer, std::size_t error_buffer_size);
// Select another same-session live handler prepared by the package consumer.
std::optional<std::uint64_t> vj_cpp_product_session_admit_external_live_request_with_handler(
    VjCppProductSession* session, vj::engine::cpp::HttpRequestValueInput input,
    std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream> body_stream,
    std::shared_ptr<vj::engine::cpp::ComponentHttpLiveResponseExchange> response,
    const VjCppProductResult* handler,
    char* error_buffer, std::size_t error_buffer_size);
VjCppProductResultOwner vj_cpp_product_session_begin_async_values(VjCppProductSession* session,
    std::uint32_t function_index, std::span<vj::engine::cpp::ValueConstruction* const> arguments,
    char* error_buffer, std::size_t error_buffer_size);
// Returns 0 for an empty/complete turn, 1 when runnable work yielded, 2 when
// no job is runnable because external effects remain pending, and -1 on error.
// `quantum` bounds VM work in this owner-thread call.
int vj_cpp_product_session_pump_async(VjCppProductSession* session, std::uint64_t quantum,
    char* error_buffer, std::size_t error_buffer_size);
// Dispatch checked host effects to an embedding adapter. DEFAULT delegates to
// the normal VJ host implementation, PARK returns 1 with a resumable ticket,
// and REJECT settles the owning Task with the supplied diagnostic. Parked
// argument owners remain valid until that ticket settles or the session closes.
int vj_cpp_product_session_pump_async_with_external_effect(VjCppProductSession* session,
    std::uint64_t quantum, VjCppProductExternalEffectHandler handler, void* context,
    char* error_buffer, std::size_t error_buffer_size);
// Node live-request turns can return a retained callback value alongside a
// Yielded turn when an uncaught listener parks on an external effect; turn 3
// means synchronous listener scopes completed, and turn 4 means previously
// yielded listener scopes have since completed without redelivering the value.
int vj_cpp_product_session_pump_live_requests_with_external_effect(
    VjCppProductSession* session, std::uint64_t quantum,
    VjCppProductExternalEffectHandler handler, void* context,
    VjCppProductResultOwner* callback_failure,
    char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_session_external_effect_info(const VjCppProductSession* session,
    std::uint64_t ticket, VjCppProductExternalEffectInfo* info,
    char* error_buffer, std::size_t error_buffer_size);
const VjCppProductArgument* vj_cpp_product_session_external_effect_argument(
    const VjCppProductSession* session, std::uint64_t ticket, std::uint32_t index,
    char* error_buffer, std::size_t error_buffer_size);
// Resume a parked host call with its checked result value. Pass nullptr only
// when the host operation's admitted result is void.
bool vj_cpp_product_session_resume_external_effect(VjCppProductSession* session,
    std::uint64_t ticket, vj::engine::cpp::ValueConstruction* result,
    char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_session_resume_external_effect_string(VjCppProductSession* session,
    std::uint64_t ticket, const char* value, std::size_t value_size,
    char* error_buffer, std::size_t error_buffer_size);
// Resume a parked host operation by throwing its original NodeValue into the
// suspended VJ activation. The value remains the Task rejection payload.
bool vj_cpp_product_session_reject_external_effect_node_value(VjCppProductSession* session,
    std::uint64_t ticket, vj::engine::cpp::ValueConstruction* thrown_value,
    char* error_buffer, std::size_t error_buffer_size);
std::uint32_t vj_cpp_product_argument_type_word(const VjCppProductArgument*) noexcept;
std::shared_ptr<vj::engine::cpp::NativeResource> vj_cpp_product_argument_node_value_resource(
    const VjCppProductArgument*, char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_result_task_state(const VjCppProductResult* result, int* state,
    char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_result_failed(const VjCppProductResult* result, bool* failed,
    char* error_buffer, std::size_t error_buffer_size);
// On a rejected Task, writes its failure kind and diagnostic. The required
// diagnostic size includes the NUL terminator; a short or absent buffer returns
// false with that size so the caller can retry. Other Task states return false.
bool vj_cpp_product_result_task_rejection(const VjCppProductResult* result, int* failure_kind,
    char* diagnostic_buffer, std::size_t diagnostic_buffer_size, std::size_t* diagnostic_required_size,
    char* error_buffer, std::size_t error_buffer_size);
// Return the original host resource when a rejected Task carries a
// std.nodeTypes.Value as its thrown value. Node hosts can recover the exact
// JavaScript Error object and apply native property and toString behavior.
std::shared_ptr<vj::engine::cpp::NativeResource>
vj_cpp_product_result_task_rejection_node_value_resource(const VjCppProductResult* result,
    char* error_buffer, std::size_t error_buffer_size);
VjCppProductResultOwner vj_cpp_product_result_settled_task_result(const VjCppProductResult* result,
    char* error_buffer, std::size_t error_buffer_size);
VjCppProductResultOwner vj_cpp_product_result_record_field(const VjCppProductResult* result,
    const char* field_name, std::size_t field_name_size,
    char* error_buffer, std::size_t error_buffer_size);
VjCppProductResultOwner vj_cpp_product_result_array_item(const VjCppProductResult* result,
    std::size_t index, char* error_buffer, std::size_t error_buffer_size);
std::shared_ptr<vj::engine::cpp::NativeResource> vj_cpp_product_result_node_value_resource(
    const VjCppProductResult* result, char* error_buffer, std::size_t error_buffer_size);
std::shared_ptr<vj::engine::cpp::NativeResource>
vj_cpp_product_result_failure_node_value_resource(const VjCppProductResult* result,
    char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_result_failure_type_name(const VjCppProductResult* result,
    std::string* output, char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_result_failure_type_defining_module(const VjCppProductResult* result,
    std::string* output, char* error_buffer, std::size_t error_buffer_size);
bool vj_cpp_product_result_failure_string_field(const VjCppProductResult* result,
    const char* field_name, std::size_t field_name_size, std::string* output,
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
