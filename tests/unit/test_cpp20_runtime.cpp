/**
 * @file test_cpp20_runtime.cpp
 * @brief Phase 8 C++20 GC/VM/Runtime wrapper smoke tests.
 *
 * Tests: gc_view.hpp, vm_view.hpp, runtime_view.hpp
 *
 * Compile and run:
 *   zig build test-cpp20-runtime
 */

// ---- C API (mutable keyword guard for transitive ast.hpp includes) ----
#include <utility>
#include <algorithm>
#include <cstdint>
#include <chrono>
#include <condition_variable>
#include <limits>
#include <mutex>
#include <thread>
#include <atomic>
#include <vector>
#include "vj/vm.hpp"
#include "vj/async.hpp"
#include "vj/event_loop.hpp"
#include "vj/ir.hpp"
#include "vj/string_lib.hpp"
#include "vj/ffi.hpp"
#include "vj/ffi_view.hpp"
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define MUTABLE vj_mutable_
#ifdef __clang__
#pragma clang diagnostic pop
#endif
#include "vj/callframe.hpp"
#include "vj/gc.hpp"
#include "vj/memory.hpp"
#include "vj/runtime.hpp"
#include "vj/runtime_shutdown.hpp"
#include "vj/platform.hpp"
#include "vj/value.hpp"
#include "vj/collections.hpp"
#include "vj/vm_closure_impl.hpp"
#include "vj/crypto.hpp"
#include "vj/function_effect.hpp"
#ifdef VJ_USE_LIBSODIUM
extern "C" {
#include "sodium/crypto_aead_aes256gcm.h"
}
#endif
#undef mutable

int vj_collections_test_suite(void);

// ---- C++20 wrappers under test ----
#include "vj/gc_view.hpp"
#include "vj/vm_view.hpp"
#include "vj/runtime_view.hpp"
#include "vj/vm_cpp20_scaffold.hpp"
#include "vm/vm_context_internal.hpp"
#include "vj/runtime/vj_http_execution_frame.hpp"
#include "vj/net_backend_libuv_transport_impl.hpp"
#include "vj/net_backend_libuv_http_server_impl.hpp"
#include "vj/net_backend_libuv_http_client_impl.hpp"
#include "vj/net_http_protocol_impl.hpp"
#include "vm/net_backend.hpp"
#include "utils/vj_alloc.hpp"
#include "stdlib/task_libuv.hpp"
#include "stdlib/collection_hash_core.hpp"

// ---- Minimal stub definitions for runtime.c symbols ----
// runtime.c is NOT linked to keep dep chain minimal.
// runtime_view.hpp inline methods reference these symbols;
// stubs satisfy the linker. They are never called (guards check nullptr first).
void vj_runtime_shutdown(VjRuntime* /*unused*/) {}
bool vj_runtime_is_initialized(VjRuntime* /*unused*/) {
    return false;
}
VjVM* vj_runtime_get_vm(VjRuntime* /*unused*/) {
    return nullptr;
}
GC* vj_runtime_get_gc(VjRuntime* /*unused*/) {
    return nullptr;
}
void vj_runtime_get_stats(VjRuntime* /*unused*/, VjRuntimeStats* /*unused*/) {}
const char* vj_runtime_version(void) {
    return "0.0.0-stub";
}

// ---- C++ std ----
#include <cstdio>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <optional>
#include <type_traits>

#ifndef VJ_OS_WINDOWS
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

// Note: runtime.c is NOT linked in this test to keep deps minimal.
// VmGuard null-path tests use vm.cpp; RuntimeGuard uses runtime stubs only.

// ============================================================================
// Minimal test framework
// ============================================================================

static int g_pass = 0;
static int g_fail = 0;

class VmTestOwnerScope final {
public:
    explicit VmTestOwnerScope(VjVM* vm)
        : previous_(vj::vm::vj_vm_native_enter_impl(vm)) {}
    ~VmTestOwnerScope() { vj::vm::vj_vm_native_leave_impl(previous_); }
    VmTestOwnerScope(const VmTestOwnerScope&) = delete;
    VmTestOwnerScope& operator=(const VmTestOwnerScope&) = delete;

private:
    VjVM* previous_;
};

#define CHECK(cond, msg)                                                          \
    do {                                                                          \
        if (cond) {                                                               \
            ++g_pass;                                                             \
        } else {                                                                  \
            ++g_fail;                                                             \
            std::fprintf(stderr, "FAIL [%s:%d] %s\n", __FILE__, __LINE__, (msg)); \
        }                                                                         \
    } while (0)

#define CHECK_EQ(a, b, msg) CHECK((a) == (b), (msg))
#define CHECK_NE(a, b, msg) CHECK((a) != (b), (msg))
#define CHECK_SV(sv, str, msg) CHECK((sv) == std::string_view(str), (msg))

#ifndef VJ_OS_WINDOWS
static int open_loopback_client(int port) {
    int const fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

static int open_loopback_listener(int* port) {
    if (!port) return -1;
    int const fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int reuse = 1;
    (void)::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = 0;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
        ::listen(fd, 8) != 0) {
        ::close(fd);
        return -1;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        ::close(fd);
        return -1;
    }
    *port = ntohs(address.sin_port);
    return fd;
}

static int open_udp_loopback_receiver(int* port) {
    if (!port) return -1;
    int const fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    int receive_capacity = 256 * 1024;
    if (::setsockopt(fd, SOL_SOCKET, SO_RCVBUF,
                     &receive_capacity, sizeof(receive_capacity)) != 0) {
        ::close(fd);
        return -1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = 0;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(fd);
        return -1;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        ::close(fd);
        return -1;
    }
    *port = ntohs(address.sin_port);
    return fd;
}

static ssize_t receive_udp_datagram(int fd, void* output, size_t capacity) {
    if (fd < 0 || (!output && capacity > 0)) return -1;
    pollfd descriptor{fd, POLLIN, 0};
    if (::poll(&descriptor, 1, 2000) <= 0) return -1;
    return ::recv(fd, output, capacity, 0);
}

static bool send_udp_datagram(int fd, int port, const void* data, size_t size) {
    if (fd < 0 || port <= 0 || !data || size == 0) return false;
    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(static_cast<uint16_t>(port));
    destination.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return ::sendto(fd, data, size, 0,
                    reinterpret_cast<const sockaddr*>(&destination),
                    sizeof(destination)) == static_cast<ssize_t>(size);
}

static bool send_all_bytes(int fd, std::string_view bytes) {
    size_t sent = 0;
    while (sent < bytes.size()) {
        ssize_t const result = ::send(fd, bytes.data() + sent, bytes.size() - sent, 0);
        if (result <= 0) return false;
        sent += static_cast<size_t>(result);
    }
    return true;
}

static bool receive_exact_bytes(int fd, void* output, size_t size) {
    if (fd < 0 || (!output && size > 0)) return false;
    auto* const bytes = static_cast<std::uint8_t*>(output);
    size_t received = 0;
    while (received < size) {
        pollfd descriptor{fd, POLLIN, 0};
        if (::poll(&descriptor, 1, 2000) <= 0) return false;
        ssize_t const result = ::recv(fd, bytes + received, size - received, 0);
        if (result <= 0) return false;
        received += static_cast<size_t>(result);
    }
    return true;
}

static void close_with_reset(int* fd) {
    if (!fd || *fd < 0) return;
    linger reset{1, 0};
    (void)::setsockopt(*fd, SOL_SOCKET, SO_LINGER, &reset, sizeof(reset));
    ::close(*fd);
    *fd = -1;
}
#endif

// ============================================================================
// Owner-local HTTP execution frame contract
// ============================================================================

struct FrameReleaseProbe {
    int releases = 0;
};

static void release_frame_probe(void* owner, vj::runtime::VjHttpRequestFrame* /*frame*/) noexcept {
    auto* probe = static_cast<FrameReleaseProbe*>(owner);
    ++probe->releases;
}

static void test_http_request_frame_move_releases_once() {
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpRequestField::method), 0,
             "request method field offset is stable");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpRequestField::body), 4,
             "request body field offset is stable");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpRequestField::headers), 6,
             "request headers field offset is stable");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpRequestField::secure), 14,
             "request secure field offset is stable");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseField::status), 2,
             "response status field offset is stable");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseField::request), 5,
             "response request field offset is stable");
    CHECK_EQ(vj::runtime::VJ_HTTP_REQUEST_FIELD_COUNT, static_cast<std::size_t>(19),
             "request field count is stable");
    CHECK_EQ(vj::runtime::VJ_HTTP_RESPONSE_FIELD_COUNT, static_cast<std::size_t>(6),
             "response field count is stable");
    CHECK(vj::runtime::ownership::HttpFrameOwnership::request_frame ==
              vj::runtime::ownership::HandleTransfer::BorrowedView,
          "request frame entry is a borrowed owner-local view");
    CHECK(vj::runtime::ownership::HttpFrameOwnership::response_sink ==
              vj::runtime::ownership::HandleTransfer::BorrowedView,
          "response sink entry is a borrowed owner-local view");
    CHECK(!vj::runtime::ownership::HttpFrameOwnership::public_aggregate_materialized_before_entry,
          "frame entry does not materialize public aggregate first");
    CHECK(!vj::runtime::ownership::HttpFrameOwnership::global_storage_allowed,
          "borrowed frame cannot enter global storage");
    CHECK(!vj::runtime::ownership::HttpFrameOwnership::heap_storage_allowed,
          "borrowed frame cannot enter heap storage");
    CHECK(!vj::runtime::ownership::HttpFrameOwnership::detached_task_allowed,
          "borrowed frame cannot enter detached tasks");
    CHECK(!vj::runtime::ownership::HttpFrameOwnership::post_request_callback_allowed,
          "borrowed frame cannot enter post-request callbacks");
    CHECK(vj::runtime::ownership::HttpFrameOwnership::borrow_across_await_requires_owned_promotion,
          "borrowed frame requires owned promotion before await");
    CHECK(vj::runtime::VjHttpRouteFallbackContract::unsupported_handlers_use_managed_aggregate,
          "unsupported handlers use the managed aggregate entry");
    CHECK(vj::runtime::VjHttpRouteFallbackContract::deoptimization_reconstructs_from_owner_record,
          "deoptimization reconstructs from the owner-local record");
    CHECK(vj::runtime::VjHttpRouteFallbackContract::frame_only_handlers_have_no_aggregate_reconstruction,
          "frame-only handlers do not invent an aggregate fallback identity");
    CHECK(vj::runtime::VjHttpRouteEntryMode::managed_aggregate !=
              vj::runtime::VjHttpRouteEntryMode::borrowed_frame,
          "route entry modes remain distinct");
    CHECK(vj::runtime::VjHttpRouteFallbackReason::unsupported_handler !=
              vj::runtime::VjHttpRouteFallbackReason::deoptimization,
          "fallback reasons remain distinct");
    CHECK(!std::is_copy_constructible_v<vj::runtime::VjHttpRequestFrame>,
          "request frame cannot be copied out of its owner");
    CHECK(!std::is_copy_constructible_v<vj::runtime::VjHttpResponseSink>,
          "response sink cannot be copied out of its owner");

    FrameReleaseProbe probe{};
    {
        vj::runtime::VjHttpRequestFrame frame{};
        frame.server_id = 3;
        frame.connection_id = 42;
        frame.method = {"GET", 3};
        vj::runtime::VjHttpBorrowedHeader header{{"Host", 4}, {"example", 7}};
        frame.headers = &header;
        frame.header_count = 1;
        frame.owner = &probe;
        frame.release_fn = release_frame_probe;

        vj::runtime::VjHttpRequestFrame moved{std::move(frame)};
        CHECK_EQ(moved.connection_id, static_cast<std::uint64_t>(42),
                 "request frame move preserves connection id");
        CHECK_EQ(moved.header_count, static_cast<std::size_t>(1),
                 "request frame move preserves borrowed headers");
        CHECK(moved.headers == &header, "request frame move preserves header view");
        CHECK(frame.release_fn == nullptr, "moved-from frame has no release callback");
        CHECK(frame.headers == nullptr && frame.header_count == 0,
              "moved-from frame clears borrowed headers");
    }
    CHECK_EQ(probe.releases, 1, "request frame release callback runs exactly once");
}

struct ResponseProbe {
    int commits = 0;
    int cancels = 0;
};

static bool commit_response_probe(void* owner,
                                  const vj::runtime::VjHttpResponseCommit* response) noexcept {
    auto* probe = static_cast<ResponseProbe*>(owner);
    ++probe->commits;
    return response != nullptr && response->status == 204;
}

static bool reject_response_probe(void* owner,
                                  const vj::runtime::VjHttpResponseCommit* /*response*/) noexcept {
    auto* probe = static_cast<ResponseProbe*>(owner);
    if (probe) {
        ++probe->commits;
    }
    return false;
}

static bool commit_owned_response_probe(
    void* owner, std::int32_t status, vj::runtime::VjHttpBorrowedSlice content_type,
    vj::runtime::VjHttpBorrowedSlice headers,
    std::string&& body, bool apply_api_transport_headers) noexcept {
    auto* probe = static_cast<ResponseProbe*>(owner);
    if (!probe || status != 201 || content_type.size != 0 || headers.size != 0 ||
        !body.empty() || apply_api_transport_headers) {
        return false;
    }
    ++probe->commits;
    return true;
}

static void cancel_response_probe(void* owner) noexcept {
    auto* probe = static_cast<ResponseProbe*>(owner);
    ++probe->cancels;
}

static void test_http_response_sink_is_exactly_once() {
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseState::ready), 0,
             "response ready state ABI value");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseState::committing), 1,
             "response committing state ABI value");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseState::committed), 2,
             "response committed state ABI value");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseState::cancelled), 3,
             "response cancelled state ABI value");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseState::failed), 4,
             "response failed state ABI value");
    CHECK_EQ(static_cast<int>(vj::runtime::VjHttpResponseState::invalid), 5,
             "response invalid state ABI value");

    ResponseProbe probe{};
    vj::runtime::VjHttpResponseSink sink{&probe, commit_response_probe,
                                         cancel_response_probe};
    vj::runtime::VjHttpResponseCommit response{};
    response.status = 204;
    CHECK(sink.commit(response), "response sink accepts first commit");
    CHECK(!sink.commit(response), "response sink rejects second commit");
    CHECK(!sink.cancel(), "response sink rejects cancel after commit");
    CHECK_EQ(probe.commits, 1, "response commit callback runs once");
    CHECK_EQ(probe.cancels, 0, "response cancel callback not called after commit");
    CHECK(sink.state() == vj::runtime::VjHttpResponseState::committed,
          "response sink reaches committed state");
}

static void test_http_response_sink_cancel_is_terminal() {
    ResponseProbe probe{};
    vj::runtime::VjHttpResponseSink sink{&probe, commit_response_probe,
                                         cancel_response_probe};
    vj::runtime::VjHttpResponseCommit response{};
    CHECK(sink.cancel(), "response sink accepts first cancel");
    CHECK(!sink.commit(response), "response sink rejects commit after cancel");
    CHECK(!sink.cancel(), "response sink rejects second cancel");
    CHECK_EQ(probe.commits, 0, "cancelled response never commits");
    CHECK_EQ(probe.cancels, 1, "response cancel callback runs once");
    CHECK(sink.state() == vj::runtime::VjHttpResponseState::cancelled,
          "response sink reaches cancelled state");

    ResponseProbe failed_probe{};
    vj::runtime::VjHttpResponseSink failed_sink{&failed_probe, reject_response_probe,
                                                cancel_response_probe};
    CHECK(!failed_sink.commit(response), "response sink reports transport commit failure");
    CHECK(!failed_sink.commit(response),
          "response sink rejects a second commit after transport failure");
    CHECK(!failed_sink.cancel(), "response sink rejects cancel after transport failure");
    CHECK_EQ(failed_probe.commits, 1,
             "response sink invokes failed transport commit exactly once");
    CHECK_EQ(failed_probe.cancels, 0,
             "response sink does not misreport transport failure as cancellation");
    CHECK(failed_sink.state() == vj::runtime::VjHttpResponseState::failed,
          "response sink exposes failed terminal state");
}

static void test_http_response_sink_owned_commit_is_exactly_once() {
    ResponseProbe probe{};
    vj::runtime::VjHttpResponseSink sink{
        &probe, commit_response_probe, cancel_response_probe, commit_owned_response_probe};
    CHECK(sink.set_status(201), "owned response sink accepts response metadata");
    CHECK(sink.commit_owned(std::string{}),
          "owned response sink invokes the owner callback with body ownership");
    CHECK(!sink.commit_owned(std::string{}),
          "owned response sink rejects a second owned commit");
    CHECK_EQ(probe.commits, 1, "owned response callback runs exactly once");
    CHECK(sink.state() == vj::runtime::VjHttpResponseState::committed,
          "owned response sink reaches committed state");
}

static void test_http_response_sink_reset_for_reuse_clears_request_state() {
    ResponseProbe first_probe{};
    ResponseProbe second_probe{};
    vj::runtime::VjHttpResponseSink sink{
        &first_probe, commit_response_probe, cancel_response_probe,
        commit_owned_response_probe};
    vj::runtime::VjHttpRequestFrame frame{};

    CHECK(sink.set_status(201), "response sink accepts reusable status");
    CHECK(sink.set_header("X-Test", 6, "stale", 5),
          "response sink accepts reusable header");
    CHECK(sink.set_api_transport_headers(),
          "response sink accepts reusable transport-header flag");
    sink.set_transport_identity(7, 42);
    sink.set_request_frame(&frame);
    sink.set_suppress_response_body(true);
    sink.retain_async();
    CHECK(sink.release_async(), "response sink releases async reference before reuse");
    CHECK(sink.cancel(), "response sink reaches a terminal state before reuse");

    sink.reset_for_reuse(&second_probe);

    CHECK(sink.owner() == &second_probe, "response sink binds the new owner");
    CHECK(sink.state() == vj::runtime::VjHttpResponseState::ready,
          "response sink resets to ready");
    CHECK_EQ(sink.async_references(), static_cast<std::size_t>(0),
             "response sink clears async references");
    CHECK_EQ(sink.server_id(), static_cast<std::int32_t>(-1),
             "response sink clears server identity");
    CHECK_EQ(sink.connection_id(), static_cast<std::uint64_t>(0),
             "response sink clears connection identity");
    CHECK_EQ(sink.status(), static_cast<std::int32_t>(200),
             "response sink restores default status");
    CHECK(sink.request_frame() == nullptr, "response sink clears request frame");
    CHECK_EQ(sink.headers().size, static_cast<std::size_t>(0),
             "response sink clears headers");
    CHECK(!sink.apply_api_transport_headers(),
          "response sink clears transport-header flag");
    CHECK(!sink.suppress_response_body(), "response sink clears body suppression");

    vj::runtime::VjHttpResponseCommit response{};
    response.status = 204;
    CHECK(sink.commit(response), "reused response sink accepts a new commit");
    CHECK_EQ(second_probe.commits, 1, "reused response sink calls the new owner");
    CHECK_EQ(first_probe.commits, 0, "reused response sink does not call the old owner");
}

// ============================================================================
// gc_view.hpp tests
// ============================================================================

static void test_gc_type_enum_values() {
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::String), GC_TYPE_STRING, "GcType::String");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Array), GC_TYPE_ARRAY, "GcType::Array");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Object), GC_TYPE_OBJECT, "GcType::Object");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Function), GC_TYPE_FUNCTION, "GcType::Function");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Upvalue), GC_TYPE_UPVALUE, "GcType::Upvalue");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Class), GC_TYPE_CLASS, "GcType::Class");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Instance), GC_TYPE_INSTANCE, "GcType::Instance");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Map), GC_TYPE_MAP, "GcType::Map");
    CHECK_EQ(static_cast<int>(vj::GcTypeEnum::Native), GC_TYPE_NATIVE, "GcType::Native");
}

static void test_gc_type_names() {
    CHECK_SV(std::string_view{vj::gc_type_name(vj::GcTypeEnum::String)}, "string", "name: string");
    CHECK_SV(std::string_view{vj::gc_type_name(vj::GcTypeEnum::Array)}, "array", "name: array");
    CHECK_SV(std::string_view{vj::gc_type_name(vj::GcTypeEnum::Function)}, "function",
             "name: function");
    CHECK_SV(std::string_view{vj::gc_type_name(vj::GcTypeEnum::Native)}, "native", "name: native");
}

static void test_gc_phase_enum_values() {
    CHECK_EQ(static_cast<int>(vj::GcPhaseEnum::Idle), GC_PHASE_IDLE, "GcPhase::Idle");
    CHECK_EQ(static_cast<int>(vj::GcPhaseEnum::MarkRoots), GC_PHASE_MARK_ROOTS,
             "GcPhase::MarkRoots");
    CHECK_EQ(static_cast<int>(vj::GcPhaseEnum::Mark), GC_PHASE_MARK, "GcPhase::Mark");
    CHECK_EQ(static_cast<int>(vj::GcPhaseEnum::Sweep), GC_PHASE_SWEEP, "GcPhase::Sweep");
    CHECK_EQ(static_cast<int>(vj::GcPhaseEnum::Finalize), GC_PHASE_FINALIZE, "GcPhase::Finalize");
}

static void test_gc_guard_create_destroy() {
    vj::GcGuard const gc{gc_create_default()};
    CHECK(bool(gc), "gc_guard: created");
    CHECK(gc.raw() != nullptr, "gc_guard: raw() not null");
    // destructor calls gc_destroy
}

static void test_gc_guard_null() {
    vj::GcGuard const gc{nullptr};
    CHECK(!bool(gc), "null gc_guard: operator bool() == false");
}

static void test_gc_guard_move() {
    vj::GcGuard a{gc_create_default()};
    CHECK(bool(a), "before move: a valid");
    vj::GcGuard const b{std::move(a)};
    CHECK(bool(b), "after move: b valid");
}

static void test_gc_guard_release() {
    vj::GcGuard gc{gc_create_default()};
    GC* raw = gc.release();
    CHECK(!bool(gc), "after release: guard empty");
    CHECK(raw != nullptr, "after release: raw pointer valid");
    gc_destroy(raw);  // manual cleanup
}

static void test_gc_guard_phase() {
    vj::GcGuard const gc{gc_create_default()};
    CHECK(bool(gc), "gc phase: guard valid");
    // Fresh GC should be idle
    CHECK_EQ(gc.phase(), vj::GcPhaseEnum::Idle, "gc phase: initial == Idle");
    CHECK(!gc.is_collecting(), "gc: not collecting initially");
}

static void test_gc_guard_collect() {
    vj::GcGuard gc{gc_create_default()};
    CHECK(bool(gc), "gc collect: guard valid");
    gc.collect();  // no-crash: basic smoke test
    CHECK(true, "gc_collect: no crash");
    gc.maybe_collect();
    CHECK(true, "gc_maybe_collect: no crash");
}

static void test_gc_stats_view() {
    vj::GcGuard const gc{gc_create_default()};
    CHECK(bool(gc), "gc stats: guard valid");
    vj::GcStatsView const stats = gc.stats();
    // After creation and no allocations, gc_count should be 0
    CHECK_EQ(stats.gc_count(), (std::size_t)0, "stats: gc_count == 0 initially");
    // live_objects >= 0 (trivially true for size_t, but verifies compilation)
    CHECK(stats.live_objects() < SIZE_MAX, "stats: live_objects < SIZE_MAX");
}

static void test_gc_object_view_null() {
    vj::GcObjectView const obj{nullptr};
    CHECK(!bool(obj), "null GcObjectView: operator bool() == false");
    CHECK_EQ(obj.size(), (std::uint32_t)0, "null GcObjectView: size == 0");
}

static void test_gc_cpp20_alloc_and_collect() {
    vj::GcGuard gc{gc_create_default()};
    CHECK(bool(gc), "gc cpp20 alloc: guard valid");

    void const* payload = gc_alloc(gc.raw(), GC_TYPE_STRING, 32);
    CHECK(payload != nullptr, "gc cpp20 alloc: gc_alloc returns memory");

    GCStats const stats = gc_get_stats(gc.raw());
    CHECK_EQ(stats.live_objects, (std::size_t)1, "gc cpp20 alloc: one live object");

    gc.collect();
    CHECK(true, "gc cpp20 collect: no crash after alloc");
}

// ============================================================================
// ffi.cpp / memory.c integration (Day 57)
// ============================================================================

static void test_memory_cpp20_stats() {
    VjMemoryStats stats{};
    vj_memory_get_stats(&stats);
    CHECK(stats.allocation_count < SIZE_MAX, "memory stats: readable");
}

static void test_ffi_cpp20_type_lookup() {
    const FFIType* t_int = ffi_type_get(FFI_TYPE_INT);
    CHECK(t_int != nullptr, "ffi cpp20: int type");
    CHECK_EQ(ffi_type_size(t_int), (size_t)4, "ffi cpp20: int size");

    FFISignature* sig = ffi_signature_parse("int(int, int)");
    CHECK(sig != nullptr, "ffi cpp20: signature parse");
    if (sig) {
        CHECK_EQ(sig->param_count, (size_t)2, "ffi cpp20: two params");
        ffi_signature_free(sig);
    }
}

static void test_ffi_cpp20_marshal_roundtrip() {
    FFIValue out{};
    CHECK_EQ(ffi_marshal_to_c(vj_value_int(42), FFI_INT, &out), FFI_OK, "ffi marshal to c");
    CHECK_EQ(out.i, 42, "ffi marshal int value");

    VjValue vj_out = vj_value_null();
    CHECK_EQ(ffi_marshal_to_vj(out, FFI_INT, &vj_out), FFI_OK, "ffi marshal to vj");
    CHECK(vj_is_int(vj_out), "ffi marshal result is int");
    CHECK_EQ(vj_as_int(vj_out), (int64_t)42, "ffi marshal roundtrip");
}

static void test_ffi_cpp20_context_type_registry() {
    vj::FfiContextGuard context_guard(ffi_context_create(nullptr));
    vj::FfiContextGuard moved_context(std::move(context_guard));
    CHECK(!context_guard && moved_context, "ffi cpp20: context ownership moves once");
    FFIContext* ctx = moved_context.raw();
    CHECK(ctx != nullptr, "ffi cpp20: context create");
    if (!ctx) {
        return;
    }

    FFIType* custom = ffi_type_pointer(FFI_INT);
    CHECK(custom != nullptr, "ffi cpp20: custom pointer type");
    if (custom) {
        CHECK_EQ(ffi_context_register_type(ctx, "IntPtr", custom), FFI_OK, "ffi register type");
        CHECK(ffi_context_get_type(ctx, "IntPtr") == custom, "ffi lookup by c string");
        CHECK(ffi_context_get_type(ctx, "Missing") == nullptr, "ffi missing type");
    }

    // The move-only guard owns the context and releases its registered
    // libraries, types, and functions at scope exit.
}

static void test_crypto_cpp20_md5() {
    static const uint8_t k_expected[] = {
        0x5d, 0x41, 0x40, 0x2a, 0xbc, 0x4b, 0x2a, 0x76,
        0xb9, 0x71, 0x9d, 0x91, 0x10, 0x17, 0xc5, 0x92,
    };
    uint8_t digest[16] = {};
    vj_md5(reinterpret_cast<const uint8_t*>("hello"), 5, digest);
    CHECK(std::memcmp(digest, k_expected, sizeof(digest)) == 0, "crypto cpp20: md5 hello");
}

static void test_crypto_cpp20_constant_time_compare() {
    const uint8_t a[] = {1, 2, 3};
    const uint8_t b[] = {1, 2, 3};
    const uint8_t c[] = {1, 2, 4};
    CHECK(vj_crypto_compare(a, b, 3), "crypto cpp20: compare equal");
    CHECK(!vj_crypto_compare(a, c, 3), "crypto cpp20: compare unequal");
}

static void test_string_cpp20_starts_with_ends_with() {
    VjString* s = vj_string_new("hello world", 11);
    VjString* prefix = vj_string_new("hello", 5);
    VjString* suffix = vj_string_new("world", 5);
    VjString* bad = vj_string_new("xyz", 3);
    CHECK(s != nullptr && prefix != nullptr && suffix != nullptr && bad != nullptr,
          "string cpp20: alloc strings");
    if (!s || !prefix || !suffix || !bad) {
        return;
    }

    VjValue args_start[2] = {vj_value_string(s), vj_value_string(prefix)};
    VjValue args_end[2] = {vj_value_string(s), vj_value_string(suffix)};
    VjValue args_bad[2] = {vj_value_string(s), vj_value_string(bad)};

    CHECK(vj_as_bool(vj_string_startsWith(nullptr, args_start, 2)),
          "string cpp20: startsWith true");
    CHECK(!vj_as_bool(vj_string_startsWith(nullptr, args_bad, 2)),
          "string cpp20: startsWith false");
    CHECK(vj_as_bool(vj_string_endsWith(nullptr, args_end, 2)), "string cpp20: endsWith true");
    CHECK(!vj_as_bool(vj_string_endsWith(nullptr, args_bad, 2)), "string cpp20: endsWith false");
}

static void test_aead_aes256gcm_roundtrip() {
    if (!crypto_aead_aes256gcm_is_available()) {
        CHECK(true, "aead cpp20: skipped (no AES-NI backend)");
        return;
    }

    uint8_t key[VJ_AES256GCM_KEY_SIZE] = {};
    uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
                                              0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c};
    static const char k_plain[] = "cpp20 aead smoke";
    const size_t plain_len = sizeof(k_plain) - 1;

    uint8_t ciphertext[64] = {};
    size_t ciphertext_len = 0;
    CHECK(
        vj_aead_aes256gcm_encrypt(key, nonce, nullptr, 0, reinterpret_cast<const uint8_t*>(k_plain),
                                  plain_len, ciphertext, sizeof(ciphertext), &ciphertext_len),
        "aead cpp20 encrypt");
    CHECK_EQ(ciphertext_len, plain_len + VJ_AES256GCM_TAG_SIZE, "aead cpp20 ciphertext len");

    uint8_t plaintext[64] = {};
    size_t plaintext_len = 0;
    CHECK(vj_aead_aes256gcm_decrypt(key, nonce, nullptr, 0, ciphertext, ciphertext_len, plaintext,
                                    sizeof(plaintext), &plaintext_len),
          "aead cpp20 decrypt");
    CHECK_EQ(plaintext_len, plain_len, "aead cpp20 plaintext len");
    CHECK(std::memcmp(plaintext, k_plain, plain_len) == 0, "aead cpp20 roundtrip");
}

#ifdef VJ_USE_LIBSODIUM
static void test_aead_xchacha20poly1305_roundtrip() {
    uint8_t key[VJ_XCHACHA20POLY1305_KEYBYTES] = {0x11};
    uint8_t nonce[VJ_XCHACHA20POLY1305_NONCEBYTES] = {0x22};
    static const char k_plain[] = "cpp20 xchacha smoke";
    const size_t plain_len = sizeof(k_plain) - 1;

    uint8_t ciphertext[64] = {};
    size_t ciphertext_len = 0;
    CHECK(vj_aead_xchacha20poly1305_encrypt(key, nonce, nullptr, 0,
                                            reinterpret_cast<const uint8_t*>(k_plain), plain_len,
                                            ciphertext, sizeof(ciphertext), &ciphertext_len),
          "xchacha cpp20 encrypt");
    CHECK_EQ(ciphertext_len, plain_len + VJ_XCHACHA20POLY1305_TAG_SIZE,
             "xchacha cpp20 ciphertext len");

    uint8_t plaintext[64] = {};
    size_t plaintext_len = 0;
    CHECK(vj_aead_xchacha20poly1305_decrypt(key, nonce, nullptr, 0, ciphertext, ciphertext_len,
                                            plaintext, sizeof(plaintext), &plaintext_len),
          "xchacha cpp20 decrypt");
    CHECK(std::memcmp(plaintext, k_plain, plain_len) == 0, "xchacha cpp20 roundtrip");
}

static void test_ed25519_cpp20_sign_verify() {
    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES] = {};
    uint8_t sk[VJ_ED25519_SECRETKEYBYTES] = {};
    static const char k_msg[] = "cpp20 ed25519 smoke";
    const size_t msg_len = sizeof(k_msg) - 1;

    CHECK(vj_ed25519_keypair(pk, sk), "ed25519 cpp20 keypair");
    uint8_t sig[VJ_ED25519_SIGNATUREBYTES] = {};
    CHECK(vj_ed25519_sign(sig, reinterpret_cast<const uint8_t*>(k_msg), msg_len, sk),
          "ed25519 cpp20 sign");
    CHECK(vj_ed25519_verify(sig, reinterpret_cast<const uint8_t*>(k_msg), msg_len, pk),
          "ed25519 cpp20 verify");
}
#endif

// ============================================================================
// vm_view.hpp tests
// ============================================================================

static void test_vm_stats_view() {
    // Construct a VmStatsView directly from a default-init stats (no vm.c needed)
    VjVMStats raw{};
    raw.instructions_executed = 42;
    raw.bytes_allocated = 1024;
    raw.gc_collections = 3;
    raw.max_stack_depth = 10;
    raw.max_call_depth = 5;
    raw.modules_loaded = 1;
    raw.globals_defined = 7;
    raw.natives_registered = 12;

    vj::VmStatsView const stats{raw};
    CHECK_EQ(stats.instructions_executed(), (std::size_t)42, "VmStats: instructions");
    CHECK_EQ(stats.bytes_allocated(), (std::size_t)1024, "VmStats: bytes");
    CHECK_EQ(stats.gc_collections(), (std::size_t)3, "VmStats: gc_collections");
    CHECK_EQ(stats.max_stack_depth(), (std::size_t)10, "VmStats: max_stack_depth");
    CHECK_EQ(stats.max_call_depth(), (std::size_t)5, "VmStats: max_call_depth");
    CHECK_EQ(stats.modules_loaded(), (std::size_t)1, "VmStats: modules_loaded");
    CHECK_EQ(stats.globals_defined(), (std::size_t)7, "VmStats: globals_defined");
    CHECK_EQ(stats.natives_registered(), (std::size_t)12, "VmStats: natives_registered");
}

static void test_vm_guard_null() {
    vj::VmGuard const vm{nullptr};
    CHECK(!bool(vm), "null vm_guard: operator bool() == false");
}

static void test_vm_guard_null_move() {
    vj::VmGuard a{nullptr};
    vj::VmGuard const b{std::move(a)};
    CHECK(!bool(b), "null vm move: b also null");
}

static void test_vm_guard_null_release() {
    vj::VmGuard vm{nullptr};
    VjVM const* raw = vm.release();
    CHECK(!bool(vm), "vm release null: guard empty");
    CHECK(raw == nullptr, "vm release null: raw == nullptr");
}

static void test_vm_guard_null_ops() {
    // Operations on null guard should not crash
    vj::VmGuard vm{nullptr};
    auto got = vm.get_global("any");
    CHECK(!got.has_value(), "null vm: get_global returns nullopt");
    std::string_view const msg = vm.error_message();
    CHECK(msg.empty(), "null vm: error_message empty");
}

static void test_vm_context_owner_is_thread_local() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm context owner: vm created");
    if (!vm) return;

    CHECK(vj::vm::vj_vm_native_is_owner_thread_impl(vm),
          "vm context owner: creating thread owns the VM");
    CHECK(vj_vm_task_is_owner_thread(vm),
          "vm context owner: task runtime uses the VM owner");
    bool worker_is_owner = true;
    bool worker_is_task_owner = true;
    bool worker_scope_admitted_after_tls_entry = true;
    VjResult run_result = VJ_RESULT_OK;
    VjResult step_result = VJ_RESULT_OK;
    VjResult call_result = VJ_RESULT_OK;
    VjResult call_value_result = VJ_RESULT_OK;
    std::thread worker([&]() {
        worker_is_owner = vj::vm::vj_vm_native_is_owner_thread_impl(vm);
        worker_is_task_owner = vj_vm_task_is_owner_thread(vm);
        VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
        {
            vj::vm::VmExecutionScope scope(vm);
            worker_scope_admitted_after_tls_entry = static_cast<bool>(scope);
        }
        vj::vm::vj_vm_native_leave_impl(previous_vm);
        run_result = vj_vm_run(vm);
        step_result = vj_vm_step(vm);
        call_result = vj_vm_call(vm, "missing", nullptr, 0, nullptr);
        call_value_result = vj_vm_call_value(vm, vj_value_null(), nullptr, 0, nullptr);
    });
    worker.join();
    CHECK(!worker_is_owner,
          "vm context owner: another thread must not become the VM owner");
    CHECK(!worker_is_task_owner,
          "vm context owner: task runtime rejects another thread");
    CHECK(!worker_scope_admitted_after_tls_entry,
          "vm context owner: prior TLS installation cannot bypass scope owner check");
    CHECK(run_result == VJ_RESULT_WRONG_THREAD,
          "vm context owner: run rejects another thread before reading VM state");
    CHECK(step_result == VJ_RESULT_WRONG_THREAD,
          "vm context owner: step rejects another thread before reading VM state");
    CHECK(call_result == VJ_RESULT_WRONG_THREAD,
          "vm context owner: named call rejects another thread");
    CHECK(call_value_result == VJ_RESULT_WRONG_THREAD,
          "vm context owner: value call rejects another thread");
    vj_vm_destroy(vm);
}

static void test_collection_hash_storage_manual_api() {
    VjMap* const map = vj_map_new();
    VjSet* const set = vj_set_new();
    CHECK(map != nullptr && set != nullptr,
          "collections hash storage: constructors succeed");
    if (!map || !set) {
        if (map) vj_map_free(map);
        if (set) vj_set_free(set);
        return;
    }

    for (int64_t key = 0; key < 128; ++key) {
        CHECK(vj_map_set(map, vj_int_value(key), vj_int_value(key * 10)),
              "collections hash storage: map inserts new key");
        CHECK(vj_set_add(set, vj_int_value(key)),
              "collections hash storage: set inserts new key");
    }
    CHECK(vj_map_count(map) == 128 && vj_set_count(set) == 128,
          "collections hash storage: growth preserves counts");

    bool found = false;
    CHECK(vj_as_int(vj_map_get(map, vj_int_value(73), &found)) == 730 && found,
          "collections hash storage: lookup survives growth");
    CHECK(!vj_map_set(map, vj_int_value(73), vj_int_value(731)),
          "collections hash storage: update reports existing key");
    CHECK(vj_as_int(vj_map_get(map, vj_int_value(73), &found)) == 731 && found,
          "collections hash storage: update replaces value");

    CHECK(vj_map_delete(map, vj_int_value(73)) &&
              vj_set_remove(set, vj_int_value(73)),
          "collections hash storage: removal creates tombstones");
    CHECK(!vj_map_has(map, vj_int_value(73)) &&
              !vj_set_contains(set, vj_int_value(73)),
          "collections hash storage: removed keys are absent");
    CHECK(vj_map_set(map, vj_int_value(73), vj_int_value(732)) &&
              vj_set_add(set, vj_int_value(73)),
          "collections hash storage: insertion reuses deleted keys");
    CHECK(vj_as_int(vj_map_get(map, vj_int_value(73), &found)) == 732 && found,
          "collections hash storage: reinsertion stores new mapped value");

    VjList* const keys = vj_map_keys(map);
    VjList* const values = vj_set_to_list(set);
    CHECK(keys != nullptr && values != nullptr,
          "collections hash storage: ordered snapshots succeed");
    if (keys && values) {
        CHECK(vj_as_int(vj_list_get(keys, 73)) == 74 &&
                  vj_as_int(vj_list_get(keys, 127)) == 73,
              "collections hash storage: reinsertion moves key to end");
        CHECK(vj_as_int(vj_list_get(values, 127)) == 73,
              "collections hash storage: set order follows reinsertion");
    }
    if (keys) vj_list_free(keys);
    if (values) vj_list_free(values);
    vj_map_clear(map);
    vj_set_clear(set);
    CHECK(vj_map_count(map) == 0 && vj_set_count(set) == 0,
          "collections hash storage: clear resets both tables");
    vj_map_free(map);
    vj_set_free(set);
}

struct CollectionTestAllocator {
    bool fail_calloc = false;
    bool fail_realloc = false;
};

static void* collection_test_calloc(void* context, size_t count, size_t size) {
    auto* allocator = static_cast<CollectionTestAllocator*>(context);
    return allocator->fail_calloc ? nullptr : std::calloc(count, size);
}

static void* collection_test_realloc(void* context, void* pointer, size_t size) {
    auto* allocator = static_cast<CollectionTestAllocator*>(context);
    return allocator->fail_realloc ? nullptr : std::realloc(pointer, size);
}

static void collection_test_free(void*, void* pointer) {
    std::free(pointer);
}

static void test_collection_hash_storage_failure_boundaries() {
    using namespace vj::collections::detail;
    CollectionTestAllocator state{};
    HashAllocator const allocator{
        &state, collection_test_calloc, collection_test_realloc,
        collection_test_free};

    VjMapEntry* entries = static_cast<VjMapEntry*>(
        std::calloc(16, sizeof(VjMapEntry)));
    VjValue* order = static_cast<VjValue*>(std::calloc(1, sizeof(VjValue)));
    CHECK(entries != nullptr && order != nullptr,
          "collections hash storage: failure fixture allocation");
    if (!entries || !order) {
        std::free(entries);
        std::free(order);
        return;
    }
    entries[0] = VjMapEntry{
        vj_int_value(1), vj_int_value(10), vj_value_hash(vj_int_value(1)),
        true, false};
    order[0] = vj_int_value(1);
    size_t count = 1;
    size_t capacity = 16;
    size_t tombstones = 0;
    size_t insertion_count = 1;
    size_t insertion_capacity = 1;
    HashStorageView<VjMapEntry> storage{
        &entries, &count, &capacity, &tombstones, &order, &insertion_count,
        &insertion_capacity};

    state.fail_realloc = true;
    HashMutationResult const order_failure =
        insert_or_assign<VjMapEntry, MapEntryPolicy>(
            storage, allocator, 1, vj_int_value(2), vj_int_value(20),
            vj_value_hash(vj_int_value(2)));
    CHECK(order_failure == HashMutationResult::AllocationFailure && count == 1 &&
              insertion_count == 1 && entries[0].value.bits ==
                  vj_int_value(10).bits,
          "collections hash storage: order allocation failure is atomic");

    state.fail_realloc = false;
    count = 12;
    insertion_count = 12;
    insertion_capacity = 16;
    auto* grown_order = static_cast<VjValue*>(
        std::realloc(order, sizeof(VjValue) * insertion_capacity));
    CHECK(grown_order != nullptr,
          "collections hash storage: growth fixture allocation");
    if (grown_order) {
        order = grown_order;
        for (size_t i = 1; i < insertion_count; ++i) {
            order[i] = vj_int_value(static_cast<int64_t>(i + 1));
        }
        state.fail_calloc = true;
        HashMutationResult const table_failure =
            insert_or_assign<VjMapEntry, MapEntryPolicy>(
                storage, allocator, 16, vj_int_value(100), vj_int_value(1000),
                vj_value_hash(vj_int_value(100)));
        CHECK(table_failure == HashMutationResult::AllocationFailure &&
                  capacity == 16 && count == 12,
              "collections hash storage: table growth failure preserves storage");
    }

    size_t overflow_capacity = 1;
    size_t const growth_limit =
        std::numeric_limits<size_t>::max() / sizeof(VjMapEntry) / 2;
    while (overflow_capacity <= growth_limit) overflow_capacity *= 2;
    size_t overflow_count = overflow_capacity;
    size_t overflow_tombstones = 0;
    size_t overflow_order_count = 0;
    size_t overflow_order_capacity = 0;
    VjMapEntry overflow_entry{};
    VjMapEntry* overflow_entries = &overflow_entry;
    VjValue* overflow_order = nullptr;
    HashStorageView<VjMapEntry> overflow_storage{
        &overflow_entries, &overflow_count, &overflow_capacity,
        &overflow_tombstones, &overflow_order, &overflow_order_count,
        &overflow_order_capacity};
    state.fail_calloc = false;
    HashMutationResult const overflow =
        insert_or_assign<VjMapEntry, MapEntryPolicy>(
            overflow_storage, allocator, 16, vj_int_value(1), vj_int_value(1),
            vj_value_hash(vj_int_value(1)));
    CHECK(overflow == HashMutationResult::CapacityOverflow &&
              overflow_entries == &overflow_entry &&
              overflow_count == overflow_capacity,
          "collections hash storage: capacity overflow is rejected before allocation");

    std::free(entries);
    std::free(order);
}

static void test_event_loop_roots_are_scoped_to_collecting_vm() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm_a = vj::vm::createWithConfigCpp20(&cfg);
    VjVM* const vm_b = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm_a != nullptr && vm_b != nullptr,
          "event-loop roots: both VMs must be created");
    if (!vm_a || !vm_b) {
        if (vm_a) vj_vm_destroy(vm_a);
        if (vm_b) vj_vm_destroy(vm_b);
        return;
    }

    VjValue enqueue = vj_value_null();
    VjFunction* callback = nullptr;
    VjValue enqueue_result = vj_value_null();
    VjResult call_result = VJ_RESULT_RUNTIME_ERROR;
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm_a);
    const bool found_enqueue = vj_vm_get_global(vm_a, "_next_tick", &enqueue);
    callback = vj_function_new();
    if (found_enqueue && callback) {
        VjValue args[] = {vj_value_function(callback)};
        call_result = vj_vm_call_value(vm_a, enqueue, args, 1, &enqueue_result);
    }
    vj::vm::vj_vm_native_leave_impl(previous_vm);

    CHECK(found_enqueue && callback != nullptr,
          "event-loop roots: VM A must expose nextTick and allocate its callback");
    CHECK(call_result == VJ_RESULT_OK && vj_is_bool(enqueue_result) &&
              vj_as_bool(enqueue_result),
          "event-loop roots: VM A callback must enter its owner queue");
    if (!found_enqueue || !callback || call_result != VJ_RESULT_OK ||
        !vj_is_bool(enqueue_result) || !vj_as_bool(enqueue_result)) {
        vj_vm_destroy(vm_a);
        vj_vm_destroy(vm_b);
        return;
    }

    callback->obj.is_marked = false;
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm_b);
    vj_vm_collect_garbage(vm_b);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(!callback->obj.is_marked,
          "event-loop roots: collecting VM B must not mark VM A callback");

    vj_vm_destroy(vm_a);
    vj_vm_destroy(vm_b);
}

static void test_vm_destroy_preserves_other_vm_libuv_work() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm_a = vj::vm::createWithConfigCpp20(&cfg);
    VjVM* const vm_b = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm_a != nullptr && vm_b != nullptr,
          "libuv VM ownership: both VMs must be created");
    if (!vm_a || !vm_b) {
        if (vm_a) vj_vm_destroy(vm_a);
        if (vm_b) vj_vm_destroy(vm_b);
        return;
    }

    CHECK(vj_task_uv_available(), "libuv VM ownership: libuv bridge must be linked");
    if (!vj_task_uv_available()) {
        vj_vm_destroy(vm_a);
        vj_vm_destroy(vm_b);
        return;
    }

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm_a);
    VjPromise* const promise_a = vj_promise_create();
    const bool armed_a = promise_a &&
        vj_task_uv_start_timer(1000, promise_a, vj_value_int(1).bits);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(armed_a, "libuv VM ownership: VM A timer must arm");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm_b);
    VjPromise* const promise_b = vj_promise_create();
    VjFuture* const future_b = promise_b ? vj_promise_get_future(promise_b) : nullptr;
    if (future_b) vj_future_retain(future_b);
    const bool armed_b = promise_b &&
        vj_task_uv_start_timer(1, promise_b, vj_value_int(2).bits);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(armed_b && future_b != nullptr,
          "libuv VM ownership: VM B timer and retained future must arm");

    vj_vm_destroy(vm_a);
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm_b);
    for (int attempt = 0; armed_b && future_b && attempt < 16 &&
         vj_future_state(future_b) == VJ_FUTURE_PENDING; ++attempt) {
        (void)vj_task_uv_run_once();
    }
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(!armed_b || (future_b && vj_future_state(future_b) == VJ_FUTURE_RESOLVED),
          "libuv VM ownership: destroying VM A must not cancel VM B timer");
    if (future_b) vj_future_release(future_b);
    vj_vm_destroy(vm_b);
}

static void record_libuv_callback_thread(void* user_data) {
    auto* callback_thread = static_cast<std::thread::id*>(user_data);
    *callback_thread = std::this_thread::get_id();
}

static void test_vm_libuv_realm_rejects_non_owner_loop_access() {
    if (!vj_task_uv_available()) return;

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv realm owner: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    std::thread::id callback_thread;
    bool const scheduled =
        vj_task_uv_schedule_timeout(0, record_libuv_callback_thread, &callback_thread);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(scheduled, "libuv realm owner: owner thread schedules callback");

    bool worker_scheduled = true;
    bool worker_ran_loop = true;
    bool worker_woke_owner = false;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_scheduled =
            vj_task_uv_schedule_timeout(0, record_libuv_callback_thread, &callback_thread);
        worker_ran_loop = vj_task_uv_run_once();
        worker_woke_owner = vj_task_uv_wakeup();
        vj_task_uv_cleanup_vm(vm);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();

    CHECK(!worker_scheduled,
          "libuv realm owner: non-owner cannot create a handle");
    CHECK(!worker_ran_loop,
          "libuv realm owner: non-owner cannot run callbacks");
    CHECK(worker_woke_owner,
          "libuv realm owner: non-owner may only signal the async wakeup");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    for (int attempt = 0; scheduled && callback_thread == std::thread::id{} && attempt < 8;
         ++attempt) {
        (void)vj_task_uv_run_once();
    }
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(callback_thread == std::this_thread::get_id(),
          "libuv realm owner: callback executes on the creating thread");
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(1),
             "libuv realm owner: non-owner cleanup cannot erase the realm");
    vj_vm_destroy(vm);
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv realm owner: owner VM destruction reclaims the realm");

    std::thread::id bounded_seed_thread;
    CHECK(vj_task_uv_schedule_timeout(
              1000, record_libuv_callback_thread, &bounded_seed_thread),
          "libuv bounded run: host owner creates the realm");
    VjTaskUvLedgerStats bounded_before{};
    VjTaskUvLedgerStats bounded_after{};
    CHECK(vj_task_uv_ledger_stats(&bounded_before),
          "libuv bounded run: reads ledger before wait");
    auto const bounded_start = std::chrono::steady_clock::now();
    CHECK(vj_task_uv_run_once_for(10),
          "libuv bounded run: owner accepts a finite wait");
    auto const bounded_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - bounded_start);
    CHECK(bounded_elapsed.count() < 500,
          "libuv bounded run: finite wait cannot block indefinitely");
    CHECK(vj_task_uv_ledger_stats(&bounded_after),
          "libuv bounded run: reads ledger after wait");
    CHECK_EQ(bounded_after.handles_registered, bounded_before.handles_registered + 1,
             "libuv bounded run: timeout handle is registered once");
    CHECK_EQ(bounded_after.handles_closed, bounded_before.handles_closed + 1,
             "libuv bounded run: timeout handle is closed once");
    CHECK(bounded_seed_thread == std::thread::id{},
          "libuv bounded run: longer timer remains pending");
    CHECK(!vj_task_uv_run_once_for(-1),
          "libuv bounded run: negative timeout is rejected");
    callback_thread = std::thread::id{};
    bool const host_scheduled =
        vj_task_uv_schedule_timeout(0, record_libuv_callback_thread, &callback_thread);
    CHECK(host_scheduled, "libuv realm owner: native host owner schedules callback");
    bool host_worker_ran_loop = true;
    bool host_worker_ran_bounded_loop = true;
    bool host_worker_woke_owner = false;
    std::thread host_worker([&]() {
        host_worker_ran_loop = vj_task_uv_run_once();
        host_worker_ran_bounded_loop = vj_task_uv_run_once_for(1);
        host_worker_woke_owner = vj_task_uv_wakeup();
    });
    host_worker.join();
    CHECK(!host_worker_ran_loop,
          "libuv realm owner: native host worker cannot run callbacks");
    CHECK(!host_worker_ran_bounded_loop,
          "libuv realm owner: native host worker cannot run bounded callbacks");
    CHECK(host_worker_woke_owner,
          "libuv realm owner: native host worker may signal wakeup");
    for (int attempt = 0; host_scheduled && callback_thread == std::thread::id{} && attempt < 8;
         ++attempt) {
        (void)vj_task_uv_run_once();
    }
    CHECK(callback_thread == std::this_thread::get_id(),
          "libuv realm owner: native host callback executes on owner");
    vj_task_uv_cleanup();
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv realm owner: native host cleanup reclaims the realm");
}

static void count_libuv_callback(void* user_data) {
    auto* callback_count = static_cast<std::atomic<int>*>(user_data);
    callback_count->fetch_add(1, std::memory_order_relaxed);
}

static void test_libuv_realm_shutdown_closes_admission() {
    if (!vj_task_uv_available()) return;

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv realm shutdown: VM created");
    if (!vm) return;

    std::atomic<int> callback_count{0};
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    VjPromise* const admitted_promise = vj_promise_create();
    bool const admitted_timer = admitted_promise &&
        vj_task_uv_start_timer(1000, admitted_promise, vj_value_int(1).bits);
    if (!admitted_timer && admitted_promise) vj_promise_destroy(admitted_promise);
    bool const admitted_callback =
        vj_task_uv_schedule_timeout(1000, count_libuv_callback, &callback_count);
    CHECK(admitted_timer && admitted_callback,
          "libuv realm shutdown: open realm admits existing work");

    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv realm shutdown: owner begins VM shutdown");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv realm shutdown: begin is idempotent");
    VjPromise* const rejected_promise = vj_promise_create();
    bool const rejected_timer = rejected_promise &&
        vj_task_uv_start_timer(0, rejected_promise, vj_value_int(2).bits);
    CHECK(!rejected_timer,
          "libuv realm shutdown: closing realm rejects Promise timer admission");
    if (rejected_promise) vj_promise_destroy(rejected_promise);
    CHECK(!vj_task_uv_schedule_timeout(0, count_libuv_callback, &callback_count),
          "libuv realm shutdown: closing realm rejects callback timer admission");
    CHECK(!vj_task_uv_schedule_immediate(count_libuv_callback, &callback_count),
          "libuv realm shutdown: closing realm rejects immediate admission");
    CHECK(!vj_task_uv_run_once(),
          "libuv realm shutdown: public owner pump cannot dispatch while closing");
    CHECK_EQ(vj_task_uv_pump(), static_cast<size_t>(0),
             "libuv realm shutdown: non-blocking pump is closed during shutdown");
    CHECK(!vj_task_uv_wakeup(),
          "libuv realm shutdown: closing realm rejects cross-thread wakeup");
    vj::vm::vj_vm_native_leave_impl(previous_vm);

    vj_vm_destroy(vm);
    CHECK_EQ(callback_count.load(std::memory_order_relaxed), 0,
             "libuv realm shutdown: cancelled callbacks never enter VJ/native code");
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv realm shutdown: VM cleanup reaches Closed and erases realm");

    bool const host_admitted =
        vj_task_uv_schedule_timeout(1000, count_libuv_callback, &callback_count);
    CHECK(host_admitted, "libuv realm shutdown: native host realm admits work while open");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv realm shutdown: native host owner begins shutdown");
    CHECK(!vj_task_uv_schedule_timeout(0, count_libuv_callback, &callback_count),
          "libuv realm shutdown: native host rejects work while closing");
    vj_task_uv_cleanup();
    CHECK_EQ(callback_count.load(std::memory_order_relaxed), 0,
             "libuv realm shutdown: native host cleanup suppresses callback");
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv realm shutdown: native host reaches Closed and erases realm");
}

struct LibuvWorkSaturationBarrier {
    std::mutex mutex;
    std::condition_variable condition;
    bool release = false;
    size_t started = 0;
};

static void hold_libuv_work(void* user_data) {
    auto* barrier = static_cast<LibuvWorkSaturationBarrier*>(user_data);
    std::unique_lock<std::mutex> lock(barrier->mutex);
    ++barrier->started;
    barrier->condition.notify_all();
    barrier->condition.wait(lock, [&]() { return barrier->release; });
}

static bool resolve_libuv_work(void*, int, uint64_t* out_value_bits) {
    if (!out_value_bits) return false;
    *out_value_bits = vj_value_int(7).bits;
    return true;
}

static void destroy_libuv_work(void*) {}

static void wait_for_libuv_work_start(LibuvWorkSaturationBarrier* barrier) {
    std::unique_lock<std::mutex> lock(barrier->mutex);
    barrier->condition.wait(lock, [&]() { return barrier->started > 0; });
}

static void release_libuv_work(LibuvWorkSaturationBarrier* barrier) {
    std::lock_guard<std::mutex> const lock(barrier->mutex);
    barrier->release = true;
    barrier->condition.notify_all();
}

static void test_libuv_work_admission_saturates_and_recovers() {
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv work saturation: baseline stats available");
    CHECK_EQ(before.work_pending, static_cast<size_t>(0),
             "libuv work saturation: no unrelated worker work is pending");
    CHECK(before.work_capacity > 0 &&
              before.work_capacity <= VJ_TASK_UV_WORK_QUEUE_CAPACITY,
          "libuv work saturation: bounded process capacity is exposed");
    if (before.work_pending != 0 || before.work_capacity == 0) return;

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv work saturation: VM created");
    if (!vm) return;

    LibuvWorkSaturationBarrier barrier;
    const size_t expected_admitted = before.work_capacity;
    size_t admitted = 0;
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    for (size_t index = 0; index < expected_admitted; ++index) {
        VjPromise* const promise = vj_promise_create();
        bool const started = promise && vj_task_uv_start_work(
            promise, hold_libuv_work, resolve_libuv_work, destroy_libuv_work,
            &barrier);
        if (started) {
            ++admitted;
        } else if (promise) {
            vj_promise_destroy(promise);
        }
    }
    VjPromise* const saturated_promise = vj_promise_create();
    bool const saturated = saturated_promise && vj_task_uv_start_work(
        saturated_promise, hold_libuv_work, resolve_libuv_work,
        destroy_libuv_work, &barrier);
    CHECK_EQ(admitted, expected_admitted,
             "libuv work saturation: every capacity slot is admitted");
    CHECK(!saturated,
          "libuv work saturation: admission rejects the request above capacity");
    if (saturated_promise && !saturated) vj_promise_destroy(saturated_promise);
    vj::vm::vj_vm_native_leave_impl(previous_vm);

    if (admitted > 0) wait_for_libuv_work_start(&barrier);
    VjTaskUvLedgerStats saturated_stats{};
    CHECK(vj_task_uv_ledger_stats(&saturated_stats),
          "libuv work saturation: saturated stats available");
    CHECK_EQ(saturated_stats.work_pending, expected_admitted,
             "libuv work saturation: pending work reaches the hard capacity");
    CHECK(saturated_stats.work_rejected_saturated > before.work_rejected_saturated,
          "libuv work saturation: rejection counter records saturation");

    release_libuv_work(&barrier);
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv work saturation: recovered stats available");
    CHECK_EQ(after.work_pending, before.work_pending,
             "libuv work saturation: cleanup releases every reserved slot");
    CHECK_EQ(after.work_submitted - before.work_submitted, admitted,
             "libuv work saturation: submitted counter matches admitted work");
    CHECK_EQ(after.work_completed - before.work_completed, admitted,
             "libuv work saturation: completion counter matches drained work");
    CHECK(after.work_rejected_saturated > before.work_rejected_saturated,
          "libuv work saturation: saturation remains observable after recovery");
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv work saturation: owner realm is reclaimed");
}

struct LibuvWorkDeadlineBarrier {
    std::mutex mutex;
    std::condition_variable condition;
    bool release = false;
    bool started = false;
    int after_calls = 0;
    int destroy_calls = 0;
};

static void hold_libuv_deadline_work(void* user_data) {
    auto* barrier = static_cast<LibuvWorkDeadlineBarrier*>(user_data);
    std::unique_lock<std::mutex> lock(barrier->mutex);
    barrier->started = true;
    barrier->condition.notify_all();
    barrier->condition.wait(lock, [&]() { return barrier->release; });
}

static bool publish_libuv_deadline_work(void* user_data, int,
                                        uint64_t* out_value_bits) {
    auto* barrier = static_cast<LibuvWorkDeadlineBarrier*>(user_data);
    ++barrier->after_calls;
    if (!out_value_bits) return false;
    *out_value_bits = vj_value_int(11).bits;
    return true;
}

static void destroy_libuv_deadline_work(void* user_data) {
    auto* barrier = static_cast<LibuvWorkDeadlineBarrier*>(user_data);
    ++barrier->destroy_calls;
}

static void wait_for_libuv_deadline_work_start(LibuvWorkDeadlineBarrier* barrier) {
    std::unique_lock<std::mutex> lock(barrier->mutex);
    barrier->condition.wait(lock, [&]() { return barrier->started; });
}

static void release_libuv_deadline_work(LibuvWorkDeadlineBarrier* barrier) {
    std::lock_guard<std::mutex> const lock(barrier->mutex);
    barrier->release = true;
    barrier->condition.notify_all();
}

static void test_libuv_work_deadline_cancels_running_work() {
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv work deadline: baseline stats available");
    CHECK_EQ(before.work_pending, static_cast<size_t>(0),
             "libuv work deadline: no unrelated worker work is pending");

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv work deadline: VM created");
    if (!vm) return;

    LibuvWorkDeadlineBarrier barrier;
    VjPromise* const invalid_promise = vj_promise_create();
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    bool const invalid_deadline = invalid_promise && vj_task_uv_start_work_with_deadline(
        invalid_promise, hold_libuv_deadline_work, publish_libuv_deadline_work,
        destroy_libuv_deadline_work, &barrier, -1);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(!invalid_deadline,
          "libuv work deadline: negative deadline is rejected before admission");
    if (invalid_promise) vj_promise_destroy(invalid_promise);

    VjPromise* const promise = vj_promise_create();
    VjFuture* const future = promise ? vj_promise_get_future(promise) : nullptr;
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    bool const started = promise && future && vj_task_uv_start_work_with_deadline(
        promise, hold_libuv_deadline_work, publish_libuv_deadline_work,
        destroy_libuv_deadline_work, &barrier, 1);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(started, "libuv work deadline: worker admission succeeds");
    if (!started) {
        if (future) vj_future_release(future);
        if (promise) vj_promise_destroy(promise);
        vj_vm_destroy(vm);
        return;
    }

    wait_for_libuv_deadline_work_start(&barrier);
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    bool pumped = false;
    for (int attempt = 0; attempt < 8 && future &&
         vj_future_state(future) == VJ_FUTURE_PENDING; ++attempt) {
        pumped = vj_task_uv_run_once_for(10) || pumped;
    }
    VjFutureState const timed_out_state = future ? vj_future_state(future)
                                                : VJ_FUTURE_PENDING;
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(pumped, "libuv work deadline: owner loop pumps deadline timer");
    CHECK_EQ(timed_out_state, VJ_FUTURE_CANCELLED,
             "libuv work deadline: running work cancels Future at deadline");

    release_libuv_deadline_work(&barrier);
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    for (int attempt = 0; attempt < 16 &&
         (barrier.destroy_calls == 0 || before.work_pending != 0); ++attempt) {
        (void)vj_task_uv_run_once();
    }
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(barrier.after_calls, 0,
             "libuv work deadline: cancelled work skips owner publication");
    CHECK_EQ(barrier.destroy_calls, 1,
             "libuv work deadline: destroy runs exactly once");

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv work deadline: completion stats available");
    CHECK_EQ(after.work_pending, before.work_pending,
             "libuv work deadline: worker slot is released after completion");
    CHECK(after.work_deadline_expired > before.work_deadline_expired,
          "libuv work deadline: deadline expiry is observable");
    if (future) vj_future_release(future);
    vj_vm_destroy(vm);
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv work deadline: owner realm is reclaimed");

    const VjVMConfig fast_cfg = vj::vm::defaultConfigCpp20();
    VjVM* const fast_vm = vj::vm::createWithConfigCpp20(&fast_cfg);
    CHECK(fast_vm != nullptr, "libuv work deadline: fast VM created");
    if (!fast_vm) return;

    LibuvWorkDeadlineBarrier fast_barrier;
    VjPromise* const fast_promise = vj_promise_create();
    VjFuture* const fast_future = fast_promise
        ? vj_promise_get_future(fast_promise) : nullptr;
    previous_vm = vj::vm::vj_vm_native_enter_impl(fast_vm);
    bool const fast_started = fast_promise && fast_future &&
        vj_task_uv_start_work_with_deadline(
        fast_promise, [](void*) {}, publish_libuv_deadline_work,
        destroy_libuv_deadline_work, &fast_barrier, 1000);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(fast_started, "libuv work deadline: fast work admission succeeds");
    if (fast_started) {
        previous_vm = vj::vm::vj_vm_native_enter_impl(fast_vm);
        for (int attempt = 0; attempt < 16 && fast_future &&
             vj_future_state(fast_future) == VJ_FUTURE_PENDING; ++attempt) {
            (void)vj_task_uv_run_once_for(10);
        }
        VjFutureState const fast_state = fast_future
            ? vj_future_state(fast_future) : VJ_FUTURE_PENDING;
        vj::vm::vj_vm_native_leave_impl(previous_vm);
        CHECK_EQ(fast_state, VJ_FUTURE_RESOLVED,
                 "libuv work deadline: completion before deadline resolves");
        CHECK_EQ(fast_barrier.after_calls, 1,
                 "libuv work deadline: completed work publishes once");
        CHECK_EQ(fast_barrier.destroy_calls, 1,
                 "libuv work deadline: completed work destroys once");
    }
    if (fast_promise && !fast_started) vj_promise_destroy(fast_promise);
    if (fast_future) vj_future_release(fast_future);
    vj_vm_destroy(fast_vm);
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv work deadline: fast owner realm is reclaimed");
}

struct LibuvRejectedWorkCheckpoint {
    std::atomic<int> checkpoint_calls{0};
    int after_calls = 0;
    int destroy_calls = 0;
};

static void run_libuv_rejection_checkpoint(void* user_data) {
    auto* state = static_cast<LibuvRejectedWorkCheckpoint*>(user_data);
    state->checkpoint_calls.fetch_add(1, std::memory_order_relaxed);
}

static bool reject_libuv_work_result(void* user_data, int,
                                     uint64_t*) {
    auto* state = static_cast<LibuvRejectedWorkCheckpoint*>(user_data);
    ++state->after_calls;
    return false;
}

static void destroy_libuv_rejected_work(void* user_data) {
    auto* state = static_cast<LibuvRejectedWorkCheckpoint*>(user_data);
    ++state->destroy_calls;
}

static void test_libuv_rejection_waits_for_owner_checkpoint() {
    if (!vj_task_uv_available()) return;

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv rejection checkpoint: VM created");
    if (!vm) return;

    LibuvRejectedWorkCheckpoint state;
    VjPromise* const promise = vj_promise_create();
    VjFuture* const future = promise ? vj_promise_get_future(promise) : nullptr;
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    bool const queued = vj_microtask_enqueue(
        run_libuv_rejection_checkpoint, &state);
    bool const started = promise && future && queued && vj_task_uv_start_work(
        promise, [](void*) {}, reject_libuv_work_result,
        destroy_libuv_rejected_work, &state);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK(queued, "libuv rejection checkpoint: owner microtask queued");
    CHECK(started, "libuv rejection checkpoint: failing work admitted");
    if (!started) {
        if (future) vj_future_release(future);
        if (promise) vj_promise_destroy(promise);
        vj_vm_destroy(vm);
        return;
    }

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    for (int attempt = 0; attempt < 32 &&
         vj_future_state(future) == VJ_FUTURE_PENDING; ++attempt) {
        (void)vj_task_uv_run_once_for(10);
    }
    VjFutureState const settled = vj_future_state(future);
    int const inline_checkpoint_calls =
        state.checkpoint_calls.load(std::memory_order_relaxed);
    size_t const checkpoint_jobs = vj_event_loop_drain_once();
    vj::vm::vj_vm_native_leave_impl(previous_vm);

    CHECK_EQ(settled, VJ_FUTURE_REJECTED,
             "libuv rejection checkpoint: failed work rejects its future");
    CHECK_EQ(inline_checkpoint_calls, 0,
             "libuv rejection checkpoint: completion callback does not run microtasks");
    CHECK(checkpoint_jobs > 0,
          "libuv rejection checkpoint: ordinary owner checkpoint drains queued work");
    CHECK_EQ(state.checkpoint_calls.load(std::memory_order_relaxed), 1,
             "libuv rejection checkpoint: queued microtask runs exactly once");
    CHECK_EQ(state.after_calls, 1,
             "libuv rejection checkpoint: failed result conversion runs once");
    CHECK_EQ(state.destroy_calls, 1,
             "libuv rejection checkpoint: native work payload is destroyed once");

    vj_future_release(future);
    vj_vm_destroy(vm);
}

struct LibuvWakeupLeaseBarrier {
    std::mutex mutex;
    std::condition_variable condition;
    bool acquired = false;
    bool release = false;
};

static void hold_libuv_wakeup_lease(void* user_data) {
    auto* barrier = static_cast<LibuvWakeupLeaseBarrier*>(user_data);
    std::unique_lock<std::mutex> lock(barrier->mutex);
    barrier->acquired = true;
    barrier->condition.notify_one();
    barrier->condition.wait(lock, [&]() { return barrier->release; });
}

static void wait_for_libuv_wakeup_lease(LibuvWakeupLeaseBarrier* barrier) {
    std::unique_lock<std::mutex> lock(barrier->mutex);
    barrier->condition.wait(lock, [&]() { return barrier->acquired; });
}

static void release_libuv_wakeup_lease(LibuvWakeupLeaseBarrier* barrier) {
    std::lock_guard<std::mutex> const lock(barrier->mutex);
    barrier->release = true;
    barrier->condition.notify_one();
}

static void test_libuv_wakeup_lease_survives_owner_shutdown() {
    if (!vj_task_uv_available()) return;

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv shutdown race: VM created");
    if (!vm) return;

    std::atomic<int> callback_count{0};
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj_task_uv_schedule_timeout(1000, count_libuv_callback, &callback_count),
          "libuv shutdown race: VM owner creates the realm");
    vj::vm::vj_vm_native_leave_impl(previous_vm);

    LibuvWakeupLeaseBarrier vm_barrier;
    bool vm_worker_wakeup = true;
    vj_task_uv_set_wakeup_lease_hook(hold_libuv_wakeup_lease, &vm_barrier);
    std::thread vm_worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        vm_worker_wakeup = vj_task_uv_wakeup();
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    wait_for_libuv_wakeup_lease(&vm_barrier);
    CHECK(vm_barrier.acquired,
          "libuv shutdown race: VM worker holds a realm lifetime lease");
    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv shutdown race: VM owner begins shutdown while lease is held");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv shutdown race: VM owner erases the closed registry entry");
    release_libuv_wakeup_lease(&vm_barrier);
    vm_worker.join();
    vj_task_uv_set_wakeup_lease_hook(nullptr, nullptr);
    CHECK(!vm_worker_wakeup,
          "libuv shutdown race: leased VM wakeup observes Closed and fails safely");
    CHECK_EQ(callback_count.load(std::memory_order_relaxed), 0,
             "libuv shutdown race: VM cleanup suppresses the pending callback");
    vj_vm_destroy(vm);

    CHECK(vj_task_uv_schedule_timeout(1000, count_libuv_callback, &callback_count),
          "libuv shutdown race: native host owner creates the realm");
    LibuvWakeupLeaseBarrier host_barrier;
    bool host_worker_wakeup = true;
    vj_task_uv_set_wakeup_lease_hook(hold_libuv_wakeup_lease, &host_barrier);
    std::thread host_worker([&]() {
        host_worker_wakeup = vj_task_uv_wakeup();
    });
    wait_for_libuv_wakeup_lease(&host_barrier);
    CHECK(host_barrier.acquired,
          "libuv shutdown race: native worker holds a realm lifetime lease");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv shutdown race: native owner begins shutdown while lease is held");
    vj_task_uv_cleanup();
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv shutdown race: native owner erases the closed registry entry");
    release_libuv_wakeup_lease(&host_barrier);
    host_worker.join();
    vj_task_uv_set_wakeup_lease_hook(nullptr, nullptr);
    CHECK(!host_worker_wakeup,
          "libuv shutdown race: leased native wakeup observes Closed and fails safely");
    CHECK_EQ(callback_count.load(std::memory_order_relaxed), 0,
             "libuv shutdown race: native cleanup suppresses the pending callback");
}

static void count_libuv_realm_resource_shutdown(void* resource) {
    auto* count = static_cast<std::atomic<int>*>(resource);
    count->fetch_add(1, std::memory_order_relaxed);
}

static void test_libuv_transport_registry_follows_realm_owner() {
    if (!vj_task_uv_available()) return;

    size_t const shutdown_before =
        vj::net::net_libuv_transport_shutdown_count_impl();
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv transport registry: VM created");
    if (!vm) return;

    std::atomic<int> vm_resource_shutdowns{0};
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj_task_uv_register_realm_resource(
              &vm_resource_shutdowns, count_libuv_realm_resource_shutdown),
          "libuv transport registry: VM owner registers one realm resource");
    CHECK(!vj_task_uv_register_realm_resource(
              &vm_resource_shutdowns, count_libuv_realm_resource_shutdown),
          "libuv transport registry: duplicate VM resource registration fails");
    CHECK(vj::net::net_libuv_transport_ensure_current_realm_impl(),
          "libuv transport registry: VM owner attaches transport to task realm");
    CHECK(vj::net::net_libuv_transport_current_realm_open_impl(),
          "libuv transport registry: VM owner observes open registry");
    CHECK(vj::net::net_libuv_transport_ensure_current_realm_impl(),
          "libuv transport registry: repeated VM attach is idempotent");
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(1),
             "libuv transport registry: VM owns exactly one transport registry");

    bool worker_attached = true;
    bool worker_open = true;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_attached = vj::net::net_libuv_transport_ensure_current_realm_impl();
        worker_open = vj::net::net_libuv_transport_current_realm_open_impl();
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(!worker_attached && !worker_open,
          "libuv transport registry: non-owner VM thread cannot attach or access registry");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv transport registry: VM owner begins shutdown");
    CHECK(!vj::net::net_libuv_transport_ensure_current_realm_impl(),
          "libuv transport registry: closing VM realm rejects transport admission");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv transport registry: VM cleanup removes transport registry");
    CHECK_EQ(vm_resource_shutdowns.load(std::memory_order_relaxed), 1,
             "libuv transport registry: VM resource shutdown runs exactly once");
    vj_vm_destroy(vm);

    std::atomic<int> host_resource_shutdowns{0};
    CHECK(vj_task_uv_register_realm_resource(
              &host_resource_shutdowns, count_libuv_realm_resource_shutdown),
          "libuv transport registry: native owner registers one realm resource");
    CHECK(!vj_task_uv_register_realm_resource(
              &host_resource_shutdowns, count_libuv_realm_resource_shutdown),
          "libuv transport registry: duplicate native resource registration fails");
    CHECK(vj::net::net_libuv_transport_ensure_current_realm_impl(),
          "libuv transport registry: native host attaches to its task realm");
    CHECK(vj::net::net_libuv_transport_current_realm_open_impl(),
          "libuv transport registry: native owner observes open registry");
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(1),
             "libuv transport registry: native host owns one transport registry");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv transport registry: native owner begins shutdown");
    CHECK(!vj::net::net_libuv_transport_ensure_current_realm_impl(),
          "libuv transport registry: closing native realm rejects transport admission");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv transport registry: native cleanup removes transport registry");
    CHECK_EQ(host_resource_shutdowns.load(std::memory_order_relaxed), 1,
             "libuv transport registry: native resource shutdown runs exactly once");
    CHECK_EQ(vj::net::net_libuv_transport_shutdown_count_impl(), shutdown_before + 2,
             "libuv transport registry: VM and native resources close exactly once");
}

static void test_libuv_transport_tcp_listener_lifecycle() {
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv TCP listener: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv TCP listener: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK_EQ(vj::net::net_libuv_transport_listen_tcp_impl("not-an-ip", 0),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP listener: invalid address fails before handle admission");
    CHECK_EQ(vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", -1),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP listener: invalid port fails closed");
    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const port = vj::net::net_libuv_transport_local_port_impl(listener);
    CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
          "libuv TCP listener: VM owner binds an ephemeral loopback listener");
    CHECK(vj::net::net_libuv_transport_is_tcp_listener_impl(listener),
          "libuv TCP listener: VM opaque ID resolves to a live listener");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvTransportHandle worker_listener = 1;
    int worker_port = port;
    bool worker_closed = true;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_listener =
            vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
        worker_port = vj::net::net_libuv_transport_local_port_impl(listener);
        worker_closed = vj::net::net_libuv_transport_close_impl(listener);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(worker_listener == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              worker_port < 0 && !worker_closed,
          "libuv TCP listener: non-owner VM thread cannot create, inspect, or close");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj::net::net_libuv_transport_close_impl(listener),
          "libuv TCP listener: VM owner starts close through realm ledger");
    CHECK(vj::net::net_libuv_transport_close_impl(listener),
          "libuv TCP listener: duplicate close is idempotent before callback");
    (void)vj_task_uv_pump();
    CHECK(!vj::net::net_libuv_transport_is_tcp_listener_impl(listener) &&
              vj::net::net_libuv_transport_local_port_impl(listener) < 0,
          "libuv TCP listener: close callback retires VM listener identity");
    CHECK(vj::net::net_libuv_transport_close_impl(listener),
          "libuv TCP listener: duplicate close is idempotent after callback");
    CHECK_EQ(vj::net::net_libuv_transport_listener_count_impl(), static_cast<size_t>(0),
             "libuv TCP listener: explicit close leaves no VM listener record");

    vj::net::VjNetLibuvTransportHandle const abandoned =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    CHECK(abandoned != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP listener: VM owner creates shutdown fixture");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv TCP listener: VM owner begins shutdown with live listener");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP listener: VM shutdown drains listener before realm removal");
    vj_vm_destroy(vm);

    vj::net::VjNetLibuvTransportHandle const host_listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    CHECK(host_listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              vj::net::net_libuv_transport_local_port_impl(host_listener) > 0,
          "libuv TCP listener: native host binds an ephemeral loopback listener");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv TCP listener: native owner begins shutdown with live listener");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP listener: native shutdown drains listener before realm removal");

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv TCP listener: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv TCP listener: every admitted listener/internal handle closes");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv TCP listener: idempotent close never double-enters uv_close");
}

static void test_libuv_transport_tcp_connect_lifecycle() {
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv TCP connect: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv TCP connect: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK_EQ(vj::net::net_libuv_transport_connect_tcp_impl("not-an-ip", 80),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP connect: invalid address fails before request admission");
    CHECK_EQ(vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", 0),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP connect: invalid port fails closed");
    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const port = vj::net::net_libuv_transport_local_port_impl(listener);
    CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
          "libuv TCP connect: VM loopback listener is live");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvTransportHandle worker_connection = 1;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_connection =
            vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", port);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK_EQ(worker_connection, vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP connect: non-owner VM thread cannot create a connection");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj::net::VjNetLibuvTransportHandle const cancelled =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", port);
    CHECK(cancelled != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              vj::net::net_libuv_transport_connection_state_impl(cancelled) ==
                  vj::net::VjNetLibuvTcpConnectionState::Pending,
          "libuv TCP connect: admitted request starts Pending");
    CHECK(vj::net::net_libuv_transport_close_impl(cancelled),
          "libuv TCP connect: close-before-connect enters central close path");
    CHECK(vj::net::net_libuv_transport_close_impl(cancelled),
          "libuv TCP connect: pending duplicate close is idempotent");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_connection_state_impl(cancelled) ==
              vj::net::VjNetLibuvTcpConnectionState::Closed,
          "libuv TCP connect: cancelled request reaches Closed after callbacks");
    CHECK_EQ(vj::net::net_libuv_transport_connection_count_impl(), static_cast<size_t>(0),
             "libuv TCP connect: close-before-connect retires request and handle record");

    vj::net::VjNetLibuvTransportHandle const connected =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", port);
    CHECK(connected != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP connect: VM owner admits loopback connection");
    (void)vj_task_uv_run_once();
    CHECK(vj::net::net_libuv_transport_connection_state_impl(connected) ==
              vj::net::VjNetLibuvTcpConnectionState::Connected,
          "libuv TCP connect: successful callback reaches Connected");
    CHECK(vj::net::net_libuv_transport_close_impl(connected),
          "libuv TCP connect: connected handle starts close");
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_connection_state_impl(connected) ==
              vj::net::VjNetLibuvTcpConnectionState::Closed,
          "libuv TCP connect: connected close reaches Closed tombstone");

    CHECK(vj::net::net_libuv_transport_close_impl(listener),
          "libuv TCP connect: loopback listener closes before refusal fixture");
    (void)vj_task_uv_pump();
    vj::net::VjNetLibuvTransportHandle const refused =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", port);
    CHECK(refused != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP connect: refused endpoint still admits asynchronous request");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_connection_state_impl(refused) ==
              vj::net::VjNetLibuvTcpConnectionState::Failed,
          "libuv TCP connect: refused callback reaches Failed tombstone");
    CHECK(vj::net::net_libuv_transport_close_impl(refused),
          "libuv TCP connect: close after refusal is idempotent");

    vj::net::VjNetLibuvTransportHandle const shutdown_listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const shutdown_port =
        vj::net::net_libuv_transport_local_port_impl(shutdown_listener);
    vj::net::VjNetLibuvTransportHandle const shutdown_connection =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", shutdown_port);
    CHECK(shutdown_listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              shutdown_connection != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP connect: VM shutdown fixture has live listener and pending request");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv TCP connect: VM owner begins shutdown with pending connect");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP connect: VM shutdown drains pending request and both handles");
    vj_vm_destroy(vm);

    vj::net::VjNetLibuvTransportHandle const host_listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const host_port = vj::net::net_libuv_transport_local_port_impl(host_listener);
    vj::net::VjNetLibuvTransportHandle const host_connection =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", host_port);
    CHECK(host_listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              host_connection != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP connect: native host admits loopback connect");
    (void)vj_task_uv_run_once();
    CHECK(vj::net::net_libuv_transport_connection_state_impl(host_connection) ==
              vj::net::VjNetLibuvTcpConnectionState::Connected,
          "libuv TCP connect: native callback reaches Connected");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv TCP connect: native owner begins shutdown");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP connect: native shutdown drains listener and connection");

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv TCP connect: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv TCP connect: every admitted handle closes exactly once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv TCP connect: every admitted connect request completes exactly once");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv TCP connect: idempotent close never double-enters uv_close");
}

static void test_libuv_transport_tcp_accept_lifecycle() {
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv TCP accept: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv TCP accept: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const port = vj::net::net_libuv_transport_local_port_impl(listener);
    CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
          "libuv TCP accept: VM loopback listener is live");
    CHECK_EQ(vj::net::net_libuv_transport_accept_tcp_impl(listener),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP accept: empty listener fails without allocating a handle");
    CHECK_EQ(vj::net::net_libuv_transport_accept_tcp_impl(999999),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP accept: unknown listener ID fails closed");

    vj::net::VjNetLibuvTransportHandle const client_one =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", port);
    vj::net::VjNetLibuvTransportHandle const client_two =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", port);
    CHECK(client_one != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              client_two != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP accept: two VM clients enter the shared realm");
    for (int turn = 0; turn < 64; ++turn) {
        if (vj::net::net_libuv_transport_connection_state_impl(client_one) ==
                vj::net::VjNetLibuvTcpConnectionState::Connected &&
            vj::net::net_libuv_transport_connection_state_impl(client_two) ==
                vj::net::VjNetLibuvTcpConnectionState::Connected) {
            break;
        }
        (void)vj_task_uv_pump();
        std::this_thread::yield();
    }
    CHECK(vj::net::net_libuv_transport_connection_state_impl(client_one) ==
              vj::net::VjNetLibuvTcpConnectionState::Connected &&
              vj::net::net_libuv_transport_connection_state_impl(client_two) ==
                  vj::net::VjNetLibuvTcpConnectionState::Connected,
          "libuv TCP accept: both client callbacks reach Connected");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvTransportHandle worker_accepted = 1;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_accepted = vj::net::net_libuv_transport_accept_tcp_impl(listener);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK_EQ(worker_accepted, vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP accept: non-owner VM thread cannot consume pending accepts");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK_EQ(vj::net::net_libuv_transport_accept_tcp_impl(client_one),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP accept: a connection ID cannot be used as a listener");
    vj::net::VjNetLibuvTransportHandle accepted_one =
        vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
    for (int turn = 0;
         turn < 64 && accepted_one == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
         ++turn) {
        (void)vj_task_uv_pump();
        std::this_thread::yield();
        accepted_one = vj::net::net_libuv_transport_accept_tcp_impl(listener);
    }
    vj::net::VjNetLibuvTransportHandle accepted_two =
        vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
    for (int turn = 0;
         turn < 64 && accepted_two == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
         ++turn) {
        (void)vj_task_uv_pump();
        std::this_thread::yield();
        accepted_two = vj::net::net_libuv_transport_accept_tcp_impl(listener);
    }
    CHECK(accepted_one != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              accepted_two != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP accept: each pending arrival gets an opaque connection ID");
    CHECK(accepted_one != accepted_two && accepted_one != client_one &&
              accepted_two != client_two,
          "libuv TCP accept: accepted and client IDs are unique in one registry");
    CHECK(vj::net::net_libuv_transport_connection_state_impl(accepted_one) ==
              vj::net::VjNetLibuvTcpConnectionState::Connected &&
              vj::net::net_libuv_transport_connection_state_impl(accepted_two) ==
                  vj::net::VjNetLibuvTcpConnectionState::Connected,
          "libuv TCP accept: accepted handles start Connected");
    CHECK_EQ(vj::net::net_libuv_transport_accept_tcp_impl(listener),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv TCP accept: owner drains readiness until the queue is empty");

    CHECK(vj::net::net_libuv_transport_close_impl(accepted_one),
          "libuv TCP accept: accepted connection enters central close path");
    CHECK(vj::net::net_libuv_transport_close_impl(accepted_one),
          "libuv TCP accept: duplicate close is idempotent before callback");
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_connection_state_impl(accepted_one) ==
              vj::net::VjNetLibuvTcpConnectionState::Closed,
          "libuv TCP accept: close callback leaves a Closed tombstone");
    CHECK(vj::net::net_libuv_transport_close_impl(accepted_one),
          "libuv TCP accept: duplicate close is idempotent after callback");

    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv TCP accept: VM owner begins shutdown with accepted connection live");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP accept: VM shutdown drains listener, clients, and accepted handle");
    vj_vm_destroy(vm);

    vj::net::VjNetLibuvTransportHandle const host_listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const host_port = vj::net::net_libuv_transport_local_port_impl(host_listener);
    vj::net::VjNetLibuvTransportHandle const host_client =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", host_port);
    vj::net::VjNetLibuvTransportHandle host_accepted =
        vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
    for (int turn = 0;
         turn < 64 && host_accepted == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
         ++turn) {
        (void)vj_task_uv_pump();
        std::this_thread::yield();
        host_accepted = vj::net::net_libuv_transport_accept_tcp_impl(host_listener);
    }
    CHECK(host_listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              host_client != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              host_accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP accept: native host accepts a real loopback client");
    CHECK(vj::net::net_libuv_transport_connection_state_impl(host_accepted) ==
              vj::net::VjNetLibuvTcpConnectionState::Connected,
          "libuv TCP accept: native accepted handle starts Connected");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv TCP accept: native owner begins shutdown with accepted connection live");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP accept: native shutdown drains listener, client, and accepted handle");

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv TCP accept: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv TCP accept: every listener, client, and accepted handle closes once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv TCP accept: every client request completes once");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv TCP accept: idempotent close never double-enters uv_close");
}

static void test_libuv_transport_tcp_partial_read_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv TCP read: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv TCP read: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    int pending_port = 0;
    int pending_listener = open_loopback_listener(&pending_port);
    vj::net::VjNetLibuvTransportHandle const pending_client =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", pending_port);
    CHECK(pending_listener >= 0 &&
              pending_client != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              vj::net::net_libuv_transport_read_state_impl(pending_client) ==
                  vj::net::VjNetLibuvTcpReadState::Invalid &&
              !vj::net::net_libuv_transport_start_read_impl(pending_client),
          "libuv TCP read: Pending client cannot report Idle or start reading");
    (void)vj_task_uv_run_once();
    int pending_peer = pending_listener >= 0 &&
                               pending_client != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID
        ? ::accept(pending_listener, nullptr, nullptr)
        : -1;
    CHECK(vj::net::net_libuv_transport_close_impl(pending_client),
          "libuv TCP read: pending-state fixture closes after connect callback");
    (void)vj_task_uv_pump();
    if (pending_peer >= 0) ::close(pending_peer);
    if (pending_listener >= 0) ::close(pending_listener);

    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const port = vj::net::net_libuv_transport_local_port_impl(listener);
    CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
          "libuv TCP read: VM loopback listener is live");
    CHECK(!vj::net::net_libuv_transport_start_read_impl(listener),
          "libuv TCP read: listener handle cannot start a connection read");
    CHECK(!vj::net::net_libuv_transport_start_read_impl(999999),
          "libuv TCP read: unknown handle fails closed");
    CHECK(vj::net::net_libuv_transport_read_state_impl(listener) ==
              vj::net::VjNetLibuvTcpReadState::Invalid,
          "libuv TCP read: non-connection read state is Invalid");

    int raw_client = open_loopback_client(port);
    CHECK(raw_client >= 0, "libuv TCP read: real loopback peer connects to VM listener");
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const accepted =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    CHECK(accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP read: VM owner accepts real peer");
    CHECK(vj::net::net_libuv_transport_read_state_impl(accepted) ==
              vj::net::VjNetLibuvTcpReadState::Idle,
          "libuv TCP read: connected handle starts Idle");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    bool worker_started = true;
    vj::net::VjNetLibuvTcpReadState worker_state =
        vj::net::VjNetLibuvTcpReadState::Idle;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_started = vj::net::net_libuv_transport_start_read_impl(accepted);
        worker_state = vj::net::net_libuv_transport_read_state_impl(accepted);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(!worker_started && worker_state == vj::net::VjNetLibuvTcpReadState::Invalid,
          "libuv TCP read: non-owner VM thread cannot start or inspect reads");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj::net::net_libuv_transport_start_read_impl(accepted),
          "libuv TCP read: VM owner starts accepted-connection read");
    CHECK(!vj::net::net_libuv_transport_start_read_impl(accepted),
          "libuv TCP read: duplicate start is rejected");
    CHECK(vj::net::net_libuv_transport_read_state_impl(accepted) ==
              vj::net::VjNetLibuvTcpReadState::Reading,
          "libuv TCP read: started handle reports Reading");
    CHECK_EQ(vj::net::net_libuv_transport_read_copy_impl(accepted, nullptr, 1),
             static_cast<size_t>(0),
             "libuv TCP read: null output with capacity fails closed");

    CHECK(send_all_bytes(raw_client, "ab"),
          "libuv TCP read: peer sends first partial frame");
    (void)vj_task_uv_run_once();
    CHECK(vj::net::net_libuv_transport_read_state_impl(accepted) ==
              vj::net::VjNetLibuvTcpReadState::Data &&
              vj::net::net_libuv_transport_read_available_impl(accepted) == 2,
          "libuv TCP read: first partial callback exposes two buffered bytes");
    char first = '\0';
    CHECK_EQ(vj::net::net_libuv_transport_read_copy_impl(accepted, &first, 1),
             static_cast<size_t>(1),
             "libuv TCP read: caller can consume a strict prefix");
    CHECK(first == 'a' &&
              vj::net::net_libuv_transport_read_available_impl(accepted) == 1,
          "libuv TCP read: prefix consumption preserves unread suffix");

    CHECK(send_all_bytes(raw_client, "cdef"),
          "libuv TCP read: peer sends second partial frame");
    (void)vj_task_uv_run_once();
    CHECK_EQ(vj::net::net_libuv_transport_read_available_impl(accepted),
             static_cast<size_t>(5),
             "libuv TCP read: callbacks append without dropping prior suffix");
    char combined[5]{};
    CHECK_EQ(vj::net::net_libuv_transport_read_copy_impl(accepted, combined, sizeof(combined)),
             sizeof(combined),
             "libuv TCP read: caller consumes combined partial frames");
    CHECK(std::memcmp(combined, "bcdef", sizeof(combined)) == 0,
          "libuv TCP read: byte order survives partial callbacks and copies");

    CHECK(::shutdown(raw_client, SHUT_WR) == 0,
          "libuv TCP read: peer half-closes write side");
    (void)vj_task_uv_run_once();
    CHECK(vj::net::net_libuv_transport_read_state_impl(accepted) ==
              vj::net::VjNetLibuvTcpReadState::Eof,
          "libuv TCP read: orderly peer half-close reports Eof");
    ::close(raw_client);
    raw_client = -1;
    CHECK(vj::net::net_libuv_transport_close_impl(accepted),
          "libuv TCP read: EOF connection closes through central ledger");
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_read_state_impl(accepted) ==
              vj::net::VjNetLibuvTcpReadState::Closed,
          "libuv TCP read: explicit close leaves Closed read tombstone");

    int reset_peer = open_loopback_client(port);
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const reset_connection =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    CHECK(reset_peer >= 0 &&
              reset_connection != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              vj::net::net_libuv_transport_start_read_impl(reset_connection),
          "libuv TCP read: reset fixture starts a real accepted read");
    close_with_reset(&reset_peer);
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_read_state_impl(reset_connection) ==
              vj::net::VjNetLibuvTcpReadState::Failed &&
              vj::net::net_libuv_transport_connection_state_impl(reset_connection) ==
                  vj::net::VjNetLibuvTcpConnectionState::Failed,
          "libuv TCP read: peer reset reports Failed and closes the handle");

    int closing_peer = open_loopback_client(port);
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const closing_connection =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    CHECK(closing_peer >= 0 &&
              vj::net::net_libuv_transport_start_read_impl(closing_connection),
          "libuv TCP read: close-during-read fixture is active");
    CHECK(vj::net::net_libuv_transport_close_impl(closing_connection),
          "libuv TCP read: explicit close stops an active read before uv_close");
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_read_state_impl(closing_connection) ==
              vj::net::VjNetLibuvTcpReadState::Closed,
          "libuv TCP read: close-during-read reaches Closed");
    ::close(closing_peer);

    int shutdown_peer = open_loopback_client(port);
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const shutdown_connection =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    CHECK(shutdown_peer >= 0 &&
              vj::net::net_libuv_transport_start_read_impl(shutdown_connection),
          "libuv TCP read: VM shutdown fixture has an active accepted read");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv TCP read: VM owner begins shutdown during active read");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP read: VM shutdown drains listener and active read");
    ::close(shutdown_peer);
    vj_vm_destroy(vm);

    int native_port = 0;
    int native_listener = open_loopback_listener(&native_port);
    vj::net::VjNetLibuvTransportHandle const native_client =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", native_port);
    (void)vj_task_uv_run_once();
    int native_peer = native_listener >= 0
        ? ::accept(native_listener, nullptr, nullptr)
        : -1;
    CHECK(native_listener >= 0 && native_peer >= 0 &&
              native_client != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              vj::net::net_libuv_transport_connection_state_impl(native_client) ==
                  vj::net::VjNetLibuvTcpConnectionState::Connected,
          "libuv TCP read: native transport client connects to real host listener");
    CHECK(vj::net::net_libuv_transport_start_read_impl(native_client),
          "libuv TCP read: native owner starts client-side read");
    CHECK(send_all_bytes(native_peer, "native"),
          "libuv TCP read: native peer sends real bytes");
    (void)vj_task_uv_run_once();
    char native_bytes[6]{};
    CHECK_EQ(vj::net::net_libuv_transport_read_copy_impl(
                 native_client, native_bytes, sizeof(native_bytes)),
             sizeof(native_bytes),
             "libuv TCP read: native owner consumes client-side bytes");
    CHECK(std::memcmp(native_bytes, "native", sizeof(native_bytes)) == 0,
          "libuv TCP read: native client preserves peer bytes");
    CHECK(::shutdown(native_peer, SHUT_WR) == 0,
          "libuv TCP read: native peer half-closes write side");
    (void)vj_task_uv_run_once();
    CHECK(vj::net::net_libuv_transport_read_state_impl(native_client) ==
              vj::net::VjNetLibuvTcpReadState::Eof,
          "libuv TCP read: native client observes Eof");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv TCP read: native owner begins shutdown after EOF");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP read: native shutdown drains client connection");
    if (native_peer >= 0) ::close(native_peer);
    if (native_listener >= 0) ::close(native_listener);

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv TCP read: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv TCP read: every listener and connection handle closes once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv TCP read: every client connect request completes once");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv TCP read: close and shutdown never double-enter uv_close");
#endif
}

static void test_libuv_transport_udp_bind_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv UDP bind: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv UDP bind: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK_EQ(vj::net::net_libuv_transport_bind_udp_impl(nullptr, 0),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv UDP bind: null address fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_bind_udp_impl("not-an-ip", 0),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv UDP bind: invalid address fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", -1),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv UDP bind: negative port fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 65536),
             vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv UDP bind: oversized port fails closed");

    vj::net::VjNetLibuvTransportHandle const udp =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    int const port = vj::net::net_libuv_transport_udp_local_port_impl(udp);
    CHECK(udp != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0 &&
              vj::net::net_libuv_transport_is_udp_impl(udp),
          "libuv UDP bind: VM owner receives opaque bound handle and port");
    CHECK(!vj::net::net_libuv_transport_is_tcp_listener_impl(udp),
          "libuv UDP bind: UDP handle is not a TCP listener");
    vj::net::VjNetLibuvTransportHandle const tcp_listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    CHECK(tcp_listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              !vj::net::net_libuv_transport_is_udp_impl(tcp_listener),
          "libuv UDP bind: TCP listener is not a UDP handle");
    CHECK(vj::net::net_libuv_transport_close_impl(tcp_listener),
          "libuv UDP bind: wrong-kind fixture closes through its owner path");
    (void)vj_task_uv_pump();
    CHECK_EQ(vj::net::net_libuv_transport_udp_local_port_impl(999999), -1,
             "libuv UDP bind: unknown handle has no local port");
    CHECK_EQ(vj::net::net_libuv_transport_udp_count_impl(), static_cast<size_t>(1),
             "libuv UDP bind: registry owns one live UDP handle");

    vj::net::VjNetLibuvTransportHandle const collision =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", port);
    CHECK_EQ(collision, vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
             "libuv UDP bind: occupied address fails without exposing a handle");
    (void)vj_task_uv_pump();

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvTransportHandle worker_udp = 1;
    int worker_port = 1;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_udp = vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
        worker_port = vj::net::net_libuv_transport_udp_local_port_impl(udp);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(worker_udp == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && worker_port == -1,
          "libuv UDP bind: non-owner VM thread cannot bind or inspect UDP handles");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj::net::net_libuv_transport_close_impl(udp),
          "libuv UDP bind: owner enters central close path");
    CHECK(vj::net::net_libuv_transport_close_impl(udp),
          "libuv UDP bind: duplicate close is idempotent before callback");
    (void)vj_task_uv_pump();
    CHECK_EQ(vj::net::net_libuv_transport_udp_count_impl(), static_cast<size_t>(0),
             "libuv UDP bind: close callback retires registry record");
    CHECK(vj::net::net_libuv_transport_close_impl(udp),
          "libuv UDP bind: duplicate close is idempotent after callback");

    vj::net::VjNetLibuvTransportHandle const shutdown_udp =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    CHECK(shutdown_udp != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv UDP bind: VM shutdown fixture owns a live UDP handle");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv UDP bind: VM owner begins shutdown with live UDP handle");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv UDP bind: VM shutdown drains UDP handle and realm");
    vj_vm_destroy(vm);

    vj::net::VjNetLibuvTransportHandle const native_udp =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    CHECK(native_udp != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              vj::net::net_libuv_transport_udp_local_port_impl(native_udp) > 0,
          "libuv UDP bind: native owner binds a real loopback UDP handle");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv UDP bind: native owner begins shutdown with live UDP handle");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv UDP bind: native shutdown drains UDP handle and realm");

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after), "libuv UDP bind: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv UDP bind: every initialized UDP handle closes once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv UDP bind: bind lifecycle creates no async request imbalance");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv UDP bind: idempotent close never double-enters uv_close");
#endif
}

static void test_libuv_transport_udp_bounded_send_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;
    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv UDP send: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv UDP send: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj::net::VjNetLibuvTransportHandle const endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    int peer_port = 0;
    int peer = open_udp_loopback_receiver(&peer_port);
    CHECK(endpoint != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && peer >= 0,
          "libuv UDP send: VM owner and real peer are ready");

    char one = 'x';
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 999999, "127.0.0.1", peer_port, &one, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: unknown handle fails closed");
    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 listener, "127.0.0.1", peer_port, &one, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: TCP wrong-kind handle fails closed");
    CHECK(vj::net::net_libuv_transport_close_impl(listener),
          "libuv UDP send: wrong-kind fixture closes normally");
    (void)vj_task_uv_pump();
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, nullptr, peer_port, &one, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: null destination fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, "not-an-ip", peer_port, &one, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: invalid destination fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, "127.0.0.1", 0, &one, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: zero destination port fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, "127.0.0.1", peer_port, nullptr, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: null payload fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, "127.0.0.1", peer_port, &one, 0),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: empty payload fails closed");
    std::vector<std::uint8_t> oversized(
        vj::net::net_libuv_transport_udp_send_high_water_impl() + 1, 0x5a);
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, "127.0.0.1", peer_port, oversized.data(), oversized.size()),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: over-limit datagram is rejected before allocation");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvUdpSendHandle worker_send = 1;
    vj::net::VjNetLibuvUdpSendState worker_state =
        vj::net::VjNetLibuvUdpSendState::Pending;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_send = vj::net::net_libuv_transport_send_udp_impl(
            endpoint, "127.0.0.1", peer_port, &one, 1);
        worker_state = vj::net::net_libuv_transport_udp_send_state_impl(worker_send);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(worker_send == vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID &&
              worker_state == vj::net::VjNetLibuvUdpSendState::Invalid,
          "libuv UDP send: non-owner VM thread cannot submit or inspect sends");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    char mutable_payload[] = "alpha";
    vj::net::VjNetLibuvUdpSendHandle const copied_send =
        vj::net::net_libuv_transport_send_udp_impl(
            endpoint, "127.0.0.1", peer_port,
            mutable_payload, sizeof(mutable_payload) - 1);
    std::memcpy(mutable_payload, "xxxxx", sizeof(mutable_payload) - 1);
    CHECK(copied_send != vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID &&
              vj::net::net_libuv_transport_udp_send_state_impl(copied_send) ==
                  vj::net::VjNetLibuvUdpSendState::Pending &&
              vj::net::net_libuv_transport_udp_queued_send_bytes_impl(endpoint) == 5,
          "libuv UDP send: request owns copied payload while Pending");
    (void)vj_task_uv_run_once();
    char copied_bytes[8]{};
    CHECK(receive_udp_datagram(peer, copied_bytes, sizeof(copied_bytes)) == 5 &&
              std::memcmp(copied_bytes, "alpha", 5) == 0,
          "libuv UDP send: real peer receives original caller bytes");
    CHECK(vj::net::net_libuv_transport_udp_send_state_impl(copied_send) ==
              vj::net::VjNetLibuvUdpSendState::Completed &&
              vj::net::net_libuv_transport_udp_queued_send_bytes_impl(endpoint) == 0,
          "libuv UDP send: callback completes request and releases capacity");

    size_t const high_water = vj::net::net_libuv_transport_udp_send_high_water_impl();
    std::vector<std::uint8_t> full_datagram(high_water, 0x6b);
    vj::net::VjNetLibuvUdpSendHandle const full_send =
        vj::net::net_libuv_transport_send_udp_impl(
            endpoint, "127.0.0.1", peer_port, full_datagram.data(), full_datagram.size());
    CHECK(full_send != vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID &&
              vj::net::net_libuv_transport_udp_queued_send_bytes_impl(endpoint) == high_water,
          "libuv UDP send: endpoint admits exactly one high-water datagram");
    CHECK_EQ(vj::net::net_libuv_transport_send_udp_impl(
                 endpoint, "127.0.0.1", peer_port, &one, 1),
             vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
             "libuv UDP send: backpressure rejects bytes above high-water");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    std::vector<std::uint8_t> received_datagram(high_water);
    ssize_t const high_water_received = receive_udp_datagram(
        peer, received_datagram.data(), received_datagram.size());
    CHECK_EQ(high_water_received, static_cast<ssize_t>(high_water),
             "libuv UDP send: real peer receives full high-water datagram");
    CHECK(received_datagram == full_datagram,
          "libuv UDP send: high-water datagram preserves every byte");
    CHECK(vj::net::net_libuv_transport_udp_send_state_impl(full_send) ==
              vj::net::VjNetLibuvUdpSendState::Completed,
          "libuv UDP send: high-water request completes");

    vj::net::VjNetLibuvTransportHandle const closing_endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    vj::net::VjNetLibuvUdpSendHandle const closing_send =
        vj::net::net_libuv_transport_send_udp_impl(
            closing_endpoint, "127.0.0.1", peer_port, "cancel", 6);
    CHECK(closing_send != vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID &&
              vj::net::net_libuv_transport_close_impl(closing_endpoint),
          "libuv UDP send: close-with-send enters central close path");
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_udp_send_state_impl(closing_send) ==
              vj::net::VjNetLibuvUdpSendState::Cancelled,
          "libuv UDP send: close-with-send leaves Cancelled request tombstone");
    char cancelled_bytes[8]{};
    (void)receive_udp_datagram(peer, cancelled_bytes, sizeof(cancelled_bytes));

    vj::net::VjNetLibuvUdpSendHandle const shutdown_send =
        vj::net::net_libuv_transport_send_udp_impl(
            endpoint, "127.0.0.1", peer_port, "shutdown", 8);
    CHECK(shutdown_send != vj::net::VJ_NET_LIBUV_UDP_SEND_INVALID,
          "libuv UDP send: VM shutdown fixture owns a pending send");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv UDP send: VM owner begins shutdown with pending send");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv UDP send: VM shutdown drains send request and endpoint");
    if (peer >= 0) ::close(peer);
    vj_vm_destroy(vm);

    int native_peer_port = 0;
    int native_peer = open_udp_loopback_receiver(&native_peer_port);
    vj::net::VjNetLibuvTransportHandle const native_endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    vj::net::VjNetLibuvUdpSendHandle const native_send =
        vj::net::net_libuv_transport_send_udp_impl(
            native_endpoint, "127.0.0.1", native_peer_port, "native", 6);
    (void)vj_task_uv_run_once();
    char native_bytes[8]{};
    CHECK(native_peer >= 0 &&
              receive_udp_datagram(native_peer, native_bytes, sizeof(native_bytes)) == 6 &&
              std::memcmp(native_bytes, "native", 6) == 0 &&
              vj::net::net_libuv_transport_udp_send_state_impl(native_send) ==
                  vj::net::VjNetLibuvUdpSendState::Completed,
          "libuv UDP send: real native peer receives exact datagram");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv UDP send: native owner begins shutdown after send completion");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv UDP send: native shutdown drains endpoint and realm");
    if (native_peer >= 0) ::close(native_peer);

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after), "libuv UDP send: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv UDP send: every UDP and fixture handle closes once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv UDP send: every send request completes once");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv UDP send: close and shutdown never double-enter uv_close");
#endif
}

static void test_libuv_transport_udp_bounded_receive_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;
    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv UDP receive: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv UDP receive: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj::net::VjNetLibuvTransportHandle const endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    int const endpoint_port = vj::net::net_libuv_transport_udp_local_port_impl(endpoint);
    int peer_port = 0;
    int peer = open_udp_loopback_receiver(&peer_port);
    CHECK(endpoint != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              endpoint_port > 0 && peer >= 0,
          "libuv UDP receive: VM endpoint and real peer are ready");
    CHECK(vj::net::net_libuv_transport_udp_receive_state_impl(endpoint) ==
              vj::net::VjNetLibuvUdpReceiveState::Idle,
          "libuv UDP receive: bound endpoint starts Idle");
    CHECK(!vj::net::net_libuv_transport_start_udp_receive_impl(999999),
          "libuv UDP receive: unknown handle fails closed");
    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    CHECK(!vj::net::net_libuv_transport_start_udp_receive_impl(listener),
          "libuv UDP receive: TCP wrong-kind handle fails closed");
    CHECK(vj::net::net_libuv_transport_close_impl(listener),
          "libuv UDP receive: wrong-kind fixture closes normally");
    (void)vj_task_uv_pump();

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    bool worker_started = true;
    vj::net::VjNetLibuvUdpReceiveState worker_state =
        vj::net::VjNetLibuvUdpReceiveState::Idle;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_started = vj::net::net_libuv_transport_start_udp_receive_impl(endpoint);
        worker_state = vj::net::net_libuv_transport_udp_receive_state_impl(endpoint);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(!worker_started && worker_state == vj::net::VjNetLibuvUdpReceiveState::Invalid,
          "libuv UDP receive: non-owner VM thread cannot start or inspect receives");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj::net::net_libuv_transport_start_udp_receive_impl(endpoint),
          "libuv UDP receive: VM owner starts receive lifecycle");
    CHECK(!vj::net::net_libuv_transport_start_udp_receive_impl(endpoint),
          "libuv UDP receive: duplicate start is rejected");
    CHECK(send_udp_datagram(peer, endpoint_port, "ab", 2) &&
              send_udp_datagram(peer, endpoint_port, "cdef", 4),
          "libuv UDP receive: real peer sends two distinct datagrams");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    CHECK_EQ(vj::net::net_libuv_transport_udp_datagram_count_impl(endpoint),
             static_cast<size_t>(2),
             "libuv UDP receive: queue preserves two datagram boundaries");
    CHECK_EQ(vj::net::net_libuv_transport_udp_next_datagram_size_impl(endpoint),
             static_cast<size_t>(2),
             "libuv UDP receive: first datagram size is explicit");
    char too_small = '\0';
    char sender_host[64]{};
    int sender_port = 0;
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 endpoint, nullptr, 2, sender_host, sizeof(sender_host), &sender_port),
             static_cast<size_t>(0),
             "libuv UDP receive: null output fails without consuming data");
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 endpoint, sender_host, 2, sender_host, 1, &sender_port),
             static_cast<size_t>(0),
             "libuv UDP receive: short sender metadata buffer preserves datagram");
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 endpoint, &too_small, 1, sender_host, sizeof(sender_host), &sender_port),
             static_cast<size_t>(0),
             "libuv UDP receive: short output rejects without truncation");
    CHECK_EQ(vj::net::net_libuv_transport_udp_datagram_count_impl(endpoint),
             static_cast<size_t>(2),
             "libuv UDP receive: rejected copy does not consume datagram");
    char first[2]{};
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 endpoint, first, sizeof(first), sender_host, sizeof(sender_host), &sender_port),
             sizeof(first),
             "libuv UDP receive: owner copies first complete datagram");
    CHECK(std::memcmp(first, "ab", sizeof(first)) == 0 &&
              std::strcmp(sender_host, "127.0.0.1") == 0 && sender_port == peer_port,
          "libuv UDP receive: payload and sender metadata are exact");
    char second[4]{};
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 endpoint, second, sizeof(second), sender_host, sizeof(sender_host), &sender_port),
             sizeof(second),
             "libuv UDP receive: owner copies second complete datagram");
    CHECK(std::memcmp(second, "cdef", sizeof(second)) == 0 &&
              vj::net::net_libuv_transport_udp_datagram_count_impl(endpoint) == 0 &&
              vj::net::net_libuv_transport_udp_receive_state_impl(endpoint) ==
                  vj::net::VjNetLibuvUdpReceiveState::Receiving,
          "libuv UDP receive: datagram order survives independent copy-out");

    size_t const receive_high_water =
        vj::net::net_libuv_transport_udp_receive_high_water_impl();
    std::vector<std::uint8_t> boundary_datagram(8 * 1024, 0x42);
    bool boundary_sent = true;
    for (int index = 0; index < 8; ++index) {
        boundary_sent = send_udp_datagram(
            peer, endpoint_port, boundary_datagram.data(), boundary_datagram.size()) &&
            boundary_sent;
    }
    for (int index = 0; index < 8; ++index) (void)vj_task_uv_pump();
    CHECK(boundary_sent &&
              vj::net::net_libuv_transport_udp_datagram_count_impl(endpoint) == 8 &&
              vj::net::net_libuv_transport_udp_queued_receive_bytes_impl(endpoint) ==
                  receive_high_water,
          "libuv UDP receive: eight real datagrams fill exact queue high-water");
    std::vector<std::uint8_t> boundary_copy(boundary_datagram.size());
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 endpoint, boundary_copy.data(), boundary_copy.size(),
                 sender_host, sizeof(sender_host), &sender_port),
             boundary_copy.size(),
             "libuv UDP receive: consuming one whole datagram releases capacity");
    CHECK(boundary_copy == boundary_datagram &&
              send_udp_datagram(peer, endpoint_port, "resume", 6),
          "libuv UDP receive: released capacity re-arms real peer intake");
    (void)vj_task_uv_run_once();
    CHECK(vj::net::net_libuv_transport_udp_datagram_count_impl(endpoint) == 8 &&
              vj::net::net_libuv_transport_udp_queued_receive_bytes_impl(endpoint) ==
                  receive_high_water - boundary_datagram.size() + 6,
          "libuv UDP receive: resumed callback appends one complete datagram");
    while (vj::net::net_libuv_transport_udp_datagram_count_impl(endpoint) > 0) {
        (void)vj::net::net_libuv_transport_udp_receive_copy_impl(
            endpoint, boundary_copy.data(), boundary_copy.size(),
            sender_host, sizeof(sender_host), &sender_port);
    }

    vj::net::VjNetLibuvTransportHandle const truncated_endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    int const truncated_port =
        vj::net::net_libuv_transport_udp_local_port_impl(truncated_endpoint);
    std::vector<std::uint8_t> oversized(8 * 1024 + 1, 0x7a);
    CHECK(vj::net::net_libuv_transport_start_udp_receive_impl(truncated_endpoint) &&
              send_udp_datagram(peer, truncated_port, oversized.data(), oversized.size()),
          "libuv UDP receive: real peer sends one over-limit datagram");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_udp_receive_state_impl(truncated_endpoint) ==
              vj::net::VjNetLibuvUdpReceiveState::Failed &&
              vj::net::net_libuv_transport_udp_datagram_count_impl(truncated_endpoint) == 0,
          "libuv UDP receive: UV_UDP_PARTIAL fails closed without truncated data");

    vj::net::VjNetLibuvTransportHandle const closing_endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    CHECK(vj::net::net_libuv_transport_start_udp_receive_impl(closing_endpoint) &&
              vj::net::net_libuv_transport_close_impl(closing_endpoint),
          "libuv UDP receive: close-during-receive stops before central close");
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_udp_receive_state_impl(closing_endpoint) ==
              vj::net::VjNetLibuvUdpReceiveState::Closed,
          "libuv UDP receive: close-during-receive leaves Closed tombstone");

    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv UDP receive: VM owner begins shutdown with active receive");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv UDP receive: VM shutdown drains active receive and endpoints");
    if (peer >= 0) ::close(peer);
    vj_vm_destroy(vm);

    int native_peer_port = 0;
    int native_peer = open_udp_loopback_receiver(&native_peer_port);
    vj::net::VjNetLibuvTransportHandle const native_endpoint =
        vj::net::net_libuv_transport_bind_udp_impl("127.0.0.1", 0);
    int const native_endpoint_port =
        vj::net::net_libuv_transport_udp_local_port_impl(native_endpoint);
    CHECK(vj::net::net_libuv_transport_start_udp_receive_impl(native_endpoint) &&
              send_udp_datagram(native_peer, native_endpoint_port, "native", 6),
          "libuv UDP receive: native owner starts with real sender");
    (void)vj_task_uv_run_once();
    char native_payload[6]{};
    char native_sender[64]{};
    int native_sender_port = 0;
    CHECK_EQ(vj::net::net_libuv_transport_udp_receive_copy_impl(
                 native_endpoint, native_payload, sizeof(native_payload),
                 native_sender, sizeof(native_sender), &native_sender_port),
             sizeof(native_payload),
             "libuv UDP receive: native owner copies real datagram");
    CHECK(std::memcmp(native_payload, "native", sizeof(native_payload)) == 0 &&
              std::strcmp(native_sender, "127.0.0.1") == 0 &&
              native_sender_port == native_peer_port,
          "libuv UDP receive: native payload and sender metadata are exact");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv UDP receive: native owner begins shutdown with receive active");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv UDP receive: native shutdown drains endpoint and realm");
    if (native_peer >= 0) ::close(native_peer);

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after), "libuv UDP receive: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv UDP receive: every UDP and fixture handle closes once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv UDP receive: receive lifecycle creates no request imbalance");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv UDP receive: close, truncation, and shutdown never double-close");
#endif
}

static vj::net::VjNetLibuvDnsState wait_for_dns(
    vj::net::VjNetLibuvDnsHandle handle) {
    for (int attempt = 0; attempt < 32; ++attempt) {
        vj::net::VjNetLibuvDnsState const state =
            vj::net::net_libuv_transport_dns_state_impl(handle);
        if (state != vj::net::VjNetLibuvDnsState::Pending) return state;
        (void)vj_task_uv_run_once();
    }
    return vj::net::net_libuv_transport_dns_state_impl(handle);
}

static void test_libuv_transport_dns_lifecycle() {
    if (!vj_task_uv_available()) return;
    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before), "libuv DNS: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv DNS: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK_EQ(vj::net::net_libuv_transport_resolve_dns_impl(nullptr),
             vj::net::VJ_NET_LIBUV_DNS_INVALID,
             "libuv DNS: null hostname fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_resolve_dns_impl(""),
             vj::net::VJ_NET_LIBUV_DNS_INVALID,
             "libuv DNS: empty hostname fails closed");
    std::string too_long_hostname(254, 'a');
    CHECK_EQ(vj::net::net_libuv_transport_resolve_dns_impl(too_long_hostname.c_str()),
             vj::net::VJ_NET_LIBUV_DNS_INVALID,
             "libuv DNS: over-limit hostname fails before submission");

    vj::net::VjNetLibuvDnsHandle const numeric =
        vj::net::net_libuv_transport_resolve_dns_impl("127.0.0.1");
    CHECK(numeric != vj::net::VJ_NET_LIBUV_DNS_INVALID &&
              vj::net::net_libuv_transport_dns_state_impl(numeric) ==
                  vj::net::VjNetLibuvDnsState::Pending,
          "libuv DNS: VM owner submits numeric resolution");
    CHECK(wait_for_dns(numeric) == vj::net::VjNetLibuvDnsState::Completed &&
              vj::net::net_libuv_transport_dns_address_count_impl(numeric) >= 1,
          "libuv DNS: numeric resolver completes with addresses");
    char too_small[4]{};
    CHECK_EQ(vj::net::net_libuv_transport_dns_address_copy_impl(
                 numeric, 0, too_small, sizeof(too_small)),
             static_cast<size_t>(0),
             "libuv DNS: short address output fails without truncation");
    char numeric_address[64]{};
    CHECK_EQ(vj::net::net_libuv_transport_dns_address_copy_impl(
                 numeric, 0, numeric_address, sizeof(numeric_address)),
             std::strlen("127.0.0.1"),
             "libuv DNS: owner copies complete numeric address");
    CHECK(std::strcmp(numeric_address, "127.0.0.1") == 0,
          "libuv DNS: numeric address bytes are exact");

    vj::net::VjNetLibuvDnsHandle const localhost =
        vj::net::net_libuv_transport_resolve_dns_impl("localhost");
    CHECK(wait_for_dns(localhost) == vj::net::VjNetLibuvDnsState::Completed &&
              vj::net::net_libuv_transport_dns_address_count_impl(localhost) >= 1,
          "libuv DNS: localhost resolves through real system resolver");
    vj::net::VjNetLibuvDnsHandle const missing =
        vj::net::net_libuv_transport_resolve_dns_impl("vj-missing.invalid");
    CHECK(wait_for_dns(missing) == vj::net::VjNetLibuvDnsState::Failed &&
              vj::net::net_libuv_transport_dns_error_impl(missing) < 0 &&
              vj::net::net_libuv_transport_dns_address_count_impl(missing) == 0,
          "libuv DNS: reserved nonexistent host fails with resolver error");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvDnsHandle worker_dns = 1;
    vj::net::VjNetLibuvDnsState worker_state = vj::net::VjNetLibuvDnsState::Pending;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_dns = vj::net::net_libuv_transport_resolve_dns_impl("localhost");
        worker_state = vj::net::net_libuv_transport_dns_state_impl(numeric);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(worker_dns == vj::net::VJ_NET_LIBUV_DNS_INVALID &&
              worker_state == vj::net::VjNetLibuvDnsState::Invalid,
          "libuv DNS: non-owner VM thread cannot submit or inspect DNS");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj::net::VjNetLibuvDnsHandle const cancelled =
        vj::net::net_libuv_transport_resolve_dns_impl("localhost");
    CHECK(cancelled != vj::net::VJ_NET_LIBUV_DNS_INVALID &&
              vj::net::net_libuv_transport_cancel_dns_impl(cancelled),
          "libuv DNS: owner cancels pending request");
    CHECK(wait_for_dns(cancelled) == vj::net::VjNetLibuvDnsState::Cancelled,
          "libuv DNS: cancellation callback leaves Cancelled tombstone");

    vj::net::VjNetLibuvDnsHandle const shutdown_dns =
        vj::net::net_libuv_transport_resolve_dns_impl("localhost");
    CHECK(shutdown_dns != vj::net::VJ_NET_LIBUV_DNS_INVALID,
          "libuv DNS: VM shutdown fixture owns pending request");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv DNS: VM owner begins shutdown with pending request");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv DNS: VM shutdown drains DNS request and realm");
    vj_vm_destroy(vm);

    vj::net::VjNetLibuvDnsHandle const native_dns =
        vj::net::net_libuv_transport_resolve_dns_impl("127.0.0.1");
    CHECK(wait_for_dns(native_dns) == vj::net::VjNetLibuvDnsState::Completed,
          "libuv DNS: native owner resolves through real system resolver");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv DNS: native owner begins shutdown after resolution");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv DNS: native shutdown drains realm");

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after), "libuv DNS: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv DNS: internal realm handles close once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv DNS: every resolver request completes once");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv DNS: resolver cleanup never double-closes handles");
}

static void test_libuv_http_client_request_preparation() {
    auto run_case = [](const char* owner) {
        vj::net::VjNetLibuvHttpClientRequest request;
        vj::net::VjNetLibuvHttpClientError error =
            vj::net::VjNetLibuvHttpClientError::SerializationFailed;
        CHECK(vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "http://example.test?x=1#private", "X-Trace: alpha\r\n", "",
                  &request, &error),
              owner);
        CHECK(error == vj::net::VjNetLibuvHttpClientError::None &&
                  request.scheme == "http" && request.host == "example.test" &&
                  request.port == 80 && request.target == "/?x=1" && !request.tls,
              "libuv HTTP client prepare: URL parts and fragment privacy are exact");
        CHECK(request.headers.size() == 1 && request.headers.front().name == "x-trace" &&
                  request.headers.front().value == "alpha",
              "libuv HTTP client prepare: custom headers are copied and normalized");
        CHECK(request.wire ==
                  "GET /?x=1 HTTP/1.1\r\nhost: example.test\r\nx-trace: alpha\r\n"
                  "content-length: 0\r\nconnection: close\r\n\r\n",
              "libuv HTTP client prepare: GET wire image is canonical");

        CHECK(vj::net::net_libuv_http_client_prepare_impl(
                  "PURGE", "https://[::1]:8443/cache", "Content-Type: text/plain\r\n",
                  "payload", &request, &error) &&
                  request.method == "PURGE" && request.tls && request.host == "::1" &&
                  request.port == 8443 && request.target == "/cache" &&
                  request.body == "payload",
              "libuv HTTP client prepare: valid custom method HTTPS and body survive");
        vj::net::VjHttpRequestHeadParser parser;
        CHECK(parser.feed(request.wire.data(), request.wire.size()) ==
                  vj::net::VjHttpParseState::Complete &&
                  parser.head().method == "PURGE" && parser.head().target == "/cache" &&
                  parser.head().content_length == 7 && parser.remainder() == "payload",
              "libuv HTTP client prepare: B03 parser accepts exact serialized request");

        request.method = "sentinel";
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "", "http://example.test/", "", "", &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidMethod &&
                  request.method == "sentinel",
              "libuv HTTP client prepare: empty method fails without partial state");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET bad", "http://example.test/", "", "", &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidMethod,
              "libuv HTTP client prepare: non-token method fails closed");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "ftp://example.test/", "", "", &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::UnsupportedScheme,
              "libuv HTTP client prepare: unsupported scheme fails closed");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "http://user@example.test/", "", "", &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidUrl,
              "libuv HTTP client prepare: URL credentials are rejected");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "http://example.test:0/", "", "", &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidPort,
              "libuv HTTP client prepare: invalid port fails closed");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "http://example.test/", "X-Bad: one\nInjected: two\r\n", "",
                  &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidHeaders,
              "libuv HTTP client prepare: bare-LF header injection is rejected");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "http://example.test/", "Host: attacker.test\r\n", "",
                  &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidHeaders,
              "libuv HTTP client prepare: caller cannot replace authority framing");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "POST", "http://example.test/", "",
                  std::string(vj::net::VJ_HTTP_MAX_BODY_BYTES + 1, 'x'),
                  &request, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::BodyTooLarge,
              "libuv HTTP client prepare: oversized body fails before transport admission");
        CHECK(!vj::net::net_libuv_http_client_prepare_impl(
                  "GET", "http://example.test/", "", "", nullptr, &error) &&
                  error == vj::net::VjNetLibuvHttpClientError::InvalidArgument,
              "libuv HTTP client prepare: null output fails closed");
    };

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv HTTP client prepare: VM created");
    if (!vm) return;
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    run_case("libuv HTTP client prepare: VM owner prepares request model");
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);

    run_case("libuv HTTP client prepare: native owner prepares request model");
}

static void test_libuv_http_client_execute() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    auto run_case = [](bool vm_case) {
        const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
        VjVM* vm = vm_case ? vj::vm::createWithConfigCpp20(&cfg) : nullptr;
        CHECK(!vm_case || vm != nullptr,
              "libuv HTTP client execute: VM owner is created");
        if (vm_case && !vm) return;
        VjVM* previous_vm = vm_case ? vj::vm::vj_vm_native_enter_impl(vm) : nullptr;

        auto run_fixture = [](std::string_view response,
                              vj::net::VjNetLibuvHttpClientResult* result) {
            int port = 0;
            int const listener = open_loopback_listener(&port);
            CHECK(listener >= 0, "libuv HTTP client execute: loopback fixture binds");
            if (listener < 0) return;
            std::thread peer([listener, response]() {
                int const fd = ::accept(listener, nullptr, nullptr);
                if (fd < 0) return;
                char request[4096]{};
                (void)::recv(fd, request, sizeof(request), 0);
                (void)send_all_bytes(fd, response);
                ::close(fd);
            });

            vj::net::VjNetLibuvHttpClientRequest request;
            vj::net::VjNetLibuvHttpClientError error =
                vj::net::VjNetLibuvHttpClientError::SerializationFailed;
            bool const prepared = vj::net::net_libuv_http_client_prepare_impl(
                "GET", "http://127.0.0.1:" + std::to_string(port) + "/execute",
                "X-Test: execute\r\n", "", &request, &error);
            CHECK(prepared && error == vj::net::VjNetLibuvHttpClientError::None,
                  "libuv HTTP client execute: request is prepared");
            request.timeout_ms = 1000;
            if (prepared) {
                CHECK(vj::net::net_libuv_http_client_execute_impl(request, result),
                      "libuv HTTP client execute: owner loop reaches terminal result");
            }
            peer.join();
            ::close(listener);
        };

        vj::net::VjNetLibuvHttpClientResult success;
        run_fixture("HTTP/1.1 200 OK\r\nContent-Length: 5\r\nX-Result: yes\r\n\r\nhello",
                    &success);
        CHECK(success.complete && !success.transport_failed && success.status_code == 200 &&
                  success.status_text == "OK" && success.body == "hello" &&
                  success.headers.size() == 2 &&
                  success.error == vj::net::VjNetLibuvHttpClientError::None,
              "libuv HTTP client execute: VM/native result preserves status headers and body");

        vj::net::VjNetLibuvHttpClientResult malformed;
        run_fixture("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhe", &malformed);
        CHECK(malformed.complete && malformed.transport_failed && malformed.status_code == 0 &&
                  malformed.error == vj::net::VjNetLibuvHttpClientError::ResponseBodyEof,
              "libuv HTTP client execute: truncated response is a transport error");
        CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                 "libuv HTTP client execute: terminal records are released");

        if (vm_case) {
            CHECK(vj_task_uv_begin_shutdown_vm(vm),
                  "libuv HTTP client execute: VM owner begins shutdown");
            vj_task_uv_cleanup_vm(vm);
            vj::vm::vj_vm_native_leave_impl(previous_vm);
            vj_vm_destroy(vm);
        } else {
            CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
                  "libuv HTTP client execute: native owner begins shutdown");
            vj_task_uv_cleanup();
        }
    };

    run_case(true);
    run_case(false);
#endif
}

static void test_libuv_http_client_public_facade() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    auto run_case = [](bool vm_case) {
        const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
        VjVM* vm = vm_case ? vj::vm::createWithConfigCpp20(&cfg) : nullptr;
        CHECK(!vm_case || vm != nullptr,
              "libuv HTTP client public facade: VM owner is created");
        if (vm_case && !vm) return;
        VjVM* previous_vm = vm_case ? vj::vm::vj_vm_native_enter_impl(vm) : nullptr;

        std::string request;
        {
            int fixture_port = 0;
            int listener = open_loopback_listener(&fixture_port);
            CHECK(listener >= 0, "libuv HTTP client public facade: GET fixture binds");
            if (listener >= 0) {
                std::thread peer([listener]() {
                    int const fd = ::accept(listener, nullptr, nullptr);
                    if (fd < 0) return;
                    char request_bytes[4096]{};
                    (void)::recv(fd, request_bytes, sizeof(request_bytes), 0);
                    (void)send_all_bytes(
                        fd, "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello");
                    ::close(fd);
                });
                int status = 0;
                char* const body = vj_backend_http_get(
                    ("http://127.0.0.1:" + std::to_string(fixture_port) + "/get").c_str(),
                    &status);
                CHECK(body && status == 200 && std::string(body) == "hello",
                      "libuv HTTP client public facade: GET returns libuv body and status");
                vj_heap_free(body);
                peer.join();
                ::close(listener);
            }
        }

        {
            int fixture_port = 0;
            int listener = open_loopback_listener(&fixture_port);
            CHECK(listener >= 0, "libuv HTTP client public facade: POST fixture binds");
            if (listener >= 0) {
                std::thread peer([listener, &request]() {
                    int const fd = ::accept(listener, nullptr, nullptr);
                    if (fd < 0) return;
                    char request_bytes[4096]{};
                    ssize_t const received = ::recv(fd, request_bytes, sizeof(request_bytes) - 1, 0);
                    if (received > 0) request.assign(request_bytes, static_cast<size_t>(received));
                    (void)send_all_bytes(
                        fd, "HTTP/1.1 201 Created\r\nContent-Length: 8\r\n\r\naccepted");
                    ::close(fd);
                });
                int status = 0;
                char* const body = vj_backend_http_post(
                    ("http://127.0.0.1:" + std::to_string(fixture_port) + "/post").c_str(),
                    "payload", "text/plain", &status);
                CHECK(body && status == 201 && std::string(body) == "accepted" &&
                          request.find("content-type: text/plain\r\n") != std::string::npos,
                      "libuv HTTP client public facade: POST preserves status body and headers");
                vj_heap_free(body);
                peer.join();
                ::close(listener);
            }
        }

        {
            int fixture_port = 0;
            int listener = open_loopback_listener(&fixture_port);
            CHECK(listener >= 0, "libuv HTTP client public facade: redirect fixture binds");
            if (listener >= 0) {
                std::thread peer([listener]() {
                    const char* responses[] = {
                        "HTTP/1.1 302 Found\r\nContent-Length: 0\r\nLocation: /final\r\n\r\n",
                        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nfinal",
                    };
                    for (const char* response : responses) {
                        int const fd = ::accept(listener, nullptr, nullptr);
                        if (fd < 0) return;
                        char request_bytes[4096]{};
                        (void)::recv(fd, request_bytes, sizeof(request_bytes), 0);
                        (void)send_all_bytes(fd, response);
                        ::close(fd);
                    }
                });
                int status = 0;
                char* const body = vj_backend_http_request(
                    "GET", ("http://127.0.0.1:" + std::to_string(fixture_port) + "/start").c_str(),
                    "", "", &status);
                CHECK(body && status == 200 && std::string(body) == "final",
                      "libuv HTTP client public facade: redirect reaches final body");
                vj_heap_free(body);
                peer.join();
                ::close(listener);
            }
        }

        std::string oversized(vj::net::VJ_HTTP_MAX_BODY_BYTES + 1, 'x');
        int status = 7;
        char* const rejected = vj_backend_http_request(
            "POST", "http://127.0.0.1/oversized", oversized.c_str(), "", &status);
        char* const error = vj_backend_http_last_error();
        CHECK(!rejected && status == 0 && error &&
                  std::string(error).find("request body is too large") != std::string::npos,
              "libuv HTTP client public facade: body limit fails before transport");
        vj_heap_free(rejected);
        vj_heap_free(error);
        CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                 "libuv HTTP client public facade: VM/native calls release terminal records");

        if (vm_case) {
            CHECK(vj_task_uv_begin_shutdown_vm(vm),
                  "libuv HTTP client public facade: VM owner begins shutdown");
            vj_task_uv_cleanup_vm(vm);
            vj::vm::vj_vm_native_leave_impl(previous_vm);
            vj_vm_destroy(vm);
        } else {
            CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
                  "libuv HTTP client public facade: native owner begins shutdown");
            vj_task_uv_cleanup();
        }
    };

    run_case(true);
    run_case(false);
#endif
}

static void test_libuv_http_client_redirect_policy() {
    auto run_case = [](const char* owner) {
        vj::net::VjNetLibuvHttpClientRequest request;
        vj::net::VjNetLibuvHttpClientError error =
            vj::net::VjNetLibuvHttpClientError::SerializationFailed;
        CHECK(vj::net::net_libuv_http_client_prepare_impl(
                  "POST", "http://example.test/base/item", "X-Trace: alpha\r\n",
                  "payload", &request, &error),
              owner);

        vj::net::VjHttpResponseHead redirect;
        redirect.status_code = 302;
        redirect.headers.push_back({"location", "/next"});
        vj::net::VjNetLibuvHttpClientRequest successor;
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Follow &&
                  error == vj::net::VjNetLibuvHttpClientError::None &&
                  successor.redirect_count == 1 && successor.method == "POST" &&
                  successor.target == "/next" && successor.body == "payload" &&
                  successor.wire.find("POST /next HTTP/1.1\r\n") == 0,
              "libuv HTTP client redirect: 302 follows root-relative Location preserving body");

        redirect.status_code = 303;
        redirect.headers.front().value = "next";
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Follow &&
                  successor.method == "GET" && successor.body.empty() &&
                  successor.target == "/base/next" &&
                  successor.wire.find("GET /base/next HTTP/1.1\r\n") == 0,
              "libuv HTTP client redirect: 303 resolves relative Location and rewrites to GET");

        redirect.status_code = 200;
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::NotRedirect &&
                  error == vj::net::VjNetLibuvHttpClientError::None,
              "libuv HTTP client redirect: non-redirect response is returned normally");

        redirect.status_code = 302;
        redirect.headers.clear();
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Rejected &&
                  error == vj::net::VjNetLibuvHttpClientError::RedirectMissingLocation,
              "libuv HTTP client redirect: missing Location fails closed");

        redirect.headers.push_back({"location", "http://"});
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Rejected &&
                  error == vj::net::VjNetLibuvHttpClientError::RedirectInvalidLocation,
              "libuv HTTP client redirect: malformed Location fails closed");

        redirect.headers.front().value = "https://example.test/secure";
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Rejected &&
                  error == vj::net::VjNetLibuvHttpClientError::RedirectCrossScheme,
              "libuv HTTP client redirect: cross-scheme Location fails closed");

        request.redirect_count = request.redirect_limit;
        redirect.headers.front().value = "/loop";
        CHECK(vj::net::net_libuv_http_client_redirect_impl(
                  request, redirect, &successor, &error) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Rejected &&
                  error == vj::net::VjNetLibuvHttpClientError::RedirectLimitExceeded,
              "libuv HTTP client redirect: redirect limit fails closed");
    };

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv HTTP client redirect: VM created");
    if (!vm) return;
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    run_case("libuv HTTP client redirect: VM owner applies policy");
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    run_case("libuv HTTP client redirect: native owner applies policy");
}

static void test_libuv_http_client_connect_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    auto run_case = [](bool vm_case) {
        const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
        VjVM* vm = vm_case ? vj::vm::createWithConfigCpp20(&cfg) : nullptr;
        CHECK(!vm_case || vm != nullptr,
              "libuv HTTP client connect: VM owner is created");
        if (vm_case && !vm) return;
        VjVM* previous_vm = vm_case ? vj::vm::vj_vm_native_enter_impl(vm) : nullptr;
        CHECK(!vm_case || vj_vm_current() == vm,
              "libuv HTTP client connect: VM native context is installed");

        auto prepare = [](std::string const& url,
                          vj::net::VjNetLibuvHttpClientRequest* output) {
            vj::net::VjNetLibuvHttpClientError error =
                vj::net::VjNetLibuvHttpClientError::SerializationFailed;
            bool const result = vj::net::net_libuv_http_client_prepare_impl(
                "GET", url, "", "", output, &error);
            CHECK(result && error == vj::net::VjNetLibuvHttpClientError::None,
                  "libuv HTTP client connect: prepared plaintext request");
            return result;
        };

        auto const listener =
            vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
        CHECK(!vm_case || vj_vm_current() == vm,
              "libuv HTTP client connect: listener preserves VM native context");
        int const port = vj::net::net_libuv_transport_local_port_impl(listener);
        CHECK(!vm_case || vj_vm_current() == vm,
              "libuv HTTP client connect: port query preserves VM native context");
        CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
              "libuv HTTP client connect: real loopback listener is live");
        vj::net::VjNetLibuvHttpClientRequest request;
        if (listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
            prepare("http://127.0.0.1:" + std::to_string(port) + "/", &request)) {
            CHECK(request.scheme == "http" && request.host == "127.0.0.1" &&
                      request.port == port && !request.tls,
                  "libuv HTTP client connect: prepared request selects plaintext loopback");
            CHECK(vj_task_uv_has_open_owner_realm() &&
                      vj::net::net_libuv_transport_current_realm_open_impl(),
                  "libuv HTTP client connect: owner realm remains open before client admission");
            auto const client =
                vj::net::net_libuv_http_client_start_connect_impl(request);
            CHECK(client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID,
                  "libuv HTTP client connect: client enters DNS state");
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Resolving,
                  "libuv HTTP client connect: initial state is Resolving");
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            for (int turn = 0; turn < 256; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_connect_impl(client);
                if (accepted == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                    accepted = vj::net::net_libuv_transport_accept_tcp_impl(listener);
                }
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Connected &&
                    accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) break;
                std::this_thread::yield();
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client connect: DNS and real TCP loopback connect complete");
            CHECK(accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
                  "libuv HTTP client connect: listener accepted the real peer");
            CHECK(vj::net::net_libuv_http_client_process_connect_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client connect: terminal Connected is stable on repeat");
            CHECK(vj::net::net_libuv_http_client_cancel_connect_impl(client),
                  "libuv HTTP client connect: connected request cancellation closes TCP");
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Cancelled,
                  "libuv HTTP client connect: cancellation is terminal");
            vj::net::VjNetLibuvHttpClientResult cancelled_result;
            CHECK(vj::net::net_libuv_http_client_result_impl(client, &cancelled_result) &&
                      cancelled_result.complete && cancelled_result.transport_failed &&
                      cancelled_result.error == vj::net::VjNetLibuvHttpClientError::Cancelled,
                  "libuv HTTP client connect: cancellation converts to transport result");
            CHECK(!vj::net::net_libuv_http_client_cancel_connect_impl(client),
                  "libuv HTTP client connect: duplicate cancellation is rejected");
            if (accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                      "libuv HTTP client connect: accepted peer closes explicitly");
            }
        }
        if (listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
            CHECK(vj::net::net_libuv_transport_close_impl(listener),
                  "libuv HTTP client connect: listener closes explicitly");
        }
        for (int turn = 0; turn < 64; ++turn) (void)vj_task_uv_pump();

        vj::net::VjNetLibuvHttpClientRequest dns_request;
        if (prepare("http://vj-missing.invalid/", &dns_request)) {
            auto const failed =
                vj::net::net_libuv_http_client_start_connect_impl(dns_request);
            for (int turn = 0; turn < 2000; ++turn) {
                auto const state =
                    vj::net::net_libuv_http_client_process_connect_impl(failed);
                if (state != vj::net::VjNetLibuvHttpClientConnectState::Resolving) break;
                (void)vj_task_uv_pump();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            auto const failed_state =
                vj::net::net_libuv_http_client_connect_state_impl(failed);
            auto const failed_error =
                vj::net::net_libuv_http_client_connect_error_impl(failed);
            CHECK(failed_state == vj::net::VjNetLibuvHttpClientConnectState::Failed,
                  "libuv HTTP client connect: reserved DNS failure reaches Failed");
            CHECK(failed_error == vj::net::VjNetLibuvHttpClientError::DnsFailed,
                  "libuv HTTP client connect: reserved DNS failure maps to DnsFailed");
        }

        int refused_port = 0;
        int refused_fixture = open_loopback_listener(&refused_port);
        CHECK(refused_fixture >= 0, "libuv HTTP client connect: refused-port fixture binds");
        if (refused_fixture >= 0) ::close(refused_fixture);
        vj::net::VjNetLibuvHttpClientRequest refused_request;
        if (prepare("http://127.0.0.1:" + std::to_string(refused_port) + "/",
                    &refused_request)) {
            auto const refused =
                vj::net::net_libuv_http_client_start_connect_impl(refused_request);
            for (int turn = 0; turn < 256; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_connect_impl(refused);
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(refused) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(refused) ==
                          vj::net::VjNetLibuvHttpClientError::ConnectFailed,
                  "libuv HTTP client connect: refused TCP connection is terminal");
        }

        vj::net::VjNetLibuvHttpClientRequest cancel_request;
        if (prepare("http://localhost/", &cancel_request)) {
            auto const cancelled =
                vj::net::net_libuv_http_client_start_connect_impl(cancel_request);
            CHECK(vj::net::net_libuv_http_client_cancel_connect_impl(cancelled),
                  "libuv HTTP client connect: pending DNS cancellation succeeds");
            for (int turn = 0; turn < 64; ++turn) (void)vj_task_uv_pump();
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(cancelled) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Cancelled,
                  "libuv HTTP client connect: pending DNS remains cancelled after callback");
        }

        vj::net::VjNetLibuvHttpClientRequest shutdown_request;
        if (prepare("http://localhost/", &shutdown_request)) {
            auto const pending =
                vj::net::net_libuv_http_client_start_connect_impl(shutdown_request);
            CHECK(pending != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID,
                  "libuv HTTP client connect: shutdown fixture owns pending request");
        }
        if (vm_case) {
            CHECK(vj_task_uv_begin_shutdown_vm(vm),
                  "libuv HTTP client connect: VM owner begins shutdown");
            vj_task_uv_cleanup_vm(vm);
            vj::vm::vj_vm_native_leave_impl(previous_vm);
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client connect: VM cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client connect: VM cleanup drains client realm");
            vj_vm_destroy(vm);
        } else {
            CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
                  "libuv HTTP client connect: native owner begins shutdown");
            vj_task_uv_cleanup();
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client connect: native cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client connect: native cleanup drains client realm");
        }
    };

    run_case(true);
    run_case(false);
#endif
}

static void test_libuv_http_client_write_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    auto run_case = [](bool vm_case) {
        const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
        VjVM* vm = vm_case ? vj::vm::createWithConfigCpp20(&cfg) : nullptr;
        CHECK(!vm_case || vm != nullptr,
              "libuv HTTP client write: VM owner is created");
        if (vm_case && !vm) return;
        VjVM* previous_vm = vm_case ? vj::vm::vj_vm_native_enter_impl(vm) : nullptr;

        auto prepare = [](std::string const& url, std::string const& body,
                          vj::net::VjNetLibuvHttpClientRequest* output) {
            vj::net::VjNetLibuvHttpClientError error =
                vj::net::VjNetLibuvHttpClientError::SerializationFailed;
            bool const result = vj::net::net_libuv_http_client_prepare_impl(
                "POST", url, "content-type: text/plain\r\n", body, output, &error);
            CHECK(result && error == vj::net::VjNetLibuvHttpClientError::None,
                  "libuv HTTP client write: prepared owned request wire");
            return result;
        };

        auto const listener =
            vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
        int const port = vj::net::net_libuv_transport_local_port_impl(listener);
        CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
              "libuv HTTP client write: loopback listener is live");

        auto connect = [&](vj::net::VjNetLibuvHttpClientRequest const& request,
                           vj::net::VjNetLibuvTransportHandle* accepted) {
            auto const client =
                vj::net::net_libuv_http_client_start_connect_impl(request);
            CHECK(client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID,
                  "libuv HTTP client write: client enters connect lifecycle");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_connect_impl(client);
                if (*accepted == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                    *accepted = vj::net::net_libuv_transport_accept_tcp_impl(listener);
                }
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Connected &&
                    *accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Connected &&
                      *accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
                  "libuv HTTP client write: loopback client is Connected with peer");
            return client;
        };

        vj::net::VjNetLibuvHttpClientRequest request;
        if (listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
            prepare("http://127.0.0.1:" + std::to_string(port) + "/items", "alpha", &request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client =
                vj::net::net_libuv_http_client_start_connect_impl(request);
            CHECK(!vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client write: write before Connected fails closed");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_connect_impl(client);
                if (accepted == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                    accepted = vj::net::net_libuv_transport_accept_tcp_impl(listener);
                }
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Connected &&
                    accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_transport_start_read_impl(accepted),
                  "libuv HTTP client write: peer starts bounded read");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client write: Connected request submits one wire write");
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Writing,
                  "libuv HTTP client write: submission enters Writing");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Written &&
                    vj::net::net_libuv_transport_read_available_impl(accepted) >=
                        request.wire.size()) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            std::vector<char> received(request.wire.size());
            CHECK(vj::net::net_libuv_http_client_process_write_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Written,
                  "libuv HTTP client write: write callback reaches Written");
            CHECK(vj::net::net_libuv_transport_read_copy_impl(
                      accepted, received.data(), received.size()) == request.wire.size() &&
                      std::string(received.begin(), received.end()) == request.wire,
                  "libuv HTTP client write: real peer receives exact serialized wire");
            CHECK(!vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client write: duplicate submission is rejected");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client write: successful peer closes explicitly");
        }

        std::string const oversized_body(
            vj::net::net_libuv_transport_write_high_water_impl(), 'b');
        vj::net::VjNetLibuvHttpClientRequest oversized_request;
        if (prepare("http://127.0.0.1:" + std::to_string(port) + "/large",
                    oversized_body, &oversized_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(oversized_request, &accepted);
            CHECK(!vj::net::net_libuv_http_client_start_write_impl(client) &&
                      vj::net::net_libuv_http_client_connect_state_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::WriteTooLarge,
                  "libuv HTTP client write: over-limit wire fails before B02 admission");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client write: over-limit peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest cancel_request;
        if (prepare("http://127.0.0.1:" + std::to_string(port) + "/cancel", "cancel",
                    &cancel_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(cancel_request, &accepted);
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client) &&
                      vj::net::net_libuv_http_client_cancel_connect_impl(client),
                  "libuv HTTP client write: pending write cancellation closes TCP");
            CHECK(vj::net::net_libuv_http_client_process_write_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Cancelled,
                  "libuv HTTP client write: cancellation is terminal");
            CHECK(!vj::net::net_libuv_http_client_cancel_connect_impl(client),
                  "libuv HTTP client write: duplicate cancellation is rejected");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client write: cancelled peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest shutdown_request;
        if (prepare("http://127.0.0.1:" + std::to_string(port) + "/shutdown", "shutdown",
                    &shutdown_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(shutdown_request, &accepted);
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client write: shutdown fixture has an admitted write");
        }
        CHECK(vj::net::net_libuv_transport_close_impl(listener),
              "libuv HTTP client write: listener enters central close path");
        for (int turn = 0; turn < 64; ++turn) (void)vj_task_uv_pump();
        if (vm_case) {
            CHECK(vj_task_uv_begin_shutdown_vm(vm),
                  "libuv HTTP client write: VM owner begins shutdown");
            vj_task_uv_cleanup_vm(vm);
            vj::vm::vj_vm_native_leave_impl(previous_vm);
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client write: VM cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client write: VM cleanup drains client realm");
            vj_vm_destroy(vm);
        } else {
            CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
                  "libuv HTTP client write: native owner begins shutdown");
            vj_task_uv_cleanup();
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client write: native cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client write: native cleanup drains client realm");
        }
    };

    run_case(true);
    run_case(false);
#endif
}

static void test_libuv_http_client_response_head_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    auto run_case = [](bool vm_case) {
        const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
        VjVM* vm = vm_case ? vj::vm::createWithConfigCpp20(&cfg) : nullptr;
        CHECK(!vm_case || vm != nullptr,
              "libuv HTTP client response: VM owner is created");
        if (vm_case && !vm) return;
        VjVM* previous_vm = vm_case ? vj::vm::vj_vm_native_enter_impl(vm) : nullptr;
        auto prepare = [](std::string const& url,
                          vj::net::VjNetLibuvHttpClientRequest* output) {
            vj::net::VjNetLibuvHttpClientError error =
                vj::net::VjNetLibuvHttpClientError::SerializationFailed;
            bool const result = vj::net::net_libuv_http_client_prepare_impl(
                "GET", url, "", "", output, &error);
            CHECK(result && error == vj::net::VjNetLibuvHttpClientError::None,
                  "libuv HTTP client response: prepared request");
            return result;
        };
        auto const listener =
            vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
        int const port = vj::net::net_libuv_transport_local_port_impl(listener);
        CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && port > 0,
              "libuv HTTP client response: loopback listener is live");

        auto connect = [&](vj::net::VjNetLibuvHttpClientRequest const& request,
                           vj::net::VjNetLibuvTransportHandle* accepted) {
            auto const client =
                vj::net::net_libuv_http_client_start_connect_impl(request);
            CHECK(client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID,
                  "libuv HTTP client response: client enters connect lifecycle");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_connect_impl(client);
                if (*accepted == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                    *accepted = vj::net::net_libuv_transport_accept_tcp_impl(listener);
                }
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Connected &&
                    *accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Connected &&
                      *accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
                  "libuv HTTP client response: loopback client is Connected");
            return client;
        };
        auto write_request = [&](vj::net::VjNetLibuvHttpClientHandle client,
                                 vj::net::VjNetLibuvTransportHandle accepted,
                                 vj::net::VjNetLibuvHttpClientRequest const& request) {
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client response: request write is admitted");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (state == vj::net::VjNetLibuvHttpClientConnectState::Written) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Written,
                  "libuv HTTP client response: request reaches Written");
            (void)accepted;
            (void)request;
        };

        vj::net::VjNetLibuvHttpClientRequest request;
        std::string const url = "http://127.0.0.1:" + std::to_string(port) + "/response";
        if (listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
            prepare(url, &request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(request, &accepted);
            write_request(client, accepted, request);
            std::string const response =
                "HTTP/1.1 302 Found\r\n"
                "Content-Length: 5\r\n"
                "X-Test: yes\r\n"
                "Location: /next\r\n\r\nhello";
            auto const response_write = vj::net::net_libuv_transport_write_tcp_impl(
                accepted, response.data(), response.size());
            CHECK(response_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: peer submits response head and remainder");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: Written client starts response read");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                auto const state =
                    vj::net::net_libuv_http_client_process_response_read_impl(client);
                if (state == vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            vj::net::VjHttpResponseHead head;
            CHECK(vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete &&
                      vj::net::net_libuv_http_client_copy_response_head_impl(client, &head) &&
                      head.status_code == 302 && head.content_length == 5 &&
                      head.headers.size() == 3,
                  "libuv HTTP client response: redirect head fields are copied exactly");
            vj::net::VjNetLibuvHttpClientRequest successor;
            CHECK(vj::net::net_libuv_http_client_redirect_impl(
                      request, head, &successor, nullptr) ==
                      vj::net::VjNetLibuvHttpClientRedirectDecision::Follow &&
                      successor.redirect_count == 1 && successor.target == "/next" &&
                      successor.wire.find("GET /next HTTP/1.1\r\n") == 0,
                  "libuv HTTP client response: real peer redirect builds bounded successor");
            std::array<char, 5> remainder{};
            CHECK(vj::net::net_libuv_http_client_response_remainder_copy_impl(
                      client, remainder.data(), remainder.size()) == remainder.size() &&
                      std::string(remainder.data(), remainder.size()) == "hello",
                  "libuv HTTP client response: binary remainder is preserved");
            CHECK(!vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: duplicate response read is rejected");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client response: successful peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest body_request;
        if (prepare(url, &body_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(body_request, &accepted);
            write_request(client, accepted, body_request);
            std::string const response =
                "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhe";
            CHECK(vj::net::net_libuv_transport_write_tcp_impl(
                      accepted, response.data(), response.size()) !=
                      vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: body fixture submits partial body");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: body fixture starts head read");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_start_response_body_impl(client),
                  "libuv HTTP client response: head admits body decoder");
            CHECK(vj::net::net_libuv_http_client_process_response_body_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::ReadingBody,
                  "libuv HTTP client response: fixed body need-more is preserved");
            CHECK(!vj::net::net_libuv_http_client_start_response_body_impl(client),
                  "libuv HTTP client response: duplicate body admission is rejected");
            std::string const body_remainder = "lloNEXT";
            CHECK(vj::net::net_libuv_transport_write_tcp_impl(
                      accepted, body_remainder.data(), body_remainder.size()) !=
                      vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: body continuation is submitted");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_body_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::ResponseBodyComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            std::array<char, 5> body{};
            std::array<char, 4> next_message{};
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::ResponseBodyComplete &&
                      vj::net::net_libuv_http_client_response_body_copy_impl(
                          client, body.data(), body.size()) == body.size() &&
                      std::string(body.data(), body.size()) == "hello" &&
                      vj::net::net_libuv_http_client_response_body_remainder_copy_impl(
                          client, next_message.data(), next_message.size()) ==
                          next_message.size() &&
                      std::string(next_message.data(), next_message.size()) == "NEXT",
                  "libuv HTTP client response: fixed body and next-message remainder are exact");
            vj::net::VjNetLibuvHttpClientResult result;
            CHECK(vj::net::net_libuv_http_client_result_impl(client, &result),
                  "libuv HTTP client response: completed body result is available");
            CHECK(result.complete && !result.transport_failed,
                  "libuv HTTP client response: completed body result is non-transport success");
            CHECK(result.status_code == 200,
                  "libuv HTTP client response: result preserves status code");
            CHECK(result.body == "hello",
                  "libuv HTTP client response: result preserves response body");
            CHECK(result.headers.size() == 1 && result.headers.front().name == "content-length" &&
                      result.headers.front().value == "5",
                  "libuv HTTP client response: result preserves response headers");
            CHECK(result.error == vj::net::VjNetLibuvHttpClientError::None,
                  "libuv HTTP client response: result preserves success error state");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client response: body peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest no_body_request;
        if (prepare(url, &no_body_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(no_body_request, &accepted);
            write_request(client, accepted, no_body_request);
            std::string const response = "HTTP/1.1 204 No Content\r\n\r\nNEXT";
            CHECK(vj::net::net_libuv_transport_write_tcp_impl(
                      accepted, response.data(), response.size()) !=
                      vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: no-body fixture is submitted");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: no-body head read starts");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_start_response_body_impl(client) &&
                      vj::net::net_libuv_http_client_process_response_body_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::ResponseBodyComplete,
                  "libuv HTTP client response: no-body status completes without payload");
            std::array<char, 4> next_message{};
            CHECK(vj::net::net_libuv_http_client_response_body_remainder_copy_impl(
                      client, next_message.data(), next_message.size()) ==
                      next_message.size() &&
                      std::string(next_message.data(), next_message.size()) == "NEXT",
                  "libuv HTTP client response: no-body remainder is preserved");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client response: no-body peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest oversized_body_request;
        if (prepare(url, &oversized_body_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(oversized_body_request, &accepted);
            write_request(client, accepted, oversized_body_request);
            std::string const response =
                "HTTP/1.1 200 OK\r\nContent-Length: " +
                std::to_string(vj::net::VJ_HTTP_MAX_BODY_BYTES + 1) + "\r\n\r\n";
            CHECK(vj::net::net_libuv_transport_write_tcp_impl(
                      accepted, response.data(), response.size()) !=
                      vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: over-limit body head is submitted");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: over-limit body starts head read");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(!vj::net::net_libuv_http_client_start_response_body_impl(client) &&
                      vj::net::net_libuv_http_client_connect_state_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::ResponseBodyTooLarge,
                  "libuv HTTP client response: declared body overflow fails before allocation");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client response: over-limit peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest malformed_body_request;
        if (prepare(url, &malformed_body_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(malformed_body_request, &accepted);
            write_request(client, accepted, malformed_body_request);
            std::string const response =
                "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nZ\r\n";
            CHECK(vj::net::net_libuv_transport_write_tcp_impl(
                      accepted, response.data(), response.size()) !=
                      vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: malformed chunk body is submitted");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: malformed body starts head read");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_start_response_body_impl(client),
                  "libuv HTTP client response: malformed body admits decoder");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_body_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_error_impl(client) ==
                      vj::net::VjNetLibuvHttpClientError::ResponseBodyMalformed,
                  "libuv HTTP client response: malformed body fails closed");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client response: malformed body peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest truncated_body_request;
        int raw_body_listener_port = 0;
        int const raw_body_listener = open_loopback_listener(&raw_body_listener_port);
        if (raw_body_listener >= 0 &&
            prepare("http://127.0.0.1:" + std::to_string(raw_body_listener_port) + "/eof",
                    &truncated_body_request)) {
            auto const client = vj::net::net_libuv_http_client_start_connect_impl(
                truncated_body_request);
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_connect_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Connected) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            int const raw_peer = ::accept(raw_body_listener, nullptr, nullptr);
            CHECK(client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID && raw_peer >= 0 &&
                      vj::net::net_libuv_http_client_connect_state_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client response: body EOF peer accepts client connection");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client response: body EOF fixture writes request");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_write_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Written) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            std::string const response =
                "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhe";
            CHECK(raw_peer >= 0 && ::send(raw_peer, response.data(), response.size(), 0) ==
                      static_cast<ssize_t>(response.size()),
                  "libuv HTTP client response: body EOF fixture sends partial body");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: body EOF starts head read");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_start_response_body_impl(client),
                  "libuv HTTP client response: body EOF admits decoder");
            CHECK(raw_peer >= 0 && ::shutdown(raw_peer, SHUT_WR) == 0,
                  "libuv HTTP client response: body EOF peer performs write shutdown");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_body_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_error_impl(client) ==
                      vj::net::VjNetLibuvHttpClientError::ResponseBodyEof,
                  "libuv HTTP client response: body EOF before declared length is terminal");
            if (raw_peer >= 0) ::close(raw_peer);
        }
        if (raw_body_listener >= 0) ::close(raw_body_listener);

        vj::net::VjNetLibuvHttpClientRequest malformed_request;
        if (prepare(url, &malformed_request)) {
            vj::net::VjNetLibuvTransportHandle accepted =
                vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
            auto const client = connect(malformed_request, &accepted);
            write_request(client, accepted, malformed_request);
            std::string const malformed = "HTTP/1.1 200 OK\n\n";
            CHECK(vj::net::net_libuv_transport_write_tcp_impl(
                      accepted, malformed.data(), malformed.size()) !=
                      vj::net::VJ_NET_LIBUV_WRITE_INVALID,
                  "libuv HTTP client response: malformed peer response is submitted");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: malformed case starts read");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            auto const malformed_state =
                vj::net::net_libuv_http_client_connect_state_impl(client);
            auto const malformed_error =
                vj::net::net_libuv_http_client_connect_error_impl(client);
            CHECK(malformed_state ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      malformed_error ==
                          vj::net::VjNetLibuvHttpClientError::ResponseMalformed,
                  "libuv HTTP client response: malformed head fails closed");
            vj::net::VjNetLibuvHttpClientResult malformed_result;
            CHECK(vj::net::net_libuv_http_client_result_impl(client, &malformed_result) &&
                      malformed_result.complete && malformed_result.transport_failed &&
                      malformed_result.status_code == 0 &&
                      malformed_result.error ==
                          vj::net::VjNetLibuvHttpClientError::ResponseMalformed,
                  "libuv HTTP client response: failed state converts to transport result");
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client response: malformed peer closes explicitly");
        }

        vj::net::VjNetLibuvHttpClientRequest eof_request;
        int raw_listener_port = 0;
        int const raw_listener = open_loopback_listener(&raw_listener_port);
        if (raw_listener >= 0 &&
            prepare("http://127.0.0.1:" + std::to_string(raw_listener_port) + "/eof",
                    &eof_request)) {
            auto const client =
                vj::net::net_libuv_http_client_start_connect_impl(eof_request);
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_connect_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Connected) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            int const raw_peer = ::accept(raw_listener, nullptr, nullptr);
            CHECK(client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID &&
                      raw_peer >= 0 &&
                      vj::net::net_libuv_http_client_connect_state_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client response: raw peer accepts client connection");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client response: EOF fixture writes request");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_write_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Written) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client response: raw peer EOF case starts read");
            CHECK(raw_peer >= 0 && ::shutdown(raw_peer, SHUT_WR) == 0,
                  "libuv HTTP client response: raw peer performs write shutdown");
            for (int turn = 0; turn < 2000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_process_response_read_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::ResponseEof,
                  "libuv HTTP client response: remote EOF before head is terminal");
            if (raw_peer >= 0) ::close(raw_peer);
        }
        if (raw_listener >= 0) ::close(raw_listener);

        CHECK(vj::net::net_libuv_transport_close_impl(listener),
              "libuv HTTP client response: listener enters central close path");
        for (int turn = 0; turn < 64; ++turn) (void)vj_task_uv_pump();
        if (vm_case) {
            CHECK(vj_task_uv_begin_shutdown_vm(vm),
                  "libuv HTTP client response: VM owner begins shutdown");
            vj_task_uv_cleanup_vm(vm);
            vj::vm::vj_vm_native_leave_impl(previous_vm);
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client response: VM cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client response: VM cleanup drains client realm");
            vj_vm_destroy(vm);
        } else {
            CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
                  "libuv HTTP client response: native owner begins shutdown");
            vj_task_uv_cleanup();
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client response: native cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client response: native cleanup drains client realm");
        }
    };

    run_case(true);
    run_case(false);
#endif
}

static void test_libuv_http_client_tls_handshake() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;
    char const* const external_url = std::getenv("VJ_TLS_TEST_URL");
    char const* const mode = std::getenv("VJ_TLS_TEST_MODE");
    bool const external = external_url && external_url[0] != '\0';
    std::string url;
    int listener = -1;
    if (external) {
        url = external_url;
    } else {
        int port = 0;
        listener = open_loopback_listener(&port);
        url = "https://127.0.0.1:" + std::to_string(port) + "/tls";
        CHECK(listener >= 0, "libuv HTTP client TLS: fallback listener is live");
        if (listener < 0) return;
        unsetenv("VJ_NET_TLS_CA_FILE");
    }
    bool const expect_success = mode && std::string_view(mode) == "valid";
    bool const expect_untrusted = mode && std::string_view(mode) == "untrusted";
    bool const expect_io = mode && std::string_view(mode) == "io";
    bool const expect_cancel_handshake = mode && std::string_view(mode) == "cancel-handshake";
    bool const expect_cancel_io = mode && std::string_view(mode) == "cancel-io";
    bool const expect_eof = mode && std::string_view(mode) == "eof";
    bool const expect_failure = mode && std::string_view(mode) == "failure";
    bool const expect_write_failure = mode && std::string_view(mode) == "write-failure";
    bool const expect_timeout = mode && std::string_view(mode) == "timeout";
    for (bool vm_case : {true, false}) {
        const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
        VjVM* vm = vm_case ? vj::vm::createWithConfigCpp20(&cfg) : nullptr;
        CHECK(!vm_case || vm != nullptr, "libuv HTTP client TLS: VM owner is created");
        if (vm_case && !vm) continue;
        VjVM* previous_vm = vm_case ? vj::vm::vj_vm_native_enter_impl(vm) : nullptr;
        vj::net::VjNetLibuvHttpClientRequest request;
        vj::net::VjNetLibuvHttpClientError prepare_error =
            vj::net::VjNetLibuvHttpClientError::None;
        CHECK(vj::net::net_libuv_http_client_prepare_impl(
                  "GET", url, "", "", &request, &prepare_error) &&
                  request.tls && prepare_error == vj::net::VjNetLibuvHttpClientError::None,
                  "libuv HTTP client TLS: HTTPS request is prepared");
        if (expect_timeout) {
            auto invalid_timeout_request = request;
            invalid_timeout_request.timeout_ms = -1;
            size_t const transport_count_before_invalid_timeout =
                vj::net::net_libuv_transport_connection_count_impl();
            auto const invalid_timeout_client =
                vj::net::net_libuv_http_client_start_connect_impl(invalid_timeout_request);
            CHECK(invalid_timeout_client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID,
                  "libuv HTTP client TLS: negative deadline request is admitted for rejection");
            CHECK(vj::net::net_libuv_http_client_process_connect_impl(invalid_timeout_client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(invalid_timeout_client) ==
                          vj::net::VjNetLibuvHttpClientError::InvalidArgument,
                  "libuv HTTP client TLS: negative deadline fails with invalid argument");
            CHECK_EQ(vj::net::net_libuv_transport_connection_count_impl(),
                     transport_count_before_invalid_timeout,
                     "libuv HTTP client TLS: invalid deadline creates no transport");
            request.timeout_ms = 30000;
        }
        auto const client = vj::net::net_libuv_http_client_start_connect_impl(request);
        CHECK(client != vj::net::VJ_NET_LIBUV_HTTP_CLIENT_INVALID,
              "libuv HTTP client TLS: HTTPS client enters connect lifecycle");
        vj::net::VjNetLibuvTransportHandle accepted =
            vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID;
        int const connect_turn_limit = expect_timeout ? 30000 : 4000;
        for (int turn = 0; turn < connect_turn_limit; ++turn) {
            (void)vj_task_uv_pump();
            auto const state =
                vj::net::net_libuv_http_client_process_connect_impl(client);
            if (!external && accepted == vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
                accepted = vj::net::net_libuv_transport_accept_tcp_impl(listener);
            }
            if (expect_cancel_handshake &&
                state == vj::net::VjNetLibuvHttpClientConnectState::TlsHandshaking) {
                CHECK(vj::net::net_libuv_http_client_cancel_connect_impl(client),
                      "libuv HTTP client TLS: handshake cancellation enters close path");
                CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::Cancelled,
                      "libuv HTTP client TLS: TLS handshake cancellation is terminal");
                break;
            }
            if (state == vj::net::VjNetLibuvHttpClientConnectState::Connected ||
                state == vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        auto const state = vj::net::net_libuv_http_client_connect_state_impl(client);
        auto const error = vj::net::net_libuv_http_client_connect_error_impl(client);
        if (expect_cancel_handshake) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Cancelled &&
                      error == vj::net::VjNetLibuvHttpClientError::Cancelled,
                  "libuv HTTP client TLS: cancelled handshake publishes cancellation");
        } else if (expect_cancel_io) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: encrypted IO cancellation starts after handshake");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client TLS: cancellation fixture admits encrypted write");
            auto const write_state =
                vj::net::net_libuv_http_client_process_write_impl(client);
            CHECK(write_state == vj::net::VjNetLibuvHttpClientConnectState::Writing,
                  "libuv HTTP client TLS: encrypted write remains pending before cancellation");
            CHECK(vj::net::net_libuv_http_client_cancel_connect_impl(client) &&
                      vj::net::net_libuv_http_client_connect_state_impl(client) ==
                          vj::net::VjNetLibuvHttpClientConnectState::Cancelled,
                  "libuv HTTP client TLS: TLS encrypted IO cancellation is terminal");
        } else if (expect_eof) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: EOF fixture reaches connected state");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client TLS: EOF fixture admits encrypted request");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const write_state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (write_state == vj::net::VjNetLibuvHttpClientConnectState::Written ||
                    write_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Written,
                  "libuv HTTP client TLS: EOF fixture completes encrypted request");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client TLS: EOF fixture admits decrypted response read");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const read_state =
                    vj::net::net_libuv_http_client_process_response_read_impl(client);
                if (read_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::ResponseEof,
                  "libuv HTTP client TLS: peer EOF maps to response EOF");
        } else if (expect_timeout) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: timeout fixture reaches connected state");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client TLS: timeout fixture admits encrypted request");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const write_state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (write_state == vj::net::VjNetLibuvHttpClientConnectState::Written ||
                    write_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Written,
                  "libuv HTTP client TLS: timeout fixture completes encrypted request");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client TLS: timeout fixture admits stalled response read");
            for (int turn = 0; turn < 32000; ++turn) {
                (void)vj_task_uv_pump();
                if (vj::net::net_libuv_http_client_connect_state_impl(client) ==
                    vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                (void)vj::net::net_libuv_http_client_process_response_read_impl(client);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::Timeout,
                  "libuv HTTP client TLS: stalled peer reaches deadline timeout");
            vj::net::VjNetLibuvHttpClientResult timeout_result;
            CHECK(vj::net::net_libuv_http_client_result_impl(client, &timeout_result) &&
                      timeout_result.complete && timeout_result.transport_failed &&
                      timeout_result.error == vj::net::VjNetLibuvHttpClientError::Timeout,
                  "libuv HTTP client TLS: timeout converts to transport result");
            CHECK(!vj::net::net_libuv_http_client_cancel_connect_impl(client),
                  "libuv HTTP client TLS: timeout is terminal and cannot be cancelled twice");
            for (int turn = 0; turn < 128; ++turn) (void)vj_task_uv_pump();
            CHECK_EQ(vj::net::net_libuv_transport_connection_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client TLS: timeout closes private transport");
        } else if (expect_write_failure) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: write failure fixture reaches connected state");
            for (int turn = 0; turn < 128; ++turn) {
                (void)vj_task_uv_pump();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client TLS: write failure fixture admits encrypted request");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const write_state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (write_state == vj::net::VjNetLibuvHttpClientConnectState::Written ||
                    write_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::TlsApplicationWriteFailed,
                  "libuv HTTP client TLS: peer write failure maps to write failure");
        } else if (expect_failure) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: failure fixture reaches connected state");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client TLS: failure fixture admits encrypted request");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const write_state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (write_state == vj::net::VjNetLibuvHttpClientConnectState::Written ||
                    write_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Written,
                  "libuv HTTP client TLS: failure fixture completes encrypted request");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client TLS: failure fixture admits decrypted response read");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const read_state =
                    vj::net::net_libuv_http_client_process_response_read_impl(client);
                if (read_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      vj::net::net_libuv_http_client_connect_error_impl(client) ==
                          vj::net::VjNetLibuvHttpClientError::TlsApplicationReadFailed,
                  "libuv HTTP client TLS: peer encrypted failure maps to read failure");
        } else if (expect_io) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: encrypted IO peer completes handshake");
            CHECK(vj::net::net_libuv_http_client_start_write_impl(client),
                  "libuv HTTP client TLS: encrypted application write is admitted");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const write_state =
                    vj::net::net_libuv_http_client_process_write_impl(client);
                if (write_state == vj::net::VjNetLibuvHttpClientConnectState::Written ||
                    write_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::Written,
                  "libuv HTTP client TLS: encrypted application write completes");
            CHECK(vj::net::net_libuv_http_client_start_response_read_impl(client),
                  "libuv HTTP client TLS: decrypted response read is admitted");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const read_state =
                    vj::net::net_libuv_http_client_process_response_read_impl(client);
                if (read_state == vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete ||
                    read_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            vj::net::VjHttpResponseHead response_head;
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::ResponseHeadComplete &&
                      vj::net::net_libuv_http_client_copy_response_head_impl(
                          client, &response_head) && response_head.status_code == 200,
                  "libuv HTTP client TLS: decrypted response head reaches B03 parser");
            CHECK(vj::net::net_libuv_http_client_start_response_body_impl(client),
                  "libuv HTTP client TLS: decrypted response body is admitted");
            for (int turn = 0; turn < 4000; ++turn) {
                (void)vj_task_uv_pump();
                auto const body_state =
                    vj::net::net_libuv_http_client_process_response_body_impl(client);
                if (body_state == vj::net::VjNetLibuvHttpClientConnectState::ResponseBodyComplete ||
                    body_state == vj::net::VjNetLibuvHttpClientConnectState::Failed) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            std::array<char, 8192> response_body{};
            size_t const response_body_size =
                vj::net::net_libuv_http_client_response_body_copy_impl(
                    client, response_body.data(), response_body.size());
            CHECK(vj::net::net_libuv_http_client_connect_state_impl(client) ==
                      vj::net::VjNetLibuvHttpClientConnectState::ResponseBodyComplete &&
                      response_body_size > 0,
                  "libuv HTTP client TLS: decrypted response body reaches B03 decoder");
        } else if (expect_success) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Connected,
                  "libuv HTTP client TLS: valid certificate completes handshake");
        } else if (expect_untrusted) {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      error == vj::net::VjNetLibuvHttpClientError::TlsCertificateFailed,
                  "libuv HTTP client TLS: untrusted certificate fails closed");
        } else {
            CHECK(state == vj::net::VjNetLibuvHttpClientConnectState::Failed &&
                      error == vj::net::VjNetLibuvHttpClientError::TlsTrustUnavailable,
                  "libuv HTTP client TLS: missing trust source fails before handshake");
        }
        if (accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID) {
            CHECK(vj::net::net_libuv_transport_close_impl(accepted),
                  "libuv HTTP client TLS: fixture peer enters central close path");
        }
        if (vm_case) {
            CHECK(vj_task_uv_begin_shutdown_vm(vm),
                  "libuv HTTP client TLS: VM owner begins shutdown");
            vj_task_uv_cleanup_vm(vm);
            vj::vm::vj_vm_native_leave_impl(previous_vm);
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client TLS: VM cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client TLS: VM cleanup drains client realm");
            vj_vm_destroy(vm);
        } else {
            CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
                  "libuv HTTP client TLS: native owner begins shutdown");
            vj_task_uv_cleanup();
            CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client TLS: native cleanup drains transport realm");
            CHECK_EQ(vj::net::net_libuv_http_client_count_impl(), static_cast<size_t>(0),
                     "libuv HTTP client TLS: native cleanup drains client realm");
        }
    }
    if (listener >= 0) ::close(listener);
#endif
}

static void test_network_http_request_head_protocol() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "HTTP protocol: VM created");
    if (!vm) return;
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    constexpr std::string_view request =
        "POST /items?q=1 HTTP/1.1\r\n"
        "Host: example.test\r\n"
        "Content-Length: 4\r\n"
        "Connection: keep-alive\r\n\r\nBODY";
    vj::net::VjHttpRequestHeadParser parser;
    bool incremental = true;
    size_t const request_head_size = request.find("\r\n\r\n") + 4;
    for (size_t index = 0; index < request_head_size; ++index) {
        vj::net::VjHttpParseState const state = parser.feed(&request[index], 1);
        if (index + 1 < request_head_size) {
            incremental = incremental && state == vj::net::VjHttpParseState::NeedMore;
        }
    }
    CHECK(incremental && parser.state() == vj::net::VjHttpParseState::Complete,
          "HTTP protocol: one-byte slow input completes only after full head");
    CHECK(parser.head().method == "POST" && parser.head().target == "/items?q=1" &&
              parser.head().version_major == 1 && parser.head().version_minor == 1,
          "HTTP protocol: VM parser preserves request line");
    CHECK(parser.head().headers.size() == 3 && parser.head().content_length == 4 &&
              !parser.head().chunked && parser.head().keep_alive,
          "HTTP protocol: VM parser records headers and framing");
    vj::net::VjHttpRequestHeadParser framed_parser;
    CHECK(framed_parser.feed(request.data(), request.size()) ==
              vj::net::VjHttpParseState::Complete &&
              framed_parser.remainder() == "BODY",
          "HTTP protocol: parser preserves body prefix after head boundary");
    std::string serialized;
    CHECK(vj::net::net_http_serialize_request_head_impl(parser.head(), &serialized) &&
              serialized ==
                  "POST /items?q=1 HTTP/1.1\r\n"
                  "host: example.test\r\n"
                  "content-length: 4\r\n"
                  "connection: keep-alive\r\n\r\n",
          "HTTP protocol: serializer emits canonical CRLF request head");

    auto rejected = [](std::string_view source, vj::net::VjHttpParseError error) {
        vj::net::VjHttpRequestHeadParser candidate;
        return candidate.feed(source.data(), source.size()) ==
                   vj::net::VjHttpParseState::Failed &&
               candidate.error() == error;
    };
    CHECK(rejected("GET / HTTP/1.1\nHost: x\n\n",
                   vj::net::VjHttpParseError::InvalidLineEnding),
          "HTTP protocol: bare LF request fails closed");
    CHECK(rejected("GET / HTTP/1.1\r\n\r\n",
                   vj::net::VjHttpParseError::MissingHost),
          "HTTP protocol: HTTP/1.1 without Host fails closed");
    CHECK(rejected("GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n",
                   vj::net::VjHttpParseError::DuplicateHost),
          "HTTP protocol: duplicate Host fails closed");
    CHECK(rejected("G(ET / HTTP/1.1\r\nHost: a\r\n\r\n",
                   vj::net::VjHttpParseError::InvalidMethod),
          "HTTP protocol: invalid method token fails closed");
    CHECK(rejected("GET / HTTP/2.0\r\nHost: a\r\n\r\n",
                   vj::net::VjHttpParseError::UnsupportedVersion),
          "HTTP protocol: unsupported version fails closed");
    CHECK(rejected("GET / HTTP/1.1\r\nHost: a\r\n folded: x\r\n\r\n",
                   vj::net::VjHttpParseError::InvalidHeaderValue),
          "HTTP protocol: obsolete folded header fails closed");
    CHECK(rejected("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1\r\n"
                   "Transfer-Encoding: chunked\r\n\r\n",
                   vj::net::VjHttpParseError::ConflictingMessageLength),
          "HTTP protocol: conflicting body framing fails closed");
    CHECK(rejected("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1x\r\n\r\n",
                   vj::net::VjHttpParseError::InvalidContentLength),
          "HTTP protocol: malformed Content-Length fails closed");
    std::string control_header = "GET / HTTP/1.1\r\nHost: a\r\nX-Test: ";
    control_header.push_back('\x01');
    control_header.append("\r\n\r\n");
    CHECK(rejected(control_header, vj::net::VjHttpParseError::InvalidHeaderValue),
          "HTTP protocol: control byte in header fails closed");

    std::string long_line = "GET /";
    long_line.append(vj::net::VJ_HTTP_MAX_REQUEST_LINE_BYTES, 'a');
    CHECK(rejected(long_line, vj::net::VjHttpParseError::RequestLineTooLarge),
          "HTTP protocol: request-line limit fails before terminator");
    std::string too_many = "GET / HTTP/1.1\r\nHost: a\r\n";
    for (size_t index = 0; index < vj::net::VJ_HTTP_MAX_HEADER_COUNT; ++index) {
        too_many.append("X-A: b\r\n");
    }
    too_many.append("\r\n");
    CHECK(rejected(too_many, vj::net::VjHttpParseError::TooManyHeaders),
          "HTTP protocol: header-count limit fails closed");
    std::string large_value = "GET / HTTP/1.1\r\nHost: a\r\nX-Large: ";
    large_value.append(vj::net::VJ_HTTP_MAX_HEADER_VALUE_BYTES + 1, 'x');
    large_value.append("\r\n\r\n");
    CHECK(rejected(large_value, vj::net::VjHttpParseError::HeaderFieldTooLarge),
          "HTTP protocol: per-header value limit fails closed");
    std::string oversized_head = "GET / HTTP/1.1\r\nHost: a\r\nX: ";
    oversized_head.append(vj::net::VJ_HTTP_MAX_HEADER_BYTES, 'x');
    oversized_head.append("\r\n\r\n");
    CHECK(rejected(oversized_head, vj::net::VjHttpParseError::HeaderTooLarge),
          "HTTP protocol: aggregate header limit fails closed");

    vj::net::VjHttpRequestHead injected = parser.head();
    injected.headers.push_back({"x-test", "safe\r\ninjected: yes"});
    CHECK(!vj::net::net_http_serialize_request_head_impl(injected, &serialized),
          "HTTP protocol: serializer rejects header injection");
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);

    vj::net::VjHttpRequestHeadParser native_parser;
    constexpr std::string_view native_request =
        "GET /legacy HTTP/1.0\r\nConnection: keep-alive\r\n\r\n";
    CHECK(native_parser.feed(native_request.data(), native_request.size()) ==
              vj::net::VjHttpParseState::Complete &&
              native_parser.head().keep_alive,
          "HTTP protocol: native parser honors HTTP/1.0 keep-alive token");
}

static void test_network_http_body_protocol() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "HTTP body: VM created");
    if (!vm) return;
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    vj::net::VjHttpRequestHead fixed_head;
    fixed_head.content_length = 5;
    vj::net::VjHttpBodyDecoder fixed(fixed_head, 16);
    CHECK(fixed.feed("he", 2) == vj::net::VjHttpParseState::NeedMore &&
              fixed.body().empty(),
          "HTTP body: partial Content-Length bytes stay private");
    CHECK(fixed.feed("lloNEXT", 7) == vj::net::VjHttpParseState::Complete &&
              fixed.body() == "hello" && fixed.remainder() == "NEXT",
          "HTTP body: exact Content-Length preserves next-message remainder");

    vj::net::VjHttpRequestHead chunked_head;
    chunked_head.chunked = true;
    constexpr std::string_view chunked_message =
        "4;name=value\r\nWiki\r\n5\r\npedia\r\n0\r\nX-Trace: ok\r\n\r\nNEXT";
    size_t const chunked_end = chunked_message.find("\r\n\r\n") + 4;
    vj::net::VjHttpBodyDecoder slow_chunked(chunked_head, 32);
    bool slow_need_more = true;
    for (size_t index = 0; index < chunked_end; ++index) {
        vj::net::VjHttpParseState const state = slow_chunked.feed(&chunked_message[index], 1);
        if (index + 1 < chunked_end) {
            slow_need_more = slow_need_more && state == vj::net::VjHttpParseState::NeedMore;
        }
    }
    CHECK(slow_need_more && slow_chunked.state() == vj::net::VjHttpParseState::Complete &&
              slow_chunked.body() == "Wikipedia",
          "HTTP body: one-byte chunked input preserves decoded body");
    CHECK(slow_chunked.trailers().size() == 1 &&
              slow_chunked.trailers()[0].name == "x-trace" &&
              slow_chunked.trailers()[0].value == "ok",
          "HTTP body: chunked trailer is bounded and normalized");
    vj::net::VjHttpBodyDecoder framed_chunked(chunked_head, 32);
    CHECK(framed_chunked.feed(chunked_message.data(), chunked_message.size()) ==
              vj::net::VjHttpParseState::Complete &&
              framed_chunked.remainder() == "NEXT",
          "HTTP body: chunked decoder preserves same-chunk remainder");
    vj::net::VjHttpBodyDecoder empty_chunked(chunked_head, 32);
    CHECK(empty_chunked.feed("0\r\n\r\n", 5) == vj::net::VjHttpParseState::Complete &&
              empty_chunked.body().empty(),
          "HTTP body: empty chunked message completes");

    auto chunk_rejected = [&](std::string_view source, vj::net::VjHttpBodyError error,
                              size_t max_body = 32) {
        vj::net::VjHttpBodyDecoder decoder(chunked_head, max_body);
        decoder.feed(source.data(), source.size());
        if (decoder.state() == vj::net::VjHttpParseState::NeedMore) decoder.finish();
        return decoder.state() == vj::net::VjHttpParseState::Failed &&
               decoder.error() == error && decoder.body().empty();
    };
    CHECK(chunk_rejected("z\r\n", vj::net::VjHttpBodyError::MalformedChunkSize),
          "HTTP body: malformed chunk size fails closed");
    CHECK(chunk_rejected("1\r\naX\n", vj::net::VjHttpBodyError::MalformedChunkTerminator),
          "HTTP body: malformed chunk terminator fails closed");
    CHECK(chunk_rejected("0\r\nContent-Length: 1\r\n\r\n",
                         vj::net::VjHttpBodyError::ForbiddenTrailer),
          "HTTP body: framing trailer fails closed");
    CHECK(chunk_rejected("20\r\n", vj::net::VjHttpBodyError::BodyTooLarge, 16),
          "HTTP body: chunk exceeding aggregate body limit fails closed");
    CHECK(chunk_rejected("4\r\nWiki", vj::net::VjHttpBodyError::TruncatedBody),
          "HTTP body: EOF before chunk terminator reports truncation");
    std::string excessive_framing;
    for (size_t index = 0; index < 13108; ++index) excessive_framing.append("1\r\na\r\n");
    CHECK(chunk_rejected(excessive_framing, vj::net::VjHttpBodyError::FramingTooLarge),
          "HTTP body: chunk terminators enforce aggregate framing limit immediately");
    std::string too_many_trailers = "0\r\n";
    for (size_t index = 0; index <= vj::net::VJ_HTTP_MAX_TRAILER_COUNT; ++index) {
        too_many_trailers.append("X-A: b\r\n");
    }
    too_many_trailers.append("\r\n");
    CHECK(chunk_rejected(too_many_trailers, vj::net::VjHttpBodyError::TooManyTrailers),
          "HTTP body: trailer-count limit fails closed");

    vj::net::VjHttpRequestHead oversized_fixed;
    oversized_fixed.content_length = 17;
    vj::net::VjHttpBodyDecoder oversized_body(oversized_fixed, 16);
    CHECK(oversized_body.state() == vj::net::VjHttpParseState::Failed &&
              oversized_body.error() == vj::net::VjHttpBodyError::BodyTooLarge,
          "HTTP body: declared body above limit fails before input");
    vj::net::VjHttpBodyDecoder truncated_fixed(fixed_head, 16);
    truncated_fixed.feed("abc", 3);
    CHECK(truncated_fixed.finish() == vj::net::VjHttpParseState::Failed &&
              truncated_fixed.error() == vj::net::VjHttpBodyError::TruncatedBody &&
              truncated_fixed.body().empty(),
          "HTTP body: Content-Length EOF fails without partial exposure");
    vj::net::VjHttpRequestHead conflicting;
    conflicting.content_length = 1;
    conflicting.chunked = true;
    vj::net::VjHttpBodyDecoder conflicting_body(conflicting, 16);
    CHECK(conflicting_body.state() == vj::net::VjHttpParseState::Failed &&
              conflicting_body.error() == vj::net::VjHttpBodyError::ConflictingFraming,
          "HTTP body: conflicting framing model fails at construction");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    vj::net::VjHttpRequestHead native_head;
    native_head.content_length = 6;
    vj::net::VjHttpBodyDecoder native_body(native_head, 16);
    CHECK(native_body.feed("native", 6) == vj::net::VjHttpParseState::Complete &&
              native_body.body() == "native",
          "HTTP body: native Content-Length decoder completes exact payload");

    vj::net::VjHttpResponseHead close_delimited_head;
    close_delimited_head.version_minor = 0;
    vj::net::VjHttpBodyDecoder close_delimited(close_delimited_head, 16);
    CHECK(close_delimited.state() == vj::net::VjHttpParseState::NeedMore &&
              close_delimited.feed("hello", 5) == vj::net::VjHttpParseState::NeedMore &&
              close_delimited.body().empty() &&
              close_delimited.finish() == vj::net::VjHttpParseState::Complete &&
              close_delimited.body() == "hello" && close_delimited.remainder().empty(),
          "HTTP body: close-delimited response consumes bytes until EOF");
    vj::net::VjHttpBodyDecoder oversized_close_delimited(close_delimited_head, 4);
    CHECK(oversized_close_delimited.feed("hello", 5) == vj::net::VjHttpParseState::Failed &&
              oversized_close_delimited.error() == vj::net::VjHttpBodyError::BodyTooLarge,
          "HTTP body: close-delimited response enforces body limit");
}

static void test_network_http_response_head_protocol() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "HTTP response: VM created");
    if (!vm) return;
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    constexpr std::string_view response =
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\nX-Trace: yes\r\n\r\nhelloNEXT";
    size_t const head_end = response.find("\r\n\r\n") + 4;
    vj::net::VjHttpResponseHeadParser slow;
    bool stayed_streaming = true;
    for (size_t index = 0; index < head_end; ++index) {
        auto const state = slow.feed(&response[index], 1);
        if (index + 1 < head_end) {
            stayed_streaming = stayed_streaming &&
                state == vj::net::VjHttpParseState::NeedMore;
        }
    }
    CHECK(stayed_streaming && slow.state() == vj::net::VjHttpParseState::Complete,
          "HTTP response: one-byte status and headers complete only at CRLF boundary");
    CHECK(slow.head().status_code == 200 && slow.head().reason == "OK" &&
              slow.head().content_length == 5 && slow.head().keep_alive,
          "HTTP response: status, framing, and HTTP/1.1 persistence parse");
    vj::net::VjHttpResponseHeadParser framed;
    CHECK(framed.feed(response.data(), response.size()) ==
              vj::net::VjHttpParseState::Complete &&
              framed.remainder() == "helloNEXT" &&
              framed.head().headers[1].name == "x-trace",
          "HTTP response: body prefix is preserved and header names normalize");
    vj::net::VjHttpResponseHeadParser binary_remainder;
    constexpr std::string_view binary_source =
        "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\na\nb";
    CHECK(binary_remainder.feed(binary_source.data(), binary_source.size()) ==
              vj::net::VjHttpParseState::Complete && binary_remainder.remainder() == "a\nb",
          "HTTP response: header validation never scans body line endings");
    vj::net::VjHttpRequestHeadParser request_binary_remainder;
    constexpr std::string_view request_binary_source =
        "POST / HTTP/1.1\r\nHost: local\r\nContent-Length: 3\r\n\r\na\nb";
    CHECK(request_binary_remainder.feed(
              request_binary_source.data(), request_binary_source.size()) ==
              vj::net::VjHttpParseState::Complete &&
              request_binary_remainder.remainder() == "a\nb",
          "HTTP response: shared request framing also excludes body line endings");

    vj::net::VjHttpResponseHeadParser legacy;
    constexpr std::string_view legacy_source =
        "HTTP/1.0 201 Created\r\nConnection: keep-alive\r\nContent-Length: 0\r\n\r\n";
    CHECK(legacy.feed(legacy_source.data(), legacy_source.size()) ==
              vj::net::VjHttpParseState::Complete && legacy.head().keep_alive,
          "HTTP response: HTTP/1.0 explicit keep-alive token is honored");
    vj::net::VjHttpResponseHeadParser close_dominates;
    constexpr std::string_view close_source =
        "HTTP/1.1 200 OK\r\nConnection: keep-alive\r\nConnection: close\r\n\r\n";
    CHECK(close_dominates.feed(close_source.data(), close_source.size()) ==
              vj::net::VjHttpParseState::Complete && !close_dominates.head().keep_alive,
          "HTTP response: close dominates combined persistence tokens");

    vj::net::VjHttpResponseHeadParser no_content;
    constexpr std::string_view no_content_source = "HTTP/1.1 204 No Content\r\n\r\nNEXT";
    CHECK(no_content.feed(no_content_source.data(), no_content_source.size()) ==
              vj::net::VjHttpParseState::Complete && no_content.head().no_body &&
              no_content.remainder() == "NEXT",
          "HTTP response: 204 is bodyless and preserves next-message bytes");
    vj::net::VjHttpBodyDecoder no_content_body(no_content.head(), 16);
    CHECK(no_content_body.state() == vj::net::VjHttpParseState::Complete,
          "HTTP response: body decoder completes bodyless status without consuming bytes");
    vj::net::VjHttpResponseHeadParser not_modified;
    constexpr std::string_view not_modified_source =
        "HTTP/1.1 304 Not Modified\r\nContent-Length: 99\r\n\r\n";
    CHECK(not_modified.feed(not_modified_source.data(), not_modified_source.size()) ==
              vj::net::VjHttpParseState::Complete && not_modified.head().no_body &&
              not_modified.head().content_length == 99,
          "HTTP response: 304 preserves representation metadata but remains bodyless");
    vj::net::VjHttpBodyDecoder not_modified_body(not_modified.head(), 16);
    CHECK(not_modified_body.state() == vj::net::VjHttpParseState::Complete,
          "HTTP response: 304 metadata length does not allocate or consume a body");

    auto response_rejected = [](std::string_view source, vj::net::VjHttpParseError error) {
        vj::net::VjHttpResponseHeadParser parser;
        return parser.feed(source.data(), source.size()) == vj::net::VjHttpParseState::Failed &&
               parser.error() == error;
    };
    CHECK(response_rejected("HTTP/2 200 OK\r\n\r\n",
                            vj::net::VjHttpParseError::UnsupportedVersion),
          "HTTP response: unsupported version fails closed");
    CHECK(response_rejected("HTTP/1.1 20 OK\r\n\r\n",
                            vj::net::VjHttpParseError::InvalidStatusCode),
          "HTTP response: non-three-digit status fails closed");
    CHECK(response_rejected("HTTP/1.1 abc Bad\r\n\r\n",
                            vj::net::VjHttpParseError::InvalidStatusCode),
          "HTTP response: nonnumeric status fails closed");
    CHECK(response_rejected("HTTP/1.1 200 O\x01K\r\n\r\n",
                            vj::net::VjHttpParseError::InvalidReasonPhrase),
          "HTTP response: control byte in reason fails closed");
    CHECK(response_rejected("HTTP/1.1 200 OK\n\n",
                            vj::net::VjHttpParseError::InvalidLineEnding),
          "HTTP response: bare LF framing fails closed");
    CHECK(response_rejected(
              "HTTP/1.1 200 OK\r\nContent-Length: 1\r\nTransfer-Encoding: chunked\r\n\r\n",
              vj::net::VjHttpParseError::ConflictingMessageLength),
          "HTTP response: conflicting message lengths fail closed");
    CHECK(response_rejected("HTTP/1.1 204 No Content\r\nContent-Length: 1\r\n\r\n",
                            vj::net::VjHttpParseError::InvalidNoBodyFraming),
          "HTTP response: 204 content framing fails closed");
    CHECK(response_rejected("HTTP/1.1 101 Switching\r\nTransfer-Encoding: chunked\r\n\r\n",
                            vj::net::VjHttpParseError::InvalidNoBodyFraming),
          "HTTP response: informational transfer framing fails closed");
    CHECK(response_rejected("HTTP/1.0 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n",
                            vj::net::VjHttpParseError::InvalidHeaderValue),
          "HTTP response: HTTP/1.0 chunked framing fails closed");
    std::string excessive_status(vj::net::VJ_HTTP_MAX_STATUS_LINE_BYTES + 1, 'A');
    CHECK(response_rejected(excessive_status,
                            vj::net::VjHttpParseError::StatusLineTooLarge),
          "HTTP response: status-line limit fails before unbounded buffering");
    std::string excessive_headers = "HTTP/1.1 200 OK\r\n";
    for (size_t index = 0; index <= vj::net::VJ_HTTP_MAX_HEADER_COUNT; ++index) {
        excessive_headers.append("X-Test: ok\r\n");
    }
    excessive_headers.append("\r\n");
    CHECK(response_rejected(excessive_headers,
                            vj::net::VjHttpParseError::TooManyHeaders),
          "HTTP response: shared header-count limit fails closed");

    vj::net::VjHttpResponseHead serializable;
    serializable.status_code = 202;
    serializable.reason = "Accepted";
    serializable.headers = {{"Content-Length", "0"}, {"X-Trace", "ok"}};
    std::string wire;
    CHECK(vj::net::net_http_serialize_response_head_impl(serializable, &wire) &&
              wire == "HTTP/1.1 202 Accepted\r\nContent-Length: 0\r\nX-Trace: ok\r\n\r\n",
          "HTTP response: canonical serializer emits bounded CRLF head");
    serializable.reason = "bad\r\nX-Evil: yes";
    CHECK(!vj::net::net_http_serialize_response_head_impl(serializable, &wire),
          "HTTP response: serializer rejects reason injection");
    serializable.reason = "Accepted";
    serializable.headers = {{"X-Test", "ok\r\nX-Evil: yes"}};
    CHECK(!vj::net::net_http_serialize_response_head_impl(serializable, &wire),
          "HTTP response: shared serializer rejects header injection");

    CHECK(vj::net::net_http_serialize_response_head_raw_impl(
              200, 1, "X-Trace: ok\r\n", true, 5, &wire) &&
              wire == "HTTP/1.1 200\r\nX-Trace: ok\r\nContent-Length: 5\r\n\r\n",
          "HTTP response: raw native serializer emits canonical bounded head");
    vj::net::VjHttpResponseHeadParser raw_parser;
    CHECK(raw_parser.feed(wire.data(), wire.size()) == vj::net::VjHttpParseState::Complete &&
              raw_parser.head().status_code == 200 &&
              raw_parser.head().content_length == std::optional<size_t>(5),
          "HTTP response: raw native serializer remains parser-compatible");
    CHECK(!vj::net::net_http_serialize_response_head_raw_impl(
              200, 1, "X-Test: ok\rX-Evil: yes\r\n", true, 0, &wire),
          "HTTP response: raw native serializer rejects header injection");
    CHECK(!vj::net::net_http_serialize_response_head_raw_impl(
              200, 1, "Content-Length: 5\r\n", true, 5, &wire),
          "HTTP response: raw native serializer rejects caller framing");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    vj::net::VjHttpResponseHeadParser native;
    constexpr std::string_view native_source = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
    CHECK(native.feed(native_source.data(), native_source.size()) ==
              vj::net::VjHttpParseState::Complete && native.head().status_code == 404,
          "HTTP response: native parser preserves status outside VM entry");
}

static void test_network_http_multi_message_protocol() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "HTTP multi-message: VM created");
    if (!vm) return;
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    vj::net::VjHttpRequestHeadParser requests;
    CHECK(!requests.reset() && requests.state() == vj::net::VjHttpParseState::NeedMore,
          "HTTP multi-message: incomplete request parser rejects reset");
    constexpr std::string_view request_pipeline =
        "GET /one HTTP/1.1\r\nHost: local\r\n\r\n"
        "GET /two HTTP/1.1\r\nHost: local\r\nConnection: close\r\n\r\n";
    CHECK(requests.feed(request_pipeline.data(), request_pipeline.size()) ==
              vj::net::VjHttpParseState::Complete && requests.head().target == "/one",
          "HTTP multi-message: first pipelined request completes exactly once");
    std::string second_request(requests.remainder());
    CHECK(requests.reset() && requests.error() == vj::net::VjHttpParseError::None &&
              requests.head().method.empty() && requests.remainder().empty(),
          "HTTP multi-message: request reset clears model error and remainder");
    CHECK(requests.feed(second_request.data(), second_request.size()) ==
              vj::net::VjHttpParseState::Complete && requests.head().target == "/two" &&
              !requests.head().keep_alive && requests.remainder().empty(),
          "HTTP multi-message: request remainder drives next keep-alive message");
    vj::net::VjHttpRequestHeadParser failed_request;
    failed_request.feed("BAD\n", 4);
    constexpr std::string_view valid_request = "GET /ok HTTP/1.1\r\nHost: local\r\n\r\n";
    CHECK(failed_request.reset() &&
              failed_request.feed(valid_request.data(), valid_request.size()) ==
                  vj::net::VjHttpParseState::Complete,
          "HTTP multi-message: failed request parser resets without stale diagnostics");

    vj::net::VjHttpResponseHeadParser responses;
    constexpr std::string_view response_pipeline =
        "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n"
        "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
    CHECK(responses.feed(response_pipeline.data(), response_pipeline.size()) ==
              vj::net::VjHttpParseState::Complete && responses.head().status_code == 200,
          "HTTP multi-message: first pipelined response completes exactly once");
    std::string second_response(responses.remainder());
    CHECK(responses.reset() && responses.head().status_code == 200 &&
              responses.remainder().empty(),
          "HTTP multi-message: response reset restores default model and storage");
    CHECK(responses.feed(second_response.data(), second_response.size()) ==
              vj::net::VjHttpParseState::Complete && responses.head().status_code == 204 &&
              responses.head().no_body && !responses.head().keep_alive,
          "HTTP multi-message: response remainder drives next bodyless message");
    vj::net::VjHttpResponseHeadParser partial_response;
    partial_response.feed("HTTP/1.1 20", 11);
    CHECK(!partial_response.reset() &&
              partial_response.state() == vj::net::VjHttpParseState::NeedMore,
          "HTTP multi-message: incomplete response parser retains partial state");

    vj::net::VjHttpRequestHead fixed_head;
    fixed_head.content_length = 3;
    vj::net::VjHttpBodyDecoder fixed(fixed_head, 16);
    CHECK(!fixed.reset(fixed_head),
          "HTTP multi-message: incomplete fixed body rejects reset");
    CHECK(fixed.feed("oneTWO", 6) == vj::net::VjHttpParseState::Complete &&
              fixed.body() == "one" && fixed.remainder() == "TWO",
          "HTTP multi-message: fixed body preserves exact next-body remainder");
    std::string second_fixed(fixed.remainder());
    CHECK(fixed.reset(fixed_head) && fixed.body().empty() && fixed.remainder().empty() &&
              fixed.error() == vj::net::VjHttpBodyError::None,
          "HTTP multi-message: fixed body reset clears payload and terminal state");
    CHECK(fixed.feed(second_fixed.data(), second_fixed.size()) ==
              vj::net::VjHttpParseState::Complete && fixed.body() == "TWO",
          "HTTP multi-message: fixed remainder completes next body without byte loss");

    vj::net::VjHttpRequestHead chunked_head;
    chunked_head.chunked = true;
    vj::net::VjHttpBodyDecoder chunked(chunked_head, 16);
    constexpr std::string_view chunk_pipeline =
        "3\r\none\r\n0\r\n\r\n3\r\nTWO\r\n0\r\n\r\n";
    CHECK(chunked.feed(chunk_pipeline.data(), chunk_pipeline.size()) ==
              vj::net::VjHttpParseState::Complete && chunked.body() == "one",
          "HTTP multi-message: first chunked body completes with pipelined remainder");
    std::string second_chunked(chunked.remainder());
    CHECK(chunked.reset(chunked_head) &&
              chunked.feed(second_chunked.data(), second_chunked.size()) ==
                  vj::net::VjHttpParseState::Complete && chunked.body() == "TWO" &&
              chunked.remainder().empty(),
          "HTTP multi-message: chunked reset clears framing and decodes next body");
    vj::net::VjHttpBodyDecoder failed_chunked(chunked_head, 16);
    failed_chunked.feed("z\r\n", 3);
    CHECK(failed_chunked.reset(fixed_head) &&
              failed_chunked.feed("new", 3) == vj::net::VjHttpParseState::Complete &&
              failed_chunked.body() == "new",
          "HTTP multi-message: failed chunked decoder resets to fixed framing cleanly");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    vj::net::VjHttpResponseHead native_head;
    native_head.no_body = true;
    native_head.status_code = 204;
    vj::net::VjHttpBodyDecoder native_body(native_head, 16);
    CHECK(native_body.state() == vj::net::VjHttpParseState::Complete &&
              native_body.reset(fixed_head) && native_body.state() ==
                  vj::net::VjHttpParseState::NeedMore,
          "HTTP multi-message: native bodyless decoder resets to framed body");
}

static void test_libuv_http_server_request_assembly() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv HTTP server: VM created");
    if (!vm) return;
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    auto run_request_case = [vm](bool native_case) {
        auto const server = vj::net::net_libuv_http_server_listen_impl("127.0.0.1", 0);
        int const port = vj::net::net_libuv_http_server_local_port_impl(server);
        CHECK(server != vj::net::VJ_NET_LIBUV_HTTP_SERVER_INVALID && port > 0,
              "libuv HTTP server: owner realm listener is live");
        int const client = open_loopback_client(port);
        CHECK(client >= 0, "libuv HTTP server: real loopback client connects");
        for (int turn = 0; turn < 32; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
        }
        constexpr std::string_view first =
            "POST /items?q=1 HTTP/1.1\r\nHost: local\r\nContent-Length: 5\r\nX-Trace: yes\r\n\r\nhe";
        CHECK(send_all_bytes(client, first),
              "libuv HTTP server: client sends partial request body");
        for (int turn = 0; turn < 32; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
        }
        CHECK_EQ(vj::net::net_libuv_http_server_pending_count_impl(server), 0u,
                 "libuv HTTP server: partial body is never queued");
        CHECK(send_all_bytes(client, "llo"),
              "libuv HTTP server: client completes request body");
        for (int turn = 0; turn < 128 &&
             vj::net::net_libuv_http_server_pending_count_impl(server) == 0; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            std::this_thread::yield();
        }
        vj::net::VjNetLibuvHttpRequest request;
        CHECK(vj::net::net_libuv_http_server_pop_request_impl(server, &request),
              "libuv HTTP server: complete request enters bounded owner queue");
        CHECK(request.method == "POST" && request.target == "/items?q=1" &&
                  request.body == "hello" && request.keep_alive,
              "libuv HTTP server: method target body and persistence survive assembly");
        auto const trace = std::find_if(
            request.headers.begin(), request.headers.end(), [](auto const& header) {
                return header.name == "x-trace";
            });
        CHECK(request.headers.size() == 3 && trace != request.headers.end() &&
                  trace->value == "yes",
              "libuv HTTP server: structured normalized headers survive assembly");
        CHECK(!vj::net::net_libuv_http_server_pop_request_impl(server, &request),
              "libuv HTTP server: request queue pops each record exactly once");

        int const malformed = open_loopback_client(port);
        CHECK(malformed >= 0 && send_all_bytes(malformed, "GET /bad HTTP/1.1\n\n"),
              "libuv HTTP server: malformed client reaches parser boundary");
        for (int turn = 0; turn < 64; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
        }
        CHECK_EQ(vj::net::net_libuv_http_server_pending_count_impl(server), 0u,
                 "libuv HTTP server: malformed request closes without queueing");
        ::close(malformed);

        int const abandoned = open_loopback_client(port);
        CHECK(abandoned >= 0 && send_all_bytes(abandoned, "POST /lost HTTP/1.1\r\nHost: local\r\n"),
              "libuv HTTP server: partial client reaches owned connection");
        ::close(abandoned);
        for (int turn = 0; turn < 64; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
        }
        CHECK_EQ(vj::net::net_libuv_http_server_pending_count_impl(server), 0u,
                 "libuv HTTP server: client close drops partial request state");

        if (!native_case) {
            std::vector<int> saturated_clients;
            for (size_t index = 0;
                 index < vj::net::VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS + 1; ++index) {
                int const saturated = open_loopback_client(port);
                if (saturated >= 0 &&
                    send_all_bytes(saturated, "GET /queued HTTP/1.1\r\nHost: local\r\n\r\n")) {
                    saturated_clients.push_back(saturated);
                } else if (saturated >= 0) {
                    ::close(saturated);
                }
                for (int turn = 0; turn < 4; ++turn) {
                    (void)vj_task_uv_pump();
                    (void)vj::net::net_libuv_http_server_process_ready_impl(server);
                }
            }
            for (int turn = 0; turn < 256; ++turn) {
                (void)vj_task_uv_pump();
                (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            }
            CHECK_EQ(vj::net::net_libuv_http_server_pending_count_impl(server),
                     vj::net::net_libuv_http_server_pending_high_water_impl(),
                     "libuv HTTP server: slow consumer queue stops at explicit high water");
            CHECK_EQ(saturated_clients.size(),
                     vj::net::VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS + 1,
                     "libuv HTTP server: saturation fixture reaches one negative request");
            for (int saturated : saturated_clients) ::close(saturated);
        }

        int worker_result = 0;
        int worker_port = -1;
        size_t worker_pending = 0;
        bool worker_popped = true;
        vj::net::VjNetLibuvHttpReplyHandle worker_reply =
            vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID;
        std::thread worker([&]() {
            if (!native_case) {
                VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
                worker_result =
                    vj::net::net_libuv_http_server_process_ready_impl(server);
                worker_port = vj::net::net_libuv_http_server_local_port_impl(server);
                worker_pending =
                    vj::net::net_libuv_http_server_pending_count_impl(server);
                vj::net::VjNetLibuvHttpRequest worker_request;
                worker_popped =
                    vj::net::net_libuv_http_server_pop_request_impl(server, &worker_request);
                worker_reply = vj::net::net_libuv_http_server_reply_impl(
                    server, request.connection, 200, {}, "worker", 6);
                vj::vm::vj_vm_native_leave_impl(worker_previous);
            } else {
                worker_result = vj::net::net_libuv_http_server_process_ready_impl(server);
            }
        });
        worker.join();
        CHECK_EQ(worker_result, -1,
                 "libuv HTTP server: non-owner thread cannot process server state");
        if (!native_case) {
            CHECK_EQ(worker_port, -1,
                     "libuv HTTP server: non-owner cannot inspect listener state");
            CHECK_EQ(worker_pending, static_cast<size_t>(0),
                     "libuv HTTP server: non-owner cannot inspect request queue");
            CHECK(!worker_popped,
                  "libuv HTTP server: non-owner cannot pop an owner request");
            CHECK_EQ(worker_reply, vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                     "libuv HTTP server: non-owner cannot commit a response");
        }
        CHECK(vj::net::net_libuv_http_server_close_impl(server),
              "libuv HTTP server: explicit close owns listener and connections");
        CHECK_EQ(vj::net::net_libuv_http_server_count_impl(), 0u,
                 "libuv HTTP server: close removes owner server record");
        ::close(client);
        for (int turn = 0; turn < 32; ++turn) (void)vj_task_uv_pump();
        CHECK(native_case || vj::net::net_libuv_transport_listener_count_impl() == 0,
              "libuv HTTP server: VM listener close reaches transport registry");
    };

    run_request_case(false);
    auto const shutdown_server =
        vj::net::net_libuv_http_server_listen_impl("127.0.0.1", 0);
    CHECK(shutdown_server != vj::net::VJ_NET_LIBUV_HTTP_SERVER_INVALID,
          "libuv HTTP server: VM shutdown fixture owns a live listener");
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    CHECK_EQ(vj::net::net_libuv_http_server_realm_count_impl(), 0u,
             "libuv HTTP server: VM shutdown removes HTTP owner realm");
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), 0u,
             "libuv HTTP server: VM shutdown drains transport owner realm");
    run_request_case(true);
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_http_server_count_impl(), 0u,
             "libuv HTTP server: native cleanup leaves no HTTP server record");
    CHECK_EQ(vj::net::net_libuv_http_server_realm_count_impl(), 0u,
             "libuv HTTP server: native cleanup removes HTTP owner realm");
#endif
}

static void test_libuv_http_server_reply_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv HTTP reply: VM created");
    if (!vm) return;
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    auto run_reply_case = [](bool native_case) {
        auto const server = vj::net::net_libuv_http_server_listen_impl("127.0.0.1", 0);
        int const port = vj::net::net_libuv_http_server_local_port_impl(server);
        int const client = open_loopback_client(port);
        CHECK(server != vj::net::VJ_NET_LIBUV_HTTP_SERVER_INVALID && client >= 0,
              "libuv HTTP reply: real owner server and client are live");
        CHECK(send_all_bytes(client, "GET /reply HTTP/1.1\r\nHost: local\r\n\r\n"),
              "libuv HTTP reply: client submits request");
        for (int turn = 0; turn < 128 &&
             vj::net::net_libuv_http_server_pending_count_impl(server) == 0; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            std::this_thread::yield();
        }
        vj::net::VjNetLibuvHttpRequest request;
        CHECK(vj::net::net_libuv_http_server_pop_request_impl(server, &request) &&
                  request.target == "/reply",
              "libuv HTTP reply: owner pops one delayed-reply request");
        pollfd no_reply{client, POLLIN, 0};
        CHECK(::poll(&no_reply, 1, 0) == 0,
              "libuv HTTP reply: no response is written before owner admission");
        std::vector<vj::net::VjHttpProtocolHeader> headers{{"X-Test", "ok"}};
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 99, headers, "bad", 3),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: invalid status is rejected before write");
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 101, headers, nullptr, 0),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: informational status cannot consume final reply");
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 204, headers, "hidden", 6),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: no-body status rejects hidden payload");
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, 999999, 200, headers, "bad", 3),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: unknown connection is rejected");
        std::vector<vj::net::VjHttpProtocolHeader> framing{{"Content-Length", "3"}};
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 200, framing, "bad", 3),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: caller framing headers are rejected");
        std::vector<vj::net::VjHttpProtocolHeader> injected{{"X-Test", "ok\r\nX-Evil: yes"}};
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 200, injected, "bad", 3),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: response header injection fails closed");
        std::string oversized(vj::net::net_libuv_transport_write_high_water_impl(), 'x');
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 200, {}, oversized.data(), oversized.size()),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: response over write high water is rejected");
        std::string owned_oversized(
            vj::net::net_libuv_transport_write_high_water_impl(), 'y');
        CHECK_EQ(vj::net::net_libuv_http_server_reply_owned_impl(
                     server, request.connection, 200, {}, std::move(owned_oversized)),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: owned response over write high water is rejected");

        auto const reply = native_case
            ? vj::net::net_libuv_http_server_reply_owned_raw_impl(
                  server, request.connection, 200, "X-Test: ok\r\n", std::string("hello"))
            : vj::net::net_libuv_http_server_reply_owned_impl(
                  server, request.connection, 200, headers, std::string("hello"));
        CHECK(reply != vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID &&
                  vj::net::net_libuv_http_server_reply_state_impl(server, reply) ==
                      vj::net::VjNetLibuvHttpReplyState::Pending,
              "libuv HTTP reply: owned response enters one pending write ledger");
        CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                     server, request.connection, 200, headers, "again", 5),
                 vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                 "libuv HTTP reply: duplicate reply is rejected exactly once");
        constexpr std::string_view buffered_request =
            "GET /buffered HTTP/1.1\r\nHost: local\r\n\r\n";
        CHECK(send_all_bytes(client, buffered_request),
              "libuv HTTP reply: next request arrives before owner observes write completion");
        // Deliver transport events without advancing the HTTP owner. Both the
        // completed write and the next request must survive one readiness turn.
        for (int turn = 0; turn < 128 &&
             vj::net::net_libuv_transport_read_available_impl(request.connection) <
                 buffered_request.size(); ++turn) {
            (void)vj_task_uv_pump();
            std::this_thread::yield();
        }
        CHECK_EQ(vj::net::net_libuv_transport_read_available_impl(request.connection),
                 buffered_request.size(),
                 "libuv HTTP reply: next request is already buffered in transport");
        for (int turn = 0; turn < 128 &&
             vj::net::net_libuv_http_server_reply_state_impl(server, reply) ==
                 vj::net::VjNetLibuvHttpReplyState::Pending; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            std::this_thread::yield();
        }
        CHECK(vj::net::net_libuv_http_server_reply_state_impl(server, reply) ==
                  vj::net::VjNetLibuvHttpReplyState::Completed,
              "libuv HTTP reply: write completion reaches terminal state");
        constexpr std::string_view expected =
            "HTTP/1.1 200\r\nX-Test: ok\r\nContent-Length: 5\r\n\r\nhello";
        std::vector<char> response(expected.size());
        CHECK(receive_exact_bytes(client, response.data(), response.size()) &&
                  std::string_view(response.data(), response.size()) == expected,
              "libuv HTTP reply: owned response preserves canonical head and exact body");

        CHECK_EQ(vj::net::net_libuv_http_server_pending_count_impl(server), 1u,
                 "libuv HTTP reply: write completion publishes buffered request without another event");
        vj::net::VjNetLibuvHttpRequest buffered;
        bool const popped = vj::net::net_libuv_http_server_pop_request_impl(server, &buffered);
        CHECK(popped && buffered.target == "/buffered",
              "libuv HTTP reply: buffered keep-alive request is delivered exactly once");
        if (!popped) {
            (void)vj::net::net_libuv_http_server_close_impl(server);
            ::close(client);
            return;
        }
        auto const buffered_reply = vj::net::net_libuv_http_server_reply_impl(
            server, buffered.connection, 200, {}, "next", 4);
        for (int turn = 0; turn < 128 &&
             vj::net::net_libuv_http_server_reply_state_impl(server, buffered_reply) ==
                 vj::net::VjNetLibuvHttpReplyState::Pending; ++turn) {
            (void)vj_task_uv_pump();
            (void)vj::net::net_libuv_http_server_process_ready_impl(server);
        }
        constexpr std::string_view expected_buffered =
            "HTTP/1.1 200\r\nContent-Length: 4\r\n\r\nnext";
        std::vector<char> buffered_response(expected_buffered.size());
        CHECK(receive_exact_bytes(client, buffered_response.data(), buffered_response.size()) &&
                  std::string_view(buffered_response.data(), buffered_response.size()) == expected_buffered,
              "libuv HTTP reply: buffered request receives its own exact response");
        CHECK_EQ(vj::net::net_libuv_http_server_pending_count_impl(server), 0u,
                 "libuv HTTP reply: buffered request is not duplicated");

        if (!native_case) {
            CHECK(send_all_bytes(client, "HEAD /head HTTP/1.1\r\nHost: local\r\n\r\n"),
                  "libuv HTTP reply: keep-alive connection submits HEAD request");
            for (int turn = 0; turn < 128 &&
                 vj::net::net_libuv_http_server_pending_count_impl(server) == 0; ++turn) {
                (void)vj_task_uv_pump();
                (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            }
            vj::net::VjNetLibuvHttpRequest head_request;
            CHECK(vj::net::net_libuv_http_server_pop_request_impl(server, &head_request) &&
                      head_request.method == "HEAD",
                  "libuv HTTP reply: completed write transitions to next request");
            auto const head_reply = vj::net::net_libuv_http_server_reply_impl(
                server, head_request.connection, 200, {}, "secret", 6);
            for (int turn = 0; turn < 128 &&
                 vj::net::net_libuv_http_server_reply_state_impl(server, head_reply) ==
                     vj::net::VjNetLibuvHttpReplyState::Pending; ++turn) {
                (void)vj_task_uv_pump();
                (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            }
            constexpr std::string_view expected_head =
                "HTTP/1.1 200\r\nContent-Length: 6\r\n\r\n";
            std::vector<char> head_response(expected_head.size());
            CHECK(receive_exact_bytes(client, head_response.data(), head_response.size()) &&
                      std::string_view(head_response.data(), head_response.size()) == expected_head,
                  "libuv HTTP reply: HEAD sends metadata without response body");
            pollfd no_head_body{client, POLLIN, 0};
            CHECK(::poll(&no_head_body, 1, 0) == 0,
                  "libuv HTTP reply: HEAD body bytes never reach transport");

            int const aborted = open_loopback_client(port);
            CHECK(aborted >= 0 &&
                      send_all_bytes(aborted, "GET /abort HTTP/1.1\r\nHost: local\r\n\r\n"),
                  "libuv HTTP reply: abort fixture submits request");
            for (int turn = 0; turn < 128 &&
                 vj::net::net_libuv_http_server_pending_count_impl(server) == 0; ++turn) {
                (void)vj_task_uv_pump();
                (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            }
            vj::net::VjNetLibuvHttpRequest aborted_request;
            CHECK(vj::net::net_libuv_http_server_pop_request_impl(server, &aborted_request),
                  "libuv HTTP reply: abort fixture reaches owner");
            ::close(aborted);
            for (int turn = 0; turn < 128; ++turn) {
                (void)vj_task_uv_pump();
                (void)vj::net::net_libuv_http_server_process_ready_impl(server);
            }
            CHECK_EQ(vj::net::net_libuv_http_server_reply_impl(
                         server, aborted_request.connection, 200, {}, "late", 4),
                     vj::net::VJ_NET_LIBUV_HTTP_REPLY_INVALID,
                     "libuv HTTP reply: client abort rejects late owner reply");
        }

        CHECK(vj::net::net_libuv_http_server_close_impl(server),
              "libuv HTTP reply: server close owns all reply connections");
        ::close(client);
        for (int turn = 0; turn < 64; ++turn) (void)vj_task_uv_pump();
    };

    run_reply_case(false);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    run_reply_case(true);
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_http_server_realm_count_impl(), 0u,
             "libuv HTTP reply: VM/native cleanup leaves no HTTP owner realm");
#endif
}

struct LibuvHttpFacadeCallbackCapture {
    std::thread::id owner_thread;
    std::thread::id callback_thread;
    int count = 0;
    bool replied = false;
    std::string last_sequence;
};

static void capture_libuv_http_facade_request(
    void* opaque, VjPendingRequest* request) {
    auto* const capture = static_cast<LibuvHttpFacadeCallbackCapture*>(opaque);
    capture->callback_thread = std::this_thread::get_id();
    capture->count += 1;
    capture->last_sequence.clear();
    if (request && request->header_fields) {
        for (size_t index = 0; index < request->header_count; ++index) {
            if (request->header_fields[index].key &&
                std::strcmp(request->header_fields[index].key, "x-sequence") == 0) {
                capture->last_sequence = request->header_fields[index].value
                    ? request->header_fields[index].value : "";
                break;
            }
        }
    }
    capture->replied = request && request->uri &&
        std::strcmp(request->uri, "/callback") == 0 &&
        vj_backend_server_reply_request(
            request, 200, "X-Mode: callback\r\n", "callback", 8, "text/plain");
}

static void test_libuv_http_server_public_facade() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;
    CHECK_EQ(vj_backend_listen("https://127.0.0.1:443"), -1,
             "libuv HTTP facade: unsupported listen scheme fails closed");
    CHECK_EQ(vj_backend_server_poll(-1, 0, nullptr), 0,
             "libuv HTTP facade: invalid server poll fails closed");

    auto run_facade_case = []() {
        int port = 0;
        int reservation = open_loopback_listener(&port);
        CHECK(reservation >= 0 && port > 0,
              "libuv HTTP facade: reserves a real loopback port");
        if (reservation < 0) return;
        ::close(reservation);
        std::string const url = "http://127.0.0.1:" + std::to_string(port);
        int const server = vj_backend_listen(url.c_str());
        CHECK(server >= 0 && vj_backend_has_active_http_servers(),
              "libuv HTTP facade: public listen owns an active libuv server");
        if (server < 0) return;

        int const first_client = open_loopback_client(port);
        int const second_client = open_loopback_client(port);
        CHECK(first_client >= 0 && second_client >= 0 &&
                  send_all_bytes(first_client,
                      "GET /first HTTP/1.1\r\nHost: local\r\nX-Order: one\r\n\r\n") &&
                  send_all_bytes(second_client,
                      "GET /second HTTP/1.1\r\nHost: local\r\nX-Order: two\r\n\r\n"),
              "libuv HTTP facade: two concurrent real requests reach the listener");
        VjPendingRequest requests[2]{};
        int received = 0;
        for (int turn = 0; turn < 32 && received < 2; ++turn) {
            VjPendingRequest candidate{};
            (void)vj_backend_server_poll(server, 100, &candidate);
            if (candidate.method) requests[received++] = candidate;
        }
        CHECK_EQ(received, 2,
                 "libuv HTTP facade: poll exports two independently owned requests");
        CHECK(received < 2 ||
                  (requests[0].abi_version == VJ_PENDING_REQUEST_ABI_VERSION &&
                   requests[1].abi_version == VJ_PENDING_REQUEST_ABI_VERSION &&
                   requests[0].conn_id != requests[1].conn_id),
              "libuv HTTP facade: stable ABI preserves distinct opaque connections");
        char* order = received > 0
            ? vj_backend_get_header(server, requests[0].conn_id, "x-order") : nullptr;
        CHECK(order && (std::strcmp(order, "one") == 0 ||
                        std::strcmp(order, "two") == 0),
              "libuv HTTP facade: structured headers remain case-insensitive");
        vj_heap_free(order);
        pollfd no_reply{first_client, POLLIN, 0};
        CHECK(::poll(&no_reply, 1, 0) == 0,
              "libuv HTTP facade: delayed owner reply writes no early bytes");
        bool first_reply = false;
        bool duplicate_reply = true;
        bool second_reply = false;
        if (received == 2) {
            first_reply = vj_backend_server_reply_request(
                &requests[0], 200, "X-Test: first\r\n", "one", 3, "text/plain");
            duplicate_reply = vj_backend_server_reply_request(
                &requests[0], 200, nullptr, "again", 5, "text/plain");
            second_reply = vj_backend_server_reply_request(
                &requests[1], 201, "X-Test: second\r\n", "two", 3, "text/plain");
        }
        CHECK(first_reply && !duplicate_reply && second_reply,
              "libuv HTTP facade: delayed replies are admitted exactly once");
        for (int turn = 0; turn < 16; ++turn) {
            (void)vj_backend_poll_active_http_servers(10);
        }
        pollfd first_ready{first_client, POLLIN, 0};
        pollfd second_ready{second_client, POLLIN, 0};
        CHECK(::poll(&first_ready, 1, 2000) > 0 &&
                  ::poll(&second_ready, 1, 2000) > 0,
              "libuv HTTP facade: both concurrent replies reach real clients");
        for (auto& request : requests) vj_backend_pending_request_release(&request);
        ::close(first_client);
        ::close(second_client);

        LibuvHttpFacadeCallbackCapture capture{
            std::this_thread::get_id(), std::thread::id{}, 0, false, {}};
        CHECK(vj_backend_server_set_request_callback(
                  server, capture_libuv_http_facade_request, &capture),
              "libuv HTTP facade: owner callback registration succeeds");
        int const callback_client = open_loopback_client(port);
        CHECK(callback_client >= 0 && send_all_bytes(
                  callback_client,
                  "GET /callback HTTP/1.1\r\nHost: local\r\n"
                  "X-Sequence: first\r\n\r\n"),
              "libuv HTTP facade: callback request reaches a real connection");
        for (int turn = 0; turn < 32 && capture.count == 0; ++turn) {
            (void)vj_backend_poll_active_http_servers(100);
        }
        CHECK(capture.count == 1 && capture.replied &&
                  capture.callback_thread == capture.owner_thread,
              "libuv HTTP facade: callback dispatch and reply stay on owner thread");
        constexpr std::string_view callback_response =
            "HTTP/1.1 200\r\nX-Mode: callback\r\nContent-Type: text/plain\r\n"
            "Content-Length: 8\r\n\r\ncallback";
        std::vector<char> callback_bytes(callback_response.size());
        for (int turn = 0; turn < 16; ++turn) {
            (void)vj_backend_poll_active_http_servers(10);
        }
        CHECK(receive_exact_bytes(
                  callback_client, callback_bytes.data(), callback_bytes.size()) &&
                  std::string_view(callback_bytes.data(), callback_bytes.size()) ==
                      callback_response && capture.last_sequence == "first",
              "libuv HTTP facade: callback reply preserves canonical wire bytes");

        CHECK(send_all_bytes(
                  callback_client,
                  "GET /callback HTTP/1.1\r\nHost: local\r\n"
                  "X-Sequence: second\r\n\r\n"),
              "libuv HTTP facade: the same keep-alive connection submits a second callback request");
        for (int turn = 0; turn < 32 && capture.count < 2; ++turn) {
            (void)vj_backend_poll_active_http_servers(100);
        }
        CHECK(capture.count == 2 && capture.replied &&
                  capture.last_sequence == "second" &&
                  capture.callback_thread == capture.owner_thread,
              "libuv HTTP facade: connection-owned request record is refreshed for keep-alive callback reuse");
        std::vector<char> second_callback_bytes(callback_response.size());
        for (int turn = 0; turn < 16; ++turn) {
            (void)vj_backend_poll_active_http_servers(10);
        }
        CHECK(receive_exact_bytes(
                  callback_client, second_callback_bytes.data(), second_callback_bytes.size()) &&
                  std::string_view(second_callback_bytes.data(), second_callback_bytes.size()) ==
                      callback_response,
              "libuv HTTP facade: reused callback request receives a complete second response");
        ::close(callback_client);
        CHECK(vj_backend_server_set_request_callback(server, nullptr, nullptr),
              "libuv HTTP facade: callback ownership unregisters explicitly");

        int const active_client = open_loopback_client(port);
        CHECK(active_client >= 0 && send_all_bytes(
                  active_client,
                  "POST /stop HTTP/1.1\r\nHost: local\r\nContent-Length: 4\r\n\r\nx"),
              "libuv HTTP facade: stop-race client leaves an active partial request");
        (void)vj_backend_poll_active_http_servers(10);
        CHECK(vj_backend_server_stop(server) &&
                  !vj_backend_server_stop(server) &&
                  !vj_backend_has_active_http_servers(),
              "libuv HTTP facade: stop drains once and duplicate stop fails safely");
        ::close(active_client);
        for (int turn = 0; turn < 16; ++turn) (void)vj_task_uv_pump();
    };

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv HTTP facade: VM owner exists");
    if (!vm) return;
    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    run_facade_case();
    int port = 0;
    int reservation = open_loopback_listener(&port);
    if (reservation >= 0) ::close(reservation);
    std::string const shutdown_url =
        "http://127.0.0.1:" + std::to_string(port);
    CHECK(port > 0 && vj_backend_listen(shutdown_url.c_str()) >= 0,
          "libuv HTTP facade: VM shutdown owns a live public server");
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
    CHECK(!vj_backend_has_active_http_servers(),
          "libuv HTTP facade: VM destruction removes public server records");

    run_facade_case();
    vj_task_uv_cleanup();
    CHECK(!vj_backend_has_active_http_servers(),
          "libuv HTTP facade: native cleanup leaves no public server records");
#endif
}

static void test_libuv_transport_tcp_bounded_write_lifecycle() {
#ifdef VJ_OS_WINDOWS
    return;
#else
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv TCP write: baseline ledger available");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv TCP write: VM created");
    if (!vm) return;

    VjVM* previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    vj::net::VjNetLibuvTransportHandle const listener =
        vj::net::net_libuv_transport_listen_tcp_impl("127.0.0.1", 0);
    int const port = vj::net::net_libuv_transport_local_port_impl(listener);
    int raw_peer = open_loopback_client(port);
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const accepted =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    CHECK(listener != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID && raw_peer >= 0 &&
              accepted != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID,
          "libuv TCP write: VM owner accepts a real loopback peer");

    char one = 'x';
    CHECK_EQ(vj::net::net_libuv_transport_write_tcp_impl(listener, &one, 1),
             vj::net::VJ_NET_LIBUV_WRITE_INVALID,
             "libuv TCP write: listener handle cannot submit bytes");
    CHECK_EQ(vj::net::net_libuv_transport_write_tcp_impl(999999, &one, 1),
             vj::net::VJ_NET_LIBUV_WRITE_INVALID,
             "libuv TCP write: unknown handle fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_write_tcp_impl(accepted, nullptr, 1),
             vj::net::VJ_NET_LIBUV_WRITE_INVALID,
             "libuv TCP write: null payload fails closed");
    CHECK_EQ(vj::net::net_libuv_transport_write_tcp_impl(accepted, &one, 0),
             vj::net::VJ_NET_LIBUV_WRITE_INVALID,
             "libuv TCP write: empty payload fails closed");
    std::vector<std::uint8_t> oversized(
        vj::net::net_libuv_transport_write_high_water_impl() + 1, 0x5a);
    CHECK_EQ(vj::net::net_libuv_transport_write_tcp_impl(
                 accepted, oversized.data(), oversized.size()),
             vj::net::VJ_NET_LIBUV_WRITE_INVALID,
             "libuv TCP write: one over-limit payload is rejected before allocation");

    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj::net::VjNetLibuvWriteHandle worker_write = 1;
    vj::net::VjNetLibuvTcpWriteState worker_state =
        vj::net::VjNetLibuvTcpWriteState::Pending;
    std::thread worker([&]() {
        VjVM* const worker_previous = vj::vm::vj_vm_native_enter_impl(vm);
        worker_write = vj::net::net_libuv_transport_write_tcp_impl(accepted, &one, 1);
        worker_state = vj::net::net_libuv_transport_write_state_impl(worker_write);
        vj::vm::vj_vm_native_leave_impl(worker_previous);
    });
    worker.join();
    CHECK(worker_write == vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              worker_state == vj::net::VjNetLibuvTcpWriteState::Invalid,
          "libuv TCP write: non-owner VM thread cannot submit or inspect writes");

    previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    CHECK(vj::net::net_libuv_transport_start_read_impl(accepted) &&
              send_all_bytes(raw_peer, "echo"),
          "libuv TCP write: real peer starts one full-duplex echo exchange");
    (void)vj_task_uv_run_once();
    char echo_payload[4]{};
    CHECK_EQ(vj::net::net_libuv_transport_read_copy_impl(
                 accepted, echo_payload, sizeof(echo_payload)),
             sizeof(echo_payload),
             "libuv TCP write: accepted connection reads the echo payload");
    vj::net::VjNetLibuvWriteHandle const echo_write =
        vj::net::net_libuv_transport_write_tcp_impl(
            accepted, echo_payload, sizeof(echo_payload));
    CHECK(echo_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID,
          "libuv TCP write: accepted connection submits the same bytes back");
    (void)vj_task_uv_run_once();
    char echo_result[4]{};
    CHECK(receive_exact_bytes(raw_peer, echo_result, sizeof(echo_result)) &&
              std::memcmp(echo_result, "echo", sizeof(echo_result)) == 0 &&
              vj::net::net_libuv_transport_write_state_impl(echo_write) ==
                  vj::net::VjNetLibuvTcpWriteState::Completed,
          "libuv TCP write: real peer receives exact echoed bytes");

    char mutable_payload[] = "alpha";
    vj::net::VjNetLibuvWriteHandle const copied_write =
        vj::net::net_libuv_transport_write_tcp_impl(
            accepted, mutable_payload, sizeof(mutable_payload) - 1);
    std::memcpy(mutable_payload, "xxxxx", sizeof(mutable_payload) - 1);
    CHECK(copied_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              vj::net::net_libuv_transport_write_state_impl(copied_write) ==
                  vj::net::VjNetLibuvTcpWriteState::Pending &&
              vj::net::net_libuv_transport_queued_write_bytes_impl(accepted) == 5,
          "libuv TCP write: request owns a copied payload while Pending");
    (void)vj_task_uv_run_once();
    char copied_bytes[5]{};
    CHECK(receive_exact_bytes(raw_peer, copied_bytes, sizeof(copied_bytes)) &&
              std::memcmp(copied_bytes, "alpha", sizeof(copied_bytes)) == 0,
          "libuv TCP write: peer receives original bytes after caller mutation");
    CHECK(vj::net::net_libuv_transport_write_state_impl(copied_write) ==
              vj::net::VjNetLibuvTcpWriteState::Completed &&
              vj::net::net_libuv_transport_queued_write_bytes_impl(accepted) == 0,
          "libuv TCP write: completion retires payload and queued bytes");

    vj::net::VjNetLibuvWriteHandle const partial_one =
        vj::net::net_libuv_transport_write_tcp_impl(accepted, "ab", 2);
    vj::net::VjNetLibuvWriteHandle const partial_two =
        vj::net::net_libuv_transport_write_tcp_impl(accepted, "cdef", 4);
    CHECK(partial_one != vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              partial_two != vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              vj::net::net_libuv_transport_queued_write_bytes_impl(accepted) == 6,
          "libuv TCP write: multiple partial requests share bounded accounting");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    char partial_bytes[6]{};
    CHECK(receive_exact_bytes(raw_peer, partial_bytes, sizeof(partial_bytes)) &&
              std::memcmp(partial_bytes, "abcdef", sizeof(partial_bytes)) == 0,
          "libuv TCP write: real peer receives partial requests in order");
    CHECK(vj::net::net_libuv_transport_write_state_impl(partial_one) ==
              vj::net::VjNetLibuvTcpWriteState::Completed &&
              vj::net::net_libuv_transport_write_state_impl(partial_two) ==
                  vj::net::VjNetLibuvTcpWriteState::Completed,
          "libuv TCP write: each partial request completes independently");

    size_t const high_water = vj::net::net_libuv_transport_write_high_water_impl();
    std::vector<std::uint8_t> full_queue(high_water, 0x6b);
    vj::net::VjNetLibuvWriteHandle const full_write =
        vj::net::net_libuv_transport_write_tcp_impl(
            accepted, full_queue.data(), full_queue.size());
    CHECK(full_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              vj::net::net_libuv_transport_queued_write_bytes_impl(accepted) == high_water,
          "libuv TCP write: queue admits exactly the documented high-water bytes");
    CHECK_EQ(vj::net::net_libuv_transport_write_tcp_impl(accepted, &one, 1),
             vj::net::VJ_NET_LIBUV_WRITE_INVALID,
             "libuv TCP write: backpressure rejects bytes above high-water");
    (void)vj_task_uv_run_once();
    std::vector<std::uint8_t> full_received(high_water);
    CHECK(receive_exact_bytes(raw_peer, full_received.data(), full_received.size()) &&
              full_received == full_queue,
          "libuv TCP write: high-water payload reaches the real peer intact");
    CHECK(vj::net::net_libuv_transport_write_state_impl(full_write) ==
              vj::net::VjNetLibuvTcpWriteState::Completed &&
              vj::net::net_libuv_transport_queued_write_bytes_impl(accepted) == 0,
          "libuv TCP write: completion releases backpressure capacity");

    vj::net::VjNetLibuvWriteHandle const closing_write =
        vj::net::net_libuv_transport_write_tcp_impl(
            accepted, full_queue.data(), full_queue.size());
    CHECK(closing_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              vj::net::net_libuv_transport_close_impl(accepted),
          "libuv TCP write: close-with-write enters central handle close");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    CHECK(vj::net::net_libuv_transport_write_state_impl(closing_write) ==
              vj::net::VjNetLibuvTcpWriteState::Cancelled,
          "libuv TCP write: close-with-write leaves Cancelled request tombstone");
    ::close(raw_peer);

    int reset_peer = open_loopback_client(port);
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const reset_connection =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    close_with_reset(&reset_peer);
    vj::net::VjNetLibuvWriteHandle const reset_write =
        vj::net::net_libuv_transport_write_tcp_impl(reset_connection, &one, 1);
    CHECK(reset_connection != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              reset_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID,
          "libuv TCP write: real peer-reset request is admitted asynchronously");
    (void)vj_task_uv_run_once();
    (void)vj_task_uv_pump();
    bool reset_failed =
        vj::net::net_libuv_transport_write_state_impl(reset_write) ==
        vj::net::VjNetLibuvTcpWriteState::Failed;
    if (!reset_failed) {
        vj::net::VjNetLibuvWriteHandle const reset_probe =
            vj::net::net_libuv_transport_write_tcp_impl(reset_connection, &one, 1);
        if (reset_probe != vj::net::VJ_NET_LIBUV_WRITE_INVALID) {
            (void)vj_task_uv_run_once();
            (void)vj_task_uv_pump();
            reset_failed =
                vj::net::net_libuv_transport_write_state_impl(reset_probe) ==
                vj::net::VjNetLibuvTcpWriteState::Failed;
        } else {
            reset_failed =
                vj::net::net_libuv_transport_connection_state_impl(reset_connection) ==
                vj::net::VjNetLibuvTcpConnectionState::Failed;
        }
    }
    CHECK(reset_failed &&
              vj::net::net_libuv_transport_connection_state_impl(reset_connection) ==
                  vj::net::VjNetLibuvTcpConnectionState::Failed,
          "libuv TCP write: peer reset fails request and closes connection");

    int shutdown_peer = open_loopback_client(port);
    (void)vj_task_uv_run_once();
    vj::net::VjNetLibuvTransportHandle const shutdown_connection =
        vj::net::net_libuv_transport_accept_tcp_impl(listener);
    vj::net::VjNetLibuvWriteHandle const shutdown_write =
        vj::net::net_libuv_transport_write_tcp_impl(
            shutdown_connection, full_queue.data(), full_queue.size());
    CHECK(shutdown_peer >= 0 &&
              shutdown_connection != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              shutdown_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID,
          "libuv TCP write: VM shutdown fixture has a pending write");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv TCP write: VM owner begins shutdown with write pending");
    vj_task_uv_cleanup_vm(vm);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP write: VM shutdown drains write request and handles");
    ::close(shutdown_peer);
    vj_vm_destroy(vm);

    int native_port = 0;
    int native_listener = open_loopback_listener(&native_port);
    vj::net::VjNetLibuvTransportHandle const native_client =
        vj::net::net_libuv_transport_connect_tcp_impl("127.0.0.1", native_port);
    (void)vj_task_uv_run_once();
    int native_peer = native_listener >= 0
        ? ::accept(native_listener, nullptr, nullptr)
        : -1;
    vj::net::VjNetLibuvWriteHandle const native_write =
        vj::net::net_libuv_transport_write_tcp_impl(native_client, "native", 6);
    CHECK(native_listener >= 0 && native_peer >= 0 &&
              native_client != vj::net::VJ_NET_LIBUV_TRANSPORT_INVALID &&
              native_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID,
          "libuv TCP write: native client submits to real host listener");
    (void)vj_task_uv_run_once();
    char native_bytes[6]{};
    CHECK(receive_exact_bytes(native_peer, native_bytes, sizeof(native_bytes)) &&
              std::memcmp(native_bytes, "native", sizeof(native_bytes)) == 0,
          "libuv TCP write: real native peer receives exact client bytes");
    CHECK(vj::net::net_libuv_transport_write_state_impl(native_write) ==
              vj::net::VjNetLibuvTcpWriteState::Completed,
          "libuv TCP write: native client request completes");
    vj::net::VjNetLibuvWriteHandle const native_shutdown_write =
        vj::net::net_libuv_transport_write_tcp_impl(
            native_client, full_queue.data(), full_queue.size());
    CHECK(native_shutdown_write != vj::net::VJ_NET_LIBUV_WRITE_INVALID &&
              vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv TCP write: native shutdown begins with request pending");
    vj_task_uv_cleanup();
    CHECK_EQ(vj::net::net_libuv_transport_realm_count_impl(), static_cast<size_t>(0),
             "libuv TCP write: native shutdown drains write request and connection");
    if (native_peer >= 0) ::close(native_peer);
    if (native_listener >= 0) ::close(native_listener);

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv TCP write: final ledger available");
    CHECK_EQ(after.handles_registered - before.handles_registered,
             after.handles_closed - before.handles_closed,
             "libuv TCP write: every listener and connection handle closes once");
    CHECK_EQ(after.requests_registered - before.requests_registered,
             after.requests_completed - before.requests_completed,
             "libuv TCP write: every connect and write request completes once");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv TCP write: cancellation never double-enters uv_close");
#endif
}

static void test_libuv_realm_close_ledger_balances() {
    if (!vj_task_uv_available()) return;

    VjTaskUvLedgerStats before{};
    CHECK(vj_task_uv_ledger_stats(&before),
          "libuv close ledger: baseline stats available");

    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "libuv close ledger: VM created");
    if (!vm) return;

    std::atomic<int> callback_count{0};
    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);

    vj_task_uv_fail_next(VJ_TASK_UV_FAILURE_TCP_CLIENT_INIT);
    VjPromise* const failed_tcp_promise = vj_promise_create();
    bool const failed_tcp_started = failed_tcp_promise &&
        vj_task_uv_start_tcp_loopback(failed_tcp_promise, vj_value_int(-1).bits);
    CHECK(!failed_tcp_started,
          "libuv close ledger: partial TCP initialization fails admission");
    if (failed_tcp_promise) vj_promise_destroy(failed_tcp_promise);

    vj_task_uv_fail_next(VJ_TASK_UV_FAILURE_UDP_CLIENT_INIT);
    VjPromise* const failed_udp_promise = vj_promise_create();
    bool const failed_udp_started = failed_udp_promise &&
        vj_task_uv_start_udp_loopback(failed_udp_promise, vj_value_int(-2).bits);
    CHECK(!failed_udp_started,
          "libuv close ledger: partial UDP initialization fails admission");
    if (failed_udp_promise) vj_promise_destroy(failed_udp_promise);

    vj_task_uv_fail_next(VJ_TASK_UV_FAILURE_IMMEDIATE_IDLE_INIT);
    CHECK(!vj_task_uv_schedule_immediate(count_libuv_callback, &callback_count),
          "libuv close ledger: partial immediate initialization fails admission");

    VjPromise* const timer_promise = vj_promise_create();
    VjFuture* const timer_future = timer_promise ? timer_promise->future : nullptr;
    if (timer_future) vj_future_retain(timer_future);
    bool const timer_started = timer_promise &&
        vj_task_uv_start_timer(1000, timer_promise, vj_value_int(1).bits);
    if (!timer_started && timer_promise) vj_promise_destroy(timer_promise);

    VjPromise* const pool_promise = vj_promise_create();
    bool const pool_started = pool_promise &&
        vj_task_uv_start_pool_result(pool_promise, vj_value_int(2).bits);
    if (!pool_started && pool_promise) vj_promise_destroy(pool_promise);

    VjPromise* const tcp_promise = vj_promise_create();
    bool const tcp_started = tcp_promise &&
        vj_task_uv_start_tcp_loopback(tcp_promise, vj_value_int(3).bits);
    if (!tcp_started && tcp_promise) vj_promise_destroy(tcp_promise);

    VjPromise* const udp_promise = vj_promise_create();
    bool const udp_started = udp_promise &&
        vj_task_uv_start_udp_loopback(udp_promise, vj_value_int(4).bits);
    if (!udp_started && udp_promise) vj_promise_destroy(udp_promise);

    bool const callback_timer_started =
        vj_task_uv_schedule_timeout(1000, count_libuv_callback, &callback_count);
    bool const immediate_started =
        vj_task_uv_schedule_immediate(count_libuv_callback, &callback_count);
    CHECK(timer_started && pool_started && tcp_started && udp_started &&
              callback_timer_started && immediate_started,
          "libuv close ledger: every handle/request family is admitted");

    CHECK(timer_future && vj_task_uv_cancel_for_future(timer_future),
          "libuv close ledger: first timer cancellation starts close");
    CHECK(!timer_future || !vj_task_uv_cancel_for_future(timer_future),
          "libuv close ledger: duplicate cancellation is rejected");
    CHECK(vj_task_uv_begin_shutdown_vm(vm),
          "libuv close ledger: shutdown closes admission");
    vj_task_uv_cleanup_vm(vm);
    vj_task_uv_cleanup_vm(vm);
    if (timer_future) vj_future_release(timer_future);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);

    bool const host_timer_started =
        vj_task_uv_schedule_timeout(1000, count_libuv_callback, &callback_count);
    bool const host_immediate_started =
        vj_task_uv_schedule_immediate(count_libuv_callback, &callback_count);
    CHECK(host_timer_started && host_immediate_started,
          "libuv close ledger: native host handles are admitted");
    CHECK(vj_task_uv_begin_shutdown_vm(nullptr),
          "libuv close ledger: native host shutdown begins");
    vj_task_uv_cleanup();
    vj_task_uv_cleanup();

    VjTaskUvLedgerStats after{};
    CHECK(vj_task_uv_ledger_stats(&after),
          "libuv close ledger: final stats available");
    size_t const registered_handles =
        after.handles_registered - before.handles_registered;
    size_t const closed_handles = after.handles_closed - before.handles_closed;
    size_t const registered_requests =
        after.requests_registered - before.requests_registered;
    size_t const completed_requests =
        after.requests_completed - before.requests_completed;
    CHECK(registered_handles > 0,
          "libuv close ledger: focused fixture registered handles");
    CHECK_EQ(closed_handles, registered_handles,
             "libuv close ledger: every initialized handle closes exactly once");
    CHECK(registered_requests >= static_cast<size_t>(3),
          "libuv close ledger: worker, connect, and send requests registered");
    CHECK_EQ(completed_requests, registered_requests,
             "libuv close ledger: every admitted request completes before record release");
    CHECK_EQ(after.duplicate_close_requests, before.duplicate_close_requests,
             "libuv close ledger: repeated cancel/cleanup never asks libuv to close twice");
    CHECK_EQ(callback_count.load(std::memory_order_relaxed), 0,
             "libuv close ledger: shutdown never invokes cancelled callbacks");
    CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
             "libuv close ledger: balanced realms are erased");
}

static void run_vm_realm_timer_worker(std::atomic<int>* resolved_count) {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* const vm = vj::vm::createWithConfigCpp20(&cfg);
    if (!vm) return;

    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    // Exercise the managed heap as well as the event loop.  The regression
    // originally only exposed the race while VMs were torn down; allocating a
    // page-local object graph and collecting it here proves each worker sweeps
    // its own object chain while other realms stay live.
    for (int index = 0; index < 256; ++index) {
        VjString* const value = vj_string_new("realm", 5);
        VjArray* const array = vj_array_new(8);
        if (!value || !array) {
            break;
        }
        vj_array_push(array, vj_value_string(value));
    }
    vj_vm_collect_garbage(vm);
    VjPromise* const promise = vj_promise_create();
    VjFuture* const future = promise ? vj_promise_get_future(promise) : nullptr;
    if (future) vj_future_retain(future);
    const bool armed = promise && vj_task_uv_start_timer(1, promise, vj_value_int(1).bits);
    if (armed && future) {
        for (int attempt = 0; attempt < 32 && vj_future_state(future) == VJ_FUTURE_PENDING;
             ++attempt) {
            (void)vj_task_uv_run_once();
        }
        if (vj_future_state(future) == VJ_FUTURE_RESOLVED) {
            resolved_count->fetch_add(1, std::memory_order_relaxed);
        }
    } else if (promise) {
        vj_promise_destroy(promise);
    }
    if (future) vj_future_release(future);
    vj::vm::vj_vm_native_leave_impl(previous_vm);
    vj_vm_destroy(vm);
}

static void test_vm_realms_scale_concurrently() {
    if (!vj_task_uv_available()) return;
    for (int const realm_count : {1, 16, 64}) {
        std::atomic<int> resolved_count{0};
        std::vector<std::thread> workers;
        workers.reserve(static_cast<size_t>(realm_count));
        for (int index = 0; index < realm_count; ++index) {
            workers.emplace_back(run_vm_realm_timer_worker, &resolved_count);
        }
        for (std::thread& worker : workers) worker.join();
        CHECK_EQ(resolved_count.load(std::memory_order_relaxed), realm_count,
                 "libuv VM realms: every concurrent owner timer must resolve");
        CHECK_EQ(vj_task_uv_realm_count(), static_cast<size_t>(0),
                 "libuv VM realms: every destroyed owner realm must be reclaimed");
    }
}

static VjValue native_add_one(int arg_count, VjValue* args) {
    if (!args || arg_count != 1 || !vj_is_int(args[0])) {
        return vj_value_int(-1);
    }
    return vj_value_int(vj_as_int(args[0]) + 1);
}

static int64_t native_tier_answer(void) {
    return 73;
}

static void test_vm_cpp20_native_default_preserves_cold_baseline_entry() {
    CHECK(unsetenv("VJ_VM_NATIVE_TIER") == 0,
          "vm cpp20 cold baseline: use default native policy");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 cold baseline: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    IRModule* ir = ir_module_create("cold-baseline");
    IRType* i64 = ir ? ir_type_create_primitive(IR_TYPE_I64) : nullptr;
    IRType* function_type = i64 ? ir_type_create_function(i64, nullptr, 0) : nullptr;
    IRFunction* ir_function = function_type
        ? ir_function_create(ir, "main", function_type)
        : nullptr;
    IRBasicBlock* block = ir_function ? ir_block_create(ir_function, "entry") : nullptr;
    IRValue* answer = ir_function ? ir_value_create_const_int(73, IR_TYPE_I64) : nullptr;
    IRInstruction* ret = ir_function ? ir_inst_create(IR_RET, i64) : nullptr;
    CHECK(ir && ir_function && block && answer && ret,
          "vm cpp20 cold baseline: entry IR built");
    if (!ir || !ir_function || !block || !answer || !ret) {
        if (ir) ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(ret, answer);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode != nullptr, "vm cpp20 cold baseline: bytecode emitted");
    if (!bytecode) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    CHECK_EQ(vj_vm_load_module(vm, bytecode), VJ_RESULT_OK,
              "vm cpp20 cold baseline: module loaded");
    CHECK_EQ(vj_vm_run(vm), VJ_RESULT_OK,
              "vm cpp20 cold baseline: one-shot entry succeeds");

    uint32_t entry_index = bytecode->entry_function_index;
    if (entry_index == UINT32_MAX) {
        entry_index = bc_func_find(bytecode, "__vj_init");
        if (entry_index == UINT32_MAX) entry_index = bc_func_find(bytecode, "main");
    }
    VjClosure* entry = entry_index == UINT32_MAX
        ? nullptr
        : vj::vm::vj_vm_get_module_function_impl(vm, bytecode, entry_index);
    CHECK(entry && entry->function,
          "vm cpp20 cold baseline: entry closure materialized");
    if (entry && entry->function) {
        CHECK(entry->function->baseline_execution_count > 0,
              "vm cpp20 cold baseline: native default still executes baseline");
    }

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static int64_t g_managed_field_get_handle = 0;
static int64_t g_managed_field_get_index = -1;
static int64_t g_managed_field_resolver_calls = 0;
static int64_t g_managed_field_set_handle = 0;
static int64_t g_managed_field_set_index = -1;
static int64_t g_managed_field_set_value = 0;
static int64_t g_managed_field_set_calls = 0;
static int64_t g_native_argument_scope_begin_calls = 0;
static int64_t g_native_argument_scope_end_calls = 0;

static void managed_argument_scope_begin(const int64_t*, int64_t count) {
    if (count > 0) ++g_native_argument_scope_begin_calls;
}

static void managed_argument_scope_end(const int64_t*, int64_t count) {
    if (count > 0) ++g_native_argument_scope_end_calls;
}

extern "C" int64_t vj_rt_object_get_field(int64_t handle, int64_t field_index) {
    g_managed_field_get_handle = handle;
    g_managed_field_get_index = field_index;
    return vj_value_int(42).bits;
}

extern "C" int64_t vj_rt_object_set_field(int64_t handle, int64_t field_index,
                                            int64_t value) {
    g_managed_field_set_handle = handle;
    g_managed_field_set_index = field_index;
    g_managed_field_set_value = value;
    ++g_managed_field_set_calls;
    return 1;
}

static void* managed_field_test_symbol_resolver(const char* name, void*) {
    ++g_managed_field_resolver_calls;
    if (!name) return nullptr;
    if (std::strcmp(name, "vj_rt_object_get_field") == 0) {
        return reinterpret_cast<void*>(&vj_rt_object_get_field);
    }
    if (std::strcmp(name, "vj_rt_object_set_field") == 0) {
        return reinterpret_cast<void*>(&vj_rt_object_set_field);
    }
    return nullptr;
}

static void test_vm_cpp20_call_value_native() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 native: vm created");
    if (!vm) {
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    VjNative* native = vj_native_new("inc", 1, native_add_one);
    CHECK(native != nullptr, "vm cpp20 native: native created");
    if (!native) {
        vj::vm::destroyCpp20(vm);
        return;
    }

    VjValue args[1] = {vj_value_int(41)};
    VjValue result = vj_value_null();
    const VjResult rc = vj::vm::callValueCpp20(vm, vj_value_obj((VjObj*)native), args, 1, &result);
    CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 native: call ok");
    CHECK(vj_is_int(result), "vm cpp20 native: result is int");
    CHECK_EQ(vj_as_int(result), (int64_t)42, "vm cpp20 native: result == 42");

    vj::vm::destroyCpp20(vm);
}

static void test_vm_cpp20_call_value_closure() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 closure: vm created");
    if (!vm) {
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    VjFunction* fn = vj_function_new();
    CHECK(fn != nullptr, "vm cpp20 closure: function created");
    if (!fn) {
        vj::vm::destroyCpp20(vm);
        return;
    }

    fn->arity = 1;
    fn->module = nullptr;
    fn->func_idx = 0;

    VjClosure* closure = vj_closure_new(fn);
    CHECK(closure != nullptr, "vm cpp20 closure: closure created");
    if (!closure) {
        vj::vm::destroyCpp20(vm);
        return;
    }

    VjValue args[1] = {vj_value_int(5)};
    VjValue result = vj_value_null();
    const VjResult rc = vj::vm::callValueCpp20(vm, vj_value_closure(closure), args, 1, &result);
    CHECK_EQ(rc, VJ_RESULT_COMPILE_ERROR, "vm cpp20 closure: no bytecode module -> compile error");

    vj::vm::destroyCpp20(vm);
}

static void test_vm_cpp20_call_value_native_tier_entry() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 native tier: vm created");
    if (!vm) return;
    VmTestOwnerScope owner_scope(vm);

    VjFunction* fn = vj_function_new();
    CHECK(fn != nullptr, "vm cpp20 native tier: function created");
    if (!fn) {
        vj::vm::destroyCpp20(vm);
        return;
    }
    vj_function_set_native_entry(fn, native_tier_answer);

    VjValue result = vj_value_null();
    const VjResult rc = vj::vm::callValueCpp20(vm, vj_value_function(fn), nullptr, 0, &result);
    CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 native tier: call ok");
    CHECK(vj_is_int(result), "vm cpp20 native tier: result is int");
    CHECK_EQ(vj_as_int(result), (int64_t)73, "vm cpp20 native tier: result == 73");

    vj::vm::destroyCpp20(vm);
}

static void test_vm_cpp20_default_native_tier_promotes_retained_ir() {
    CHECK(unsetenv("VJ_VM_NATIVE_TIER") == 0,
          "vm cpp20 default tier: use default environment");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 default tier: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("default-tier");
    CHECK(ir != nullptr, "vm cpp20 default tier: ir created");
    if (!ir) {
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* ir_function = ir_function_create(ir, "defaultTierEntry", function_type);
    IRBasicBlock* block = ir_function ? ir_block_create(ir_function, "entry") : nullptr;
    IRValue* answer = ir_value_create_const_int(73, IR_TYPE_I64);
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    CHECK(ir_function && block && answer && ret, "vm cpp20 default tier: ir function built");
    if (!ir_function || !block || !answer || !ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(ret, answer);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode != nullptr, "vm cpp20 default tier: bytecode emitted");
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 default tier: retained ir attached");
    VjFunction* function = vj_function_new();
    CHECK(function != nullptr, "vm cpp20 default tier: function created");
    if (!bytecode || !function) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("defaultTierEntry", 16);
    function->module = bytecode;
    function->func_idx = 0;
    function->arity = 0;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 default tier: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjValue result = vj_value_null();
    for (uint64_t call = 0; call < VJ_VM_NATIVE_TIER_THRESHOLD; ++call) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), nullptr, 0, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 default tier: warm call ok");
        CHECK(vj_is_int(result), "vm cpp20 default tier: warm result is int");
    }
    // Native promotion is deliberately asynchronous so an event-loop owner
    // never waits for LLVM.  Continue calling the function while the owner
    // polls completion, with a bounded wait for the worker in this unit test.
    for (int attempt = 0; attempt < 5000 && !function->native_entry; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), nullptr, 0, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 default tier: post-promotion call ok");
    }
    CHECK(function->native_entry != nullptr,
          "vm cpp20 default tier: native entry installed");
    CHECK_EQ(function->native_invocation_count, VJ_VM_NATIVE_TIER_THRESHOLD,
             "vm cpp20 default tier: threshold reached");
    CHECK_EQ(vj_as_int(result), (int64_t)73,
             "vm cpp20 default tier: promoted result == 73");

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_vm_cpp20_native_tier_preserves_tagged_any_bits() {
    CHECK(setenv("VJ_VM_NATIVE_TIER", "1", 1) == 0,
          "vm cpp20 managed ABI: enable environment");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 managed ABI: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("managed-any-identity");
    IRType* any = ir_type_create_primitive(IR_TYPE_ANY);
    IRType* parameters[1] = {any};
    IRType* function_type = ir_type_create_function(any, parameters, 1);
    IRFunction* ir_function = ir_function_create(ir, "managedAnyIdentity", function_type);
    IRValue* parameter = ir_value_create_register(any, "value");
    IRBasicBlock* block = ir_function ? ir_block_create(ir_function, "entry") : nullptr;
    CHECK(ir && any && ir_function && parameter && block,
          "vm cpp20 managed ABI: identity IR created");
    if (!ir || !any || !ir_function || !parameter || !block) {
        if (ir) ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    parameter->kind = IR_VALUE_ARGUMENT;
    parameter->arg.function = ir_function;
    parameter->arg.index = 0;
    ir_function_add_param(ir_function, parameter);

    IRInstruction* copy = ir_inst_create(IR_COPY, any);
    IRInstruction* ret = ir_inst_create(IR_RET, any);
    CHECK(copy && ret, "vm cpp20 managed ABI: copy/return IR created");
    if (!copy || !ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    copy->result = ir_value_create_register(any, "copy");
    CHECK(copy->result != nullptr, "vm cpp20 managed ABI: copy result created");
    if (!copy->result) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(copy, parameter);
    ir_block_append_inst(block, copy);
    ir_inst_add_operand(ret, copy->result);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 managed ABI: retained identity bytecode created");
    VjFunction* function = bytecode ? vj_function_new() : nullptr;
    CHECK(function != nullptr, "vm cpp20 managed ABI: function created");
    if (!bytecode || !function) {
        if (bytecode) bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("managedAnyIdentity", 18);
    function->module = bytecode;
    function->func_idx = 0;
    function->arity = 1;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 managed ABI: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjValue argument = vj_value_bool(true);
    VjValue result = vj_value_null();
    for (uint64_t call = 0; call < VJ_VM_NATIVE_TIER_THRESHOLD; ++call) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed ABI: warm call ok");
    }
    for (int attempt = 0; attempt < 5000 && !function->native_entry; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed ABI: post-promotion call ok");
    }
    CHECK(function->native_entry != nullptr,
          "vm cpp20 managed ABI: identity promoted");
    CHECK_EQ((function->native_entry_signature >> 8) & 0x7U, UINT64_C(7),
             "vm cpp20 managed ABI: parameter uses tagged-value category");
    CHECK_EQ((function->native_entry_signature >> 60) & 0x7U, UINT64_C(7),
             "vm cpp20 managed ABI: return uses tagged-value category");

    const VjValue values[] = {
        vj_value_null(), vj_value_bool(false), vj_value_int(-123), vj_value_double(3.5),
    };
    for (VjValue const value : values) {
        argument = value;
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed ABI: tagged value call ok");
        CHECK_EQ(result.bits, value.bits,
                 "vm cpp20 managed ABI: parameter/return preserves exact bits");
    }

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_vm_cpp20_native_tier_reads_managed_field_bits() {
    CHECK(setenv("VJ_VM_NATIVE_TIER", "1", 1) == 0,
          "vm cpp20 managed field: enable environment");
    VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    cfg.native_symbol_resolver = managed_field_test_symbol_resolver;
    cfg.native_argument_scope_begin = managed_argument_scope_begin;
    cfg.native_argument_scope_end = managed_argument_scope_end;
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 managed field: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("managed-any-field-get");
    IRType* any = ir_type_create_primitive(IR_TYPE_ANY);
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* parameters[1] = {any};
    IRType* function_type = ir_type_create_function(any, parameters, 1);
    IRFunction* ir_function = ir_function_create(ir, "managedAnyFieldGet", function_type);
    IRValue* parameter = ir_value_create_register(any, "object");
    IRBasicBlock* block = ir_function ? ir_block_create(ir_function, "entry") : nullptr;
    IRValue* field_index = ir_value_create_const_int(0, IR_TYPE_I64);
    CHECK(ir && any && i64 && ir_function && parameter && block && field_index,
          "vm cpp20 managed field: field-get IR created");
    if (!ir || !any || !i64 || !ir_function || !parameter || !block || !field_index) {
        if (ir) ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    parameter->kind = IR_VALUE_ARGUMENT;
    parameter->arg.function = ir_function;
    parameter->arg.index = 0;
    ir_function_add_param(ir_function, parameter);

    IRInstruction* get = ir_inst_create(IR_STRUCT_GET, any);
    IRInstruction* ret = ir_inst_create(IR_RET, any);
    CHECK(get && ret, "vm cpp20 managed field: field-get/return IR created");
    if (!get || !ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    get->result = ir_value_create_register(any, "field");
    CHECK(get->result != nullptr, "vm cpp20 managed field: field result created");
    if (!get->result) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(get, parameter);
    ir_inst_add_operand(get, field_index);
    ir_block_append_inst(block, get);
    ir_inst_add_operand(ret, get->result);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 managed field: retained bytecode created");
    VjFunction* function = bytecode ? vj_function_new() : nullptr;
    CHECK(function != nullptr, "vm cpp20 managed field: function created");
    if (!bytecode || !function) {
        if (bytecode) bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("managedAnyFieldGet", 18);
    function->module = bytecode;
    function->func_idx = 0;
    function->arity = 1;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 managed field: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjObject* const object = vj_object_new(0, 1);
    CHECK(object != nullptr, "vm cpp20 managed field: VM object created");
    if (!object) {
        vj::vm::destroyCpp20(vm);
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    object->fields[0] = vj_value_int(42);
    VjValue const expected_object = vj_value_object(object);
    VjValue argument = expected_object;
    g_managed_field_get_handle = 0;
    g_managed_field_get_index = -1;
    g_managed_field_resolver_calls = 0;
    VjValue result = vj_value_null();
    for (uint64_t call = 0; call < VJ_VM_NATIVE_TIER_THRESHOLD; ++call) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed field: warm call ok");
        CHECK(vj_is_int(result) && vj_as_int(result) == 42,
              "vm cpp20 managed field: warm result is 42");
    }
    for (int attempt = 0; attempt < 5000 && !function->native_entry; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed field: post-promotion call ok");
    }
    CHECK(function->native_entry != nullptr,
          "vm cpp20 managed field: field-get promoted");
    CHECK_EQ((function->native_entry_signature >> 8) & 0x7U, UINT64_C(7),
             "vm cpp20 managed field: parameter uses tagged-value category");
    CHECK_EQ((function->native_entry_signature >> 60) & 0x7U, UINT64_C(7),
             "vm cpp20 managed field: return uses tagged-value category");
    CHECK(vj_is_int(result) && vj_as_int(result) == 42,
          "vm cpp20 managed field: native result is 42");
    CHECK(g_managed_field_resolver_calls > 0,
          "vm cpp20 managed field: resolver observed runtime symbol");
    CHECK_EQ(static_cast<uint64_t>(g_managed_field_get_handle), expected_object.bits,
             "vm cpp20 managed field: object bits reach runtime call");
    CHECK_EQ(g_managed_field_get_index, (int64_t)0,
             "vm cpp20 managed field: field index reaches runtime call");

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_vm_cpp20_native_tier_writes_managed_field_bits() {
    CHECK(setenv("VJ_VM_NATIVE_TIER", "1", 1) == 0,
          "vm cpp20 managed field set: enable environment");
    VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    cfg.native_symbol_resolver = managed_field_test_symbol_resolver;
    cfg.native_argument_scope_begin = managed_argument_scope_begin;
    cfg.native_argument_scope_end = managed_argument_scope_end;
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 managed field set: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("managed-any-field-set");
    IRType* any = ir_type_create_primitive(IR_TYPE_ANY);
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* parameters[2] = {any, any};
    IRType* function_type = ir_type_create_function(i64, parameters, 2);
    IRFunction* ir_function = ir_function_create(ir, "managedAnyFieldSet", function_type);
    IRValue* object = ir_value_create_register(any, "object");
    IRValue* value = ir_value_create_register(any, "value");
    IRBasicBlock* block = ir_function ? ir_block_create(ir_function, "entry") : nullptr;
    IRValue* field_index = ir_value_create_const_int(0, IR_TYPE_I64);
    IRValue* answer = ir_value_create_const_int(73, IR_TYPE_I64);
    CHECK(ir && any && i64 && ir_function && object && value && block && field_index && answer,
          "vm cpp20 managed field set: IR created");
    if (!ir || !any || !i64 || !ir_function || !object || !value || !block ||
        !field_index || !answer) {
        if (ir) ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    object->kind = IR_VALUE_ARGUMENT;
    object->arg.function = ir_function;
    object->arg.index = 0;
    value->kind = IR_VALUE_ARGUMENT;
    value->arg.function = ir_function;
    value->arg.index = 1;
    ir_function_add_param(ir_function, object);
    ir_function_add_param(ir_function, value);

    IRInstruction* set = ir_inst_create(IR_STRUCT_SET, ir_type_create_primitive(IR_TYPE_VOID));
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    CHECK(set && ret, "vm cpp20 managed field set: set/return IR created");
    if (!set || !ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(set, object);
    ir_inst_add_operand(set, field_index);
    ir_inst_add_operand(set, value);
    ir_block_append_inst(block, set);
    ir_inst_add_operand(ret, answer);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 managed field set: retained bytecode created");
    VjFunction* function = bytecode ? vj_function_new() : nullptr;
    CHECK(function != nullptr, "vm cpp20 managed field set: function created");
    if (!bytecode || !function) {
        if (bytecode) bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("managedAnyFieldSet", 18);
    function->module = bytecode;
    function->func_idx = 0;
    function->arity = 2;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 managed field set: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjObject* const object_value = vj_object_new(0, 1);
    CHECK(object_value != nullptr, "vm cpp20 managed field set: VM object created");
    if (!object_value) {
        vj::vm::destroyCpp20(vm);
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VjValue arguments[2] = {vj_value_object(object_value), vj_value_int(99)};
    VjValue result = vj_value_null();
    g_managed_field_set_handle = 0;
    g_managed_field_set_index = -1;
    g_managed_field_set_value = 0;
    g_managed_field_set_calls = 0;
    g_native_argument_scope_begin_calls = 0;
    g_native_argument_scope_end_calls = 0;
    for (uint64_t call = 0; call < VJ_VM_NATIVE_TIER_THRESHOLD; ++call) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), arguments, 2, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed field set: warm call ok");
    }
    for (int attempt = 0; attempt < 5000 && !function->native_entry; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), arguments, 2, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed field set: post-promotion call ok");
    }
    CHECK(function->native_entry != nullptr,
          "vm cpp20 managed field set: field-set promoted");
    CHECK_EQ(result.bits, vj_value_int(73).bits,
             "vm cpp20 managed field set: native return is 73");
    CHECK(g_managed_field_set_calls > 0,
          "vm cpp20 managed field set: resolver observed runtime symbol");
    CHECK_EQ(static_cast<uint64_t>(g_managed_field_set_handle), arguments[0].bits,
             "vm cpp20 managed field set: object bits reach runtime call");
    CHECK_EQ(g_managed_field_set_index, (int64_t)0,
             "vm cpp20 managed field set: field index reaches runtime call");
    CHECK_EQ(static_cast<uint64_t>(g_managed_field_set_value), arguments[1].bits,
             "vm cpp20 managed field set: value bits reach runtime call");
    CHECK(g_native_argument_scope_begin_calls > 0,
          "vm cpp20 managed field set: native argument scope begins");
    CHECK_EQ(g_native_argument_scope_begin_calls, g_native_argument_scope_end_calls,
             "vm cpp20 managed field set: native argument scope is balanced");

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_vm_cpp20_native_tier_calls_local_managed_leaf() {
    CHECK(setenv("VJ_VM_NATIVE_TIER", "1", 1) == 0,
          "vm cpp20 managed call: enable environment");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 managed call: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("managed-any-local-call");
    IRType* any = ir_type_create_primitive(IR_TYPE_ANY);
    IRType* helper_params[1] = {any};
    IRType* helper_type = ir_type_create_function(any, helper_params, 1);
    IRFunction* helper = ir_function_create(ir, "managedAnyHelper", helper_type);
    IRBasicBlock* helper_block = helper ? ir_block_create(helper, "entry") : nullptr;
    IRValue* helper_parameter = ir_value_create_register(any, "helperValue");
    CHECK(ir && any && helper && helper_block && helper_parameter,
          "vm cpp20 managed call: helper IR created");
    if (!ir || !any || !helper || !helper_block || !helper_parameter) {
        if (ir) ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    helper_parameter->kind = IR_VALUE_ARGUMENT;
    helper_parameter->arg.function = helper;
    helper_parameter->arg.index = 0;
    ir_function_add_param(helper, helper_parameter);
    IRInstruction* helper_ret = ir_inst_create(IR_RET, any);
    CHECK(helper_ret != nullptr, "vm cpp20 managed call: helper return IR created");
    if (!helper_ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(helper_ret, helper_parameter);
    ir_block_append_inst(helper_block, helper_ret);

    IRType* caller_params[1] = {any};
    IRType* caller_type = ir_type_create_function(any, caller_params, 1);
    IRFunction* caller = ir_function_create(ir, "managedAnyCall", caller_type);
    IRBasicBlock* caller_block = caller ? ir_block_create(caller, "entry") : nullptr;
    IRValue* caller_parameter = ir_value_create_register(any, "callerValue");
    IRValue* helper_ref = ir_value_create_register(helper_type, "managedAnyHelper");
    CHECK(caller && caller_block && caller_parameter && helper_ref,
          "vm cpp20 managed call: caller IR created");
    if (!caller || !caller_block || !caller_parameter || !helper_ref) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    caller_parameter->kind = IR_VALUE_ARGUMENT;
    caller_parameter->arg.function = caller;
    caller_parameter->arg.index = 0;
    ir_function_add_param(caller, caller_parameter);
    helper_ref->kind = IR_VALUE_FUNCTION;
    helper_ref->name = vj_heap_strdup("managedAnyHelper");
    helper_ref->function_effects = VJ_FUNCTION_EFFECT_PURE;
    IRInstruction* call = ir_inst_create(IR_CALL, any);
    IRInstruction* ret = ir_inst_create(IR_RET, any);
    CHECK(call && ret, "vm cpp20 managed call: call/return IR created");
    if (!call || !ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    call->call.function = helper_ref;
    call->call.arg_count = 1;
    call->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
    CHECK(call->call.args != nullptr, "vm cpp20 managed call: call arguments allocated");
    if (!call->call.args) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    call->call.args[0] = caller_parameter;
    call->result = ir_value_create_register(any, "callResult");
    CHECK(call->result != nullptr, "vm cpp20 managed call: call result created");
    if (!call->result) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    call->result->reg.def = call;
    ir_block_append_inst(caller_block, call);
    ir_inst_add_operand(ret, call->result);
    ir_block_append_inst(caller_block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 managed call: retained bytecode created");
    VjFunction* function = bytecode ? vj_function_new() : nullptr;
    CHECK(function != nullptr, "vm cpp20 managed call: function created");
    if (!bytecode || !function) {
        if (bytecode) bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("managedAnyCall", 14);
    function->module = bytecode;
    function->func_idx = 1;
    function->arity = 1;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 managed call: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjValue argument = vj_value_int(314);
    VjValue result = vj_value_null();
    for (uint64_t iteration = 0; iteration < VJ_VM_NATIVE_TIER_THRESHOLD; ++iteration) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed call: warm call ok");
        CHECK_EQ(result.bits, argument.bits, "vm cpp20 managed call: helper result is exact");
    }
    for (int attempt = 0; attempt < 5000 && !function->native_entry; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 managed call: post-promotion call ok");
        CHECK_EQ(result.bits, argument.bits,
                 "vm cpp20 managed call: promoted helper result is exact");
    }
    CHECK(function->native_entry != nullptr,
          "vm cpp20 managed call: caller promoted");
    CHECK_EQ((function->native_entry_signature >> 8) & 0x7U, UINT64_C(7),
             "vm cpp20 managed call: parameter uses tagged-value category");
    CHECK_EQ((function->native_entry_signature >> 60) & 0x7U, UINT64_C(7),
             "vm cpp20 managed call: return uses tagged-value category");

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_function_effect_metadata_covers_all_categories() {
    constexpr VJFunctionEffectMask effects =
        VJ_FUNCTION_EFFECT_PURE | VJ_FUNCTION_EFFECT_MUTATING |
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_ASYNC |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    CHECK(!vj_function_effect_is_known(VJ_FUNCTION_EFFECT_UNKNOWN),
          "function effects: unknown remains conservative");
    CHECK(vj_function_effect_is_known(effects),
          "function effects: complete mask is known");
    CHECK(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_PURE),
          "function effects: pure category exposed");
    CHECK(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_MUTATING),
          "function effects: mutating category exposed");
    CHECK(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_BLOCKING),
          "function effects: blocking category exposed");
    CHECK(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_ASYNC),
          "function effects: async category exposed");
    CHECK(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_UNSAFE_NATIVE),
          "function effects: unsafe/native category exposed");
    CHECK(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING),
          "function effects: resource-consuming category exposed");
}

static void test_vm_cpp20_native_tier_rejects_non_pure_effect() {
    CHECK(setenv("VJ_VM_NATIVE_TIER", "1", 1) == 0,
          "vm cpp20 effect admission: enable environment");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 effect admission: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("effect-admission");
    IRType* any = ir_type_create_primitive(IR_TYPE_ANY);
    IRType* helper_params[1] = {any};
    IRType* helper_type = ir_type_create_function(any, helper_params, 1);
    IRFunction* helper = ir_function_create(ir, "blockingHelper", helper_type);
    IRBasicBlock* helper_block = helper ? ir_block_create(helper, "entry") : nullptr;
    IRValue* helper_parameter = ir_value_create_register(any, "helperValue");
    IRInstruction* helper_ret = ir_inst_create(IR_RET, any);
    CHECK(ir && any && helper_type && helper && helper_block && helper_parameter && helper_ret,
          "vm cpp20 effect admission: helper IR created");
    if (!ir || !any || !helper_type || !helper || !helper_block || !helper_parameter ||
        !helper_ret) {
        if (ir) ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    helper_parameter->kind = IR_VALUE_ARGUMENT;
    helper_parameter->arg.function = helper;
    helper_parameter->arg.index = 0;
    ir_function_add_param(helper, helper_parameter);
    ir_inst_add_operand(helper_ret, helper_parameter);
    ir_block_append_inst(helper_block, helper_ret);

    IRType* caller_params[1] = {any};
    IRType* caller_type = ir_type_create_function(any, caller_params, 1);
    IRFunction* caller = ir_function_create(ir, "effectAdmissionEntry", caller_type);
    IRBasicBlock* caller_block = caller ? ir_block_create(caller, "entry") : nullptr;
    IRValue* caller_parameter = ir_value_create_register(any, "callerValue");
    IRValue* helper_ref = ir_value_create_register(helper_type, "blockingHelper");
    IRInstruction* call = ir_inst_create(IR_CALL, any);
    IRInstruction* caller_ret = ir_inst_create(IR_RET, any);
    CHECK(caller && caller_block && caller_parameter && helper_ref && call && caller_ret,
          "vm cpp20 effect admission: caller IR created");
    if (!caller || !caller_block || !caller_parameter || !helper_ref || !call || !caller_ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    caller_parameter->kind = IR_VALUE_ARGUMENT;
    caller_parameter->arg.function = caller;
    caller_parameter->arg.index = 0;
    ir_function_add_param(caller, caller_parameter);
    helper_ref->kind = IR_VALUE_FUNCTION;
    helper_ref->name = vj_heap_strdup("blockingHelper");
    helper_ref->function_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    call->call.function = helper_ref;
    call->call.arg_count = 1;
    call->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
    CHECK(call->call.args != nullptr, "vm cpp20 effect admission: call arguments allocated");
    if (!call->call.args) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    call->call.args[0] = caller_parameter;
    call->result = ir_value_create_register(any, "blockingResult");
    CHECK(call->result != nullptr, "vm cpp20 effect admission: call result created");
    if (!call->result) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    call->result->reg.def = call;
    ir_block_append_inst(caller_block, call);
    ir_inst_add_operand(caller_ret, call->result);
    ir_block_append_inst(caller_block, caller_ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 effect admission: retained bytecode created");
    CHECK(bytecode && vj::vm::loadModuleCpp20(vm, bytecode) == VJ_RESULT_OK,
          "vm cpp20 effect admission: module loaded");
    VjFunction* function = bytecode ? vj_function_new() : nullptr;
    CHECK(function != nullptr, "vm cpp20 effect admission: function created");
    if (!bytecode || !function) {
        if (bytecode) bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("effectAdmissionEntry", 20);
    function->module = bytecode;
    function->func_idx = 1;
    function->arity = 1;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 effect admission: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjValue argument = vj_value_int(17);
    VjValue result = vj_value_null();
    for (uint64_t iteration = 0; iteration < VJ_VM_NATIVE_TIER_THRESHOLD; ++iteration) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), &argument, 1, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 effect admission: managed call ok");
        CHECK_EQ(result.bits, argument.bits,
                 "vm cpp20 effect admission: managed result preserves argument");
    }
    CHECK(function->native_promotion_attempted,
          "vm cpp20 effect admission: promotion attempted at threshold");
    CHECK(function->native_entry == nullptr,
          "vm cpp20 effect admission: non-pure call is not promoted");

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_vm_cpp20_native_tier_supports_explicit_opt_out() {
    CHECK(setenv("VJ_VM_NATIVE_TIER", "0", 1) == 0,
          "vm cpp20 explicit opt-out: disable environment");
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 explicit opt-out: vm created");
    if (!vm) {
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    VmTestOwnerScope owner_scope(vm);

    IRModule* ir = ir_module_create("explicit-opt-out");
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* ir_function = ir_function_create(ir, "explicitOptOutEntry", function_type);
    IRBasicBlock* block = ir_function ? ir_block_create(ir_function, "entry") : nullptr;
    IRValue* answer = ir_value_create_const_int(73, IR_TYPE_I64);
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    CHECK(ir_function && block && answer && ret, "vm cpp20 explicit opt-out: ir function built");
    if (!ir_function || !block || !answer || !ret) {
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    ir_inst_add_operand(ret, answer);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(ir);
    CHECK(bytecode && bc_module_retain_ir(bytecode, ir),
          "vm cpp20 explicit opt-out: retained ir attached");
    VjFunction* function = vj_function_new();
    CHECK(function != nullptr, "vm cpp20 explicit opt-out: function created");
    if (!bytecode || !function) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }
    function->name = vj_string_new("explicitOptOutEntry", 19);
    function->module = bytecode;
    function->func_idx = 0;
    function->arity = 0;
    VjClosure* closure = vj_closure_new(function);
    CHECK(closure != nullptr, "vm cpp20 explicit opt-out: closure created");
    if (!closure) {
        bc_module_destroy(bytecode);
        ir_module_destroy(ir);
        vj::vm::destroyCpp20(vm);
        unsetenv("VJ_VM_NATIVE_TIER");
        return;
    }

    VjValue result = vj_value_null();
    for (uint64_t call = 0; call < VJ_VM_NATIVE_TIER_THRESHOLD; ++call) {
        const VjResult rc = vj::vm::callValueCpp20(
            vm, vj_value_closure(closure), nullptr, 0, &result);
        CHECK_EQ(rc, VJ_RESULT_OK, "vm cpp20 explicit opt-out: bytecode call ok");
    }
    CHECK(function->native_entry == nullptr,
          "vm cpp20 explicit opt-out: native entry remains disabled");
    CHECK_EQ(function->native_invocation_count, (uint64_t)0,
             "vm cpp20 explicit opt-out: native invocation count remains zero");
    CHECK_EQ(vj_as_int(result), (int64_t)73,
             "vm cpp20 explicit opt-out: bytecode result == 73");

    vj::vm::destroyCpp20(vm);
    bc_module_destroy(bytecode);
    ir_module_destroy(ir);
    unsetenv("VJ_VM_NATIVE_TIER");
}

static void test_vm_cpp20_load_module_null_guards() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 loadModule: vm created");
    if (!vm) {
        return;
    }

    const VjResult rc1 = vj::vm::loadModuleCpp20(vm, nullptr);
    CHECK_EQ(rc1, VJ_RESULT_RUNTIME_ERROR, "vm cpp20 loadModule: null module -> runtime error");

    const VjResult rc2 = vj::vm::loadModuleCpp20(nullptr, nullptr);
    CHECK_EQ(rc2, VJ_RESULT_RUNTIME_ERROR, "vm cpp20 loadModule: null vm/module -> runtime error");

    vj::vm::destroyCpp20(vm);
}

static void test_vm_cpp20_load_bytes_guards_and_deserialize_fail() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 loadBytes: vm created");
    if (!vm) {
        return;
    }

    const std::uint8_t payload[4] = {0x56, 0x4A, 0x42, 0x43};

    const VjResult rc1 = vj::vm::loadBytesCpp20(vm, nullptr, 4);
    CHECK_EQ(rc1, VJ_RESULT_RUNTIME_ERROR, "vm cpp20 loadBytes: null data -> runtime error");

    const VjResult rc2 = vj::vm::loadBytesCpp20(vm, payload, 0);
    CHECK_EQ(rc2, VJ_RESULT_RUNTIME_ERROR, "vm cpp20 loadBytes: zero size -> runtime error");

    const VjResult rc3 = vj::vm::loadBytesCpp20(vm, payload, sizeof(payload));
    CHECK_EQ(rc3, VJ_RESULT_COMPILE_ERROR, "vm cpp20 loadBytes: deserialize fail -> compile error");

    vj::vm::destroyCpp20(vm);
}

static void test_vm_cpp20_load_file_missing() {
    const VjVMConfig cfg = vj::vm::defaultConfigCpp20();
    VjVM* vm = vj::vm::createWithConfigCpp20(&cfg);
    CHECK(vm != nullptr, "vm cpp20 loadFile: vm created");
    if (!vm) {
        return;
    }

    const VjResult rc = vj::vm::loadFileCpp20(vm, "tests/unit/__missing_day54_cpp20__.bc");
    CHECK_EQ(rc, VJ_RESULT_COMPILE_ERROR, "vm cpp20 loadFile: missing file -> compile error");

    vj::vm::destroyCpp20(vm);
}

// ============================================================================
// runtime_view.hpp tests
// ============================================================================

static void test_runtime_shutdown_signal_observed() {
    vj_runtime_clear_shutdown_request();
    vj_runtime_install_shutdown_handlers();
    CHECK(!vj_runtime_shutdown_requested(), "runtime shutdown: initial state is clear");
    CHECK_EQ(std::raise(SIGTERM), 0, "runtime shutdown: SIGTERM is delivered");
    CHECK(vj_runtime_shutdown_requested(), "runtime shutdown: SIGTERM is observable");
#ifndef VJ_OS_WINDOWS
    struct pollfd wakeup{};
    wakeup.fd = vj_runtime_shutdown_wakeup_fd();
    wakeup.events = POLLIN;
    CHECK(wakeup.fd >= 0, "runtime shutdown: pollable wakeup fd is available");
    CHECK_EQ(poll(&wakeup, 1, 0), 1, "runtime shutdown: SIGTERM wakes the pollable fd");
    CHECK((wakeup.revents & POLLIN) != 0, "runtime shutdown: wakeup fd reports readable");
#endif
    vj_runtime_clear_shutdown_request();
    CHECK(!vj_runtime_shutdown_requested(), "runtime shutdown: clear resets state");
}

static void test_runtime_stats_view() {
    VjRuntimeStats raw{};
    raw.total_allocations = 1000;
    raw.total_deallocations = 500;
    raw.current_memory_usage = 4096;
    raw.peak_memory_usage = 8192;
    raw.gc_collections = 2;
    raw.total_gc_time_ms = 1.5;

    vj::RuntimeStatsView const stats{raw};
    CHECK_EQ(stats.total_allocations(), (std::uint64_t)1000, "RuntimeStats: allocs");
    CHECK_EQ(stats.total_deallocations(), (std::uint64_t)500, "RuntimeStats: deallocs");
    CHECK_EQ(stats.current_memory_usage(), (std::size_t)4096, "RuntimeStats: current_mem");
    CHECK_EQ(stats.peak_memory_usage(), (std::size_t)8192, "RuntimeStats: peak_mem");
    CHECK_EQ(stats.gc_collections(), (std::uint64_t)2, "RuntimeStats: gc_collections");
    CHECK(stats.total_gc_time_ms() > 1.4 && stats.total_gc_time_ms() < 1.6,
          "RuntimeStats: gc_time_ms ~1.5");
}

static void test_runtime_guard_null() {
    vj::RuntimeGuard const rt{nullptr};
    CHECK(!bool(rt), "null runtime_guard: operator bool() == false");
    CHECK(!rt.is_initialized(), "null runtime: not initialized");
    CHECK(rt.get_vm() == nullptr, "null runtime: get_vm() == nullptr");
    CHECK(rt.get_gc() == nullptr, "null runtime: get_gc() == nullptr");
}

static void test_runtime_guard_null_move() {
    vj::RuntimeGuard a{nullptr};
    vj::RuntimeGuard const b{std::move(a)};
    CHECK(!bool(b), "null rt move: b also null");
}

static void test_runtime_guard_null_release() {
    vj::RuntimeGuard rt{nullptr};
    VjRuntime const* raw = rt.release();
    CHECK(!bool(rt), "rt release null: guard empty");
    CHECK(raw == nullptr, "rt release null: raw == nullptr");
}

// ============================================================================
// main
// ============================================================================

int main(int argc, char** argv) {
    std::printf("=== Phase 8 C++20 GC/VM/Runtime Wrapper Tests ===\n");

    if (argc == 2 && std::strcmp(argv[1], "--collections-hash-storage") == 0) {
        int const collection_suite_result = vj_collections_test_suite();
        CHECK(collection_suite_result == 0,
              "collections hash storage: existing public API suite passes");
        test_collection_hash_storage_manual_api();
        test_collection_hash_storage_failure_boundaries();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--event-loop-root-owner") == 0) {
        test_event_loop_roots_are_scoped_to_collecting_vm();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-realm-owner") == 0) {
        test_vm_libuv_realm_rejects_non_owner_loop_access();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-realm-shutdown") == 0) {
        test_libuv_realm_shutdown_closes_admission();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-close-ledger") == 0) {
        test_libuv_realm_close_ledger_balances();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-work-saturation") == 0) {
        test_libuv_work_admission_saturates_and_recovers();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-work-deadline") == 0) {
        test_libuv_work_deadline_cancels_running_work();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-rejection-checkpoint") == 0) {
        test_libuv_rejection_waits_for_owner_checkpoint();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-shutdown-race") == 0) {
        test_libuv_wakeup_lease_survives_owner_shutdown();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-transport-registry") == 0) {
        test_libuv_transport_registry_follows_realm_owner();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-tcp-listener") == 0) {
        test_libuv_transport_tcp_listener_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-tcp-connect") == 0) {
        test_libuv_transport_tcp_connect_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-tcp-accept") == 0) {
        test_libuv_transport_tcp_accept_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-tcp-read") == 0) {
        test_libuv_transport_tcp_partial_read_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-tcp-write") == 0) {
        test_libuv_transport_tcp_bounded_write_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-udp-bind") == 0) {
        test_libuv_transport_udp_bind_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-udp-send") == 0) {
        test_libuv_transport_udp_bounded_send_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-udp-receive") == 0) {
        test_libuv_transport_udp_bounded_receive_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-dns") == 0) {
        test_libuv_transport_dns_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--network-http-parser") == 0) {
        test_network_http_request_head_protocol();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-prepare") == 0) {
        test_libuv_http_client_request_preparation();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-execute") == 0) {
        test_libuv_http_client_execute();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-public-facade") == 0) {
        test_libuv_http_client_public_facade();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-redirect") == 0) {
        test_libuv_http_client_redirect_policy();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-connect") == 0) {
        test_libuv_http_client_connect_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-write") == 0) {
        test_libuv_http_client_write_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-response") == 0) {
        test_libuv_http_client_response_head_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-client-tls") == 0) {
        test_libuv_http_client_tls_handshake();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--network-http-body") == 0) {
        test_network_http_body_protocol();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--network-http-response") == 0) {
        test_network_http_response_head_protocol();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--network-http-multi-message") == 0) {
        test_network_http_multi_message_protocol();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-server-request") == 0) {
        test_libuv_http_server_request_assembly();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-server-reply") == 0) {
        test_libuv_http_server_reply_lifecycle();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--libuv-http-server-facade") == 0) {
        test_libuv_http_server_public_facade();
        int const focused_total = g_pass + g_fail;
        std::printf("%s  %d/%d tests\n",
                    g_fail == 0 ? "PASSED" : "FAILED", g_pass, focused_total);
        return g_fail == 0 ? 0 : 1;
    }

    CHECK(vj_collections_test_suite() == 0,
          "collections public API suite passes");
    test_collection_hash_storage_manual_api();
    test_collection_hash_storage_failure_boundaries();
    test_http_request_frame_move_releases_once();
    test_http_response_sink_is_exactly_once();
    test_http_response_sink_cancel_is_terminal();
    test_http_response_sink_owned_commit_is_exactly_once();
    test_http_response_sink_reset_for_reuse_clears_request_state();

    // gc_view.hpp
    test_gc_type_enum_values();
    test_gc_type_names();
    test_gc_phase_enum_values();
    test_gc_guard_create_destroy();
    test_gc_guard_null();
    test_gc_guard_move();
    test_gc_guard_release();
    test_gc_guard_phase();
    test_gc_guard_collect();
    test_gc_stats_view();
    test_gc_object_view_null();
    test_gc_cpp20_alloc_and_collect();

    test_memory_cpp20_stats();
    test_ffi_cpp20_type_lookup();
    test_ffi_cpp20_marshal_roundtrip();
    test_ffi_cpp20_context_type_registry();
    test_crypto_cpp20_md5();
    test_crypto_cpp20_constant_time_compare();
    test_string_cpp20_starts_with_ends_with();
    test_aead_aes256gcm_roundtrip();
#ifdef VJ_USE_LIBSODIUM
    test_aead_xchacha20poly1305_roundtrip();
    test_ed25519_cpp20_sign_verify();
#endif

    // vm_view.hpp (null/struct-only — no vm.c linked)
    test_vm_stats_view();
    test_vm_guard_null();
    test_vm_guard_null_move();
    test_vm_guard_null_release();
    test_vm_guard_null_ops();
    test_vm_context_owner_is_thread_local();
    test_event_loop_roots_are_scoped_to_collecting_vm();
    test_vm_destroy_preserves_other_vm_libuv_work();
    test_vm_libuv_realm_rejects_non_owner_loop_access();
    test_libuv_realm_shutdown_closes_admission();
    test_libuv_realm_close_ledger_balances();
    test_libuv_work_admission_saturates_and_recovers();
    test_libuv_work_deadline_cancels_running_work();
    test_libuv_rejection_waits_for_owner_checkpoint();
    test_libuv_wakeup_lease_survives_owner_shutdown();
    test_libuv_transport_registry_follows_realm_owner();
    test_libuv_transport_tcp_listener_lifecycle();
    test_libuv_transport_tcp_connect_lifecycle();
    test_libuv_transport_tcp_accept_lifecycle();
    test_libuv_transport_tcp_partial_read_lifecycle();
    test_libuv_transport_tcp_bounded_write_lifecycle();
    test_libuv_transport_udp_bind_lifecycle();
    test_libuv_transport_udp_bounded_send_lifecycle();
    test_libuv_transport_udp_bounded_receive_lifecycle();
    test_libuv_transport_dns_lifecycle();
    test_libuv_http_client_request_preparation();
    test_libuv_http_client_execute();
    test_libuv_http_client_public_facade();
    test_libuv_http_client_redirect_policy();
    test_libuv_http_client_connect_lifecycle();
    test_network_http_request_head_protocol();
    test_network_http_body_protocol();
    test_network_http_response_head_protocol();
    test_network_http_multi_message_protocol();
    test_libuv_http_server_request_assembly();
    test_libuv_http_server_reply_lifecycle();
    test_libuv_http_server_public_facade();
    test_vm_realms_scale_concurrently();
    test_vm_cpp20_call_value_native();
    test_vm_cpp20_call_value_closure();
    test_vm_cpp20_call_value_native_tier_entry();
    test_vm_cpp20_native_default_preserves_cold_baseline_entry();
    test_vm_cpp20_default_native_tier_promotes_retained_ir();
    test_vm_cpp20_native_tier_preserves_tagged_any_bits();
    test_vm_cpp20_native_tier_reads_managed_field_bits();
    test_vm_cpp20_native_tier_writes_managed_field_bits();
    test_function_effect_metadata_covers_all_categories();
    test_vm_cpp20_native_tier_rejects_non_pure_effect();
    test_vm_cpp20_native_tier_supports_explicit_opt_out();
    test_vm_cpp20_load_module_null_guards();
    test_vm_cpp20_load_bytes_guards_and_deserialize_fail();
    test_vm_cpp20_load_file_missing();

    // runtime_view.hpp (null/struct-only — no runtime.c linked)
    test_runtime_shutdown_signal_observed();
    test_runtime_stats_view();
    test_runtime_guard_null();
    test_runtime_guard_null_move();
    test_runtime_guard_null_release();

    int const total = g_pass + g_fail;
    std::printf("%s  %d/%d tests\n", g_fail == 0 ? "PASSED" : "FAILED", g_pass, total);
    return g_fail == 0 ? 0 : 1;
}
