// This suite deliberately exercises the native ABI's opaque integer/pointer
// packing paths; those casts are the behavior under test, not production data
// conversion.
// NOLINTBEGIN(performance-no-int-to-ptr)
// This generated-sized ABI regression suite intentionally keeps each lifecycle
// matrix and callback fixture together, including C callback parameters and
// setjmp-based failure containment.
// NOLINTBEGIN(readability-function-size)
// NOLINTBEGIN(readability-named-parameter)
// NOLINTBEGIN(cert-err52-cpp)
// NOLINTBEGIN(bugprone-narrowing-conversions)

#include "../test.h"

#include "runtime/vj_native_runtime.hpp"

#include "vj/async.hpp"
#include "vj/exceptions.hpp"
#include "vj/runtime/vj_native_dispatch_impl.hpp"
#include "vj/runtime/vj_native_dispatch_runtime_impl.hpp"
#include "vj/runtime/vj_native_net_impl.hpp"
#include "vj/runtime/vj_native_json_impl.hpp"
#include "vj/runtime/vj_native_runtime_object_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/native_resource_token.hpp"
#include "vj/runtime_feedback.hpp"
#include "vj/runtime/types_impl.hpp"
#include "vj/exceptions.hpp"
#include "vj/json.hpp"
#include "vj/runtime/vj_http_execution_frame.hpp"
#include "vj/types.hpp"
#include "vj/value.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <setjmp.h>
#include <thread>
#include <string>
#include <cstdint>
#include <cstddef>
#include <stdint.h>
#include <cmath>
#include <limits>

class NativeHttpDirectCapabilityScopeGuard {
public:
    NativeHttpDirectCapabilityScopeGuard(vj::runtime::VjHttpRequestFrame* frame,
                                         vj::runtime::VjHttpResponseSink* sink) {
        vj_net_http_direct_capability_scope_enter(frame, sink);
    }

    NativeHttpDirectCapabilityScopeGuard(const NativeHttpDirectCapabilityScopeGuard&) = delete;
    NativeHttpDirectCapabilityScopeGuard& operator=(
        const NativeHttpDirectCapabilityScopeGuard&) = delete;

    ~NativeHttpDirectCapabilityScopeGuard() {
        vj_net_http_direct_capability_scope_leave();
    }
};


static int64_t native_closure_lifecycle_stub(void) {
    return 0;
}

static void hidden_dispatch_frame(void*, void*) {}

static void test_native_http_sidecar_generation_tracks_late_registration(void) {
    void* const ordinary_handler = reinterpret_cast<void*>(&native_closure_lifecycle_stub);
    void* const frame_handler = reinterpret_cast<void*>(&hidden_dispatch_frame);
    uint64_t const before_middleware =
        vj::runtime::native_net_http_auto_handler_generation_impl();
    uint64_t const current_type_metadata = vj::runtime::type_metadata_generation_impl();
    TEST_ASSERT(!vj::runtime::native_net_http_route_plan_generation_stale_impl(
                    false, before_middleware, current_type_metadata),
                "unbuilt route plans must not request refreshes");
    TEST_ASSERT(!vj::runtime::native_net_http_route_plan_generation_stale_impl(
                    true, before_middleware, current_type_metadata),
                "a current disabled route plan must not request refreshes");
    vj::runtime::native_net_register_http_middleware_handler_impl(
        ordinary_handler, frame_handler,
        static_cast<int64_t>(vj::runtime::VjHttpMiddlewareDecision::continue_request),
        500, nullptr, 0);
    uint64_t const after_middleware =
        vj::runtime::native_net_http_auto_handler_generation_impl();
    TEST_ASSERT(after_middleware > before_middleware,
                "middleware sidecar registration must invalidate route plans");
    TEST_ASSERT(vj::runtime::native_net_http_route_plan_generation_stale_impl(
                    true, before_middleware, vj::runtime::type_metadata_generation_impl()),
                "a built plan with no exact routes must refresh after sidecar registration");

    vj::runtime::native_net_register_http_error_handler_impl(ordinary_handler, frame_handler);
    uint64_t const after_error_handler =
        vj::runtime::native_net_http_auto_handler_generation_impl();
    TEST_ASSERT(after_error_handler > after_middleware,
                "error sidecar registration must invalidate route plans");
}

static void test_native_runtime_feedback_accepts_dynamic_object_shape(void) {
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "feedback shape fixture request scope begins");
    int64_t const handle = vj::runtime::native_rt_object_new_impl(2);
    TEST_ASSERT(handle != 0, "feedback shape fixture allocates a dynamic object");

    VjValue receiver = {
        .bits = QNAN | (static_cast<uint64_t>(VJ_TAG_INT) << TAG_SHIFT) |
                (static_cast<uint64_t>(handle) & PAYLOAD_MASK),
    };
    VjRuntimeShapeObservation const shape =
        vj_runtime_feedback_observe_object_shape(receiver);
    TEST_ASSERT(shape.valid, "native dynamic object shape is visible to feedback");
    TEST_ASSERT(shape.shape_id == 1U, "native dynamic shape uses the shape version");
    TEST_ASSERT(shape.type_id == 0U, "untyped dynamic object keeps type id zero");
    TEST_ASSERT(shape.field_count == 2U, "feedback retains native field count");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                "feedback shape fixture request scope ends");
}

static void test_native_http_frame_header_trimmed_text(void) {
    struct HeaderName {
        int64_t length;
        char chars[16];
    };

    vj::runtime::VjHttpRequestFrame frame{};
    const vj::runtime::VjHttpBorrowedHeader headers[] = {
        {{"Origin", 6}, {" \t", 2}},
        {{"X-Trace", 7}, {"  trace-42  ", 12}},
    };
    frame.headers = headers;
    frame.header_count = 2;
    const HeaderName origin{6, "Origin"};
    const HeaderName trace{7, "X-TRACE"};
    const HeaderName missing{7, "Missing"};

    TEST_ASSERT(!vj::runtime::native_net_http_frame_header_has_trimmed_text_impl(
                    &frame, reinterpret_cast<const VjNativeString*>(&origin)),
                "trimmed header predicate rejects whitespace-only values");
    TEST_ASSERT(vj::runtime::native_net_http_frame_header_has_trimmed_text_impl(
                    &frame, reinterpret_cast<const VjNativeString*>(&trace)),
                "trimmed header predicate accepts non-empty values case-insensitively");
    TEST_ASSERT(!vj::runtime::native_net_http_frame_header_has_trimmed_text_impl(
                    &frame, reinterpret_cast<const VjNativeString*>(&missing)),
                "trimmed header predicate rejects missing values without allocation");
}

static void test_native_http_frame_request_id_borrowed_lookup(void) {
    vj::runtime::VjHttpRequestFrame frame{};
    frame.connection_id = 42;
    frame.server_id = 7;

    const vj::runtime::VjHttpBorrowedHeader headers[] = {
        {{"X-Request-ID", 12}, {{}, 0}},
        {{"X-Correlation-ID", 16}, {"corr-42", 7}},
    };
    frame.headers = headers;
    frame.header_count = 2;
    int64_t const handle = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&frame) |
                                                 vj::runtime::VJ_HTTP_DIRECT_REQUEST_TAG);
    NativeHttpDirectCapabilityScopeGuard scope(&frame, nullptr);

    VjNativeString* value = vj::runtime::native_rt_http_request_frame_get_request_id_impl(
        handle, 0);
    TEST_ASSERT(value != nullptr && value->length == 7 &&
                    std::string(value->chars, static_cast<size_t>(value->length)) == "corr-42",
                "request ID should skip an empty proxy header without materializing it");
    free(value);

    const vj::runtime::VjHttpBorrowedHeader request_header[] = {
        {{"x-request-id", 12}, {"request-42", 10}},
        {{"x-correlation-id", 16}, {"corr-42", 7}},
    };
    frame.headers = request_header;
    value = vj::runtime::native_rt_http_request_frame_get_request_id_impl(handle, 0);
    TEST_ASSERT(value != nullptr && value->length == 10 &&
                    std::string(value->chars, static_cast<size_t>(value->length)) == "request-42",
                "request ID should prefer a non-empty request header");
    free(value);

    frame.headers = nullptr;
    frame.header_count = 0;
    value = vj::runtime::native_rt_http_request_frame_get_request_id_impl(handle, 0);
    TEST_ASSERT(value != nullptr && value->length == 8 &&
                    std::string(value->chars, static_cast<size_t>(value->length)) == "req-42-7",
                "request ID should preserve the transport fallback");
    free(value);
}

static void test_native_dispatch_exact_table_lifetime(void) {
    auto* target = reinterpret_cast<void*>(&hidden_dispatch_frame);
    auto bits = static_cast<int64_t>(reinterpret_cast<uintptr_t>(target));
    constexpr uint64_t valid = UINT64_C(0x5000000000003602);
    const VjNativeDispatchRecord record[] = {{target, valid}};
    VjNativeDispatchTable table{record, 1, nullptr};
    TEST_ASSERT(!vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                "unregistered hidden callable is rejected and caches the miss");
    vj_native_dispatch_register_table_v2(&table);
    TEST_ASSERT(vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                "exact signature registration invalidates the previous miss");
    uint64_t const generation = vj::runtime::native_dispatch_table_generation_impl();
    vj_native_dispatch_register_table_v2(&table);
    TEST_ASSERT(vj::runtime::native_dispatch_table_generation_impl() == generation,
                "duplicate registration is idempotent");
    uint64_t signature = 0;
    TEST_ASSERT(vj::runtime::native_dispatch_lookup_target_signature_impl(target, &signature) &&
                signature == valid, "metadata is keyed by exact target");
    vj_native_dispatch_unregister_table_v2(&table);
    TEST_ASSERT(!vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                "unload invalidates a positive eligibility cache");
    TEST_ASSERT(table.next == nullptr, "unloaded module link is detached");
}

static void test_native_dispatch_contract_identity_and_lifetime(void) {
    using vj::runtime::NativeCallContractLookup;
    struct TableGuard {
        VjNativeDispatchTable* table;
        ~TableGuard() { vj_native_dispatch_unregister_table_v2(table); }
    };
    auto* target = reinterpret_cast<void*>(&hidden_dispatch_frame);
    // Opaque transport bytes isolate registry ownership, not graph validation.
    const uint8_t graph[] = {1, 2, 3};
    const VjNativeCallParameter parameters[] = {{2, VJ_TYPE_STRING}};
    const VjNativeCallContract contract{17, graph, sizeof(graph), parameters, 1};
    const VjNativeDispatchRecord records[] = {{target, 1, &contract}};
    VjNativeDispatchTable table{records, 1, nullptr};
    const VjNativeCallContract* found = nullptr;
    TEST_ASSERT(vj::runtime::native_dispatch_lookup_target_contract_impl(target, &found) ==
                    NativeCallContractLookup::Missing, "unregistered contract is absent");
    vj_native_dispatch_register_table_v2(&table);
    TableGuard table_guard{&table};
    TEST_ASSERT(vj::runtime::native_dispatch_lookup_target_contract_impl(target, &found) ==
                    NativeCallContractLookup::Available && found == &contract,
                "contract belongs to the exact relocated callable");
    TEST_ASSERT(found->parameters[0].kind == VJ_TYPE_STRING && found->owner_identity == 17,
                "parameter and graph owner survive registration");
    const VjNativeCallParameter wrong_parameters[] = {{2, VJ_TYPE_INT}};
    const VjNativeCallContract wrong{17, graph, sizeof(graph), wrong_parameters, 1};
    const VjNativeDispatchRecord conflicting[] = {{target, 1, &wrong}};
    VjNativeDispatchTable other{conflicting, 1, nullptr};
    vj_native_dispatch_register_table_v2(&other);
    TableGuard other_guard{&other};
    TEST_ASSERT(vj::runtime::native_dispatch_lookup_target_contract_impl(target, &found) ==
                    NativeCallContractLookup::Conflict && found == nullptr,
                "same graph owner cannot hide conflicting parameter constraints");
    vj_native_dispatch_unregister_table_v2(&other);
    TEST_ASSERT(vj::runtime::native_dispatch_lookup_target_contract_impl(target, &found) ==
                    NativeCallContractLookup::Available && found == &contract,
                "removing conflict restores the still-loaded contract");
    vj_native_dispatch_unregister_table_v2(&table);
    TEST_ASSERT(vj::runtime::native_dispatch_lookup_target_contract_impl(target, &found) ==
                    NativeCallContractLookup::Missing && found == nullptr,
                "unload leaves no dangling contract result");
}

static void test_native_dispatch_exact_table_rejects_conflict(void) {
    auto* target = reinterpret_cast<void*>(&hidden_dispatch_frame);
    auto bits = static_cast<int64_t>(reinterpret_cast<uintptr_t>(target));
    const VjNativeDispatchRecord good[] = {{target, UINT64_C(0x5000000000003602)}};
    // Wrong arity must not be accepted merely because the address is executable.
    const VjNativeDispatchRecord bad[] = {{target, UINT64_C(0x5000000000003601)}};
    VjNativeDispatchTable first{good, 1, nullptr};
    VjNativeDispatchTable second{bad, 1, nullptr};
    vj_native_dispatch_register_table_v2(&second);
    TEST_ASSERT(!vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                "wrong signature remains ineligible");
    vj_native_dispatch_register_table_v2(&first);
    TEST_ASSERT(!vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                "conflicting exact signatures fail closed");
    vj_native_dispatch_unregister_table_v2(&second);
    TEST_ASSERT(vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                "removing conflict invalidates rejection");
    vj_native_dispatch_unregister_table_v2(&first);
    const uint64_t invalid_signatures[] = {
        UINT64_C(0x5000000000003202), // non-pointer first parameter
        UINT64_C(0x1000000000003602), // non-void return
        UINT64_C(0xd000000000003602), // variadic
    };
    for (uint64_t signature : invalid_signatures) {
        const VjNativeDispatchRecord invalid[] = {{target, signature}};
        VjNativeDispatchTable rejected{invalid, 1, nullptr};
        vj_native_dispatch_register_table_v2(&rejected);
        TEST_ASSERT(!vj::runtime::native_http_frame_handler_abi_v2_is_eligible(bits),
                    "parameter, return, and variadic mismatches remain rejected");
        vj_native_dispatch_unregister_table_v2(&rejected);
    }
}

static void test_native_dispatch_exact_table_concurrent_lookup(void) {
    auto* target = reinterpret_cast<void*>(&hidden_dispatch_frame);
    const VjNativeDispatchRecord record[] = {{target, UINT64_C(0x5000000000003602)}};
    VjNativeDispatchTable table{record, 1, nullptr};
    bool valid = true;
    std::thread reader([&] {
        for (int index = 0; index < 10000; ++index) {
            uint64_t signature = 0;
            if (vj::runtime::native_dispatch_lookup_target_signature_impl(target, &signature) &&
                signature != record[0].signature) valid = false;
        }
    });
    for (int index = 0; index < 1000; ++index) {
        vj_native_dispatch_register_table_v2(&table);
        vj_native_dispatch_unregister_table_v2(&table);
    }
    reader.join();
    TEST_ASSERT(valid, "concurrent registration never publishes partial metadata");
    uint64_t signature = 0;
    TEST_ASSERT(!vj::runtime::native_dispatch_lookup_target_signature_impl(target, &signature),
                "all module links are removed after concurrent lookup");
}

static double hidden_closure_mixed(double captured, int64_t integer, double value) {
    return captured + static_cast<double>(integer) + value;
}

static int native_contract_entries = 0;
static int64_t native_contract_string_target(const VjNativeString*) {
    ++native_contract_entries;
    return 42;
}

static void test_native_dynamic_contract_rejection_and_recovery(void) {
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "contract fixture owns its boxed values");
    auto* target = reinterpret_cast<void*>(&native_contract_string_target);
    const uint8_t graph[] = {1, 2, 3}; // Registry transport, not schema validation.
    const VjNativeCallParameter parameter{2, VJ_TYPE_STRING};
    const VjNativeCallContract contract{17, graph, sizeof(graph), &parameter, 1};
    constexpr uint64_t signature = (UINT64_C(1) << 60) | (UINT64_C(3) << 8) | 1;
    const VjNativeDispatchRecord records[] = {{target, signature, &contract}};
    VjNativeDispatchTable table{records, 1, nullptr};
    vj_native_dispatch_register_table_v2(&table);
    void* closure = vj_closure_pack_typed(target, 0, nullptr, 0, signature);
    VjNativeString* text = vj_string_from_bytes("valid", 5);
    const int64_t valid = vj_box_string_value(text);
    free(text);
    const int64_t invalid = vj::runtime::native_box_int_value_impl(7);
    bool all_rejected = true;
    bool all_recovered = true;
    for (int path = 0; path < 4; ++path) {
        native_contract_entries = 0;
        jmp_buf jump;
        vj_native_try_push(&jump);
        if (setjmp(jump) == 0) {
            if (path == 0) {
                (void)vj_call_value(static_cast<int64_t>(reinterpret_cast<uintptr_t>(closure)), 1, invalid);
            } else if (path == 1) {
                (void)vj_closure_call_values_typed(closure, 1, &invalid, signature);
            } else if (path == 2) {
                (void)vj_closure_call_values(closure, 1, &invalid);
            } else {
                (void)vj_closure_call(closure, 1, invalid, 0, 0, 0, 0, 0);
            }
            all_rejected = false;
        } else {
            const int64_t error = vj_native_exception_value();
            all_rejected = all_rejected && vj_array_len(error) == 4 &&
                vj_unbox_int_value(vj_array_get_at(error, 0)) == VJ_EXCEPTION_TYPE_ERROR;
        }
        vj_native_try_pop();
        vj_native_clear_exception();
        all_rejected = all_rejected && native_contract_entries == 0;
        const int64_t result = path == 0
            ? vj_unbox_int_value(vj_call_value(
                static_cast<int64_t>(reinterpret_cast<uintptr_t>(closure)), 1, valid))
            : path == 1 ? vj_closure_call_values_typed(closure, 1, &valid, signature)
            : path == 2 ? vj_closure_call_values(closure, 1, &valid)
            : vj_closure_call(closure, 1, valid, 0, 0, 0, 0, 0);
        all_recovered = all_recovered && result == 42 && native_contract_entries == 1;
    }
    vj_closure_release(closure);
    vj_native_dispatch_unregister_table_v2(&table);
    const bool scope_ended = vj::runtime::native_request_scope_end_impl();
    vj_native_runtime_cleanup();
    TEST_ASSERT(scope_ended, "contract fixture releases its value ownership scope");
    TEST_ASSERT(all_rejected, "all four dynamic entries reject before effects with a typed four-slot exception");
    TEST_ASSERT(all_recovered, "all four dynamic entries recover after clearing the exception");
}

static int64_t hidden_closure_tagged(int64_t captured) { return captured; }

static void native_contract_sink2(const VjNativeString*, const VjNativeString*) {
    ++native_contract_entries;
}
static void native_contract_sink3(const VjNativeString*, const VjNativeString*, const VjNativeString*) {
    ++native_contract_entries;
}
static void native_contract_sink4(const VjNativeString*, const VjNativeString*,
                                  const VjNativeString*, const VjNativeString*) {
    ++native_contract_entries;
}

static void test_native_status_dispatch_scalar_contract(void) {
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "status fixture owns its boxed values");
    const uint8_t graph[] = {1, 2, 3};
    const VjNativeCallParameter parameters[] = {
        {2, VJ_TYPE_STRING}, {2, VJ_TYPE_STRING}, {2, VJ_TYPE_STRING}, {2, VJ_TYPE_STRING}};
    void* targets[] = {reinterpret_cast<void*>(&native_contract_sink2),
                       reinterpret_cast<void*>(&native_contract_sink3),
                       reinterpret_cast<void*>(&native_contract_sink4)};
    VjNativeCallContract contracts[3] = {};
    VjNativeDispatchRecord records[3] = {};
    for (size_t i = 0; i < 3; ++i) {
        uint64_t signature = (UINT64_C(5) << 60) | (i + 2);
        for (size_t p = 0; p < i + 2; ++p) signature |= UINT64_C(3) << (8 + p * 3);
        contracts[i] = {17, graph, sizeof(graph), parameters, i + 2};
        records[i] = {targets[i], signature, &contracts[i]};
    }
    VjNativeDispatchTable table{records, 3, nullptr};
    vj_native_dispatch_register_table_v2(&table);
    auto* text = vj_string_from_bytes("valid", 5);
    const int64_t valid = vj_box_string_value(text);
    free(text);
    const int64_t invalid = vj::runtime::native_box_int_value_impl(7);
    void* captured = vj_closure_pack_typed(targets[0], 1, &valid, 0, records[0].signature);
    bool rejected = true;
    bool recovered = true;
    for (int path = 0; path < 5; ++path) {
        const int index = path >= 3 ? 0 : path;
        const int64_t target = static_cast<int64_t>(reinterpret_cast<uintptr_t>(targets[index]));
        auto invoke = [&](int64_t argument) {
            switch (path) {
                case 0: return vj::runtime::native_call_fn2_impl(target, valid, argument);
                case 1: return vj_call_fn3(target, valid, valid, argument);
                case 2: return vj_call_fn4(target, valid, valid, valid, argument);
                case 3: return vj_call_fn(target, 2, valid, argument);
                default: return vj_call_fn(
                    static_cast<int64_t>(reinterpret_cast<uintptr_t>(captured)), 1, argument);
            }
        };
        // A successful call populates each fixed-arity hot signature cache.
        native_contract_entries = 0;
        recovered = invoke(valid) && native_contract_entries == 1 && recovered;
        const bool accepted = invoke(invalid);
        rejected = !accepted && vj_dispatch_error_has() &&
                   vj_dispatch_error_code() == VJ_EXCEPTION_TYPE_ERROR &&
                   native_contract_entries == 1 && rejected;
        recovered = invoke(valid) && !vj_dispatch_error_has() &&
                    native_contract_entries == 2 && recovered;
    }
    vj_closure_release(captured);
    vj_native_dispatch_unregister_table_v2(&table);
    vj_dispatch_error_clear();
    const bool scope_ended = vj::runtime::native_request_scope_end_impl();
    vj_native_runtime_cleanup();
    TEST_ASSERT(scope_ended, "status fixture releases its value ownership scope");
    TEST_ASSERT(rejected, "status dispatch rejects scalar mismatches before body entry on warm caches");
    TEST_ASSERT(recovered, "status dispatch clears its failure and resumes valid calls");
}
static double hidden_closure_no_capture(double value) { return value * 2.0; }
static int64_t hidden_closure_variadic(int64_t values) { return vj_array_len(values); }

static bool reject_native_json_response_body(void*, std::string&&) {
    return false;
}

static void test_native_closure_explicit_tagged_capture(void) {
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "tagged signature scope begins");
    VjNativeString* source = vj_string_from_bytes("tagged", 6);
    int64_t const captured = vj_box_string_value(source);
    free(source);
    constexpr uint64_t signature = (UINT64_C(7) << 60) | 1 | (UINT64_C(7) << 8);
    void* env = vj_closure_pack_typed(reinterpret_cast<void*>(&hidden_closure_tagged),
                                     1, &captured, 0, signature);
    TEST_ASSERT(env != nullptr, "tagged capture has an explicit signature");
    int64_t const result = vj_closure_call_values(env, 0, nullptr);
    vj_closure_release(env);
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(), "tagged signature scope ends");
    TEST_ASSERT(result == captured, "any capture retains its string tag rather than becoming a raw pointer");
}

static void test_native_closure_explicit_zero_and_variadic(void) {
    constexpr uint64_t scalar_signature = (UINT64_C(2) << 60) | 1 | (UINT64_C(2) << 8);
    void* scalar = vj_closure_pack_typed(reinterpret_cast<void*>(&hidden_closure_no_capture),
                                        0, nullptr, 0, scalar_signature);
    TEST_ASSERT(scalar != nullptr, "zero-capture float closure is created");
    int64_t const arg = static_cast<int64_t>(vj_value_double(2.25).bits);
    int64_t const scalar_result = vj_closure_call_values(scalar, 1, &arg);
    vj_closure_release(scalar);
    TEST_ASSERT(vj_unbox_float_value(scalar_result) == 4.5, "zero-capture float ABI is preserved");
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "variadic scope begins");
    int64_t array = vj_array_new();
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(1));
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(2));
    constexpr uint64_t variadic_signature = (UINT64_C(1) << 63) | (UINT64_C(1) << 60) |
        1 | (UINT64_C(4) << 8);
    void* variadic = vj_closure_pack_typed(reinterpret_cast<void*>(&hidden_closure_variadic),
                                          0, nullptr, 0, variadic_signature);
    TEST_ASSERT(variadic != nullptr, "variadic descriptor is created");
    int64_t const result = vj_closure_call_values(variadic, 1, &array);
    vj_closure_release(variadic);
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(), "variadic scope ends");
    TEST_ASSERT(result == 2, "variadic packed array preserves the raw integer return ABI");
    TEST_ASSERT(vj_closure_pack_typed(reinterpret_cast<void*>(&hidden_closure_tagged),
                                      1, &arg, 0, 0) == nullptr,
                "descriptor cannot omit hidden capture parameters");
}

static void test_native_closure_explicit_signature(void) {
    size_t const before = vj_closure_runtime_live_envs();
    int64_t const capture = static_cast<int64_t>(vj_value_double(1.5).bits);
    int64_t const args[] = {vj::runtime::native_box_int_value_impl(3),
                            static_cast<int64_t>(vj_value_double(2.25).bits)};
    constexpr uint64_t signature = (UINT64_C(2) << 60) | 3 |
        (UINT64_C(2) << 8) | (UINT64_C(1) << 11) | (UINT64_C(2) << 14);
    void* env = vj_closure_pack_typed(reinterpret_cast<void*>(&hidden_closure_mixed),
                                     1, &capture, 0, signature);
    TEST_ASSERT(env != nullptr, "hidden mixed-ABI closure is created");
    int64_t const result = vj_closure_call_values(env, 2, args);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == before, "signature follows closure lifetime");
    TEST_ASSERT(vj_unbox_float_value(result) == 6.75,
                "hidden closure preserves captured float and mixed user arguments");
}

static int64_t native_closure_wide_mixed(const void* first, const void* second,
                                         const void* third, uint64_t integer, double number,
                                         const VjNativeString* first_text,
                                         const VjNativeString* second_text,
                                         const VjNativeString* third_text, uint64_t any) {
    bool const valid = first != nullptr && second != nullptr && third != nullptr &&
        integer == 7 && number == 2.5 && any != 0 && first_text && second_text && third_text &&
        first_text->length == 5 && second_text->length == 6 && third_text->length == 5 &&
        std::memcmp(first_text->chars, "first", 5) == 0 &&
        std::memcmp(second_text->chars, "second", 6) == 0 &&
        std::memcmp(third_text->chars, "third", 5) == 0;
    return valid ? 1 : 0;
}

static void test_native_closure_explicit_wide_mixed_signature(void) {
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "wide mixed signature scope begins");
    int64_t const captures[] = {vj_rt_object_new(0), vj_rt_object_new(0), vj_rt_object_new(0)};
    TEST_ASSERT(captures[0] != 0 && captures[1] != 0 && captures[2] != 0,
                "wide mixed signature aggregate captures allocate");

    auto boxed_string = [](const char* text) {
        VjNativeString* source = vj_string_from_bytes(text, static_cast<int64_t>(std::strlen(text)));
        int64_t const boxed = vj_box_string_value(source);
        free(source);
        return boxed;
    };
    int64_t const args[] = {vj::runtime::native_box_int_value_impl(7),
                            static_cast<int64_t>(vj_value_double(2.5).bits),
                            boxed_string("first"), boxed_string("second"),
                            boxed_string("third"), vj::runtime::native_box_int_value_impl(11)};
    constexpr uint64_t signature = (UINT64_C(1) << 60) | 9 |
        (UINT64_C(4) << 8) | (UINT64_C(4) << 11) | (UINT64_C(4) << 14) |
        (UINT64_C(1) << 17) | (UINT64_C(2) << 20) | (UINT64_C(3) << 23) |
        (UINT64_C(3) << 26) | (UINT64_C(3) << 29) | (UINT64_C(7) << 32);
    void* env = vj_closure_pack_typed(reinterpret_cast<void*>(&native_closure_wide_mixed),
                                       3, captures, 0, signature);
    TEST_ASSERT(env != nullptr, "wide mixed ABI closure is created");
    int64_t const result = vj_closure_call_values(env, 6, args);
    vj_closure_release(env);
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(), "wide mixed signature scope ends");
    TEST_ASSERT(result == 1,
                "wide mixed ABI closure preserves independent GPR and floating-point registers");
}

static int64_t g_native_task_stub_calls = 0;
static int64_t g_native_task_aggregate_result = 0;

static int64_t native_task_stub(void) {
    ++g_native_task_stub_calls;
    return 42;
}

static int64_t native_task_aggregate_stub(void) {
    return g_native_task_aggregate_result;
}

static int64_t native_task_throw_stub(void) {
    vj_native_throw_typed(17, VJ_NATIVE_THROW_HINT_INT);
    return 0;
}

static int64_t g_native_returned_aggregate_value = 0;

static int64_t native_closure_returned_aggregate_stub(void) {
    return g_native_returned_aggregate_value;
}

static void test_native_runtime_async_then_source_typed_error_ownership(void);
static void test_native_runtime_async_catch_consumed_typed_error_ownership(void);
static void test_native_runtime_async_then_cross_thread_aggregate_ownership(void);
static void test_native_runtime_async_race_cross_thread_aggregate_ownership(void);
static void test_native_runtime_async_derived_future_inherits_source_ownership(void);
static void test_native_runtime_async_then_external_cancel_nested_aggregate_ownership(void);
static void test_native_runtime_async_then_external_cancel_mapped_aggregate_ownership(void);
static void test_native_runtime_async_catch_external_cancel_nested_error_ownership(void);
static void test_native_runtime_async_catch_external_cancel_late_recovery_aggregate_ownership(void);
static void test_native_runtime_async_catch_recovery_future_all_aggregate_ownership(void);
static void test_native_runtime_async_catch_external_cancel_recovery_aggregate_ownership(void);
static void test_native_runtime_async_race_external_cancel_late_winner_ownership(void);
static void test_native_runtime_async_race_external_cancel_late_error_ownership(void);
static void test_native_runtime_async_race_external_cancel_late_catch_error_ownership(void);
static void test_native_runtime_async_race_external_cancel_multi_aggregate_sources_ownership(void);
static void test_native_runtime_async_race_future_all_aggregate_ownership(void);
static void test_native_runtime_async_future_all_race_aggregate_ownership(void);
static void test_native_runtime_async_nested_future_all_packed_ownership(void);
static void test_native_runtime_async_future_all_then_packed_ownership(void);
static void test_native_runtime_async_future_all_catch_packed_ownership(void);
static void test_native_runtime_async_future_then_all_packed_ownership(void);
static void test_native_runtime_async_future_then_race_packed_ownership(void);
static void test_native_runtime_async_future_catch_race_packed_ownership(void);
static void test_native_runtime_async_future_all_cancelled_nested_packed_ownership(void);
static void test_native_runtime_async_race_cancelled_nested_packed_ownership(void);
static void test_native_runtime_async_then_cancelled_nested_packed_ownership(void);
static void test_native_runtime_async_catch_cancelled_nested_packed_ownership(void);
static void test_native_runtime_async_catch_cancelled_source_packed_ownership(void);
static void test_native_runtime_async_race_cancelled_late_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_late_nested_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_catch_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_then_packed_ownership(void);
static void test_native_runtime_async_race_external_cancel_then_packed_ownership(void);
static void test_native_runtime_async_race_external_cancel_catch_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_race_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_race_catch_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_race_then_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_then_race_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_race_catch_error_packed_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_late_then_error_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_late_catch_error_ownership(void);
static void test_native_runtime_async_race_inherits_winner_ownership(void);
static void test_native_runtime_async_race_cancelled_winner_ownership(void);
static void test_native_runtime_async_future_all_inherits_element_ownership(void);
static void test_native_runtime_async_future_all_nested_aggregate_ownership(void);
static void test_native_runtime_async_future_all_cancelled_partial_ownership(void);
static void test_native_runtime_async_future_all_cancelled_multi_partial_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_partial_ownership(void);
static void test_native_runtime_async_future_all_nested_typed_error_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_late_typed_error_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_multi_partial_late_typed_error_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_multi_partial_late_resolution_ownership(void);
static void test_native_runtime_async_future_all_external_cancel_multi_partial_source_cancel_ownership(void);
static void test_native_runtime_async_cross_combinator_shared_mixed_payload_settlement_ordering(void);
static void test_native_runtime_async_task_argument_derived_cancellation_ownership(void);
static void test_native_runtime_interface_aggregate_automatic_reclamation(void);
static void test_native_runtime_native_exception_aggregate_ownership(void);
static void test_native_runtime_returned_aggregate_ownership(void);
static void test_native_runtime_stored_aggregate_ownership(void);
static void test_native_runtime_nested_stored_aggregate_alias_ownership(void);
static void test_native_runtime_late_nested_stored_aggregate_ownership(void);
static void test_native_runtime_clone_merge_stored_aggregate_ownership(void);
static void test_native_runtime_parse_stored_aggregate_ownership(void);
static void test_native_runtime_async_nested_task_argument_ownership(void);
static void test_native_runtime_async_nested_task_argument_drain_ownership(void);
static void test_native_runtime_async_nested_task_argument_cancel_ownership(void);
static void test_native_runtime_async_throw_nested_typed_error_ownership(void);
static void test_native_runtime_async_cancelled_throw_nested_error_ownership(void);
static void test_native_runtime_array_iterator_collection_ownership(void);
static void test_native_task_owner_spawn_and_pump(void);
static void test_native_task_timeout_then_owner_completion(void);
static void test_native_task_shutdown_releases_abandoned_pending_task(void);
static void test_native_socket_shutdown_releases_abandoned_listener(void);
static void test_native_fs_shutdown_releases_abandoned_file(void);
static void test_native_process_shutdown_releases_abandoned_channel(void);
static void test_native_db_shutdown_releases_abandoned_connection(void);
static void test_native_resource_token_domain_and_kind_contract(void);
static void test_native_db_string_view_preserves_bytes(void);
static void test_native_db_string_single_query(void);
static void test_native_db_i64_single_query(void);
static void test_native_db_i64_pair_query(void);
static void test_native_db_typed_row_survives_result_release(void);
static void test_native_db_typed_row_compact_storage(void);
static void test_native_db_typed_row_stream(void);
static void test_native_db_typed_row_compact_sidecar_reuse(void);
static void test_native_runtime_json_static_int_string_slot(void);
static void test_native_runtime_json_direct_response_array(void);
static void test_native_runtime_json_nested_response_object(void);
static void test_native_runtime_json_nested_response_object_rejects_invalid_descriptor(void);
static void test_native_runtime_json_conditional_response_fields(void);
static void test_native_runtime_response_frame_identity_slots(void);
static void test_native_runtime_response_frame_reply_capability(void);

static void test_native_task_handle_abi_contract(void) {
    TEST_ASSERT(sizeof(VjNativeTaskHandle) == sizeof(uint64_t),
                "native task handles must remain one machine word");
    TEST_ASSERT(VJ_NATIVE_TASK_HANDLE_INVALID == 0,
                "zero must remain the invalid native task handle");
    TEST_ASSERT(VJ_NATIVE_TASK_PENDING == 0 && VJ_NATIVE_TASK_RUNNING == 1 &&
                    VJ_NATIVE_TASK_READY == 2 && VJ_NATIVE_TASK_REJECTED == 3 &&
                    VJ_NATIVE_TASK_CANCELLED == 4 && VJ_NATIVE_TASK_TIMEOUT == 5,
                "native task states must have stable ABI values");
    TEST_ASSERT(offsetof(VjNativeTaskSubmission, callable) == 0,
                "native task submission callable must be the first ABI field");
    TEST_ASSERT(offsetof(VjNativeTaskSubmission, arg_count) >
                    offsetof(VjNativeTaskSubmission, callable),
                "native task submission must carry the argument count after callable");
    TEST_ASSERT(offsetof(VjNativeTaskSubmission, args) >
                    offsetof(VjNativeTaskSubmission, arg_count),
                "native task submission must carry the argument snapshot after its count");
}

static void test_native_task_owner_spawn_and_pump(void) {
    g_native_task_stub_calls = 0;
    TEST_ASSERT(vj_native_task_is_owner_thread(),
                "native task owner must be established on the calling thread");
    VjNativeTaskHandle const handle = vj_native_task_spawn((void*)native_task_stub);
    TEST_ASSERT(handle != VJ_NATIVE_TASK_HANDLE_INVALID,
                "native task spawn must return a non-zero token");
    size_t worker_pump = 1;
    bool worker_owner = true;
    std::thread worker([&]() {
        worker_owner = vj_native_task_is_owner_thread();
        worker_pump = vj_native_task_pump(1);
    });
    worker.join();
    TEST_ASSERT(!worker_owner && worker_pump == 0,
                "non-owner workers must not pump the single-owner native queue");
    TEST_ASSERT(vj_native_task_pump(1) == 1,
                "native task pump must process one queued task on the owner thread");
    TEST_ASSERT(g_native_task_stub_calls == 1,
                "native task pump must invoke the submitted callable exactly once");
}

static void test_native_task_state_wait_and_cancel_contract(void) {
    g_native_task_stub_calls = 0;
    VjNativeTaskHandle const pending = vj_native_task_spawn((void*)native_task_stub);
    TEST_ASSERT(vj_native_task_is_task(pending),
                "native task registry must recognize a live handle");
    TEST_ASSERT(vj_native_task_state(pending) == VJ_NATIVE_TASK_PENDING,
                "native task state must return the stable pending state code");
    TEST_ASSERT(!vj_native_task_is_ready(pending),
                "pending native task must not be ready");
    TEST_ASSERT(vj_native_task_wait_for(pending, 0) == 0,
                "zero-timeout native wait must remain nonblocking");
    TEST_ASSERT(g_native_task_stub_calls == 0,
                "zero-timeout native wait must not pump the owner queue");
    TEST_ASSERT(vj_native_task_cancel(pending),
                "pending native task cancellation must win");
    TEST_ASSERT(vj_native_task_is_cancelled(pending),
                "cancelled native task must report cancellation");
    TEST_ASSERT(vj_native_task_is_ready(pending),
                "cancelled native task must be terminal and ready");
    TEST_ASSERT(!vj_native_task_cancel(pending),
                "native task cancellation must be idempotent but single-winner");
    TEST_ASSERT(vj_native_task_pump(1) == 1,
                "owner pump must drain a cancelled native task transport");
    TEST_ASSERT(g_native_task_stub_calls == 0,
                "cancelled native task must never invoke its callable");
}

static void test_native_task_timeout_then_owner_completion(void) {
    g_native_task_stub_calls = 0;
    VjNativeTaskHandle pending = vj_native_task_spawn((void*)native_task_stub);
    TEST_ASSERT(pending != VJ_NATIVE_TASK_HANDLE_INVALID,
                "native timeout fixture should receive a task token");

    int64_t timed_out_value = -1;
    std::thread waiter([&]() {
        timed_out_value = vj_native_task_wait_for(pending, 1);
    });
    waiter.join();

    TEST_ASSERT(timed_out_value == 0,
                "native timeout observation must return the non-result sentinel");
    TEST_ASSERT(vj_native_task_state(pending) == VJ_NATIVE_TASK_PENDING &&
                    !vj_native_task_is_ready(pending),
                "native timeout must leave the task in the pending state and not ready");
    TEST_ASSERT(g_native_task_stub_calls == 0,
                "native timeout must not invoke work on the non-owner thread");
    TEST_ASSERT(vj_native_task_pump(1) == 1,
                "owner must still be able to complete a timed-out task");
    TEST_ASSERT(vj_native_task_wait_for(pending, 0) == 42,
                "native task must resolve normally after a timeout observation");
    TEST_ASSERT(g_native_task_stub_calls == 1,
                "timed-out native task must invoke exactly once after owner pump");
}

static void test_native_task_shutdown_releases_abandoned_pending_task(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    g_native_task_stub_calls = 0;

    void* callable = vj_closure_pack(reinterpret_cast<void*>(&native_task_stub), 0, nullptr);
    TEST_ASSERT(callable != nullptr,
                "native abandoned-task fixture should allocate its closure");
    VjNativeTaskHandle const handle = vj_native_task_spawn(callable);
    vj_closure_release(callable);
    TEST_ASSERT(handle != VJ_NATIVE_TASK_HANDLE_INVALID &&
                    vj_native_runtime_live_task_handles() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "pending native task should own its closure until shutdown");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_task_handles() == 0,
                "native shutdown must remove abandoned task tokens");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "native shutdown must release abandoned task closures");
    TEST_ASSERT(g_native_task_stub_calls == 0,
                "native shutdown must not invoke abandoned pending work");
    vj_closure_runtime_cleanup();
}

static void test_native_task_repeated_reads_and_invalid_handles(void) {
    VjNativeTaskHandle const failed = vj_native_task_spawn((void*)native_task_throw_stub);
    TEST_ASSERT(failed != VJ_NATIVE_TASK_HANDLE_INVALID,
                "native failing task should receive a stable handle");
    for (int attempt = 0; attempt < 2; ++attempt) {
        jmp_buf frame;
        vj_native_try_push(&frame);
        if (setjmp(frame) == 0) {
            (void)vj_native_task_wait_for(failed, attempt == 0 ? 100 : 0);
            TEST_ASSERT(false, "rejected native task wait must rethrow its payload");
        } else {
            TEST_ASSERT(vj_native_exception_value() != 0,
                        "repeated rejected native wait must preserve an exception payload");
            vj_native_try_pop();
            vj_native_clear_exception();
        }
    }

    const VjNativeTaskHandle invalid = UINT64_C(0x7ffffffffffffffe);
    TEST_ASSERT(!vj_native_task_is_task(invalid),
                "unknown native task token must not be accepted as a live task");
    TEST_ASSERT(vj_native_task_state(invalid) == VJ_NATIVE_TASK_TIMEOUT,
                "unknown native task token must report the stable invalid state code");
    TEST_ASSERT(!vj_native_task_is_ready(invalid),
                "unknown native task token must not report ready");
    TEST_ASSERT(vj_native_task_wait_for(invalid, 0) == 0,
                "unknown native task token must return the invalid wait value");
    TEST_ASSERT(!vj_native_task_cancel(invalid) && !vj_native_task_is_cancelled(invalid),
                "unknown native task token must reject cancellation without dereference");
}

static void test_native_task_cleanup_releases_handles(void) {
    TEST_ASSERT(vj_native_runtime_live_task_handles() > 0,
                "native task registry must retain admitted handles until cleanup");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_task_handles() == 0,
                "native runtime cleanup must release all task records");
}

static void test_native_task_aggregate_result_ownership(void) {
    vj_async_set_ownership(vj_native_async_ownership());
    g_native_task_aggregate_result = vj_array_new();
    g_native_task_aggregate_result = vj_array_push(g_native_task_aggregate_result, 7);
    VjNativeTaskHandle const handle = vj_native_task_spawn((void*)native_task_aggregate_stub);
    int64_t const result = vj_native_task_wait_for(handle, 100);
    TEST_ASSERT(result == g_native_task_aggregate_result,
                "native task must return the original aggregate handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() > 0,
                "native task future must retain an aggregate result root");
}

static VjFuture* native_async_identity_mapper(uint64_t value, void*) {
    return vj_future_resolved(value);
}

static VjFuture* native_async_identity_future_mapper(uint64_t, void* user_data) {
    VjFuture* future = static_cast<VjFuture*>(user_data);
    if (future) vj_future_retain(future);
    return future;
}

static VjFuture* native_async_identity_error_future_handler(void*, void* user_data) {
    VjFuture* future = static_cast<VjFuture*>(user_data);
    if (future) vj_future_retain(future);
    return future;
}

static VjFuture* native_async_aggregate_mapper(uint64_t, void* user_data) {
    return vj_future_resolved(*(uint64_t*)user_data);
}

static VjFuture* native_async_recover_aggregate(void*, void* user_data) {
    return vj_future_resolved(*(uint64_t*)user_data);
}

static VjFuture* native_async_create_recovery_aggregate(void*, void* user_data) {
    return vj_future_resolved(*(uint64_t*)user_data);
}

static VjFuture* native_async_propagate_typed_error(void*, void* user_data) {
    return vj_future_rejected(user_data);
}

static VjFuture* native_async_ignore_typed_error(void*, void*) {
    return nullptr;
}

static VjFuture* native_async_reject_typed_error_mapper(uint64_t, void* user_data) {
    return vj_future_rejected(user_data);
}

static void native_async_return_arg(VjAsyncContext* ctx, void* arg) {
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "native task argument should retain its aggregate root while running");
    vj_async_return(ctx, *(uint64_t*)arg);
}

static void native_async_throw_error(VjAsyncContext* ctx, void* arg) {
    vj_async_throw(ctx, arg);
}

static void test_native_runtime_async_task_argument_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    int64_t const raw_array = vj_array_new_sized(1);
    TEST_ASSERT(raw_array != 0, "native task argument fixture array should allocate");

    vj_async_set_ownership(vj_native_async_ownership());
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    uint64_t arg_bits = (uint64_t)raw_array;
    VjFuture* future = vj_executor_spawn_owned(
        executor, native_async_return_arg, &arg_bits,
        vj_native_async_task_arg_ownership());
    TEST_ASSERT(future != nullptr, "native task argument future should allocate");

    std::thread worker([&]() {
        TEST_ASSERT(vj_executor_tick(executor), "native task argument worker should tick");
    });
    worker.join();
    uint64_t result = 0;
    TEST_ASSERT(vj_future_get(future, &result, nullptr),
                "native task argument future should resolve");
    TEST_ASSERT(result == (uint64_t)raw_array,
                "native task argument should preserve the aggregate handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future result should retain the aggregate after task release");

    vj_future_release(future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future release should release the native task result root");
    vj_executor_destroy(executor);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    int64_t const raw_array = vj_array_new_sized(1);
    TEST_ASSERT(raw_array != 0, "native typed error fixture array should allocate");
    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)raw_array);
    TEST_ASSERT(typed_error != nullptr, "native typed error should allocate");

    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    std::thread rejecter([&]() {
        TEST_ASSERT(vj_promise_reject(promise, typed_error),
                    "native typed error promise should reject once");
    });
    rejecter.join();

    void* error = nullptr;
    TEST_ASSERT(!vj_future_get(future, nullptr, &error),
                "native typed error future should be rejected");
    TEST_ASSERT(error == typed_error,
                "native typed error pointer should cross the future unchanged");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "future should hold one typed error registration");
    vj_native_async_error_release(typed_error);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "future reference should keep typed error registered");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "typed error should keep its aggregate root live");

    vj_future_release(future);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "promise reference should keep typed error registered");
    vj_promise_destroy(promise);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future release should release typed error registration");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "typed error release should release aggregate root");
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_nested_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "nested typed error fixture should allocate its closure and object");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested error object should retain its closure field");

    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)object);
    TEST_ASSERT(typed_error != nullptr,
                "nested typed error wrapper should retain the object root");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "nested typed error should register one aggregate root");
    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "typed error wrapper should retain the nested closure after source removal");

    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    std::thread rejecter([&]() {
        TEST_ASSERT(vj_promise_reject(promise, typed_error),
                    "nested typed error promise should reject once");
    });
    rejecter.join();

    void* error = nullptr;
    TEST_ASSERT(!vj_future_get(future, nullptr, &error),
                "nested typed error future should be rejected");
    TEST_ASSERT(error == typed_error,
                "nested typed error pointer should cross the future unchanged");
    vj_native_async_error_release(typed_error);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "future should retain the nested typed error wrapper");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future-held nested error should retain the closure transitively");

    vj_future_release(future);
    vj_promise_destroy(promise);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "promise destruction should release the nested typed error wrapper");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "nested typed error release should remove its aggregate root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested typed error release should reclaim its closure transitively");
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

// VLDD-009 opaque-pointer negative: unregistered external error pointers are
// non-owning, never enter the typed-error registry, and create no aggregate root.
static void test_native_runtime_async_untyped_external_error_opaque(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    void* external_error = reinterpret_cast<void*>(static_cast<uintptr_t>(0x13579));

    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    TEST_ASSERT(vj_promise_reject(promise, external_error),
                "untyped external error promise should reject once");

    void* observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(future, nullptr, &observed_error),
                "untyped external error future should remain rejected");
    TEST_ASSERT(observed_error == external_error,
                "untyped external error should cross the future unchanged");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "untyped external error must not enter the typed error registry");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "untyped external error must not create an aggregate root");

    vj_future_release(future);
    vj_promise_destroy(promise);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "opaque external error release must remain a no-op");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "opaque external error cleanup must remain a no-op");
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();

    int64_t raw_array = vj_array_new_sized(1);
    TEST_ASSERT(raw_array != 0, "async ownership fixture array should allocate");

    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    std::thread resolver([&]() {
        TEST_ASSERT(vj_promise_resolve(promise, (uint64_t)raw_array),
                    "native async promise should resolve once");
    });
    resolver.join();

    uint64_t result = 0;
    TEST_ASSERT(vj_future_get(future, &result, nullptr),
                "native async aggregate future should resolve");
    TEST_ASSERT(result == (uint64_t)raw_array,
                "native async aggregate payload should preserve raw handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "native async registry should hold one aggregate root");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 1,
                "cleanup must defer while async aggregate root is live");

    vj_future_release(future);
    vj_promise_destroy(promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future release should remove native async aggregate root");
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "deferred native aggregate cleanup should run after release");
}

static void test_native_runtime_async_future_all_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();

    int64_t const first = vj_array_new_sized(1);
    int64_t const second = vj_array_new_sized(1);
    TEST_ASSERT(first != 0 && second != 0,
                "future_all aggregate fixture arrays should allocate");

    vj_async_set_ownership(vj_native_async_ownership());
    VjFuture* first_future = vj_future_resolved((uint64_t)first);
    VjFuture* second_future = vj_future_resolved((uint64_t)second);
    VjFuture* inputs[] = {first_future, second_future};
    VjFuture* combined = vj_future_all(inputs, 2);
    TEST_ASSERT(combined != nullptr, "future_all aggregate result should allocate");

    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_get(combined, &packed_bits, nullptr),
                "future_all aggregate result should resolve");
    uint64_t const* packed = reinterpret_cast<uint64_t*>((uintptr_t)packed_bits);
    TEST_ASSERT(packed != nullptr && packed[0] == (uint64_t)first &&
                    packed[1] == (uint64_t)second,
                "future_all should preserve aggregate result handles in order");

    vj_future_release(first_future);
    vj_future_release(second_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all must retain each aggregate element after input release");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all release must release every aggregate element");
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_race_then_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const raced_array = vj_array_new_sized(1);
    VjFuture* raced_source = vj_future_resolved((uint64_t)raced_array);
    VjFuture* pending = vj_future_create();
    VjFuture* race_inputs[] = {raced_source, pending};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    uint64_t raced_value = 0;
    TEST_ASSERT(vj_future_get(raced, &raced_value, nullptr),
                "future_race aggregate result should resolve");
    TEST_ASSERT(raced_value == (uint64_t)raced_array,
                "future_race should preserve the winning aggregate handle");
    vj_future_release(raced_source);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_race must retain the winning aggregate after source release");
    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race release must release the winning aggregate");

    int64_t const mapped_array = vj_array_new_sized(1);
    VjFuture* mapped_source = vj_future_resolved((uint64_t)mapped_array);
    VjFuture* mapped = vj_future_then(mapped_source, native_async_identity_mapper, nullptr);
    uint64_t mapped_value = 0;
    TEST_ASSERT(vj_future_get(mapped, &mapped_value, nullptr),
                "future_then aggregate result should resolve");
    TEST_ASSERT(mapped_value == (uint64_t)mapped_array,
                "future_then should preserve the mapped aggregate handle");
    vj_future_release(mapped_source);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_then must retain the mapped aggregate after source release");
    vj_future_release(mapped);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_then release must release the mapped aggregate");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_race_winner_then_cancelled_loser_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_race winner-loser fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race winner-loser fixture should retain its nested closure");

    VjFuture* winner = vj_future_resolved((uint64_t)object);
    VjFuture* loser = vj_future_create();
    TEST_ASSERT(winner != nullptr && loser != nullptr,
                "future_race winner-loser inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {winner, loser};
    VjFuture* raced = vj_future_race(inputs, 2);
    TEST_ASSERT(raced != nullptr && vj_future_state(raced) == VJ_FUTURE_RESOLVED,
                "future_race should resolve from the first winner");
    vj_future_release(winner);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_race should retain the winner before loser cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain the winner closure before loser cancellation");

    TEST_ASSERT(vj_future_cancel(loser),
                "future_race pending loser should be cancellable after winner completion");
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "cancelled race loser should not release the winning aggregate");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled race loser should not release the winning closure");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race final release should reclaim the winning aggregate");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_race final release should reclaim the winning closure");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_rejected_aggregate_cleanup(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const first_array = vj_array_new_sized(1);
    int64_t const second_array = vj_array_new_sized(1);
    int64_t const error_array = vj_array_new_sized(1);
    TEST_ASSERT(first_array != 0 && second_array != 0 && error_array != 0,
                "future_all rejection fixture arrays should allocate");
    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)error_array);
    TEST_ASSERT(typed_error != nullptr,
                "future_all rejection typed error should allocate");

    VjFuture* first = vj_future_resolved((uint64_t)first_array);
    VjFuture* rejected = vj_future_rejected(typed_error);
    VjFuture* second = vj_future_resolved((uint64_t)second_array);
    VjFuture* inputs[] = {first, rejected, second};
    VjFuture* combined = vj_future_all(inputs, 3);
    TEST_ASSERT(combined != nullptr,
                "future_all rejection result should allocate");

    void* observed_error = nullptr;
    uint64_t ignored_value = 0;
    TEST_ASSERT(!vj_future_get(combined, &ignored_value, &observed_error),
                "future_all should reject when one input rejects");
    TEST_ASSERT(observed_error == typed_error,
                "future_all should preserve the typed rejection");

    vj_future_release(first);
    vj_future_release(rejected);
    vj_future_release(second);
    vj_native_async_error_release(typed_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_all rejection should retain only the result error root");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all rejection should reclaim all aggregate roots");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_all rejection should reclaim the typed error wrapper");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_race_then_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const race_error_array = vj_array_new_sized(1);
    VjNativeAsyncError* race_error =
        vj_native_async_error_create((uint64_t)race_error_array);
    TEST_ASSERT(race_error != nullptr,
                "future_race typed error should allocate");

    VjFuture* rejected = vj_future_rejected(race_error);
    VjFuture* pending = vj_future_create();
    VjFuture* race_inputs[] = {rejected, pending};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    uint64_t ignored_value = 0;
    void* observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(raced, &ignored_value, &observed_error),
                "future_race should preserve a typed rejection");
    TEST_ASSERT(observed_error == race_error,
                "future_race should preserve the winning typed error");

    vj_future_release(rejected);
    vj_future_release(pending);
    vj_native_async_error_release(race_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_race should retain the winning typed error root");
    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race should reclaim the winning typed error root");

    int64_t const then_error_array = vj_array_new_sized(1);
    VjNativeAsyncError* then_error =
        vj_native_async_error_create((uint64_t)then_error_array);
    TEST_ASSERT(then_error != nullptr,
                "future_then typed error should allocate");
    VjFuture* source = vj_future_resolved(7);
    VjFuture* mapped = vj_future_then(
        source, native_async_reject_typed_error_mapper, then_error);
    observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(mapped, &ignored_value, &observed_error),
                "future_then should preserve a mapper typed rejection");
    TEST_ASSERT(observed_error == then_error,
                "future_then should preserve the mapper typed error");

    vj_future_release(source);
    vj_native_async_error_release(then_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_then should retain the mapper typed error root");
    vj_future_release(mapped);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_then should reclaim the mapper typed error root");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "race and then typed errors should be reclaimed exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_catch_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const error_array = vj_array_new_sized(1);
    int64_t const recovery_array = vj_array_new_sized(1);
    TEST_ASSERT(error_array != 0 && recovery_array != 0,
                "future_catch aggregate fixture arrays should allocate");
    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)error_array);
    TEST_ASSERT(typed_error != nullptr,
                "future_catch aggregate typed error should allocate");

    VjFuture* rejected = vj_future_rejected(typed_error);
    uint64_t recovery_bits = (uint64_t)recovery_array;
    VjFuture* caught = vj_future_catch(rejected, native_async_recover_aggregate,
                                       &recovery_bits);
    uint64_t observed = 0;
    TEST_ASSERT(vj_future_get(caught, &observed, nullptr),
                "future_catch aggregate recovery should resolve");
    TEST_ASSERT(observed == (uint64_t)recovery_array,
                "future_catch should return the aggregate recovery value");

    vj_native_async_error_release(typed_error);
    vj_future_release(rejected);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "caught future must retain the recovery aggregate after source cleanup");
    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "caught future release must reclaim the recovery aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "caught future cleanup must reclaim the typed error wrapper");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_catch_typed_error_propagation(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    int64_t const replacement_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    VjNativeAsyncError* replacement_error =
        vj_native_async_error_create((uint64_t)replacement_array);
    TEST_ASSERT(source_error != nullptr && replacement_error != nullptr,
                "future_catch propagation typed errors should allocate");

    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* caught = vj_future_catch(rejected, native_async_propagate_typed_error,
                                       replacement_error);
    uint64_t ignored_value = 0;
    void* observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(caught, &ignored_value, &observed_error),
                "future_catch typed error propagation should remain rejected");
    TEST_ASSERT(observed_error == replacement_error,
                "future_catch should propagate the replacement typed error");

    vj_native_async_error_release(source_error);
    vj_native_async_error_release(replacement_error);
    vj_future_release(rejected);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "caught future should retain the propagated typed error");
    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "caught future release should reclaim the propagated typed error");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "typed error propagation should reclaim both aggregate roots");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_aggregate_lifetime_cleanup(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "native dynamic array registry should start empty after cleanup");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "native dynamic object registry should start empty after cleanup");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "native boxed object registry should start empty after cleanup");
    TEST_ASSERT(vj_native_runtime_live_iterators() == 0,
                "native iterator registry should start empty after cleanup");

    int64_t const raw_array = vj_array_new_sized(2);
    int64_t const raw_object = vj_rt_object_new_typed(1, 7);
    VjNativeString* json_text = vj_string_from_bytes("{\"value\":1}", 11);
    int64_t const boxed_json = vj_builtin_json_parse_value(json_text);
    int64_t const boxed_string = vj_box_string_value(json_text);
    int64_t const array_iterator = vj_iterator_new_native(raw_array);
    int64_t const string_iterator = vj_iterator_new_string_native(json_text);

    TEST_ASSERT(raw_array != 0 && raw_object != 0,
                "native aggregate allocations should succeed");
    TEST_ASSERT(boxed_json != 0 && boxed_string != 0,
                "native boxed aggregate allocations should succeed");
    TEST_ASSERT(array_iterator != 0 && string_iterator != 0,
                "native iterator allocations should succeed");
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 1,
                "native dynamic array should be registered");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 1,
                "native dynamic object should be registered");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() >= 2,
                "native boxed JSON and string objects should be registered");
    TEST_ASSERT(vj_native_runtime_live_iterators() == 2,
                "native array and string iterators should be registered");

    vj_iterator_close_native(array_iterator);
    int64_t ignored = 0;
    TEST_ASSERT(!vj_iterator_next_native(array_iterator, &ignored),
                "closed iterator handle should be rejected without dereference");
    TEST_ASSERT(vj_native_runtime_live_iterators() == 1,
                "closing one iterator should release only that iterator");

    free(json_text);
    vj_native_runtime_release_returned_value(boxed_json);
    vj_native_runtime_cleanup();

    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "native dynamic arrays should be reclaimed by cleanup");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "native dynamic objects should be reclaimed by cleanup");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "native boxed objects should be reclaimed by cleanup");
    TEST_ASSERT(vj_native_runtime_live_iterators() == 0,
                "native iterators should be reclaimed by cleanup");
}

static void test_native_runtime_request_scope_reclaims_temporary_string(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "request-scope string fixture should start with no global boxed objects");

    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "request scope should begin for temporary string fixture");
    VjNativeString* source = vj_string_from_bytes("request-local", 13);
    int64_t const boxed = source ? vj_box_string_value(source) : 0;
    TEST_ASSERT(source != nullptr && boxed != 0,
                "request-scope string fixture should allocate");
    free(source);
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "request-local string must not enter the global boxed registry");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                "request scope should end for temporary string fixture");
    TEST_ASSERT(vj_native_runtime_request_scope_destroyed_boxed() >= 1,
                "request scope must destroy the temporary boxed string");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "request scope must leave no temporary boxed string globally live");
}

static void test_native_runtime_closure_lifecycle(void) {
    TEST_ASSERT(vj_closure_runtime_live_cells() == 0,
                "closure cell registry should start empty");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "closure environment registry should start empty");

    void const* cell = vj_closure_cell_new();
    TEST_ASSERT(cell != nullptr, "closure cell allocation should succeed");
    int64_t captures[1] = {(int64_t)(uintptr_t)cell};
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 1,
                                captures);
    TEST_ASSERT(env != nullptr, "closure environment allocation should succeed");
    TEST_ASSERT(vj_closure_runtime_live_cells() == 1,
                "closure cell registry should count live cells");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "closure environment registry should count live environments");

    vj_closure_retain(env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "retained closure environment should remain live after one release");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final closure release should reclaim the environment");
    TEST_ASSERT(vj_closure_runtime_live_cells() == 0,
                "final closure release should reclaim its captured cell");

    vj_closure_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_cells() == 0,
                "closure cleanup should reclaim all shared cells");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "closure cleanup should reclaim all environments");
}

static int64_t native_closure_captured_object_field(uint64_t captured) {
    return vj_rt_object_get_field((int64_t)captured, 0);
}

static int64_t native_closure_cell_captured_object_field(uint64_t cell_bits) {
    int64_t const object = *reinterpret_cast<int64_t*>(cell_bits);
    return vj_rt_object_get_field(object, 0);
}

static int64_t native_closure_cell_captured_legacy_array_length(uint64_t cell_bits) {
    int64_t const array = *reinterpret_cast<int64_t*>(cell_bits);
    return vj_array_len(array);
}

static void test_native_runtime_closure_aggregate_capture_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(object != 0, "aggregate closure capture object should allocate");
    vj_rt_object_set_field(object, 0, 41);

    int64_t captures[1] = {object};
    void* env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_captured_object_field), 1, captures);
    TEST_ASSERT(env != nullptr, "aggregate closure capture environment should allocate");

    vj_native_runtime_cleanup();
    int64_t const result = vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0);
    TEST_ASSERT(result == 41,
                "native closure must retain a direct aggregate capture across cleanup");

    vj_closure_release(env);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "released aggregate closure capture should be reclaimed");
}

static void test_native_runtime_closure_release_automatic_aggregate_reclamation(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(object != 0, "automatic closure release object should allocate");
    vj_rt_object_set_field(object, 0, 41);

    int64_t captures[1] = {object};
    void* env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_captured_object_field), 1, captures);
    TEST_ASSERT(env != nullptr, "automatic closure release environment should allocate");

    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final closure release should remove the environment");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "final closure release should automatically reclaim its aggregate capture");
}

static void test_native_runtime_closure_cell_mutation_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* cell = vj_closure_cell_new();
    TEST_ASSERT(cell != nullptr, "aggregate closure cell should allocate");

    int64_t const first = vj_rt_object_new(1);
    TEST_ASSERT(first != 0, "first aggregate cell value should allocate");
    vj_rt_object_set_field(first, 0, 41);
    vj_closure_cell_store(cell, first);

    int64_t captures[1] = {(int64_t)(uintptr_t)cell};
    void* env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_cell_captured_object_field), 1, captures);
    TEST_ASSERT(env != nullptr, "aggregate closure cell environment should allocate");

    int64_t const second = vj_rt_object_new(1);
    TEST_ASSERT(second != 0, "replacement aggregate cell value should allocate");
    vj_rt_object_set_field(second, 0, 42);
    vj_closure_cell_store(cell, second);

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0) == 42,
                "mutated aggregate closure cell must remain rooted after cleanup");

    vj_closure_release(env);
    vj_closure_runtime_cleanup();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "released mutated aggregate closure cell should be reclaimed");
}

static void test_native_runtime_closure_cell_mutation_legacy_array_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* cell = vj_closure_cell_new();
    void* first_env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0, nullptr);
    int64_t const first = vj_array_new_sized(1);
    TEST_ASSERT(cell != nullptr && first_env != nullptr && first != 0,
                "legacy closure cell mutation inputs should allocate");
    TEST_ASSERT(vj_array_set(first, 0, (int64_t)(uintptr_t)first_env) != 0,
                "legacy closure cell should store its first closure aggregate");
    vj_closure_release(first_env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "legacy array should retain its first closure element");
    vj_closure_cell_store(cell, first);

    int64_t captures[1] = {(int64_t)(uintptr_t)cell};
    void* env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_cell_captured_legacy_array_length),
        1, captures);
    TEST_ASSERT(env != nullptr, "legacy closure cell environment should allocate");

    TEST_ASSERT(vj_builtin_json_array_set_value(first, 0, 0),
                "legacy closure cell should release the source array sidecar");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0) == 1,
                "legacy closure cell must keep its array reachable after sidecar removal");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 2,
                "legacy closure cell snapshot must retain the removed closure");

    void* second_env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0, nullptr);
    int64_t const second = vj_array_new_sized(1);
    TEST_ASSERT(second_env != nullptr && second != 0,
                "legacy closure cell replacement inputs should allocate");
    TEST_ASSERT(vj_array_set(second, 0, (int64_t)(uintptr_t)second_env) != 0,
                "legacy closure cell should store its replacement closure aggregate");
    vj_closure_release(second_env);

    vj_closure_cell_store(cell, second);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0) == 1,
                "mutated legacy array closure cell must remain rooted after cleanup");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 2,
                "legacy closure cell replacement should release the old snapshot and retain the new one");

    vj_closure_release(env);
    vj_closure_runtime_cleanup();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "released legacy closure cell should reclaim its replacement closure");
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "released legacy closure cell should reclaim both array representations");
}

static void test_native_runtime_closure_cell_release_automatic_aggregate_reclamation(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* cell = vj_closure_cell_new();
    TEST_ASSERT(cell != nullptr, "automatic closure cell release cell should allocate");

    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(object != 0, "automatic closure cell release object should allocate");
    vj_rt_object_set_field(object, 0, 41);
    vj_closure_cell_store(cell, object);

    int64_t captures[1] = {(int64_t)(uintptr_t)cell};
    void* env = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_cell_captured_object_field), 1, captures);
    TEST_ASSERT(env != nullptr, "automatic closure cell release environment should allocate");
    TEST_ASSERT(vj_closure_runtime_live_cells() == 1,
                "automatic closure cell release should retain the cell while captured");

    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final closure release should remove the cell owner environment");
    TEST_ASSERT(vj_closure_runtime_live_cells() == 0,
                "final closure release should remove the last closure cell owner");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "final closure cell owner release should automatically reclaim its aggregate");
}

static void test_native_runtime_closure_cell_lexical_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    void* outer = vj_closure_cell_scope_mark();
    void* cell = vj_closure_cell_new_scoped();
    TEST_ASSERT(cell != nullptr, "lexical cell should allocate");
    vj_closure_cell_store(cell, 41);
    int64_t captures[] = {(int64_t)(uintptr_t)cell};
    void* first = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_lifecycle_stub), 1, captures);
    void* second = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_lifecycle_stub), 1, captures);
    TEST_ASSERT(first && second, "two closures should share the lexical cell");
    vj_closure_release(first);
    vj_closure_release(second);
    TEST_ASSERT(vj_closure_runtime_live_cells() == 1,
                "temporary closures must not consume the enclosing function's lease");
    TEST_ASSERT(*static_cast<int64_t*>(cell) == 41,
                "outer local must remain readable after temporary closure release");

    void* nested = vj_closure_cell_scope_mark();
    void* nested_cell = vj_closure_cell_new_scoped();
    TEST_ASSERT(nested_cell != nullptr, "nested lexical cell should allocate");
    vj_closure_cell_scope_restore(nested);
    TEST_ASSERT(vj_closure_runtime_live_cells() == 1,
                "nested unwind must release only nested lexical leases");
    void* escaped = vj_closure_pack(
        reinterpret_cast<void*>(&native_closure_lifecycle_stub), 1, captures);
    TEST_ASSERT(escaped != nullptr, "escaping closure should retain the cell");
    vj_closure_cell_scope_restore(outer);
    TEST_ASSERT(vj_closure_runtime_live_cells() == 1,
                "escaping closure must survive lexical scope exit");
    vj_closure_release(escaped);
    TEST_ASSERT(vj_closure_runtime_live_cells() == 0,
                "last real owner release must reclaim the cell without global cleanup");
}

static void test_native_runtime_closure_cell_exception_unwind(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    void* outer = vj_closure_cell_scope_mark();
    void* cell = vj_closure_cell_new_scoped();
    TEST_ASSERT(cell != nullptr, "catching function cell should allocate");
    vj_closure_cell_store(cell, 17);
    jmp_buf frame;
    vj_native_try_push(&frame);
    if (setjmp(frame) == 0) {
        void* nested = vj_closure_cell_new_scoped();
        TEST_ASSERT(nested != nullptr, "throwing function cell should allocate");
        vj_native_throw(41);
        TEST_ASSERT(false, "throw must transfer control");
    }
    vj_native_try_pop();
    TEST_ASSERT(vj_closure_runtime_live_cells() == 1,
                "longjmp must reclaim the abandoned lexical lease");
    TEST_ASSERT(*static_cast<int64_t*>(cell) == 17,
                "longjmp must preserve the catching function's lexical lease");
    vj_native_clear_exception();
    vj_closure_cell_scope_restore(outer);
    TEST_ASSERT(vj_closure_runtime_live_cells() == 0,
                "catching function exit must release its final lexical lease");
}

static void test_native_runtime_interface_lifecycle(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 0,
                "native interface registry should start empty after cleanup");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "interface lifecycle should start without async aggregate roots");
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "interface lifecycle should start without returned aggregate roots");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "interface lifecycle should start without dynamic objects");
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "interface lifecycle should start without dynamic arrays");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "interface lifecycle closure registry should start empty");

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    TEST_ASSERT(env != nullptr, "interface method closure should allocate");
    void* methods[1] = {env}; // NOLINT(misc-const-correctness): ABI consumes a mutable pointer array.
    void* interface_value = vj_native_interface_wrap(7, 42, 1, methods);
    TEST_ASSERT(interface_value != nullptr, "native interface wrapper should allocate");
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 1,
                "native interface wrapper should be registered");

    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "interface wrapper should retain its closure method");

    vj_native_interface_release(interface_value);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 0,
                "explicit native interface release should remove the wrapper");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "explicit native interface release should release method closures");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 0,
                "native interface cleanup should reclaim wrappers");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "native interface cleanup should release closure methods");

    void* concrete_env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                         nullptr);
    TEST_ASSERT(concrete_env != nullptr, "interface concrete closure should allocate");
    int64_t const concrete = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(concrete != 0, "interface concrete aggregate should allocate");
    vj_rt_object_set_field(concrete, 0, (int64_t)(uintptr_t)concrete_env);
    void* native_methods[1] = {reinterpret_cast<void*>(&native_closure_lifecycle_stub)}; // NOLINT(misc-const-correctness): ABI consumes a mutable pointer array.
    void const* aggregate_interface = vj_native_interface_wrap(7, 42, 1, native_methods);
    TEST_ASSERT(aggregate_interface != nullptr,
                "native interface aggregate wrapper should allocate");
    VjNativeString const* ignored_name = nullptr;
    (void)ignored_name;
    vj_native_interface_wrap((int64_t)concrete, 43, 1, native_methods);
    vj_closure_release(concrete_env);
    vj_rt_object_set_field(concrete, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "interface wrapper should retain closures from concrete aggregate data");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "interface cleanup should release concrete aggregate ownership");
}

static void test_native_runtime_interface_aggregate_automatic_reclamation(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 7);
    int64_t const shared = vj_rt_object_new_typed(3, 7);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && outer != 0 && shared != 0 && array != 0,
                "interface aggregate automatic-reclamation inputs should allocate");

    vj_rt_object_set_field(outer, 0, shared);
    vj_rt_object_set_field(shared, 0, outer);
    vj_rt_object_set_field(shared, 1, (int64_t)(uintptr_t)env);
    vj_array_push(array, 13);
    vj_rt_object_set_field(shared, 2, array);
    void* methods[1] = {env}; // NOLINT(misc-const-correctness): ABI consumes a mutable pointer array.
    void* interface_value = vj_native_interface_wrap(outer, 7, 1, methods);
    TEST_ASSERT(interface_value != nullptr,
                "interface aggregate automatic-reclamation wrapper should allocate");

    vj_closure_release(env);
    vj_rt_object_set_field(shared, 1, 0);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "interface wrapper should own the mixed aggregate before release");

    vj_native_track_returned_value(outer);
    vj_native_runtime_release_returned_value(outer);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 1 &&
                    vj_native_runtime_live_dynamic_objects() == 2 &&
                    vj_native_runtime_live_dynamic_arrays() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "automatic cleanup must preserve a live interface concrete aggregate");

    vj_native_interface_release(interface_value);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 0 &&
                    vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "last interface owner release should automatically reclaim its aggregate graph");
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_nested_interface_storage_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const concrete = vj_rt_object_new_typed(1, 7);
    int64_t const holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(env != nullptr && concrete != 0 && holder != 0,
                "nested interface storage inputs should allocate");

    vj_rt_object_set_field(concrete, 0, (int64_t)(uintptr_t)env);
    void* methods[1] = {env}; // NOLINT(misc-const-correctness): ABI consumes a mutable pointer array.
    void* interface_value = vj_native_interface_wrap(concrete, 7, 1, methods);
    TEST_ASSERT(interface_value != nullptr,
                "nested interface storage wrapper should allocate");
    vj_closure_release(env);
    vj_rt_object_set_field(concrete, 0, 0);

    vj_rt_object_set_field(holder, 0, (int64_t)(uintptr_t)interface_value);
    vj_native_interface_release(interface_value);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "aggregate field should retain an interface wrapper after source release");

    vj_rt_object_set_field(holder, 0, 0);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "clearing the final interface aggregate field should release its wrapper");
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_interface_returned_root_storage_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const concrete = vj_rt_object_new_typed(1, 7);
    int64_t const holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(env != nullptr && concrete != 0 && holder != 0,
                "returned interface storage inputs should allocate");

    vj_rt_object_set_field(concrete, 0, (int64_t)(uintptr_t)env);
    void* methods[1] = {env}; // NOLINT(misc-const-correctness): ABI consumes a mutable pointer array.
    void* interface_value = vj_native_interface_wrap(concrete, 7, 1, methods);
    TEST_ASSERT(interface_value != nullptr,
                "returned interface storage wrapper should allocate");
    vj_closure_release(env);
    vj_rt_object_set_field(concrete, 0, 0);

    int64_t const interface_bits = (int64_t)(uintptr_t)interface_value;
    vj_native_track_returned_value(interface_bits);
    vj_native_interface_release(interface_value);
    vj_rt_object_set_field(holder, 0, interface_bits);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0 &&
                    vj_native_runtime_live_interfaces() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "returned interface root should transfer into aggregate storage");

    vj_rt_object_set_field(holder, 0, 0);
    TEST_ASSERT(vj_native_runtime_live_interfaces() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "clearing returned interface storage should reclaim its owner graph");
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_interface_aggregate_return_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    int64_t const returned_object = vj_rt_object_new_typed(1, 7);
    void* nested = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                   nullptr);
    TEST_ASSERT(returned_object != 0 && nested != nullptr,
                "interface aggregate return inputs should allocate");
    vj_rt_object_set_field(returned_object, 0, (int64_t)(uintptr_t)nested);
    vj_closure_release(nested);

    void* methods[1] = { // NOLINT(misc-const-correctness): ABI consumes a mutable pointer array.
        reinterpret_cast<void*>(&native_closure_returned_aggregate_stub)};
    void* interface_value = vj_native_interface_wrap(7, 7, 1, methods);
    TEST_ASSERT(interface_value != nullptr,
                "interface aggregate return wrapper should allocate");
    g_native_returned_aggregate_value = returned_object;
    int64_t const returned = vj_native_interface_call_values(interface_value, 7, 0, 0, nullptr);
    g_native_returned_aggregate_value = 0;
    TEST_ASSERT(returned == returned_object && vj_native_runtime_live_returned_roots() == 1,
                "interface dispatch aggregate result should acquire a returned-root owner");

    vj_native_interface_release(interface_value);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "cleanup must preserve an interface-dispatched aggregate result");

    vj_native_runtime_release_returned_value(returned);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0 &&
                    vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "releasing the interface aggregate result root should reclaim its graph");
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_native_exception_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(object != 0, "native exception aggregate should allocate its payload object");
    vj_rt_object_set_field(object, 0, 77);

    jmp_buf frame;
    vj_native_try_push(&frame);
    if (setjmp(frame) == 0) {
        vj_native_throw(object);
        TEST_ASSERT(false, "native throw should transfer control to the landing pad");
    }

    int64_t const exception = vj_native_exception_value();
    TEST_ASSERT(exception != 0 && vj_native_runtime_live_dynamic_arrays() == 1 &&
                    vj_native_runtime_live_dynamic_objects() == 1,
                "native landing-pad exception should own its aggregate payload");

    vj_native_try_pop();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 1 &&
                    vj_native_runtime_live_dynamic_objects() == 1,
                "cleanup must preserve a pending native exception aggregate");

    vj_native_clear_exception();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_native_runtime_live_dynamic_objects() == 0,
                "clearing the native exception should release its aggregate owner");
}

static void test_native_runtime_returned_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_returned_aggregate_stub),
                                0, nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 7);
    int64_t const shared = vj_rt_object_new_typed(2, 7);
    TEST_ASSERT(env != nullptr && outer != 0 && shared != 0,
                "returned aggregate ownership inputs should allocate");

    vj_rt_object_set_field(outer, 0, shared);
    vj_rt_object_set_field(shared, 0, outer);
    void* captured = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                     nullptr);
    TEST_ASSERT(captured != nullptr, "returned aggregate closure payload should allocate");
    vj_rt_object_set_field(shared, 1, (int64_t)(uintptr_t)captured);
    vj_closure_release(captured);

    g_native_returned_aggregate_value = outer;
    int64_t const returned = vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0);
    g_native_returned_aggregate_value = 0;
    vj_closure_release(env);
    TEST_ASSERT(returned == outer && vj_native_runtime_live_returned_roots() == 1,
                "returned aggregate should acquire an explicit returned-root owner");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 2 &&
                    vj_closure_runtime_live_envs() == 1,
                "cleanup must not reclaim a live returned aggregate root");

    vj_native_runtime_release_returned_value(returned);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0 &&
                    vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "releasing the returned aggregate root should reclaim its graph");
    g_native_returned_aggregate_value = 0;
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_stored_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_returned_aggregate_stub),
                                0, nullptr);
    int64_t const returned_object = vj_rt_object_new_typed(1, 7);
    int64_t const holder = vj_rt_object_new_typed(1, 7);
    int64_t const holder2 = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(env != nullptr && returned_object != 0 && holder != 0 && holder2 != 0,
                "stored aggregate ownership inputs should allocate");

    g_native_returned_aggregate_value = returned_object;
    int64_t const returned = vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0);
    g_native_returned_aggregate_value = 0;
    vj_closure_release(env);
    TEST_ASSERT(returned == returned_object && vj_native_runtime_live_returned_roots() == 1,
                "stored aggregate fixture should acquire a returned-root owner");

    vj_rt_object_set_field(holder, 0, returned);
    vj_rt_object_set_field(holder2, 0, returned);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "stored aggregate should transfer and release the returned-root owner after storage");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 3,
                "multiple stored aggregate aliases must prevent premature cleanup");

    vj_rt_object_set_field(holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 3,
                "clearing one stored aggregate alias must preserve the other owner");
    vj_rt_object_set_field(holder2, 0, 0);
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "clearing the final stored aggregate alias should automatically reclaim the graph");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_nested_stored_aggregate_alias_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_returned_aggregate_stub),
                                0, nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 7);
    int64_t const nested = vj_rt_object_new_typed(1, 7);
    int64_t const outer_holder = vj_rt_object_new_typed(1, 7);
    int64_t const nested_holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(env != nullptr && outer != 0 && nested != 0 && outer_holder != 0 &&
                    nested_holder != 0,
                "nested stored aggregate alias inputs should allocate");

    vj_rt_object_set_field(outer, 0, nested);
    g_native_returned_aggregate_value = outer;
    int64_t const returned = vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0);
    g_native_returned_aggregate_value = 0;
    vj_closure_release(env);
    TEST_ASSERT(returned == outer && vj_native_runtime_live_returned_roots() == 1,
                "nested alias fixture should acquire a returned-root owner");

    vj_rt_object_set_field(outer_holder, 0, returned);
    vj_rt_object_set_field(nested_holder, 0, nested);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "nested alias storage should transfer the returned-root owner");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 4,
                "nested stored alias must keep the graph rooted after outer clear");

    vj_rt_object_set_field(outer_holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 4,
                "nested stored alias must preserve cleanup after outer owner removal");

    vj_rt_object_set_field(nested_holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "final nested stored alias removal should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_late_nested_stored_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_returned_aggregate_stub),
                                0, nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 7);
    int64_t const outer_holder = vj_rt_object_new_typed(1, 7);
    int64_t const nested_holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(env != nullptr && outer != 0 && outer_holder != 0 && nested_holder != 0,
                "late nested stored aggregate inputs should allocate");

    g_native_returned_aggregate_value = outer;
    int64_t const returned = vj_closure_call(env, 0, 0, 0, 0, 0, 0, 0);
    g_native_returned_aggregate_value = 0;
    vj_closure_release(env);
    TEST_ASSERT(returned == outer && vj_native_runtime_live_returned_roots() == 1,
                "late nested fixture should acquire a returned-root owner");

    vj_rt_object_set_field(outer_holder, 0, returned);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "late nested outer storage should transfer the returned-root owner");

    int64_t const nested = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(nested != 0, "late nested aggregate should allocate after outer storage");
    vj_rt_object_set_field(outer, 0, nested);
    vj_rt_object_set_field(nested_holder, 0, nested);

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 4,
                "late nested stored aggregate must remain rooted after outer mutation");

    vj_rt_object_set_field(outer_holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 4,
                "independent late nested storage must survive outer owner removal");

    vj_rt_object_set_field(nested_holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "final late nested stored alias removal should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_clone_merge_stored_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    int64_t const source = vj_builtin_json_object_new_value();
    int64_t const override_value = vj_builtin_json_object_new_value();
    int64_t const clone_holder = vj_rt_object_new_typed(1, 7);
    int64_t const merge_holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(source != 0 && override_value != 0 && clone_holder != 0 && merge_holder != 0,
                "clone/merge stored aggregate inputs should allocate");

    int64_t const cloned = vj_builtin_json_clone_value(source);
    int64_t const merged = vj_builtin_json_merge_value(source, override_value);
    TEST_ASSERT(cloned != 0 && merged != 0 && vj_native_runtime_live_returned_roots() == 2,
                "clone and merge results should acquire returned-root owners");

    vj_rt_object_set_field(clone_holder, 0, cloned);
    vj_rt_object_set_field(merge_holder, 0, merged);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "clone and merge storage should transfer returned-root owners");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 2,
                "stored clone and merge results must keep their aggregate graph live");

    vj_rt_object_set_field(clone_holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 2,
                "merge storage must survive clone owner removal");

    vj_rt_object_set_field(merge_holder, 0, 0);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "final clone/merge stored owner removal should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_parse_stored_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    VjNativeString* source = vj_string_from_bytes("{\"nested\":{\"value\":1}}", 22);
    int64_t const parsed = source ? vj_builtin_json_parse_value(source) : 0;
    int64_t const holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(source != nullptr && parsed != 0 && holder != 0,
                "parsed aggregate storage inputs should allocate");
    size_t const parsed_boxed_count = vj_native_runtime_live_boxed_objects();
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 1,
                "JSON parse aggregate should acquire a returned-root owner");

    vj_rt_object_set_field(holder, 0, parsed);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "parsed aggregate storage should transfer the returned-root owner");

    free(source);
    vj_native_runtime_cleanup();
    TEST_ASSERT(parsed_boxed_count > 0 &&
                    vj_native_runtime_live_boxed_objects() == parsed_boxed_count,
                "stored parsed aggregate should remain live after cleanup");

    vj_rt_object_set_field(holder, 0, 0);
    vj_native_runtime_release_returned_value(parsed);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "parsed aggregate cleanup should release returned roots");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "parsed aggregate cleanup should release storage holder");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "clearing the parsed aggregate storage should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_object_closure_field_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    TEST_ASSERT(env != nullptr, "aggregate closure field environment should allocate");
    int64_t const object = vj_rt_object_new_typed(1, 0);
    TEST_ASSERT(object != 0, "aggregate closure field object should allocate");

    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "aggregate field should retain closure after source release");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "aggregate cleanup should release retained closure field");
}

static void test_native_runtime_object_closure_field_read_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    TEST_ASSERT(env != nullptr, "aggregate closure field read environment should allocate");
    int64_t const object = vj_rt_object_new_typed(1, 0);
    TEST_ASSERT(object != 0, "aggregate closure field read object should allocate");

    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    int64_t const read_value = vj_rt_object_get_field(object, 0);
    TEST_ASSERT(read_value != 0, "aggregate closure field read should return the closure");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "field read should retain closure after aggregate cleanup");

    vj_closure_release(reinterpret_cast<void*>((uintptr_t)read_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final field-read release should reclaim the closure");
}

static void test_native_runtime_named_object_closure_field_read_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    TEST_ASSERT(env != nullptr, "named aggregate closure field environment should allocate");
    int64_t const object = vj_rt_object_new_typed(1, 0);
    TEST_ASSERT(object != 0, "named aggregate closure field object should allocate");
    VjNativeString* name = vj_string_from_bytes("handler", 7);
    TEST_ASSERT(name != nullptr, "named aggregate closure field name should allocate");

    vj_rt_object_set_field_name(object, 0, "handler");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    int64_t const read_value = vj_rt_object_get_field_by_name(object, name);
    TEST_ASSERT(read_value != 0, "named aggregate closure field read should return the closure");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "named field read should retain closure after aggregate cleanup");

    vj_closure_release(reinterpret_cast<void*>((uintptr_t)read_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final named field-read release should reclaim the closure");
    free(name);
}

static void test_native_runtime_object_field_name_replacement(void) {
    vj_native_runtime_cleanup();
    int64_t const object = vj_rt_object_new_typed(1, 0);
    TEST_ASSERT(object != 0, "object field-name replacement object should allocate");

    vj_rt_object_set_field_name(object, 0, "oldName");
    vj_rt_object_set_field(object, 0, 42);
    vj_rt_object_set_field_name(object, 0, "newName");

    VjNativeString* old_name = vj_string_from_bytes("oldName", 7);
    VjNativeString* new_name = vj_string_from_bytes("newName", 7);
    TEST_ASSERT(old_name != nullptr && new_name != nullptr,
                "object field-name replacement lookup keys should allocate");
    TEST_ASSERT(vj_rt_object_get_field_by_name(object, old_name) == 0,
                "replaced object field name should no longer resolve");
    TEST_ASSERT(vj_rt_object_get_field_by_name(object, new_name) == 42,
                "replacement object field name should resolve the existing value");

    vj_native_runtime_cleanup();
    free(old_name);
    free(new_name);
}

static void test_native_runtime_static_object_field_name(void) {
    vj_native_runtime_cleanup();
    int64_t const object = vj_rt_object_new_typed(1, 901);
    TEST_ASSERT(object != 0, "static field name object should allocate");
    TEST_ASSERT(vj_rt_object_set_static_field_name(object, 0, "staticName") == object,
                "static field name setter should keep object handle");
    VjNativeString* const name = vj_rt_object_get_field_name(object, 0);
    TEST_ASSERT(name != nullptr && std::strcmp(name->chars, "staticName") == 0,
                "static field name should be readable");
    free(name);
    vj_rt_object_set_field(object, 0, 7);
    TEST_ASSERT(vj_rt_object_field_count(object) == 1,
                "static field name object should retain its shape");
    vj_native_runtime_cleanup();
}

static void test_native_runtime_object_field_name_after_growth(void) {
    vj_native_runtime_cleanup();
    int64_t const object = vj_rt_object_new_typed(0, 0);
    TEST_ASSERT(object != 0, "grown object field-name object should allocate");

    vj_rt_object_set_field(object, 3, 84);
    vj_rt_object_set_field_name(object, 3, "grownName");
    VjNativeString* name = vj_string_from_bytes("grownName", 9);
    TEST_ASSERT(name != nullptr, "grown object field-name lookup key should allocate");
    TEST_ASSERT(vj_rt_object_get_field_by_name(object, name) == 84,
                "grown object field name should resolve after parallel storage growth");

    vj_native_runtime_cleanup();
    free(name);
}

static void test_native_runtime_object_json_set_nested_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const nested = vj_rt_object_new(1);
    int64_t const holder = vj_rt_object_new(1);
    VjNativeString* key = vj_string_from_bytes("nested", 6);

    TEST_ASSERT(env != nullptr && nested != 0 && holder != 0 && key != nullptr,
                "raw object JSON setter ownership inputs should allocate");
    vj_rt_object_set_field_name(holder, 0, "nested");
    vj_rt_object_set_field(nested, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested object should initially own its closure");
    TEST_ASSERT(vj_builtin_json_object_set_value(holder, key, nested),
                "raw object JSON setter should store nested aggregate");
    vj_rt_object_set_field(nested, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "raw object JSON setter should retain nested aggregate ownership");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "raw object JSON setter cleanup should release nested closure ownership");
    free(key);
}

static void test_native_runtime_json_sidecar_closure_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    TEST_ASSERT(env != nullptr, "JSON sidecar closure environment should allocate");
    int64_t const object = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    TEST_ASSERT(object != 0 && key != nullptr, "JSON sidecar object and key should allocate");

    bool const stored = vj_builtin_json_object_set_value(object, key, (int64_t)(uintptr_t)env);
    TEST_ASSERT(stored, "JSON sidecar should store a non-serializable closure value");
    vj_closure_release(env);
    int64_t const read_value = vj_builtin_json_object_get_value(object, key);
    TEST_ASSERT(read_value != 0, "JSON sidecar read should return the closure");

        vj_native_runtime_release_returned_value(read_value);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "JSON sidecar cleanup should preserve the returned closure reference");

    vj_closure_release(reinterpret_cast<void*>((uintptr_t)read_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final JSON sidecar read release should reclaim the closure");
    free(key);
}

static void test_native_runtime_json_sidecar_serializable_clone_merge(void) {
    vj_native_runtime_cleanup();

    VjNativeString* answer_key = vj_string_from_bytes("answer", 6);
    VjNativeString* other_key = vj_string_from_bytes("other", 5);
    VjNativeString* answer_text = vj_string_from_bytes("42", 2);
    VjNativeString* override_text = vj_string_from_bytes("{\"other\":7}", 11);
    int64_t const object = vj_builtin_json_object_new_value();
    int64_t const answer = vj_builtin_json_parse_value(answer_text);
    int64_t const override_value = vj_builtin_json_parse_value(override_text);

    TEST_ASSERT(object != 0 && answer != 0 && override_value != 0,
                "JSON sidecar clone/merge inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(object, answer_key, answer),
                "serializable JSON sidecar value should be stored");

    int64_t const cloned = vj_builtin_json_clone_value(object);
    int64_t const merged = vj_builtin_json_merge_value(object, override_value);
    VjNativeString* cloned_answer = vj_builtin_json_stringify_value(
        vj_builtin_json_object_get_value(cloned, answer_key));
    VjNativeString* merged_answer = vj_builtin_json_stringify_value(
        vj_builtin_json_object_get_value(merged, answer_key));
    VjNativeString* merged_other = vj_builtin_json_stringify_value(
        vj_builtin_json_object_get_value(merged, other_key));

    TEST_ASSERT(std::memcmp(vj_native_string_data(cloned_answer), "42", 2) == 0,
                "JSON clone should fold serializable sidecar values into the JSON tree");
    TEST_ASSERT(std::memcmp(vj_native_string_data(merged_answer), "42", 2) == 0,
                "JSON merge should preserve serializable base sidecar values");
    TEST_ASSERT(std::memcmp(vj_native_string_data(merged_other), "7", 1) == 0,
                "JSON merge should include override JSON values");

    free(answer_key);
    free(other_key);
    free(answer_text);
    free(override_text);
    free(cloned_answer);
    free(merged_answer);
    free(merged_other);
    vj_native_runtime_release_returned_value(cloned);
    vj_native_runtime_release_returned_value(merged);
    vj_native_runtime_release_returned_value(answer);
    vj_native_runtime_release_returned_value(override_value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_sidecar_nested_aggregate_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const nested = vj_rt_object_new(1);
    VjNativeString* nested_key = vj_string_from_bytes("nested", 6);
    int64_t const outer = vj_builtin_json_object_new_value();
    int64_t const nested_value = vj_box_any_value_bits(nested);

    TEST_ASSERT(env != nullptr && nested != 0 && outer != 0,
                "nested JSON sidecar lifecycle inputs should allocate");
    vj_rt_object_set_field_name(nested, 0, "handler");
    vj_rt_object_set_field(nested, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested aggregate field should retain its closure owner");
    TEST_ASSERT(nested_value != 0 &&
                    vj_builtin_json_object_set_value(outer, nested_key, nested_value),
                "nested closure aggregate should be stored as a JSON sidecar");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "JSON sidecar insertion should preserve the nested aggregate closure");
    vj_rt_object_set_field(nested, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "JSON sidecar should retain closures inside nested aggregates");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested JSON sidecar cleanup should release recursive closure ownership");
    free(nested_key);
}

static void test_native_runtime_dynamic_object_nested_json_field_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const wrapper = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    int64_t const holder = vj_rt_object_new(1);

    TEST_ASSERT(env != nullptr && wrapper != 0 && key != nullptr && holder != 0,
                "dynamic object nested JSON lifecycle inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, (int64_t)(uintptr_t)env),
                "nested JSON wrapper should retain its closure sidecar");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested JSON wrapper should own the closure after source release");

    vj_rt_object_set_field(holder, 0, wrapper);
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, 0),
                "nested JSON sidecar replacement should succeed");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "dynamic object field should retain nested JSON closure ownership");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "dynamic object nested JSON cleanup should release closure ownership");
    free(key);
}

static void test_native_runtime_tagged_any_dynamic_object_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const nested = vj_rt_object_new(1);
    int64_t const outer = vj_array_new();

    TEST_ASSERT(env != nullptr && nested != 0 && outer != 0,
                "tagged any dynamic object lifecycle inputs should allocate");
    vj_rt_object_set_field(nested, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "tagged any nested object should initially own its closure");

    const uint64_t qnan = 0x7FF8000000000000ULL;
    const uint64_t tag_int = 2ULL << 48;
    const uint64_t payload_mask = 0x0000FFFFFFFFFFFFULL;
    int64_t const tagged_object =
        (int64_t)(qnan | tag_int | ((uint64_t)(uintptr_t)nested & payload_mask));
    vj_array_push(outer, tagged_object);
    vj_rt_object_set_field(nested, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "tagged any aggregate storage should retain nested closure ownership");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "tagged any object cleanup should release nested closure ownership");
}

static void test_native_runtime_tagged_any_dynamic_object_json_conversion(void) {
    vj_native_runtime_cleanup();
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(object != 0, "tagged any JSON conversion object should allocate");
    vj_rt_object_set_field_name(object, 0, "value");
    vj_rt_object_set_field(object, 0, 42);

    const uint64_t qnan = 0x7FF8000000000000ULL;
    const uint64_t tag_int = 2ULL << 48;
    const uint64_t payload_mask = 0x0000FFFFFFFFFFFFULL;
    int64_t const tagged_object =
        (int64_t)(qnan | tag_int | ((uint64_t)(uintptr_t)object & payload_mask));
    VjNativeString* rendered = vj_builtin_json_stringify_value(tagged_object);
    TEST_ASSERT(rendered != nullptr && vj_native_string_length(rendered) == 12 &&
                    std::memcmp(vj_native_string_data(rendered), "{\"value\":42}", 12) == 0,
                "tagged any dynamic object should serialize as an object");
    free(rendered);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_tagged_any_dynamic_object_text_conversion(void) {
    vj_native_runtime_cleanup();
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(object != 0, "tagged any text conversion object should allocate");

    const uint64_t qnan = 0x7FF8000000000000ULL;
    const uint64_t tag_int = 2ULL << 48;
    const uint64_t payload_mask = 0x0000FFFFFFFFFFFFULL;
    int64_t const tagged_object =
        (int64_t)(qnan | tag_int | ((uint64_t)(uintptr_t)object & payload_mask));
    VjNativeString* rendered = vj_string_callable_name(tagged_object);
    TEST_ASSERT(rendered != nullptr && vj_native_string_length(rendered) == 8 &&
                    std::memcmp(vj_native_string_data(rendered), "<object>", 8) == 0,
                "tagged any dynamic object should stringify as an object");
    free(rendered);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_tagged_callable_object_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    TEST_ASSERT(env != nullptr && object != 0 && key != nullptr,
                "tagged callable object escape inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(vj_builtin_json_object_set_value(object, key, tagged),
                "tagged callable object should store the callable");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "tagged callable object should retain its closure after source release");

    int64_t const escaped = vj_builtin_json_object_get_value(object, key);
    TEST_ASSERT(escaped == tagged,
                "tagged callable object should preserve the escaped alias");
    TEST_ASSERT(vj_builtin_json_object_remove_value(object, key),
                "tagged callable object source field should be removable");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "object field removal should preserve the escaped callable alias");

    free(key);
        vj_native_runtime_release_returned_value(escaped);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "object cleanup should preserve the independently escaped alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final escaped object alias release should reclaim the closure environment");
}

static void test_native_runtime_tagged_callable_object_multiple_alias_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_builtin_json_object_new_value();
    VjNativeString* first_key = vj_string_from_bytes("first", 5);
    VjNativeString* second_key = vj_string_from_bytes("second", 6);
    TEST_ASSERT(env != nullptr && object != 0 && first_key != nullptr && second_key != nullptr,
                "multiple tagged callable object alias inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(vj_builtin_json_object_set_value(object, first_key, tagged) &&
                    vj_builtin_json_object_set_value(object, second_key, tagged),
                "multiple tagged callable object fields should store the callable");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "multiple object fields should share one live callable environment");

    int64_t const escaped_first = vj_builtin_json_object_get_value(object, first_key);
    int64_t const escaped_second = vj_builtin_json_object_get_value(object, second_key);
    TEST_ASSERT(escaped_first == tagged && escaped_second == tagged,
                "multiple object fields should preserve both escaped aliases");
    TEST_ASSERT(vj_builtin_json_object_remove_value(object, first_key) &&
                    vj_builtin_json_object_remove_value(object, second_key),
                "multiple tagged callable source fields should be removable");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source field removal should preserve both escaped callable aliases");

    free(first_key);
    free(second_key);
        vj_native_runtime_release_returned_value(escaped_first);
    vj_native_runtime_release_returned_value(escaped_second);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "object cleanup should preserve both independent aliases");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped_first) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "releasing one object alias must not reclaim the shared environment");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped_second) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "releasing the final object alias should reclaim the environment");
}

static void test_native_runtime_nested_tagged_callable_object_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const inner = vj_builtin_json_object_new_value();
    int64_t const outer = vj_builtin_json_object_new_value();
    VjNativeString* handler_key = vj_string_from_bytes("handler", 7);
    VjNativeString* nested_key = vj_string_from_bytes("nested", 6);
    TEST_ASSERT(env != nullptr && inner != 0 && outer != 0 && handler_key != nullptr &&
                    nested_key != nullptr,
                "nested tagged callable object inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(vj_builtin_json_object_set_value(inner, handler_key, tagged),
                "nested tagged callable object should store the callable");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested object should retain its tagged callable after source release");

    int64_t const nested_tagged = vj_box_any_value_bits(inner);
    TEST_ASSERT(vj_builtin_json_object_set_value(outer, nested_key, nested_tagged),
                "outer object should retain the nested tagged object");
    int64_t const escaped_nested = vj_builtin_json_object_get_value(outer, nested_key);
    int64_t const escaped = vj_builtin_json_object_get_value(escaped_nested, handler_key);
    TEST_ASSERT(escaped_nested == nested_tagged && escaped == tagged,
                "nested object extraction should preserve the tagged callable alias");

    TEST_ASSERT(vj_builtin_json_object_remove_value(inner, handler_key),
                "nested callable source field should be removable");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested source removal should preserve the escaped callable alias");

    free(handler_key);
    free(nested_key);
        vj_native_runtime_release_returned_value(escaped_nested);
    vj_native_runtime_release_returned_value(escaped);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested object cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final nested object alias release should reclaim the environment");
}

static void test_native_runtime_deep_nested_tagged_callable_object_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const inner = vj_builtin_json_object_new_value();
    int64_t const middle = vj_builtin_json_object_new_value();
    int64_t const outer = vj_builtin_json_object_new_value();
    VjNativeString* handler_key = vj_string_from_bytes("handler", 7);
    VjNativeString* nested_key = vj_string_from_bytes("nested", 6);
    TEST_ASSERT(env != nullptr && inner != 0 && middle != 0 && outer != 0 &&
                    handler_key != nullptr && nested_key != nullptr,
                "deep nested tagged callable object inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(vj_builtin_json_object_set_value(inner, handler_key, tagged),
                "deep nested inner object should store the callable");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "deep nested inner object should retain its callable after source release");

    int64_t const nested_inner = vj_box_any_value_bits(inner);
    int64_t const nested_middle = vj_box_any_value_bits(middle);
    TEST_ASSERT(vj_builtin_json_object_set_value(middle, nested_key, nested_inner) &&
                    vj_builtin_json_object_set_value(outer, nested_key, nested_middle),
                "deep nested objects should retain each inner aggregate");
    int64_t const recovered_middle = vj_builtin_json_object_get_value(outer, nested_key);
    int64_t const recovered_inner = vj_builtin_json_object_get_value(recovered_middle, nested_key);
    int64_t const escaped = vj_builtin_json_object_get_value(recovered_inner, handler_key);
    TEST_ASSERT(recovered_middle == nested_middle && recovered_inner == nested_inner &&
                    escaped == tagged,
                "deep nested object extraction should preserve the callable alias");

    TEST_ASSERT(vj_builtin_json_object_remove_value(inner, handler_key),
                "deep nested callable source field should be removable");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "deep nested source removal should preserve the escaped callable alias");

    free(handler_key);
    free(nested_key);
        vj_native_runtime_release_returned_value(recovered_middle);
    vj_native_runtime_release_returned_value(recovered_inner);
    vj_native_runtime_release_returned_value(escaped);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "deep nested object cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final deep nested object alias release should reclaim the environment");
}

static void test_native_runtime_four_level_tagged_callable_object_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const inner = vj_builtin_json_object_new_value();
    int64_t const level2 = vj_builtin_json_object_new_value();
    int64_t const level3 = vj_builtin_json_object_new_value();
    int64_t const outer = vj_builtin_json_object_new_value();
    VjNativeString* handler_key = vj_string_from_bytes("handler", 7);
    VjNativeString* nested_key = vj_string_from_bytes("nested", 6);
    TEST_ASSERT(env != nullptr && inner != 0 && level2 != 0 && level3 != 0 && outer != 0 &&
                    handler_key != nullptr && nested_key != nullptr,
                "four-level tagged callable object inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(vj_builtin_json_object_set_value(inner, handler_key, tagged),
                "four-level inner object should store the callable");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "four-level inner object should retain its callable after source release");

    int64_t const nested_inner = vj_box_any_value_bits(inner);
    int64_t const nested_level2 = vj_box_any_value_bits(level2);
    int64_t const nested_level3 = vj_box_any_value_bits(level3);
    TEST_ASSERT(vj_builtin_json_object_set_value(level2, nested_key, nested_inner) &&
                    vj_builtin_json_object_set_value(level3, nested_key, nested_level2) &&
                    vj_builtin_json_object_set_value(outer, nested_key, nested_level3),
                "four-level objects should retain each nested aggregate");
    int64_t const recovered_level3 = vj_builtin_json_object_get_value(outer, nested_key);
    int64_t const recovered_level2 = vj_builtin_json_object_get_value(recovered_level3, nested_key);
    int64_t const recovered_inner = vj_builtin_json_object_get_value(recovered_level2, nested_key);
    int64_t const escaped = vj_builtin_json_object_get_value(recovered_inner, handler_key);
    TEST_ASSERT(recovered_level3 == nested_level3 && recovered_level2 == nested_level2 &&
                    recovered_inner == nested_inner && escaped == tagged,
                "four-level extraction should preserve the callable alias");

    TEST_ASSERT(vj_builtin_json_object_remove_value(inner, handler_key),
                "four-level callable source field should be removable");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "four-level source removal should preserve the escaped callable alias");

    free(handler_key);
    free(nested_key);
        vj_native_runtime_release_returned_value(recovered_level3);
    vj_native_runtime_release_returned_value(recovered_level2);
    vj_native_runtime_release_returned_value(recovered_inner);
    vj_native_runtime_release_returned_value(escaped);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "four-level cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final four-level alias release should reclaim the environment");
}

static void test_native_runtime_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && object != 0,
                "cyclic object callable escape inputs should allocate");

    vj_rt_object_set_field(object, 0, object);
    vj_rt_object_set_field(object, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cyclic object should retain its callable field after source release");

    int64_t const escaped = vj_rt_object_get_field(object, 1);
    TEST_ASSERT(escaped != 0,
                "cyclic object callable field should produce an escaped alias");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cyclic object cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)escaped));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final cyclic object alias release should reclaim the environment");
}

static void test_native_runtime_cyclic_object_multiple_callable_alias_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_rt_object_new_typed(3, 0);
    TEST_ASSERT(env != nullptr && object != 0,
                "cyclic object multiple callable alias inputs should allocate");

    vj_rt_object_set_field(object, 0, object);
    vj_rt_object_set_field(object, 1, (int64_t)(uintptr_t)env);
    vj_rt_object_set_field(object, 2, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cyclic object should retain both callable fields after source release");

    int64_t const first = vj_rt_object_get_field(object, 1);
    int64_t const second = vj_rt_object_get_field(object, 2);
    TEST_ASSERT(first != 0 && second != 0,
                "cyclic object callable fields should produce two escaped aliases");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cyclic object cleanup should preserve both escaped callable aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first cyclic object alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)second));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final cyclic object alias release should reclaim the environment");
}

static void test_native_runtime_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const inner = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && inner != 0,
                "two-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, inner);
    vj_rt_object_set_field(inner, 0, outer);
    vj_rt_object_set_field(inner, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "two-node cycle should retain its callable field after source release");

    int64_t const recovered_inner = vj_rt_object_get_field(outer, 0);
    int64_t const first = vj_rt_object_get_field(recovered_inner, 1);
    int64_t const second = vj_rt_object_get_field(inner, 1);
    TEST_ASSERT(recovered_inner == inner && first != 0 && second != 0,
                "two-node cycle should expose the callable through both graph paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)second));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const middle = vj_rt_object_new_typed(1, 0);
    int64_t const inner = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && middle != 0 && inner != 0,
                "three-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, middle);
    vj_rt_object_set_field(middle, 0, inner);
    vj_rt_object_set_field(inner, 0, outer);
    vj_rt_object_set_field(inner, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "three-node cycle should retain its callable field after source release");

    int64_t const recovered_middle = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_inner = vj_rt_object_get_field(recovered_middle, 0);
    int64_t const first = vj_rt_object_get_field(recovered_inner, 1);
    int64_t const second = vj_rt_object_get_field(inner, 1);
    TEST_ASSERT(recovered_middle == middle && recovered_inner == inner && first != 0 &&
                    second != 0,
                "three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)second));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const middle = vj_rt_object_new_typed(1, 0);
    int64_t const inner = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && middle != 0 && inner != 0 && leaf != 0,
                "four-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, middle);
    vj_rt_object_set_field(middle, 0, inner);
    vj_rt_object_set_field(inner, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "four-node cycle should retain its callable field after source release");

    int64_t const recovered_middle = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_inner = vj_rt_object_get_field(recovered_middle, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_inner, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const second = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_middle == middle && recovered_inner == inner &&
                    recovered_leaf == leaf && first != 0 && second != 0,
                "four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)second));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    leaf != 0,
                "five-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "five-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_leaf == leaf && first != 0 &&
                    direct != 0,
                "five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && leaf != 0,
                "six-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "six-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_leaf == leaf && first != 0 && direct != 0,
                "six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && leaf != 0,
                "seven-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seven-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_leaf == leaf && first != 0 &&
                    direct != 0,
                "seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && leaf != 0,
                "eight-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eight-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_leaf == leaf && first != 0 && direct != 0,
                "eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && leaf != 0,
                "nine-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nine-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_leaf == leaf && first != 0 &&
                    direct != 0,
                "nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ten_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    leaf != 0,
                "ten-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ten-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_leaf == leaf && first != 0 && direct != 0,
                "ten-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ten-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ten-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ten-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eleven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && leaf != 0,
                "eleven-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eleven-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_leaf == leaf && first != 0 &&
                    direct != 0,
                "eleven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eleven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eleven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eleven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twelve_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && leaf != 0,
                "twelve-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, eleventh);
    vj_rt_object_set_field(eleventh, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twelve-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_eleventh = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_eleventh, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_eleventh == eleventh &&
                    recovered_leaf == leaf && first != 0 && direct != 0,
                "twelve-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twelve-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twelve-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twelve-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const twelfth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && twelfth != 0 && leaf != 0,
                "thirteen-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, eleventh);
    vj_rt_object_set_field(eleventh, 0, twelfth);
    vj_rt_object_set_field(twelfth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirteen-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_eleventh = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const recovered_twelfth = vj_rt_object_get_field(recovered_eleventh, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_twelfth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_eleventh == eleventh &&
                    recovered_twelfth == twelfth && recovered_leaf == leaf && first != 0 &&
                    direct != 0,
                "thirteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fourteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const twelfth = vj_rt_object_new_typed(1, 0);
    int64_t const thirteenth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && twelfth != 0 && thirteenth != 0 &&
                    leaf != 0,
                "fourteen-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, eleventh);
    vj_rt_object_set_field(eleventh, 0, twelfth);
    vj_rt_object_set_field(twelfth, 0, thirteenth);
    vj_rt_object_set_field(thirteenth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fourteen-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_eleventh = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const recovered_twelfth = vj_rt_object_get_field(recovered_eleventh, 0);
    int64_t const recovered_thirteenth = vj_rt_object_get_field(recovered_twelfth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_thirteenth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_eleventh == eleventh &&
                    recovered_twelfth == twelfth && recovered_thirteenth == thirteenth &&
                    recovered_leaf == leaf && first != 0 && direct != 0,
                "fourteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fourteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fourteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fourteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const twelfth = vj_rt_object_new_typed(1, 0);
    int64_t const thirteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fourteenth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && twelfth != 0 && thirteenth != 0 &&
                    fourteenth != 0 && leaf != 0,
                "fifteen-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, eleventh);
    vj_rt_object_set_field(eleventh, 0, twelfth);
    vj_rt_object_set_field(twelfth, 0, thirteenth);
    vj_rt_object_set_field(thirteenth, 0, fourteenth);
    vj_rt_object_set_field(fourteenth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifteen-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_eleventh = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const recovered_twelfth = vj_rt_object_get_field(recovered_eleventh, 0);
    int64_t const recovered_thirteenth = vj_rt_object_get_field(recovered_twelfth, 0);
    int64_t const recovered_fourteenth = vj_rt_object_get_field(recovered_thirteenth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_fourteenth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_eleventh == eleventh &&
                    recovered_twelfth == twelfth && recovered_thirteenth == thirteenth &&
                    recovered_fourteenth == fourteenth && recovered_leaf == leaf &&
                    first != 0 && direct != 0,
                "fifteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const twelfth = vj_rt_object_new_typed(1, 0);
    int64_t const thirteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fourteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fifteenth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && twelfth != 0 && thirteenth != 0 &&
                    fourteenth != 0 && fifteenth != 0 && leaf != 0,
                "sixteen-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, eleventh);
    vj_rt_object_set_field(eleventh, 0, twelfth);
    vj_rt_object_set_field(twelfth, 0, thirteenth);
    vj_rt_object_set_field(thirteenth, 0, fourteenth);
    vj_rt_object_set_field(fourteenth, 0, fifteenth);
    vj_rt_object_set_field(fifteenth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixteen-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_eleventh = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const recovered_twelfth = vj_rt_object_get_field(recovered_eleventh, 0);
    int64_t const recovered_thirteenth = vj_rt_object_get_field(recovered_twelfth, 0);
    int64_t const recovered_fourteenth = vj_rt_object_get_field(recovered_thirteenth, 0);
    int64_t const recovered_fifteenth = vj_rt_object_get_field(recovered_fourteenth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_fifteenth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_eleventh == eleventh &&
                    recovered_twelfth == twelfth && recovered_thirteenth == thirteenth &&
                    recovered_fourteenth == fourteenth && recovered_fifteenth == fifteenth &&
                    recovered_leaf == leaf && first != 0 && direct != 0,
                "sixteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventeen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const twelfth = vj_rt_object_new_typed(1, 0);
    int64_t const thirteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fourteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fifteenth = vj_rt_object_new_typed(1, 0);
    int64_t const sixteenth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && twelfth != 0 && thirteenth != 0 &&
                    fourteenth != 0 && fifteenth != 0 && sixteenth != 0 && leaf != 0,
                "seventeen-node cyclic object callable inputs should allocate");

    vj_rt_object_set_field(outer, 0, second);
    vj_rt_object_set_field(second, 0, third);
    vj_rt_object_set_field(third, 0, fourth);
    vj_rt_object_set_field(fourth, 0, fifth);
    vj_rt_object_set_field(fifth, 0, sixth);
    vj_rt_object_set_field(sixth, 0, seventh);
    vj_rt_object_set_field(seventh, 0, eighth);
    vj_rt_object_set_field(eighth, 0, ninth);
    vj_rt_object_set_field(ninth, 0, tenth);
    vj_rt_object_set_field(tenth, 0, eleventh);
    vj_rt_object_set_field(eleventh, 0, twelfth);
    vj_rt_object_set_field(twelfth, 0, thirteenth);
    vj_rt_object_set_field(thirteenth, 0, fourteenth);
    vj_rt_object_set_field(fourteenth, 0, fifteenth);
    vj_rt_object_set_field(fifteenth, 0, sixteenth);
    vj_rt_object_set_field(sixteenth, 0, leaf);
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventeen-node cycle should retain its callable field after source release");

    int64_t const recovered_second = vj_rt_object_get_field(outer, 0);
    int64_t const recovered_third = vj_rt_object_get_field(recovered_second, 0);
    int64_t const recovered_fourth = vj_rt_object_get_field(recovered_third, 0);
    int64_t const recovered_fifth = vj_rt_object_get_field(recovered_fourth, 0);
    int64_t const recovered_sixth = vj_rt_object_get_field(recovered_fifth, 0);
    int64_t const recovered_seventh = vj_rt_object_get_field(recovered_sixth, 0);
    int64_t const recovered_eighth = vj_rt_object_get_field(recovered_seventh, 0);
    int64_t const recovered_ninth = vj_rt_object_get_field(recovered_eighth, 0);
    int64_t const recovered_tenth = vj_rt_object_get_field(recovered_ninth, 0);
    int64_t const recovered_eleventh = vj_rt_object_get_field(recovered_tenth, 0);
    int64_t const recovered_twelfth = vj_rt_object_get_field(recovered_eleventh, 0);
    int64_t const recovered_thirteenth = vj_rt_object_get_field(recovered_twelfth, 0);
    int64_t const recovered_fourteenth = vj_rt_object_get_field(recovered_thirteenth, 0);
    int64_t const recovered_fifteenth = vj_rt_object_get_field(recovered_fourteenth, 0);
    int64_t const recovered_sixteenth = vj_rt_object_get_field(recovered_fifteenth, 0);
    int64_t const recovered_leaf = vj_rt_object_get_field(recovered_sixteenth, 0);
    int64_t const first = vj_rt_object_get_field(recovered_leaf, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered_second == second && recovered_third == third &&
                    recovered_fourth == fourth && recovered_fifth == fifth &&
                    recovered_sixth == sixth && recovered_seventh == seventh &&
                    recovered_eighth == eighth && recovered_ninth == ninth &&
                    recovered_tenth == tenth && recovered_eleventh == eleventh &&
                    recovered_twelfth == twelfth && recovered_thirteenth == thirteenth &&
                    recovered_fourteenth == fourteenth && recovered_fifteenth == fifteenth &&
                    recovered_sixteenth == sixteenth && recovered_leaf == leaf &&
                    first != 0 && direct != 0,
                "seventeen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventeen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventeen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventeen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const second = vj_rt_object_new_typed(1, 0);
    int64_t const third = vj_rt_object_new_typed(1, 0);
    int64_t const fourth = vj_rt_object_new_typed(1, 0);
    int64_t const fifth = vj_rt_object_new_typed(1, 0);
    int64_t const sixth = vj_rt_object_new_typed(1, 0);
    int64_t const seventh = vj_rt_object_new_typed(1, 0);
    int64_t const eighth = vj_rt_object_new_typed(1, 0);
    int64_t const ninth = vj_rt_object_new_typed(1, 0);
    int64_t const tenth = vj_rt_object_new_typed(1, 0);
    int64_t const eleventh = vj_rt_object_new_typed(1, 0);
    int64_t const twelfth = vj_rt_object_new_typed(1, 0);
    int64_t const thirteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fourteenth = vj_rt_object_new_typed(1, 0);
    int64_t const fifteenth = vj_rt_object_new_typed(1, 0);
    int64_t const sixteenth = vj_rt_object_new_typed(1, 0);
    int64_t const seventeenth = vj_rt_object_new_typed(1, 0);
    int64_t const leaf = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0 && second != 0 && third != 0 && fourth != 0 &&
                    fifth != 0 && sixth != 0 && seventh != 0 && eighth != 0 && ninth != 0 &&
                    tenth != 0 && eleventh != 0 && twelfth != 0 && thirteenth != 0 &&
                    fourteenth != 0 && fifteenth != 0 && sixteenth != 0 && seventeenth != 0 &&
                    leaf != 0,
                "eighteen-node cyclic object callable inputs should allocate");
    int64_t const nodes[] = {outer,      second,     third,     fourth,    fifth,       sixth,
                             seventh,    eighth,     ninth,     tenth,     eleventh,    twelfth,
                             thirteenth, fourteenth, fifteenth, sixteenth, seventeenth, leaf};
    for (size_t i = 0; i + 1 < sizeof(nodes) / sizeof(nodes[0]); ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(leaf, 0, outer);
    vj_rt_object_set_field(leaf, 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 17; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(leaf, 1);
    TEST_ASSERT(recovered == leaf && first != 0 && direct != 0,
                "eighteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_nineteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[18];
    for (int i = 0; i < 17; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[17] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "nineteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 18; ++i) {
        TEST_ASSERT(nodes[i] != 0, "nineteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 17; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[17], 0, outer);
    vj_rt_object_set_field(nodes[17], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nineteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 18; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[17], 1);
    TEST_ASSERT(recovered == nodes[17] && first != 0 && direct != 0,
                "nineteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nineteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first nineteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final nineteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[19];
    for (int i = 0; i < 18; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[18] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 19; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 18; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[18], 0, outer);
    vj_rt_object_set_field(nodes[18], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 19; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[18], 1);
    TEST_ASSERT(recovered == nodes[18] && first != 0 && direct != 0,
                "twenty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[20];
    for (int i = 0; i < 19; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[19] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 20; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 19; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[19], 0, outer);
    vj_rt_object_set_field(nodes[19], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 20; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[19], 1);
    TEST_ASSERT(recovered == nodes[19] && first != 0 && direct != 0,
                "twenty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[21];
    for (int i = 0; i < 20; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[20] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 21; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 20; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[20], 0, outer);
    vj_rt_object_set_field(nodes[20], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 21; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[20], 1);
    TEST_ASSERT(recovered == nodes[20] && first != 0 && direct != 0,
                "twenty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[22];
    for (int i = 0; i < 21; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[21] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 22; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 21; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[21], 0, outer);
    vj_rt_object_set_field(nodes[21], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 22; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[21], 1);
    TEST_ASSERT(recovered == nodes[21] && first != 0 && direct != 0,
                "twenty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[23];
    for (int i = 0; i < 22; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[22] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 23; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 22; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[22], 0, outer);
    vj_rt_object_set_field(nodes[22], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 23; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[22], 1);
    TEST_ASSERT(recovered == nodes[22] && first != 0 && direct != 0,
                "twenty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[24];
    for (int i = 0; i < 23; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[23] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 24; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 23; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[23], 0, outer);
    vj_rt_object_set_field(nodes[23], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 24; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[23], 1);
    TEST_ASSERT(recovered == nodes[23] && first != 0 && direct != 0,
                "twenty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[25];
    for (int i = 0; i < 24; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[24] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 25; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 24; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[24], 0, outer);
    vj_rt_object_set_field(nodes[24], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 25; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[24], 1);
    TEST_ASSERT(recovered == nodes[24] && first != 0 && direct != 0,
                "twenty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[26];
    for (int i = 0; i < 25; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[25] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 26; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 25; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[25], 0, outer);
    vj_rt_object_set_field(nodes[25], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 26; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[25], 1);
    TEST_ASSERT(recovered == nodes[25] && first != 0 && direct != 0,
                "twenty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[27];
    for (int i = 0; i < 26; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[26] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 27; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 26; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[26], 0, outer);
    vj_rt_object_set_field(nodes[26], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 27; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[26], 1);
    TEST_ASSERT(recovered == nodes[26] && first != 0 && direct != 0,
                "twenty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_twenty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[28];
    for (int i = 0; i < 27; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[27] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "twenty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 28; ++i) {
        TEST_ASSERT(nodes[i] != 0, "twenty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 27; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[27], 0, outer);
    vj_rt_object_set_field(nodes[27], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 28; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[27], 1);
    TEST_ASSERT(recovered == nodes[27] && first != 0 && direct != 0,
                "twenty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "twenty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first twenty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final twenty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[29];
    for (int i = 0; i < 28; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[28] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 29; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 28; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[28], 0, outer);
    vj_rt_object_set_field(nodes[28], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 29; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[28], 1);
    TEST_ASSERT(recovered == nodes[28] && first != 0 && direct != 0,
                "thirty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[30];
    for (int i = 0; i < 29; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[29] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 30; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 29; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[29], 0, outer);
    vj_rt_object_set_field(nodes[29], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 30; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[29], 1);
    TEST_ASSERT(recovered == nodes[29] && first != 0 && direct != 0,
                "thirty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[31];
    for (int i = 0; i < 30; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[30] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 31; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 30; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[30], 0, outer);
    vj_rt_object_set_field(nodes[30], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 31; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[30], 1);
    TEST_ASSERT(recovered == nodes[30] && first != 0 && direct != 0,
                "thirty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[32];
    for (int i = 0; i < 31; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[31] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 32; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 31; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[31], 0, outer);
    vj_rt_object_set_field(nodes[31], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 32; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[31], 1);
    TEST_ASSERT(recovered == nodes[31] && first != 0 && direct != 0,
                "thirty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[33];
    for (int i = 0; i < 32; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[32] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 33; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 32; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[32], 0, outer);
    vj_rt_object_set_field(nodes[32], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 33; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[32], 1);
    TEST_ASSERT(recovered == nodes[32] && first != 0 && direct != 0,
                "thirty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[34];
    for (int i = 0; i < 33; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[33] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 34; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 33; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[33], 0, outer);
    vj_rt_object_set_field(nodes[33], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 34; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[33], 1);
    TEST_ASSERT(recovered == nodes[33] && first != 0 && direct != 0,
                "thirty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[35];
    for (int i = 0; i < 34; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[34] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 35; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 34; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[34], 0, outer);
    vj_rt_object_set_field(nodes[34], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 35; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[34], 1);
    TEST_ASSERT(recovered == nodes[34] && first != 0 && direct != 0,
                "thirty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[36];
    for (int i = 0; i < 35; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[35] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 36; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 35; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[35], 0, outer);
    vj_rt_object_set_field(nodes[35], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 36; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[35], 1);
    TEST_ASSERT(recovered == nodes[35] && first != 0 && direct != 0,
                "thirty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[37];
    for (int i = 0; i < 36; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[36] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 37; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 36; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[36], 0, outer);
    vj_rt_object_set_field(nodes[36], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 37; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[36], 1);
    TEST_ASSERT(recovered == nodes[36] && first != 0 && direct != 0,
                "thirty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_thirty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[38];
    for (int i = 0; i < 37; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[37] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "thirty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 38; ++i) {
        TEST_ASSERT(nodes[i] != 0, "thirty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 37; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[37], 0, outer);
    vj_rt_object_set_field(nodes[37], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 38; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[37], 1);
    TEST_ASSERT(recovered == nodes[37] && first != 0 && direct != 0,
                "thirty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "thirty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first thirty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final thirty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[39];
    for (int i = 0; i < 38; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[38] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 39; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 38; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[38], 0, outer);
    vj_rt_object_set_field(nodes[38], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 39; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[38], 1);
    TEST_ASSERT(recovered == nodes[38] && first != 0 && direct != 0,
                "forty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[40];
    for (int i = 0; i < 39; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[39] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 40; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 39; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[39], 0, outer);
    vj_rt_object_set_field(nodes[39], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 40; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[39], 1);
    TEST_ASSERT(recovered == nodes[39] && first != 0 && direct != 0,
                "forty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[41];
    for (int i = 0; i < 40; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[40] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 41; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 40; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[40], 0, outer);
    vj_rt_object_set_field(nodes[40], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 41; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[40], 1);
    TEST_ASSERT(recovered == nodes[40] && first != 0 && direct != 0,
                "forty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[42];
    for (int i = 0; i < 41; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[41] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 42; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 41; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[41], 0, outer);
    vj_rt_object_set_field(nodes[41], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 42; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[41], 1);
    TEST_ASSERT(recovered == nodes[41] && first != 0 && direct != 0,
                "forty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[43];
    for (int i = 0; i < 42; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[42] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 43; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 42; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[42], 0, outer);
    vj_rt_object_set_field(nodes[42], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 43; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[42], 1);
    TEST_ASSERT(recovered == nodes[42] && first != 0 && direct != 0,
                "forty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[44];
    for (int i = 0; i < 43; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[43] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 44; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 43; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[43], 0, outer);
    vj_rt_object_set_field(nodes[43], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 44; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[43], 1);
    TEST_ASSERT(recovered == nodes[43] && first != 0 && direct != 0,
                "forty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[45];
    for (int i = 0; i < 44; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[44] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 45; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 44; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[44], 0, outer);
    vj_rt_object_set_field(nodes[44], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 45; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[44], 1);
    TEST_ASSERT(recovered == nodes[44] && first != 0 && direct != 0,
                "forty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[46];
    for (int i = 0; i < 45; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[45] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 46; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 45; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[45], 0, outer);
    vj_rt_object_set_field(nodes[45], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 46; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[45], 1);
    TEST_ASSERT(recovered == nodes[45] && first != 0 && direct != 0,
                "forty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[47];
    for (int i = 0; i < 46; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[46] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 47; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 46; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[46], 0, outer);
    vj_rt_object_set_field(nodes[46], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 47; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[46], 1);
    TEST_ASSERT(recovered == nodes[46] && first != 0 && direct != 0,
                "forty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_forty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[48];
    for (int i = 0; i < 47; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[47] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "forty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 48; ++i) {
        TEST_ASSERT(nodes[i] != 0, "forty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 47; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[47], 0, outer);
    vj_rt_object_set_field(nodes[47], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 48; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[47], 1);
    TEST_ASSERT(recovered == nodes[47] && first != 0 && direct != 0,
                "forty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "forty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first forty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final forty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[49];
    for (int i = 0; i < 48; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[48] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 49; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 48; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[48], 0, outer);
    vj_rt_object_set_field(nodes[48], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 49; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[48], 1);
    TEST_ASSERT(recovered == nodes[48] && first != 0 && direct != 0,
                "fifty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[50];
    for (int i = 0; i < 49; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[49] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 50; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 49; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[49], 0, outer);
    vj_rt_object_set_field(nodes[49], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 50; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[49], 1);
    TEST_ASSERT(recovered == nodes[49] && first != 0 && direct != 0,
                "fifty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[51];
    for (int i = 0; i < 50; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[50] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 51; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 50; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[50], 0, outer);
    vj_rt_object_set_field(nodes[50], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 51; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[50], 1);
    TEST_ASSERT(recovered == nodes[50] && first != 0 && direct != 0,
                "fifty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[52];
    for (int i = 0; i < 51; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[51] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 52; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 51; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[51], 0, outer);
    vj_rt_object_set_field(nodes[51], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 52; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[51], 1);
    TEST_ASSERT(recovered == nodes[51] && first != 0 && direct != 0,
                "fifty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[53];
    for (int i = 0; i < 52; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[52] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 53; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 52; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[52], 0, outer);
    vj_rt_object_set_field(nodes[52], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 53; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[52], 1);
    TEST_ASSERT(recovered == nodes[52] && first != 0 && direct != 0,
                "fifty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[54];
    for (int i = 0; i < 53; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[53] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 54; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 53; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[53], 0, outer);
    vj_rt_object_set_field(nodes[53], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 54; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[53], 1);
    TEST_ASSERT(recovered == nodes[53] && first != 0 && direct != 0,
                "fifty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[55];
    for (int i = 0; i < 54; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[54] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 55; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 54; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[54], 0, outer);
    vj_rt_object_set_field(nodes[54], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 55; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[54], 1);
    TEST_ASSERT(recovered == nodes[54] && first != 0 && direct != 0,
                "fifty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[56];
    for (int i = 0; i < 55; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[55] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 56; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 55; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[55], 0, outer);
    vj_rt_object_set_field(nodes[55], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 56; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[55], 1);
    TEST_ASSERT(recovered == nodes[55] && first != 0 && direct != 0,
                "fifty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[57];
    for (int i = 0; i < 56; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[56] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 57; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 56; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[56], 0, outer);
    vj_rt_object_set_field(nodes[56], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 57; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[56], 1);
    TEST_ASSERT(recovered == nodes[56] && first != 0 && direct != 0,
                "fifty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_fifty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[58];
    for (int i = 0; i < 57; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[57] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "fifty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 58; ++i) {
        TEST_ASSERT(nodes[i] != 0, "fifty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 57; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[57], 0, outer);
    vj_rt_object_set_field(nodes[57], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 58; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[57], 1);
    TEST_ASSERT(recovered == nodes[57] && first != 0 && direct != 0,
                "fifty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "fifty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first fifty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final fifty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[59];
    for (int i = 0; i < 58; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[58] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 59; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 58; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[58], 0, outer);
    vj_rt_object_set_field(nodes[58], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 59; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[58], 1);
    TEST_ASSERT(recovered == nodes[58] && first != 0 && direct != 0,
                "sixty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[60];
    for (int i = 0; i < 59; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[59] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 60; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 59; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[59], 0, outer);
    vj_rt_object_set_field(nodes[59], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 60; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[59], 1);
    TEST_ASSERT(recovered == nodes[59] && first != 0 && direct != 0,
                "sixty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[61];
    for (int i = 0; i < 60; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[60] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 61; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 60; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[60], 0, outer);
    vj_rt_object_set_field(nodes[60], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 61; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[60], 1);
    TEST_ASSERT(recovered == nodes[60] && first != 0 && direct != 0,
                "sixty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[62];
    for (int i = 0; i < 61; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[61] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 62; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 61; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[61], 0, outer);
    vj_rt_object_set_field(nodes[61], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 62; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[61], 1);
    TEST_ASSERT(recovered == nodes[61] && first != 0 && direct != 0,
                "sixty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[63];
    for (int i = 0; i < 62; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[62] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 63; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 62; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[62], 0, outer);
    vj_rt_object_set_field(nodes[62], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 63; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[62], 1);
    TEST_ASSERT(recovered == nodes[62] && first != 0 && direct != 0,
                "sixty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[64];
    for (int i = 0; i < 63; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[63] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 64; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 63; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[63], 0, outer);
    vj_rt_object_set_field(nodes[63], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 64; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[63], 1);
    TEST_ASSERT(recovered == nodes[63] && first != 0 && direct != 0,
                "sixty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[65];
    for (int i = 0; i < 64; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[64] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 65; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 64; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[64], 0, outer);
    vj_rt_object_set_field(nodes[64], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 65; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[64], 1);
    TEST_ASSERT(recovered == nodes[64] && first != 0 && direct != 0,
                "sixty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[66];
    for (int i = 0; i < 65; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[65] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 66; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 65; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[65], 0, outer);
    vj_rt_object_set_field(nodes[65], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 66; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[65], 1);
    TEST_ASSERT(recovered == nodes[65] && first != 0 && direct != 0,
                "sixty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[67];
    for (int i = 0; i < 66; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[66] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 67; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 66; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[66], 0, outer);
    vj_rt_object_set_field(nodes[66], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 67; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[66], 1);
    TEST_ASSERT(recovered == nodes[66] && first != 0 && direct != 0,
                "sixty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_sixty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[68];
    for (int i = 0; i < 67; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[67] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "sixty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 68; ++i) {
        TEST_ASSERT(nodes[i] != 0, "sixty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 67; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[67], 0, outer);
    vj_rt_object_set_field(nodes[67], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 68; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[67], 1);
    TEST_ASSERT(recovered == nodes[67] && first != 0 && direct != 0,
                "sixty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "sixty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first sixty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final sixty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[69];
    for (int i = 0; i < 68; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[68] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 69; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 68; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[68], 0, outer);
    vj_rt_object_set_field(nodes[68], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 69; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[68], 1);
    TEST_ASSERT(recovered == nodes[68] && first != 0 && direct != 0,
                "seventy-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[70];
    for (int i = 0; i < 69; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[69] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 70; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 69; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[69], 0, outer);
    vj_rt_object_set_field(nodes[69], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 70; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[69], 1);
    TEST_ASSERT(recovered == nodes[69] && first != 0 && direct != 0,
                "seventy-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[71];
    for (int i = 0; i < 70; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[70] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 71; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 70; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[70], 0, outer);
    vj_rt_object_set_field(nodes[70], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 71; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[70], 1);
    TEST_ASSERT(recovered == nodes[70] && first != 0 && direct != 0,
                "seventy-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[72];
    for (int i = 0; i < 71; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[71] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 72; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 71; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[71], 0, outer);
    vj_rt_object_set_field(nodes[71], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 72; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[71], 1);
    TEST_ASSERT(recovered == nodes[71] && first != 0 && direct != 0,
                "seventy-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[73];
    for (int i = 0; i < 72; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[72] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 73; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 72; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[72], 0, outer);
    vj_rt_object_set_field(nodes[72], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 73; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[72], 1);
    TEST_ASSERT(recovered == nodes[72] && first != 0 && direct != 0,
                "seventy-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[74];
    for (int i = 0; i < 73; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[73] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 74; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 73; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[73], 0, outer);
    vj_rt_object_set_field(nodes[73], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 74; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[73], 1);
    TEST_ASSERT(recovered == nodes[73] && first != 0 && direct != 0,
                "seventy-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[75];
    for (int i = 0; i < 74; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[74] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 75; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 74; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[74], 0, outer);
    vj_rt_object_set_field(nodes[74], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 75; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[74], 1);
    TEST_ASSERT(recovered == nodes[74] && first != 0 && direct != 0,
                "seventy-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[76];
    for (int i = 0; i < 75; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[75] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 76; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 75; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[75], 0, outer);
    vj_rt_object_set_field(nodes[75], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 76; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[75], 1);
    TEST_ASSERT(recovered == nodes[75] && first != 0 && direct != 0,
                "seventy-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[77];
    for (int i = 0; i < 76; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[76] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 77; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 76; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[76], 0, outer);
    vj_rt_object_set_field(nodes[76], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 77; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[76], 1);
    TEST_ASSERT(recovered == nodes[76] && first != 0 && direct != 0,
                "seventy-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_seventy_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[78];
    for (int i = 0; i < 77; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[77] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "seventy-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 78; ++i) {
        TEST_ASSERT(nodes[i] != 0, "seventy-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 77; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[77], 0, outer);
    vj_rt_object_set_field(nodes[77], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 78; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[77], 1);
    TEST_ASSERT(recovered == nodes[77] && first != 0 && direct != 0,
                "seventy-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "seventy-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first seventy-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final seventy-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[79];
    for (int i = 0; i < 78; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[78] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 79; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 78; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[78], 0, outer);
    vj_rt_object_set_field(nodes[78], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 79; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[78], 1);
    TEST_ASSERT(recovered == nodes[78] && first != 0 && direct != 0,
                "eighty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[80];
    for (int i = 0; i < 79; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[79] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 80; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 79; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[79], 0, outer);
    vj_rt_object_set_field(nodes[79], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 80; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[79], 1);
    TEST_ASSERT(recovered == nodes[79] && first != 0 && direct != 0,
                "eighty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[81];
    for (int i = 0; i < 80; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[80] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 81; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 80; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[80], 0, outer);
    vj_rt_object_set_field(nodes[80], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 81; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[80], 1);
    TEST_ASSERT(recovered == nodes[80] && first != 0 && direct != 0,
                "eighty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[82];
    for (int i = 0; i < 81; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[81] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 82; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 81; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[81], 0, outer);
    vj_rt_object_set_field(nodes[81], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 82; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[81], 1);
    TEST_ASSERT(recovered == nodes[81] && first != 0 && direct != 0,
                "eighty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_dynamic_object_remove_releases_sidecar(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const wrapper = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);

    TEST_ASSERT(env != nullptr && wrapper != 0 && key != nullptr,
                "dynamic object remove sidecar inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, (int64_t)(uintptr_t)env),
                "dynamic object remove should store runtime-only sidecar");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "dynamic object sidecar should own closure before removal");

    TEST_ASSERT(vj_builtin_json_object_remove_value(wrapper, key),
                "dynamic object remove should remove runtime-only sidecar");
    int64_t const removed_value = vj_builtin_json_object_get_value(wrapper, key);
    VjNativeString* removed_json = vj_builtin_json_stringify_value(removed_value);
    TEST_ASSERT(removed_json != nullptr && vj_native_string_length(removed_json) == 4 &&
                    std::memcmp(vj_native_string_data(removed_json), "null", 4) == 0,
                "removed dynamic object sidecar should not remain readable");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "dynamic object remove should release sidecar closure ownership");

        vj_native_runtime_release_returned_value(removed_value);
    vj_native_runtime_cleanup();
    free(removed_json);
    free(key);
}

static void test_native_runtime_raw_dynamic_object_closure_replacement_transaction(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* first = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                  nullptr);
    void* replacement = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                        0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    TEST_ASSERT(first != nullptr && replacement != nullptr && object != 0 && key != nullptr,
                "raw dynamic closure replacement inputs should allocate");

    vj_rt_object_set_field_name(object, 0, "handler");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)first);
    vj_closure_release(first);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 2,
                "raw dynamic object should retain both closure owners before replacement");

    TEST_ASSERT(vj_builtin_json_object_set_value(object, key, (int64_t)(uintptr_t)replacement),
                "raw dynamic closure replacement should complete its ownership transaction");
    int64_t const current = vj_rt_object_get_field_by_name(object, key);
    TEST_ASSERT(current == (int64_t)(uintptr_t)replacement,
                "raw dynamic closure replacement should write the new field value");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)current));
    vj_closure_release(replacement);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "raw dynamic object should retain only the replacement field owner");

    TEST_ASSERT(vj_builtin_json_object_remove_value(object, key),
                "raw dynamic closure replacement should remove the final sidecar");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "raw dynamic closure replacement should release the final sidecar owner");

    free(key);
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_raw_dynamic_array_closure_replacement_transaction(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    void* first = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                  nullptr);
    void* replacement = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                        0, nullptr);
    int64_t array = vj_array_new();
    TEST_ASSERT(first != nullptr && replacement != nullptr && array != 0,
                "raw dynamic array closure replacement inputs should allocate");

    array = vj_array_push(array, (int64_t)(uintptr_t)first);
    vj_closure_release(first);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 2 &&
                    vj_native_runtime_live_dynamic_arrays() == 1,
                "raw dynamic array should retain both closure owners before replacement");

    TEST_ASSERT(vj_builtin_json_array_set_value(array, 0, (int64_t)(uintptr_t)replacement),
                "raw dynamic array closure replacement should complete its ownership transaction");
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 1,
                "raw dynamic array should remain live through closure replacement writeback");
    int64_t const current = vj_builtin_json_array_get_value(array, 0);
    TEST_ASSERT(current == (int64_t)(uintptr_t)replacement,
                "raw dynamic array closure replacement should write the new element value");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)current));
    vj_closure_release(replacement);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "raw dynamic array should retain only the replacement element owner");

    TEST_ASSERT(vj_builtin_json_array_set_value(array, 0, 0),
                "raw dynamic array closure replacement should clear the final sidecar");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "raw dynamic array closure replacement should release the final sidecar owner");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "raw dynamic array closure replacement cleanup should reclaim the array");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_dynamic_object_serializable_replacement_releases_sidecar(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const wrapper = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    VjNativeString* scalar_text = vj_string_from_bytes("42", 2);
    int64_t const scalar = scalar_text ? vj_builtin_json_parse_value(scalar_text) : 0;

    TEST_ASSERT(env != nullptr && wrapper != 0 && key != nullptr && scalar != 0,
                "dynamic object replacement inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, (int64_t)(uintptr_t)env),
                "dynamic object replacement should store runtime-only sidecar");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "dynamic object replacement should initially own the closure");

    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, scalar),
                "dynamic object replacement should migrate to JSON storage");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "serializable replacement should release the old sidecar closure");
    VjNativeString* result = vj_builtin_json_stringify_value(
        vj_builtin_json_object_get_value(wrapper, key));
    TEST_ASSERT(result != nullptr && vj_native_string_length(result) == 2 &&
                    std::memcmp(vj_native_string_data(result), "42", 2) == 0,
                "serializable replacement should remain readable from JSON storage");

    vj_native_runtime_release_returned_value(scalar);
    vj_native_runtime_cleanup();
    free(result);
    free(scalar_text);
    free(key);
}

static void test_native_runtime_dynamic_object_sidecar_growth(void) {
    vj_native_runtime_cleanup();
    int64_t const wrapper = vj_builtin_json_object_new_value();
    TEST_ASSERT(wrapper != 0, "dynamic sidecar growth object should allocate");

    VjNativeString* keys[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    for (int i = 0; i < 5; ++i) {
        char key_text[8];
        snprintf(key_text, sizeof(key_text), "k%d", i);
        keys[i] = vj_string_from_bytes(key_text, strlen(key_text));
        void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                    nullptr);
        TEST_ASSERT(keys[i] != nullptr && env != nullptr,
                    "dynamic sidecar growth entry should allocate");
        TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, keys[i],
                                                     (int64_t)(uintptr_t)env),
                    "dynamic sidecar growth entry should store closure");
        vj_closure_release(env);
    }
    int64_t const read_value = vj_builtin_json_object_get_value(wrapper, keys[4]);
    TEST_ASSERT(read_value != 0 && vj_closure_runtime_live_envs() == 5,
                "dynamic sidecar growth should preserve the fifth entry and all closures");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)read_value));

        vj_native_runtime_release_returned_value(read_value);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "dynamic sidecar growth cleanup should release all closures");
    for (VjNativeString* key : keys) free(key);
}

static void test_native_runtime_dynamic_array_nested_json_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const wrapper = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    int64_t const array = vj_array_new();

    TEST_ASSERT(env != nullptr && wrapper != 0 && key != nullptr && array != 0,
                "dynamic array nested JSON lifecycle inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, (int64_t)(uintptr_t)env),
                "array nested JSON wrapper should retain its closure sidecar");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "array nested JSON wrapper should own the closure after source release");

    vj_array_push(array, wrapper);
    int64_t const sliced = vj_array_slice(array, 0, 1);
    TEST_ASSERT(sliced != 0 && vj_closure_runtime_live_envs() == 1,
                "dynamic array slice should retain nested JSON closure ownership");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, 0),
                "array nested JSON sidecar replacement should succeed");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source array and slice should retain nested JSON closure ownership");

    int64_t const popped = vj_array_pop(array);
    TEST_ASSERT(popped != 0, "dynamic array pop should return the nested wrapper");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "array slice should retain nested JSON closure after source pop");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "dynamic array nested JSON cleanup should release closure ownership");
    free(key);
}

static void test_native_runtime_array_iterator_closure_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && array != 0,
                "array iterator closure lifecycle inputs should allocate");
    vj_array_push(array, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "array should retain the iterator closure before iteration");

    int64_t const iterator = vj_iterator_new_native(array);
    int64_t value = 0;
    TEST_ASSERT(iterator != 0 && vj_iterator_next_native(iterator, &value) && value != 0,
                "array iterator should return the closure element");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "array iterator should retain the returned closure for its caller");

    vj_iterator_close_native(iterator);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "iterator result should remain owned after array cleanup");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "iterator result release should reclaim the returned closure");
}

static void test_native_runtime_array_iterator_collection_ownership(void) {
    vj_native_runtime_cleanup();

    int64_t const array = vj_array_new();
    TEST_ASSERT(array != 0, "native iterator collection ownership array should allocate");
    vj_array_push(array, 41);
    vj_native_track_returned_value(array);

    int64_t const iterator = vj_iterator_new_native(array);
    TEST_ASSERT(iterator != 0, "native iterator collection ownership iterator should allocate");

    vj_native_runtime_release_returned_value(array);

    int64_t value = 0;
    TEST_ASSERT(vj_iterator_next_native(iterator, &value),
                "native iterator should retain its collection after returned-root release");
    TEST_ASSERT(value == 41,
                "native iterator should read from its retained collection");

    vj_iterator_close_native(iterator);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "closing the final native iterator should release its collection ownership");
}

static void test_native_runtime_tagged_callable_array_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && array != 0,
                "tagged callable array escape inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(tagged != (int64_t)(uintptr_t)env,
                "tagged callable array escape should cross an any boundary");
    vj_array_push(array, tagged);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "tagged callable array should retain its closure after source release");

    int64_t const escaped = vj_array_get_at(array, 0);
    TEST_ASSERT(escaped == tagged && vj_closure_runtime_live_envs() == 1,
                "tagged callable array extraction should retain the escaped alias");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "array cleanup should preserve the independently escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final escaped tagged callable release should reclaim the closure environment");
}

static void test_native_runtime_tagged_callable_array_multiple_alias_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && array != 0,
                "multiple tagged callable alias inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    vj_array_push(array, tagged);
    vj_array_push(array, tagged);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "multiple tagged callable array entries should share one live environment");

    int64_t const escaped0 = vj_array_get_at(array, 0);
    int64_t const escaped1 = vj_array_get_at(array, 1);
    TEST_ASSERT(escaped0 == tagged && escaped1 == tagged,
                "multiple tagged callable array entries should preserve both aliases");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source cleanup should preserve both independent callable aliases");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped0) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "releasing one callable alias must not reclaim the shared environment");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped1) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "releasing the final callable alias should reclaim the shared environment");
}

static void test_native_runtime_nested_tagged_callable_array_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const inner = vj_array_new();
    int64_t const outer = vj_array_new();
    TEST_ASSERT(env != nullptr && inner != 0 && outer != 0,
                "nested tagged callable array inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    vj_array_push(inner, tagged);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "inner tagged callable array should retain its closure");

    vj_array_push(outer, inner);
    int64_t const recovered_inner = vj_array_get_at(outer, 0);
    int64_t const escaped = vj_array_get_at(recovered_inner, 0);
    TEST_ASSERT(escaped == tagged,
                "nested tagged callable array should preserve the escaped alias");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested aggregate cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final nested escaped alias release should reclaim the closure environment");
}

static void test_native_runtime_deep_nested_tagged_callable_array_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const inner = vj_array_new();
    int64_t const middle = vj_array_new();
    int64_t const outer = vj_array_new();
    TEST_ASSERT(env != nullptr && inner != 0 && middle != 0 && outer != 0,
                "deep nested tagged callable array inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    vj_array_push(inner, tagged);
    vj_closure_release(env);
    vj_array_push(middle, inner);
    vj_array_push(outer, middle);
    int64_t const recovered_middle = vj_array_get_at(outer, 0);
    int64_t const recovered_inner = vj_array_get_at(recovered_middle, 0);
    int64_t const escaped = vj_array_get_at(recovered_inner, 0);
    TEST_ASSERT(escaped == tagged,
                "deep nested tagged callable arrays should preserve the escaped alias");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "deep nested aggregate cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final deep nested alias release should reclaim the closure environment");
}

static void test_native_runtime_boxed_tagged_callable_array_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    VjNativeString* source = vj_string_from_bytes("[null]", 6);
    int64_t const boxed = source ? vj_builtin_json_parse_value(source) : 0;
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    TEST_ASSERT(source != nullptr && boxed != 0 && env != nullptr,
                "boxed tagged callable array inputs should allocate");

    int64_t const tagged = vj_box_any_value_bits((int64_t)(uintptr_t)env);
    TEST_ASSERT(vj_builtin_json_array_set_value(boxed, 0, tagged),
                "boxed tagged callable array should store the callable");
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "boxed tagged callable array should retain its closure");

    int64_t const escaped = vj_builtin_json_array_get_value(boxed, 0);
    TEST_ASSERT(escaped == tagged,
                "boxed tagged callable array should preserve the escaped alias");
    free(source);
    vj_native_runtime_release_returned_value(boxed);
        vj_native_runtime_release_returned_value(escaped);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "boxed array cleanup should preserve the escaped callable alias");
    vj_closure_release(reinterpret_cast<void*>(
        (uintptr_t)(static_cast<uint64_t>(escaped) & 0x0000FFFFFFFFFFFFULL)));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final boxed escaped alias release should reclaim the closure environment");
}

static void test_native_runtime_legacy_json_array_get_closure_lifecycle(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && array != 0,
                "legacy JSON array getter lifecycle inputs should allocate");
    vj_array_push(array, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    int64_t const value = vj_builtin_json_array_get_value(array, 0);
    TEST_ASSERT(value != 0 && vj_closure_runtime_live_envs() == 1,
                "legacy JSON array getter should return a retained closure");
        vj_native_runtime_release_returned_value(value);
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "legacy JSON array getter result should release after array cleanup");
}

static void test_native_runtime_json_nested_array_roundtrip(void) {
    const char* cases[] = {
        "{\"items\":[null,true,42]}",
        "[]",
        "[[],[1,2],{\"nested\":[false,-3,1.5]}]",
        "{\"items\":[{\"name\":\"escaped\\ntext\"},[]]}",
    };
    for (const char* text : cases) {
        vj_native_runtime_cleanup();
        VjNativeString* source = vj_string_from_bytes(text, std::strlen(text));
        int64_t value = vj_builtin_json_parse_value(source);
        VjNativeString* result = vj_builtin_json_stringify_value(value);
        bool matches = result && result->length == static_cast<int64_t>(std::strlen(text)) &&
                       std::memcmp(result->chars, text, std::strlen(text)) == 0;
        free(source);
        free(result);
        vj_native_runtime_release_returned_value(value);
        vj_native_runtime_cleanup();
        TEST_ASSERT(matches, "public JSON roundtrip must preserve nested arrays");
        TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0 &&
                    vj_native_runtime_live_stored_roots() == 0,
                    "JSON roundtrip fixture must release its parsed value roots");
    }
}

static void test_native_runtime_full_signed_integer_boxing(void) {
    vj_native_runtime_cleanup();
    const int64_t values[] = {0, 1, -1, -(INT64_C(1) << 47),
        (INT64_C(1) << 47) - 1, -(INT64_C(1) << 47) - 1,
        INT64_C(1) << 47, INT64_MIN, INT64_MAX, INT64_C(0x7ffa000000000001)};
    for (int64_t value : values) {
        const int64_t bits = vj::runtime::native_box_int_value_impl(value);
        VjValue tagged;
        tagged.bits = static_cast<uint64_t>(bits);
        TEST_ASSERT(vj_is_int(tagged), "every signed integer remains integer, never rounded double");
        TEST_ASSERT(vj::runtime::native_unbox_int_value_impl(bits) == value,
                    "full signed integer roundtrip is exact");
    }
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0, "integer boxes are runtime-owned");
    const auto destroyed = vj_native_runtime_request_scope_destroyed_boxed();
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "integer request scope begins");
    const int64_t temporary = vj::runtime::native_box_int_value_impl(INT64_MAX);
    TEST_ASSERT(vj::runtime::native_unbox_int_value_impl(temporary) == INT64_MAX,
                "request-local wide integer retains value");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(), "integer request scope ends");
    TEST_ASSERT(vj_native_runtime_request_scope_destroyed_boxed() == destroyed + 1,
                "request scope reclaims its wide integer exactly once");

    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "escaping integer scope begins");
    const int64_t escaped = vj::runtime::native_box_int_value_impl(INT64_MIN);
    VjNativeAsyncError* error = vj_native_async_error_create(static_cast<uint64_t>(escaped));
    TEST_ASSERT(error != nullptr, "async escape retains the wide integer");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(), "escaping integer scope ends");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 1,
                "async wide integer survives its request scope");
    TEST_ASSERT(vj::runtime::native_unbox_int_value_impl(escaped) == INT64_MIN,
                "async wide integer remains exact after scope exit");
    vj_native_async_error_release(error);
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0 &&
                    vj_native_runtime_live_async_roots() == 0,
                "last async owner reclaims its wide integer");
}

static void test_native_runtime_json_owned_serialization(void) {
    vj_native_runtime_cleanup();
    const char* text = "{\"message\":\"escaped\\ntext\",\"items\":[null,true,42]}";
    VjJsonResult parsed = vj_json_parse(text);
    TEST_ASSERT(parsed.value != nullptr, "JSON source should parse");
    int64_t value = vj::runtime::native_json_wrap_handle_impl(parsed.value);
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_builtin_json_stringify_value_owned_impl(value, &output),
                "wrapper serialization should return owned bytes");
    if (output.size() != std::strlen(text) || std::memcmp(output.data(), text, output.size()) != 0) {
        std::fprintf(stderr, "Owned JSON: %.*s (%zu bytes)\n",
                     static_cast<int>(output.size()), output.data(), output.size());
    }
    TEST_ASSERT(output.size() == std::strlen(text) &&
                std::memcmp(output.data(), text, output.size()) == 0,
                "owned bytes must preserve exact JSON and byte length");
    VjNativeString* public_result = vj_builtin_json_stringify_value(value);
    TEST_ASSERT(vj_native_string_length(public_result) == static_cast<int64_t>(output.size()) &&
                std::memcmp(vj_native_string_data(public_result), output.data(), output.size()) == 0,
                "public stringify must match owned serialization");
    free(public_result);
    vj_native_runtime_cleanup();
    TEST_ASSERT(std::memcmp(output.data(), text, output.size()) == 0,
                "serialized buffer must survive source runtime cleanup");
    int64_t number = vj::runtime::native_box_int_value_impl(42);
    TEST_ASSERT(vj::runtime::native_builtin_json_stringify_value_owned_impl(number, &output),
                "converted serialization must replace the previous owned buffer");
    TEST_ASSERT(output.size() == 2 && std::memcmp(output.data(), "42", 2) == 0,
                "converted number must serialize with exact length");
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_deferred_streaming(void) {
    vj_native_runtime_cleanup();
    int64_t const wrapper = vj_builtin_json_static_object_new();
    int64_t array = vj_array_new();
    VjNativeString* key = vj_string_from_bytes("items", 5);
    VjJsonResult nested_parsed = vj_json_parse("{\"stable\":{\"x\":1},\"message\":\"hi\"}");
    int64_t const nested_static = nested_parsed.value
        ? vj::runtime::native_json_wrap_handle_impl(nested_parsed.value)
        : 0;
    nested_parsed.value = nullptr;
    VjNativeString* nested_key = vj_string_from_bytes("nested", 6);
    TEST_ASSERT(wrapper != 0 && array != 0 && key != nullptr && nested_static != 0 &&
                    nested_key != nullptr,
                "deferred JSON streaming inputs should allocate");
    array = vj_array_push(array, 1);
    array = vj_array_push(array, 2);
    TEST_ASSERT(vj_builtin_json_static_object_set(wrapper, key, array),
                "deferred JSON streaming should retain aggregate slots");
    TEST_ASSERT(vj_builtin_json_static_object_set(wrapper, nested_key, nested_static),
                "deferred JSON streaming should retain nested static wrappers");

    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_json_stream_deferred_wrapper_impl(wrapper, &output),
                "deferred JSON streaming should produce owned bytes");
    const char* expected = "{\"items\":[1,2],\"nested\":{\"stable\":{\"x\":1},\"message\":\"hi\"}}";
    TEST_ASSERT(output.size() == std::strlen(expected) &&
                    std::memcmp(output.data(), expected, output.size()) == 0,
                "deferred JSON streaming should preserve aggregate JSON order and values");

    free(key);
    free(nested_key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_static_string_slot(void) {
    vj_native_runtime_cleanup();
    int64_t const wrapper = vj_builtin_json_static_object_new();
    VjNativeString* key = vj_string_from_bytes("message", 7);
    VjNativeString* value = vj_string_from_bytes("quoted\nvalue", 12);
    VjNativeString* null_key = vj_string_from_bytes("empty", 5);
    TEST_ASSERT(wrapper != 0 && key != nullptr && value != nullptr && null_key != nullptr,
                "static JSON string slot inputs should allocate");
    TEST_ASSERT(vj_builtin_json_static_object_set_string(wrapper, key, value),
                "static JSON string slot should accept an owned string pointer");
    TEST_ASSERT(vj_builtin_json_static_object_set_string(wrapper, null_key, nullptr),
                "static JSON string slot should preserve null values");

    free(value);
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_builtin_json_stringify_value_owned_impl(wrapper, &output),
                "static JSON string slot should serialize after source string release");
    const char* expected = "{\"message\":\"quoted\\nvalue\",\"empty\":null}";
    TEST_ASSERT(output.size() == std::strlen(expected) &&
                    std::memcmp(output.data(), expected, output.size()) == 0,
                "static JSON string slot should preserve bytes and null semantics");

    free(key);
    free(null_key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_static_int_string_slot(void) {
    vj_native_runtime_cleanup();
    int64_t const wrapper = vj_builtin_json_static_object_new();
    VjNativeString* negative_key = vj_string_from_bytes("negative", 8);
    VjNativeString* minimum_key = vj_string_from_bytes("minimum", 7);
    VjNativeString* maximum_key = vj_string_from_bytes("maximum", 7);
    TEST_ASSERT(wrapper != 0 && negative_key != nullptr && minimum_key != nullptr &&
                    maximum_key != nullptr,
                "static JSON integer-string slot inputs should allocate");
    TEST_ASSERT(vj_builtin_json_static_object_set_int_string(wrapper, negative_key, -42),
                "static JSON integer-string slot should accept negative integers");
    TEST_ASSERT(vj_builtin_json_static_object_set_int_string(
                    wrapper, minimum_key, INT64_MIN),
                "static JSON integer-string slot should accept INT64_MIN");
    TEST_ASSERT(vj_builtin_json_static_object_set_int_string(
                    wrapper, maximum_key, INT64_MAX),
                "static JSON integer-string slot should accept INT64_MAX");

    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_builtin_json_stringify_value_owned_impl(wrapper, &output),
                "static JSON integer-string slot should serialize without a VJ string value");
    const char* expected =
        "{\"negative\":\"-42\",\"minimum\":\"-9223372036854775808\","
        "\"maximum\":\"9223372036854775807\"}";
    TEST_ASSERT(output.size() == std::strlen(expected) &&
                    std::memcmp(output.data(), expected, output.size()) == 0,
                "static JSON integer-string slot should preserve exact decimal text");

    free(negative_key);
    free(minimum_key);
    free(maximum_key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_nested_scope_array_consumption(void) {
    vj_native_runtime_cleanup();
    size_t const destroyed = vj_native_runtime_request_scope_destroyed_arrays();
    size_t const consumed = vj_native_runtime_request_scope_direct_array_consumptions();
    VjNativeString* key = vj_string_from_bytes("items", 5);
    TEST_ASSERT(key != nullptr, "nested scope fixture should allocate its key");
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "outer scope begins");
    int64_t const outer = vj_array_new_sized(0);
    TEST_ASSERT(outer != 0, "outer array should allocate");
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "middle scope begins");
    int64_t const middle = vj_array_new_sized(0);
    TEST_ASSERT(middle != 0, "middle array should allocate");
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(), "inner scope begins");
    int64_t const inner = vj_array_new_sized(0);
    TEST_ASSERT(inner != 0, "inner array should allocate");
    vj::runtime::NativeJsonResponseField const children[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_array), outer},
    };
    vj::runtime::NativeJsonResponseObject const nested{children, 1};
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_array), outer},
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::nested_object),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(&nested))},
    };
    vj::runtime::NativeJsonBuffer output;
    bool const sent = vj::runtime::native_json_stream_response_fields_impl(fields, 2, &output);
    bool const inner_ended = vj::runtime::native_request_scope_end_impl();
    size_t const after_inner = vj_native_runtime_request_scope_destroyed_arrays();
    bool const middle_ended = vj::runtime::native_request_scope_end_impl();
    size_t const after_middle = vj_native_runtime_request_scope_destroyed_arrays();
    bool const outer_ended = vj::runtime::native_request_scope_end_impl();
    size_t const after_outer = vj_native_runtime_request_scope_destroyed_arrays();
    free(key);
    TEST_ASSERT(sent && inner_ended && middle_ended && outer_ended,
                "nested response and scope endings should succeed");
    TEST_ASSERT(vj_native_runtime_request_scope_direct_array_consumptions() == consumed + 1,
                "duplicate nested references should consume the outer array exactly once");
    TEST_ASSERT(after_inner == destroyed + 1,
                "consuming an outer array must preserve inner scope cleanup boundaries");
    TEST_ASSERT(after_middle == destroyed + 2 && after_outer == after_middle,
                "each remaining array must be reclaimed by its allocating scope exactly once");
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_static_array_slot(void) {
    vj_native_runtime_cleanup();
    int64_t const wrapper = vj_builtin_json_static_object_new();
    int64_t array = vj_array_new();
    VjNativeString* key = vj_string_from_bytes("items", 5);
    TEST_ASSERT(wrapper != 0 && array != 0 && key != nullptr,
                "static JSON array slot inputs should allocate");
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(1));
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(2));
    TEST_ASSERT(vj_builtin_json_static_object_set_array(wrapper, key, array),
                "static JSON array slot should accept a raw array handle");

    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_builtin_json_stringify_value_owned_impl(wrapper, &output),
                "static JSON array slot should serialize through the deferred path");
    const char* expected = "{\"items\":[1,2]}";
    TEST_ASSERT(output.size() == std::strlen(expected) &&
                    std::memcmp(output.data(), expected, output.size()) == 0,
                "static JSON array slot should preserve array values and ordering");

    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_response_fields(void) {
    vj_native_runtime_cleanup();
    int64_t array = vj_array_new();
    VjNativeString* items_key = vj_string_from_bytes("items", 5);
    VjNativeString* page_key = vj_string_from_bytes("page", 4);
    VjNativeString* note_key = vj_string_from_bytes("note", 4);
    VjNativeString* note_value = vj_string_from_bytes("quoted\"value", 12);
    int64_t const nested_object = vj_builtin_json_static_object_new();
    VjNativeString* nested_key = vj_string_from_bytes("meta", 4);
    VjNativeString* nested_name_key = vj_string_from_bytes("name", 4);
    VjNativeString* nested_name_value = vj_string_from_bytes("health", 6);
    TEST_ASSERT(array != 0 && items_key != nullptr && page_key != nullptr &&
                    note_key != nullptr && note_value != nullptr && nested_object != 0 &&
                    nested_key != nullptr && nested_name_key != nullptr &&
                    nested_name_value != nullptr &&
                    vj_builtin_json_static_object_set_string(
                        nested_object, nested_name_key, nested_name_value),
                "direct JSON response fields should allocate inputs");
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(1));
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(2));

    vj::runtime::NativeJsonResponseField const fields[] = {
        {items_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::array), array},
        {page_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::integer_string), 3},
        {note_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(note_value))},
        {nested_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::object),
         nested_object},
    };
    vj::runtime::NativeJsonBuffer output;
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(fields, 4, &output),
                "direct JSON response fields should stream owned bytes");
    const char* expected =
        "{\"items\":[1,2],\"page\":\"3\",\"note\":\"quoted\\\"value\","
        "\"meta\":{\"name\":\"health\"}}";
    TEST_ASSERT(output.size() == std::strlen(expected) &&
                    std::memcmp(output.data(), expected, output.size()) == 0,
                "direct JSON response fields should preserve order and escaping");
    char const* json_profile = std::getenv("VJ_JSON_PROFILE");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(profile.response_writer_reservations == 0,
                    "generic response arrays should retain the fallback writer path");
    }

    free(items_key);
    free(page_key);
    free(note_key);
    free(note_value);
    free(nested_key);
    free(nested_name_key);
    free(nested_name_value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_direct_response_array(void) {
    vj_native_runtime_cleanup();
    VjNativeString* const key = vj_string_from_bytes("items", 5);
    int64_t const empty_array = vj_array_new_sized(0);
    TEST_ASSERT(key != nullptr && empty_array != 0,
                "direct response-array fixture should allocate an empty array");

    vj::runtime::NativeJsonResponseField const direct_fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_array),
         empty_array},
    };
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    vj::runtime::NativeJsonBuffer direct_output;
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(
                    direct_fields, 1, &direct_output),
                "direct response-array fixture should stream an empty array");
    TEST_ASSERT(std::string(direct_output.data(), direct_output.size()) ==
                    "{\"items\":[]}",
                "direct response-array fixture should preserve empty-array JSON");

    char const* json_profile = std::getenv("VJ_JSON_PROFILE");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(profile.response_array_direct_handle_fast_paths == 1 &&
                        profile.response_array_handle_fast_paths == 0,
                    "direct response-array fixture should bypass registry lookup");
        TEST_ASSERT(profile.response_writer_reservations == 1 &&
                        profile.response_writer_capacity_growths == 0,
                    "direct response-array fixture should reserve its exact body size");
    }

    size_t const destroyed_arrays_before = vj_native_runtime_request_scope_destroyed_arrays();
    size_t const recycled_arrays_before = vj_native_runtime_request_scope_recycled_arrays();
    size_t const consumed_arrays_before =
        vj_native_runtime_request_scope_direct_array_consumptions();
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "direct response-array consume fixture should begin a request scope");
    VjNativeString* const scoped_key = vj_string_from_bytes("items", 5);
    int64_t const scoped_array = vj_array_new_sized(0);
    TEST_ASSERT(scoped_key != nullptr && scoped_array != 0,
                "direct response-array consume fixture should allocate request-local values");
    vj::runtime::NativeJsonResponseField const scoped_fields[] = {
        {scoped_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_array),
         scoped_array},
    };
    vj::runtime::NativeJsonBuffer scoped_output;
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(
                    scoped_fields, 1, &scoped_output),
                "direct response-array consume fixture should build the body");
    TEST_ASSERT(std::string(scoped_output.data(), scoped_output.size()) == "{\"items\":[]}",
                "direct response-array consume fixture should preserve the body");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                "direct response-array consume fixture should end its request scope");
    TEST_ASSERT(vj_native_runtime_request_scope_recycled_arrays() == recycled_arrays_before + 1,
                "successful direct response should recycle its request-local array immediately");
    TEST_ASSERT(vj_native_runtime_request_scope_direct_array_consumptions() ==
                    consumed_arrays_before + 1,
                "successful direct response should record its consumed request-local array");
    TEST_ASSERT(vj_native_runtime_request_scope_destroyed_arrays() == destroyed_arrays_before,
                "successful direct response should not rescan its array at request end");
    free(scoped_key);

    size_t const failed_destroyed_arrays_before =
        vj_native_runtime_request_scope_destroyed_arrays();
    size_t const failed_consumed_arrays_before =
        vj_native_runtime_request_scope_direct_array_consumptions();
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "failed direct response fixture should begin a request scope");
    VjNativeString* const failed_key = vj_string_from_bytes("items", 5);
    int64_t const failed_array = vj_array_new_sized(0);
    TEST_ASSERT(failed_key != nullptr && failed_array != 0,
                "failed direct response fixture should allocate request-local values");
    vj::runtime::NativeJsonResponseField const failed_fields[] = {
        {failed_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_array),
         failed_array},
    };
    TEST_ASSERT(!vj::runtime::native_json_stream_response_fields_owned_callback_impl(
                    failed_fields, 1, reject_native_json_response_body, nullptr),
                "failed direct response fixture should reject the body commit");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                "failed direct response fixture should end its request scope");
    TEST_ASSERT(vj_native_runtime_request_scope_direct_array_consumptions() ==
                    failed_consumed_arrays_before,
                "failed direct response should retain its array for request cleanup");
    TEST_ASSERT(vj_native_runtime_request_scope_destroyed_arrays() ==
                    failed_destroyed_arrays_before + 1,
                "failed direct response should destroy its uncommitted array at request end");
    free(failed_key);

    int64_t dynamic_array = vj_array_new();
    dynamic_array = vj_array_push(dynamic_array, vj::runtime::native_box_int_value_impl(1));
    TEST_ASSERT(dynamic_array != 0,
                "direct response-array fallback fixture should allocate a non-empty array");
    vj::runtime::NativeJsonResponseField const invalid_direct_fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_array),
         dynamic_array},
    };
    vj::runtime::NativeJsonBuffer invalid_output;
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(!vj::runtime::native_json_stream_response_fields_impl(
                    invalid_direct_fields, 1, &invalid_output) && invalid_output.size() == 0,
                "direct response-array fixture should reject a non-empty general array");

    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_nested_response_object(void) {
    vj_native_runtime_cleanup();
    VjNativeString* const outer_key = vj_string_from_bytes("post", 4);
    VjNativeString* const id_key = vj_string_from_bytes("id", 2);
    VjNativeString* const id_value = vj_string_from_bytes("42", 2);
    VjNativeString* const count_key = vj_string_from_bytes("count", 5);
    TEST_ASSERT(outer_key != nullptr && id_key != nullptr && id_value != nullptr &&
                    count_key != nullptr,
                "nested direct JSON response inputs should allocate");

    vj::runtime::NativeJsonResponseField const nested_fields[] = {
        {id_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(id_value))},
        {count_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::integer_string),
         3},
    };
    vj::runtime::NativeJsonResponseObject const nested_object{
        nested_fields, sizeof(nested_fields) / sizeof(nested_fields[0])};
    vj::runtime::NativeJsonResponseField const fields[] = {
        {outer_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::nested_object),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(&nested_object))},
    };

    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(fields, 1, &output),
                "nested direct JSON response object should stream without a wrapper");
    TEST_ASSERT(std::string(output.data(), output.size()) ==
                    "{\"post\":{\"id\":\"42\",\"count\":\"3\"}}",
                "nested direct JSON response object should preserve child ordering");

    free(outer_key);
    free(id_key);
    free(id_value);
    free(count_key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_nested_response_object_rejects_invalid_descriptor(void) {
    vj_native_runtime_cleanup();
    VjNativeString* const key = vj_string_from_bytes("post", 4);
    TEST_ASSERT(key != nullptr, "invalid nested response descriptor key should allocate");
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::nested_object), 0},
    };
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(!vj::runtime::native_json_stream_response_fields_impl(fields, 1, &output),
                "invalid nested response descriptor should be rejected");
    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_conditional_response_fields(void) {
    vj_native_runtime_cleanup();
    VjNativeString* const engine_key = vj_string_from_bytes("engine", 6);
    VjNativeString* const version_key = vj_string_from_bytes("schema_version", 14);
    VjNativeString* const connected_key = vj_string_from_bytes("connected", 9);
    VjNativeString* const missing_key = vj_string_from_bytes("missing", 7);
    VjNativeString* const engine_value = vj_string_from_bytes("sqlite", 6);
    VjNativeString* const version_value = vj_string_from_bytes("1", 1);
    TEST_ASSERT(engine_key != nullptr && version_key != nullptr &&
                    connected_key != nullptr && missing_key != nullptr &&
                    engine_value != nullptr && version_value != nullptr,
                "conditional JSON response inputs should allocate");

    vj::runtime::NativeJsonConditionalValue enabled_engine{
        1, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(engine_value))};
    vj::runtime::NativeJsonConditionalValue const disabled_version{
        0, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(version_value))};
    vj::runtime::NativeJsonConditionalValue enabled_connected{
        1, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::object),
        vj::runtime::native_box_int_value_impl(1)};
    vj::runtime::NativeJsonConditionalValue disabled_missing{
        0, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::object),
        vj::runtime::native_box_int_value_impl(2)};
    vj::runtime::NativeJsonResponseField const fields[] = {
        {engine_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::conditional_value),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(&enabled_engine))},
        {version_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::conditional_value),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(&disabled_version))},
        {connected_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::conditional_value),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(&enabled_connected))},
        {missing_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::conditional_value),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(&disabled_missing))},
    };

    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(fields, 4, &output),
                "conditional JSON response fields should stream mixed source kinds");
    TEST_ASSERT(std::string(output.data(), output.size()) ==
                    "{\"engine\":\"sqlite\",\"connected\":1}",
                "conditional JSON response fields should omit false arms without comma gaps");

    enabled_engine.condition_bits = 0;
    enabled_connected.condition_bits = 0;
    vj::runtime::NativeJsonBuffer empty_output;
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(fields, 4, &empty_output),
                "all-false conditional JSON response fields should stream an empty object");
    TEST_ASSERT(std::string(empty_output.data(), empty_output.size()) == "{}",
                "all-false conditional JSON response fields should omit every field");

    free(engine_key);
    free(version_key);
    free(connected_key);
    free(missing_key);
    free(engine_value);
    free(version_value);
    vj_native_runtime_cleanup();
}

struct NativeJsonResponseBodyProbe {
    int calls = 0;
    std::string body;
};

static bool capture_native_json_response_body(void* owner, const char* data, size_t length) {
    auto* probe = static_cast<NativeJsonResponseBodyProbe*>(owner);
    if (!probe || (!data && length != 0)) return false;
    ++probe->calls;
    probe->body.assign(data ? data : "", length);
    return true;
}

static void test_native_runtime_json_response_fields_callback(void) {
    vj_native_runtime_cleanup();
    VjNativeString* key = vj_string_from_bytes("message", 7);
    VjNativeString* value = vj_string_from_bytes("ok", 2);
    TEST_ASSERT(key != nullptr && value != nullptr,
                "JSON response body callback inputs should allocate");
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(value))},
    };
    NativeJsonResponseBodyProbe probe{};
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_callback_impl(
                    fields, 1, capture_native_json_response_body, &probe),
                "JSON response body callback should consume the completed body");
    TEST_ASSERT(probe.calls == 1 && probe.body == "{\"message\":\"ok\"}",
                "JSON response body callback should receive exact borrowed bytes once");

    free(key);
    free(value);
    vj_native_runtime_cleanup();
}

struct NativeJsonOwnedResponseBodyProbe {
    int calls = 0;
    std::string body;
};

static bool capture_native_json_owned_response_body(void* owner,
                                                    std::string&& body) {
    auto* const probe = static_cast<NativeJsonOwnedResponseBodyProbe*>(owner);
    if (!probe) return false;
    ++probe->calls;
    probe->body = std::move(body);
    return true;
}

static void test_native_runtime_json_response_fields_owned_callback(void) {
    vj_native_runtime_cleanup();
    VjNativeString* const key = vj_string_from_bytes("message", 7);
    VjNativeString* const value = vj_string_from_bytes("ok", 2);
    TEST_ASSERT(key != nullptr && value != nullptr,
                "owned JSON response body callback inputs should allocate");
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(value))},
    };
    NativeJsonOwnedResponseBodyProbe probe{};
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_owned_callback_impl(
                    fields, 1, capture_native_json_owned_response_body, &probe),
                "owned JSON response body callback should consume the body");
    TEST_ASSERT(probe.calls == 1 && probe.body == "{\"message\":\"ok\"}",
                "owned JSON response body callback should receive exact body ownership once");

    free(key);
    free(value);
    vj_native_runtime_cleanup();
}

struct NativeJsonResponseCommitProbe {
    int commits = 0;
    int32_t status = 0;
    bool apply_api_transport_headers = false;
    size_t header_size = 0;
    size_t body_size = 0;
    char headers[256]{};
    char body[512]{};
};

static bool commit_native_json_response_probe(
    void* owner, const vj::runtime::VjHttpResponseCommit* response) noexcept {
    auto* probe = static_cast<NativeJsonResponseCommitProbe*>(owner);
    if (!probe || !response || response->headers.size > sizeof(probe->headers) ||
        response->body.size > sizeof(probe->body)) {
        return false;
    }
    ++probe->commits;
    probe->status = response->status;
    probe->apply_api_transport_headers = response->apply_api_transport_headers;
    probe->header_size = response->headers.size;
    probe->body_size = response->body.size;
    std::memcpy(probe->headers, response->headers.data, response->headers.size);
    std::memcpy(probe->body, response->body.data, response->body.size);
    return true;
}

static bool commit_native_json_response_owned_probe(
    void* owner, int32_t status, vj::runtime::VjHttpBorrowedSlice content_type,
    vj::runtime::VjHttpBorrowedSlice headers,
    std::string&& body, bool apply_api_transport_headers) noexcept {
    auto* const probe = static_cast<NativeJsonResponseCommitProbe*>(owner);
    if (!probe || content_type.size > sizeof(probe->headers) ||
        headers.size > sizeof(probe->headers) - content_type.size ||
        body.size() > sizeof(probe->body)) {
        return false;
    }
    ++probe->commits;
    probe->status = status;
    probe->apply_api_transport_headers = apply_api_transport_headers;
    probe->header_size = content_type.size + headers.size;
    probe->body_size = body.size();
    std::memcpy(probe->headers, content_type.data, content_type.size);
    std::memcpy(probe->headers + content_type.size, headers.data, headers.size);
    std::memcpy(probe->body, body.data(), body.size());
    return true;
}

static void test_native_runtime_json_response_fields_with_api_headers(void) {
    vj_native_runtime_cleanup();
    NativeJsonResponseCommitProbe probe{};
    vj::runtime::VjHttpResponseSink sink{
        &probe, commit_native_json_response_probe, nullptr,
        commit_native_json_response_owned_probe};
    int64_t array = vj_array_new();
    VjNativeString* items_key = vj_string_from_bytes("items", 5);
    VjNativeString* message_key = vj_string_from_bytes("message", 7);
    VjNativeString* message_value = vj_string_from_bytes("ok", 2);
    TEST_ASSERT(array != 0 && items_key != nullptr && message_key != nullptr &&
                    message_value != nullptr,
                "API-header JSON response fields should allocate inputs");
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(1));
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(2));
    vj::runtime::NativeJsonResponseField const fields[] = {
        {items_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::array), array},
        {message_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(message_value))},
    };
    int64_t const handle = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&sink) |
                                                 vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG);
    NativeHttpDirectCapabilityScopeGuard scope(nullptr, &sink);
    TEST_ASSERT(vj::runtime::native_rt_http_response_frame_send_json_fields_with_api_headers_impl(
                    handle, fields, 2),
                "API-header JSON response fields should commit through the owned sink");
    TEST_ASSERT(probe.commits == 1 && probe.status == 200 &&
                    probe.apply_api_transport_headers,
                "API-header JSON response fields should set the transport policy on commit");
    TEST_ASSERT(std::string(probe.body, probe.body_size) ==
                    "{\"items\":[1,2],\"message\":\"ok\"}",
                "API-header JSON response fields should preserve the streamed body");
    TEST_ASSERT(std::string(probe.headers, probe.header_size) ==
                    "Content-Type: application/json\r\n",
                "API-header JSON response fields should preserve the content type");
    TEST_ASSERT(!vj::runtime::native_rt_http_response_frame_send_json_fields_with_api_headers_impl(
                    handle, fields, 2),
                "API-header JSON response fields should preserve exactly-once commit semantics");
    TEST_ASSERT(probe.commits == 1,
                "API-header JSON response fields should not invoke a second transport commit");

    free(items_key);
    free(message_key);
    free(message_value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_response_frame_reply_capability(void) {
    vj_native_runtime_cleanup();
    NativeJsonResponseCommitProbe probe{};
    vj::runtime::VjHttpResponseSink sink{
        &probe, commit_native_json_response_probe, nullptr,
        commit_native_json_response_owned_probe};
    int64_t const body = vj_builtin_json_static_object_new();
    VjNativeString* const key = vj_string_from_bytes("status", 6);
    VjNativeString* const value = vj_string_from_bytes("ok", 2);
    TEST_ASSERT(body != 0 && key != nullptr && value != nullptr &&
                    vj_builtin_json_static_object_set_string(body, key, value),
                "direct response capability should allocate a JSON body");
    int64_t const handle = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&sink) |
                                                 vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG);
    NativeHttpDirectCapabilityScopeGuard scope(nullptr, &sink);

    TEST_ASSERT(vj::runtime::native_net_response_frame_reply_json_with_api_headers_impl(
                    handle, body) == 1,
                "API-header response terminal should recognize a borrowed direct capability");
    TEST_ASSERT(probe.commits == 1 && probe.apply_api_transport_headers &&
                    std::string(probe.body, probe.body_size) == "{\"status\":\"ok\"}",
                "API-header response terminal should commit through the borrowed sink");
    TEST_ASSERT(vj::runtime::native_net_response_frame_reply_json_with_api_headers_impl(
                    handle, body) == -1 && probe.commits == 1,
                "API-header response terminal should preserve exactly-once semantics");

    free(key);
    free(value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_response_frame_identity_slots(void) {
    vj_native_runtime_cleanup();
    NativeJsonResponseCommitProbe probe{};
    vj::runtime::VjHttpResponseSink sink{
        &probe, commit_native_json_response_probe, nullptr,
        commit_native_json_response_owned_probe};
    sink.set_transport_identity(7, 42);
    int64_t const handle = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&sink) |
                                                 vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG);
    NativeHttpDirectCapabilityScopeGuard scope(nullptr, &sink);

    int64_t const server = vj::runtime::native_rt_http_response_frame_get_field_impl(
        handle, static_cast<int64_t>(vj::runtime::VjHttpResponseField::server), 0);
    int64_t const connection = vj::runtime::native_rt_http_response_frame_get_field_impl(
        handle, static_cast<int64_t>(vj::runtime::VjHttpResponseField::connection), 0);
    int64_t const status = vj::runtime::native_rt_http_response_frame_get_field_impl(
        handle, static_cast<int64_t>(vj::runtime::VjHttpResponseField::status), 0);
    TEST_ASSERT(vj::runtime::native_unbox_int_value_impl(server) == 7,
                "direct Response.server must load from the owner-local typed slot");
    TEST_ASSERT(vj::runtime::native_unbox_int_value_impl(connection) == 42,
                "direct Response.connection must load from the owner-local typed slot");
    TEST_ASSERT(vj::runtime::native_unbox_int_value_impl(status) == 200,
                "direct Response.status must remain available beside identity slots");
    TEST_ASSERT(vj::runtime::native_rt_http_response_frame_get_field_impl(
                    handle, static_cast<int64_t>(vj::runtime::VjHttpResponseField::headers), 0) ==
                    vj::runtime::native_null_bits_impl(),
                "unsupported direct Response aggregate fields must not materialize an object");
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_response_fields_with_api_headers_and_status(void) {
    vj_native_runtime_cleanup();
    NativeJsonResponseCommitProbe probe{};
    vj::runtime::VjHttpResponseSink sink{
        &probe, commit_native_json_response_probe, nullptr,
        commit_native_json_response_owned_probe};
    VjNativeString* const key = vj_string_from_bytes("error", 5);
    VjNativeString* const value = vj_string_from_bytes("database_unavailable", 20);
    TEST_ASSERT(key != nullptr && value != nullptr,
                "status JSON response fields should allocate inputs");
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(value))},
    };
    int64_t const handle = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&sink) |
                                                 vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG);
    NativeHttpDirectCapabilityScopeGuard scope(nullptr, &sink);
    TEST_ASSERT(!vj::runtime::native_rt_http_response_frame_send_json_fields_with_status_impl(
                    handle, 99, fields, 1),
                "status JSON response fields should reject an invalid status");
    TEST_ASSERT(vj::runtime::native_rt_http_response_frame_send_json_fields_with_api_headers_and_status_impl(
                    handle, 503, fields, 1),
                "status JSON response fields should commit through the owned sink");
    TEST_ASSERT(probe.commits == 1 && probe.status == 503 &&
                    probe.apply_api_transport_headers,
                "status JSON response fields should preserve status and transport policy");
    TEST_ASSERT(std::string(probe.body, probe.body_size) ==
                    "{\"error\":\"database_unavailable\"}",
                "status JSON response fields should preserve the streamed body");

    free(key);
    free(value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_response_fields_with_custom_headers(void) {
    vj_native_runtime_cleanup();
    NativeJsonResponseCommitProbe probe{};
    vj::runtime::VjHttpResponseSink sink{
        &probe, commit_native_json_response_probe, nullptr,
        commit_native_json_response_owned_probe};
    VjNativeString* const request_id_name = vj_string_from_bytes("X-Request-ID", 12);
    VjNativeString* const request_id_value = vj_string_from_bytes("req-42", 6);
    VjNativeString* const retry_after_name = vj_string_from_bytes("Retry-After", 11);
    VjNativeString* const retry_after_value = vj_string_from_bytes("7", 1);
    VjNativeString* const key = vj_string_from_bytes("error", 5);
    VjNativeString* const value = vj_string_from_bytes("rate_limited", 12);
    TEST_ASSERT(request_id_name != nullptr && request_id_value != nullptr &&
                    retry_after_name != nullptr && retry_after_value != nullptr &&
                    key != nullptr && value != nullptr,
                "custom-header JSON response fields should allocate inputs");
    vj::runtime::NativeHttpResponseHeader const headers[] = {
        {request_id_name, request_id_value},
        {retry_after_name, retry_after_value},
    };
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::string),
         static_cast<int64_t>(reinterpret_cast<uintptr_t>(value))},
    };
    int64_t const handle = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&sink) |
                                                 vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG);
    NativeHttpDirectCapabilityScopeGuard scope(nullptr, &sink);
    TEST_ASSERT(vj::runtime::native_rt_http_response_frame_send_json_fields_with_headers_and_status_impl(
                    handle, 429, headers, 2, fields, 1),
                "custom-header JSON response fields should commit through the owned sink");
    TEST_ASSERT(probe.commits == 1 && probe.status == 429 &&
                    !probe.apply_api_transport_headers,
                "custom-header JSON response fields should preserve status without API policy");
    TEST_ASSERT(std::string(probe.headers, probe.header_size) ==
                    "Content-Type: application/json\r\n"
                    "X-Request-ID: req-42\r\n"
                    "Retry-After: 7\r\n",
                "custom-header JSON response fields should preserve descriptor order");
    TEST_ASSERT(std::string(probe.body, probe.body_size) ==
                    "{\"error\":\"rate_limited\"}",
                "custom-header JSON response fields should preserve the streamed body");
    TEST_ASSERT(!vj::runtime::native_rt_http_response_frame_send_json_fields_with_headers_and_status_impl(
                    handle, 429, headers, 2, fields, 1),
                "custom-header JSON response fields should preserve exactly-once commit semantics");

    free(request_id_name);
    free(request_id_value);
    free(retry_after_name);
    free(retry_after_value);
    free(key);
    free(value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_response_fields_deep_nesting(void) {
    vj_native_runtime_cleanup();
    int64_t nested = vj_array_new();
    TEST_ASSERT(nested != 0, "deep JSON response nesting should allocate the leaf array");
    nested = vj_array_push(nested, vj::runtime::native_box_int_value_impl(7));
    for (int depth = 0; depth < 9; ++depth) {
        int64_t const parent = vj_array_new();
        TEST_ASSERT(parent != 0, "deep JSON response nesting should allocate each parent array");
        nested = vj_array_push(parent, nested);
    }

    VjNativeString* key = vj_string_from_bytes("nested", 6);
    TEST_ASSERT(key != nullptr, "deep JSON response nesting should allocate its field key");
    vj::runtime::NativeJsonResponseField const fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::array), nested},
    };
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(fields, 1, &output),
                "deep JSON response nesting should preserve the overflow cycle path");
    TEST_ASSERT(std::string(output.data(), output.size()) ==
                    "{\"nested\":[[[[[[[[[[7]]]]]]]]]]}",
                "deep JSON response nesting should preserve every nested array");

    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_typed_shape_cache(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_types_init(), "typed JSON shape cache test should initialize types");

    VjTypeFieldInfo fields[2]{};
    fields[0].name = "name";
    fields[0].type_id = vj_type_string();
    fields[0].index = 0;
    fields[1].name = "count";
    fields[1].type_id = vj_type_int();
    fields[1].index = 1;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_STRUCT;
    info.name = "NativeJsonTypedShapeCacheRow";
    info.fields = fields;
    info.field_count = 2;
    uint32_t const type_id = vj_type_register(&info);
    TEST_ASSERT(type_id != 0, "typed JSON shape cache test should register a row type");
    uint32_t const emitted_type_id = vj_user_exception_type_id(
        info.name, std::strlen(info.name));
    TEST_ASSERT(emitted_type_id != type_id,
                "typed JSON shape cache test should use the emitted canonical type ID");

    int64_t array = vj_array_new();
    TEST_ASSERT(array != 0, "typed JSON shape cache test should allocate an array");
    for (int index = 0; index < 2; ++index) {
        int64_t const values[] = {
            static_cast<int64_t>(vj_value_null().bits),
            static_cast<int64_t>(QNAN |
                                 (static_cast<uint64_t>(VJ_TAG_INT) << TAG_SHIFT) | 1),
        };
        VjNativeString* raw_strings[] = {
            vj_string_from_bytes(index == 0 ? "first" : "second",
                                 index == 0 ? 5 : 6),
            nullptr,
        };
        TEST_ASSERT(raw_strings[0] != nullptr,
                    "typed JSON shape cache test should allocate a raw string");
        array = vj_array_push_typed_fields_raw(
            array, 2, static_cast<int64_t>(emitted_type_id), values, raw_strings);
    }

    int64_t const wrapper = vj_builtin_json_static_object_new();
    VjNativeString* key = vj_string_from_bytes("items", 5);
    TEST_ASSERT(wrapper != 0 && key != nullptr &&
                    vj_builtin_json_static_object_set_array(wrapper, key, array),
                "typed JSON shape cache test should build a deferred array wrapper");

    vj::runtime::native_json_typed_shape_profile_reset_impl();
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_json_stream_deferred_wrapper_impl(wrapper, &output),
                "typed JSON shape cache test should stream the first wrapper");
    vj::runtime::NativeJsonTypedShapeProfile const first_profile =
        vj::runtime::native_json_typed_shape_profile_snapshot_impl();
    TEST_ASSERT(first_profile.cache_misses == 1 && first_profile.cache_hits == 0,
                "two rows with one type should resolve one shape before streaming");
    std::string first_output(output.data(), output.size());
    TEST_ASSERT(first_output.find("\"name\"") != std::string::npos,
                "typed JSON shape cache should use the original field metadata");

    VjNativeString* direct_key = vj_string_from_bytes("items", 5);
    vj::runtime::NativeJsonResponseField const direct_fields[] = {
        {direct_key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::array), array},
    };
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(direct_key != nullptr &&
                    vj::runtime::native_json_stream_response_fields_impl(
                        direct_fields, 1, &output),
                "typed JSON response fields should stream the typed array");
    vj::runtime::NativeJsonTypedShapeProfile const direct_profile =
        vj::runtime::native_json_typed_shape_profile_snapshot_impl();
    TEST_ASSERT(direct_profile.cache_misses == 0 && direct_profile.cache_hits == 1 &&
                    direct_profile.typed_row_layout_fast_paths == 1 &&
                    direct_profile.response_array_handle_fast_paths == 1,
                "typed-array response streaming should reuse one shape, one row layout, and one raw handle");
    TEST_ASSERT(std::string(output.data(), output.size()).find("\"second\"") != std::string::npos,
                "direct typed-array streaming should preserve every row");

    VjTypeFieldInfo updated_fields[2] = {fields[0], fields[1]};
    updated_fields[0].name = "renamed";
    VjTypeInfo updated_info = info;
    updated_info.fields = updated_fields;
    TEST_ASSERT(vj_type_update_metadata(type_id, &updated_info),
                "typed JSON shape cache test should update metadata");

    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(vj::runtime::native_json_stream_deferred_wrapper_impl(wrapper, &output),
                "typed JSON shape cache test should stream after metadata update");
    vj::runtime::NativeJsonTypedShapeProfile const updated_profile =
        vj::runtime::native_json_typed_shape_profile_snapshot_impl();
    TEST_ASSERT(updated_profile.cache_misses == 1 && updated_profile.cache_hits == 0,
                "metadata generation changes should invalidate the cached shape");
    std::string updated_output(output.data(), output.size());
    TEST_ASSERT(updated_output.find("\"renamed\"") != std::string::npos &&
                    updated_output.find("\"name\"") == std::string::npos,
                "typed JSON shape cache should not retain stale field names");

    int64_t const materialized = vj_array_get_at(array, 0);
    TEST_ASSERT(materialized != 0,
                "typed row layout invalidation test should materialize one row on demand");
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(
                    direct_fields, 1, &output),
                "typed row layout invalidation should retain the general JSON path");
    vj::runtime::NativeJsonTypedShapeProfile const invalidated_profile =
        vj::runtime::native_json_typed_shape_profile_snapshot_impl();
    TEST_ASSERT(invalidated_profile.typed_row_layout_fast_paths == 0,
                "materializing one row should invalidate the homogeneous layout fast path");
    std::string invalidated_output(output.data(), output.size());
    TEST_ASSERT(invalidated_output.find("\"renamed\"") != std::string::npos &&
                    invalidated_output.find("second") != std::string::npos,
                "invalidated typed rows should still serialize through the general path");

    free(key);
    free(direct_key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_json_value_path_array_ownership(void) {
    vj_native_runtime_cleanup();
    void* boxed_env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                      nullptr);
    VjNativeString* source = vj_string_from_bytes("[null]", 6);
    int64_t const boxed = source ? vj_builtin_json_parse_value(source) : 0;
    TEST_ASSERT(boxed_env != nullptr && source != nullptr && boxed != 0,
                "boxed JSON value path inputs should allocate");
    TEST_ASSERT(vj_builtin_json_array_set_value(boxed, 0,
                                                 (int64_t)(uintptr_t)boxed_env),
                "boxed JSON value path should store a closure");
    vj_closure_release(boxed_env);
    VjNativeString* boxed_path = vj_string_from_bytes("[0]", 3);
    int64_t const boxed_value = vj_builtin_json_get_value_path(boxed, boxed_path);
    TEST_ASSERT(boxed_value != 0 && vj_closure_runtime_live_envs() == 1,
                "boxed JSON value path should return an owned closure");
    free(source);
    free(boxed_path);
    vj_native_runtime_release_returned_value(boxed);
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)boxed_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "boxed JSON value path result should survive source cleanup");

    void* legacy_env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                       nullptr);
    int64_t const legacy = vj_array_new_sized(1);
    VjNativeString* legacy_path = vj_string_from_bytes("[0]", 3);
    TEST_ASSERT(legacy_env != nullptr && legacy != 0 && legacy_path != nullptr,
                "legacy JSON value path inputs should allocate");
    vj_array_set(legacy, 0, (int64_t)(uintptr_t)legacy_env);
    vj_closure_release(legacy_env);
    int64_t const legacy_value = vj_builtin_json_get_value_path(legacy, legacy_path);
    TEST_ASSERT(legacy_value != 0 && vj_closure_runtime_live_envs() == 1,
                "legacy JSON value path should return an owned closure");
    free(legacy_path);
    vj_native_runtime_release_returned_value(boxed);
        vj_native_runtime_release_returned_value(boxed_value);
    vj_native_runtime_release_returned_value(legacy_value);
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)legacy_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "legacy JSON value path result should survive source cleanup");
}

static void test_native_runtime_json_child_aggregate_storage_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();

    const char* json_text = "{\"nested\":{\"value\":1},\"items\":[{\"value\":2}]}";
    VjNativeString* source = vj_string_from_bytes(json_text, std::strlen(json_text));
    VjNativeString* nested_key = vj_string_from_bytes("nested", 6);
    VjNativeString* items_key = vj_string_from_bytes("items", 5);
    int64_t const parsed = source ? vj_builtin_json_parse_value(source) : 0;
    int64_t const nested = parsed ? vj_builtin_json_object_get_value(parsed, nested_key) : 0;
    int64_t const items = parsed ? vj_builtin_json_object_get_value(parsed, items_key) : 0;
    int64_t const item = items ? vj_builtin_json_array_get_value(items, 0) : 0;
    int64_t const holder = vj_rt_object_new_typed(4, 7);
    TEST_ASSERT(source != nullptr && nested_key != nullptr && items_key != nullptr &&
                    parsed != 0 && nested != 0 && items != 0 && item != 0 && holder != 0,
                "JSON child aggregate storage inputs should allocate");
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 4,
                "JSON child aggregate results should acquire returned-root owners");

    vj_rt_object_set_field(holder, 0, parsed);
    vj_rt_object_set_field(holder, 1, nested);
    vj_rt_object_set_field(holder, 2, items);
    vj_rt_object_set_field(holder, 3, item);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 0,
                "JSON child aggregate storage should transfer returned-root owners");

    free(source);
    free(nested_key);
    free(items_key);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() >= 4,
                "stored JSON child aggregates should survive source cleanup");

    vj_rt_object_set_field(holder, 0, 0);
    vj_rt_object_set_field(holder, 1, 0);
    vj_rt_object_set_field(holder, 2, 0);
    vj_rt_object_set_field(holder, 3, 0);
    vj_native_runtime_release_returned_value(parsed);
    vj_native_runtime_release_returned_value(nested);
    vj_native_runtime_release_returned_value(items);
    vj_native_runtime_release_returned_value(item);
        vj_native_runtime_release_returned_value(nested);
    vj_native_runtime_release_returned_value(items);
    vj_native_runtime_release_returned_value(item);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "clearing JSON child aggregate storage should release holders");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "clearing JSON child aggregate storage should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_json_value_path_sidecar_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    VjNativeString* path = vj_string_from_bytes("handler", 7);
    TEST_ASSERT(env != nullptr && object != 0 && key != nullptr && path != nullptr,
                "JSON value path sidecar inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(object, key, (int64_t)(uintptr_t)env),
                "JSON value path should store a runtime-only sidecar");
    vj_closure_release(env);

    int64_t const value = vj_builtin_json_get_value_path(object, path);
    TEST_ASSERT(value != 0 && vj_closure_runtime_live_envs() == 1,
                "JSON value path should return a retained runtime-only sidecar");
    free(key);
    free(path);
        vj_native_runtime_release_returned_value(value);
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "JSON value path sidecar result should survive wrapper cleanup");
}

static void test_native_runtime_json_value_path_dynamic_object_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_rt_object_new(1);
    VjNativeString* path = vj_string_from_bytes("handler", 7);
    TEST_ASSERT(env != nullptr && object != 0 && path != nullptr,
                "dynamic object value path inputs should allocate");
    vj_rt_object_set_field_name(object, 0, "handler");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    int64_t const value = vj_builtin_json_get_value_path(object, path);
    TEST_ASSERT(value != 0 && vj_closure_runtime_live_envs() == 1,
                "dynamic object value path should return a retained closure");
    free(path);
        vj_native_runtime_release_returned_value(value);
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "dynamic object value path result should survive object cleanup");
}

static void test_native_runtime_json_value_path_failed_intermediate_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const object = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    VjNativeString* path = vj_string_from_bytes("handler.missing", 15);
    TEST_ASSERT(env != nullptr && object != 0 && key != nullptr && path != nullptr,
                "failed JSON value path inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(object, key, (int64_t)(uintptr_t)env),
                "failed JSON value path should store a runtime-only sidecar");
    vj_closure_release(env);

    int64_t const value = vj_builtin_json_get_value_path(object, path);
    VjNativeString* value_type = vj_builtin_json_value_type(value);
    TEST_ASSERT(value_type != nullptr && vj_native_string_length(value_type) == 4 &&
                    std::memcmp(vj_native_string_data(value_type), "null", 4) == 0,
                "failed JSON value path should return null after a non-container intermediate");
    free(value_type);
    free(key);
    free(path);
        vj_native_runtime_release_returned_value(value);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "failed JSON value path should not retain an intermediate closure");
    if (vj_closure_runtime_live_envs() != 0) {
        vj_closure_release(env);
    }
}

static void test_native_runtime_json_value_path_nested_array_object_ownership(void) {
    vj_native_runtime_cleanup();
    VjNativeString* path = vj_string_from_bytes("[0].handler", 11);
    TEST_ASSERT(path != nullptr, "nested JSON value path should allocate its path");

    void* legacy_env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                       nullptr);
    int64_t const legacy_object = vj_rt_object_new(1);
    int64_t const legacy_array = vj_array_new_sized(1);
    TEST_ASSERT(legacy_env != nullptr && legacy_object != 0 && legacy_array != 0,
                "legacy nested JSON value path inputs should allocate");
    vj_rt_object_set_field_name(legacy_object, 0, "handler");
    vj_rt_object_set_field(legacy_object, 0, (int64_t)(uintptr_t)legacy_env);
    vj_closure_release(legacy_env);
    vj_array_set(legacy_array, 0, legacy_object);
    int64_t const legacy_value = vj_builtin_json_get_value_path(legacy_array, path);
    TEST_ASSERT(legacy_value != 0 && vj_closure_runtime_live_envs() == 1,
                "legacy nested JSON value path should return its final closure");
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)legacy_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "legacy nested JSON value path result should survive cleanup");

    void* boxed_env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                      nullptr);
    VjNativeString* source = vj_string_from_bytes("[null]", 6);
    int64_t const boxed_object = vj_rt_object_new(1);
    int64_t const boxed_array = source ? vj_builtin_json_parse_value(source) : 0;
    TEST_ASSERT(boxed_env != nullptr && source != nullptr && boxed_object != 0 &&
                    boxed_array != 0,
                "boxed nested JSON value path inputs should allocate");
    vj_rt_object_set_field_name(boxed_object, 0, "handler");
    vj_rt_object_set_field(boxed_object, 0, (int64_t)(uintptr_t)boxed_env);
    vj_closure_release(boxed_env);
    TEST_ASSERT(vj_builtin_json_array_set_value(boxed_array, 0, boxed_object),
                "boxed nested JSON value path should store its dynamic object");
    int64_t const boxed_value = vj_builtin_json_get_value_path(boxed_array, path);
    TEST_ASSERT(boxed_value != 0 && vj_closure_runtime_live_envs() == 1,
                "boxed nested JSON value path should return its final closure");
    free(source);
    free(path);
    vj_native_runtime_release_returned_value(boxed_array);
        vj_native_runtime_release_returned_value(legacy_value);
    vj_native_runtime_release_returned_value(boxed_value);
    vj_native_runtime_cleanup();
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)boxed_value));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "boxed nested JSON value path result should survive cleanup");
}

static void test_native_runtime_legacy_array_growth_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t array = vj_array_new();
    TEST_ASSERT(env != nullptr && array != 0,
                "legacy array growth ownership inputs should allocate");

    for (int i = 0; i < 9; ++i) {
        array = vj_array_push(array, (int64_t)(uintptr_t)env);
    }
    vj_closure_release(env);
    TEST_ASSERT(vj_array_len(array) == 9 && vj_closure_runtime_live_envs() == 1,
                "legacy array growth should retain every closure element");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "legacy array growth cleanup should release every closure element");
}

static void test_native_runtime_legacy_array_json_set_nested_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const nested = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);

    TEST_ASSERT(env != nullptr && nested != 0 && array != 0,
                "legacy array JSON setter ownership inputs should allocate");
    vj_rt_object_set_field(nested, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "legacy array nested object should initially own its closure");
    TEST_ASSERT(vj_builtin_json_array_set_value(array, 0, nested),
                "legacy array JSON setter should store nested aggregate");
    vj_rt_object_set_field(nested, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "legacy array JSON setter should retain nested aggregate ownership");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "legacy array JSON setter cleanup should release nested closure ownership");
}

static void test_native_runtime_boxed_array_json_set_nested_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    VjNativeString* source = vj_string_from_bytes("[null]", 6);
    int64_t const nested = vj_rt_object_new(1);
    int64_t const array = source ? vj_builtin_json_parse_value(source) : 0;

    TEST_ASSERT(env != nullptr && source != nullptr && nested != 0 && array != 0,
                "boxed array JSON setter ownership inputs should allocate");
    vj_rt_object_set_field(nested, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "boxed array nested object should initially own its closure");
    TEST_ASSERT(vj_builtin_json_array_set_value(array, 0, nested),
                "boxed array JSON setter should store nested aggregate");
    vj_rt_object_set_field(nested, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "boxed array JSON setter should retain nested aggregate ownership");

    free(source);
    vj_native_runtime_release_returned_value(array);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "boxed array JSON setter cleanup should release nested closure ownership");
}

static void test_native_runtime_json_array_push_contract(void) {
    vj_native_runtime_cleanup();
    int64_t const legacy = vj_array_new();
    VjNativeString* empty_array_text = vj_string_from_bytes("[]", 2);
    int64_t const boxed = empty_array_text ? vj_builtin_json_parse_value(empty_array_text) : 0;

    TEST_ASSERT(legacy != 0 && boxed != 0,
                "JSON array push contract inputs should allocate");
    TEST_ASSERT(vj_builtin_json_array_push_value(legacy, 7) && vj_array_len(legacy) == 1,
                "legacy JSON array push should report a real insertion");
    TEST_ASSERT(vj_builtin_json_array_push_value(boxed, 9) && vj_array_len(boxed) == 1,
                "boxed JSON array push should report a real insertion");
    TEST_ASSERT(!vj_builtin_json_array_push_value(0, 11),
                "JSON array push should reject an invalid target");
    free(empty_array_text);
    vj_native_runtime_release_returned_value(boxed);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_boxed_array_growth_ownership(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const wrapper = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    int64_t source = vj_array_new();
    TEST_ASSERT(env != nullptr && wrapper != 0 && key != nullptr && source != 0,
                "boxed array growth ownership inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, (int64_t)(uintptr_t)env),
                "boxed array growth should store the nested closure wrapper");
    vj_closure_release(env);
    source = vj_array_push(source, wrapper);
    int64_t const array = vj_builtin_json_array_slice_value(source, 0, 1);
    TEST_ASSERT(array != 0, "boxed array growth slice should allocate");

    for (int i = 0; i < 4; ++i) {
        TEST_ASSERT(vj_builtin_json_array_push_value(array, wrapper),
                    "boxed array growth should accept every nested wrapper");
    }
    TEST_ASSERT(vj_array_len(array) == 5 && vj_closure_runtime_live_envs() == 1,
                "boxed array growth should retain every closure element");
    vj_native_runtime_release_returned_value(array);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "boxed array growth cleanup should release every closure element");
    free(key);
}

static void test_native_runtime_json_array_slice_storage_ownership(void) {
    vj_native_runtime_cleanup();
    const char* json_text = "[{\"nested\":{\"value\":1}}]";
    VjNativeString* source_text = vj_string_from_bytes(json_text, std::strlen(json_text));
    int64_t const source = source_text ? vj_builtin_json_parse_value(source_text) : 0;
    int64_t const slice = source ? vj_builtin_json_array_slice_value(source, 0, 1) : 0;
    int64_t const holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(source_text != nullptr && source != 0 && slice != 0 && holder != 0,
                "JSON array slice storage inputs should allocate");
    size_t const source_boxed_count = vj_native_runtime_live_boxed_objects();
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 2,
                "JSON array slice results should acquire a returned-root owner");

    vj_rt_object_set_field(holder, 0, slice);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 1,
                "JSON array slice storage should transfer the slice returned-root owner");

    free(source_text);
    vj_native_runtime_release_returned_value(source);
    vj_native_runtime_cleanup();
    TEST_ASSERT(source_boxed_count > 0 &&
                    vj_native_runtime_live_boxed_objects() == source_boxed_count,
                "stored JSON array slice should retain its aggregate graph");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 1,
                "stored JSON array slice should retain its holder");

    vj_rt_object_set_field(holder, 0, 0);
    vj_native_runtime_release_returned_value(slice);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "clearing stored JSON array slice should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_json_object_keys_storage_ownership(void) {
    vj_native_runtime_cleanup();
    const char* json_text = "{\"alpha\":1,\"beta\":2}";
    VjNativeString* source_text = vj_string_from_bytes(json_text, std::strlen(json_text));
    int64_t const source = source_text ? vj_builtin_json_parse_value(source_text) : 0;
    int64_t const keys = source ? vj_builtin_json_object_keys_value(source) : 0;
    int64_t const holder = vj_rt_object_new_typed(1, 7);
    TEST_ASSERT(source_text != nullptr && source != 0 && keys != 0 && holder != 0,
                "JSON object keys storage inputs should allocate");
    TEST_ASSERT(vj_array_len(keys) == 2,
                "JSON object keys should materialize the expected aggregate result");
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 2,
                "JSON object keys should acquire a returned-root owner");

    vj_rt_object_set_field(holder, 0, keys);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 1,
                "JSON object keys storage should transfer the returned-root owner");

    free(source_text);
    vj_native_runtime_release_returned_value(source);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_array_len(keys) == 2,
                "stored JSON object keys should survive source cleanup");

    vj_rt_object_set_field(holder, 0, 0);
    vj_native_runtime_release_returned_value(keys);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_arrays() == 0,
                "clearing stored JSON object keys should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_json_typed_accessor_fallback_storage_ownership(void) {
    vj_native_runtime_cleanup();
    const char* json_text = "{\"name\":\"vj\"}";
    VjNativeString* source_text = vj_string_from_bytes(json_text, std::strlen(json_text));
    VjNativeString* missing_key = vj_string_from_bytes("missing", 7);
    VjNativeString* scalar_key = vj_string_from_bytes("name", 4);
    int64_t const source = source_text ? vj_builtin_json_parse_value(source_text) : 0;
    int64_t const fallback_object =
        source && missing_key ? vj_builtin_json_object_get_object(source, missing_key) : 0;
    int64_t const fallback_array =
        source && scalar_key ? vj_builtin_json_object_get_array(source, scalar_key) : 0;
    int64_t const holder = vj_rt_object_new_typed(2, 7);
    TEST_ASSERT(source_text != nullptr && missing_key != nullptr && scalar_key != nullptr &&
                    source != 0 && fallback_object != 0 && fallback_array != 0 && holder != 0,
                "typed JSON accessor fallback inputs should allocate");
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 3,
                "typed JSON accessor fallbacks should acquire returned-root owners");

    vj_rt_object_set_field(holder, 0, fallback_object);
    vj_rt_object_set_field(holder, 1, fallback_array);
    TEST_ASSERT(vj_native_runtime_live_returned_roots() == 1,
                "typed JSON accessor fallback storage should transfer returned-root owners");

    free(source_text);
    free(missing_key);
    free(scalar_key);
    vj_native_runtime_release_returned_value(source);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() >= 2,
                "stored typed JSON accessor fallbacks should survive source cleanup");

    vj_rt_object_set_field(holder, 0, 0);
    vj_rt_object_set_field(holder, 1, 0);
    vj_native_runtime_release_returned_value(fallback_object);
    vj_native_runtime_release_returned_value(fallback_array);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "clearing typed JSON accessor fallback storage should release holder");
    TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                "clearing typed JSON accessor fallbacks should permit cleanup");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_boxed_array_nested_json_lifecycle(void) {
    vj_native_runtime_cleanup();
    VjNativeString* json_text = vj_string_from_bytes("[0]", 3);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const wrapper = vj_builtin_json_object_new_value();
    VjNativeString* key = vj_string_from_bytes("handler", 7);
    int64_t const array = json_text ? vj_builtin_json_parse_value(json_text) : 0;

    TEST_ASSERT(json_text != nullptr && env != nullptr && wrapper != 0 && key != nullptr &&
                    array != 0,
                "boxed array nested JSON lifecycle inputs should allocate");
    TEST_ASSERT(vj_builtin_json_object_set_value(wrapper, key, (int64_t)(uintptr_t)env),
                "boxed array wrapper should retain its closure sidecar");
    vj_closure_release(env);
    TEST_ASSERT(vj_builtin_json_array_push_value(array, wrapper),
                "boxed array should accept the nested JSON wrapper");
    vj_array_reverse(array);
    vj_array_sort(array);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "boxed array reverse and sort should preserve closure ownership");
    int64_t const sliced = vj_array_slice(array, 1, 2);
    TEST_ASSERT(sliced != 0 && vj_array_len(sliced) == 1,
                "boxed array slice should preserve the boxed array representation");
    TEST_ASSERT(vj_builtin_json_array_set_value(array, 1, 0),
                "boxed array element replacement should succeed");
    TEST_ASSERT(vj_builtin_json_array_set_value(array, 0, 0),
                "boxed array source cleanup should release every source element");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "boxed array slice should retain closure ownership after source replacement");

    free(json_text);
    free(key);
    vj_native_runtime_release_returned_value(array);
    vj_native_runtime_release_returned_value(sliced);
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "boxed array slice cleanup should release closure ownership");
}

static void test_native_runtime_boxed_array_ordering(void) {
    vj_native_runtime_cleanup();
    VjNativeString* json_text = vj_string_from_bytes("[2,1]", 5);
    int64_t const array = json_text ? vj_builtin_json_parse_value(json_text) : 0;
    TEST_ASSERT(json_text != nullptr && array != 0,
                "boxed array ordering inputs should allocate");

    vj_array_sort(array);
    int64_t const sorted_first = vj_array_get_at(array, 0);
    int64_t const sorted_second = vj_array_get_at(array, 1);
    VjNativeString* sorted_first_text = vj_builtin_json_stringify_value(sorted_first);
    VjNativeString* sorted_second_text = vj_builtin_json_stringify_value(sorted_second);
    TEST_ASSERT(sorted_first_text != nullptr && sorted_second_text != nullptr &&
                    vj_native_string_length(sorted_first_text) == 1 &&
                    vj_native_string_length(sorted_second_text) == 1 &&
                    vj_native_string_data(sorted_first_text)[0] == '1' &&
                    vj_native_string_data(sorted_second_text)[0] == '2',
                "boxed array sort should preserve numeric order");
    free(sorted_first_text);
    free(sorted_second_text);

    vj_array_reverse(array);
    int64_t const reversed_first = vj_array_get_at(array, 0);
    int64_t const reversed_second = vj_array_get_at(array, 1);
    VjNativeString* reversed_first_text = vj_builtin_json_stringify_value(reversed_first);
    VjNativeString* reversed_second_text = vj_builtin_json_stringify_value(reversed_second);
    TEST_ASSERT(reversed_first_text != nullptr && reversed_second_text != nullptr &&
                    vj_native_string_length(reversed_first_text) == 1 &&
                    vj_native_string_length(reversed_second_text) == 1 &&
                    vj_native_string_data(reversed_first_text)[0] == '2' &&
                    vj_native_string_data(reversed_second_text)[0] == '1',
                "boxed array reverse should preserve element order");
    free(reversed_first_text);
    free(reversed_second_text);
    free(json_text);
    vj_native_runtime_release_returned_value(array);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_boxed_array_contains_json(void) {
    vj_native_runtime_cleanup();
    VjNativeString* array_text = vj_string_from_bytes("[{\"x\":1}]", 9);
    VjNativeString* equal_text = vj_string_from_bytes("{\"x\":1}", 7);
    VjNativeString* different_text = vj_string_from_bytes("{\"x\":2}", 7);
    int64_t const array = array_text ? vj_builtin_json_parse_value(array_text) : 0;
    int64_t const equal_value = equal_text ? vj_builtin_json_parse_value(equal_text) : 0;
    int64_t const different_value =
        different_text ? vj_builtin_json_parse_value(different_text) : 0;
    TEST_ASSERT(array != 0 && equal_value != 0 && different_value != 0,
                "boxed JSON contains inputs should allocate");
    TEST_ASSERT(vj_array_contains(array, equal_value) == 1,
                "boxed array contains should compare JSON values structurally");
    TEST_ASSERT(vj_array_contains(array, different_value) == 0,
                "boxed array contains should reject structurally different JSON values");
    free(array_text);
    free(equal_text);
    free(different_text);
    vj_native_runtime_release_returned_value(array);
    vj_native_runtime_release_returned_value(equal_value);
    vj_native_runtime_release_returned_value(different_value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_boxed_array_contains_nested_array(void) {
    vj_native_runtime_cleanup();
    VjNativeString* outer_text = vj_string_from_bytes("[[1,2]]", 7);
    VjNativeString* equal_text = vj_string_from_bytes("[1,2]", 5);
    VjNativeString* different_text = vj_string_from_bytes("[1,3]", 5);
    int64_t const outer = outer_text ? vj_builtin_json_parse_value(outer_text) : 0;
    int64_t const equal_value = equal_text ? vj_builtin_json_parse_value(equal_text) : 0;
    int64_t const different_value =
        different_text ? vj_builtin_json_parse_value(different_text) : 0;
    TEST_ASSERT(outer != 0 && equal_value != 0 && different_value != 0,
                "nested boxed array contains inputs should allocate");
    TEST_ASSERT(vj_array_contains(outer, equal_value) == 1,
                "boxed array contains should compare nested arrays recursively");
    TEST_ASSERT(vj_array_contains(outer, different_value) == 0,
                "boxed array contains should reject different nested arrays");
    free(outer_text);
    free(equal_text);
    free(different_text);
    vj_native_runtime_release_returned_value(outer);
    vj_native_runtime_release_returned_value(equal_value);
    vj_native_runtime_release_returned_value(different_value);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_legacy_array_contains_nested_array(void) {
    vj_native_runtime_cleanup();
    VjNativeString* one_text = vj_string_from_bytes("1", 1);
    VjNativeString* two_text = vj_string_from_bytes("2", 1);
    int64_t const one = one_text ? vj_builtin_json_parse_value(one_text) : 0;
    int64_t const two = two_text ? vj_builtin_json_parse_value(two_text) : 0;
    int64_t const outer = vj_array_new();
    int64_t const inner = vj_array_new();
    int64_t const equal_value = vj_array_new();
    int64_t const different_value = vj_array_new();
    TEST_ASSERT(one != 0 && two != 0 && outer != 0 && inner != 0 && equal_value != 0 &&
                    different_value != 0,
                "nested legacy array contains inputs should allocate");
    vj_array_push(inner, one);
    vj_array_push(inner, two);
    vj_array_push(equal_value, one);
    vj_array_push(equal_value, two);
    vj_array_push(different_value, one);
    vj_array_push(different_value, one);
    vj_array_push(outer, inner);
    TEST_ASSERT(vj_array_contains(outer, equal_value) == 1,
                "legacy array contains should compare nested arrays recursively");
    TEST_ASSERT(vj_array_contains(outer, different_value) == 0,
                "legacy array contains should reject different nested arrays");
    free(one_text);
    free(two_text);
    vj_native_runtime_release_returned_value(one);
    vj_native_runtime_release_returned_value(two);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_boxed_array_contains_legacy_nested_array(void) {
    vj_native_runtime_cleanup();
    VjNativeString* empty_text = vj_string_from_bytes("[]", 2);
    VjNativeString* one_text = vj_string_from_bytes("1", 1);
    VjNativeString* two_text = vj_string_from_bytes("2", 1);
    int64_t const outer = empty_text ? vj_builtin_json_parse_value(empty_text) : 0;
    int64_t const one = one_text ? vj_builtin_json_parse_value(one_text) : 0;
    int64_t const two = two_text ? vj_builtin_json_parse_value(two_text) : 0;
    int64_t const inner = vj_array_new();
    int64_t const equal_value = vj_array_new();
    int64_t const different_value = vj_array_new();
    TEST_ASSERT(outer != 0 && one != 0 && two != 0 && inner != 0 && equal_value != 0 &&
                    different_value != 0,
                "boxed legacy nested array contains inputs should allocate");
    vj_array_push(inner, one);
    vj_array_push(inner, two);
    vj_array_push(equal_value, one);
    vj_array_push(equal_value, two);
    vj_array_push(different_value, one);
    vj_array_push(different_value, one);
    vj_array_push(outer, inner);
    TEST_ASSERT(vj_array_contains(outer, equal_value) == 1,
                "boxed array contains should compare legacy nested handles recursively");
    TEST_ASSERT(vj_array_contains(outer, different_value) == 0,
                "boxed array contains should reject different legacy nested handles");
    free(empty_text);
    free(one_text);
    free(two_text);
    vj_native_runtime_release_returned_value(outer);
    vj_native_runtime_release_returned_value(one);
    vj_native_runtime_release_returned_value(two);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_cyclic_array_equality(void) {
    vj_native_runtime_cleanup();
    VjNativeString* one_text = vj_string_from_bytes("1", 1);
    int64_t const one = one_text ? vj_builtin_json_parse_value(one_text) : 0;

    int64_t const legacy_left = vj_array_new();
    int64_t const legacy_equal = vj_array_new();
    int64_t const legacy_different = vj_array_new();
    TEST_ASSERT(one != 0 && legacy_left != 0 && legacy_equal != 0 && legacy_different != 0,
                "cyclic legacy array equality inputs should allocate");
    vj_array_push(legacy_left, legacy_left);
    vj_array_push(legacy_equal, legacy_equal);
    vj_array_push(legacy_different, one);
    TEST_ASSERT(vj_array_contains(legacy_left, legacy_equal) == 1,
                "cyclic legacy arrays should compare without recursive overflow");
    TEST_ASSERT(vj_array_contains(legacy_left, legacy_different) == 0,
                "cyclic legacy arrays should reject a different cycle shape");

    VjNativeString* empty_text = vj_string_from_bytes("[]", 2);
    int64_t const boxed_left = empty_text ? vj_builtin_json_parse_value(empty_text) : 0;
    int64_t const boxed_equal = empty_text ? vj_builtin_json_parse_value(empty_text) : 0;
    int64_t const boxed_different = empty_text ? vj_builtin_json_parse_value(empty_text) : 0;
    TEST_ASSERT(boxed_left != 0 && boxed_equal != 0 && boxed_different != 0,
                "cyclic boxed array equality inputs should allocate");
    vj_array_push(boxed_left, boxed_left);
    vj_array_push(boxed_equal, boxed_equal);
    vj_array_push(boxed_different, one);
    TEST_ASSERT(vj_array_contains(boxed_left, boxed_equal) == 1,
                "cyclic boxed arrays should compare without recursive overflow");
    TEST_ASSERT(vj_array_contains(boxed_left, boxed_different) == 0,
                "cyclic boxed arrays should reject a different cycle shape");

    free(one_text);
    free(empty_text);
    vj_native_runtime_release_returned_value(one);
    vj_native_runtime_release_returned_value(boxed_left);
    vj_native_runtime_release_returned_value(boxed_equal);
    vj_native_runtime_release_returned_value(boxed_different);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_dynamic_object_array_equality(void) {
    vj_native_runtime_cleanup();
    VjNativeString* one_text = vj_string_from_bytes("1", 1);
    int64_t const one = one_text ? vj_builtin_json_parse_value(one_text) : 0;
    int64_t const legacy_outer = vj_array_new();
    int64_t const legacy_left = vj_rt_object_new(1);
    int64_t const legacy_equal = vj_rt_object_new(1);
    int64_t const legacy_different = vj_rt_object_new(1);
    TEST_ASSERT(one != 0 && legacy_outer != 0 && legacy_left != 0 && legacy_equal != 0 &&
                    legacy_different != 0,
                "dynamic object equality inputs should allocate");
    vj_rt_object_set_field_name(legacy_left, 0, "value");
    vj_rt_object_set_field_name(legacy_equal, 0, "value");
    vj_rt_object_set_field_name(legacy_different, 0, "value");
    vj_rt_object_set_field(legacy_left, 0, one);
    vj_rt_object_set_field(legacy_equal, 0, one);
    vj_rt_object_set_field(legacy_different, 0, 0);
    vj_array_push(legacy_outer, legacy_left);
    TEST_ASSERT(vj_array_contains(legacy_outer, legacy_equal) == 1,
                "legacy array should compare dynamic object fields structurally");
    TEST_ASSERT(vj_array_contains(legacy_outer, legacy_different) == 0,
                "legacy array should reject different dynamic object fields");

    VjNativeString* empty_text = vj_string_from_bytes("[]", 2);
    int64_t const boxed_outer = empty_text ? vj_builtin_json_parse_value(empty_text) : 0;
    vj_array_push(boxed_outer, legacy_left);
    TEST_ASSERT(vj_array_contains(boxed_outer, legacy_equal) == 1,
                "boxed array should compare embedded dynamic objects structurally");
    TEST_ASSERT(vj_array_contains(boxed_outer, legacy_different) == 0,
                "boxed array should reject different embedded dynamic objects");

    free(one_text);
    free(empty_text);
    vj_native_runtime_release_returned_value(one);
    vj_native_runtime_release_returned_value(boxed_outer);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_dynamic_object_field_matching(void) {
    vj_native_runtime_cleanup();

    VjNativeString* one_text = vj_string_from_bytes("1", 1);
    VjNativeString* two_text = vj_string_from_bytes("2", 1);
    int64_t const one = one_text ? vj_builtin_json_parse_value(one_text) : 0;
    int64_t const two = two_text ? vj_builtin_json_parse_value(two_text) : 0;
    int64_t const ordered = vj_rt_object_new(2);
    int64_t const reordered = vj_rt_object_new(2);
    int64_t const duplicate_names = vj_rt_object_new(2);
    int64_t const distinct_names = vj_rt_object_new(2);
    TEST_ASSERT(one != 0 && two != 0 && ordered != 0 && reordered != 0 &&
                    duplicate_names != 0 && distinct_names != 0,
                "dynamic object field matching setup should succeed");

    vj_rt_object_set_field_name(ordered, 0, "first");
    vj_rt_object_set_field_name(ordered, 1, "second");
    vj_rt_object_set_field(ordered, 0, one);
    vj_rt_object_set_field(ordered, 1, two);
    vj_rt_object_set_field_name(reordered, 0, "second");
    vj_rt_object_set_field_name(reordered, 1, "first");
    vj_rt_object_set_field(reordered, 0, two);
    vj_rt_object_set_field(reordered, 1, one);

    vj_rt_object_set_field_name(duplicate_names, 0, "same");
    vj_rt_object_set_field_name(duplicate_names, 1, "same");
    vj_rt_object_set_field(duplicate_names, 0, one);
    vj_rt_object_set_field(duplicate_names, 1, one);
    vj_rt_object_set_field_name(distinct_names, 0, "same");
    vj_rt_object_set_field_name(distinct_names, 1, "other");
    vj_rt_object_set_field(distinct_names, 0, one);
    vj_rt_object_set_field(distinct_names, 1, one);

    int64_t const values = vj_array_new();
    TEST_ASSERT(values != 0, "dynamic object field matching array should succeed");
    vj_array_push(values, ordered);
    TEST_ASSERT(vj_array_contains(values, reordered) == 1,
                "object equality should match named fields independent of order");
    vj_array_push(values, duplicate_names);
    TEST_ASSERT(vj_array_contains(values, distinct_names) == 0,
                "object equality must not reuse one right field for duplicate names");

    free(one_text);
    free(two_text);
    vj_native_runtime_release_returned_value(one);
    vj_native_runtime_release_returned_value(two);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_cyclic_dynamic_object_equality(void) {
    vj_native_runtime_cleanup();

    int64_t const left = vj_rt_object_new(1);
    int64_t const right = vj_rt_object_new(1);
    int64_t const different = vj_rt_object_new(1);
    TEST_ASSERT(left != 0 && right != 0 && different != 0,
                "cyclic dynamic object allocation should succeed");

    vj_rt_object_set_field_name(left, 0, "next");
    vj_rt_object_set_field_name(right, 0, "next");
    vj_rt_object_set_field_name(different, 0, "other");
    vj_rt_object_set_field(left, 0, left);
    vj_rt_object_set_field(right, 0, right);
    vj_rt_object_set_field(different, 0, different);

    int64_t const values = vj_array_new();
    TEST_ASSERT(values != 0, "cyclic object equality array allocation should succeed");
    vj_array_push(values, left);
    TEST_ASSERT(vj_array_contains(values, right) == 1,
                "isomorphic self-referential objects should compare equal");
    TEST_ASSERT(vj_array_contains(values, different) == 0,
                "self-referential objects with different fields should differ");

    vj_native_runtime_cleanup();
}

static void test_native_runtime_concat_parts(void) {
    const char bytes[] = {'A', '\0', static_cast<char>(0xff),
                          static_cast<char>(0xe4), static_cast<char>(0xb8),
                          static_cast<char>(0xad), 'Z'};
    for (bool boxed_array : {false, true}) {
        for (int64_t count : {0, 1, 16, 64, 256}) {
            vj_native_runtime_cleanup();
            TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                        "concat parts input request scope begins");
            int64_t array = vj_array_new();
            if (boxed_array) array = vj_builtin_json_array_slice_value(array, 0, 0);
            TEST_ASSERT(vj_array_is_handle(array), "concat parts needs a real array");
            VjNativeString* fragment = vj_string_from_bytes(bytes, sizeof(bytes));
            int64_t const part = vj_box_string_value(fragment);
            free(fragment);
            for (int64_t i = 0; i < count; ++i) array = vj_array_push(array, part);
            vj_l5_native_allocation_budget_set(1);
            VjNativeString* result = vj_string_concat_parts(array);
            bool const exceeded = vj_l5_native_allocation_limit_exceeded();
            VjNativeString* second = vj_string_from_bytes("", 0);
            vj_l5_native_allocation_budget_set(UINT64_MAX);
            TEST_ASSERT(result && !exceeded && !second,
                        "concat parts must consume exactly one native string allocation");
            for (int64_t i = 0; i < count; ++i)
                array = vj_array_set(array, i, vj::runtime::native_null_bits_impl());
            if (boxed_array) vj_native_runtime_release_returned_value(array);
            vj_native_runtime_release_returned_value(part);
            TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                        "concat parts input request scope ends");
            vj_native_runtime_cleanup();
            TEST_ASSERT(vj_native_runtime_live_boxed_objects() == 0,
                        "concat must not retain input strings after cleanup");
            TEST_ASSERT(result->length == count * static_cast<int64_t>(sizeof(bytes)),
                        "concat parts preserves binary length");
            TEST_ASSERT(result->chars[result->length] == '\0', "concat terminates flat storage");
            for (int64_t i = 0; i < count; ++i)
                TEST_ASSERT(std::memcmp(result->chars + i * sizeof(bytes), bytes, sizeof(bytes)) == 0,
                            "concat result owns all bytes independently of released inputs");
            free(result);
        }
    }
}

static void check_native_runtime_concat_parts_rejection(bool boxed_array) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(!vj_string_concat_parts(0), "null array is invalid");
    TEST_ASSERT(!vj_string_concat_parts(vj::runtime::native_box_int_value_impl(7)),
                "integer input is invalid");
    int64_t array = vj_array_new();
    if (boxed_array) array = vj_builtin_json_array_slice_value(array, 0, 0);
    VjNativeString* fragment = vj_string_from_bytes("x", 1);
    int64_t const part = vj_box_string_value(fragment);
    free(fragment);
    array = vj_array_push(array, part);
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(7));
    vj_l5_native_allocation_budget_set(0);
    VjNativeString* invalid = vj_string_concat_parts(array);
    bool const invalid_allocated = vj_l5_native_allocation_limit_exceeded();
    vj_l5_native_allocation_budget_set(UINT64_MAX);
    TEST_ASSERT(!invalid && !invalid_allocated, "reject types before attempting allocation");
    array = vj_array_set(array, 1, part);
    VjValue value;
    value.bits = static_cast<uint64_t>(part);
    VjString* string = vj_as_string(value);
    string->length = UINT32_MAX;
    vj_l5_native_allocation_budget_set(0);
    VjNativeString* oversized = vj_string_concat_parts(array);
    bool const overflow_allocated = vj_l5_native_allocation_limit_exceeded();
    string->length = 1;
    vj_l5_native_allocation_budget_set(UINT64_MAX);
    TEST_ASSERT(!oversized && !overflow_allocated,
                "reject uint32 length overflow before allocation or byte reads");
    vj_l5_native_allocation_budget_set(0);
    VjNativeString* denied = vj_string_concat_parts(array);
    bool const denied_allocation = vj_l5_native_allocation_limit_exceeded();
    vj_l5_native_allocation_budget_set(UINT64_MAX);
    TEST_ASSERT(!denied && denied_allocation, "valid concat respects allocation denial");
    VjNativeString* recovered = vj_string_concat_parts(array);
    TEST_ASSERT(recovered && recovered->length == 2 && std::memcmp(recovered->chars, "xx", 2) == 0,
                "allocation denial must not modify the fragments");
    free(recovered);
    if (boxed_array) vj_native_runtime_release_returned_value(array);
    vj_native_runtime_release_returned_value(part);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_concat_parts_rejection(void) {
    check_native_runtime_concat_parts_rejection(false);
    check_native_runtime_concat_parts_rejection(true);
}

static void test_native_runtime_string_binary_safety(void) {
    const char bytes[] = {'a', '\0', 'b'};
    const char needle_bytes[] = {'\0', 'b'};

    VjNativeString* value = vj_string_from_bytes(bytes, 3);
    VjNativeString* needle = vj_string_from_bytes(needle_bytes, 2);
    VjNativeString* suffix = vj_string_from_bytes("c", 1);
    VjNativeString* replacement = vj_string_from_bytes("XY", 2);

    TEST_ASSERT(vj_str_len(value) == 3, "native len should preserve embedded null bytes");
    TEST_ASSERT(vj_string_index_of(value, needle) == 1,
                "native indexOf should scan through embedded null bytes");

    VjNativeString* joined = vj_string_concat(value, suffix);
    TEST_ASSERT(vj_native_string_length(joined) == 4, "native concat should preserve byte length");
    TEST_ASSERT(std::memcmp(vj_native_string_data(joined), "a\0bc", 4) == 0,
                "native concat should preserve embedded null bytes");

    VjNativeString* replaced = vj_string_replace(joined, needle, replacement);
    TEST_ASSERT(vj_native_string_length(replaced) == 4, "native replace should preserve byte length");
    TEST_ASSERT(std::memcmp(vj_native_string_data(replaced), "aXYc", 4) == 0,
                "native replace should operate on explicit lengths");

    free(value);
    free(needle);
    free(suffix);
    free(replacement);
    free(joined);
    free(replaced);
}

static void test_native_runtime_string_equals(void) {
    VjNativeString* left = vj_string_from_bytes("array", 5);
    VjNativeString* right = vj_string_from_bytes("array", 5);
    VjNativeString* other = vj_string_from_bytes("object", 6);

    TEST_ASSERT(vj_string_equals(left, right), "equal native strings should compare equal");
    TEST_ASSERT(!vj_string_equals(left, other), "different native strings should compare unequal");

    free(left);
    free(right);
    free(other);
}

static void test_native_runtime_file_binary_safety(void) {
    const char* raw_path = "/tmp/vj_native_runtime_file_binary_safe.bin";
    const char payload_bytes[] = {'x', '\0', 'y'};

    VjNativeString* path = vj_string_from_bytes(raw_path, (int64_t)std::strlen(raw_path));
    VjNativeString* payload = vj_string_from_bytes(payload_bytes, 3);

    TEST_ASSERT(vj_fs_write_file(path, payload) == 1,
                "native fs write should preserve embedded null bytes");

    VjNativeString* read_back = vj_fs_read_file(path);
    TEST_ASSERT(vj_native_string_length(read_back) == 3,
                "native fs read should preserve byte length");
    TEST_ASSERT(std::memcmp(vj_native_string_data(read_back), payload_bytes, 3) == 0,
                "native fs read should preserve embedded null bytes");

    std::remove(raw_path);
    free(path);
    free(payload);
    free(read_back);
}

static void test_native_runtime_array_value_semantics(void) {
    VjNativeString* source = vj_string_from_bytes("[\"b\",\"a\"]", 9);
    VjNativeString* source_dup = vj_string_from_bytes("[\"a\"]", 5);
    VjNativeString* path0 = vj_string_from_bytes("[0]", 3);
    VjNativeString* path1 = vj_string_from_bytes("[1]", 3);
    VjNativeString* path_dup0 = vj_string_from_bytes("[0]", 3);

    int64_t const parsed = vj_builtin_json_parse_value(source);
    int64_t const parsed_dup = vj_builtin_json_parse_value(source_dup);
    int64_t const b_value = vj_builtin_json_get_value_path(parsed, path0);
    int64_t const a_value = vj_builtin_json_get_value_path(parsed, path1);
    int64_t const a_value_dup = vj_builtin_json_get_value_path(parsed_dup, path_dup0);

    int64_t arr = vj_array_new();
    arr = vj_array_push(arr, b_value);
    arr = vj_array_push(arr, a_value);

    TEST_ASSERT(vj_array_contains(arr, a_value_dup) == 1,
                "native array contains should use value semantics for strings");

    vj_array_sort(arr);
    int64_t const sorted0 = vj_array_get_at(arr, 0);
    int64_t const sorted1 = vj_array_get_at(arr, 1);
    VjNativeString* sorted0_json = vj_builtin_json_stringify_value(sorted0);
    VjNativeString* sorted1_json = vj_builtin_json_stringify_value(sorted1);

    TEST_ASSERT(vj_native_string_length(sorted0_json) == 3 &&
                    std::memcmp(vj_native_string_data(sorted0_json), "\"a\"", 3) == 0,
                "native array sort should compare string contents");
    TEST_ASSERT(vj_native_string_length(sorted1_json) == 3 &&
                    std::memcmp(vj_native_string_data(sorted1_json), "\"b\"", 3) == 0,
                "native array sort should keep lexical order for strings");

    int64_t const missing = vj_array_get_at(arr, 99);
    VjNativeString* missing_json = vj_builtin_json_stringify_value(missing);
    TEST_ASSERT(vj_native_string_length(missing_json) == 4 &&
                    std::memcmp(vj_native_string_data(missing_json), "null", 4) == 0,
                "native array get out of bounds should return null");

    free(source);
    free(source_dup);
    free(path0);
    free(path1);
    free(path_dup0);
    free(sorted0_json);
    free(sorted1_json);
    free(missing_json);

    vj_native_runtime_release_returned_value(b_value);
    vj_native_runtime_release_returned_value(a_value);
    vj_native_runtime_release_returned_value(a_value_dup);
}

static void test_native_runtime_array_null_input_semantics(void) {
    VjNativeString* text = vj_string_from_bytes("\"x\"", 3);
    int64_t const value = vj_builtin_json_parse_value(text);

    VjNativeString* pushed = vj_builtin_json_stringify_value(vj_array_push(0, value));
    VjNativeString* set_result = vj_builtin_json_stringify_value(vj_array_set(0, 0, value));
    VjNativeString* reversed = vj_builtin_json_stringify_value(vj_array_reverse(0));
    VjNativeString* sorted = vj_builtin_json_stringify_value(vj_array_sort(0));
    VjNativeString* popped = vj_builtin_json_stringify_value(vj_array_pop(int64_t{0}));

    TEST_ASSERT(vj_native_string_length(pushed) == 4 &&
                    std::memcmp(vj_native_string_data(pushed), "null", 4) == 0,
                "native array push(null, value) should return null");
    TEST_ASSERT(vj_native_string_length(set_result) == 4 &&
                    std::memcmp(vj_native_string_data(set_result), "null", 4) == 0,
                "native array set(null, ...) should return null");
    TEST_ASSERT(vj_native_string_length(reversed) == 4 &&
                    std::memcmp(vj_native_string_data(reversed), "null", 4) == 0,
                "native array reverse(null) should return null");
    TEST_ASSERT(vj_native_string_length(sorted) == 4 &&
                    std::memcmp(vj_native_string_data(sorted), "null", 4) == 0,
                "native array sort(null) should return null");
    TEST_ASSERT(vj_native_string_length(popped) == 4 &&
                    std::memcmp(vj_native_string_data(popped), "null", 4) == 0,
                "native array pop(null) should return null");

    free(text);
    free(pushed);
    free(set_result);
    free(reversed);
    free(sorted);
    free(popped);
}

static void test_native_runtime_aggregate_constructor_overflow_rejection(void) {
    TEST_ASSERT(vj_rt_object_new_typed(INT64_MAX, 0) == 0,
                "dynamic object constructor should reject overflowing field capacity");
    TEST_ASSERT(vj_array_new_sized(INT64_MAX) == 0,
                "legacy array constructor should reject overflowing element capacity");
}

static void test_native_runtime_array_new_with_capacity_keeps_length_zero(void) {
    vj_native_runtime_cleanup();
    int64_t array = vj_array_new_with_capacity(64);
    TEST_ASSERT(array != 0, "capacity-only array constructor should allocate");
    TEST_ASSERT(vj_array_len(array) == 0,
                "capacity-only array constructor must not change logical length");
    for (int64_t value = 0; value < 64; ++value) {
        array = vj_array_push(array, vj::runtime::native_box_int_value_impl(value));
    }
    TEST_ASSERT(vj_array_len(array) == 64,
                "capacity-only array constructor should accept the reserved page without growth");
    TEST_ASSERT(vj_array_get_at(array, 63) == vj::runtime::native_box_int_value_impl(63),
                "capacity-only array constructor must preserve appended values");
    vj_native_runtime_cleanup();
}

static void test_native_runtime_boxed_string_length_overflow_rejection(void) {
    VjNativeString oversized = {};
    oversized.chars[0] = 'x';
    oversized.length = INT64_MAX;
    int64_t const boxed = vj_box_string_value(&oversized);
    VjNativeString* rendered = vj_builtin_json_stringify_value(boxed);
    TEST_ASSERT(rendered != nullptr && vj_native_string_length(rendered) == 4 &&
                    std::memcmp(vj_native_string_data(rendered), "null", 4) == 0,
                "boxed string constructor should reject unrepresentable lengths");
    free(rendered);
}

static void test_native_runtime_response_state_scales_past_legacy_slot_cap(void) {
    VjNativeString* headers = vj_string_from_bytes("Content-Type: text/plain\r\n", 26);
    VjNativeString* body = vj_string_from_bytes("ok", 2);

    for (int64_t conn_id = 1; conn_id <= 300; ++conn_id) {
        TEST_ASSERT(vj_net_response_reset(21, conn_id),
                    "native response reset should succeed before send");
        TEST_ASSERT(vj_net_server_reply(21, conn_id, 200, headers, body),
                    "native response state should accept sends past the legacy slot cap");
        TEST_ASSERT(vj_net_response_sent(21, conn_id),
                    "native response sent-state should be tracked for each unique connection");
    }

    free(headers);
    free(body);
}


static void test_native_runtime_rate_limit_state_scales_past_legacy_slot_cap(void) {
    char ip_text[64];

    for (int i = 0; i < 300; ++i) {
        int const written =
            std::snprintf(ip_text, sizeof(ip_text), "10.0.%d.%d", i / 50, (i % 50) + 1);
        TEST_ASSERT(written > 0 && written < (int)sizeof(ip_text), "test IP should fit in the buffer");

        VjNativeString* ip = vj_string_from_bytes(ip_text, written);
        TEST_ASSERT(vj_net_rate_limit_check(ip, 60000, 3) == 2,
                    "native rate-limit state should accept unique IPs past the legacy slot cap");
        TEST_ASSERT(!vj_net_rate_limit_exceeded(ip, 60000, 3),
                    "native rate-limit state should stay queryable for each unique IP");
        TEST_ASSERT(vj_net_rate_limit_reset(ip) > 0,
                    "native rate-limit reset window should stay addressable after scaling");
        free(ip);
    }
}

static void test_native_runtime_rate_limit_keys_are_case_insensitive(void) {
    VjNativeString* uppercase = vj_string_from_bytes("2001:DB8::RateLimit", 19);
    VjNativeString* lowercase = vj_string_from_bytes("2001:db8::ratelimit", 19);
    TEST_ASSERT(uppercase != nullptr && lowercase != nullptr,
                "case-insensitive rate-limit keys should allocate");
    TEST_ASSERT(vj_net_rate_limit_check(uppercase, 60000, 2) == 1,
                "first spelling should create one rate-limit record");
    TEST_ASSERT(vj_net_rate_limit_check(lowercase, 60000, 2) == 0,
                "second spelling should reuse the same rate-limit record");
    TEST_ASSERT(vj_net_rate_limit_exceeded(uppercase, 60000, 2),
                "case-insensitive lookup should preserve the exceeded state");
    TEST_ASSERT(vj_net_rate_limit_reset(lowercase) > 0,
                "case-insensitive lookup should preserve reset visibility");
    free(uppercase);
    free(lowercase);
}

static void test_native_runtime_response_mark_sent_requires_existing_state(void) {
    static const char expected_error[] =
        "native response mark sent failed: unknown response state";
    TEST_ASSERT(vj_net_response_reset(31, 41),
                "native response reset should still succeed for unknown state cleanup");
    TEST_ASSERT(!vj_net_response_mark_sent(31, 41),
                "native response mark sent should reject unknown response state");

    VjNativeString* error = vj_net_last_error();
    TEST_ASSERT(vj_native_string_length(error) == (int64_t)(sizeof(expected_error) - 1),
                "native response mark sent should report the canonical unknown-state error");
    TEST_ASSERT(std::memcmp(vj_native_string_data(error), expected_error,
                            sizeof(expected_error) - 1) == 0,
                "native response mark sent should preserve the unknown-state error text");
    free(error);
}

static void test_native_runtime_eighty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[83];
    for (int i = 0; i < 82; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[82] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 83; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 82; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[82], 0, outer);
    vj_rt_object_set_field(nodes[82], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 83; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[82], 1);
    TEST_ASSERT(recovered == nodes[82] && first != 0 && direct != 0,
                "eighty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[84];
    for (int i = 0; i < 83; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[83] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 84; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 83; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[83], 0, outer);
    vj_rt_object_set_field(nodes[83], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 84; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[83], 1);
    TEST_ASSERT(recovered == nodes[83] && first != 0 && direct != 0,
                "eighty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[85];
    for (int i = 0; i < 84; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[84] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 85; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 84; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[84], 0, outer);
    vj_rt_object_set_field(nodes[84], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 85; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[84], 1);
    TEST_ASSERT(recovered == nodes[84] && first != 0 && direct != 0,
                "eighty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[86];
    for (int i = 0; i < 85; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[85] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 86; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 85; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[85], 0, outer);
    vj_rt_object_set_field(nodes[85], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 86; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[85], 1);
    TEST_ASSERT(recovered == nodes[85] && first != 0 && direct != 0,
                "eighty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[87];
    for (int i = 0; i < 86; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[86] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 87; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 86; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[86], 0, outer);
    vj_rt_object_set_field(nodes[86], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 87; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[86], 1);
    TEST_ASSERT(recovered == nodes[86] && first != 0 && direct != 0,
                "eighty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_eighty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[88];
    for (int i = 0; i < 87; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[87] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "eighty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 88; ++i) {
        TEST_ASSERT(nodes[i] != 0, "eighty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 87; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[87], 0, outer);
    vj_rt_object_set_field(nodes[87], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 88; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[87], 1);
    TEST_ASSERT(recovered == nodes[87] && first != 0 && direct != 0,
                "eighty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "eighty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first eighty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final eighty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[89];
    for (int i = 0; i < 88; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[88] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 89; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 88; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[88], 0, outer);
    vj_rt_object_set_field(nodes[88], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 89; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[88], 1);
    TEST_ASSERT(recovered == nodes[88] && first != 0 && direct != 0,
                "ninety-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[90];
    for (int i = 0; i < 89; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[89] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 90; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 89; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[89], 0, outer);
    vj_rt_object_set_field(nodes[89], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 90; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[89], 1);
    TEST_ASSERT(recovered == nodes[89] && first != 0 && direct != 0,
                "ninety-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[91];
    for (int i = 0; i < 90; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[90] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 91; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 90; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[90], 0, outer);
    vj_rt_object_set_field(nodes[90], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 91; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[90], 1);
    TEST_ASSERT(recovered == nodes[90] && first != 0 && direct != 0,
                "ninety-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[92];
    for (int i = 0; i < 91; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[91] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 92; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 91; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[91], 0, outer);
    vj_rt_object_set_field(nodes[91], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 92; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[91], 1);
    TEST_ASSERT(recovered == nodes[91] && first != 0 && direct != 0,
                "ninety-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[106];
    for (int i = 0; i < 105; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[105] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 106; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 105; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[105], 0, outer);
    vj_rt_object_set_field(nodes[105], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 106; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[105], 1);
    TEST_ASSERT(recovered == nodes[105] && first != 0 && direct != 0,
                "one-hundred-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[107];
    for (int i = 0; i < 106; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[106] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 107; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 106; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[106], 0, outer);
    vj_rt_object_set_field(nodes[106], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 107; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[106], 1);
    TEST_ASSERT(recovered == nodes[106] && first != 0 && direct != 0,
                "one-hundred-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[108];
    for (int i = 0; i < 107; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[107] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 108; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 107; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[107], 0, outer);
    vj_rt_object_set_field(nodes[107], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 108; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[107], 1);
    TEST_ASSERT(recovered == nodes[107] && first != 0 && direct != 0,
                "one-hundred-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_ten_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[109];
    for (int i = 0; i < 108; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[108] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-ten-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 109; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-ten-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 108; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[108], 0, outer);
    vj_rt_object_set_field(nodes[108], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-ten-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 109; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[108], 1);
    TEST_ASSERT(recovered == nodes[108] && first != 0 && direct != 0,
                "one-hundred-ten-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-ten-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-ten-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-ten-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_eleven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[110];
    for (int i = 0; i < 109; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[109] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-eleven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 110; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-eleven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 109; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[109], 0, outer);
    vj_rt_object_set_field(nodes[109], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-eleven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 110; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[109], 1);
    TEST_ASSERT(recovered == nodes[109] && first != 0 && direct != 0,
                "one-hundred-eleven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-eleven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-eleven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-eleven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twelve_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[111];
    for (int i = 0; i < 110; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[110] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twelve-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 111; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-twelve-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 110; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[110], 0, outer);
    vj_rt_object_set_field(nodes[110], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twelve-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 111; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[110], 1);
    TEST_ASSERT(recovered == nodes[110] && first != 0 && direct != 0,
                "one-hundred-twelve-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twelve-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twelve-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twelve-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[112];
    for (int i = 0; i < 111; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[111] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 112; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-thirteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 111; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[111], 0, outer);
    vj_rt_object_set_field(nodes[111], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 112; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[111], 1);
    TEST_ASSERT(recovered == nodes[111] && first != 0 && direct != 0,
                "one-hundred-thirteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fourteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[113];
    for (int i = 0; i < 112; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[112] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fourteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 113; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-fourteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 112; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[112], 0, outer);
    vj_rt_object_set_field(nodes[112], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fourteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 113; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[112], 1);
    TEST_ASSERT(recovered == nodes[112] && first != 0 && direct != 0,
                "one-hundred-fourteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fourteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fourteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fourteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[114];
    for (int i = 0; i < 113; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[113] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 114; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-fifteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 113; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[113], 0, outer);
    vj_rt_object_set_field(nodes[113], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 114; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[113], 1);
    TEST_ASSERT(recovered == nodes[113] && first != 0 && direct != 0,
                "one-hundred-fifteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_sixteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[115];
    for (int i = 0; i < 114; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[114] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-sixteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 115; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-sixteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 114; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[114], 0, outer);
    vj_rt_object_set_field(nodes[114], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-sixteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 115; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[114], 1);
    TEST_ASSERT(recovered == nodes[114] && first != 0 && direct != 0,
                "one-hundred-sixteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-sixteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-sixteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-sixteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_seventeen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[116];
    for (int i = 0; i < 115; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[115] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-seventeen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 116; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-seventeen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 115; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[115], 0, outer);
    vj_rt_object_set_field(nodes[115], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-seventeen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 116; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[115], 1);
    TEST_ASSERT(recovered == nodes[115] && first != 0 && direct != 0,
                "one-hundred-seventeen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-seventeen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-seventeen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-seventeen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_eighteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[117];
    for (int i = 0; i < 116; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[116] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-eighteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 117; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-eighteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 116; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[116], 0, outer);
    vj_rt_object_set_field(nodes[116], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-eighteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 117; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[116], 1);
    TEST_ASSERT(recovered == nodes[116] && first != 0 && direct != 0,
                "one-hundred-eighteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-eighteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-eighteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-eighteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_nineteen_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[118];
    for (int i = 0; i < 117; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[117] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-nineteen-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 118; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-nineteen-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 117; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[117], 0, outer);
    vj_rt_object_set_field(nodes[117], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-nineteen-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 118; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[117], 1);
    TEST_ASSERT(recovered == nodes[117] && first != 0 && direct != 0,
                "one-hundred-nineteen-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-nineteen-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-nineteen-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-nineteen-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[119];
    for (int i = 0; i < 118; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[118] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 119; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-twenty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 118; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[118], 0, outer);
    vj_rt_object_set_field(nodes[118], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 119; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[118], 1);
    TEST_ASSERT(recovered == nodes[118] && first != 0 && direct != 0,
                "one-hundred-twenty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[120];
    for (int i = 0; i < 119; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[119] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 120; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 119; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[119], 0, outer);
    vj_rt_object_set_field(nodes[119], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 120; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[119], 1);
    TEST_ASSERT(recovered == nodes[119] && first != 0 && direct != 0,
                "one-hundred-twenty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[121];
    for (int i = 0; i < 120; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[120] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 121; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 120; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[120], 0, outer);
    vj_rt_object_set_field(nodes[120], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 121; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[120], 1);
    TEST_ASSERT(recovered == nodes[120] && first != 0 && direct != 0,
                "one-hundred-twenty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[122];
    for (int i = 0; i < 121; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[121] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 122; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 121; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[121], 0, outer);
    vj_rt_object_set_field(nodes[121], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 122; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[121], 1);
    TEST_ASSERT(recovered == nodes[121] && first != 0 && direct != 0,
                "one-hundred-twenty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[123];
    for (int i = 0; i < 122; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[122] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 123; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 122; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[122], 0, outer);
    vj_rt_object_set_field(nodes[122], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 123; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[122], 1);
    TEST_ASSERT(recovered == nodes[122] && first != 0 && direct != 0,
                "one-hundred-twenty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[124];
    for (int i = 0; i < 123; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[123] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 124; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 123; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[123], 0, outer);
    vj_rt_object_set_field(nodes[123], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 124; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[123], 1);
    TEST_ASSERT(recovered == nodes[123] && first != 0 && direct != 0,
                "one-hundred-twenty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[125];
    for (int i = 0; i < 124; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[124] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 125; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 124; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[124], 0, outer);
    vj_rt_object_set_field(nodes[124], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 125; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[124], 1);
    TEST_ASSERT(recovered == nodes[124] && first != 0 && direct != 0,
                "one-hundred-twenty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[126];
    for (int i = 0; i < 125; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[125] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 126; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 125; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[125], 0, outer);
    vj_rt_object_set_field(nodes[125], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 126; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[125], 1);
    TEST_ASSERT(recovered == nodes[125] && first != 0 && direct != 0,
                "one-hundred-twenty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[127];
    for (int i = 0; i < 126; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[126] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 127; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 126; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[126], 0, outer);
    vj_rt_object_set_field(nodes[126], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 127; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[126], 1);
    TEST_ASSERT(recovered == nodes[126] && first != 0 && direct != 0,
                "one-hundred-twenty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_twenty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[128];
    for (int i = 0; i < 127; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[127] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-twenty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 128; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-twenty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 127; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[127], 0, outer);
    vj_rt_object_set_field(nodes[127], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 128; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[127], 1);
    TEST_ASSERT(recovered == nodes[127] && first != 0 && direct != 0,
                "one-hundred-twenty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-twenty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-twenty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-twenty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[129];
    for (int i = 0; i < 128; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[128] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 129; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-thirty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 128; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[128], 0, outer);
    vj_rt_object_set_field(nodes[128], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 129; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[128], 1);
    TEST_ASSERT(recovered == nodes[128] && first != 0 && direct != 0,
                "one-hundred-thirty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[130];
    for (int i = 0; i < 129; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[129] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 130; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 129; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[129], 0, outer);
    vj_rt_object_set_field(nodes[129], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 130; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[129], 1);
    TEST_ASSERT(recovered == nodes[129] && first != 0 && direct != 0,
                "one-hundred-thirty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[131];
    for (int i = 0; i < 130; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[130] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 131; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 130; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[130], 0, outer);
    vj_rt_object_set_field(nodes[130], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 131; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[130], 1);
    TEST_ASSERT(recovered == nodes[130] && first != 0 && direct != 0,
                "one-hundred-thirty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[132];
    for (int i = 0; i < 131; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[131] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 132; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 131; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[131], 0, outer);
    vj_rt_object_set_field(nodes[131], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 132; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[131], 1);
    TEST_ASSERT(recovered == nodes[131] && first != 0 && direct != 0,
                "one-hundred-thirty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[133];
    for (int i = 0; i < 132; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[132] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 133; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 132; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[132], 0, outer);
    vj_rt_object_set_field(nodes[132], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 133; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[132], 1);
    TEST_ASSERT(recovered == nodes[132] && first != 0 && direct != 0,
                "one-hundred-thirty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[134];
    for (int i = 0; i < 133; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[133] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 134; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 133; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[133], 0, outer);
    vj_rt_object_set_field(nodes[133], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 134; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[133], 1);
    TEST_ASSERT(recovered == nodes[133] && first != 0 && direct != 0,
                "one-hundred-thirty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[135];
    for (int i = 0; i < 134; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[134] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 135; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 134; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[134], 0, outer);
    vj_rt_object_set_field(nodes[134], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 135; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[134], 1);
    TEST_ASSERT(recovered == nodes[134] && first != 0 && direct != 0,
                "one-hundred-thirty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[136];
    for (int i = 0; i < 135; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[135] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 136; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 135; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[135], 0, outer);
    vj_rt_object_set_field(nodes[135], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 136; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[135], 1);
    TEST_ASSERT(recovered == nodes[135] && first != 0 && direct != 0,
                "one-hundred-thirty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[137];
    for (int i = 0; i < 136; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[136] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 137; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 136; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[136], 0, outer);
    vj_rt_object_set_field(nodes[136], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 137; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[136], 1);
    TEST_ASSERT(recovered == nodes[136] && first != 0 && direct != 0,
                "one-hundred-thirty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_thirty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[138];
    for (int i = 0; i < 137; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[137] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-thirty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 138; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-thirty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 137; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[137], 0, outer);
    vj_rt_object_set_field(nodes[137], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 138; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[137], 1);
    TEST_ASSERT(recovered == nodes[137] && first != 0 && direct != 0,
                "one-hundred-thirty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-thirty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-thirty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-thirty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[139];
    for (int i = 0; i < 138; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[138] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 139; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-forty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 138; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[138], 0, outer);
    vj_rt_object_set_field(nodes[138], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 139; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[138], 1);
    TEST_ASSERT(recovered == nodes[138] && first != 0 && direct != 0,
                "one-hundred-forty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[140];
    for (int i = 0; i < 139; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[139] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 140; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 139; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[139], 0, outer);
    vj_rt_object_set_field(nodes[139], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 140; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[139], 1);
    TEST_ASSERT(recovered == nodes[139] && first != 0 && direct != 0,
                "one-hundred-forty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[141];
    for (int i = 0; i < 140; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[140] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 141; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 140; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[140], 0, outer);
    vj_rt_object_set_field(nodes[140], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 141; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[140], 1);
    TEST_ASSERT(recovered == nodes[140] && first != 0 && direct != 0,
                "one-hundred-forty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[142];
    for (int i = 0; i < 141; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[141] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 142; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 141; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[141], 0, outer);
    vj_rt_object_set_field(nodes[141], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 142; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[141], 1);
    TEST_ASSERT(recovered == nodes[141] && first != 0 && direct != 0,
                "one-hundred-forty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[143];
    for (int i = 0; i < 142; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[142] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 143; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 142; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[142], 0, outer);
    vj_rt_object_set_field(nodes[142], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 143; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[142], 1);
    TEST_ASSERT(recovered == nodes[142] && first != 0 && direct != 0,
                "one-hundred-forty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[144];
    for (int i = 0; i < 143; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[143] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 144; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 143; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[143], 0, outer);
    vj_rt_object_set_field(nodes[143], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 144; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[143], 1);
    TEST_ASSERT(recovered == nodes[143] && first != 0 && direct != 0,
                "one-hundred-forty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[145];
    for (int i = 0; i < 144; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[144] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 145; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 144; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[144], 0, outer);
    vj_rt_object_set_field(nodes[144], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 145; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[144], 1);
    TEST_ASSERT(recovered == nodes[144] && first != 0 && direct != 0,
                "one-hundred-forty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[146];
    for (int i = 0; i < 145; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[145] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 146; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 145; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[145], 0, outer);
    vj_rt_object_set_field(nodes[145], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 146; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[145], 1);
    TEST_ASSERT(recovered == nodes[145] && first != 0 && direct != 0,
                "one-hundred-forty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[147];
    for (int i = 0; i < 146; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[146] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 147; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 146; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[146], 0, outer);
    vj_rt_object_set_field(nodes[146], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 147; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[146], 1);
    TEST_ASSERT(recovered == nodes[146] && first != 0 && direct != 0,
                "one-hundred-forty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_forty_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[148];
    for (int i = 0; i < 147; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[147] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-forty-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 148; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-forty-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 147; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[147], 0, outer);
    vj_rt_object_set_field(nodes[147], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 148; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[147], 1);
    TEST_ASSERT(recovered == nodes[147] && first != 0 && direct != 0,
                "one-hundred-forty-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-forty-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-forty-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-forty-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[149];
    for (int i = 0; i < 148; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[148] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 149; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-fifty-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 148; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[148], 0, outer);
    vj_rt_object_set_field(nodes[148], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 149; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[148], 1);
    TEST_ASSERT(recovered == nodes[148] && first != 0 && direct != 0,
                "one-hundred-fifty-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[150];
    for (int i = 0; i < 149; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[149] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 150; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 149; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[149], 0, outer);
    vj_rt_object_set_field(nodes[149], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 150; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[149], 1);
    TEST_ASSERT(recovered == nodes[149] && first != 0 && direct != 0,
                "one-hundred-fifty-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[151];
    for (int i = 0; i < 150; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[150] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 151; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 150; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[150], 0, outer);
    vj_rt_object_set_field(nodes[150], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 151; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[150], 1);
    TEST_ASSERT(recovered == nodes[150] && first != 0 && direct != 0,
                "one-hundred-fifty-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[152];
    for (int i = 0; i < 151; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[151] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 152; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 151; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[151], 0, outer);
    vj_rt_object_set_field(nodes[151], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 152; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[151], 1);
    TEST_ASSERT(recovered == nodes[151] && first != 0 && direct != 0,
                "one-hundred-fifty-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[153];
    for (int i = 0; i < 152; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[152] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 153; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 152; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[152], 0, outer);
    vj_rt_object_set_field(nodes[152], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 153; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[152], 1);
    TEST_ASSERT(recovered == nodes[152] && first != 0 && direct != 0,
                "one-hundred-fifty-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[154];
    for (int i = 0; i < 153; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[153] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 154; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 153; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[153], 0, outer);
    vj_rt_object_set_field(nodes[153], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 154; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[153], 1);
    TEST_ASSERT(recovered == nodes[153] && first != 0 && direct != 0,
                "one-hundred-fifty-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[155];
    for (int i = 0; i < 154; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[154] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 155; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 154; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[154], 0, outer);
    vj_rt_object_set_field(nodes[154], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 155; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[154], 1);
    TEST_ASSERT(recovered == nodes[154] && first != 0 && direct != 0,
                "one-hundred-fifty-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[156];
    for (int i = 0; i < 155; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[155] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 156; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 155; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[155], 0, outer);
    vj_rt_object_set_field(nodes[155], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 156; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[155], 1);
    TEST_ASSERT(recovered == nodes[155] && first != 0 && direct != 0,
                "one-hundred-fifty-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_fifty_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[157];
    for (int i = 0; i < 156; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[156] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-fifty-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 157; ++i) {
        TEST_ASSERT(nodes[i] != 0,
                    "one-hundred-fifty-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 156; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[156], 0, outer);
    vj_rt_object_set_field(nodes[156], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 157; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[156], 1);
    TEST_ASSERT(recovered == nodes[156] && first != 0 && direct != 0,
                "one-hundred-fifty-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-fifty-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-fifty-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-fifty-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_intersecting_cycle_shared_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const first_outer = vj_rt_object_new_typed(1, 0);
    int64_t const second_outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(3, 0);
    TEST_ASSERT(env != nullptr && first_outer != 0 && second_outer != 0 && shared != 0,
                "intersecting-cycle callable inputs should allocate");

    vj_rt_object_set_field(first_outer, 0, shared);
    vj_rt_object_set_field(second_outer, 0, shared);
    vj_rt_object_set_field(shared, 0, first_outer);
    vj_rt_object_set_field(shared, 1, second_outer);
    vj_rt_object_set_field(shared, 2, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "intersecting cycles should retain their callable field after source release");

    int64_t const first_shared = vj_rt_object_get_field(first_outer, 0);
    int64_t const second_shared = vj_rt_object_get_field(second_outer, 0);
    int64_t const first_alias = vj_rt_object_get_field(first_shared, 2);
    int64_t const second_alias = vj_rt_object_get_field(second_shared, 2);
    TEST_ASSERT(first_shared == shared && second_shared == shared &&
                    first_alias != 0 && second_alias != 0,
                "intersecting cycles should expose the shared callable through both outer paths");
    TEST_ASSERT(vj_rt_object_get_field(shared, 0) == first_outer &&
                    vj_rt_object_get_field(shared, 1) == second_outer,
                "shared node should preserve both intersecting cycle back-edges");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "intersecting-cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first_alias));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "releasing one intersecting-cycle alias should preserve the other cycle alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)second_alias));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final intersecting-cycle alias release should reclaim the environment");
}

static void test_native_runtime_intersecting_cycle_automatic_async_lifecycle_reclamation(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const first_outer = vj_rt_object_new_typed(1, 0);
    int64_t const second_outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && first_outer != 0 && second_outer != 0 && shared != 0,
                "automatic lifecycle intersecting-cycle inputs should allocate");

    vj_rt_object_set_field(first_outer, 0, shared);
    vj_rt_object_set_field(second_outer, 0, shared);
    vj_rt_object_set_field(shared, 0, first_outer);
    vj_rt_object_set_field(shared, 1, second_outer);
    vj_rt_object_set_field(shared, 2, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjAsyncOwnership const ownership = vj_native_async_ownership();
    TEST_ASSERT(ownership.retain_value != nullptr && ownership.release_value != nullptr,
                "automatic lifecycle ownership hooks should be available");
    ownership.retain_value((uint64_t)first_outer, nullptr);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "async ownership should retain the intersecting cycle root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "async ownership should retain the callable through the shared graph");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 3,
                "global cleanup must defer while the automatic async root is live");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "deferred cleanup must preserve the rooted callable environment");

    ownership.release_value((uint64_t)first_outer, nullptr);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "automatic async root release should remove the lifecycle root");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0,
                "last async root release should automatically reclaim the dynamic graph");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "last async root release should automatically reclaim the callable environment");
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
}

static void test_native_runtime_intersecting_cycle_mixed_payload_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const first_outer = vj_rt_object_new_typed(1, 0);
    int64_t const second_outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(6, 0);
    int64_t const nested = vj_rt_object_new_typed(1, 0);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && first_outer != 0 && second_outer != 0 && shared != 0 &&
                    nested != 0 && array != 0,
                "mixed-payload intersecting-cycle inputs should allocate");

    vj_rt_object_set_field(first_outer, 0, shared);
    vj_rt_object_set_field(second_outer, 0, shared);
    vj_rt_object_set_field(shared, 0, first_outer);
    vj_rt_object_set_field(shared, 1, second_outer);
    vj_rt_object_set_field(shared, 2, (int64_t)(uintptr_t)env);
    vj_rt_object_set_field(shared, 3, 42);
    vj_rt_object_set_field(nested, 0, 7);
    vj_array_push(array, 17);
    vj_array_push(array, nested);
    vj_rt_object_set_field(shared, 4, nested);
    vj_rt_object_set_field(shared, 5, array);
    vj_closure_release(env);

    VjAsyncOwnership const ownership = vj_native_async_ownership();
    ownership.retain_value((uint64_t)first_outer, nullptr);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1 &&
                    vj_closure_runtime_live_envs() == 1,
                "mixed payload root should retain the callable across the shared graph");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 4 &&
                    vj_native_runtime_live_dynamic_arrays() == 1,
                "mixed payload cleanup should defer all aggregate handles while rooted");
    TEST_ASSERT(vj_rt_object_get_field(shared, 3) == 42 &&
                    vj_rt_object_get_field(shared, 4) == nested &&
                    vj_rt_object_get_field(shared, 5) == array,
                "mixed payload scalar and nested aggregate fields should remain intact");
    TEST_ASSERT(vj_array_len(array) == 2 && vj_array_get_at(array, 0) == 17 &&
                    vj_array_get_at(array, 1) == nested,
                "mixed payload array contents should remain intact");

    ownership.release_value((uint64_t)first_outer, nullptr);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0 &&
                    vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "mixed payload async release should automatically reclaim the unrooted graph");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "mixed payload automatic cleanup should reclaim every ownership class");
    vj_async_clear_ownership();
}

static void test_native_runtime_async_race_shared_mixed_payload_release_ordering(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const first_outer = vj_rt_object_new_typed(1, 0);
    int64_t const second_outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(6, 0);
    int64_t const nested = vj_rt_object_new_typed(1, 0);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && first_outer != 0 && second_outer != 0 && shared != 0 &&
                    nested != 0 && array != 0,
                "async mixed-payload race inputs should allocate");

    vj_rt_object_set_field(first_outer, 0, shared);
    vj_rt_object_set_field(second_outer, 0, shared);
    vj_rt_object_set_field(shared, 0, first_outer);
    vj_rt_object_set_field(shared, 1, second_outer);
    vj_rt_object_set_field(shared, 2, (int64_t)(uintptr_t)env);
    vj_rt_object_set_field(shared, 3, 42);
    vj_rt_object_set_field(nested, 0, 7);
    vj_array_push(array, 17);
    vj_array_push(array, nested);
    vj_rt_object_set_field(shared, 4, nested);
    vj_rt_object_set_field(shared, 5, array);
    vj_closure_release(env);

    VjFuture* source = vj_future_resolved((uint64_t)first_outer);
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(source != nullptr && pending != nullptr,
                "async mixed-payload race futures should allocate");
    VjFuture* inputs[] = {source, pending};
    VjFuture* raced = vj_future_race(inputs, 2);
    TEST_ASSERT(raced != nullptr,
                "async mixed-payload race result should allocate");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "race winner should create a second async owner for the mixed graph");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "multiple async owners should share one mixed graph callable");

    TEST_ASSERT(vj_future_cancel(pending),
                "race loser cancellation should succeed after winner resolution");
    vj_future_release(source);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "releasing source and cancelled loser should preserve the race owner");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "race owner should preserve the mixed graph callable");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 4 &&
                    vj_native_runtime_live_dynamic_arrays() == 1,
                "cleanup should defer mixed graph reclamation while race owner is live");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "final race owner release should remove the last async root");
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "final race owner release should automatically reclaim the mixed graph");
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "final mixed graph cleanup should balance every release ordering");
}

static void test_native_runtime_async_future_all_shared_mixed_payload_late_release_ordering(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const first_outer = vj_rt_object_new_typed(1, 0);
    int64_t const second_outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(6, 0);
    int64_t const nested = vj_rt_object_new_typed(1, 0);
    int64_t const array = vj_array_new();
    int64_t const late_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && first_outer != 0 && second_outer != 0 && shared != 0 &&
                    nested != 0 && array != 0 && late_array != 0,
                "future_all mixed-payload late-release inputs should allocate");

    vj_rt_object_set_field(first_outer, 0, shared);
    vj_rt_object_set_field(second_outer, 0, shared);
    vj_rt_object_set_field(shared, 0, first_outer);
    vj_rt_object_set_field(shared, 1, second_outer);
    vj_rt_object_set_field(shared, 2, (int64_t)(uintptr_t)env);
    vj_rt_object_set_field(shared, 3, 42);
    vj_rt_object_set_field(nested, 0, 7);
    vj_array_push(array, 17);
    vj_array_push(array, nested);
    vj_rt_object_set_field(shared, 4, nested);
    vj_rt_object_set_field(shared, 5, array);
    vj_array_set(late_array, 0, 99);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)first_outer);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* late_promise = vj_promise_create();
    VjFuture* late_future = late_promise ? vj_promise_get_future(late_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    late_promise != nullptr && late_future != nullptr,
                "future_all mixed-payload late-release futures should allocate");
    vj_rt_object_set_field(shared, 2, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {object_future, array_future, late_future};
    VjFuture* combined = vj_future_all(inputs, 3);
    TEST_ASSERT(combined != nullptr && vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending with one late mixed-payload source");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_all should retain both mixed-payload partial roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the callable from the shared object partial");

    TEST_ASSERT(vj_future_cancel(combined),
                "future_all mixed-payload external cancellation should succeed");
    TEST_ASSERT(vj_promise_resolve(late_promise, (uint64_t)late_array),
                "late mixed-payload source should resolve after combined cancellation");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after late mixed-payload resolution");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "future_all should release packed mixed partials after late resolution");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source mixed-payload owner should preserve the callable after packed cleanup");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_promise_destroy(late_promise);
    vj_future_release(late_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "future_all mixed-payload source cleanup should balance every root");

    vj_future_release(combined);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0,
                "future_all mixed-payload final cleanup should reclaim every aggregate");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_cross_combinator_shared_mixed_payload_settlement_ordering(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const first_outer = vj_rt_object_new_typed(1, 0);
    int64_t const second_outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(5, 0);
    int64_t const nested = vj_rt_object_new_typed(1, 0);
    int64_t const array = vj_array_new();
    int64_t late_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && first_outer != 0 && second_outer != 0 && shared != 0 &&
                    nested != 0 && array != 0 && late_array != 0,
                "cross-combinator mixed-payload fixture should allocate");

    vj_rt_object_set_field(first_outer, 0, shared);
    vj_rt_object_set_field(second_outer, 0, shared);
    vj_rt_object_set_field(shared, 0, first_outer);
    vj_rt_object_set_field(shared, 1, second_outer);
    vj_rt_object_set_field(shared, 2, (int64_t)(uintptr_t)env);
    vj_rt_object_set_field(nested, 0, 23);
    vj_array_push(array, 41);
    vj_array_push(array, nested);
    vj_rt_object_set_field(shared, 3, nested);
    vj_rt_object_set_field(shared, 4, array);
    vj_array_set(late_array, 0, 97);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)first_outer);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)shared);
    VjFuture* caught = (source && recovery)
        ? vj_future_catch(source, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* mapped = caught
        ? vj_future_then(caught, native_async_identity_future_mapper, caught)
        : nullptr;
    VjPromise* late_promise = vj_promise_create();
    VjFuture* late = late_promise ? vj_promise_get_future(late_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    source_promise != nullptr && source != nullptr && source_error != nullptr &&
                    caught != nullptr && mapped != nullptr && late_promise != nullptr &&
                    late != nullptr && vj_future_state(mapped) == VJ_FUTURE_PENDING,
                "cross-combinator mixed-payload futures should remain pending");

    vj_rt_object_set_field(shared, 2, 0);
    vj_async_clear_ownership();
    VjFuture* outer_inputs[] = {mapped, late};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "cross-combinator future_all should wait for both derived sources");
    TEST_ASSERT(vj_future_cancel(outer),
                "cross-combinator outer future_all cancellation should succeed");

    std::thread reject_thread([&]() {
        TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                    "cross-combinator catch source should reject concurrently");
    });
    std::thread resolve_thread([&]() {
        TEST_ASSERT(vj_promise_resolve(late_promise, (uint64_t)late_array),
                    "cross-combinator late source should resolve concurrently");
    });
    reject_thread.join();
    resolve_thread.join();

    TEST_ASSERT(vj_future_state(source) == VJ_FUTURE_REJECTED,
                "cross-combinator source should remain rejected");
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_RESOLVED,
                "future_catch should resolve with the shared mixed recovery aggregate");
    TEST_ASSERT(vj_future_state(mapped) == VJ_FUTURE_RESOLVED,
                "future_then should resolve after future_catch recovery");
    TEST_ASSERT(vj_future_state(outer) == VJ_FUTURE_CANCELLED,
                "outer future_all should remain cancelled after concurrent settlement");
    TEST_ASSERT(vj_future_state(late) == VJ_FUTURE_RESOLVED,
                "late future_all source should resolve independently");

    vj_native_async_error_release(source_error);
    vj_rt_object_set_field(shared, 2, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    vj_future_release(caught);
    vj_future_release(mapped);
    vj_future_release(late);
    vj_promise_destroy(late_promise);
    vj_future_release(outer);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0 &&
                    vj_closure_runtime_live_envs() == 0,
                "cross-combinator mixed-payload cleanup should reclaim every root exactly once");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_task_argument_derived_cancellation_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t const shared = vj_rt_object_new_typed(3, 0);
    int64_t const nested = vj_rt_object_new_typed(1, 0);
    int64_t const array = vj_array_new();
    TEST_ASSERT(env != nullptr && outer != 0 && shared != 0 && nested != 0 && array != 0,
                "task-argument derived-cancellation fixture should allocate");

    vj_rt_object_set_field(outer, 0, shared);
    vj_rt_object_set_field(shared, 0, outer);
    vj_rt_object_set_field(shared, 1, (int64_t)(uintptr_t)env);
    vj_rt_object_set_field(nested, 0, 31);
    vj_array_push(array, nested);
    vj_rt_object_set_field(shared, 2, array);
    vj_closure_release(env);

    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    uint64_t arg_bits = (uint64_t)outer;
    VjFuture* task = executor
        ? vj_executor_spawn_owned(executor, native_async_return_arg, &arg_bits,
                                  vj_native_async_task_arg_ownership())
        : nullptr;
    VjFuture* mapped = task
        ? vj_future_then(task, native_async_identity_future_mapper, task)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(executor != nullptr && task != nullptr && mapped != nullptr && pending != nullptr &&
                    vj_future_state(mapped) == VJ_FUTURE_PENDING,
                "task-argument derived future chain should allocate and remain pending");

    VjFuture* outer_inputs[] = {mapped, pending};
    VjFuture* combined = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(combined != nullptr && vj_future_state(combined) == VJ_FUTURE_PENDING,
                "derived cancellation aggregate should remain pending before cancellation");

    vj_rt_object_set_field(shared, 1, 0);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "task argument should own the mixed graph before worker execution");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "task argument should preserve the nested closure before worker execution");
    vj_async_clear_ownership();

    TEST_ASSERT(vj_future_cancel(combined),
                "derived cancellation aggregate should cancel before task execution");
    std::thread worker([&]() {
        TEST_ASSERT(vj_executor_tick(executor),
                    "task worker should settle the derived cancellation chain");
    });
    worker.join();

    uint64_t result = 0;
    TEST_ASSERT(vj_future_get(task, &result, nullptr) && result == (uint64_t)outer,
                "task result should preserve the mixed graph handle");
    TEST_ASSERT(vj_future_get(mapped, &result, nullptr) && result == (uint64_t)outer,
                "derived future should settle after the cancelled aggregate");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "aggregate cancellation should remain terminal after worker settlement");

    vj_future_release(task);
    TEST_ASSERT(vj_future_cancel(pending),
                "pending aggregate sibling should cancel for callback cleanup");
    vj_future_release(pending);
    vj_future_release(mapped);
    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "task and derived future releases should remove the final mixed graph root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "task and derived future releases should remove the nested closure root");

    vj_executor_destroy(executor);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_runtime_live_dynamic_objects() == 0 &&
                    vj_native_runtime_live_dynamic_arrays() == 0,
                "task-argument derived cancellation cleanup should reclaim all aggregates");
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_one_hundred_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[105];
    for (int i = 0; i < 104; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[104] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 105; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 104; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[104], 0, outer);
    vj_rt_object_set_field(nodes[104], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 105; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[104], 1);
    TEST_ASSERT(recovered == nodes[104] && first != 0 && direct != 0,
                "one-hundred-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[104];
    for (int i = 0; i < 103; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[103] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 104; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 103; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[103], 0, outer);
    vj_rt_object_set_field(nodes[103], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 104; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[103], 1);
    TEST_ASSERT(recovered == nodes[103] && first != 0 && direct != 0,
                "one-hundred-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-five-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[103];
    for (int i = 0; i < 102; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[102] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 103; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 102; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[102], 0, outer);
    vj_rt_object_set_field(nodes[102], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 103; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[102], 1);
    TEST_ASSERT(recovered == nodes[102] && first != 0 && direct != 0,
                "one-hundred-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_three_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[102];
    for (int i = 0; i < 101; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[101] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-three-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 102; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-three-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 101; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[101], 0, outer);
    vj_rt_object_set_field(nodes[101], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-three-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 102; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[101], 1);
    TEST_ASSERT(recovered == nodes[101] && first != 0 && direct != 0,
                "one-hundred-three-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-three-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-three-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-three-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_two_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[101];
    for (int i = 0; i < 100; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[100] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-two-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 101; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-two-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 100; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[100], 0, outer);
    vj_rt_object_set_field(nodes[100], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-two-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 101; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[100], 1);
    TEST_ASSERT(recovered == nodes[100] && first != 0 && direct != 0,
                "one-hundred-two-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-two-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-two-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-two-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_one_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[100];
    for (int i = 0; i < 99; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[99] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-one-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 100; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-one-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 99; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[99], 0, outer);
    vj_rt_object_set_field(nodes[99], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-one-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 100; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[99], 1);
    TEST_ASSERT(recovered == nodes[99] && first != 0 && direct != 0,
                "one-hundred-one-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-one-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-one-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-one-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_one_hundred_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[99];
    for (int i = 0; i < 98; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[98] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "one-hundred-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 99; ++i) {
        TEST_ASSERT(nodes[i] != 0, "one-hundred-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 98; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[98], 0, outer);
    vj_rt_object_set_field(nodes[98], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 99; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[98], 1);
    TEST_ASSERT(recovered == nodes[98] && first != 0 && direct != 0,
                "one-hundred-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "one-hundred-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first one-hundred-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final one-hundred-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_nine_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[98];
    for (int i = 0; i < 97; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[97] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-nine-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 98; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-nine-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 97; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[97], 0, outer);
    vj_rt_object_set_field(nodes[97], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-nine-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 98; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[97], 1);
    TEST_ASSERT(recovered == nodes[97] && first != 0 && direct != 0,
                "ninety-nine-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-nine-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-nine-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-nine-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_eight_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[97];
    for (int i = 0; i < 96; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[96] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-eight-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 97; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-eight-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 96; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[96], 0, outer);
    vj_rt_object_set_field(nodes[96], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-eight-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 97; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[96], 1);
    TEST_ASSERT(recovered == nodes[96] && first != 0 && direct != 0,
                "ninety-eight-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-eight-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-eight-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-eight-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_seven_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[96];
    for (int i = 0; i < 95; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[95] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-seven-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 96; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-seven-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 95; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[95], 0, outer);
    vj_rt_object_set_field(nodes[95], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-seven-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 96; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[95], 1);
    TEST_ASSERT(recovered == nodes[95] && first != 0 && direct != 0,
                "ninety-seven-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-seven-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-seven-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-seven-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_six_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[95];
    for (int i = 0; i < 94; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[94] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-six-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 95; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-six-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 94; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[94], 0, outer);
    vj_rt_object_set_field(nodes[94], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-six-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 95; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[94], 1);
    TEST_ASSERT(recovered == nodes[94] && first != 0 && direct != 0,
                "ninety-six-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-six-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-six-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-six-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_four_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[93];
    for (int i = 0; i < 92; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[92] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-four-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 93; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-four-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 92; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[92], 0, outer);
    vj_rt_object_set_field(nodes[92], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-four-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 93; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[92], 1);
    TEST_ASSERT(recovered == nodes[92] && first != 0 && direct != 0,
                "ninety-four-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-four-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-four-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-four-node cycle alias release should reclaim the environment");
}

static void test_native_runtime_ninety_five_node_cyclic_object_callable_escape_reclamation(void) {
    vj_native_runtime_cleanup();
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub), 0,
                                nullptr);
    int64_t const outer = vj_rt_object_new_typed(1, 0);
    int64_t nodes[94];
    for (int i = 0; i < 93; ++i) {
        nodes[i] = vj_rt_object_new_typed(1, 0);
    }
    nodes[93] = vj_rt_object_new_typed(2, 0);
    TEST_ASSERT(env != nullptr && outer != 0,
                "ninety-five-node cyclic object callable inputs should allocate");
    for (int i = 0; i < 94; ++i) {
        TEST_ASSERT(nodes[i] != 0, "ninety-five-node cyclic object nodes should allocate");
    }

    vj_rt_object_set_field(outer, 0, nodes[0]);
    for (int i = 0; i < 93; ++i) {
        vj_rt_object_set_field(nodes[i], 0, nodes[i + 1]);
    }
    vj_rt_object_set_field(nodes[93], 0, outer);
    vj_rt_object_set_field(nodes[93], 1, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-five-node cycle should retain its callable field after source release");

    int64_t recovered = outer;
    for (int i = 0; i < 94; ++i) {
        recovered = vj_rt_object_get_field(recovered, 0);
    }
    int64_t const first = vj_rt_object_get_field(recovered, 1);
    int64_t const direct = vj_rt_object_get_field(nodes[93], 1);
    TEST_ASSERT(recovered == nodes[93] && first != 0 && direct != 0,
                "ninety-five-node cycle should expose the callable through graph and direct paths");
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "ninety-five-node cycle cleanup should preserve both escaped aliases");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)first));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "first ninety-five-node cycle alias release should preserve the second alias");
    vj_closure_release(reinterpret_cast<void*>((uintptr_t)direct));
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "final ninety-five-node cycle alias release should reclaim the environment");
}

static void test_nan_boxing_preserves_ieee_nan_as_double(void) {
    for (double const number : {std::numeric_limits<double>::quiet_NaN(),
                                -std::numeric_limits<double>::quiet_NaN(),
                                std::numeric_limits<double>::signaling_NaN()}) {
        int64_t const bits = vj::runtime::native_box_float_value_impl(number);
        VjValue const value{static_cast<uint64_t>(bits)};
        TEST_ASSERT(vj_is_double(value), "native NaN boxing must retain numeric type");
        TEST_ASSERT(vj_is_number(value), "native NaN boxing must retain number type");
        TEST_ASSERT(std::isnan(vj::runtime::native_unbox_float_value_impl(bits)),
                    "native NaN boxing must preserve IEEE NaN payload semantics");
        TEST_ASSERT(!vj_is_obj(value), "native NaN must not be mistaken for an object tag");
    }
}

int main(void) {
    printf("\n=== Native Runtime String Tests ===\n\n");

    TEST_BEGIN();
    TEST_RUN(test_nan_boxing_preserves_ieee_nan_as_double);
    if (std::getenv("VJ_RUNTIME_FEEDBACK_SHAPE_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_feedback_accepts_dynamic_object_shape);
        TEST_END();
    }
    if (std::getenv("VJ_DISPATCH_TABLE_ONLY") != nullptr) {
        TEST_RUN(test_native_dispatch_exact_table_lifetime);
        TEST_RUN(test_native_http_sidecar_generation_tracks_late_registration);
        TEST_RUN(test_native_http_frame_header_trimmed_text);
        TEST_RUN(test_native_dispatch_contract_identity_and_lifetime);
        TEST_RUN(test_native_dynamic_contract_rejection_and_recovery);
        TEST_RUN(test_native_status_dispatch_scalar_contract);
        TEST_RUN(test_native_dispatch_exact_table_rejects_conflict);
        TEST_RUN(test_native_dispatch_exact_table_concurrent_lookup);
        TEST_END();
    }
    TEST_RUN(test_native_http_frame_header_trimmed_text);
    if (std::getenv("VJ_CLOSURE_SIGNATURE_ONLY") != nullptr) {
        TEST_RUN(test_native_closure_explicit_signature);
        TEST_RUN(test_native_closure_explicit_wide_mixed_signature);
        TEST_RUN(test_native_closure_explicit_tagged_capture);
        TEST_RUN(test_native_closure_explicit_zero_and_variadic);
        TEST_END();
    }
    if (std::getenv("VJ_INTERFACE_OWNERSHIP_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_nested_interface_storage_ownership);
        TEST_RUN(test_native_runtime_interface_returned_root_storage_ownership);
        TEST_RUN(test_native_runtime_interface_aggregate_return_ownership);
        TEST_END();
    }
    if (const char* lifecycle = std::getenv("VJ_JSON_LIFECYCLE_CASE")) {
        if (std::strcmp(lifecycle, "dynamic") == 0) {
            TEST_RUN(test_native_runtime_dynamic_array_nested_json_lifecycle);
        } else if (std::strcmp(lifecycle, "path") == 0) {
            TEST_RUN(test_native_runtime_json_value_path_nested_array_object_ownership);
        } else if (std::strcmp(lifecycle, "boxed") == 0) {
            TEST_RUN(test_native_runtime_boxed_array_nested_json_lifecycle);
        } else if (std::strcmp(lifecycle, "growth") == 0) {
            TEST_RUN(test_native_runtime_boxed_array_growth_ownership);
        } else {
            std::fprintf(stderr, "Unknown JSON lifecycle case: %s\n", lifecycle);
            return 2;
        }
        TEST_END();
    }
    if (std::getenv("VJ_ASYNC_AGGREGATE_OWNERSHIP_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_async_then_external_cancel_nested_aggregate_ownership);
        TEST_RUN(test_native_runtime_async_then_external_cancel_mapped_aggregate_ownership);
        TEST_RUN(test_native_runtime_async_catch_external_cancel_nested_error_ownership);
        TEST_END();
    }
    if (std::getenv("VJ_JSON_NESTED_ARRAY_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_json_nested_array_roundtrip);
        TEST_RUN(test_native_runtime_json_owned_serialization);
        TEST_RUN(test_native_runtime_tagged_any_dynamic_object_json_conversion);
        TEST_RUN(test_native_runtime_dynamic_array_nested_json_lifecycle);
        TEST_RUN(test_native_runtime_json_value_path_nested_array_object_ownership);
        TEST_RUN(test_native_runtime_boxed_array_nested_json_lifecycle);
        TEST_END();
    }
    if (std::getenv("VJ_JSON_OWNERSHIP_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_json_owned_serialization);
        TEST_RUN(test_native_runtime_json_deferred_streaming);
        TEST_RUN(test_native_runtime_json_static_string_slot);
        TEST_RUN(test_native_runtime_json_static_int_string_slot);
        TEST_RUN(test_native_runtime_json_static_array_slot);
        TEST_RUN(test_native_runtime_json_direct_response_array);
        TEST_END();
    }
    if (std::getenv("VJ_JSON_INT_STRING_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_json_static_int_string_slot);
        TEST_END();
    }
    if (std::getenv("VJ_JSON_RESPONSE_FIELDS_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_json_nested_scope_array_consumption);
        TEST_RUN(test_native_runtime_json_response_fields);
        TEST_RUN(test_native_runtime_json_response_fields_callback);
        TEST_RUN(test_native_runtime_json_response_fields_owned_callback);
        TEST_RUN(test_native_runtime_json_response_fields_with_api_headers);
        TEST_RUN(test_native_runtime_response_frame_identity_slots);
        TEST_RUN(test_native_runtime_response_frame_reply_capability);
        TEST_RUN(test_native_runtime_json_response_fields_with_api_headers_and_status);
        TEST_RUN(test_native_runtime_json_response_fields_with_custom_headers);
        TEST_RUN(test_native_runtime_json_direct_response_array);
        TEST_RUN(test_native_runtime_json_nested_response_object);
        TEST_RUN(test_native_runtime_json_nested_response_object_rejects_invalid_descriptor);
        TEST_RUN(test_native_runtime_json_conditional_response_fields);
        TEST_END();
    }
    if (std::getenv("VJ_JSON_TYPED_SHAPE_ONLY") != nullptr) {
        TEST_RUN(test_native_runtime_json_typed_shape_cache);
        TEST_END();
    }
    // Keep a focused entry point for the native externally-owned handle
    // cleanup contract; the full suite also runs this case below.
    if (std::getenv("VJ_SOCKET_CLEANUP_ONLY") != nullptr) {
        TEST_RUN(test_native_socket_shutdown_releases_abandoned_listener);
        TEST_END();
    }
    if (std::getenv("VJ_FS_CLEANUP_ONLY") != nullptr) {
        TEST_RUN(test_native_fs_shutdown_releases_abandoned_file);
        TEST_END();
    }
    if (std::getenv("VJ_PROCESS_CLEANUP_ONLY") != nullptr) {
        TEST_RUN(test_native_process_shutdown_releases_abandoned_channel);
        TEST_END();
    }
    if (std::getenv("VJ_DB_CLEANUP_ONLY") != nullptr) {
        TEST_RUN(test_native_db_shutdown_releases_abandoned_connection);
        TEST_RUN(test_native_resource_token_domain_and_kind_contract);
        TEST_END();
    }
    if (std::getenv("VJ_DB_TYPED_ROW_ONLY") != nullptr) {
        TEST_RUN(test_native_db_typed_row_survives_result_release);
        TEST_END();
    }
    if (std::getenv("VJ_DB_TYPED_ROW_COMPACT_ONLY") != nullptr) {
        TEST_RUN(test_native_db_typed_row_compact_storage);
        TEST_END();
    }
    if (std::getenv("VJ_DB_TYPED_ROW_STREAM_ONLY") != nullptr) {
        TEST_RUN(test_native_db_typed_row_stream);
        TEST_END();
    }
    if (std::getenv("VJ_DB_TYPED_ROW_COMPACT_RESET_ONLY") != nullptr) {
        TEST_RUN(test_native_db_typed_row_compact_sidecar_reuse);
        TEST_END();
    }
    TEST_RUN(test_native_runtime_async_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_future_all_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_future_all_rejected_aggregate_cleanup);
    TEST_RUN(test_native_runtime_async_race_then_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_then_source_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_catch_consumed_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_then_cross_thread_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_race_cross_thread_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_derived_future_inherits_source_ownership);
    TEST_RUN(test_native_runtime_async_then_external_cancel_nested_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_then_external_cancel_mapped_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_catch_external_cancel_nested_error_ownership);
    TEST_RUN(test_native_runtime_async_catch_external_cancel_late_recovery_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_catch_recovery_future_all_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_catch_external_cancel_recovery_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_race_external_cancel_late_winner_ownership);
    TEST_RUN(test_native_runtime_async_race_external_cancel_late_error_ownership);
    TEST_RUN(test_native_runtime_async_race_external_cancel_late_catch_error_ownership);
    TEST_RUN(test_native_runtime_async_race_external_cancel_multi_aggregate_sources_ownership);
    TEST_RUN(test_native_runtime_async_race_future_all_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_future_all_race_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_nested_future_all_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_then_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_catch_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_then_all_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_then_race_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_catch_race_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_cancelled_nested_packed_ownership);
    TEST_RUN(test_native_runtime_async_race_cancelled_nested_packed_ownership);
    TEST_RUN(test_native_runtime_async_then_cancelled_nested_packed_ownership);
    TEST_RUN(test_native_runtime_async_catch_cancelled_nested_packed_ownership);
    TEST_RUN(test_native_runtime_async_catch_cancelled_source_packed_ownership);
    TEST_RUN(test_native_runtime_async_race_cancelled_late_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_late_nested_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_catch_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_then_packed_ownership);
    TEST_RUN(test_native_runtime_async_race_external_cancel_then_packed_ownership);
    TEST_RUN(test_native_runtime_async_race_external_cancel_catch_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_race_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_race_catch_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_race_then_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_then_race_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_race_catch_error_packed_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_late_then_error_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_late_catch_error_ownership);
    TEST_RUN(test_native_runtime_async_race_inherits_winner_ownership);
    TEST_RUN(test_native_runtime_async_race_cancelled_winner_ownership);
    TEST_RUN(test_native_runtime_async_future_all_inherits_element_ownership);
    TEST_RUN(test_native_runtime_async_future_all_nested_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_future_all_cancelled_partial_ownership);
    TEST_RUN(test_native_runtime_async_future_all_cancelled_multi_partial_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_partial_ownership);
    TEST_RUN(test_native_runtime_async_future_all_nested_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_late_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_multi_partial_late_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_multi_partial_late_resolution_ownership);
    TEST_RUN(test_native_runtime_async_future_all_external_cancel_multi_partial_source_cancel_ownership);
    TEST_RUN(test_native_runtime_async_nested_task_argument_ownership);
    TEST_RUN(test_native_runtime_async_nested_task_argument_drain_ownership);
    TEST_RUN(test_native_runtime_async_nested_task_argument_cancel_ownership);
    TEST_RUN(test_native_runtime_async_throw_nested_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_cancelled_throw_nested_error_ownership);
    TEST_RUN(test_native_runtime_async_race_then_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_race_winner_then_cancelled_loser_ownership);
    TEST_RUN(test_native_runtime_async_catch_aggregate_ownership);
    TEST_RUN(test_native_runtime_async_catch_typed_error_propagation);
    TEST_RUN(test_native_runtime_async_task_argument_ownership);
    TEST_RUN(test_native_runtime_async_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_nested_typed_error_ownership);
    TEST_RUN(test_native_runtime_async_untyped_external_error_opaque);
    TEST_RUN(test_native_runtime_aggregate_lifetime_cleanup);
    TEST_RUN(test_native_runtime_request_scope_reclaims_temporary_string);
    TEST_RUN(test_native_runtime_closure_lifecycle);
    TEST_RUN(test_native_dispatch_exact_table_lifetime);
    TEST_RUN(test_native_http_sidecar_generation_tracks_late_registration);
    TEST_RUN(test_native_dispatch_contract_identity_and_lifetime);
    TEST_RUN(test_native_http_frame_request_id_borrowed_lookup);
    TEST_RUN(test_native_dynamic_contract_rejection_and_recovery);
    TEST_RUN(test_native_status_dispatch_scalar_contract);
    TEST_RUN(test_native_dispatch_exact_table_rejects_conflict);
    TEST_RUN(test_native_dispatch_exact_table_concurrent_lookup);
    TEST_RUN(test_native_closure_explicit_signature);
    TEST_RUN(test_native_closure_explicit_wide_mixed_signature);
    TEST_RUN(test_native_closure_explicit_tagged_capture);
    TEST_RUN(test_native_closure_explicit_zero_and_variadic);
    TEST_RUN(test_native_runtime_closure_aggregate_capture_ownership);
    TEST_RUN(test_native_runtime_closure_release_automatic_aggregate_reclamation);
    TEST_RUN(test_native_runtime_closure_cell_mutation_aggregate_ownership);
    TEST_RUN(test_native_runtime_closure_cell_mutation_legacy_array_ownership);
    TEST_RUN(test_native_runtime_closure_cell_release_automatic_aggregate_reclamation);
    TEST_RUN(test_native_runtime_closure_cell_lexical_ownership);
    TEST_RUN(test_native_runtime_closure_cell_exception_unwind);
    TEST_RUN(test_native_runtime_interface_lifecycle);
    TEST_RUN(test_native_runtime_interface_aggregate_automatic_reclamation);
    TEST_RUN(test_native_runtime_nested_interface_storage_ownership);
    TEST_RUN(test_native_runtime_interface_returned_root_storage_ownership);
    TEST_RUN(test_native_runtime_interface_aggregate_return_ownership);
    TEST_RUN(test_native_runtime_native_exception_aggregate_ownership);
    TEST_RUN(test_native_runtime_returned_aggregate_ownership);
    TEST_RUN(test_native_runtime_stored_aggregate_ownership);
    TEST_RUN(test_native_runtime_nested_stored_aggregate_alias_ownership);
    TEST_RUN(test_native_runtime_late_nested_stored_aggregate_ownership);
    TEST_RUN(test_native_runtime_clone_merge_stored_aggregate_ownership);
    TEST_RUN(test_native_runtime_parse_stored_aggregate_ownership);
    TEST_RUN(test_native_runtime_object_closure_field_lifecycle);
    TEST_RUN(test_native_runtime_object_closure_field_read_lifecycle);
    TEST_RUN(test_native_runtime_named_object_closure_field_read_lifecycle);
    TEST_RUN(test_native_runtime_object_field_name_replacement);
    TEST_RUN(test_native_runtime_static_object_field_name);
    TEST_RUN(test_native_runtime_object_field_name_after_growth);
    TEST_RUN(test_native_runtime_object_json_set_nested_ownership);
    TEST_RUN(test_native_runtime_json_sidecar_closure_lifecycle);
    TEST_RUN(test_native_runtime_json_sidecar_serializable_clone_merge);
    TEST_RUN(test_native_runtime_json_sidecar_nested_aggregate_lifecycle);
    TEST_RUN(test_native_runtime_dynamic_object_nested_json_field_lifecycle);
    TEST_RUN(test_native_runtime_tagged_any_dynamic_object_lifecycle);
    TEST_RUN(test_native_runtime_tagged_any_dynamic_object_json_conversion);
    TEST_RUN(test_native_runtime_tagged_any_dynamic_object_text_conversion);
    TEST_RUN(test_native_runtime_tagged_callable_object_escape_reclamation);
    TEST_RUN(test_native_runtime_tagged_callable_object_multiple_alias_reclamation);
    TEST_RUN(test_native_runtime_nested_tagged_callable_object_escape_reclamation);
    TEST_RUN(test_native_runtime_deep_nested_tagged_callable_object_escape_reclamation);
    TEST_RUN(test_native_runtime_four_level_tagged_callable_object_escape_reclamation);
    TEST_RUN(test_native_runtime_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_cyclic_object_multiple_callable_alias_reclamation);
    TEST_RUN(test_native_runtime_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_nine_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_ten_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_eleven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twelve_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_thirteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_fourteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_fifteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_sixteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_seventeen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_eighteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_nineteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_one_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_twenty_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_three_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_four_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_five_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_six_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_seven_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_eight_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_thirty_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_three_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_four_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_five_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_six_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_seven_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_eight_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_forty_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_three_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_four_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_five_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_six_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_seven_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_eight_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_fifty_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_three_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_four_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_five_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_six_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_seven_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_eight_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_sixty_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_three_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_four_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_five_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_six_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_seven_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_eight_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_seventy_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_three_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_four_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_five_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_six_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_seven_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_eight_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_eighty_nine_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_ninety_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_ninety_one_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_ninety_two_node_cyclic_object_callable_escape_reclamation);
TEST_RUN(test_native_runtime_ninety_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_ninety_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_ninety_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_ninety_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_ninety_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_ninety_nine_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_one_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_nine_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_ten_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_eleven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twelve_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fourteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_sixteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_seventeen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_eighteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_nineteen_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_one_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_twenty_nine_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_one_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_thirty_nine_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_one_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_forty_nine_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_one_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_two_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_three_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_four_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_six_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_seven_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_one_hundred_fifty_eight_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_intersecting_cycle_shared_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_intersecting_cycle_automatic_async_lifecycle_reclamation);
    TEST_RUN(test_native_runtime_intersecting_cycle_mixed_payload_ownership);
    TEST_RUN(test_native_runtime_async_race_shared_mixed_payload_release_ordering);
    TEST_RUN(test_native_runtime_async_future_all_shared_mixed_payload_late_release_ordering);
    TEST_RUN(test_native_runtime_async_cross_combinator_shared_mixed_payload_settlement_ordering);
    TEST_RUN(test_native_runtime_async_task_argument_derived_cancellation_ownership);
    TEST_RUN(test_native_runtime_ninety_five_node_cyclic_object_callable_escape_reclamation);
    TEST_RUN(test_native_runtime_dynamic_object_remove_releases_sidecar);
    TEST_RUN(test_native_runtime_raw_dynamic_object_closure_replacement_transaction);
    TEST_RUN(test_native_runtime_raw_dynamic_array_closure_replacement_transaction);
    TEST_RUN(test_native_runtime_dynamic_object_serializable_replacement_releases_sidecar);
    TEST_RUN(test_native_runtime_dynamic_object_sidecar_growth);
    TEST_RUN(test_native_runtime_dynamic_array_nested_json_lifecycle);
    TEST_RUN(test_native_runtime_array_iterator_closure_lifecycle);
    TEST_RUN(test_native_runtime_array_iterator_collection_ownership);
    TEST_RUN(test_native_runtime_tagged_callable_array_escape_reclamation);
    TEST_RUN(test_native_runtime_tagged_callable_array_multiple_alias_reclamation);
    TEST_RUN(test_native_runtime_nested_tagged_callable_array_escape_reclamation);
    TEST_RUN(test_native_runtime_deep_nested_tagged_callable_array_escape_reclamation);
    TEST_RUN(test_native_runtime_boxed_tagged_callable_array_escape_reclamation);
    TEST_RUN(test_native_runtime_legacy_json_array_get_closure_lifecycle);
    TEST_RUN(test_native_runtime_full_signed_integer_boxing);
    TEST_RUN(test_native_runtime_json_owned_serialization);
    TEST_RUN(test_native_runtime_json_static_string_slot);
    TEST_RUN(test_native_runtime_json_static_int_string_slot);
    TEST_RUN(test_native_runtime_json_static_array_slot);
    TEST_RUN(test_native_runtime_json_response_fields);
    TEST_RUN(test_native_runtime_json_direct_response_array);
    TEST_RUN(test_native_runtime_json_nested_response_object);
    TEST_RUN(test_native_runtime_json_nested_response_object_rejects_invalid_descriptor);
    TEST_RUN(test_native_runtime_json_conditional_response_fields);
    TEST_RUN(test_native_runtime_json_response_fields_callback);
    TEST_RUN(test_native_runtime_json_response_fields_owned_callback);
    TEST_RUN(test_native_runtime_json_response_fields_with_api_headers);
    TEST_RUN(test_native_runtime_response_frame_identity_slots);
    TEST_RUN(test_native_runtime_response_frame_reply_capability);
    TEST_RUN(test_native_runtime_json_response_fields_with_api_headers_and_status);
    TEST_RUN(test_native_runtime_json_response_fields_with_custom_headers);
    TEST_RUN(test_native_runtime_json_response_fields_deep_nesting);
    TEST_RUN(test_native_runtime_json_value_path_array_ownership);
    TEST_RUN(test_native_runtime_json_nested_array_roundtrip);
    TEST_RUN(test_native_runtime_json_child_aggregate_storage_ownership);
    TEST_RUN(test_native_runtime_json_value_path_sidecar_ownership);
    TEST_RUN(test_native_runtime_json_value_path_dynamic_object_ownership);
    TEST_RUN(test_native_runtime_json_value_path_failed_intermediate_ownership);
    TEST_RUN(test_native_runtime_json_value_path_nested_array_object_ownership);
    TEST_RUN(test_native_runtime_legacy_array_growth_ownership);
    TEST_RUN(test_native_runtime_legacy_array_json_set_nested_ownership);
    TEST_RUN(test_native_runtime_boxed_array_json_set_nested_ownership);
    TEST_RUN(test_native_runtime_json_array_push_contract);
    TEST_RUN(test_native_runtime_boxed_array_growth_ownership);
    TEST_RUN(test_native_runtime_json_array_slice_storage_ownership);
    TEST_RUN(test_native_runtime_json_object_keys_storage_ownership);
    TEST_RUN(test_native_runtime_json_typed_accessor_fallback_storage_ownership);
    TEST_RUN(test_native_runtime_boxed_array_nested_json_lifecycle);
    TEST_RUN(test_native_runtime_boxed_array_ordering);
    TEST_RUN(test_native_runtime_boxed_array_contains_json);
    TEST_RUN(test_native_runtime_boxed_array_contains_nested_array);
    TEST_RUN(test_native_runtime_legacy_array_contains_nested_array);
    TEST_RUN(test_native_runtime_boxed_array_contains_legacy_nested_array);
    TEST_RUN(test_native_runtime_cyclic_array_equality);
    TEST_RUN(test_native_runtime_dynamic_object_array_equality);
    TEST_RUN(test_native_runtime_dynamic_object_field_matching);
    TEST_RUN(test_native_runtime_cyclic_dynamic_object_equality);
    TEST_RUN(test_native_runtime_string_binary_safety);
    TEST_RUN(test_native_runtime_concat_parts);
    TEST_RUN(test_native_runtime_concat_parts_rejection);
    TEST_RUN(test_native_runtime_string_equals);
    TEST_RUN(test_native_runtime_file_binary_safety);
    TEST_RUN(test_native_runtime_array_value_semantics);
    TEST_RUN(test_native_runtime_array_null_input_semantics);
    TEST_RUN(test_native_runtime_aggregate_constructor_overflow_rejection);
    TEST_RUN(test_native_runtime_array_new_with_capacity_keeps_length_zero);
    TEST_RUN(test_native_runtime_boxed_string_length_overflow_rejection);
    TEST_RUN(test_native_runtime_response_state_scales_past_legacy_slot_cap);
    TEST_RUN(test_native_runtime_response_mark_sent_requires_existing_state);
    TEST_RUN(test_native_runtime_rate_limit_state_scales_past_legacy_slot_cap);
    TEST_RUN(test_native_runtime_rate_limit_keys_are_case_insensitive);
    TEST_RUN(test_native_task_handle_abi_contract);
    TEST_RUN(test_native_task_owner_spawn_and_pump);
    TEST_RUN(test_native_task_state_wait_and_cancel_contract);
    TEST_RUN(test_native_task_timeout_then_owner_completion);
    TEST_RUN(test_native_task_shutdown_releases_abandoned_pending_task);
    TEST_RUN(test_native_socket_shutdown_releases_abandoned_listener);
    TEST_RUN(test_native_fs_shutdown_releases_abandoned_file);
    TEST_RUN(test_native_process_shutdown_releases_abandoned_channel);
    TEST_RUN(test_native_db_shutdown_releases_abandoned_connection);
    TEST_RUN(test_native_resource_token_domain_and_kind_contract);
    TEST_RUN(test_native_db_string_view_preserves_bytes);
    TEST_RUN(test_native_db_string_single_query);
    TEST_RUN(test_native_db_i64_single_query);
    TEST_RUN(test_native_db_i64_pair_query);
    TEST_RUN(test_native_db_typed_row_survives_result_release);
    TEST_RUN(test_native_db_typed_row_compact_storage);
    TEST_RUN(test_native_db_typed_row_stream);
    TEST_RUN(test_native_runtime_json_nested_scope_array_consumption);
    TEST_RUN(test_native_db_typed_row_compact_sidecar_reuse);
    TEST_RUN(test_native_task_repeated_reads_and_invalid_handles);
    TEST_RUN(test_native_task_aggregate_result_ownership);
    TEST_RUN(test_native_task_cleanup_releases_handles);
    TEST_END();
}

static void test_native_socket_shutdown_releases_abandoned_listener(void) {
    vj_native_runtime_cleanup();
    VjNativeString* host = vj_string_from_bytes("127.0.0.1", 9);
    TEST_ASSERT(host != nullptr, "native socket cleanup fixture should allocate host");
    int64_t const listener = vj_native_socket_listen_tcp(host, 0);
    free(host);
    TEST_ASSERT(listener > 0 && vj_native_socket_is_listener(static_cast<uint64_t>(listener)),
                "native socket cleanup fixture should open a listener");
    int64_t const port = vj_native_socket_local_port(static_cast<uint64_t>(listener));
    TEST_ASSERT(port > 0, "native socket cleanup fixture should observe the bound port");

    vj_native_runtime_cleanup();
    TEST_ASSERT(!vj_native_socket_is_listener(static_cast<uint64_t>(listener)) &&
                    vj_native_socket_local_port(static_cast<uint64_t>(listener)) < 0 &&
                    !vj_native_socket_close(static_cast<uint64_t>(listener)),
                "runtime cleanup must invalidate and reject the abandoned listener");

    host = vj_string_from_bytes("127.0.0.1", 9);
    TEST_ASSERT(host != nullptr, "native socket cleanup fixture should reallocate host");
    int64_t const rebound = vj_native_socket_listen_tcp(host, port);
    free(host);
    TEST_ASSERT(rebound > 0 &&
                    vj_native_socket_is_listener(static_cast<uint64_t>(rebound)),
                "runtime cleanup must release the abandoned listener fd for rebinding");
    TEST_ASSERT(vj_native_socket_close(static_cast<uint64_t>(rebound)),
                "rebound listener should close through its owner");
    vj_native_runtime_cleanup();
}

static void test_native_fs_shutdown_releases_abandoned_file(void) {
    vj_native_runtime_cleanup();
    char const* path_text = "/tmp/vj-p302-fs-cleanup";
    std::remove(path_text);
    VjNativeString* path = vj_string_from_bytes(path_text, std::strlen(path_text));
    VjNativeString* mode = vj_string_from_bytes("w+", 2);
    TEST_ASSERT(path != nullptr && mode != nullptr,
                "native filesystem cleanup fixture should allocate open inputs");
    int64_t const handle = vj_fs_open(path, mode);
    free(mode);
    TEST_ASSERT(handle > 0 && vj_fs_is_open(handle),
                "native filesystem cleanup fixture should open a file");
    TEST_ASSERT(!vj_fs_is_open(1) && !vj_fs_close_handle(1),
                "plain integers must not be accepted as filesystem resources");

    vj_native_runtime_cleanup();
    TEST_ASSERT(!vj_fs_is_open(handle) && !vj_fs_close_handle(handle),
                "runtime cleanup must invalidate and reject the abandoned file");

    mode = vj_string_from_bytes("w+", 2);
    TEST_ASSERT(mode != nullptr, "native filesystem cleanup fixture should reallocate mode");
    int64_t const reopened = vj_fs_open(path, mode);
    free(mode);
    TEST_ASSERT(reopened > 0 && vj_fs_is_open(reopened),
                "runtime cleanup must leave the path reusable");
    TEST_ASSERT(vj_fs_close_handle(reopened), "reopened file should close through its owner");
    TEST_ASSERT(vj_fs_remove(path) != 0, "filesystem cleanup fixture should remove its temp path");
    free(path);
    vj_native_runtime_cleanup();
}

static void test_native_process_shutdown_releases_abandoned_channel(void) {
#ifdef _WIN32
    return;
#else
    vj_native_runtime_cleanup();
    VjNativeString* program = vj_string_from_bytes("/bin/cat", 8);
    int64_t const args = vj_array_new();
    TEST_ASSERT(program != nullptr && args != 0,
                "native process cleanup fixture should allocate spawn inputs");
    VjNativeProcessHandle const process = vj_process_spawn_channel(program, args);
    free(program);
    TEST_ASSERT(process != VJ_NATIVE_PROCESS_HANDLE_INVALID &&
                    vj_process_has_channel(process),
                "native process cleanup fixture should open an abandoned channel");

    vj_native_runtime_cleanup();
    TEST_ASSERT(!vj_process_has_channel(process) &&
                    !vj_process_is_process(process) &&
                    !vj_process_close(process),
                "runtime cleanup must reap and reject the abandoned channel");
    vj_native_runtime_cleanup();
#endif
}

static void test_native_db_shutdown_releases_abandoned_connection(void) {
    vj_native_runtime_cleanup();
    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    TEST_ASSERT(url != nullptr, "native database cleanup fixture should allocate URL");
    int64_t const connection = vj_native_db_connect(url);
    TEST_ASSERT(connection >= 0 && vj_native_db_active_handle_count() == 1,
                "native database cleanup fixture should open one connection");
    TEST_ASSERT(vj_native_db_close(1) == 0,
                "plain integers must not be accepted as database connections");

    TEST_ASSERT(vj_native_db_close(connection) == 1,
                "live database token should close its own connection");
    int64_t const replacement = vj_native_db_connect(url);
    free(url);
    TEST_ASSERT(replacement >= 0 && replacement != connection,
                "reused DB slot must receive a fresh sequence token");
    TEST_ASSERT(vj_native_db_close(connection) == 0,
                "stale token must not close a replacement connection");
    TEST_ASSERT(vj_native_db_close(replacement) == 1,
                "replacement token must still close its own live connection");

    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_native_db_active_handle_count() == 0 &&
                    vj_native_db_close(replacement) == 0,
                "runtime cleanup must remove and reject the abandoned connection");
    vj_native_runtime_cleanup();
}

static void test_native_resource_token_domain_and_kind_contract(void) {
    using vj::runtime::VjNativeResourceDomain;
    using vj::runtime::vj_native_resource_make_token;
    using vj::runtime::vj_native_resource_token_kind;
    using vj::runtime::vj_native_resource_token_matches;

    int64_t const db_connection =
        vj_native_resource_make_token(VjNativeResourceDomain::Database, 1, 7);
    int64_t const db_result =
        vj_native_resource_make_token(VjNativeResourceDomain::Database, 2, 8);
    int64_t const filesystem_file =
        vj_native_resource_make_token(VjNativeResourceDomain::Filesystem, 1, 9);
    TEST_ASSERT(db_connection > 0 &&
                    vj_native_resource_token_matches(
                        db_connection, VjNativeResourceDomain::Database, 1),
                "database connection token must match its exact domain and kind");
    TEST_ASSERT(!vj_native_resource_token_matches(
                    db_connection, VjNativeResourceDomain::Database, 2) &&
                    !vj_native_resource_token_matches(
                        db_result, VjNativeResourceDomain::Database, 1),
                "database token kind must not be confused with another DB resource");
    TEST_ASSERT(!vj_native_resource_token_matches(
                    filesystem_file, VjNativeResourceDomain::Database),
                "filesystem token must not be accepted by the database owner");
    TEST_ASSERT(!vj_native_resource_token_matches(
                    1, VjNativeResourceDomain::Database) &&
                    vj_native_resource_make_token(
                        VjNativeResourceDomain::Database, 1, 0) == 0,
                "plain integers and zero-sequence tokens must be rejected");
    TEST_ASSERT(vj_native_resource_token_kind(db_result) == 2,
                "token kind extraction must preserve the resource kind");
}

static void test_native_db_string_view_preserves_bytes(void) {
    vj_native_runtime_cleanup();
    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] = "SELECT CAST(X'610062' AS TEXT), '', NULL";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database string-view fixture should allocate inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query(connection, sql);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database string-view fixture should return a row");

    VjNativeString* embedded = vj_native_db_get_str(result, 0);
    VjNativeString* empty = vj_native_db_get_str(result, 1);
    VjNativeString* null_value = vj_native_db_get_str(result, 2);
    TEST_ASSERT(embedded != nullptr && vj_native_string_length(embedded) == 3 &&
                    std::memcmp(vj_native_string_data(embedded), "a\0b", 3) == 0,
                "native database string view should preserve embedded NUL bytes");
    TEST_ASSERT(empty != nullptr && vj_native_string_length(empty) == 0,
                "native database string view should preserve empty text");
    TEST_ASSERT(null_value != nullptr && vj_native_string_length(null_value) == 0,
                "native database string view should preserve legacy null-to-empty behavior");
    free(embedded);
    free(empty);
    free(null_value);
    TEST_ASSERT(vj_native_db_result_free(result) == 1 && vj_native_db_close(connection) == 1,
                "native database string-view fixture should release its handles");
    vj_native_runtime_cleanup();
}

static void test_native_db_i64_pair_query(void) {
    vj_native_runtime_cleanup();
    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] = "SELECT ? + ?";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database i64 pair fixture should allocate inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query_params_i64_pair(connection, sql, 7, 35);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database i64 pair query should return a row");
    TEST_ASSERT(vj_native_db_get_int(result, 0) == 42,
                "native database i64 pair query should bind both raw integer arguments");
    TEST_ASSERT(vj_native_db_result_free(result) == 1 && vj_native_db_close(connection) == 1,
                "native database i64 pair fixture should release its handles");
    vj_native_runtime_cleanup();
}

static void test_native_db_i64_single_query(void) {
    vj_native_runtime_cleanup();
    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] = "SELECT ?";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database i64 single fixture should allocate inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query_params_i64_single(connection, sql, 42);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database i64 single query should return a row");
    TEST_ASSERT(vj_native_db_get_int(result, 0) == 42,
                "native database i64 single query should bind the raw integer argument");
    TEST_ASSERT(vj_native_db_result_free(result) == 1 && vj_native_db_close(connection) == 1,
                "native database i64 single fixture should release its handles");
    vj_native_runtime_cleanup();
}

static void test_native_db_string_single_query(void) {
    vj_native_runtime_cleanup();
    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] = "SELECT ?";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    VjNativeString* value = vj_string_from_bytes("fixture-one", 11);
    TEST_ASSERT(url != nullptr && sql != nullptr && value != nullptr,
                "native database string single fixture should allocate inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query_params_string_single(connection, sql, value);
    VjNativeString invalid = *value;
    invalid.length = -1;
    TEST_ASSERT(vj_native_db_query_params_string_single(connection, sql, &invalid) == -1,
                "native database string single query should reject negative lengths");
    free(url);
    free(sql);
    free(value);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database string single query should return a row");
    VjNativeString* returned = vj_native_db_get_str(result, 0);
    TEST_ASSERT(returned != nullptr && vj_native_string_length(returned) == 11 &&
                    std::memcmp(vj_native_string_data(returned), "fixture-one", 11) == 0,
                "native database string single query should bind the raw string argument");
    free(returned);
    TEST_ASSERT(vj_native_db_result_free(result) == 1 && vj_native_db_close(connection) == 1,
                "native database string single fixture should release its handles");
    vj_native_runtime_cleanup();
}

static void test_native_db_typed_row_survives_result_release(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_types_init(),
                "native database typed-row fixture should initialize types");

    VjTypeFieldInfo fields[3]{};
    fields[0].name = "id";
    fields[0].type_id = vj_type_string();
    fields[0].index = 0;
    fields[1].name = "title";
    fields[1].type_id = vj_type_string();
    fields[1].index = 1;
    fields[2].name = "empty";
    fields[2].type_id = vj_type_string();
    fields[2].index = 2;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_STRUCT;
    info.name = "NativeDbTypedRowReleaseFixture";
    info.fields = fields;
    info.field_count = 3;
    uint32_t const type_id = vj_type_register(&info);
    TEST_ASSERT(type_id != 0,
                "native database typed-row fixture should register its row type");
    uint32_t const emitted_type_id = vj_user_exception_type_id(
        info.name, std::strlen(info.name));
    TEST_ASSERT(emitted_type_id != type_id,
                "native database typed-row fixture should use the emitted type ID");

    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] =
        "SELECT 7, 'alpha', '' UNION ALL SELECT 8, 'beta', '' "
        "UNION ALL SELECT 9, 'gamma', ''";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database typed-row fixture should allocate query inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query(connection, sql);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database typed-row fixture should return a row");

    int64_t const field_specs[] = {
        static_cast<int64_t>((UINT64_C(1) << 32) | 0),
        1,
        2,
    };
    int64_t array = vj_array_new();
    TEST_ASSERT(array != 0,
                "native database typed-row fixture should allocate an array");
    array = vj_array_push_typed_db_row(
        array, result, 3, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(array != 0 && vj_array_len(array) == 1,
                "native database typed-row fixture should append one typed row");
    char const* json_profile = std::getenv("VJ_JSON_PROFILE");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const reserve_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(reserve_profile.typed_row_sidecar_reserves == 1,
                    "native database typed-row fixture should reserve sidecar slots from array capacity");
    }

    TEST_ASSERT(vj_native_db_next(result) == 1,
                "native database typed-row fixture should return the second row");
    array = vj_array_push_typed_db_row(
        array, result, 3, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(array != 0 && vj_array_len(array) == 2,
                "native database typed-row fixture should reuse a validated row plan");

    TEST_ASSERT(vj_native_db_next(result) == 1,
                "native database typed-row fixture should return the third row");
    int64_t const remapped_field_specs[] = {
        1,
        static_cast<int64_t>((UINT64_C(1) << 32) | 0),
        2,
    };
    array = vj_array_push_typed_db_row(
        array, result, 3, static_cast<int64_t>(emitted_type_id), remapped_field_specs);
    TEST_ASSERT(array != 0 && vj_array_len(array) == 3,
                "native database typed-row fixture should append a remapped second row");

    TEST_ASSERT(vj_native_db_result_free(result) == 1 &&
                    vj_native_db_close(connection) == 1,
                "native database typed-row fixture should release the source result");

    json_profile = std::getenv("VJ_JSON_PROFILE");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const sidecar_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(sidecar_profile.typed_row_sidecar_growths == 0,
                    "native database typed-row fixture should not grow reserved sidecars");
    }

    int64_t const wrapper = vj_builtin_json_static_object_new();
    VjNativeString* key = vj_string_from_bytes("items", 5);
    TEST_ASSERT(wrapper != 0 && key != nullptr &&
                    vj_builtin_json_static_object_set_array(wrapper, key, array),
                "native database typed-row fixture should build a JSON wrapper");
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(vj::runtime::native_builtin_json_stringify_value_owned_impl(wrapper, &output),
                "native database typed-row fixture should stream after result release");
    constexpr char expected[] =
        "{\"items\":[{\"id\":\"7\",\"title\":\"alpha\",\"empty\":\"\"},"
        "{\"id\":\"8\",\"title\":\"beta\",\"empty\":\"\"},"
        "{\"id\":\"gamma\",\"title\":\"9\",\"empty\":\"\"}]}";
    TEST_ASSERT(output.size() == sizeof(expected) - 1 &&
                    std::memcmp(output.data(), expected, sizeof(expected) - 1) == 0,
                "native database typed-row fixture should preserve all copied fields");

    int64_t const row = vj_array_get_at(array, 0);
    int64_t const id = vj_rt_object_get_field(row, 0);
    int64_t const title = vj_rt_object_get_field(row, 1);
    int64_t const empty = vj_rt_object_get_field(row, 2);
    VjNativeString* const id_string = vj_unbox_string_value(id);
    VjNativeString* const title_string = vj_unbox_string_value(title);
    VjNativeString* const empty_string = vj_unbox_string_value(empty);
    TEST_ASSERT(id_string != nullptr && title_string != nullptr && empty_string != nullptr &&
                    vj_native_string_length(id_string) == 1 &&
                    std::memcmp(vj_native_string_data(id_string), "7", 1) == 0 &&
                    vj_native_string_length(title_string) == 5 &&
                    std::memcmp(vj_native_string_data(title_string), "alpha", 5) == 0 &&
                    vj_native_string_length(empty_string) == 0,
                "native database typed-row fixture should materialize stable fields on demand");

    int64_t const second_row = vj_array_get_at(array, 1);
    int64_t const second_id = vj_rt_object_get_field(second_row, 0);
    int64_t const second_title = vj_rt_object_get_field(second_row, 1);
    VjNativeString* const second_id_string = vj_unbox_string_value(second_id);
    VjNativeString* const second_title_string = vj_unbox_string_value(second_title);
    TEST_ASSERT(second_id_string != nullptr && second_title_string != nullptr &&
                    vj_native_string_length(second_id_string) == 1 &&
                    std::memcmp(vj_native_string_data(second_id_string), "8", 1) == 0 &&
                    vj_native_string_length(second_title_string) == 4 &&
                    std::memcmp(vj_native_string_data(second_title_string), "beta", 4) == 0,
                "native database typed-row fixture should reuse a validated row plan");

    int64_t const third_row = vj_array_get_at(array, 2);
    int64_t const third_id = vj_rt_object_get_field(third_row, 0);
    int64_t const third_title = vj_rt_object_get_field(third_row, 1);
    VjNativeString* const third_id_string = vj_unbox_string_value(third_id);
    VjNativeString* const third_title_string = vj_unbox_string_value(third_title);
    TEST_ASSERT(third_id_string != nullptr && third_title_string != nullptr &&
                    vj_native_string_length(third_id_string) == 5 &&
                    std::memcmp(vj_native_string_data(third_id_string), "gamma", 5) == 0 &&
                    vj_native_string_length(third_title_string) == 1 &&
                    std::memcmp(vj_native_string_data(third_title_string), "9", 1) == 0,
                "native database typed-row fixture should validate a changed field mapping");

    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_db_typed_row_compact_storage(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_types_init(),
                "native database compact-row fixture should initialize types");

    VjTypeFieldInfo fields[2]{};
    fields[0].name = "id";
    fields[0].type_id = vj_type_string();
    fields[0].index = 0;
    fields[1].name = "title";
    fields[1].type_id = vj_type_string();
    fields[1].index = 1;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_STRUCT;
    info.name = "NativeDbTypedRowCompactFixture";
    info.fields = fields;
    info.field_count = 2;
    uint32_t const type_id = vj_type_register(&info);
    TEST_ASSERT(type_id != 0,
                "native database compact-row fixture should register its row type");
    uint32_t const emitted_type_id = vj_user_exception_type_id(
        info.name, std::strlen(info.name));
    VjTypeInfo alternate_info = info;
    alternate_info.name = "NativeDbTypedRowCompactFixtureAlternate";
    uint32_t const alternate_type_id = vj_type_register(&alternate_info);
    TEST_ASSERT(alternate_type_id != 0,
                "native database compact-row fixture should register an alternate row shape");
    uint32_t const alternate_emitted_type_id = vj_user_exception_type_id(
        alternate_info.name, std::strlen(alternate_info.name));

    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] = "SELECT '7', 'alpha'";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database compact-row fixture should allocate query inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query(connection, sql);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database compact-row fixture should return one row");

    int64_t const field_specs[] = {0, 1};
    char const* json_profile = std::getenv("VJ_JSON_PROFILE");
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    int64_t array = vj_array_new_typed_db_rows_with_capacity(4);
    TEST_ASSERT(array != 0,
                "native database compact-row fixture should allocate typed storage");
    array = vj_array_push_typed_db_row_direct(
        array, result, 2, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(array != 0 && vj_array_len(array) == 1,
                "native database compact-row fixture should append one typed row");

    int64_t const generic_array = vj_array_new();
    TEST_ASSERT(generic_array != 0 &&
                    vj_array_push_typed_db_row_direct(
                        generic_array, result, 2, static_cast<int64_t>(emitted_type_id),
                        field_specs) == generic_array &&
                    vj_array_len(generic_array) == 0,
                "native database direct row ABI should reject generic array storage");

    vj::runtime::NativeJsonBuffer output;
    VjNativeString* key = vj_string_from_bytes("items", 5);
    vj::runtime::NativeJsonResponseField const response_fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_typed_array),
         array},
    };
    TEST_ASSERT(key != nullptr && vj::runtime::native_json_stream_response_fields_impl(
                    response_fields, 1, &output),
                "native database compact-row fixture should stream without promotion");
    constexpr char expected[] = "{\"items\":[{\"id\":\"7\",\"title\":\"alpha\"}]}";
    TEST_ASSERT(output.size() == sizeof(expected) - 1 &&
                    std::memcmp(output.data(), expected, sizeof(expected) - 1) == 0,
                "native database compact-row fixture should preserve typed JSON output");

    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const compact_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(compact_profile.typed_db_compact_array_allocations == 1 &&
                        compact_profile.typed_db_compact_array_promotions == 0,
                    "native database compact-row fixture should keep the JSON path compact");
        TEST_ASSERT(compact_profile.typed_db_row_ownership_elisions == 1,
                    "native database rows should omit the unused managed ownership sidecar");
        TEST_ASSERT(compact_profile.typed_db_row_field_slot_elisions == 1,
                    "native database rows should omit null typed field slots until promotion");
        TEST_ASSERT(compact_profile.typed_db_row_descriptor_elisions == 1,
                    "native database rows should omit per-row descriptors while homogeneous");
        TEST_ASSERT(compact_profile.typed_db_row_direct_handle_fast_paths == 1,
                    "native database compact-row fixture should use the direct row handle ABI");
        TEST_ASSERT(compact_profile.typed_row_byte_sidecar_growths >= 1,
                    "native database compact-row fixture should measure initial byte-sidecar growth");
        TEST_ASSERT(compact_profile.response_array_handle_fast_paths == 0 &&
                        compact_profile.response_array_direct_handle_fast_paths == 1,
                    "native database compact-row fixture should use the direct response array handle ABI");
        TEST_ASSERT(compact_profile.response_writer_reservations == 1 &&
                        compact_profile.response_writer_capacity_growths == 0,
                    "native database compact-row fixture should reserve the exact JSON body capacity");
        TEST_ASSERT(compact_profile.typed_array_exact_size_fast_paths == 1,
                    "native database compact-row fixture should use the producer-maintained JSON size");
    }

    vj::runtime::NativeJsonResponseField const invalid_direct_fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_typed_array),
         generic_array},
    };
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(!vj::runtime::native_json_stream_response_fields_impl(
                    invalid_direct_fields, 1, &output) && output.size() == 0,
                "native database direct response ABI should reject generic array storage");

    vj::runtime::native_json_typed_shape_profile_reset_impl();
    int64_t shape_array = vj_array_new_typed_db_rows_with_capacity(4);
    TEST_ASSERT(shape_array != 0,
                "native database compact-row fixture should allocate the shape-control array");
    shape_array = vj_array_push_typed_db_row_direct(
        shape_array, result, 2, static_cast<int64_t>(emitted_type_id), field_specs);
    shape_array = vj_array_push_typed_db_row_direct(
        shape_array, result, 2, static_cast<int64_t>(alternate_emitted_type_id), field_specs);
    TEST_ASSERT(shape_array != 0 && vj_array_len(shape_array) == 2,
                "native database compact-row fixture should promote before a shape mismatch");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const shape_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(shape_profile.typed_db_compact_array_promotions == 1,
                    "native database compact-row fixture should promote one shape-mismatched array");
        TEST_ASSERT(shape_profile.typed_db_row_descriptor_elisions == 1,
                    "native database compact-row fixture should elide only the homogeneous row descriptor");
        TEST_ASSERT(shape_profile.typed_db_row_direct_handle_fast_paths == 2,
                    "native database compact-row fixture should keep direct row handles across promotion");
    }
    vj::runtime::native_json_typed_shape_profile_reset_impl();

    int64_t const row = vj_array_get_at(array, 0);
    TEST_ASSERT(row != 0,
                "native database compact-row fixture should promote on generic row access");
    array = vj_array_push(array, vj::runtime::native_box_int_value_impl(9));
    TEST_ASSERT(array != 0 && vj_array_len(array) == 2,
                "native database compact-row fixture should support generic mutation after promotion");
    vj::runtime::NativeJsonResponseField const promoted_fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::array), array},
    };
    TEST_ASSERT(vj::runtime::native_json_stream_response_fields_impl(
                    promoted_fields, 1, &output),
                "native database compact-row fixture should retain generic JSON after promotion");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const promoted_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(promoted_profile.typed_db_compact_array_promotions == 1,
                    "native database compact-row fixture should record one lazy promotion");
        TEST_ASSERT(promoted_profile.typed_array_exact_size_fast_paths == 0,
                    "promoted arrays should not reuse the compact JSON size cache");
    }

    TEST_ASSERT(vj_native_db_result_free(result) == 1 &&
                    vj_native_db_close(connection) == 1,
                "native database compact-row fixture should release database handles");
    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_db_typed_row_stream(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_types_init(),
                "native database row-stream fixture should initialize types");

    VjTypeFieldInfo fields[2]{};
    fields[0].name = "id";
    fields[0].type_id = vj_type_string();
    fields[0].index = 0;
    fields[1].name = "title";
    fields[1].type_id = vj_type_string();
    fields[1].index = 1;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_STRUCT;
    info.name = "NativeDbTypedRowStreamFixture";
    info.fields = fields;
    info.field_count = 2;
    uint32_t const type_id = vj_type_register(&info);
    TEST_ASSERT(type_id != 0,
                "native database row-stream fixture should register its row type");
    uint32_t const emitted_type_id = vj_user_exception_type_id(
        info.name, std::strlen(info.name));

    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] =
        "SELECT '7', 'alpha' UNION ALL SELECT '8', 'beta'";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database row-stream fixture should allocate query inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query(connection, sql);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database row-stream fixture should return its first row");

    int64_t const field_specs[] = {0, 1};
    char const* json_profile = std::getenv("VJ_JSON_PROFILE");
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    int64_t empty_array = vj_array_new_typed_db_rows_with_capacity(2);
    TEST_ASSERT(empty_array != 0 &&
                    vj_array_enable_typed_db_row_stream(
                        empty_array, 2, static_cast<int64_t>(emitted_type_id), field_specs) ==
                        empty_array,
                "native database row stream should initialize before an empty result");
    VjNativeString* empty_key = vj_string_from_bytes("items", 5);
    vj::runtime::NativeJsonResponseField const empty_fields[] = {
        {empty_key, static_cast<int64_t>(
                        vj::runtime::NativeJsonResponseFieldKind::direct_db_row_stream),
         empty_array},
    };
    vj::runtime::NativeJsonBuffer empty_output;
    TEST_ASSERT(empty_key != nullptr && vj::runtime::native_json_stream_response_fields_impl(
                    empty_fields, 1, &empty_output),
                "native database row stream should serialize an empty result");
    constexpr char empty_expected[] = "{\"items\":[]}";
    TEST_ASSERT(empty_output.size() == sizeof(empty_expected) - 1 &&
                    std::memcmp(empty_output.data(), empty_expected,
                                sizeof(empty_expected) - 1) == 0,
                "native database row stream should preserve an empty JSON array");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const empty_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(empty_profile.typed_db_row_streams == 1 &&
                        empty_profile.typed_db_row_stream_rows == 0 &&
                        empty_profile.response_writer_reservations == 1 &&
                        empty_profile.response_writer_capacity_growths == 0,
                    "native database row stream should profile an empty result without rows");
    }
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    int64_t array = vj_array_new_typed_db_rows_with_capacity(2);
    TEST_ASSERT(array != 0 &&
                    vj_array_enable_typed_db_row_stream(
                        array, 2, static_cast<int64_t>(emitted_type_id), field_specs) == array,
                "native database row-stream fixture should enable the proven stream");
    array = vj_array_push_typed_db_row_direct(
        array, result, 2, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(array != 0 && vj_array_len(array) == 1,
                "native database row-stream fixture should append its first row");
    TEST_ASSERT(vj_native_db_next(result) == 1,
                "native database row-stream fixture should advance to its second row");
    array = vj_array_push_typed_db_row_direct(
        array, result, 2, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(array != 0 && vj_array_len(array) == 2,
                "native database row-stream fixture should append its second row");

    TEST_ASSERT(vj_array_get_at(array, 0) == static_cast<int64_t>(vj_value_null().bits) &&
                    vj_array_push(array, vj::runtime::native_box_int_value_impl(9)) == array &&
                    vj_array_len(array) == 2,
                "native database row stream should reject generic access before response consume");

    VjNativeString* key = vj_string_from_bytes("items", 5);
    vj::runtime::NativeJsonResponseField const response_fields[] = {
        {key, static_cast<int64_t>(
                  vj::runtime::NativeJsonResponseFieldKind::direct_db_row_stream), array},
    };
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(key != nullptr && vj::runtime::native_json_stream_response_fields_impl(
                    response_fields, 1, &output),
                "native database row-stream fixture should stream its owned bytes");
    constexpr char expected[] =
        "{\"items\":[{\"id\":\"7\",\"title\":\"alpha\"},"
        "{\"id\":\"8\",\"title\":\"beta\"}]}";
    TEST_ASSERT(output.size() == sizeof(expected) - 1 &&
                    std::memcmp(output.data(), expected, sizeof(expected) - 1) == 0,
                "native database row stream should preserve exact JSON output");

    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(profile.typed_db_row_streams == 1 &&
                        profile.typed_db_row_stream_rows == 2,
                    "native database row stream should report one activation and two rows");
        TEST_ASSERT(profile.typed_db_compact_array_allocations == 1 &&
                        profile.typed_db_compact_array_promotions == 0 &&
                        profile.typed_row_sidecar_reserves == 0 &&
                        profile.typed_row_byte_sidecar_growths == 0,
                    "native database row stream should bypass row sidecars");
        TEST_ASSERT(profile.response_writer_reservations == 1 &&
                        profile.response_writer_capacity_growths == 0,
                    "native database row stream should reserve its exact response body");
    }

    TEST_ASSERT(vj_native_db_result_free(result) == 1 &&
                    vj_native_db_close(connection) == 1,
                "native database row-stream fixture should release database handles");
    free(empty_key);
    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_db_typed_row_compact_sidecar_reuse(void) {
    vj_native_runtime_cleanup();
    TEST_ASSERT(vj_types_init(),
                "native database compact-sidecar fixture should initialize types");

    VjTypeFieldInfo fields[2]{};
    fields[0].name = "id";
    fields[0].type_id = vj_type_string();
    fields[0].index = 0;
    fields[1].name = "title";
    fields[1].type_id = vj_type_string();
    fields[1].index = 1;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_STRUCT;
    info.name = "NativeDbTypedRowCompactResetFixture";
    info.fields = fields;
    info.field_count = 2;
    uint32_t const type_id = vj_type_register(&info);
    TEST_ASSERT(type_id != 0,
                "native database compact-sidecar fixture should register its row type");
    uint32_t const emitted_type_id = vj_user_exception_type_id(
        info.name, std::strlen(info.name));

    VjNativeString* url = vj_string_from_bytes("sqlite::memory:", 15);
    constexpr char sql_text[] = "SELECT 'first', 'alpha' UNION ALL SELECT 'second', 'beta'";
    VjNativeString* sql = vj_string_from_bytes(sql_text, sizeof(sql_text) - 1);
    TEST_ASSERT(url != nullptr && sql != nullptr,
                "native database compact-sidecar fixture should allocate query inputs");
    int64_t const connection = vj_native_db_connect(url);
    int64_t const result = vj_native_db_query(connection, sql);
    free(url);
    free(sql);
    TEST_ASSERT(connection >= 0 && result >= 0 && vj_native_db_next(result) == 1,
                "native database compact-sidecar fixture should return its first row");

    int64_t const field_specs[] = {0, 1};
    vj::runtime::native_json_typed_shape_profile_reset_impl();
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "native database compact-sidecar fixture should begin its first scope");
    int64_t first_array = vj_array_new_typed_db_rows_with_capacity(4);
    TEST_ASSERT(first_array != 0,
                "native database compact-sidecar fixture should allocate its first array");
    first_array = vj_array_push_typed_db_row_direct(
        first_array, result, 2, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(first_array != 0 && vj_array_len(first_array) == 1,
                "native database compact-sidecar fixture should append its first row");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                "native database compact-sidecar fixture should recycle its first array");

    char const* json_profile = std::getenv("VJ_JSON_PROFILE");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const first_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(first_profile.typed_db_compact_sidecar_fast_resets == 1,
                    "compact request reuse should use the sidecar fast reset");
        TEST_ASSERT(first_profile.typed_row_sidecar_reserves == 1,
                    "first compact row should reserve its raw sidecars once");
    }

    TEST_ASSERT(vj_native_db_next(result) == 1,
                "native database compact-sidecar fixture should return its second row");
    TEST_ASSERT(vj::runtime::native_request_scope_begin_impl(),
                "native database compact-sidecar fixture should begin its reused scope");
    int64_t second_array = vj_array_new_typed_db_rows_with_capacity(4);
    TEST_ASSERT(second_array != 0,
                "native database compact-sidecar fixture should reuse typed storage");
    second_array = vj_array_push_typed_db_row_direct(
        second_array, result, 2, static_cast<int64_t>(emitted_type_id), field_specs);
    TEST_ASSERT(second_array != 0 && vj_array_len(second_array) == 1,
                "native database compact-sidecar fixture should append its reused row");
    VjNativeString* key = vj_string_from_bytes("items", 5);
    vj::runtime::NativeJsonResponseField const response_fields[] = {
        {key, static_cast<int64_t>(vj::runtime::NativeJsonResponseFieldKind::direct_typed_array),
         second_array},
    };
    vj::runtime::NativeJsonBuffer output;
    TEST_ASSERT(key != nullptr && vj::runtime::native_json_stream_response_fields_impl(
                    response_fields, 1, &output),
                "native database compact-sidecar fixture should stream its reused row");
    constexpr char expected[] = "{\"items\":[{\"id\":\"second\",\"title\":\"beta\"}]}";
    TEST_ASSERT(output.size() == sizeof(expected) - 1 &&
                    std::memcmp(output.data(), expected, sizeof(expected) - 1) == 0,
                "native database compact-sidecar fixture should preserve reused sidecars");
    TEST_ASSERT(vj::runtime::native_request_scope_end_impl(),
                "native database compact-sidecar fixture should recycle its second array");
    if (json_profile != nullptr && std::strcmp(json_profile, "0") != 0) {
        vj::runtime::NativeJsonTypedShapeProfile const second_profile =
            vj::runtime::native_json_typed_shape_profile_snapshot_impl();
        TEST_ASSERT(second_profile.typed_db_compact_sidecar_fast_resets == 2,
                    "request reuse and response commit should both use the sidecar fast reset");
        TEST_ASSERT(second_profile.typed_row_sidecar_reserves == 1,
                    "reused compact storage should retain raw sidecar capacity");
    }

    TEST_ASSERT(vj_native_db_result_free(result) == 1 &&
                    vj_native_db_close(connection) == 1,
                "native database compact-sidecar fixture should release its handles");
    free(key);
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_then_source_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const error_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)error_array);
    TEST_ASSERT(source_error != nullptr,
                "future_then source typed error should allocate");

    VjFuture* source = vj_future_rejected(source_error);
    VjFuture* derived = vj_future_then(
        source, native_async_reject_typed_error_mapper, nullptr);
    uint64_t ignored_value = 0;
    void* observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(derived, &ignored_value, &observed_error),
                "future_then should propagate a source rejection");
    TEST_ASSERT(observed_error == source_error,
                "future_then should preserve the source typed error");

    vj_future_release(source);
    vj_native_async_error_release(source_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "derived future should retain the source typed error root");
    vj_future_release(derived);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "derived future should reclaim the source typed error root");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_then source typed error should be reclaimed exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_catch_consumed_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const error_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)error_array);
    TEST_ASSERT(source_error != nullptr,
                "future_catch consumed typed error should allocate");

    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* caught = vj_future_catch(
        rejected, native_async_ignore_typed_error, nullptr);
    uint64_t value = 1;
    void* observed_error = nullptr;
    TEST_ASSERT(vj_future_get(caught, &value, &observed_error),
                "future_catch without replacement should resolve fallback value");
    TEST_ASSERT(value == 0 && observed_error == nullptr,
                "future_catch without replacement should consume the error");

    vj_future_release(rejected);
    vj_native_async_error_release(source_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "consumed future_catch error should release its aggregate root");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "consumed future_catch error should be reclaimed exactly once");
    vj_future_release(caught);

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_then_cross_thread_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t array = vj_array_new_sized(1);
    TEST_ASSERT(array != 0, "future_then cross-thread array should allocate");
    VjPromise* promise = vj_promise_create();
    VjFuture* source = vj_promise_get_future(promise);
    VjFuture* derived = vj_future_then(source, native_async_identity_mapper, nullptr);
    TEST_ASSERT(promise != nullptr && source != nullptr && derived != nullptr,
                "future_then cross-thread futures should allocate");

    std::thread resolver([&]() {
        TEST_ASSERT(vj_promise_resolve(promise, (uint64_t)array),
                    "future_then cross-thread resolver should resolve once");
    });
    resolver.join();

    uint64_t observed = 0;
    TEST_ASSERT(vj_future_get(derived, &observed, nullptr),
                "future_then cross-thread derived future should resolve");
    TEST_ASSERT(observed == (uint64_t)array,
                "future_then cross-thread should preserve aggregate payload");

    vj_future_release(source);
    vj_promise_destroy(promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "derived future should retain cross-thread aggregate payload");
    vj_future_release(derived);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "derived future should reclaim cross-thread aggregate payload");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_race_cross_thread_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t array = vj_array_new_sized(1);
    TEST_ASSERT(array != 0, "future_race cross-thread array should allocate");
    VjPromise* promise = vj_promise_create();
    VjFuture* source = vj_promise_get_future(promise);
    VjFuture* pending = vj_future_create();
    VjFuture* inputs[] = {source, pending};
    VjFuture* raced = vj_future_race(inputs, 2);
    TEST_ASSERT(promise != nullptr && source != nullptr && pending != nullptr && raced != nullptr,
                "future_race cross-thread futures should allocate");

    std::thread resolver([&]() {
        TEST_ASSERT(vj_promise_resolve(promise, (uint64_t)array),
                    "future_race cross-thread resolver should resolve once");
    });
    resolver.join();

    uint64_t observed = 0;
    TEST_ASSERT(vj_future_get(raced, &observed, nullptr),
                "future_race cross-thread derived future should resolve");
    TEST_ASSERT(observed == (uint64_t)array,
                "future_race cross-thread should preserve winning aggregate");

    vj_future_release(source);
    vj_future_release(pending);
    vj_promise_destroy(promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_race should retain cross-thread winning aggregate");
    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race should reclaim cross-thread winning aggregate");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_derived_future_inherits_source_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const then_error_array = vj_array_new_sized(1);
    VjNativeAsyncError* then_error =
        vj_native_async_error_create((uint64_t)then_error_array);
    VjFuture* source = vj_future_rejected(then_error);
    vj_async_clear_ownership();
    VjFuture* mapped = vj_future_then(source, native_async_identity_mapper, nullptr);
    uint64_t observed = 0;
    void* observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(mapped, &observed, &observed_error) &&
                    observed_error == then_error,
                "future_then should preserve source error across ownership contexts");
    vj_future_release(source);
    vj_native_async_error_release(then_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_then should inherit source error ownership");
    vj_future_release(mapped);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_then inherited ownership should release exactly once");

    vj_async_set_ownership(vj_native_async_ownership());
    int64_t const error_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)error_array);
    VjFuture* rejected = vj_future_rejected(source_error);
    vj_async_clear_ownership();
    VjFuture* caught = vj_future_catch(
        rejected, native_async_ignore_typed_error, nullptr);
    uint64_t fallback = 1;
    void* caught_error = nullptr;
    TEST_ASSERT(vj_future_get(caught, &fallback, &caught_error) &&
                    fallback == 0 && caught_error == nullptr,
                "future_catch should preserve source error ownership context");
    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_catch should release inherited source error ownership");
    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_catch inherited error ownership should release exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_then_external_cancel_nested_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_then external-cancel fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_then external-cancel fixture should retain its nested closure");

    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjFuture* derived = source ? vj_future_then(source, native_async_identity_mapper, nullptr)
                               : nullptr;
    TEST_ASSERT(source_promise != nullptr && source != nullptr && derived != nullptr,
                "future_then external-cancel futures should allocate");
    TEST_ASSERT(vj_future_cancel(derived),
                "externally cancelling future_then result should succeed");

    TEST_ASSERT(vj_promise_resolve(source_promise, (uint64_t)object),
                "future_then source should resolve after derived cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_state(derived) == VJ_FUTURE_CANCELLED,
                "future_then derived result should remain cancelled");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "source should retain the nested aggregate until source release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source should retain the nested closure until source release");

    vj_future_release(source);
    vj_promise_destroy(source_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_then should release the source aggregate exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_then should release the source closure exactly once");

    vj_future_release(derived);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_then final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_then final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_then_external_cancel_mapped_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_then mapped-aggregate fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_then mapped-aggregate fixture should retain its nested closure");

    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    uint64_t mapped_bits = (uint64_t)object;
    VjFuture* derived = source
        ? vj_future_then(source, native_async_aggregate_mapper, &mapped_bits)
        : nullptr;
    TEST_ASSERT(source_promise != nullptr && source != nullptr && derived != nullptr,
                "future_then mapped-aggregate futures should allocate");
    TEST_ASSERT(vj_future_cancel(derived),
                "externally cancelling mapped-aggregate future_then should succeed");

    TEST_ASSERT(vj_promise_resolve(source_promise, 7),
                "future_then source should trigger the mapped aggregate after cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_state(derived) == VJ_FUTURE_CANCELLED,
                "future_then mapped aggregate should not overwrite cancelled state");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_then should release the temporary mapped aggregate");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_then should release the mapped nested closure");

    vj_future_release(source);
    vj_promise_destroy(source_promise);
    vj_future_release(derived);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled mapped-aggregate future_then final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled mapped-aggregate future_then final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_catch_external_cancel_nested_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_catch external-cancel fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_catch external-cancel fixture should retain its nested closure");

    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)object);
    TEST_ASSERT(typed_error != nullptr,
                "future_catch external-cancel typed error should allocate");
    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "typed error should retain the nested object root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "typed error should retain the nested closure after source removal");

    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjFuture* caught = source
        ? vj_future_catch(source, native_async_ignore_typed_error, nullptr)
        : nullptr;
    TEST_ASSERT(source_promise != nullptr && source != nullptr && caught != nullptr,
                "future_catch external-cancel futures should allocate");
    TEST_ASSERT(vj_future_cancel(caught),
                "externally cancelling future_catch result should succeed");
    vj_async_clear_ownership();

    TEST_ASSERT(vj_promise_reject(source_promise, typed_error),
                "future_catch source should reject after derived cancellation");
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_CANCELLED,
                "future_catch derived result should remain cancelled");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "source should retain the nested error aggregate until source release");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "source should retain the typed error until source release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source should retain the nested error closure until source release");

    vj_native_async_error_release(typed_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_catch should release the source aggregate exactly once");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "cancelled future_catch should release the source error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_catch should release the source closure exactly once");

    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_catch_external_cancel_late_recovery_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const recovery_object = vj_rt_object_new(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && recovery_object != 0,
                "future_catch late-recovery fixture should allocate");
    vj_rt_object_set_field(recovery_object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    uint64_t recovery_bits = (uint64_t)recovery_object;
    VjFuture* caught = source
        ? vj_future_catch(source, native_async_create_recovery_aggregate, &recovery_bits)
        : nullptr;
    TEST_ASSERT(source_promise != nullptr && source != nullptr && caught != nullptr,
                "future_catch late-recovery futures should allocate");
    TEST_ASSERT(vj_future_cancel(caught),
                "externally cancelling late-recovery future_catch should succeed");

    TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                "future_catch source should invoke the late recovery handler");
    vj_rt_object_set_field(recovery_object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_CANCELLED,
                "future_catch late recovery should not overwrite cancelled state");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_catch should retain only the source error aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "future_catch should retain the source typed error until source release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_catch should release the late recovery nested closure");

    vj_native_async_error_release(source_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_catch late recovery source release should reclaim the error root");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_catch late recovery source release should reclaim the typed error");

    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled late-recovery future_catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled late-recovery future_catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_catch_recovery_future_all_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    int64_t const recovery_object = vj_rt_object_new(1);
    int64_t const sibling_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    TEST_ASSERT(source_error != nullptr && recovery_object != 0 &&
                    sibling_array != 0 && env != nullptr,
                "future_catch future_all fixture should allocate");
    vj_rt_object_set_field(recovery_object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* rejected = vj_future_rejected(source_error);
    uint64_t recovery_bits = (uint64_t)recovery_object;
    VjFuture* recovered = vj_future_catch(
        rejected, native_async_create_recovery_aggregate, &recovery_bits);
    VjFuture* sibling = vj_future_resolved((uint64_t)sibling_array);
    TEST_ASSERT(rejected != nullptr && recovered != nullptr && sibling != nullptr,
                "future_catch future_all inputs should allocate");

    VjFuture* inputs[] = {recovered, sibling};
    VjFuture* combined = vj_future_all(inputs, 2);
    uint64_t packed_bits = 0;
    TEST_ASSERT(combined != nullptr && vj_future_get(combined, &packed_bits, nullptr),
                "future_all should resolve a future_catch recovery aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 5,
                "future_all should retain source, recovery, sibling, and packed roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the recovery closure through source and packed owners");

    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_all should retain recovery and sibling ownership after source cleanup");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_all source error wrapper should release after source cleanup");

    vj_rt_object_set_field(recovery_object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the recovery closure in recovered and packed futures");
    vj_future_release(recovered);
    vj_future_release(sibling);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain both packed aggregate roots after input release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the packed recovery closure after input release");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_catch future_all final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_catch future_all final release should reclaim the recovery closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_catch_external_cancel_recovery_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const recovery_object = vj_rt_object_new(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && recovery_object != 0,
                "future_catch cancelled-recovery fixture should allocate");
    vj_rt_object_set_field(recovery_object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled-recovery fixture should retain its nested closure");

    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    uint64_t recovery_bits = (uint64_t)recovery_object;
    VjFuture* caught = source
        ? vj_future_catch(source, native_async_recover_aggregate, &recovery_bits)
        : nullptr;
    TEST_ASSERT(source_promise != nullptr && source != nullptr && caught != nullptr,
                "future_catch cancelled-recovery futures should allocate");
    TEST_ASSERT(vj_future_cancel(caught),
                "externally cancelling future_catch recovery result should succeed");
    vj_async_clear_ownership();

    TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                "future_catch recovery source should reject after cancellation");
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_CANCELLED,
                "future_catch cancelled-recovery result should remain cancelled");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "cancelled recovery should retain only the source error aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "cancelled recovery should retain the source error until release");

    vj_rt_object_set_field(recovery_object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled recovery should release the temporary nested closure");
    vj_native_async_error_release(source_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled recovery should release the source aggregate exactly once");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "cancelled recovery should release the source error exactly once");

    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled recovery final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled recovery final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_external_cancel_late_winner_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_race external-cancel fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race external-cancel fixture should retain its nested closure");

    VjPromise* winner_promise = vj_promise_create();
    VjFuture* winner = winner_promise ? vj_promise_get_future(winner_promise) : nullptr;
    VjFuture* loser = vj_future_create();
    VjFuture* inputs[] = {winner, loser};
    VjFuture* raced = (winner && loser)
        ? vj_future_race(inputs, 2)
        : nullptr;
    TEST_ASSERT(winner_promise != nullptr && winner != nullptr && loser != nullptr && raced != nullptr,
                "future_race external-cancel futures should allocate");
    TEST_ASSERT(vj_future_cancel(raced),
                "externally cancelling future_race result should succeed");

    TEST_ASSERT(vj_promise_resolve(winner_promise, (uint64_t)object),
                "future_race winner should resolve after aggregate cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race result should remain cancelled after late winner");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "source should retain the late winner aggregate until source release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source should retain the late winner closure until source release");

    vj_future_release(winner);
    vj_promise_destroy(winner_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "late winner source release should reclaim its aggregate exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "late winner source release should reclaim its closure exactly once");

    TEST_ASSERT(vj_future_cancel(loser),
                "future_race pending loser should cancel for callback cleanup");
    vj_future_release(loser);
    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_external_cancel_late_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_race external-cancel error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race external-cancel error fixture should retain its nested closure");

    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)object);
    VjPromise* winner_promise = vj_promise_create();
    VjFuture* winner = winner_promise ? vj_promise_get_future(winner_promise) : nullptr;
    VjFuture* loser = vj_future_create();
    VjFuture* inputs[] = {winner, loser};
    VjFuture* raced = (winner && loser)
        ? vj_future_race(inputs, 2)
        : nullptr;
    TEST_ASSERT(typed_error != nullptr && winner_promise != nullptr && winner != nullptr &&
                    loser != nullptr && raced != nullptr,
                "future_race external-cancel error futures should allocate");
    TEST_ASSERT(vj_future_cancel(raced),
                "externally cancelling future_race error result should succeed");

    TEST_ASSERT(vj_promise_reject(winner_promise, typed_error),
                "future_race typed-error winner should reject after cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race result should remain cancelled after late typed error");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "source should retain the late typed-error aggregate until release");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "source should retain the late typed error until release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source should retain the late typed-error closure until release");

    vj_native_async_error_release(typed_error);
    vj_future_release(winner);
    vj_promise_destroy(winner_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "late typed-error source release should reclaim its aggregate exactly once");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "late typed-error source release should reclaim its error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "late typed-error source release should reclaim its closure exactly once");

    TEST_ASSERT(vj_future_cancel(loser),
                "future_race typed-error loser should cancel for callback cleanup");
    vj_future_release(loser);
    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled typed-error race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled typed-error race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_external_cancel_late_catch_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 && array != 0,
                "future_race cancelled late catch-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjFuture* caught = (source && recovery)
        ? vj_future_catch(source, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    source_promise != nullptr && source != nullptr && caught != nullptr &&
                    pending != nullptr && vj_future_state(caught) == VJ_FUTURE_PENDING,
                "future_race cancelled late catch-error sources should remain pending");

    VjFuture* race_inputs[] = {caught, pending};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    TEST_ASSERT(raced != nullptr && vj_future_state(raced) == VJ_FUTURE_PENDING,
                "future_race should wait for late catch-error and pending sibling");
    TEST_ASSERT(vj_future_cancel(raced),
                "external cancellation of future_race before late catch-error should succeed");

    TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                "future_catch source should reject into packed recovery after race cancellation");
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_RESOLVED,
                "future_catch should resolve with the late packed recovery");
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should remain cancelled after late catch recovery");

    vj_rt_object_set_field(object, 0, 0);
    vj_native_async_error_release(source_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(caught);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "cancelled future_race late catch-error should release the source error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "race cancellation should release the late catch closure with its source");

    TEST_ASSERT(vj_future_cancel(pending),
                "future_race pending sibling should cancel for late catch-error cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race late catch-error cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race late catch-error cleanup should reclaim the closure exactly once");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race late catch-error final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race late catch-error final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_external_cancel_multi_aggregate_sources_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_race multi-aggregate fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race multi-aggregate fixture should retain its nested closure");

    VjPromise* object_promise = vj_promise_create();
    VjFuture* object_future = object_promise ? vj_promise_get_future(object_promise) : nullptr;
    VjPromise* array_promise = vj_promise_create();
    VjFuture* array_future = array_promise ? vj_promise_get_future(array_promise) : nullptr;
    VjFuture* pending = vj_future_create();
    VjFuture* inputs[] = {object_future, array_future, pending};
    VjFuture* raced = (object_future && array_future && pending)
        ? vj_future_race(inputs, 3)
        : nullptr;
    TEST_ASSERT(object_promise != nullptr && object_future != nullptr &&
                    array_promise != nullptr && array_future != nullptr &&
                    pending != nullptr && raced != nullptr,
                "future_race multi-aggregate sources should allocate");
    TEST_ASSERT(vj_future_cancel(raced),
                "externally cancelling multi-aggregate future_race should succeed");

    TEST_ASSERT(vj_promise_resolve(object_promise, (uint64_t)object),
                "future_race first late aggregate source should resolve");
    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should remain cancelled after first late aggregate source");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_race should retain the first late aggregate source");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain the first late aggregate closure");

    TEST_ASSERT(vj_promise_resolve(array_promise, (uint64_t)array),
                "future_race second late aggregate source should resolve");
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should remain cancelled after the second late aggregate source");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_race should retain both late aggregate sources independently");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain only the nested closure owned by its object source");

    TEST_ASSERT(vj_future_cancel(pending),
                "future_race pending aggregate source should cancel for callback cleanup");
    vj_future_release(object_future);
    vj_promise_destroy(object_promise);
    vj_future_release(array_future);
    vj_promise_destroy(array_promise);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race multi-aggregate source release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_race multi-aggregate source release should reclaim the nested closure exactly once");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled multi-aggregate future_race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled multi-aggregate future_race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_future_all_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const loser_array = vj_array_new_sized(1);
    int64_t const sibling_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && loser_array != 0 && sibling_array != 0,
                "future_race future_all fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* winner = vj_future_resolved((uint64_t)object);
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    VjFuture* race_inputs[] = {winner, loser};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    VjFuture* sibling = vj_future_resolved((uint64_t)sibling_array);
    TEST_ASSERT(winner != nullptr && loser != nullptr && raced != nullptr && sibling != nullptr,
                "future_race future_all inputs should allocate");

    VjFuture* all_inputs[] = {raced, sibling};
    VjFuture* combined = vj_future_all(all_inputs, 2);
    uint64_t packed_bits = 0;
    TEST_ASSERT(combined != nullptr && vj_future_get(combined, &packed_bits, nullptr),
                "future_all should resolve a future_race winner aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 6,
                "future_all should retain race winner, loser, sibling, and packed roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the race winner nested closure");

    vj_future_release(winner);
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_race source release should leave race and packed ownership");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(raced);
    vj_future_release(sibling);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain both packed roots after race input release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the packed race winner closure");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race future_all final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_race future_all final release should reclaim the winner closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_race_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const sibling_array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && sibling_array != 0 && loser_array != 0,
                "future_all future_race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* sibling = vj_future_resolved((uint64_t)sibling_array);
    VjFuture* all_inputs[] = {object_future, sibling};
    VjFuture* combined = vj_future_all(all_inputs, 2);
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    TEST_ASSERT(object_future != nullptr && sibling != nullptr && combined != nullptr &&
                    loser != nullptr,
                "future_all future_race inputs should allocate");

    VjFuture* race_inputs[] = {combined, loser};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    uint64_t raced_bits = 0;
    TEST_ASSERT(raced != nullptr && vj_future_get(raced, &raced_bits, nullptr),
                "future_race should resolve from the packed future_all winner");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 5,
                "future_race should retain packed winner and loser aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain the packed winner nested closure");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(sibling);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "source release should leave future_all and future_race ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "derived futures should retain the packed winner closure");

    vj_future_release(combined);
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_race input release should leave packed result ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain the packed result closure");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all future_race final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all future_race final release should reclaim the winner closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_nested_future_all_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const sibling_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && sibling_array != 0,
                "nested future_all packed fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* inner_inputs[] = {object_future, array_future};
    VjFuture* inner = vj_future_all(inner_inputs, 2);
    VjFuture* sibling = vj_future_resolved((uint64_t)sibling_array);
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && inner != nullptr &&
                    sibling != nullptr,
                "nested future_all inputs should allocate");

    VjFuture* outer_inputs[] = {inner, sibling};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    uint64_t outer_bits = 0;
    TEST_ASSERT(outer != nullptr && vj_future_get(outer, &outer_bits, nullptr),
                "outer future_all should resolve an inner packed result");
    uint64_t const* outer_values = reinterpret_cast<uint64_t*>((uintptr_t)outer_bits);
    TEST_ASSERT(outer_values != nullptr && outer_values[1] == (uint64_t)sibling_array,
                "outer future_all should preserve its sibling aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 6,
                "nested future_all should retain source and packed aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested future_all should retain the inner packed closure");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "nested future_all source release should preserve inner and outer ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested future_all should preserve the inner packed closure after source release");

    vj_future_release(inner);
    vj_future_release(sibling);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "nested future_all input release should preserve outer packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer future_all should preserve the nested closure after input release");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "nested future_all final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested future_all final release should reclaim the nested closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_then_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_all future_then fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* all_inputs[] = {object_future, array_future};
    VjFuture* combined = vj_future_all(all_inputs, 2);
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && combined != nullptr,
                "future_all future_then inputs should allocate");

    VjFuture* mapped = vj_future_then(combined, native_async_identity_future_mapper, combined);
    uint64_t mapped_bits = 0;
    TEST_ASSERT(mapped != nullptr && vj_future_get(mapped, &mapped_bits, nullptr),
                "future_then should preserve a packed future_all result");
    TEST_ASSERT(mapped_bits != 0,
                "future_then should preserve the packed result handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_then should preserve packed aggregate element ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_then should preserve the packed nested closure");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_then source release should leave mapped packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_then should retain the mapped packed closure");

    vj_future_release(mapped);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_then final release should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_then final release should reclaim the packed closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_catch_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    TEST_ASSERT(source_error != nullptr && object != 0 && array != 0 && env != nullptr,
                "future_all future_catch fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* all_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(all_inputs, 2);
    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* caught = rejected
        ? vj_future_catch(rejected, native_async_identity_error_future_handler, recovery)
        : nullptr;
    uint64_t caught_bits = 0;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    rejected != nullptr && caught != nullptr &&
                    vj_future_get(caught, &caught_bits, nullptr),
                "future_catch should resolve a packed recovery future");
    TEST_ASSERT(caught_bits != 0,
                "future_catch should preserve the packed recovery handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 5,
                "future_catch should retain source, recovery, and packed aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_catch should retain the packed recovery closure");

    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_catch source release should leave mapped packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_catch should retain the mapped packed closure");

    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_catch final release should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_catch final release should reclaim the packed closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_then_all_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const sibling_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && sibling_array != 0,
                "future_then future_all fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* inner_inputs[] = {object_future, array_future};
    VjFuture* combined = vj_future_all(inner_inputs, 2);
    VjFuture* mapped = combined
        ? vj_future_then(combined, native_async_identity_future_mapper, combined)
        : nullptr;
    VjFuture* sibling = vj_future_resolved((uint64_t)sibling_array);
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && combined != nullptr &&
                    mapped != nullptr && sibling != nullptr,
                "future_then future_all inputs should allocate");

    VjFuture* outer_inputs[] = {mapped, sibling};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    uint64_t outer_bits = 0;
    TEST_ASSERT(outer != nullptr && vj_future_get(outer, &outer_bits, nullptr),
                "future_all should resolve a future_then packed result");
    TEST_ASSERT(outer_bits != 0,
                "future_all should preserve the outer packed result handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 6,
                "future_then future_all should retain source and packed aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_then future_all should retain the nested closure");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(combined);
    vj_future_release(mapped);
    vj_future_release(sibling);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "future_then future_all input release should preserve outer ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should preserve the nested closure after input release");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_then future_all final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_then future_all final release should reclaim the nested closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_then_race_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && loser_array != 0,
                "future_then future_race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* all_inputs[] = {object_future, array_future};
    VjFuture* combined = vj_future_all(all_inputs, 2);
    VjFuture* mapped = combined
        ? vj_future_then(combined, native_async_identity_future_mapper, combined)
        : nullptr;
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && combined != nullptr &&
                    mapped != nullptr && loser != nullptr,
                "future_then future_race inputs should allocate");

    VjFuture* race_inputs[] = {mapped, loser};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    uint64_t raced_bits = 0;
    TEST_ASSERT(raced != nullptr && vj_future_get(raced, &raced_bits, nullptr),
                "future_race should resolve a future_then packed result");
    TEST_ASSERT(raced_bits != 0,
                "future_race should preserve the derived packed result handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 5,
                "future_then future_race should retain source and packed aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain the derived packed closure");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(combined);
    vj_future_release(mapped);
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_then future_race input release should preserve race ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should preserve the derived packed closure after input release");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_then future_race final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_then future_race final release should reclaim the closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_catch_race_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    TEST_ASSERT(source_error != nullptr && object != 0 && array != 0 &&
                    loser_array != 0 && env != nullptr,
                "future_catch future_race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* all_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(all_inputs, 2);
    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* caught = rejected
        ? vj_future_catch(rejected, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    rejected != nullptr && caught != nullptr && loser != nullptr,
                "future_catch future_race inputs should allocate");

    VjFuture* race_inputs[] = {caught, loser};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    uint64_t raced_bits = 0;
    TEST_ASSERT(raced != nullptr && vj_future_get(raced, &raced_bits, nullptr),
                "future_race should resolve a future_catch packed result");
    TEST_ASSERT(raced_bits != 0,
                "future_race should preserve the caught packed result handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 6,
                "future_catch future_race should retain source and packed aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should retain the caught packed closure");

    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(caught);
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_catch future_race input release should preserve race ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race should preserve the caught packed closure after input release");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_catch future_race final release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_catch future_race final release should reclaim the closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_cancelled_nested_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "cancelled nested future_all fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* inner_inputs[] = {object_future, array_future};
    VjFuture* inner = vj_future_all(inner_inputs, 2);
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && inner != nullptr &&
                    pending != nullptr,
                "cancelled nested future_all inputs should allocate");

    VjFuture* outer_inputs[] = {inner, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "outer future_all should wait for the pending sibling");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "cancelled outer future_all should retain inner packed roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled outer future_all should retain the inner closure");

    TEST_ASSERT(vj_future_cancel(pending),
                "cancelling the pending sibling should cancel the outer future_all");
    TEST_ASSERT(vj_future_state(outer) == VJ_FUTURE_CANCELLED,
                "outer future_all should remain cancelled after nested cleanup");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "outer cancellation should not release inner source ownership early");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should not release the inner closure early");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(inner);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "nested cancellation source release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested cancellation source release should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled nested future_all final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled nested future_all final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_cancelled_nested_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "cancelled nested future_race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* inner_pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && inner_pending != nullptr,
                "cancelled nested future_race sources should allocate");

    VjFuture* inner_inputs[] = {object_future, array_future, inner_pending};
    VjFuture* inner = vj_future_all(inner_inputs, 3);
    VjFuture* outer_pending = vj_future_create();
    TEST_ASSERT(inner != nullptr && outer_pending != nullptr,
                "cancelled nested future_race aggregates should allocate");

    VjFuture* race_inputs[] = {inner, outer_pending};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    TEST_ASSERT(raced != nullptr && vj_future_state(raced) == VJ_FUTURE_PENDING,
                "outer future_race should wait for the nested aggregate");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "nested future_race should retain both partial aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested future_race should retain the partial nested closure");

    TEST_ASSERT(vj_future_cancel(inner_pending),
                "cancelling the nested pending source should cancel future_race");
    TEST_ASSERT(vj_future_state(inner) == VJ_FUTURE_CANCELLED,
                "nested future_all should become cancelled first");
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should propagate nested cancellation");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "nested future_race cancellation should release the packed partial once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "nested future_race cancellation should retain the source closure");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(inner_pending);
    vj_future_release(inner);
    vj_future_release(outer_pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "nested future_race source release should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested future_race source release should reclaim the closure exactly once");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled nested future_race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled nested future_race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_then_cancelled_nested_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "cancelled nested future_then fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* pending_promise = vj_promise_create();
    VjFuture* pending = pending_promise ? vj_promise_get_future(pending_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    pending_promise != nullptr && pending != nullptr,
                "cancelled nested future_then sources should allocate");

    VjFuture* inner_inputs[] = {object_future, array_future, pending};
    VjFuture* inner = vj_future_all(inner_inputs, 3);
    VjFuture* derived = inner
        ? vj_future_then(inner, native_async_identity_future_mapper, inner)
        : nullptr;
    TEST_ASSERT(inner != nullptr && derived != nullptr &&
                    vj_future_state(inner) == VJ_FUTURE_PENDING,
                "cancelled nested future_then aggregate should remain pending");
    TEST_ASSERT(vj_future_cancel(derived),
                "cancelling future_then derived result should succeed");

    TEST_ASSERT(vj_promise_resolve(pending_promise, 7),
                "nested future_then source should complete after derived cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(derived) == VJ_FUTURE_CANCELLED,
                "future_then derived result should remain cancelled");
    TEST_ASSERT(vj_future_get(inner, &packed_bits, nullptr) && packed_bits != 0,
                "nested future_then source should still materialize its packed result");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "cancelled future_then should preserve source packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled future_then should preserve the source nested closure");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(pending);
    vj_promise_destroy(pending_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_then source release should leave only packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_then source release should leave the packed closure");

    vj_future_release(inner);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled nested future_then should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled nested future_then should reclaim the closure exactly once");

    vj_future_release(derived);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled nested future_then final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled nested future_then final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_catch_cancelled_nested_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 && array != 0,
                "cancelled nested future_catch fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjFuture* caught = source
        ? vj_future_catch(source, native_async_identity_error_future_handler, recovery)
        : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    source_error != nullptr && source_promise != nullptr && source != nullptr &&
                    caught != nullptr,
                "cancelled nested future_catch sources should allocate");
    TEST_ASSERT(vj_future_cancel(caught),
                "cancelling future_catch derived result should succeed");

    TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                "future_catch source should reject after derived cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_CANCELLED,
                "future_catch derived result should remain cancelled");
    TEST_ASSERT(vj_future_get(recovery, &packed_bits, nullptr) && packed_bits != 0,
                "future_catch recovery should retain its packed result");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 5,
                "cancelled future_catch should preserve source and recovery ownership");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "cancelled future_catch should preserve the source error until release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled future_catch should preserve the recovery closure");

    vj_native_async_error_release(source_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    vj_future_release(object_future);
    vj_future_release(array_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_catch source release should leave only recovery packed ownership");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_catch source release should reclaim the source error");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_catch source release should leave the recovery closure");

    vj_future_release(recovery);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled nested future_catch should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled nested future_catch should reclaim the closure exactly once");

    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled nested future_catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled nested future_catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_catch_cancelled_source_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "cancelled source future_catch fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* pending_promise = vj_promise_create();
    VjFuture* pending = pending_promise ? vj_promise_get_future(pending_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    pending_promise != nullptr && pending != nullptr,
                "cancelled source future_catch inputs should allocate");

    VjFuture* inner_inputs[] = {object_future, array_future, pending};
    VjFuture* inner = vj_future_all(inner_inputs, 3);
    VjFuture* caught = inner
        ? vj_future_catch(inner, native_async_identity_error_future_handler, nullptr)
        : nullptr;
    TEST_ASSERT(inner != nullptr && caught != nullptr &&
                    vj_future_state(inner) == VJ_FUTURE_PENDING,
                "cancelled source future_catch aggregate should remain pending");
    TEST_ASSERT(vj_future_cancel(caught),
                "cancelling source future_catch derived result should succeed");

    TEST_ASSERT(vj_promise_resolve(pending_promise, 7),
                "future_catch source packed result should resolve after cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_CANCELLED,
                "source future_catch derived result should remain cancelled");
    TEST_ASSERT(vj_future_get(inner, &packed_bits, nullptr) && packed_bits != 0,
                "source future_catch should retain its packed result");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "cancelled source future_catch should preserve packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled source future_catch should preserve the nested closure");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(pending);
    vj_promise_destroy(pending_promise);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "source future_catch release should leave only packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "source future_catch release should leave the packed closure");

    vj_future_release(inner);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled source future_catch should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled source future_catch should reclaim the closure exactly once");

    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled source future_catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled source future_catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_cancelled_late_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "cancelled late future_race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* pending_promise = vj_promise_create();
    VjFuture* pending = pending_promise ? vj_promise_get_future(pending_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    pending_promise != nullptr && pending != nullptr,
                "cancelled late future_race sources should allocate");

    VjFuture* inner_inputs[] = {object_future, array_future, pending};
    VjFuture* inner = vj_future_all(inner_inputs, 3);
    VjFuture* loser = vj_future_create();
    VjFuture* race_inputs[] = {inner, loser};
    VjFuture* raced = (inner && loser) ? vj_future_race(race_inputs, 2) : nullptr;
    TEST_ASSERT(inner != nullptr && loser != nullptr && raced != nullptr &&
                    vj_future_state(raced) == VJ_FUTURE_PENDING,
                "cancelled late future_race aggregate should remain pending");
    TEST_ASSERT(vj_future_cancel(raced),
                "cancelling future_race before its packed winner should succeed");

    TEST_ASSERT(vj_promise_resolve(pending_promise, 7),
                "future_race packed winner should resolve after cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should remain cancelled after its late packed winner");
    TEST_ASSERT(vj_future_get(inner, &packed_bits, nullptr) && packed_bits != 0,
                "late future_race source should retain its packed result");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "cancelled future_race should preserve source packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled future_race should preserve the source nested closure");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(pending);
    vj_promise_destroy(pending_promise);
    TEST_ASSERT(vj_future_cancel(loser),
                "future_race loser should cancel for callback cleanup");
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_race source release should leave only packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race source release should leave the packed closure");

    vj_future_release(inner);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled late future_race should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled late future_race should reclaim the closure exactly once");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled late future_race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled late future_race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_late_nested_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "cancelled late nested future_all fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* inner_pending_promise = vj_promise_create();
    VjFuture* inner_pending = inner_pending_promise
        ? vj_promise_get_future(inner_pending_promise)
        : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    inner_pending_promise != nullptr && inner_pending != nullptr,
                "cancelled late nested future_all sources should allocate");

    VjFuture* inner_inputs[] = {object_future, array_future, inner_pending};
    VjFuture* inner = vj_future_all(inner_inputs, 3);
    VjFuture* outer_pending = vj_future_create();
    VjFuture* outer_inputs[] = {inner, outer_pending};
    VjFuture* outer = (inner && outer_pending)
        ? vj_future_all(outer_inputs, 2)
        : nullptr;
    TEST_ASSERT(inner != nullptr && outer_pending != nullptr && outer != nullptr &&
                    vj_future_state(outer) == VJ_FUTURE_PENDING,
                "outer future_all should remain pending before external cancellation");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "outer future_all should retain inner partial packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer future_all should retain the inner nested closure");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of nested future_all should succeed");

    TEST_ASSERT(vj_promise_resolve(inner_pending_promise, 7),
                "inner future_all should resolve after outer cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(outer) == VJ_FUTURE_CANCELLED,
                "outer future_all should remain cancelled after inner completion");
    TEST_ASSERT(vj_future_get(inner, &packed_bits, nullptr) && packed_bits != 0,
                "inner future_all should retain its late packed result");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "outer cancellation should not release inner packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should not release the inner closure");

    TEST_ASSERT(vj_future_cancel(outer_pending),
                "outer pending sibling should cancel for callback cleanup");
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(inner_pending);
    vj_promise_destroy(inner_pending_promise);
    vj_future_release(outer_pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "outer cancellation source release should leave inner packed ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation source release should leave the inner closure");

    vj_future_release(inner);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "nested future_all late cleanup should reclaim packed roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested future_all late cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "nested future_all cancelled final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "nested future_all cancelled final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_catch_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 && array != 0,
                "future_all cancelled catch fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* caught = rejected
        ? vj_future_catch(rejected, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    rejected != nullptr && caught != nullptr && pending != nullptr,
                "future_all cancelled catch sources should allocate");

    VjFuture* outer_inputs[] = {caught, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after packed catch recovery");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around catch should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(caught);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the packed catch closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for aggregate cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled catch cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled catch cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_then_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_all cancelled then fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjFuture* mapped = recovery
        ? vj_future_then(recovery, native_async_identity_future_mapper, recovery)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    mapped != nullptr && pending != nullptr,
                "future_all cancelled then sources should allocate");

    VjFuture* outer_inputs[] = {mapped, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after packed then result");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around then should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(mapped);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the packed then closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for then cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled then cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled then cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled then final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled then final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_external_cancel_then_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_race cancelled then fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* inner_pending_promise = vj_promise_create();
    VjFuture* inner_pending = inner_pending_promise
        ? vj_promise_get_future(inner_pending_promise)
        : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    inner_pending_promise != nullptr && inner_pending != nullptr,
                "future_race cancelled then sources should allocate");

    VjFuture* inner_inputs[] = {object_future, array_future, inner_pending};
    VjFuture* inner = vj_future_all(inner_inputs, 3);
    VjFuture* mapped = inner
        ? vj_future_then(inner, native_async_identity_future_mapper, inner)
        : nullptr;
    VjFuture* loser = vj_future_create();
    TEST_ASSERT(inner != nullptr && mapped != nullptr && loser != nullptr &&
                    vj_future_state(mapped) == VJ_FUTURE_PENDING,
                "future_race should wait for the packed then source");

    VjFuture* race_inputs[] = {mapped, loser};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    TEST_ASSERT(raced != nullptr && vj_future_state(raced) == VJ_FUTURE_PENDING,
                "future_race should remain pending before external cancellation");
    TEST_ASSERT(vj_future_cancel(raced),
                "external cancellation of future_race around then should succeed");

    TEST_ASSERT(vj_promise_resolve(inner_pending_promise, 7),
                "packed then source should complete after race cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should remain cancelled after the late packed then result");
    TEST_ASSERT(vj_future_get(inner, &packed_bits, nullptr) && packed_bits != 0,
                "future_race should allow the nested source to materialize its packed result");
    TEST_ASSERT(vj_future_state(mapped) == VJ_FUTURE_RESOLVED,
                "future_then should resolve before the late race callback settles");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "cancelled future_race should preserve packed then ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled future_race should preserve the packed then closure");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(inner_pending);
    vj_promise_destroy(inner_pending_promise);
    vj_future_release(inner);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_race source release should leave packed then ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race source release should leave the packed then closure");

    TEST_ASSERT(vj_future_cancel(loser),
                "future_race loser should cancel for callback cleanup");
    vj_future_release(loser);
    vj_future_release(mapped);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race then cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race then cleanup should reclaim the closure exactly once");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race then final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race then final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_external_cancel_catch_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 && array != 0,
                "future_race cancelled catch fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery = nullptr;
    VjFuture* recovery_inputs[] = {object_future, array_future};
    recovery = vj_future_all(recovery_inputs, 2);
    VjPromise* source_promise = vj_promise_create();
    VjFuture* rejected = source_promise
        ? vj_promise_get_future(source_promise)
        : nullptr;
    VjFuture* caught = (rejected && recovery)
        ? vj_future_catch(rejected, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* loser = vj_future_create();
    TEST_ASSERT(recovery != nullptr && rejected != nullptr && caught != nullptr &&
                    source_promise != nullptr && loser != nullptr &&
                    vj_future_state(caught) == VJ_FUTURE_PENDING,
                "future_race should wait for the pending catch source");

    VjFuture* race_inputs[] = {caught, loser};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    TEST_ASSERT(raced != nullptr && vj_future_state(raced) == VJ_FUTURE_PENDING,
                "future_race should remain pending before external cancellation");
    TEST_ASSERT(vj_future_cancel(raced),
                "external cancellation of future_race around catch should succeed");

    TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                "packed catch source should reject after race cancellation");
    vj_rt_object_set_field(object, 0, 0);
    vj_native_async_error_release(source_error);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(rejected);
    vj_promise_destroy(source_promise);
    vj_async_clear_ownership();
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should remain cancelled after the late packed catch result");
    TEST_ASSERT(vj_future_get(caught, &packed_bits, nullptr) && packed_bits != 0,
                "future_catch should materialize its late packed recovery result");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "cancelled future_race should preserve packed catch ownership");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled future_race should preserve the packed catch closure");

    TEST_ASSERT(vj_future_cancel(loser),
                "future_race loser should cancel for callback cleanup");
    vj_future_release(loser);
    vj_future_release(caught);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race catch cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race catch cleanup should reclaim the closure exactly once");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_race catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_race catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_race_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && loser_array != 0,
                "future_all cancelled race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* inner_inputs[] = {object_future, array_future};
    VjFuture* inner = vj_future_all(inner_inputs, 2);
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    VjFuture* race_inputs[] = {inner, loser};
    VjFuture* raced = (inner && loser)
        ? vj_future_race(race_inputs, 2)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && inner != nullptr &&
                    loser != nullptr && raced != nullptr && pending != nullptr &&
                    vj_future_state(raced) == VJ_FUTURE_RESOLVED,
                "future_all should receive a completed packed future_race result");

    VjFuture* outer_inputs[] = {raced, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after packed race result");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around race should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(inner);
    vj_future_release(loser);
    vj_future_release(raced);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the packed race closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for race cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled race cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled race cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_race_catch_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 &&
                    array != 0 && loser_array != 0,
                "future_all cancelled race catch fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* caught = (rejected && recovery)
        ? vj_future_catch(rejected, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    VjFuture* race_inputs[] = {caught, loser};
    VjFuture* raced = (caught && loser)
        ? vj_future_race(race_inputs, 2)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    rejected != nullptr && caught != nullptr && loser != nullptr &&
                    raced != nullptr && pending != nullptr &&
                    vj_future_state(raced) == VJ_FUTURE_RESOLVED,
                "future_all should receive a completed packed catch race result");

    VjFuture* outer_inputs[] = {raced, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after catch race result");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around catch race should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(caught);
    vj_future_release(loser);
    vj_future_release(raced);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the packed catch race closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for catch race cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled catch race cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled catch race cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled catch race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled catch race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_race_then_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && loser_array != 0,
                "future_all cancelled race then fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjFuture* mapped = recovery
        ? vj_future_then(recovery, native_async_identity_future_mapper, recovery)
        : nullptr;
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    VjFuture* race_inputs[] = {mapped, loser};
    VjFuture* raced = (mapped && loser)
        ? vj_future_race(race_inputs, 2)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    mapped != nullptr && loser != nullptr && raced != nullptr &&
                    pending != nullptr && vj_future_state(raced) == VJ_FUTURE_RESOLVED,
                "future_all should receive a completed packed then race result");

    VjFuture* outer_inputs[] = {raced, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after then race result");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around then race should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(mapped);
    vj_future_release(loser);
    vj_future_release(raced);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the packed then race closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for then race cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled then race cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled then race cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled then race final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled then race final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_then_race_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && loser_array != 0,
                "future_all cancelled then race fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* inner_inputs[] = {object_future, array_future};
    VjFuture* inner = vj_future_all(inner_inputs, 2);
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    VjFuture* race_inputs[] = {inner, loser};
    VjFuture* raced = (inner && loser)
        ? vj_future_race(race_inputs, 2)
        : nullptr;
    VjFuture* mapped = raced
        ? vj_future_then(raced, native_async_identity_future_mapper, raced)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && inner != nullptr &&
                    loser != nullptr && raced != nullptr && mapped != nullptr &&
                    pending != nullptr && vj_future_state(mapped) == VJ_FUTURE_RESOLVED,
                "future_all should receive a completed packed then race result");

    VjFuture* outer_inputs[] = {mapped, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after then race mapping");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around then race should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(inner);
    vj_future_release(loser);
    vj_future_release(raced);
    vj_future_release(mapped);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the mapped then race closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for then race mapping cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled then race mapping should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled then race mapping should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled then race mapping final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled then race mapping final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_race_catch_error_packed_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 &&
                    array != 0 && loser_array != 0,
                "future_all cancelled race catch-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjFuture* rejected = vj_future_rejected(source_error);
    VjFuture* race_inputs[] = {rejected};
    VjFuture* raced = rejected ? vj_future_race(race_inputs, 1) : nullptr;
    VjFuture* caught = (raced && recovery)
        ? vj_future_catch(raced, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    rejected != nullptr && raced != nullptr && caught != nullptr &&
                    loser != nullptr && pending != nullptr &&
                    vj_future_state(raced) == VJ_FUTURE_REJECTED &&
                    vj_future_state(caught) == VJ_FUTURE_RESOLVED,
                "future_all should receive a completed packed catch recovery after race error");

    VjFuture* outer_inputs[] = {caught, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for the pending sibling after race catch recovery");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all around race catch should succeed");

    vj_rt_object_set_field(object, 0, 0);
    vj_native_async_error_release(source_error);
    vj_future_release(rejected);
    vj_future_release(raced);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(caught);
    vj_future_release(loser);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "race catch recovery should release source error ownership before sibling cleanup");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the packed race catch closure until sibling cleanup");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for race catch cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled race catch cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled race catch cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled race catch final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled race catch final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_late_then_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    VjNativeAsyncError* typed_error = nullptr;
    TEST_ASSERT(env != nullptr && object != 0,
                "future_all cancelled late then-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    typed_error = vj_native_async_error_create((uint64_t)object);
    TEST_ASSERT(typed_error != nullptr,
                "future_all cancelled late then-error should allocate typed error");
    vj_rt_object_set_field(object, 0, 0);

    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjFuture* mapped = source
        ? vj_future_then(source, native_async_reject_typed_error_mapper, typed_error)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(source_promise != nullptr && source != nullptr && mapped != nullptr &&
                    pending != nullptr && vj_future_state(mapped) == VJ_FUTURE_PENDING,
                "future_all cancelled late then-error sources should remain pending");

    VjFuture* outer_inputs[] = {mapped, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for late then-error and pending sibling");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all before late then-error should succeed");

    TEST_ASSERT(vj_promise_resolve(source_promise, 7),
                "future_then source should resolve into a late typed error after cancellation");
    TEST_ASSERT(vj_future_state(mapped) == VJ_FUTURE_REJECTED,
                "future_then should reject with the late typed error");
    TEST_ASSERT(vj_future_state(outer) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after late then-error rejection");

    vj_native_async_error_release(typed_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    vj_rt_object_set_field(object, 0, 0);
    vj_future_release(mapped);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "cancelled future_all late then-error should release the typed error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all late then-error should release the error closure");

    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for late then-error cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all late then-error cleanup should remain root-balanced");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all late then-error final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all late then-error final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_late_catch_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const source_array = vj_array_new_sized(1);
    VjNativeAsyncError* source_error =
        vj_native_async_error_create((uint64_t)source_array);
    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(source_error != nullptr && env != nullptr && object != 0 && array != 0,
                "future_all cancelled late catch-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* recovery_inputs[] = {object_future, array_future};
    VjFuture* recovery = vj_future_all(recovery_inputs, 2);
    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = source_promise ? vj_promise_get_future(source_promise) : nullptr;
    VjFuture* caught = (source && recovery)
        ? vj_future_catch(source, native_async_identity_error_future_handler, recovery)
        : nullptr;
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && recovery != nullptr &&
                    source_promise != nullptr && source != nullptr && caught != nullptr &&
                    pending != nullptr && vj_future_state(caught) == VJ_FUTURE_PENDING,
                "future_all cancelled late catch-error sources should remain pending");

    VjFuture* outer_inputs[] = {caught, pending};
    VjFuture* outer = vj_future_all(outer_inputs, 2);
    TEST_ASSERT(outer != nullptr && vj_future_state(outer) == VJ_FUTURE_PENDING,
                "future_all should wait for late catch-error and pending sibling");
    TEST_ASSERT(vj_future_cancel(outer),
                "external cancellation of future_all before late catch-error should succeed");

    TEST_ASSERT(vj_promise_reject(source_promise, source_error),
                "future_catch source should reject into packed recovery after cancellation");
    TEST_ASSERT(vj_future_state(caught) == VJ_FUTURE_RESOLVED,
                "future_catch should resolve with the late packed recovery");
    TEST_ASSERT(vj_future_state(outer) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after late catch recovery");

    vj_rt_object_set_field(object, 0, 0);
    vj_native_async_error_release(source_error);
    vj_future_release(source);
    vj_promise_destroy(source_promise);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(recovery);
    vj_future_release(caught);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "cancelled future_all late catch-error should release the source error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "outer cancellation should retain the late catch closure until sibling cleanup");

    TEST_ASSERT(vj_future_cancel(pending),
                "future_all pending sibling should cancel for late catch-error cleanup");
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all late catch-error cleanup should reclaim every root exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all late catch-error cleanup should reclaim the closure exactly once");

    vj_future_release(outer);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all late catch-error final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all late catch-error final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_race_inherits_winner_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const winner_array = vj_array_new_sized(1);
    int64_t const loser_array = vj_array_new_sized(1);
    VjFuture* winner = vj_future_resolved((uint64_t)winner_array);
    VjFuture* loser = vj_future_resolved((uint64_t)loser_array);
    vj_async_clear_ownership();
    VjFuture* inputs[] = {winner, loser};
    VjFuture* raced = vj_future_race(inputs, 2);
    uint64_t observed = 0;
    TEST_ASSERT(vj_future_get(raced, &observed, nullptr) &&
                    observed == (uint64_t)winner_array,
                "future_race should preserve winner across ownership contexts");

    vj_future_release(winner);
    vj_future_release(loser);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_race should inherit winner ownership");
    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race inherited ownership should release exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_race_cancelled_winner_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_race cancelled-winner fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_race cancelled-winner fixture should retain its nested closure");

    VjFuture* cancelled = vj_future_create();
    VjFuture* resolved = vj_future_resolved((uint64_t)object);
    TEST_ASSERT(cancelled != nullptr && resolved != nullptr,
                "future_race cancelled-winner inputs should allocate");
    TEST_ASSERT(vj_future_cancel(cancelled),
                "future_race cancelled-winner source should cancel");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {cancelled, resolved};
    VjFuture* raced = vj_future_race(inputs, 2);
    TEST_ASSERT(raced != nullptr,
                "future_race cancelled-winner result should allocate");
    TEST_ASSERT(vj_future_state(raced) == VJ_FUTURE_CANCELLED,
                "future_race should preserve the cancelled winner state");

    vj_future_release(cancelled);
    vj_future_release(resolved);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race cancelled winner should not retain a later resolved aggregate");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_race cancelled winner should not retain a later nested closure");

    vj_future_release(raced);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_race cancelled winner final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_race cancelled winner final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_inherits_element_ownership(void) {
    vj_native_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    int64_t const first_array = vj_array_new_sized(1);
    int64_t const second_array = vj_array_new_sized(1);
    VjFuture* first = vj_future_resolved((uint64_t)first_array);
    VjFuture* second = vj_future_resolved((uint64_t)second_array);
    vj_async_clear_ownership();
    VjFuture* inputs[] = {first, second};
    VjFuture* combined = vj_future_all(inputs, 2);
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_get(combined, &packed_bits, nullptr),
                "future_all should resolve across ownership contexts");
    uint64_t const* packed = reinterpret_cast<uint64_t*>((uintptr_t)packed_bits);
    TEST_ASSERT(packed[0] == (uint64_t)first_array &&
                    packed[1] == (uint64_t)second_array,
                "future_all should preserve both aggregate values");

    vj_future_release(first);
    vj_future_release(second);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain each input element ownership");
    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all should release each inherited element ownership");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
}

static void test_native_runtime_async_future_all_nested_aggregate_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_all nested aggregate fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all object fixture should retain its nested closure");

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the nested closure after source removal");
    vj_async_clear_ownership();
    VjFuture* inputs[] = {object_future, array_future};
    VjFuture* combined = vj_future_all(inputs, 2);
    uint64_t packed_bits = 0;
    TEST_ASSERT(vj_future_get(combined, &packed_bits, nullptr),
                "future_all should resolve nested aggregate values");
    uint64_t const* packed = reinterpret_cast<uint64_t*>((uintptr_t)packed_bits);
    TEST_ASSERT(packed[0] == (uint64_t)object && packed[1] == (uint64_t)array,
                "future_all should preserve heterogeneous aggregate values");

    vj_future_release(object_future);
    vj_future_release(array_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain both nested aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the nested object closure");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all should release heterogeneous aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all should release the nested object closure");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_cancelled_partial_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "future_all cancelled partial fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all cancelled partial fixture should retain its nested closure");

    VjFuture* resolved = vj_future_resolved((uint64_t)object);
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(resolved != nullptr && pending != nullptr,
                "future_all cancelled partial inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {resolved, pending};
    VjFuture* combined = vj_future_all(inputs, 2);
    TEST_ASSERT(combined != nullptr,
                "future_all cancelled partial result should allocate");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending until the second input settles");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain the partial aggregate before cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before cancellation");

    TEST_ASSERT(vj_future_cancel(pending),
                "cancelling the pending future should cancel future_all");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should become cancelled when an input is cancelled");

    vj_future_release(resolved);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all should release its partial aggregate during cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all should release its partial nested closure during cancellation");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all should release the partial aggregate exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all should release the partial nested closure exactly once");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_cancelled_multi_partial_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_all cancelled multi-partial fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all cancelled multi-partial fixture should retain its nested closure");

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && pending != nullptr,
                "future_all cancelled multi-partial inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {object_future, array_future, pending};
    VjFuture* combined = vj_future_all(inputs, 3);
    TEST_ASSERT(combined != nullptr,
                "future_all cancelled multi-partial result should allocate");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending while the final input is pending");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_all should retain both partial aggregate elements before cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before cancellation");

    TEST_ASSERT(vj_future_cancel(pending),
                "cancelling the final pending input should cancel future_all");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should become cancelled after multiple partial inputs");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all should release every partial aggregate element");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all should release every partial nested closure");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled future_all final release should not double-release partial elements");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled future_all final release should not double-release nested closures");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_partial_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_all external-cancel fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all external-cancel fixture should retain its nested closure");

    VjFuture* first = vj_future_resolved((uint64_t)object);
    VjPromise* second_promise = vj_promise_create();
    VjFuture* second = second_promise ? vj_promise_get_future(second_promise) : nullptr;
    TEST_ASSERT(first != nullptr && second_promise != nullptr && second != nullptr,
                "future_all external-cancel inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {first, second};
    VjFuture* combined = vj_future_all(inputs, 2);
    TEST_ASSERT(combined != nullptr && vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending before external cancellation");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain the partial aggregate before external cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before external cancellation");

    TEST_ASSERT(vj_future_cancel(combined),
                "external cancellation should win for future_all");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after external cancellation");
    vj_future_release(first);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "external cancellation should defer partial cleanup until remaining input settles");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "external cancellation should retain partial closure until remaining input settles");

    TEST_ASSERT(vj_promise_resolve(second_promise, (uint64_t)array),
                "remaining future should still resolve after aggregate cancellation");
    vj_promise_destroy(second_promise);
    vj_future_release(second);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "external-cancelled future_all should release all partial aggregate roots");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "external-cancelled future_all should release the partial nested closure");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "external-cancelled future_all final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "external-cancelled future_all final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_nested_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const error_object = vj_rt_object_new(1);
    int64_t const value_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && error_object != 0 && value_array != 0,
                "future_all nested typed-error fixture should allocate");
    vj_rt_object_set_field(error_object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)error_object);
    TEST_ASSERT(typed_error != nullptr,
                "future_all nested typed error should allocate");
    vj_rt_object_set_field(error_object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "typed error should retain its nested closure after source removal");

    VjFuture* rejected = vj_future_rejected(typed_error);
    VjFuture* resolved = vj_future_resolved((uint64_t)value_array);
    vj_async_clear_ownership();
    VjFuture* inputs[] = {rejected, resolved};
    VjFuture* combined = vj_future_all(inputs, 2);
    void* observed_error = nullptr;
    uint64_t ignored_value = 0;
    TEST_ASSERT(!vj_future_get(combined, &ignored_value, &observed_error) &&
                    observed_error == typed_error,
                "future_all should preserve nested typed rejection across contexts");

    vj_future_release(rejected);
    vj_future_release(resolved);
    vj_native_async_error_release(typed_error);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "future_all should retain the nested error root after input release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the nested error closure after input release");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all should release the nested error root");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_all should release the nested typed error wrapper");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all should release the nested error closure");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_late_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const error_array = vj_array_new_sized(1);
    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)error_array);
    TEST_ASSERT(env != nullptr && object != 0 && typed_error != nullptr,
                "future_all cancelled-late-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* first = vj_future_resolved((uint64_t)object);
    VjPromise* second_promise = vj_promise_create();
    VjFuture* second = second_promise ? vj_promise_get_future(second_promise) : nullptr;
    TEST_ASSERT(first != nullptr && second_promise != nullptr && second != nullptr,
                "future_all cancelled-late-error inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    VjFuture* inputs[] = {first, second};
    VjFuture* combined = vj_future_all(inputs, 2);
    TEST_ASSERT(combined != nullptr,
                "future_all cancelled-late-error combined future should allocate");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "future_all should retain partial object ownership before cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before cancellation");
    TEST_ASSERT(vj_future_cancel(combined),
                "externally cancelling future_all before late error should succeed");

    TEST_ASSERT(vj_promise_reject(second_promise, typed_error),
                "future_all late error source should reject after cancellation");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after late typed error");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should retain source object and typed-error roots until sources release");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "future_all should retain the late typed error until source release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial closure until source release");

    vj_native_async_error_release(typed_error);
    vj_future_release(first);
    vj_promise_destroy(second_promise);
    vj_future_release(second);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all late error cleanup should reclaim all aggregate roots exactly once");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_all late error cleanup should reclaim the typed error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all late error cleanup should reclaim the partial closure exactly once");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all cancelled-late-error final release should remain balanced");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all cancelled-late-error final release should remain closure-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_multi_partial_late_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    int64_t const error_array = vj_array_new_sized(1);
    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)error_array);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0 && typed_error != nullptr,
                "future_all multi-partial late-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjPromise* error_promise = vj_promise_create();
    VjFuture* error_future = error_promise ? vj_promise_get_future(error_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && array_future != nullptr &&
                    error_promise != nullptr && error_future != nullptr,
                "future_all multi-partial late-error inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {object_future, array_future, error_future};
    VjFuture* combined = vj_future_all(inputs, 3);
    TEST_ASSERT(combined != nullptr,
                "future_all multi-partial late-error result should allocate");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending before external cancellation");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 5,
                "future_all should retain two partial aggregates and the pending typed error");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before cancellation");

    TEST_ASSERT(vj_future_cancel(combined),
                "externally cancelling multi-partial future_all should succeed");
    TEST_ASSERT(vj_promise_reject(error_promise, typed_error),
                "future_all multi-partial late typed-error source should reject");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after the late typed error");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "future_all should release packed partials after the final late error callback");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "future_all should retain the late typed error until source release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the source nested closure after packed cleanup");

    vj_native_async_error_release(typed_error);
    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_promise_destroy(error_promise);
    vj_future_release(error_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all multi-partial late-error cleanup should reclaim all roots exactly once");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "future_all multi-partial late-error cleanup should reclaim the typed error exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all multi-partial late-error cleanup should remain closure-balanced");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all multi-partial final release should remain root-balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_multi_partial_late_resolution_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const first_array = vj_array_new_sized(1);
    int64_t const late_array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && first_array != 0 && late_array != 0,
                "future_all multi-partial late-resolution fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* first_array_future = vj_future_resolved((uint64_t)first_array);
    VjPromise* late_promise = vj_promise_create();
    VjFuture* late_future = late_promise ? vj_promise_get_future(late_promise) : nullptr;
    TEST_ASSERT(object_future != nullptr && first_array_future != nullptr &&
                    late_promise != nullptr && late_future != nullptr,
                "future_all multi-partial late-resolution inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {object_future, first_array_future, late_future};
    VjFuture* combined = vj_future_all(inputs, 3);
    TEST_ASSERT(combined != nullptr,
                "future_all multi-partial late-resolution result should allocate");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending before late resolution");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_all should retain two partial aggregate values before cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before cancellation");

    TEST_ASSERT(vj_future_cancel(combined),
                "externally cancelling multi-partial late-resolution future_all should succeed");
    TEST_ASSERT(vj_promise_resolve(late_promise, (uint64_t)late_array),
                "future_all late source should resolve after external cancellation");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after the late resolution");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 3,
                "future_all should release all packed values after the final late resolution");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the source nested closure after packed cleanup");

    vj_future_release(object_future);
    vj_future_release(first_array_future);
    vj_promise_destroy(late_promise);
    vj_future_release(late_future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all multi-partial late-resolution cleanup should reclaim all roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all multi-partial late-resolution cleanup should reclaim the nested closure");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all multi-partial late-resolution final release should remain balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_future_all_external_cancel_multi_partial_source_cancel_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    int64_t const array = vj_array_new_sized(1);
    TEST_ASSERT(env != nullptr && object != 0 && array != 0,
                "future_all multi-partial source-cancel fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjFuture* object_future = vj_future_resolved((uint64_t)object);
    VjFuture* array_future = vj_future_resolved((uint64_t)array);
    VjFuture* pending = vj_future_create();
    TEST_ASSERT(object_future != nullptr && array_future != nullptr && pending != nullptr,
                "future_all multi-partial source-cancel inputs should allocate");
    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();

    VjFuture* inputs[] = {object_future, array_future, pending};
    VjFuture* combined = vj_future_all(inputs, 3);
    TEST_ASSERT(combined != nullptr,
                "future_all multi-partial source-cancel result should allocate");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_PENDING,
                "future_all should remain pending before external cancellation");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 4,
                "future_all should retain two partial aggregate values before cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the partial nested closure before cancellation");

    TEST_ASSERT(vj_future_cancel(combined),
                "externally cancelling multi-partial source-cancel future_all should succeed");
    TEST_ASSERT(vj_future_cancel(pending),
                "future_all final source should cancel after external aggregate cancellation");
    TEST_ASSERT(vj_future_state(combined) == VJ_FUTURE_CANCELLED,
                "future_all should remain cancelled after the late source cancellation");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 2,
                "future_all should release packed partials after the final source cancellation");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "future_all should retain the source nested closure after packed cleanup");

    vj_future_release(object_future);
    vj_future_release(array_future);
    vj_future_release(pending);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all multi-partial source-cancel cleanup should reclaim all roots exactly once");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "future_all multi-partial source-cancel cleanup should reclaim the nested closure");

    vj_future_release(combined);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "future_all multi-partial source-cancel final release should remain balanced");

    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_nested_task_argument_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "nested task argument fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    uint64_t arg_bits = (uint64_t)object;
    VjFuture* future = vj_executor_spawn_owned(
        executor, native_async_return_arg, &arg_bits,
        vj_native_async_task_arg_ownership());
    TEST_ASSERT(future != nullptr, "nested task argument future should allocate");

    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "task argument should retain the nested object root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "task argument should retain the nested closure after source removal");
    vj_async_clear_ownership();

    std::thread worker([&]() {
        TEST_ASSERT(vj_executor_tick(executor), "nested task argument worker should tick");
    });
    worker.join();

    uint64_t result = 0;
    TEST_ASSERT(vj_future_get(future, &result, nullptr),
                "nested task argument future should resolve");
    TEST_ASSERT(result == (uint64_t)object,
                "nested task argument should preserve the object handle");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "task result should retain the nested object after task release");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "task result should retain the nested closure after task release");

    vj_future_release(future);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "task result release should release the nested object root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "task result release should release the nested closure");
    vj_executor_destroy(executor);
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_nested_task_argument_drain_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "drained task argument fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    uint64_t arg_bits = (uint64_t)object;
    VjFuture* future = vj_executor_spawn_owned(
        executor, native_async_return_arg, &arg_bits,
        vj_native_async_task_arg_ownership());
    TEST_ASSERT(future != nullptr, "drained task argument future should allocate");

    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "queued task should retain the nested object root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "queued task should retain the nested closure");

    vj_executor_destroy(executor);
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "executor drain should release the queued object root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "executor drain should release the queued nested closure");

    vj_future_release(future);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_nested_task_argument_cancel_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "cancelled task argument fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    uint64_t arg_bits = (uint64_t)object;
    VjFuture* future = vj_executor_spawn_owned(
        executor, native_async_return_arg, &arg_bits,
        vj_native_async_task_arg_ownership());
    TEST_ASSERT(future != nullptr, "cancelled task argument future should allocate");

    vj_rt_object_set_field(object, 0, 0);
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_cancel(future),
                "queued task result future should be cancellable");
    TEST_ASSERT(vj_future_state(future) == VJ_FUTURE_CANCELLED,
                "queued task result future should report cancelled state");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "cancelled queued task should retain its nested object until execution cleanup");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled queued task should retain its nested closure until execution cleanup");

    std::thread worker([&]() {
        TEST_ASSERT(vj_executor_tick(executor), "cancelled task worker should still drain task");
    });
    worker.join();
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled task execution should release the nested object root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled task execution should release the nested closure");

    vj_future_release(future);
    vj_executor_destroy(executor);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_throw_nested_typed_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "async throw nested typed-error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)object);
    TEST_ASSERT(typed_error != nullptr,
                "async throw nested typed error should allocate");
    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "async throw error should retain its nested closure");

    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    VjFuture* future = vj_executor_spawn(executor, native_async_throw_error, typed_error);
    TEST_ASSERT(future != nullptr, "async throw future should allocate");
    vj_async_clear_ownership();

    std::thread worker([&]() {
        TEST_ASSERT(vj_executor_tick(executor), "async throw worker should tick");
    });
    worker.join();

    void* observed_error = nullptr;
    TEST_ASSERT(!vj_future_get(future, nullptr, &observed_error),
                "async throw future should reject");
    TEST_ASSERT(observed_error == typed_error,
                "async throw should preserve the typed error pointer");
    vj_native_async_error_release(typed_error);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "async throw future should retain the typed error wrapper");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "async throw future should retain the nested error root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "async throw future should retain the nested error closure");

    vj_future_release(future);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "async throw future release should release the typed error wrapper");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "async throw future release should release the nested error root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "async throw future release should release the nested error closure");

    vj_executor_destroy(executor);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

static void test_native_runtime_async_cancelled_throw_nested_error_ownership(void) {
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
    vj_async_clear_ownership();
    vj_async_set_ownership(vj_native_async_ownership());

    void* env = vj_closure_pack(reinterpret_cast<void*>(&native_closure_lifecycle_stub),
                                0, nullptr);
    int64_t const object = vj_rt_object_new(1);
    TEST_ASSERT(env != nullptr && object != 0,
                "cancelled throw nested error fixture should allocate");
    vj_rt_object_set_field(object, 0, (int64_t)(uintptr_t)env);
    vj_closure_release(env);

    VjNativeAsyncError* typed_error =
        vj_native_async_error_create((uint64_t)object);
    TEST_ASSERT(typed_error != nullptr,
                "cancelled throw nested typed error should allocate");
    vj_rt_object_set_field(object, 0, 0);
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled throw fixture should retain its nested closure");

    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    VjFuture* future = vj_executor_spawn(executor, native_async_throw_error, typed_error);
    TEST_ASSERT(future != nullptr, "cancelled throw future should allocate");
    vj_async_clear_ownership();
    TEST_ASSERT(vj_future_cancel(future),
                "queued throw future should be cancellable");
    TEST_ASSERT(vj_future_state(future) == VJ_FUTURE_CANCELLED,
                "queued throw future should report cancelled state");

    std::thread worker([&]() {
        TEST_ASSERT(vj_executor_tick(executor), "cancelled throw worker should still tick");
    });
    worker.join();
    TEST_ASSERT(vj_future_state(future) == VJ_FUTURE_CANCELLED,
                "cancelled throw task must not overwrite future state");
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 1,
                "cancelled throw should not add a future error registration");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 1,
                "cancelled throw should retain only the external error root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 1,
                "cancelled throw should retain only the external error closure");

    vj_native_async_error_release(typed_error);
    TEST_ASSERT(vj_native_runtime_live_async_errors() == 0,
                "cancelled throw external error release should reclaim wrapper");
    TEST_ASSERT(vj_native_runtime_live_async_roots() == 0,
                "cancelled throw external error release should reclaim root");
    TEST_ASSERT(vj_closure_runtime_live_envs() == 0,
                "cancelled throw external error release should reclaim closure");

    vj_future_release(future);
    vj_executor_destroy(executor);
    vj_async_clear_ownership();
    vj_native_runtime_cleanup();
    vj_closure_runtime_cleanup();
}

// NOLINTEND(bugprone-narrowing-conversions)
// NOLINTEND(cert-err52-cpp)
// NOLINTEND(readability-named-parameter)
// NOLINTEND(readability-function-size)
// NOLINTEND(performance-no-int-to-ptr)
