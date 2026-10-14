#include "debug/diagnostics_abi.hpp"
#include "vj/debug_server_view.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <utility>

static_assert(std::is_standard_layout_v<VjDiagnosticsSessionOptions>);
static_assert(std::is_standard_layout_v<VjDiagnosticsSessionSnapshot>);
static_assert(std::is_standard_layout_v<VjDiagnosticsEvent>);
static_assert(std::is_standard_layout_v<VjDiagnosticsEventSink>);
static_assert(std::is_standard_layout_v<VjDiagnosticsDebugEvent>);
static_assert(std::is_standard_layout_v<VjDiagnosticsDebugEventSink>);
static_assert(std::is_standard_layout_v<VjDiagnosticsInputText>);
static_assert(std::is_standard_layout_v<VjDiagnosticsDebugRequest>);
static_assert(std::is_standard_layout_v<VjDiagnosticsDebugResponse>);
static_assert(std::is_standard_layout_v<VjDiagnosticsControlRequest>);
static_assert(std::is_standard_layout_v<VjDiagnosticsMetadataRequest>);
static_assert(std::is_standard_layout_v<VjDiagnosticsText>);
static_assert(std::is_standard_layout_v<VjDiagnosticsFrameRecord>);
static_assert(std::is_standard_layout_v<VjDiagnosticsVariableRecord>);
static_assert(std::is_standard_layout_v<VjDiagnosticsMetadataSnapshot>);
static_assert(std::is_standard_layout_v<VjDiagnosticsProfileEvent>);
static_assert(std::is_standard_layout_v<VjDiagnosticsProfileEventSink>);
static_assert(std::is_standard_layout_v<VjDiagnosticsCoreApi>);

#define ASSERT_TRUE(expr) \
    do { \
        if (!(expr)) { \
            std::fprintf(stderr, "assertion failed at line %d: %s\\n", __LINE__, #expr); \
            std::abort(); \
        } \
    } while (0)

static const VjDiagnosticsCoreApi* g_api = nullptr;
static VjDiagnosticsSession* g_callback_session = nullptr;
static int g_event_count = 0;
static VjDiagnosticsResult g_reentrant_result = VJ_DIAGNOSTICS_OK;
static VjDiagnosticsResult on_session_event(uint64_t listener_id,
                                            const VjDiagnosticsEvent* event) {
    ASSERT_TRUE(listener_id == 41);
    ASSERT_TRUE(event != nullptr);
    ASSERT_TRUE(event->kind == VJ_DIAGNOSTICS_EVENT_SESSION_CANCELLED);
    ASSERT_TRUE(event->message != nullptr);
    ++g_event_count;

    VjDiagnosticsSessionSnapshot snapshot = {};
    snapshot.struct_size = sizeof(snapshot);
    g_reentrant_result = g_api->get_snapshot(g_callback_session, &snapshot);
    return VJ_DIAGNOSTICS_OK;
}

static VjDiagnosticsDebugAction on_debug_event(uint64_t listener_id,
                                                const VjDiagnosticsDebugEvent* event) {
    ASSERT_TRUE(listener_id == 91);
    ASSERT_TRUE(event != nullptr);
    return VJ_DIAGNOSTICS_DEBUG_ACTION_CONTINUE;
}

static VjDiagnosticsSession* create_lifecycle_session(
    VjDiagnosticsSessionSnapshot* before) {
    ASSERT_TRUE(vj_diagnostics_core_get_api(VJ_DIAGNOSTICS_ABI_VERSION + 1) == nullptr);
    g_api = vj_diagnostics_core_get_api(VJ_DIAGNOSTICS_ABI_VERSION);
    ASSERT_TRUE(g_api != nullptr);
    ASSERT_TRUE(g_api->struct_size == sizeof(VjDiagnosticsCoreApi));
    ASSERT_TRUE(g_api->abi_version == VJ_DIAGNOSTICS_ABI_VERSION);

    VjDiagnosticsSessionOptions options = {};
    options.struct_size = sizeof(options);
    options.requested_capabilities = 0x35;
    VjDiagnosticsSession* session = nullptr;
    ASSERT_TRUE(g_api->create_session(&options, &session) == VJ_DIAGNOSTICS_OK);
    ASSERT_TRUE(session != nullptr);
    before->struct_size = sizeof(*before);
    ASSERT_TRUE(g_api->get_snapshot(session, before) == VJ_DIAGNOSTICS_OK);
    ASSERT_TRUE(before->state == VJ_DIAGNOSTICS_SESSION_ACTIVE);
    ASSERT_TRUE(before->capabilities == options.requested_capabilities);

    VjDiagnosticsEventSink sink = {};
    sink.struct_size = sizeof(sink);
    sink.listener_id = 41;
    sink.callback = on_session_event;
    ASSERT_TRUE(g_api->set_event_sink(session, &sink) == VJ_DIAGNOSTICS_OK);
    g_callback_session = session;
    return session;
}

static void cancel_lifecycle_session(VjDiagnosticsSession* session,
                                     const VjDiagnosticsSessionSnapshot* before) {
    VjDiagnosticsControlRequest cancel = {};
    cancel.struct_size = sizeof(cancel);
    cancel.kind = VJ_DIAGNOSTICS_CONTROL_CANCEL;
    ASSERT_TRUE(g_api->submit_control(session, &cancel) == VJ_DIAGNOSTICS_OK);
    ASSERT_TRUE(g_event_count == 1);
    ASSERT_TRUE(g_reentrant_result == VJ_DIAGNOSTICS_REENTRANT);

    VjDiagnosticsSessionSnapshot after = {};
    after.struct_size = sizeof(after);
    ASSERT_TRUE(g_api->get_snapshot(session, &after) == VJ_DIAGNOSTICS_OK);
    ASSERT_TRUE(after.state == VJ_DIAGNOSTICS_SESSION_CANCELLED);
    ASSERT_TRUE(after.generation == before->generation + 1);
    ASSERT_TRUE(g_api->submit_control(session, &cancel) == VJ_DIAGNOSTICS_CANCELLED);
    ASSERT_TRUE(g_api->close_session(session) == VJ_DIAGNOSTICS_OK);
}

static void test_abi_negotiation_and_lifecycle() {
    VjDiagnosticsSessionSnapshot before = {};
    VjDiagnosticsSession* session = create_lifecycle_session(&before);
    cancel_lifecycle_session(session, &before);
}

static void test_invalid_and_unsupported_requests() {
    ASSERT_TRUE(g_api->create_session(nullptr, nullptr) == VJ_DIAGNOSTICS_INVALID_ARGUMENT);

    VjDiagnosticsSessionOptions options = {};
    options.struct_size = sizeof(options);
    VjDiagnosticsSession* session = nullptr;
    ASSERT_TRUE(g_api->create_session(&options, &session) == VJ_DIAGNOSTICS_OK);

    VjDiagnosticsControlRequest pause = {};
    pause.struct_size = sizeof(pause);
    pause.kind = VJ_DIAGNOSTICS_CONTROL_PAUSE;
    ASSERT_TRUE(g_api->submit_control(session, &pause) == VJ_DIAGNOSTICS_INVALID_STATE);
    ASSERT_TRUE(g_api->close_session(session) == VJ_DIAGNOSTICS_OK);
}

static void test_core_owned_debug_request_contract() {
    VjDiagnosticsSessionOptions options = {};
    options.struct_size = sizeof(options);
    VjDiagnosticsSession* session = nullptr;
    ASSERT_TRUE(g_api->create_session(&options, &session) == VJ_DIAGNOSTICS_OK);

    VjDiagnosticsDebugRequest request = {};
    request.struct_size = sizeof(request);
    request.kind = VJ_DIAGNOSTICS_DEBUG_REQUEST_ADD_LINE_BREAKPOINT;
    request.source_line = 42;
    VjDiagnosticsDebugResponse* response = nullptr;
    ASSERT_TRUE(g_api->submit_debug_request(session, &request, &response) ==
                VJ_DIAGNOSTICS_INVALID_STATE);

    VjDiagnosticsDebugEventSink const invalid_sink = {};
    ASSERT_TRUE(g_api->set_debug_event_sink(session, &invalid_sink) ==
                VJ_DIAGNOSTICS_INVALID_ARGUMENT);
    VjDiagnosticsDebugEventSink sink = {};
    sink.struct_size = sizeof(sink);
    sink.listener_id = 91;
    sink.callback = on_debug_event;
    ASSERT_TRUE(g_api->set_debug_event_sink(session, &sink) == VJ_DIAGNOSTICS_OK);
    ASSERT_TRUE(g_api->close_session(session) == VJ_DIAGNOSTICS_OK);
}

static VjDiagnosticsResult on_profile_sink(uint64_t listener_id,
                                           const VjDiagnosticsProfileEvent* event) {
    ASSERT_TRUE(listener_id == 75);
    ASSERT_TRUE(event != nullptr);
    return VJ_DIAGNOSTICS_OK;
}

static void test_profile_sink_abi_contract() {
    VjDiagnosticsProfileEventSink const invalid = {};
    ASSERT_TRUE(g_api->set_profile_event_sink(&invalid) == VJ_DIAGNOSTICS_INVALID_ARGUMENT);
    VjDiagnosticsProfileEventSink sink = {};
    sink.struct_size = sizeof(sink);
    sink.listener_id = 75;
    sink.callback = on_profile_sink;
    ASSERT_TRUE(g_api->set_profile_event_sink(&sink) == VJ_DIAGNOSTICS_OK);
    ASSERT_TRUE(g_api->set_profile_event_sink(nullptr) == VJ_DIAGNOSTICS_OK);
}

static void test_debug_server_guard_lifecycle() {
    FILE* input = std::tmpfile();
    FILE* output = std::tmpfile();
    ASSERT_TRUE(input != nullptr);
    ASSERT_TRUE(output != nullptr);
    if (!input || !output) {
        if (input) std::fclose(input);
        if (output) std::fclose(output);
        return;
    }

    {
        vj::DebugServerGuard server(vj_debug_server_create(input, output));
        ASSERT_TRUE(server.raw() != nullptr);
        if (server.raw()) {
            vj::DebugServerGuard moved_server(std::move(server));
            ASSERT_TRUE(server.raw() == nullptr);
            ASSERT_TRUE(moved_server.raw() != nullptr);
        }
    }

    std::fclose(input);
    std::fclose(output);
}

int main() {
    test_abi_negotiation_and_lifecycle();
    test_invalid_and_unsupported_requests();
    test_core_owned_debug_request_contract();
    test_profile_sink_abi_contract();
    test_debug_server_guard_lifecycle();
    std::puts("Diagnostics ABI tests passed");
    return 0;
}
