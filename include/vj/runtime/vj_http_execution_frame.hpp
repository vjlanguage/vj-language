#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

#include "vj/runtime/ownership.hpp"

namespace vj::runtime {

inline constexpr std::uint32_t VJ_HTTP_EXECUTION_FRAME_ABI_VERSION = 2u;
inline constexpr std::uintptr_t VJ_HTTP_DIRECT_REQUEST_TAG = 1u;
inline constexpr std::uintptr_t VJ_HTTP_DIRECT_RESPONSE_TAG = 2u;
inline constexpr std::uintptr_t VJ_HTTP_DIRECT_ROUTE_TAG = 3u;
inline constexpr std::uintptr_t VJ_HTTP_DIRECT_TAG_MASK = 3u;

static_assert(ownership::HttpFrameOwnership::request_frame ==
              ownership::HandleTransfer::BorrowedView);
static_assert(ownership::HttpFrameOwnership::response_sink ==
              ownership::HandleTransfer::BorrowedView);
static_assert(ownership::HttpFrameOwnership::transport_slices ==
              ownership::HandleTransfer::BorrowedView);
static_assert(!ownership::HttpFrameOwnership::public_aggregate_materialized_before_entry);
static_assert(ownership::HttpFrameOwnership::commit_payload_borrowed_until_callback_returns);
static_assert(!ownership::HttpFrameOwnership::global_storage_allowed);
static_assert(!ownership::HttpFrameOwnership::heap_storage_allowed);
static_assert(!ownership::HttpFrameOwnership::detached_task_allowed);
static_assert(!ownership::HttpFrameOwnership::post_request_callback_allowed);
static_assert(ownership::HttpFrameOwnership::borrow_across_await_requires_owned_promotion);

struct VjHttpBorrowedSlice {
    const char* data = nullptr;
    std::size_t size = 0;
};

struct VjHttpBorrowedHeader {
    VjHttpBorrowedSlice name{};
    VjHttpBorrowedSlice value{};
};

struct VjHttpBorrowedRouteParam {
    VjHttpBorrowedSlice name{};
    VjHttpBorrowedSlice value{};
};

struct VjHttpAsyncRouteMetadata {
    VjHttpBorrowedSlice method{};
    VjHttpBorrowedSlice base_url{};
    VjHttpBorrowedSlice path{};
    bool direct = false;
};

// Immutable compiler-owned description of one scalar JSON response
// field. The descriptor and all pointed-to bytes live for the process
// lifetime; request data remains borrowed from the owner-local frame.
enum class VjHttpJsonValueSource : std::uint64_t {
    literal = 0,
    body_string = 1,
    tail_parameter = 2,
    path = 3,
    header = 4,
    query_parameter = 5,
    request_id = 6,
    body = 7,
    cookie = 8,
    method = 9,
    integer_literal = 10,
    boolean_literal = 11,
    body_integer = 12,
    body_boolean = 13,
};

struct VjHttpJsonFieldPlan {
    VjHttpJsonValueSource source = VjHttpJsonValueSource::literal;
    const char* output_key = nullptr;
    std::uint64_t output_key_size = 0;
    const char* source_key = nullptr;
    std::uint64_t source_key_size = 0;
};

// A middleware layer is a state transition over one owner-local request
// context. This mirrors Express Router's `next`/response/error progression
// without allocating a closure or rebuilding Request/Response aggregates for
// every layer. `pending` reserves the async continuation state; synchronous
// plans emitted today never return it.
enum class VjHttpMiddlewareDecision : std::uint64_t {
    continue_request = 0,
    response_committed = 1,
    error = 2,
    pending = 3,
    invalid = 4,
};

// The route planner has exactly two handler entry modes. Unsupported or
// unstable handlers are never coerced into the borrowed ABI; they stay on the
// managed aggregate dispatcher. A selected sidecar may deopt only while its
// ordinary handler identity is still available for reconstruction.
enum class VjHttpRouteEntryMode : std::uint8_t {
    managed_aggregate = 0,
    borrowed_frame = 1,
};

enum class VjHttpRouteFallbackReason : std::uint8_t {
    unsupported_handler = 0,
    deoptimization = 1,
};

// Canonical managed-object field layout for the HTTP frame views. These
// offsets are part of the compiler/runtime contract: frame lowering, lazy
// materialization, and response helpers must not carry independent magic
// numbers for the same shape.
enum class VjHttpRequestField : std::uint8_t {
    method = 0,
    path = 1,
    query = 2,
    queryParams = 3,
    body = 4,
    bodyValue = 5,
    headers = 6,
    connId = 7,
    serverId = 8,
    params = 9,
    cookies = 10,
    ip = 11,
    hostname = 12,
    protocol = 13,
    secure = 14,
    baseUrl = 15,
    routePath = 16,
    route = 17,
    originalUrl = 18,
};

enum class VjHttpResponseField : std::uint8_t {
    server = 0,
    connection = 1,
    status = 2,
    headers = 3,
    body = 4,
    request = 5,
};

inline constexpr std::size_t VJ_HTTP_REQUEST_FIELD_COUNT = 19;
inline constexpr std::size_t VJ_HTTP_RESPONSE_FIELD_COUNT = 6;

static_assert(static_cast<std::uint8_t>(VjHttpRequestField::body) == 4);
static_assert(static_cast<std::uint8_t>(VjHttpRequestField::headers) == 6);
static_assert(static_cast<std::uint8_t>(VjHttpRequestField::secure) == 14);
static_assert(static_cast<std::uint8_t>(VjHttpResponseField::request) == 5);
static_assert(static_cast<std::size_t>(VjHttpRequestField::originalUrl) + 1 ==
              VJ_HTTP_REQUEST_FIELD_COUNT);
static_assert(static_cast<std::size_t>(VjHttpResponseField::request) + 1 ==
              VJ_HTTP_RESPONSE_FIELD_COUNT);

struct VjHttpRouteFallbackContract {
    static constexpr bool unsupported_handlers_use_managed_aggregate = true;
    static constexpr bool deoptimization_reconstructs_from_owner_record = true;
    static constexpr bool frame_only_handlers_have_no_aggregate_reconstruction = true;
};

static_assert(VjHttpRouteFallbackContract::unsupported_handlers_use_managed_aggregate);
static_assert(VjHttpRouteFallbackContract::deoptimization_reconstructs_from_owner_record);
static_assert(VjHttpRouteFallbackContract::frame_only_handlers_have_no_aggregate_reconstruction);

struct VjHttpRequestFrame;
class VjHttpResponseSink;

using VjHttpFrameReleaseFn = void (*)(void* owner, VjHttpRequestFrame* frame) noexcept;
using VjHttpRouteFieldLoaderFn = std::int64_t (*)(void* owner,
                                                  std::int64_t field_index);
using VjHttpFrameFieldFn = std::int64_t (*)(void* owner, std::int64_t field_index);
using VjHttpFrameFieldLengthFn = std::int64_t (*)(void* owner, std::int64_t field_index);
using VjHttpFrameRouteContextFn = bool (*)(void* owner,
                                           const char* method, std::size_t method_size,
                                           const char* base_url, std::size_t base_url_size,
                                           const char* route_path, std::size_t route_path_size,
                                           bool direct);
using VjHttpFrameMiddlewareFn = std::uint64_t (*)(VjHttpRequestFrame* frame,
                                                  VjHttpResponseSink* sink);

/**
 * Owner-local transport view. The slices are borrowed for the lifetime of the
 * frame; a release callback owns the transport record and is called exactly
 * once when the frame is destroyed or moved-from ownership is discarded.
 */
struct VjHttpRequestFrame {
    std::uint32_t abi_version = VJ_HTTP_EXECUTION_FRAME_ABI_VERSION;
    std::uint32_t shape_id = 0;
    std::int32_t server_id = -1;
    std::uint64_t connection_id = 0;
    VjHttpBorrowedSlice method{};
    VjHttpBorrowedSlice uri{};
    VjHttpBorrowedSlice query{};
    VjHttpBorrowedSlice body{};
    const VjHttpBorrowedHeader* headers = nullptr;
    std::size_t header_count = 0;
    const VjHttpBorrowedRouteParam* route_params = nullptr;
    std::size_t route_param_count = 0;
    void* owner = nullptr;
    VjHttpFrameFieldFn field_loader = nullptr;
    VjHttpFrameFieldLengthFn field_length_loader = nullptr;
    VjHttpFrameRouteContextFn route_context_loader = nullptr;
    VjHttpRouteFieldLoaderFn route_field_loader = nullptr;
    VjHttpFrameReleaseFn release_fn = nullptr;

    VjHttpRequestFrame() = default;
    VjHttpRequestFrame(const VjHttpRequestFrame&) = delete;
    VjHttpRequestFrame& operator=(const VjHttpRequestFrame&) = delete;

    VjHttpRequestFrame(VjHttpRequestFrame&& other) noexcept {
        move_from(std::move(other));
    }

    VjHttpRequestFrame& operator=(VjHttpRequestFrame&& other) noexcept {
        if (this != &other) {
            release();
            move_from(std::move(other));
        }
        return *this;
    }

    ~VjHttpRequestFrame() { release(); }

    void release() noexcept {
        if (release_fn == nullptr) {
            return;
        }
        VjHttpFrameReleaseFn const callback = release_fn;
        release_fn = nullptr;
        callback(owner, this);
        owner = nullptr;
    }

private:
    void move_from(VjHttpRequestFrame&& other) noexcept {
        abi_version = other.abi_version;
        shape_id = other.shape_id;
        server_id = other.server_id;
        connection_id = other.connection_id;
        method = other.method;
        uri = other.uri;
        query = other.query;
        body = other.body;
        headers = other.headers;
        header_count = other.header_count;
        route_params = other.route_params;
        route_param_count = other.route_param_count;
        owner = other.owner;
        field_loader = other.field_loader;
        field_length_loader = other.field_length_loader;
        route_context_loader = other.route_context_loader;
        route_field_loader = other.route_field_loader;
        release_fn = other.release_fn;
        other.owner = nullptr;
        other.field_loader = nullptr;
        other.field_length_loader = nullptr;
        other.route_context_loader = nullptr;
        other.route_field_loader = nullptr;
        other.release_fn = nullptr;
        other.method = {};
        other.uri = {};
        other.query = {};
        other.body = {};
        other.headers = nullptr;
        other.header_count = 0;
        other.route_params = nullptr;
        other.route_param_count = 0;
    }
};

struct VjHttpResponseCommit {
    std::int32_t status = 200;
    VjHttpBorrowedSlice headers{};
    VjHttpBorrowedSlice body{};
    bool apply_api_transport_headers = false;
};

using VjHttpResponseCommitFn = bool (*)(void* owner,
                                         const VjHttpResponseCommit* commit) noexcept;
// Owned response body callback. The callback must consume or release the
// body before returning; it may move the string into an owner-loop write
// record, but must not retain a pointer into it after return.
using VjHttpResponseCommitOwnedFn = bool (*)(void* owner, std::int32_t status,
                                              VjHttpBorrowedSlice content_type,
                                              VjHttpBorrowedSlice headers,
                                              std::string&& body,
                                              bool apply_api_transport_headers) noexcept;
using VjHttpResponseCancelFn = void (*)(void* owner) noexcept;

enum class VjHttpResponseState : std::uint8_t {
    ready = 0,
    committing = 1,
    committed = 2,
    cancelled = 3,
    failed = 4,
    invalid = 5,
};

/**
 * Exactly-once response terminal state. The borrowed commit path does not
 * own header/body bytes; the caller must keep them alive until the commit
 * callback returns. The owned commit path transfers body ownership to the
 * callback, which must consume it before returning. Transport
 * implementations may move owned bytes into an owner-loop queue.
 */
class VjHttpResponseSink final {
public:
    VjHttpResponseSink(void* owner, VjHttpResponseCommitFn commit_fn,
                       VjHttpResponseCancelFn cancel_fn,
                       VjHttpResponseCommitOwnedFn commit_owned_fn = nullptr) noexcept
        : owner_(owner), commit_fn_(commit_fn), commit_owned_fn_(commit_owned_fn),
          cancel_fn_(cancel_fn) {}

    VjHttpResponseSink(const VjHttpResponseSink&) = delete;
    VjHttpResponseSink& operator=(const VjHttpResponseSink&) = delete;

    bool commit(const VjHttpResponseCommit& response) noexcept {
        std::uint8_t expected = static_cast<std::uint8_t>(VjHttpResponseState::ready);
        if (!state_.compare_exchange_strong(
                expected, static_cast<std::uint8_t>(VjHttpResponseState::committing),
                std::memory_order_acq_rel, std::memory_order_acquire)) {
            return false;
        }
        const bool committed = commit_fn_ != nullptr && commit_fn_(owner_, &response);
        state_.store(static_cast<std::uint8_t>(committed
                                                   ? VjHttpResponseState::committed
                                                   : VjHttpResponseState::failed),
                     std::memory_order_release);
        return committed;
    }

    bool commit_owned(std::string&& body) noexcept {
        return commit_owned(status_, {}, headers(), apply_api_transport_headers_, std::move(body));
    }

    bool commit_owned(VjHttpBorrowedSlice response_headers, std::string&& body) noexcept {
        return commit_owned(status_, {}, response_headers, apply_api_transport_headers_,
                            std::move(body));
    }

    bool commit_owned(std::int32_t response_status, VjHttpBorrowedSlice response_headers,
                      bool response_apply_api_transport_headers,
                      std::string&& body) noexcept {
        return commit_owned(response_status, {}, response_headers,
                            response_apply_api_transport_headers, std::move(body));
    }

    bool commit_owned(std::int32_t response_status, VjHttpBorrowedSlice response_content_type,
                      VjHttpBorrowedSlice response_headers,
                      bool response_apply_api_transport_headers,
                      std::string&& body) noexcept {
        std::uint8_t expected = static_cast<std::uint8_t>(VjHttpResponseState::ready);
        if (!state_.compare_exchange_strong(
                expected, static_cast<std::uint8_t>(VjHttpResponseState::committing),
                std::memory_order_acq_rel, std::memory_order_acquire)) {
            return false;
        }
        const bool committed = commit_owned_fn_ != nullptr &&
            commit_owned_fn_(owner_, response_status, response_content_type, response_headers,
                             std::move(body), response_apply_api_transport_headers);
        state_.store(static_cast<std::uint8_t>(committed
                                                   ? VjHttpResponseState::committed
                                                   : VjHttpResponseState::failed),
                     std::memory_order_release);
        return committed;
    }

    bool cancel() noexcept {
        std::uint8_t expected = static_cast<std::uint8_t>(VjHttpResponseState::ready);
        if (!state_.compare_exchange_strong(
                expected, static_cast<std::uint8_t>(VjHttpResponseState::cancelled),
                std::memory_order_acq_rel, std::memory_order_acquire)) {
            return false;
        }
        if (cancel_fn_ != nullptr) {
            cancel_fn_(owner_);
        }
        return true;
    }

    VjHttpResponseState state() const noexcept {
        return static_cast<VjHttpResponseState>(state_.load(std::memory_order_acquire));
    }

    // Response metadata belongs to the borrowed sink while a synchronous
    // frame handler is running. Keeping it beside the exactly-once state lets
    // the direct frame ABI implement Response helpers without constructing a
    // public Response aggregate or a per-request token record.
    bool set_status(std::int64_t status) noexcept {
        if (status < 100 || status > 999 || state() != VjHttpResponseState::ready) {
            return false;
        }
        status_ = static_cast<std::int32_t>(status);
        return true;
    }

    bool set_header(const char* name, std::size_t name_size,
                   const char* value, std::size_t value_size) noexcept {
        if (!name || name_size == 0 || !value ||
            std::memchr(name, '\r', name_size) != nullptr ||
            std::memchr(name, '\n', name_size) != nullptr ||
            std::memchr(value, '\r', value_size) != nullptr ||
            std::memchr(value, '\n', value_size) != nullptr ||
            state() != VjHttpResponseState::ready) {
            return false;
        }
        headers_.append(name, name_size);
        headers_.append(": ");
        headers_.append(value, value_size);
        headers_.append("\r\n");
        return true;
    }

    bool set_api_transport_headers() noexcept {
        if (state() != VjHttpResponseState::ready) return false;
        apply_api_transport_headers_ = true;
        return true;
    }

    void set_transport_identity(std::int32_t server_id,
                                std::uint64_t connection_id) noexcept {
        server_id_ = server_id;
        connection_id_ = connection_id;
    }

    void set_request_frame(VjHttpRequestFrame* frame) noexcept {
        request_frame_ = frame;
    }

    VjHttpRequestFrame* request_frame() const noexcept { return request_frame_; }

    void set_suppress_response_body(bool suppress) noexcept {
        suppress_response_body_ = suppress;
    }

    bool suppress_response_body() const noexcept { return suppress_response_body_; }

    void set_vm_owned_async_values(bool enabled) noexcept {
        vm_owned_async_values_ = enabled;
    }
    bool vm_owned_async_values() const noexcept { return vm_owned_async_values_; }

    void* owner() const noexcept { return owner_; }

    std::int32_t server_id() const noexcept { return server_id_; }
    std::uint64_t connection_id() const noexcept { return connection_id_; }
    std::int32_t status() const noexcept { return status_; }
    VjHttpBorrowedSlice headers() const noexcept {
        return {headers_.data(), headers_.size()};
    }
    bool apply_api_transport_headers() const noexcept {
        return apply_api_transport_headers_;
    }

    void retain_async() noexcept {
        async_references_.fetch_add(1, std::memory_order_acq_rel);
    }

    bool release_async() noexcept {
        std::size_t expected = async_references_.load(std::memory_order_acquire);
        while (expected != 0 && !async_references_.compare_exchange_weak(
                   expected, expected - 1, std::memory_order_acq_rel,
                   std::memory_order_acquire)) {}
        return expected != 0;
    }

    std::size_t async_references() const noexcept {
        return async_references_.load(std::memory_order_acquire);
    }

    // The integrated HTTP owner recycles a terminal sink only after all
    // asynchronous references have been released. Preserve the callback
    // functions and header-buffer capacity, but restore exact per-request
    // state before the owner binds the sink to a new lifetime.
    void reset_for_reuse(void* owner) noexcept {
        owner_ = owner;
        state_.store(static_cast<std::uint8_t>(VjHttpResponseState::ready),
                     std::memory_order_release);
        async_references_.store(0, std::memory_order_release);
        server_id_ = -1;
        connection_id_ = 0;
        status_ = 200;
        request_frame_ = nullptr;
        headers_.clear();
        apply_api_transport_headers_ = false;
        suppress_response_body_ = false;
        vm_owned_async_values_ = false;
    }

private:
    void* owner_ = nullptr;
    VjHttpResponseCommitFn commit_fn_ = nullptr;
    VjHttpResponseCommitOwnedFn commit_owned_fn_ = nullptr;
    VjHttpResponseCancelFn cancel_fn_ = nullptr;
    std::atomic<std::uint8_t> state_{static_cast<std::uint8_t>(VjHttpResponseState::ready)};
    std::atomic<std::size_t> async_references_{0};
    std::int32_t server_id_ = -1;
    std::uint64_t connection_id_ = 0;
    std::int32_t status_ = 200;
    VjHttpRequestFrame* request_frame_ = nullptr;
    std::string headers_;
    bool apply_api_transport_headers_ = false;
    bool suppress_response_body_ = false;
    bool vm_owned_async_values_ = false;
};

}  // namespace vj::runtime
