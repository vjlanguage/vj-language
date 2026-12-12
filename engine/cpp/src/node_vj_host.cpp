#include "node_api.h"

#include "vj/compiler_host_contract.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/checked_source_program.hpp"
#include "vj/cpp_product_runner.h"
#include "vj/component_http_job_coordinator.hpp"
#include "vj/component_product_result.hpp"
#include "vj/http_decoded_request.hpp"
#include "vj/http_request_target.hpp"
#include "vj/text_decoding.hpp"
#include "vj/value_store.hpp"
#include "frontend.hpp"
#include "Loop.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

class NodeHandleScope final {
    napi_env env_{};
    napi_handle_scope scope_{};
public:
    explicit NodeHandleScope(napi_env env) : env_(env) {
        if (napi_open_handle_scope(env_, &scope_) != napi_ok)
            throw std::runtime_error("could not open a Node handle scope for the HTTP exchange");
    }
    ~NodeHandleScope() {
        if (scope_) (void)napi_close_handle_scope(env_, scope_);
    }
    NodeHandleScope(const NodeHandleScope&) = delete;
    NodeHandleScope& operator=(const NodeHandleScope&) = delete;
};

bool bind_node_event_loop(napi_env env, std::string& error) {
    uv_loop_s* loop = nullptr;
    if (napi_get_uv_event_loop(env, &loop) != napi_ok || !loop) {
        error = "could not obtain the Node environment event loop";
        return false;
    }
    try {
        // HostLoop uses uSockets wake callbacks and timers. Integrating its
        // loop with Node's libuv loop lets Node drive those callbacks instead
        // of leaving the VJ scheduler's wake flag permanently pending.
        (void)uWS::Loop::get(loop);
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    } catch (...) {
        error = "could not integrate the VJ host loop with Node";
        return false;
    }
}

class NodeValueResource final : public vj::engine::cpp::NativeResource {
public:
    NodeValueResource(napi_env env, napi_value value) : env_(env) {
        napi_value holder{};
        if (napi_create_array_with_length(env_, 1, &holder) != napi_ok ||
            napi_set_element(env_, holder, 0, value) != napi_ok ||
            napi_create_reference(env_, holder, 1, &reference_) != napi_ok) {
            throw std::runtime_error("could not retain JavaScript value");
        }
    }

    ~NodeValueResource() override {
        if (reference_) (void)napi_delete_reference(env_, reference_);
    }

    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::NodeValue);
    }

    napi_value value() const {
        napi_value holder{}, result{};
        if (napi_get_reference_value(env_, reference_, &holder) != napi_ok || !holder ||
            napi_get_element(env_, holder, 0, &result) != napi_ok) {
            throw std::runtime_error("could not read retained JavaScript value");
        }
        return result;
    }

private:
    napi_env env_{};
    napi_ref reference_{};
};

class NodeHttpLiveResponseExchange;

struct HostState {
    napi_env env{};
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> program;
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> source_program;
    VjCppProductSessionOwner session;
    napi_ref http_handler_reference{};
    napi_ref live_pump_notifier_reference{};
    napi_ref live_pump_now_reference{};
    napi_ref promise_then_reference{};
    napi_ref promise_rejection_handler_reference{};
    std::unordered_map<std::uint64_t,
        std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream>> live_request_bodies;
    std::unordered_map<std::uint64_t, std::shared_ptr<NodeHttpLiveResponseExchange>> live_responses;
    bool closed = false;
    bool http_prepared = false;
    bool environment_closing = false;
    bool cleanup_registered = false;

    bool close(char* error, std::size_t error_size) {
        if (closed) return true;
        const bool succeeded = !session || vj_cpp_product_session_close(session.get(), error, error_size) == 0;
        session.reset();
        live_request_bodies.clear();
        live_responses.clear();
        if (http_handler_reference && !environment_closing)
            (void)napi_delete_reference(env, http_handler_reference);
        http_handler_reference = nullptr;
        if (live_pump_notifier_reference && !environment_closing)
            (void)napi_delete_reference(env, live_pump_notifier_reference);
        live_pump_notifier_reference = nullptr;
        if (live_pump_now_reference && !environment_closing)
            (void)napi_delete_reference(env, live_pump_now_reference);
        live_pump_now_reference = nullptr;
        if (promise_then_reference && !environment_closing)
            (void)napi_delete_reference(env, promise_then_reference);
        promise_then_reference = nullptr;
        if (promise_rejection_handler_reference && !environment_closing)
            (void)napi_delete_reference(env, promise_rejection_handler_reference);
        promise_rejection_handler_reference = nullptr;
        closed = true;
        return succeeded;
    }
};

void node_live_pump_wakeup(void* context) noexcept {
    auto* host=static_cast<HostState*>(context);
    if(!host || host->closed || host->environment_closing ||
        !host->live_pump_notifier_reference)return;
    napi_handle_scope scope{};
    if(napi_open_handle_scope(host->env,&scope)!=napi_ok)return;
    napi_value callback{},receiver{},ignored{};
    const bool called=napi_get_reference_value(host->env,
        host->live_pump_notifier_reference,&callback)==napi_ok && callback &&
        napi_get_undefined(host->env,&receiver)==napi_ok &&
        napi_call_function(host->env,receiver,callback,0,nullptr,&ignored)==napi_ok;
    if(!called){
        bool pending=false;
        if(napi_is_exception_pending(host->env,&pending)==napi_ok && pending){
            napi_value exception{};
            if(napi_get_and_clear_last_exception(host->env,&exception)==napi_ok && exception)
                (void)napi_fatal_exception(host->env,exception);
        }
    }
    (void)napi_close_handle_scope(host->env,scope);
}

struct ProductResultState {
    napi_env env{};
    HostState* host{};
    napi_ref host_reference{};
    VjCppProductResultOwner result;

    ~ProductResultState() {
        if (host_reference && host && !host->environment_closing) {
            (void)napi_delete_reference(env, host_reference);
        }
    }
};

struct InvocationState {
    napi_env env{};
    HostState* host{};
    napi_ref host_reference{};
    VjCppProductResultOwner task;
    std::vector<VjCppProductArgumentOwner> arguments;
    std::uint64_t pending_ticket{};
    bool immediate=false;

    ~InvocationState() {
        if (host_reference && host && !host->environment_closing) {
            (void)napi_delete_reference(env, host_reference);
        }
    }
};

struct ParkedEffect {
    std::vector<std::uint64_t> tickets;
    char diagnostic[256]{};
};

napi_value throw_error(napi_env env, const char* message) {
    (void)napi_throw_error(env, nullptr, message && *message ? message : "VJ Node host operation failed");
    return nullptr;
}

bool read_string(napi_env env, napi_value value, std::string& output) {
    std::size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) return false;
    output.resize(length + 1);
    std::size_t written = 0;
    if (napi_get_value_string_utf8(env, value, output.data(), length + 1, &written) != napi_ok ||
        written != length) return false;
    output.resize(length);
    return true;
}

bool make_string(napi_env env, const char* value, napi_value* output) {
    return napi_create_string_utf8(env, value, NAPI_AUTO_LENGTH, output) == napi_ok;
}

bool read_node_string_wtf8(napi_env env, napi_value value, std::string& output) {
    try {
        std::size_t length = 0;
        if (napi_get_value_string_utf16(env, value, nullptr, 0, &length) != napi_ok) return false;
        std::vector<char16_t> units(length + 1);
        std::size_t written = 0;
        if (napi_get_value_string_utf16(env, value, units.data(), units.size(), &written) != napi_ok ||
            written != length) return false;
        units.resize(length);
        output = vj::engine::cpp::encode_utf16_wtf8(units);
        return true;
    } catch (...) {
        return false;
    }
}

class NodeHttpLiveResponseExchange final
    : public vj::engine::cpp::ComponentHttpLiveResponseExchange,
      public std::enable_shared_from_this<NodeHttpLiveResponseExchange> {
    struct EndCallbackBinding {
        std::shared_ptr<NodeHttpLiveResponseExchange> owner;
        EndCompletion completion;
        bool called = false;
    };
    struct DrainEventBinding {
        std::shared_ptr<NodeHttpLiveResponseExchange> owner;
        std::uint64_t id = 0;
        bool drained = false;
    };
    struct DrainWaiter {
        std::function<void(bool)> callback;
        napi_ref drain_listener{};
        napi_ref terminal_listener{};
        DrainEventBinding drain_binding;
        DrainEventBinding terminal_binding;
    };
    napi_env env_{};
    napi_ref response_{};
    napi_ref next_{};
    napi_ref pump_live_now_{};
    napi_threadsafe_function input_demand_{};
    napi_async_context async_context_{};
    bool* environment_closing_{};
    bool headers_sent_ = false;
    bool completed_ = false;
    vj::engine::cpp::HttpTransport::ResponseCompletion completion_;
    std::map<std::uint64_t, std::unique_ptr<DrainWaiter>> drain_waiters_;
    std::uint64_t next_drain_waiter_id_ = 1;

    static void finalize_end_callback(napi_env, void* data, void*) {
        delete static_cast<EndCallbackBinding*>(data);
    }

    static napi_value end_callback(napi_env env, napi_callback_info info) {
        napi_value argument{};
        std::size_t count = 1;
        void* data = nullptr;
        if (napi_get_cb_info(env, info, &count, &argument, nullptr, &data) != napi_ok || !data)
            return nullptr;
        auto* binding = static_cast<EndCallbackBinding*>(data);
        napi_value undefined{};
        if (napi_get_undefined(env, &undefined) != napi_ok) return nullptr;
        if (binding->called) return undefined;
        binding->called = true;
        try {
            std::shared_ptr<vj::engine::cpp::NativeResource> error_value;
            napi_valuetype type = napi_undefined;
            if (count == 1 && napi_typeof(env, argument, &type) == napi_ok &&
                type != napi_undefined && type != napi_null) {
                error_value = std::make_shared<NodeValueResource>(env, argument);
            }
            auto owner = binding->owner;
            if (binding->completion) binding->completion(std::move(error_value));
            binding->completion = {};
            binding->owner.reset();
            if (owner) {
                std::string error;
                napi_value callback{}, receiver{}, ignored{};
                if (!owner->pump_live_now_ ||
                    napi_get_reference_value(env, owner->pump_live_now_, &callback) != napi_ok || !callback ||
                    !(receiver = owner->response())) {
                    return throw_error(env, "Node live request completion pump is unavailable");
                }
                napi_callback_scope callback_scope{};
                if (napi_open_callback_scope(env, receiver, owner->async_context_, &callback_scope) != napi_ok)
                    return throw_error(env, "could not open Node callback scope for response end completion");
                const auto status = napi_make_callback(env, owner->async_context_, receiver, callback,
                    0, nullptr, &ignored);
                (void)napi_close_callback_scope(env, callback_scope);
                if (status != napi_ok) return nullptr;
            }
            return undefined;
        } catch (const std::exception& exception) {
            return throw_error(env, exception.what());
        } catch (...) {
            return throw_error(env, "Node response end callback completion failed");
        }
    }

    static napi_value drain_event_callback(napi_env env, napi_callback_info info) {
        std::size_t count = 0;
        void* data = nullptr;
        if (napi_get_cb_info(env, info, &count, nullptr, nullptr, &data) != napi_ok || !data)
            return nullptr;
        auto* binding = static_cast<DrainEventBinding*>(data);
        auto owner = binding->owner;
        const auto id = binding->id;
        const bool drained = binding->drained;
        if (owner) owner->settle_drain(id, drained);
        napi_value result{};
        return napi_get_undefined(env, &result) == napi_ok ? result : nullptr;
    }

    void remove_drain_waiter(std::uint64_t id) {
        const auto found = drain_waiters_.find(id);
        if (found == drain_waiters_.end()) return;
        auto waiter = std::move(found->second);
        drain_waiters_.erase(found);
        if (environment_closing_ && *environment_closing_) return;
        NodeHandleScope scope(env_);
        napi_value target{};
        if (response_ && napi_get_reference_value(env_, response_, &target) == napi_ok && target) {
            const auto remove = [&](const char* event_name, napi_ref& listener, bool release) {
                if (!listener) return;
                napi_value event{}, callback{}, ignored{};
                if (napi_create_string_utf8(env_, event_name, NAPI_AUTO_LENGTH, &event) == napi_ok &&
                    napi_get_reference_value(env_, listener, &callback) == napi_ok && callback) {
                    std::array<napi_value, 2> arguments{event, callback};
                    std::string error;
                    (void)call(target, "off", arguments, &ignored, error);
                }
                if (release) {
                    (void)napi_delete_reference(env_, listener);
                    listener = nullptr;
                }
            };
            remove("drain", waiter->drain_listener, true);
            remove("finish", waiter->terminal_listener, false);
            remove("close", waiter->terminal_listener, true);
        }
        if (waiter->drain_listener) (void)napi_delete_reference(env_, waiter->drain_listener);
        if (waiter->terminal_listener) (void)napi_delete_reference(env_, waiter->terminal_listener);
    }

    void settle_drain(std::uint64_t id, bool drained) {
        const auto found = drain_waiters_.find(id);
        if (found == drain_waiters_.end()) return;
        auto callback = std::move(found->second->callback);
        remove_drain_waiter(id);
        if (callback) callback(drained);
    }

    napi_value response() const {
        napi_value value{};
        if (!response_ || napi_get_reference_value(env_, response_, &value) != napi_ok || !value)
            throw std::runtime_error("Node ServerResponse is no longer retained");
        return value;
    }

    bool call(napi_value receiver, const char* name, std::span<napi_value> arguments,
        napi_value* result, std::string& error) {
        napi_value method{};
        if (napi_get_named_property(env_, receiver, name, &method) != napi_ok) {
            error = std::string("could not read Node ServerResponse.") + name;
            return false;
        }
        napi_callback_scope callback_scope{};
        if (napi_open_callback_scope(env_, receiver, async_context_, &callback_scope) != napi_ok) {
            error = std::string("could not open Node callback scope for ServerResponse.") + name;
            return false;
        }
        const auto status = napi_make_callback(env_, async_context_, receiver, method,
            arguments.size(), arguments.data(), result);
        (void)napi_close_callback_scope(env_, callback_scope);
        if (status != napi_ok) {
            error = std::string("Node ServerResponse.") + name + " failed";
            return false;
        }
        return true;
    }

    bool read_headers(const vj::engine::cpp::HttpTransportResponseHead& head,
        napi_value* raw_headers, std::string& error) {
        auto headers = head.headers;
        if (head.content_length) {
            bool present = false;
            for (const auto& [name, value] : headers) {
                (void)value;
                std::string lowered(name.view());
                std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
                    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : static_cast<char>(c);
                });
                if (lowered == "content-length") present = true;
            }
            if (!present) headers.emplace_back("content-length", std::to_string(*head.content_length));
        }
        if (napi_create_array_with_length(env_, headers.size() * 2, raw_headers) != napi_ok) {
            error = "could not allocate Node raw response headers";
            return false;
        }
        for (std::size_t index = 0; index < headers.size(); ++index) {
            const auto make = [&](std::string_view text, napi_value* value) {
                return napi_create_string_utf8(env_, text.data(), text.size(), value) == napi_ok;
            };
            napi_value name{}, value{};
            if (!make(headers[index].first.view(), &name) ||
                !make(headers[index].second.view(), &value) ||
                napi_set_element(env_, *raw_headers, static_cast<std::uint32_t>(index * 2), name) != napi_ok ||
                napi_set_element(env_, *raw_headers, static_cast<std::uint32_t>(index * 2 + 1), value) != napi_ok) {
                error = "could not encode Node raw response headers";
                return false;
            }
        }
        return true;
    }

    bool stage_headers(
        const std::vector<std::pair<vj::engine::cpp::HttpTransportText,
                                    vj::engine::cpp::HttpTransportText>>& headers,
        std::string& error) {
        std::vector<std::string> set_names;
        set_names.reserve(headers.size());
        const auto target = response();
        for (const auto& [name, value] : headers) {
            std::string lowered(name.view());
            std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
                return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : static_cast<char>(c);
            });
            const bool repeated = std::find(set_names.begin(), set_names.end(), lowered) != set_names.end();
            napi_value name_value{}, header_value{}, ignored{};
            if (napi_create_string_utf8(env_, name.view().data(), name.view().size(), &name_value) != napi_ok ||
                napi_create_string_utf8(env_, value.view().data(), value.view().size(), &header_value) != napi_ok) {
                error = "could not encode Node response header";
                return false;
            }
            std::array<napi_value, 2> arguments{name_value, header_value};
            if (!call(target, repeated ? "appendHeader" : "setHeader", arguments, &ignored, error))
                return false;
            if (!repeated) set_names.push_back(std::move(lowered));
        }
        return true;
    }

    bool commit_head(const vj::engine::cpp::HttpTransportResponseHead& head, std::string& error) {
        if (headers_sent_) return true;
        napi_value status{}, headers{}, ignored{};
        if (napi_create_uint32(env_, head.status, &status) != napi_ok ||
            !read_headers(head, &headers, error)) {
            if (error.empty()) error = "could not construct Node response status";
            return false;
        }
        const auto target = response();
        std::array<napi_value, 2> arguments{status, headers};
        if (!call(target, "writeHead", arguments, &ignored, error)) return false;
        headers_sent_ = true;
        return true;
    }

    bool stage_head(const vj::engine::cpp::HttpTransportResponseHead& head, std::string& error) {
        napi_value status{};
        const auto target = response();
        if (napi_create_uint32(env_, head.status, &status) != napi_ok ||
            napi_set_named_property(env_, target, "statusCode", status) != napi_ok) {
            error = "could not set Node ServerResponse.statusCode";
            return false;
        }

        return stage_headers(head.headers, error);
    }

    bool write_bytes(const char* method, vj::engine::cpp::HttpTransportText bytes,
        bool report_writable, bool* writable, std::string& error) {
        napi_value buffer{}, result{};
        const auto view = bytes.view();
        void* copied = nullptr;
        if (napi_create_buffer_copy(env_, view.size(), view.data(), &copied, &buffer) != napi_ok) {
            error = "could not create Node response Buffer";
            return false;
        }
        const auto target = response();
        std::array<napi_value, 1> arguments{buffer};
        if (!call(target, method, arguments, &result, error)) return false;
        if (method == std::string_view("write")) headers_sent_ = true;
        if (report_writable) {
            napi_valuetype type{};
            bool value = true;
            if (napi_typeof(env_, result, &type) == napi_ok && type == napi_boolean &&
                napi_get_value_bool(env_, result, &value) != napi_ok) {
                error = "could not read Node ServerResponse.write result";
                return false;
            }
            if (writable) *writable = value;
        }
        return true;
    }

public:
    static void call_input_demand(napi_env env, napi_value callback, void*, void*) {
        if (!env || !callback) return;
        napi_value receiver{}, ignored{};
        if (napi_get_undefined(env, &receiver) == napi_ok)
            (void)napi_call_function(env, receiver, callback, 0, nullptr, &ignored);
    }

    NodeHttpLiveResponseExchange(napi_env env, napi_value response, napi_value next,
        napi_value input_demand, napi_value pump_live_now, bool* environment_closing)
        : env_(env), environment_closing_(environment_closing) {
        napi_value resource_name{};
        napi_valuetype next_type = napi_undefined;
        napi_valuetype demand_type = napi_undefined;
        if (next && napi_typeof(env_, next, &next_type) != napi_ok)
            throw std::runtime_error("could not classify Node middleware next callback");
        napi_valuetype pump_type = napi_undefined;
        if (!input_demand || napi_typeof(env_, input_demand, &demand_type) != napi_ok ||
            demand_type != napi_function || !pump_live_now ||
            napi_typeof(env_, pump_live_now, &pump_type) != napi_ok || pump_type != napi_function)
            throw std::runtime_error("live request callbacks require Node functions");
        if (napi_create_reference(env_, response, 1, &response_) != napi_ok ||
            (next_type == napi_function && napi_create_reference(env_, next, 1, &next_) != napi_ok) ||
            napi_create_reference(env_, pump_live_now, 1, &pump_live_now_) != napi_ok ||
            napi_create_string_utf8(env_, "VJBackendBootNodeHttpExchange", NAPI_AUTO_LENGTH, &resource_name) != napi_ok ||
            napi_async_init(env_, response, resource_name, &async_context_) != napi_ok ||
            napi_create_threadsafe_function(env_, input_demand, response, resource_name, 0, 1,
                nullptr, nullptr, this, call_input_demand, &input_demand_) != napi_ok) {
            if (async_context_) (void)napi_async_destroy(env_, async_context_);
            async_context_ = nullptr;
            if (response_) (void)napi_delete_reference(env_, response_);
            response_ = nullptr;
            if (next_) (void)napi_delete_reference(env_, next_);
            next_ = nullptr;
            if (pump_live_now_) (void)napi_delete_reference(env_, pump_live_now_);
            pump_live_now_ = nullptr;
            if (input_demand_) (void)napi_release_threadsafe_function(input_demand_, napi_tsfn_abort);
            input_demand_ = nullptr;
            throw std::runtime_error("could not retain Node ServerResponse callbacks");
        }
    }

    ~NodeHttpLiveResponseExchange() override {
        if (environment_closing_ && *environment_closing_) return;
        if (response_) (void)napi_delete_reference(env_, response_);
        response_ = nullptr;
        if (next_) (void)napi_delete_reference(env_, next_);
        next_ = nullptr;
        if (pump_live_now_) (void)napi_delete_reference(env_, pump_live_now_);
        pump_live_now_ = nullptr;
        if (input_demand_) (void)napi_release_threadsafe_function(input_demand_, napi_tsfn_abort);
        input_demand_ = nullptr;
        if (async_context_) (void)napi_async_destroy(env_, async_context_);
        async_context_ = nullptr;
    }

    void request_body_demand() {
        if (!input_demand_) return;
        const auto status = napi_call_threadsafe_function(input_demand_, nullptr, napi_tsfn_nonblocking);
        if (status != napi_ok && status != napi_closing)
            throw std::runtime_error("could not queue Node request body demand");
    }

    void complete(vj::engine::cpp::HttpTransportTerminal terminal) {
        if (completed_) return;
        completed_ = true;
        if (terminal == vj::engine::cpp::HttpTransportTerminal::aborted) {
            napi_value target{}, writable_finished{};
            napi_valuetype type{};
            bool finished = false;
            if (napi_get_reference_value(env_, response_, &target) == napi_ok &&
                napi_get_named_property(env_, target, "writableFinished", &writable_finished) == napi_ok &&
                napi_typeof(env_, writable_finished, &type) == napi_ok && type == napi_boolean &&
                napi_get_value_bool(env_, writable_finished, &finished) == napi_ok && finished)
                terminal = vj::engine::cpp::HttpTransportTerminal::completed;
        }
        auto callback = std::move(completion_);
        if (callback) callback(terminal);
    }

    bool write_head(vj::engine::cpp::HttpTransportResponseHead head, std::string& error) override {
        NodeHandleScope scope(env_);
        return commit_head(head, error);
    }

    bool write(vj::engine::cpp::HttpTransportText chunk, std::string& error) override {
        NodeHandleScope scope(env_);
        bool writable = false;
        if (!write_bytes("write", std::move(chunk), true, &writable, error)) return false;
        return writable;
    }

    bool wait_drain(std::function<void(bool)> callback, std::string& error) override {
        NodeHandleScope scope(env_);
        if (!callback) {
            error = "Node ServerResponse drain wait requires a callback";
            return false;
        }
        const auto target = response();
        napi_value need_drain{};
        napi_valuetype type{};
        bool waiting = false;
        if (napi_get_named_property(env_, target, "writableNeedDrain", &need_drain) != napi_ok ||
            napi_typeof(env_, need_drain, &type) != napi_ok || type != napi_boolean ||
            napi_get_value_bool(env_, need_drain, &waiting) != napi_ok) {
            error = "could not read Node ServerResponse.writableNeedDrain";
            return false;
        }
        if (!waiting) {
            callback(true);
            return true;
        }
        if (next_drain_waiter_id_ == 0 ||
            next_drain_waiter_id_ == std::numeric_limits<std::uint64_t>::max()) {
            error = "Node ServerResponse drain waiter identity exhausted";
            return false;
        }
        const auto id = next_drain_waiter_id_++;
        auto waiter = std::make_unique<DrainWaiter>();
        waiter->callback = std::move(callback);
        waiter->drain_binding.owner = shared_from_this();
        waiter->drain_binding.id = id;
        waiter->drain_binding.drained = true;
        waiter->terminal_binding.owner = shared_from_this();
        waiter->terminal_binding.id = id;
        waiter->terminal_binding.drained = false;
        auto* binding = waiter.get();
        drain_waiters_.emplace(id, std::move(waiter));

        napi_value drain_listener{}, terminal_listener{}, ignored{};
        if (napi_create_function(env_, "onVjResponseDrain", NAPI_AUTO_LENGTH,
                drain_event_callback, &binding->drain_binding, &drain_listener) != napi_ok ||
            napi_create_reference(env_, drain_listener, 1, &binding->drain_listener) != napi_ok ||
            napi_create_function(env_, "onVjResponseTerminal", NAPI_AUTO_LENGTH,
                drain_event_callback, &binding->terminal_binding, &terminal_listener) != napi_ok ||
            napi_create_reference(env_, terminal_listener, 1, &binding->terminal_listener) != napi_ok) {
            error = "could not create Node ServerResponse drain listeners";
            remove_drain_waiter(id);
            return false;
        }
        const auto add_listener = [&](const char* event_name, napi_value listener) {
            napi_value event{};
            if (napi_create_string_utf8(env_, event_name, NAPI_AUTO_LENGTH, &event) != napi_ok) {
                error = "could not create Node ServerResponse event name";
                return false;
            }
            std::array<napi_value, 2> arguments{event, listener};
            return call(target, "once", arguments, &ignored, error);
        };
        if (!add_listener("drain", drain_listener) ||
            !add_listener("finish", terminal_listener) ||
            !add_listener("close", terminal_listener)) {
            remove_drain_waiter(id);
            return false;
        }
        return true;
    }

    bool externally_ended() const override {
        NodeHandleScope scope(env_);
        napi_value ended{};
        bool value = false;
        return napi_get_named_property(env_, response(), "writableEnded", &ended) == napi_ok &&
            napi_get_value_bool(env_, ended, &value) == napi_ok && value;
    }

    bool end(vj::engine::cpp::HttpTransportResponseHead head,
        vj::engine::cpp::HttpTransportText chunk, std::string& error) override {
        NodeHandleScope scope(env_);
        if (!headers_sent_) {
            const auto target = response();
            napi_value headers_sent{};
            napi_valuetype type{};
            bool already_sent = false;
            if (napi_get_named_property(env_, target, "headersSent", &headers_sent) != napi_ok ||
                napi_typeof(env_, headers_sent, &type) != napi_ok || type != napi_boolean ||
                napi_get_value_bool(env_, headers_sent, &already_sent) != napi_ok) {
                error = "could not read Node ServerResponse.headersSent";
                return false;
            }
            if (already_sent) headers_sent_ = true;
            else if (!stage_head(head, error)) return false;
        }
        if (!write_bytes("end", std::move(chunk), false, nullptr, error)) return false;
        headers_sent_ = true;
        return true;
    }

    bool end_with_callback(vj::engine::cpp::HttpTransportResponseHead head,
        vj::engine::cpp::HttpTransportText chunk, EndCompletion completion,
        std::string& error) override {
        NodeHandleScope scope(env_);
        if (!completion) {
            error = "Node ServerResponse end callback requires a completion owner";
            return false;
        }
        if (!headers_sent_) {
            const auto target = response();
            napi_value headers_sent{};
            napi_valuetype type{};
            bool already_sent = false;
            if (napi_get_named_property(env_, target, "headersSent", &headers_sent) != napi_ok ||
                napi_typeof(env_, headers_sent, &type) != napi_ok || type != napi_boolean ||
                napi_get_value_bool(env_, headers_sent, &already_sent) != napi_ok) {
                error = "could not read Node ServerResponse.headersSent";
                return false;
            }
            if (already_sent) headers_sent_ = true;
            else if (head.status > 0 && !stage_head(head, error)) return false;
        }
        napi_value buffer{}, callback{}, ignored{};
        const auto view = chunk.view();
        void* copied = nullptr;
        if (napi_create_buffer_copy(env_, view.size(), view.data(), &copied, &buffer) != napi_ok) {
            error = "could not create Node response Buffer";
            return false;
        }
        auto* binding = new (std::nothrow) EndCallbackBinding{shared_from_this(), std::move(completion), false};
        if (!binding || napi_create_function(env_, "vjResponseEndCallback", NAPI_AUTO_LENGTH,
                end_callback, binding, &callback) != napi_ok ||
            napi_add_finalizer(env_, callback, binding, finalize_end_callback, nullptr, nullptr) != napi_ok) {
            delete binding;
            error = "could not create Node ServerResponse end callback";
            return false;
        }
        const auto target = response();
        std::array<napi_value, 2> arguments{buffer, callback};
        if (!call(target, "end", arguments, &ignored, error)) return false;
        headers_sent_ = true;
        return true;
    }

    bool write_information(std::int64_t status,
        std::vector<std::pair<vj::engine::cpp::HttpTransportText, vj::engine::cpp::HttpTransportText>> headers,
        std::string& error, vj::engine::cpp::HttpTransport::InformationCompletion callback) override {
        NodeHandleScope scope(env_);
        const auto target = response();
        const char* method = status == 100 ? "writeContinue" : status == 102 ? "writeProcessing" :
            status == 103 ? "writeEarlyHints" : nullptr;
        if (!method) {
            error = "Node ServerResponse does not support this informational status";
            if (callback) callback(false);
            return false;
        }
        napi_value ignored{};
        if (status == 103) {
            napi_value object{};
            if (napi_create_object(env_, &object) != napi_ok) {
                error = "could not create Node early-hints headers";
                if (callback) callback(false);
                return false;
            }
            for (const auto& [name, value] : headers) {
                napi_value key{}, item{};
                if (napi_create_string_utf8(env_, name.view().data(), name.view().size(), &key) != napi_ok ||
                    napi_create_string_utf8(env_, value.view().data(), value.view().size(), &item) != napi_ok ||
                    napi_set_property(env_, object, key, item) != napi_ok) {
                    error = "could not encode Node early-hints headers";
                    if (callback) callback(false);
                    return false;
                }
            }
            std::array<napi_value, 1> arguments{object};
            if (!call(target, method, arguments, &ignored, error)) {
                if (callback) callback(false);
                return false;
            }
        } else if (!headers.empty()) {
            error = "Node ServerResponse informational headers require status 103";
            if (callback) callback(false);
            return false;
        } else {
            std::span<napi_value> arguments;
            if (!call(target, method, arguments, &ignored, error)) {
                if (callback) callback(false);
                return false;
            }
        }
        if (callback) callback(true);
        return true;
    }

    bool add_trailers(
        std::vector<std::pair<vj::engine::cpp::HttpTransportText, vj::engine::cpp::HttpTransportText>> headers,
        std::string& error) override {
        NodeHandleScope scope(env_);
        napi_value object{};
        if (napi_create_object(env_, &object) != napi_ok) {
            error = "could not create Node response trailer object";
            return false;
        }
        for (const auto& [name, value] : headers) {
            napi_value key{}, item{};
            if (napi_create_string_utf8(env_, name.view().data(), name.view().size(), &key) != napi_ok ||
                napi_create_string_utf8(env_, value.view().data(), value.view().size(), &item) != napi_ok ||
                napi_set_property(env_, object, key, item) != napi_ok) {
                error = "could not encode Node response trailers";
                return false;
            }
        }
        napi_value ignored{};
        const auto target = response();
        std::array<napi_value, 1> arguments{object};
        return call(target, "addTrailers", arguments, &ignored, error);
    }

    bool destroy() override {
        NodeHandleScope scope(env_);
        std::string error;
        napi_value ignored{};
        const auto target = response();
        std::span<napi_value> arguments;
        return call(target, "destroy", arguments, &ignored, error);
    }

    bool next() override {
        NodeHandleScope scope(env_);
        if (!next_) return false;
        napi_value callback{}, receiver{}, ignored{};
        if (napi_get_reference_value(env_, next_, &callback) != napi_ok ||
            napi_get_reference_value(env_, response_, &receiver) != napi_ok) return false;
        napi_callback_scope callback_scope{};
        if (napi_open_callback_scope(env_, receiver, async_context_, &callback_scope) != napi_ok)
            return false;
        const auto status = napi_make_callback(env_, async_context_, receiver, callback, 0, nullptr, &ignored);
        (void)napi_close_callback_scope(env_, callback_scope);
        if (status != napi_ok) return false;
        (void)napi_delete_reference(env_, next_);
        next_ = nullptr;
        return true;
    }

    bool next_with_headers(
        std::int64_t status,
        std::vector<std::pair<vj::engine::cpp::HttpTransportText,
                              vj::engine::cpp::HttpTransportText>> headers,
        std::string& error) override {
        NodeHandleScope scope(env_);
        if (!next_) return false;
        if (headers_sent_) {
            error = "cannot stage Node response headers after they were sent";
            return false;
        }
        napi_value status_value{};
        const auto target = response();
        if (napi_create_int64(env_, status, &status_value) != napi_ok ||
            napi_set_named_property(env_, target, "statusCode", status_value) != napi_ok) {
            error = "could not set Node ServerResponse.statusCode before next";
            return false;
        }
        if (!stage_headers(headers, error)) return false;
        return next();
    }

    bool next_with_error(std::int64_t response_status,
        std::vector<std::pair<vj::engine::cpp::HttpTransportText,
                              vj::engine::cpp::HttpTransportText>> headers,
        std::int64_t error_status, std::string message, std::string& error) override {
        NodeHandleScope scope(env_);
        if (!next_) return false;
        napi_value callback{}, receiver{}, text{}, exception{}, status_value{}, response_status_value{};
        if (napi_get_reference_value(env_, next_, &callback) != napi_ok ||
            napi_get_reference_value(env_, response_, &receiver) != napi_ok ||
            napi_create_string_utf8(env_, message.data(), message.size(), &text) != napi_ok ||
            napi_create_error(env_, nullptr, text, &exception) != napi_ok ||
            napi_create_int64(env_, error_status, &status_value) != napi_ok ||
            napi_create_int64(env_, response_status, &response_status_value) != napi_ok ||
            napi_set_named_property(env_, exception, "status", status_value) != napi_ok ||
            napi_set_named_property(env_, receiver, "statusCode", response_status_value) != napi_ok) {
            error = "could not create Node error for live next(error)";
            return false;
        }
        if (!headers_sent_ && !stage_headers(headers, error)) return false;
        std::array<napi_value, 1> arguments{exception};
        napi_value ignored{};
        napi_callback_scope callback_scope{};
        if (napi_open_callback_scope(env_, receiver, async_context_, &callback_scope) != napi_ok)
            return false;
        const auto call_status = napi_make_callback(env_, async_context_, receiver, callback,
            arguments.size(), arguments.data(), &ignored);
        (void)napi_close_callback_scope(env_, callback_scope);
        if (call_status != napi_ok) {
            error = "Node live next(error) callback failed";
            return false;
        }
        (void)napi_delete_reference(env_, next_);
        next_ = nullptr;
        return true;
    }

    bool send_file(vj::engine::cpp::HttpTransportResponseHead,
        std::string, vj::engine::cpp::HttpTransport::FileCompletion,
        std::string& error, bool, bool*) override {
        error = "Node ServerResponse file streaming is not implemented";
        return false;
    }

    bool on_response_complete(vj::engine::cpp::HttpTransport::ResponseCompletion callback) override {
        if (completion_ || completed_) return false;
        completion_ = std::move(callback);
        return true;
    }
};

bool decode_wtf8(std::string_view text, std::vector<char16_t>& units) {
    try {
        units.clear();
        units.reserve(text.size());
        for (std::size_t index = 0; index < text.size();) {
            const auto first = static_cast<unsigned char>(text[index]);
            std::uint32_t code_point = 0;
            std::size_t length = 0;
            if (first < 0x80) {
                code_point = first;
                length = 1;
            } else if ((first & 0xe0) == 0xc0) {
                code_point = first & 0x1f;
                length = 2;
            } else if ((first & 0xf0) == 0xe0) {
                code_point = first & 0x0f;
                length = 3;
            } else if ((first & 0xf8) == 0xf0) {
                code_point = first & 0x07;
                length = 4;
            } else {
                return false;
            }
            if (length > text.size() - index) return false;
            for (std::size_t offset = 1; offset < length; ++offset) {
                const auto continuation = static_cast<unsigned char>(text[index + offset]);
                if ((continuation & 0xc0) != 0x80) return false;
                code_point = (code_point << 6) | (continuation & 0x3f);
            }
            if ((length == 2 && code_point < 0x80) ||
                (length == 3 && code_point < 0x800) ||
                (length == 4 && (code_point < 0x10000 || code_point > 0x10ffff))) return false;
            if (code_point <= 0xffff) {
                units.push_back(static_cast<char16_t>(code_point));
            } else {
                code_point -= 0x10000;
                units.push_back(static_cast<char16_t>(0xd800 + (code_point >> 10)));
                units.push_back(static_cast<char16_t>(0xdc00 + (code_point & 0x3ff)));
            }
            index += length;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool make_node_string_from_wtf8(napi_env env, std::string_view text, napi_value* output) {
    std::vector<char16_t> units;
    if (!decode_wtf8(text, units)) return false;
    constexpr char16_t empty[] = u"";
    const auto* data = units.empty() ? empty : units.data();
    return napi_create_string_utf16(env, data, units.size(), output) == napi_ok;
}

bool set_named(napi_env env, napi_value object, const char* name, napi_value value) {
    return napi_set_named_property(env, object, name, value) == napi_ok;
}

napi_value make_event(napi_env env, const char* kind) {
    napi_value event{}, value{};
    if (napi_create_object(env, &event) != napi_ok || !make_string(env, kind, &value) ||
        !set_named(env, event, "kind", value)) return nullptr;
    return event;
}

void cleanup_host(void* data) {
    auto* host = static_cast<HostState*>(data);
    if (!host) return;
    host->cleanup_registered = false;
    host->environment_closing = true;
    char ignored[1]{};
    (void)host->close(ignored, sizeof(ignored));
}

void finalize_host(napi_env env, void* data, void*) {
    auto* host = static_cast<HostState*>(data);
    if (!host) return;
    if (host->cleanup_registered) (void)napi_remove_env_cleanup_hook(env, cleanup_host, host);
    char ignored[1]{};
    (void)host->close(ignored, sizeof(ignored));
    delete host;
    (void)env;
}

void finalize_invocation(napi_env, void* data, void*) {
    auto* invocation = static_cast<InvocationState*>(data);
    if (!invocation) return;
    delete invocation;
}

void finalize_product_result(napi_env, void* data, void*) {
    delete static_cast<ProductResultState*>(data);
}

HostState* unwrap_host(napi_env env, napi_value object) {
    HostState* host = nullptr;
    if (napi_unwrap(env, object, reinterpret_cast<void**>(&host)) != napi_ok) return nullptr;
    return host;
}

InvocationState* unwrap_invocation(napi_env env, napi_value object) {
    InvocationState* invocation = nullptr;
    if (napi_unwrap(env, object, reinterpret_cast<void**>(&invocation)) != napi_ok) return nullptr;
    return invocation;
}

ProductResultState* unwrap_product_result(napi_env env, napi_value object) {
    ProductResultState* result = nullptr;
    if (napi_unwrap(env, object, reinterpret_cast<void**>(&result)) != napi_ok) return nullptr;
    return result;
}

napi_value make_product_result_handle(napi_env env, napi_value host_object, HostState* host,
    VjCppProductResultOwner result) {
    if (!result || !host || host->closed) return throw_error(env, "retained VJ result requires an open host and result");
    auto state = std::make_unique<ProductResultState>();
    state->env = env;
    state->host = host;
    state->result = std::move(result);
    napi_value object{};
    if (napi_create_reference(env, host_object, 1, &state->host_reference) != napi_ok ||
        napi_create_object(env, &object) != napi_ok ||
        napi_wrap(env, object, state.get(), finalize_product_result, nullptr, nullptr) != napi_ok) {
        return throw_error(env, "could not create retained VJ result handle");
    }
    (void)state.release();
    return object;
}

bool make_node_scalar_value(napi_env env,
    const vj::engine::cpp::ComponentProductResult::Scalar& scalar, napi_value* value) {
    switch (scalar.kind) {
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Boolean:
            return napi_get_boolean(env, scalar.bits != 0, value) == napi_ok;
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Integer:
            return napi_create_int64(env, std::bit_cast<std::int64_t>(scalar.bits), value) == napi_ok;
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Float:
            return napi_create_double(env, std::bit_cast<double>(scalar.bits), value) == napi_ok;
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Void:
            return napi_get_undefined(env, value) == napi_ok;
    }
    return false;
}

napi_value make_backendboot_type_error(napi_env env,
    const std::string& name,const std::string& message) {
    napi_value node_name{},node_message{},node_error{};
    if((name!="TypeError" && !make_node_string_from_wtf8(env,name,&node_name)) ||
        !make_node_string_from_wtf8(env,message,&node_message) ||
        napi_create_type_error(env,nullptr,node_message,&node_error)!=napi_ok ||
        (name!="TypeError" &&
            napi_set_named_property(env,node_error,"name",node_name)!=napi_ok))
        return throw_error(env,"could not materialize backendBoot TypeError as a Node TypeError");
    return node_error;
}

napi_value make_external_callback_value(napi_env env,napi_value host_object,HostState* host,
    VjCppProductResultOwner result){
    if(!result)return throw_error(env,"external callback failure has no retained thrown value");
    std::array<char,1024> error{};
    const auto* value=vj_cpp_product_result_value(result.get(),error.data(),error.size());
    if(!value)return throw_error(env,error.data());
    const auto* type=value->type();
    if(!type)return throw_error(env,"external callback thrown value has no checked type");
    if(type->kind==IR_TYPE_VOID){
        napi_value undefined{};
        return napi_get_undefined(env,&undefined)==napi_ok?undefined:nullptr;
    }
    if(type->kind==IR_TYPE_NULL){
        napi_value null_value{};
        return napi_get_null(env,&null_value)==napi_ok?null_value:nullptr;
    }
    if(type->kind==IR_TYPE_STRING){
        std::string detail;
        const auto text=value->string(detail);
        if(!text)return throw_error(env,detail.c_str());
        napi_value string{};
        return make_node_string_from_wtf8(env,*text,&string)?string:nullptr;
    }
    if(value->layouts()->layouts()[value->type_word()-1].resource_kind==
        static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
        auto resource=vj_cpp_product_result_node_value_resource(result.get(),error.data(),error.size());
        auto node_value=std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
        if(!node_value)return throw_error(env,error[0]?error.data():"external callback NodeValue is invalid");
        try{return node_value->value();}
        catch(const std::exception& exception){return throw_error(env,exception.what());}
    }
    if(type->kind==IR_TYPE_I1 || type->kind==IR_TYPE_I64 || type->kind==IR_TYPE_F64){
        std::string detail;
        const auto scalar=value->scalar(detail);
        napi_value node_value{};
        if(!scalar || !make_node_scalar_value(env,*scalar,&node_value))
            return throw_error(env,detail.empty()?"external callback scalar is invalid":detail.c_str());
        return node_value;
    }
    if(type->kind==IR_TYPE_STRUCT && type->name=="TypeError" &&
        (type->defining_module=="vj_packages/backendBoot/src/types.vj" ||
            type->defining_module.ends_with("/vj_packages/backendBoot/src/types.vj"))){
        std::string name,message;
        std::array<char,1024> failure_error{};
        if(!vj_cpp_product_result_failure_string_field(result.get(),"name",4,&name,
                failure_error.data(),failure_error.size()) ||
            !vj_cpp_product_result_failure_string_field(result.get(),"message",7,&message,
                failure_error.data(),failure_error.size()))
            return throw_error(env,failure_error[0]?failure_error.data():
                "backendBoot TypeError has invalid name or message fields");
        return make_backendboot_type_error(env,name,message);
    }
    return make_product_result_handle(env,host_object,host,std::move(result));
}

napi_value host_close(napi_env env, napi_callback_info info) {
    napi_value self{};
    std::size_t count = 0;
    if (napi_get_cb_info(env, info, &count, nullptr, &self, nullptr) != napi_ok) {
        return throw_error(env, "could not read Node host receiver");
    }
    auto* host = unwrap_host(env, self);
    if (!host) return throw_error(env, "invalid Node host receiver");
    std::array<char, 1024> error{};
    if (!host->close(error.data(), error.size())) return throw_error(env, error.data());
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_set_live_pump_notifier(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count=args.size();
    napi_value self{};
    if(napi_get_cb_info(env,info,&count,args.data(),&self,nullptr)!=napi_ok || count!=args.size())
        return throw_error(env,"live pump registration requires a notifier and synchronous pump");
    auto* host=unwrap_host(env,self);
    napi_valuetype notifier_type{}, pump_type{};
    if(!host || host->closed || !host->session)
        return throw_error(env,"VJ Node host is closed");
    if(host->live_pump_notifier_reference || host->live_pump_now_reference ||
        napi_typeof(env,args[0],&notifier_type)!=napi_ok || notifier_type!=napi_function ||
        napi_typeof(env,args[1],&pump_type)!=napi_ok || pump_type!=napi_function)
        return throw_error(env,"live pump callbacks must be registered once as functions");
    napi_ref notifier_reference{}, pump_reference{};
    if(napi_create_reference(env,args[0],1,&notifier_reference)!=napi_ok ||
        napi_create_reference(env,args[1],1,&pump_reference)!=napi_ok) {
        if(notifier_reference) (void)napi_delete_reference(env,notifier_reference);
        if(pump_reference) (void)napi_delete_reference(env,pump_reference);
        return throw_error(env,"could not retain the live pump callbacks");
    }
    host->live_pump_notifier_reference=notifier_reference;
    host->live_pump_now_reference=pump_reference;
    std::array<char,1024> error{};
    if(!vj_cpp_product_session_set_external_live_wakeup(host->session.get(),
        node_live_pump_wakeup,host,error.data(),error.size())){
        host->live_pump_notifier_reference=nullptr;
        host->live_pump_now_reference=nullptr;
        (void)napi_delete_reference(env,notifier_reference);
        (void)napi_delete_reference(env,pump_reference);
        return throw_error(env,error.data());
    }
    napi_value undefined{};
    return napi_get_undefined(env,&undefined)==napi_ok?undefined:nullptr;
}

napi_value host_prepare_live_handler(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 1)
        return throw_error(env, "VJ HTTP preparation requires one retained LiveHandler result");
    auto* host = unwrap_host(env, self);
    auto* handler = unwrap_product_result(env, args[0]);
    if (!host || host->closed || !host->session)
        return throw_error(env, "VJ Node host is closed");
    if (!handler || handler->host != host || !handler->result)
        return throw_error(env, "VJ HTTP preparation requires a retained handler from this host");
    if (host->http_prepared) {
        napi_value prepared_handler{};
        bool same = false;
        if (!host->http_handler_reference ||
            napi_get_reference_value(env, host->http_handler_reference, &prepared_handler) != napi_ok ||
            napi_strict_equals(env, prepared_handler, args[0], &same) != napi_ok)
            return throw_error(env, "VJ HTTP host lost its prepared live handler");
        if (same) {
            napi_value result{};
            return napi_get_boolean(env, true, &result) == napi_ok ? result : nullptr;
        }
        std::array<char, 1024> error{};
        if (!vj_cpp_product_session_prepare_embedded_http(host->session.get(), handler->result.get(),
            error.data(), error.size())) return throw_error(env, error.data());
        napi_value result{};
        return napi_get_boolean(env, true, &result) == napi_ok ? result : nullptr;
    }

    napi_ref handler_reference{};
    if (napi_create_reference(env, args[0], 1, &handler_reference) != napi_ok)
        return throw_error(env, "could not retain the VJ HTTP handler result");
    std::array<char, 1024> error{};
    if (!vj_cpp_product_session_prepare_embedded_http(host->session.get(), handler->result.get(),
        error.data(), error.size())) {
        (void)napi_delete_reference(env, handler_reference);
        return throw_error(env, error.data());
    }
    host->http_handler_reference = handler_reference;
    host->http_prepared = true;
    napi_value result{};
    return napi_get_boolean(env, true, &result) == napi_ok ? result : nullptr;
}

bool read_named_wtf8(napi_env env, napi_value object, const char* name,
    std::string& output, std::string& error) {
    napi_value value{};
    napi_valuetype type{};
    if (napi_get_named_property(env, object, name, &value) != napi_ok ||
        napi_typeof(env, value, &type) != napi_ok || type != napi_string ||
        !read_node_string_wtf8(env, value, output)) {
        error = std::string("Node IncomingMessage.") + name + " must be a String";
        return false;
    }
    return true;
}

bool read_raw_header_pairs(napi_env env, napi_value array,
    std::vector<std::pair<std::string, std::string>>& output, std::string& error) {
    bool is_array = false;
    std::uint32_t length = 0;
    if (napi_is_array(env, array, &is_array) != napi_ok || !is_array ||
        napi_get_array_length(env, array, &length) != napi_ok || (length % 2) != 0) {
        error = "Node IncomingMessage.rawHeaders must be an even-length Array";
        return false;
    }
    output.clear();
    output.reserve(length / 2);
    for (std::uint32_t index = 0; index < length; index += 2) {
        napi_value name{}, value{};
        std::string name_text, value_text;
        if (napi_get_element(env, array, index, &name) != napi_ok ||
            napi_get_element(env, array, index + 1, &value) != napi_ok ||
            !read_node_string_wtf8(env, name, name_text) ||
            !read_node_string_wtf8(env, value, value_text)) {
            error = "Node IncomingMessage.rawHeaders contains a non-String field";
            return false;
        }
        output.emplace_back(std::move(name_text), std::move(value_text));
    }
    return true;
}

bool read_node_request_input(napi_env env, napi_value request,
    vj::engine::cpp::HttpRequestValueInput& input, std::string& error) {
    if (!read_named_wtf8(env, request, "method", input.method, error) ||
        !read_named_wtf8(env, request, "url", input.url, error) ||
        !read_named_wtf8(env, request, "httpVersion", input.http_version, error)) return false;
    const auto target = vj::engine::cpp::parse_http_request_target(input.url,
        vj::engine::cpp::HttpRequestTargetMode::nodeOriginForm, input.method);
    if (!target) {
        error = "Node IncomingMessage.url is not a supported HTTP request target";
        return false;
    }
    input.path.assign(target->path);
    input.query.assign(target->query);

    napi_value raw_headers{};
    if (napi_get_named_property(env, request, "rawHeaders", &raw_headers) != napi_ok ||
        !read_raw_header_pairs(env, raw_headers, input.raw_headers, error)) return false;

    napi_value headers{};
    if (napi_get_named_property(env, request, "headers", &headers) != napi_ok) {
        error = "could not read Node IncomingMessage.headers";
        return false;
    }
    napi_value names{};
    if (napi_get_property_names(env, headers, &names) != napi_ok) {
        error = "could not enumerate Node IncomingMessage.headers";
        return false;
    }
    std::uint32_t count = 0;
    if (napi_get_array_length(env, names, &count) != napi_ok) {
        error = "could not read Node IncomingMessage.headers keys";
        return false;
    }
    for (std::uint32_t index = 0; index < count; ++index) {
        napi_value key{}, value{};
        std::string name;
        if (napi_get_element(env, names, index, &key) != napi_ok ||
            !read_node_string_wtf8(env, key, name) ||
            napi_get_property(env, headers, key, &value) != napi_ok) {
            error = "could not read a Node IncomingMessage header";
            return false;
        }
        napi_valuetype type{};
        if (napi_typeof(env, value, &type) != napi_ok) {
            error = "could not classify a Node IncomingMessage header value";
            return false;
        }
        if (type == napi_string) {
            std::string text;
            if (!read_node_string_wtf8(env, value, text)) {
                error = "could not decode a Node IncomingMessage header value";
                return false;
            }
            input.headers.emplace_back(name, std::move(text));
        } else {
            bool is_array = false;
            if (napi_is_array(env, value, &is_array) != napi_ok || !is_array) continue;
            std::uint32_t values = 0;
            if (napi_get_array_length(env, value, &values) != napi_ok) {
                error = "could not read Node IncomingMessage duplicate header values";
                return false;
            }
            for (std::uint32_t value_index = 0; value_index < values; ++value_index) {
                napi_value item{};
                std::string text;
                if (napi_get_element(env, value, value_index, &item) != napi_ok ||
                    !read_node_string_wtf8(env, item, text)) {
                    error = "Node IncomingMessage header arrays must contain Strings";
                    return false;
                }
                input.headers.emplace_back(name, std::move(text));
            }
        }
    }

    napi_value major{}, minor{};
    if (napi_get_named_property(env, request, "httpVersionMajor", &major) != napi_ok ||
        napi_get_named_property(env, request, "httpVersionMinor", &minor) != napi_ok ||
        napi_get_value_int32(env, major, &input.http_version_major) != napi_ok ||
        napi_get_value_int32(env, minor, &input.http_version_minor) != napi_ok) {
        error = "Node IncomingMessage HTTP version fields must be Integers";
        return false;
    }

    napi_value socket{}, address{}, encrypted{};
    if (napi_get_named_property(env, request, "socket", &socket) != napi_ok ||
        napi_get_named_property(env, socket, "remoteAddress", &address) != napi_ok ||
        napi_get_named_property(env, socket, "encrypted", &encrypted) != napi_ok) {
        error = "Node IncomingMessage.socket is missing address or encryption state";
        return false;
    }
    napi_valuetype address_type{};
    if (napi_typeof(env, address, &address_type) != napi_ok) {
        error = "could not classify Node Socket.remoteAddress";
        return false;
    }
    if (address_type == napi_string) {
        if (!read_node_string_wtf8(env, address, input.remote_address)) {
            error = "could not read Node Socket.remoteAddress";
            return false;
        }
    } else if (address_type == napi_undefined) {
        input.remote_address.clear();
    } else {
        error = "Node Socket.remoteAddress must be a string or undefined";
        return false;
    }
    napi_valuetype encrypted_type{};
    if (napi_typeof(env, encrypted, &encrypted_type) != napi_ok) {
        error = "could not classify Node Socket.encrypted";
        return false;
    }
    if (encrypted_type == napi_boolean) {
        if (napi_get_value_bool(env, encrypted, &input.secure) != napi_ok) {
            error = "could not read Node Socket.encrypted";
            return false;
        }
    }
    input.node_request = std::make_shared<NodeValueResource>(env, request);
    input.raw_trailers.clear();
    input.body_text.clear();
    input.body_bytes.clear();
    return true;
}

bool read_request_id(napi_env env, napi_value value, std::uint64_t& id) {
    bool lossless = false;
    return napi_get_value_bigint_uint64(env, value, &id, &lossless) == napi_ok && lossless && id != 0;
}

napi_value host_admit_live_request(napi_env env, napi_callback_info info) {
    std::array<napi_value, 5> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok ||
        (count != 2 && count != 3 && count != 4 && count != args.size()))
        return throw_error(env, "live request admission requires IncomingMessage and ServerResponse");
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session || !host->http_prepared)
        return throw_error(env, "VJ Node host has no prepared live HTTP handler");
    try {
        vj::engine::cpp::HttpRequestValueInput input;
        std::string detail;
        if (!read_node_request_input(env, args[0], input, detail)) return throw_error(env, detail.c_str());
        napi_value pump_live_now{};
        if (!host->live_pump_now_reference ||
            napi_get_reference_value(env,host->live_pump_now_reference,&pump_live_now)!=napi_ok ||
            !pump_live_now)
            return throw_error(env,"VJ Node host has no synchronous live pump");
        const auto next = count >= 4 ? args[3] : nullptr;
        if (count != args.size()) return throw_error(env, "live request admission requires a body-demand callback");
        auto response = std::make_shared<NodeHttpLiveResponseExchange>(env, args[1], next, args[4],
            pump_live_now, &host->environment_closing);
        std::weak_ptr<NodeHttpLiveResponseExchange> weak_response = response;
        auto body = std::make_shared<vj::engine::cpp::HttpTransportRequestBodyStream>(
            std::function<void()>{}, [weak_response] {
                if (const auto exchange = weak_response.lock()) exchange->request_body_demand();
            });
        std::array<char, 1024> error{};
        std::optional<std::uint64_t> request;
        if (count >= 3) {
            auto* selected = unwrap_product_result(env, args[2]);
            if (!selected || selected->host != host || !selected->result)
                return throw_error(env, "selected live handler must be a retained result from this host");
            request = vj_cpp_product_session_admit_external_live_request_with_handler(
                host->session.get(),std::move(input),body,response,selected->result.get(),
                error.data(),error.size());
        } else {
            request = vj_cpp_product_session_admit_external_live_request(host->session.get(),
                std::move(input),body,response,error.data(),error.size());
        }
        if (!request) return throw_error(env, error.data());
        host->live_request_bodies.emplace(*request, std::move(body));
        host->live_responses.emplace(*request, std::move(response));
        napi_value result{};
        return napi_create_bigint_uint64(env, *request, &result) == napi_ok ? result : nullptr;
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

napi_value host_receive_live_request_body(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live request body input requires request id and Buffer");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    if (!host || host->closed || !read_request_id(env, args[0], id))
        return throw_error(env, "live request body input has no open host or valid request id");
    const auto found = host->live_request_bodies.find(id);
    if (found == host->live_request_bodies.end()) return throw_error(env, "live request body stream is no longer active");
    void* data = nullptr;
    std::size_t length = 0;
    if (napi_get_buffer_info(env, args[1], &data, &length) != napi_ok)
        return throw_error(env, "live request body chunks must be Node Buffers");
    found->second->receive(std::string_view(static_cast<const char*>(data), length), false);
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_has_buffered_live_request_body(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live request body status requires a request id");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    if (!host || host->closed || !read_request_id(env, args[0], id))
        return throw_error(env, "live request body status has no open host or valid request id");
    const auto found = host->live_request_bodies.find(id);
    napi_value result{};
    const bool buffered = found != host->live_request_bodies.end() && found->second->has_buffered_data();
    return napi_get_boolean(env, buffered, &result) == napi_ok ? result : nullptr;
}

napi_value host_needs_live_request_body(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live request body demand requires a request id");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    if (!host || host->closed || !read_request_id(env, args[0], id))
        return throw_error(env, "live request body demand has no open host or valid request id");
    const auto found = host->live_request_bodies.find(id);
    napi_value result{};
    const bool needed = found != host->live_request_bodies.end() && found->second->needs_input();
    return napi_get_boolean(env, needed, &result) == napi_ok ? result : nullptr;
}

napi_value host_end_live_request_body(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live request end requires request id and raw trailers");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    if (!host || host->closed || !read_request_id(env, args[0], id))
        return throw_error(env, "live request end has no open host or valid request id");
    const auto found = host->live_request_bodies.find(id);
    if (found == host->live_request_bodies.end()) return throw_error(env, "live request body stream is no longer active");
    std::vector<std::pair<std::string, std::string>> trailers;
    std::string detail;
    if (!read_raw_header_pairs(env, args[1], trailers, detail) || !found->second->set_trailers(trailers))
        return throw_error(env, detail.empty() ? "could not retain Node request trailers" : detail.c_str());
    found->second->receive({}, true);
    host->live_request_bodies.erase(found);
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_abort_live_request_body(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok ||
        (count != 1 && count != args.size()))
        return throw_error(env, "live request abort requires request id and optional Node error");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    if (!host || host->closed || !read_request_id(env, args[0], id))
        return throw_error(env, "live request abort has no open host or valid request id");
    const auto found = host->live_request_bodies.find(id);
    if (found != host->live_request_bodies.end()) {
        try {
            std::shared_ptr<vj::engine::cpp::NativeResource> rejection_value;
            if (count == args.size())
                rejection_value = std::make_shared<NodeValueResource>(env, args[1]);
            found->second->abort(std::move(rejection_value));
        } catch (const std::exception& exception) {
            return throw_error(env, exception.what());
        }
        host->live_request_bodies.erase(found);
    }
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_handoff_live_request(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live request handoff requires a request id");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    if (!host || host->closed || !read_request_id(env, args[0], id))
        return throw_error(env, "live request handoff has no open host or valid request id");
    if (const auto body = host->live_request_bodies.find(id); body != host->live_request_bodies.end()) {
        body->second->abort();
        host->live_request_bodies.erase(body);
    }
    host->live_responses.erase(id);
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_complete_live_response(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live response completion requires a request id and terminal state");
    auto* host = unwrap_host(env, self);
    std::uint64_t id = 0;
    bool aborted = false;
    if (!host || host->closed || !read_request_id(env, args[0], id) ||
        napi_get_value_bool(env, args[1], &aborted) != napi_ok)
        return throw_error(env, "live response completion has no open host or valid arguments");
    const auto found = host->live_responses.find(id);
    if (found == host->live_responses.end()) {
        napi_value result{};
        return napi_get_boolean(env, false, &result) == napi_ok ? result : nullptr;
    }
    auto response = std::move(found->second);
    host->live_responses.erase(found);
    response->complete(aborted ? vj::engine::cpp::HttpTransportTerminal::aborted
                                : vj::engine::cpp::HttpTransportTerminal::completed);
    napi_value result{};
    return napi_get_boolean(env, true, &result) == napi_ok ? result : nullptr;
}

VjCppProductExternalEffectDecision park_node_effect(
    const VjCppProductExternalEffectInfo* effect,
    VjCppProductArgument* const* arguments,
    void* context,
    char* error,
    std::size_t error_size);
napi_value pending_effect_event(napi_env env, HostState* host, std::uint64_t ticket);

napi_value host_pump_live_requests(napi_env env, napi_callback_info info) {
    napi_value self{};
    std::size_t count = 0;
    if (napi_get_cb_info(env, info, &count, nullptr, &self, nullptr) != napi_ok || count != 0)
        return throw_error(env, "live request pump takes no arguments");
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session || !host->http_prepared)
        return throw_error(env, "VJ Node host has no prepared live HTTP handler");
    std::array<char, 1024> error{};
    ParkedEffect parked{};
    VjCppProductResultOwner callback_failure;
    const auto turn = vj_cpp_product_session_pump_live_requests_with_external_effect(
        host->session.get(), 256, park_node_effect, &parked, &callback_failure,
        error.data(), error.size());
    if (turn < 0) return throw_error(env, error.data());
    napi_value result{}, turn_value{}, effects{};
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_int32(env, turn, &turn_value) != napi_ok ||
        napi_create_array_with_length(env, parked.tickets.size(), &effects) != napi_ok ||
        !set_named(env, result, "turn", turn_value) ||
        !set_named(env, result, "effects", effects)) return nullptr;
    if(callback_failure){
        napi_value callback_value=make_external_callback_value(env,self,host,std::move(callback_failure));
        if(!callback_value || !set_named(env,result,"externalCallbackValue",callback_value))return nullptr;
    }
    for (std::uint32_t index = 0; index < parked.tickets.size(); ++index) {
        napi_value event = pending_effect_event(env, host, parked.tickets[index]);
        if (!event || napi_set_element(env, effects, index, event) != napi_ok) return nullptr;
    }
    return result;
}

VjCppProductExternalEffectDecision park_node_effect(
    const VjCppProductExternalEffectInfo* effect,
    VjCppProductArgument* const*,
    void* context,
    char* error,
    std::size_t error_size) {
    auto* parked = static_cast<ParkedEffect*>(context);
    if (!effect || !parked) {
        if (error && error_size) {
            constexpr std::string_view message = "Node host effect is missing its checked descriptor or ticket owner";
            const auto length = std::min(message.size(), error_size - 1);
            std::memcpy(error, message.data(), length);
            error[length] = '\0';
        }
        return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_REJECT;
    }
    if (effect->host_module_index != vj_node_types_host_module) {
        return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_DEFAULT;
    }
    const bool property_lookup = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueGetProperty) &&
        effect->argument_count == 2;
    const bool method_call = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallMethod) &&
        effect->argument_count == 3;
    const bool function_call = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunction) &&
        effect->argument_count == 2;
    const bool string_conversion = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueToString) &&
        effect->argument_count == 1;
    const bool json_value = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueFromJson) &&
        effect->argument_count == 1;
    const bool property_write = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueSetProperty) &&
        effect->argument_count == 3;
    const bool create_dictionary = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCreateDictionary) &&
        effect->argument_count == 0;
    const bool is_object = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueIsObject) &&
        effect->argument_count == 1;
    const bool copy_properties = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCopyProperties) &&
        effect->argument_count == 2;
    const bool load_view_engine = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueLoadViewEngine) &&
        effect->argument_count == 1;
    const bool callback_function_call = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunctionWithCallback) &&
        effect->argument_count == 2;
    const bool json_stringify = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueJSONStringify) &&
        effect->argument_count == 1;
    const bool type_of = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueTypeOf) &&
        effect->argument_count == 1;
    const bool log_error = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueLogError) &&
        effect->argument_count == 1;
    const bool truncate_number = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueTruncateNumber) &&
        effect->argument_count == 1;
    if (!property_lookup && !method_call && !function_call && !string_conversion && !json_value && !property_write && !create_dictionary && !is_object && !copy_properties && !load_view_engine && !callback_function_call && !json_stringify && !type_of && !log_error && !truncate_number) {
        if (error && error_size) {
            std::snprintf(error, error_size,
                "Node host does not implement VJ host operation (module=%u, ordinal=%u, arguments=%u)",
                effect ? effect->host_module_index : UINT32_MAX,
                effect ? effect->host_function_ordinal : UINT32_MAX,
                effect ? effect->argument_count : 0U);
        }
        return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_REJECT;
    }
    parked->tickets.push_back(effect->ticket);
    return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_PARK;
}

bool value_from_argument(napi_env env, const VjCppProductArgument* argument,
    char* error, std::size_t error_size, napi_value* result) {
    std::array<char, 512> string_error{};
    std::string text;
    if (vj_cpp_product_argument_string(argument,&text,string_error.data(),string_error.size())) {
        if (!result || napi_create_string_utf8(env,text.data(),text.size(),result) != napi_ok) {
            if (error && error_size) std::snprintf(error, error_size, "could not convert VJ String host argument");
            return false;
        }
        return true;
    }
    auto resource = vj_cpp_product_argument_node_value_resource(argument, error, error_size);
    auto node_value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
    if (!node_value) {
        if (error && error_size && !error[0]) std::snprintf(error, error_size, "host argument is not a NodeValue");
        return false;
    }
    try {
        *result = node_value->value();
        return true;
    } catch (const std::exception& exception) {
        if (error && error_size) std::snprintf(error, error_size, "%s", exception.what());
        return false;
    }
}

napi_value ignore_promise_rejection(napi_env env,napi_callback_info){
    napi_value undefined{};
    return napi_get_undefined(env,&undefined)==napi_ok?undefined:nullptr;
}

bool retain_promise_rejection_handler(napi_env env,HostState& host){
    napi_value global{},promise{},prototype{},then_method{},rejection_handler{};
    if(napi_get_global(env,&global)!=napi_ok ||
       napi_get_named_property(env,global,"Promise",&promise)!=napi_ok ||
       napi_get_named_property(env,promise,"prototype",&prototype)!=napi_ok ||
       napi_get_named_property(env,prototype,"then",&then_method)!=napi_ok ||
       napi_create_function(env,"ignorePromiseRejection",NAPI_AUTO_LENGTH,
           ignore_promise_rejection,nullptr,&rejection_handler)!=napi_ok ||
       napi_create_reference(env,then_method,1,&host.promise_then_reference)!=napi_ok ||
       napi_create_reference(env,rejection_handler,1,
           &host.promise_rejection_handler_reference)!=napi_ok){
        if(host.promise_then_reference){
            (void)napi_delete_reference(env,host.promise_then_reference);
            host.promise_then_reference=nullptr;
        }
        if(host.promise_rejection_handler_reference){
            (void)napi_delete_reference(env,host.promise_rejection_handler_reference);
            host.promise_rejection_handler_reference=nullptr;
        }
        return false;
    }
    return true;
}

VjCppProductSynchronousExternalEffectDecision synchronous_node_effect(
    const VjCppProductExternalEffectInfo* effect,VjCppProductArgument* const* arguments,
    std::shared_ptr<vj::engine::cpp::NativeResource>* node_value,std::string* string_value,
    void* context,char* error,std::size_t error_size){
    auto* host=static_cast<HostState*>(context);
    if(!host || host->closed || !effect || (!arguments && effect->argument_count != 0) || !node_value || !string_value){
        if(error && error_size)std::snprintf(error,error_size,"synchronous Node effect requires an open host and complete arguments");
        return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_DEFAULT;
    }
    const auto ordinal=effect->host_function_ordinal;
    const bool get_property=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueGetProperty)&&effect->argument_count==2;
    const bool call_method=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallMethod)&&effect->argument_count==3;
    const bool call_function=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunction)&&effect->argument_count==2;
    const bool to_string=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueToString)&&effect->argument_count==1;
    const bool json_stringify=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueJSONStringify)&&effect->argument_count==1;
    const bool type_of=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueTypeOf)&&effect->argument_count==1;
    const bool log_error=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueLogError)&&effect->argument_count==1;
    const bool truncate_number=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueTruncateNumber)&&effect->argument_count==1;
    const bool from_json=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueFromJson)&&effect->argument_count==1;
    const bool set_property=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueSetProperty)&&effect->argument_count==3;
    const bool create_dictionary=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCreateDictionary)&&effect->argument_count==0;
    const bool is_object=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueIsObject)&&effect->argument_count==1;
    const bool copy_properties=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCopyProperties)&&effect->argument_count==2;
    if(effect->host_module_index!=vj_node_types_host_module ||
        (!get_property&&!call_method&&!call_function&&!to_string&&!json_stringify&&!type_of&&!log_error&&!truncate_number&&!from_json&&!set_property&&!create_dictionary&&!is_object&&!copy_properties))return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_DEFAULT;
    const auto thrown_value=[&](napi_value value){
        *node_value=std::make_shared<NodeValueResource>(host->env,value);
        return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_THROW_NODE_VALUE;
    };
    const auto make_error=[&](const char* message,napi_value cause){
        napi_value text{},exception{};
        if(!make_string(host->env,message,&text) || napi_create_error(host->env,nullptr,text,&exception)!=napi_ok){
            if(error && error_size)std::snprintf(error,error_size,"%s",message);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_DEFAULT;
        }
        if(cause && napi_set_named_property(host->env,exception,"cause",cause)!=napi_ok){
            bool pending=false;
            if(napi_is_exception_pending(host->env,&pending)==napi_ok && pending){
                napi_value thrown{};
                if(napi_get_and_clear_last_exception(host->env,&thrown)==napi_ok && thrown)
                    return thrown_value(thrown);
            }
            if(error && error_size)std::snprintf(error,error_size,"could not preserve the original Promise as the synchronous factory error cause");
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_DEFAULT;
        }
        return thrown_value(exception);
    };
    const auto capture_exception=[&](const char* fallback){
        bool pending=false;
        if(napi_is_exception_pending(host->env,&pending)==napi_ok && pending){
            napi_value exception{};
            if(napi_get_and_clear_last_exception(host->env,&exception)==napi_ok && exception)
                return thrown_value(exception);
        }
        return make_error(fallback,nullptr);
    };
    const auto reject_thenable=[&](napi_value value)
        ->std::optional<VjCppProductSynchronousExternalEffectDecision>{
        napi_valuetype value_type{};
        if(napi_typeof(host->env,value,&value_type)!=napi_ok)
            return capture_exception("could not inspect JavaScript call result");
        if(value_type!=napi_object && value_type!=napi_function)return {};
        bool is_promise=false;
        if(napi_is_promise(host->env,value,&is_promise)!=napi_ok)
            return capture_exception("could not inspect JavaScript Promise result");
        if(is_promise){
            napi_value then_method{},rejection_handler{},undefined{},handled{};
            if(!host->promise_then_reference || !host->promise_rejection_handler_reference ||
               napi_get_reference_value(host->env,host->promise_then_reference,&then_method)!=napi_ok ||
               napi_get_reference_value(host->env,host->promise_rejection_handler_reference,&rejection_handler)!=napi_ok ||
               napi_get_undefined(host->env,&undefined)!=napi_ok){
                return capture_exception("could not prepare native Promise rejection handling");
            }
            napi_value then_arguments[2]{undefined,rejection_handler};
            if(napi_call_function(host->env,value,then_method,2,then_arguments,&handled)!=napi_ok)
                return capture_exception("could not attach native Promise rejection handling");
            (void)handled;
        }
        napi_value then_method{};
        if(napi_get_named_property(host->env,value,"then",&then_method)!=napi_ok)
            return capture_exception("JavaScript then getter threw");
        napi_valuetype then_type{};
        if(napi_typeof(host->env,then_method,&then_type)!=napi_ok)
            return capture_exception("could not inspect JavaScript then property");
        if(then_type==napi_function || is_promise)
            return make_error("Promise or thenable Node calls require createApplicationAsync()",
                is_promise?value:nullptr);
        return {};
    };
    try{
        std::vector<napi_value> values(effect->argument_count);
        for(std::uint32_t index=0;index<effect->argument_count;++index){
            if(!value_from_argument(host->env,arguments[index],error,error_size,&values[index]))
                return make_error(error && error[0]?error:"Node host argument is not a NodeValue",nullptr);
        }
        if(type_of){
            napi_valuetype value_type{};
            if(napi_typeof(host->env,values[0],&value_type)!=napi_ok)
                return capture_exception("could not inspect JavaScript value type");
            switch(value_type){
                case napi_undefined: *string_value="undefined"; break;
                case napi_null: *string_value="object"; break;
                case napi_boolean: *string_value="boolean"; break;
                case napi_number: *string_value="number"; break;
                case napi_string: *string_value="string"; break;
                case napi_symbol: *string_value="symbol"; break;
                case napi_function: *string_value="function"; break;
                case napi_bigint: *string_value="bigint"; break;
                case napi_object: *string_value="object"; break;
                default: *string_value="undefined"; break;
            }
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_STRING;
        }
        napi_value global{},reflect{},member{},result{};
        if(truncate_number){
            napi_valuetype value_type{};
            double number=0.0;
            if(napi_typeof(host->env,values[0],&value_type)!=napi_ok)
                return capture_exception("could not inspect JavaScript number type");
            if(value_type!=napi_number){
                napi_value message{},exception{};
                if(!make_string(host->env,"truncateNumber requires a JavaScript number",&message) ||
                    napi_create_type_error(host->env,nullptr,message,&exception)!=napi_ok)
                    return capture_exception("could not create truncateNumber TypeError");
                return thrown_value(exception);
            }
            if(napi_get_value_double(host->env,values[0],&number)!=napi_ok ||
                napi_create_double(host->env,std::trunc(number),&result)!=napi_ok)
                return capture_exception("could not truncate JavaScript Number");
            *node_value=std::make_shared<NodeValueResource>(host->env,result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(log_error){
            napi_value set_immediate{},console_value{},error_method{},bind_method{},bound_error_method{};
            if(napi_get_global(host->env,&global)!=napi_ok ||
                napi_get_named_property(host->env,global,"setImmediate",&set_immediate)!=napi_ok ||
                napi_get_named_property(host->env,global,"console",&console_value)!=napi_ok ||
                napi_get_named_property(host->env,console_value,"error",&error_method)!=napi_ok ||
                napi_get_named_property(host->env,error_method,"bind",&bind_method)!=napi_ok)
                return capture_exception("could not prepare deferred console.error");
            napi_value bind_arguments[1]{console_value};
            if(napi_call_function(host->env,error_method,bind_method,1,bind_arguments,&bound_error_method)!=napi_ok)
                return capture_exception("could not bind console.error");
            napi_value immediate_arguments[2]{bound_error_method,values[0]},immediate_result{};
            if(napi_call_function(host->env,global,set_immediate,2,immediate_arguments,&immediate_result)!=napi_ok ||
                napi_get_undefined(host->env,&result)!=napi_ok)
                return capture_exception("could not schedule console.error");
            *node_value=std::make_shared<NodeValueResource>(host->env,result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(napi_get_global(host->env,&global)!=napi_ok ||
            napi_get_named_property(host->env,global,"Reflect",&reflect)!=napi_ok)
            return capture_exception("could not access JavaScript Reflect");
        if(from_json){
            napi_value json{},parse{};
            if(napi_get_named_property(host->env,global,"JSON",&json)!=napi_ok ||
                napi_get_named_property(host->env,json,"parse",&parse)!=napi_ok)
                return capture_exception("could not access JSON.parse");
            if(napi_call_function(host->env,json,parse,1,values.data(),&result)!=napi_ok)
                return capture_exception("JSON parsing failed");
            *node_value=std::make_shared<NodeValueResource>(host->env,result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(json_stringify){
            napi_value json{},stringify{},serialized{};
            if(napi_get_named_property(host->env,global,"JSON",&json)!=napi_ok ||
                napi_get_named_property(host->env,json,"stringify",&stringify)!=napi_ok ||
                napi_call_function(host->env,json,stringify,1,values.data(),&serialized)!=napi_ok)
                return capture_exception("JavaScript JSON.stringify failed");
            napi_valuetype serialized_type{};
            if(napi_typeof(host->env,serialized,&serialized_type)!=napi_ok)
                return capture_exception("could not inspect JavaScript JSON.stringify result");
            if(serialized_type!=napi_string){
                napi_value message{},exception{};
                if(!make_string(host->env,"JavaScript JSON.stringify did not produce a string",&message) ||
                    napi_create_type_error(host->env,nullptr,message,&exception)!=napi_ok)
                    return capture_exception("could not create JSON.stringify TypeError");
                return thrown_value(exception);
            }
            if(!read_node_string_wtf8(host->env,serialized,*string_value))
                return make_error("could not read JavaScript JSON.stringify result",nullptr);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_STRING;
        }
        if(create_dictionary){
            napi_value object_constructor{},create{},null_value{},create_arguments[1]{},create_result{};
            if(napi_get_named_property(host->env,global,"Object",&object_constructor)!=napi_ok ||
                napi_get_named_property(host->env,object_constructor,"create",&create)!=napi_ok ||
                napi_get_null(host->env,&null_value)!=napi_ok)
                return capture_exception("could not access Object.create");
            create_arguments[0]=null_value;
            if(napi_call_function(host->env,object_constructor,create,1,create_arguments,&create_result)!=napi_ok)
                return capture_exception("Object.create(null) failed");
            *node_value=std::make_shared<NodeValueResource>(host->env,create_result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(is_object){
            napi_valuetype value_type{};
            if(napi_typeof(host->env,values[0],&value_type)!=napi_ok)
                return capture_exception("could not inspect JavaScript object type");
            bool object_value=value_type==napi_object;
            if(object_value){
                napi_value null_value{};
                bool is_null=false;
                if(napi_get_null(host->env,&null_value)!=napi_ok ||
                    napi_strict_equals(host->env,values[0],null_value,&is_null)!=napi_ok)
                    return capture_exception("could not inspect JavaScript null value");
                object_value=!is_null;
            }
            napi_value object_result{};
            if(napi_get_boolean(host->env,object_value,&object_result)!=napi_ok)
                return capture_exception("could not create JavaScript object-type result");
            *node_value=std::make_shared<NodeValueResource>(host->env,object_result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(copy_properties){
            napi_value object_constructor{},assign{},assigned{};
            if(napi_get_named_property(host->env,global,"Object",&object_constructor)!=napi_ok ||
                napi_get_named_property(host->env,object_constructor,"assign",&assign)!=napi_ok ||
                napi_call_function(host->env,object_constructor,assign,2,values.data(),&assigned)!=napi_ok)
                return capture_exception("Object.assign failed");
            *node_value=std::make_shared<NodeValueResource>(host->env,assigned);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(set_property){
            napi_value setter{},set_arguments[3]{values[0],values[1],values[2]},accepted{};
            if(napi_get_named_property(host->env,reflect,"set",&setter)!=napi_ok ||
                napi_call_function(host->env,reflect,setter,3,set_arguments,&accepted)!=napi_ok)
                return capture_exception("JavaScript property assignment threw");
            bool did_set=false;
            if(napi_get_value_bool(host->env,accepted,&did_set)!=napi_ok)
                return capture_exception("Reflect.set did not return a Boolean");
            if(!did_set){
                napi_value message{},exception{};
                if(!make_string(host->env,"JavaScript property assignment was rejected",&message) ||
                    napi_create_type_error(host->env,nullptr,message,&exception)!=napi_ok)
                    return capture_exception("could not create rejected-property TypeError");
                return thrown_value(exception);
            }
            if(napi_get_undefined(host->env,&result)!=napi_ok)
                return capture_exception("could not create undefined assignment result");
            *node_value=std::make_shared<NodeValueResource>(host->env,result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(get_property || call_method || call_function){
            const bool method=get_property?false:call_method;
            if(method || get_property){
                if(napi_get_named_property(host->env,reflect,"get",&member)!=napi_ok)
                    return capture_exception("could not access Reflect.get");
                napi_value lookup_args[2]{values[0],values[1]};
                napi_value property{};
                if(napi_call_function(host->env,reflect,member,2,lookup_args,&property)!=napi_ok)
                    return capture_exception("JavaScript property access threw");
                if(get_property)result=property;
                else{
                    napi_value apply{};
                    if(napi_get_named_property(host->env,reflect,"apply",&apply)!=napi_ok)
                        return capture_exception("could not access Reflect.apply");
                    napi_value apply_args[3]{property,values[0],values[2]};
                    if(napi_call_function(host->env,reflect,apply,3,apply_args,&result)!=napi_ok)
                        return capture_exception("JavaScript method call threw");
                }
            }else{
                if(napi_get_named_property(host->env,reflect,"apply",&member)!=napi_ok)
                    return capture_exception("could not access Reflect.apply");
                napi_value undefined{};
                if(napi_get_undefined(host->env,&undefined)!=napi_ok)return capture_exception("could not create undefined receiver");
                napi_value apply_args[3]{values[0],undefined,values[1]};
                if(napi_call_function(host->env,reflect,member,3,apply_args,&result)!=napi_ok)
                    return capture_exception("JavaScript function call threw");
                if(const auto thenable=reject_thenable(result))return *thenable;
            }
            if(call_method){
                if(const auto thenable=reject_thenable(result))return *thenable;
            }
            *node_value=std::make_shared<NodeValueResource>(host->env,result);
            return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE;
        }
        if(napi_get_named_property(host->env,global,"String",&member)!=napi_ok ||
            napi_call_function(host->env,global,member,1,values.data(),&result)!=napi_ok)
            return capture_exception("JavaScript String conversion threw");
        if(!read_node_string_wtf8(host->env,result,*string_value))
            return make_error("could not read JavaScript String conversion result",nullptr);
        return VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_STRING;
    }catch(const std::exception& exception){
        if(error && error_size)std::snprintf(error,error_size,"%s",exception.what());
        return make_error(exception.what(),nullptr);
    }catch(...){
        return make_error("synchronous JavaScript host operation failed",nullptr);
    }
}

bool set_ticket(napi_env env, napi_value event, std::uint64_t ticket) {
    napi_value value{};
    return napi_create_bigint_uint64(env, ticket, &value) == napi_ok && set_named(env, event, "ticket", value);
}

napi_value pending_effect_event(napi_env env, HostState* host, std::uint64_t ticket) {
    std::array<char, 1024> error{};
    VjCppProductExternalEffectInfo info{};
    if (!vj_cpp_product_session_external_effect_info(host->session.get(), ticket,
            &info, error.data(), error.size())) return throw_error(env, error.data());
    const char* operation_name = nullptr;
    if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueGetProperty) &&
        info.argument_count == 2) {
        operation_name = "getProperty";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallMethod) &&
        info.argument_count == 3) {
        operation_name = "callMethod";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunction) &&
        info.argument_count == 2) {
        operation_name = "callFunction";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueToString) &&
        info.argument_count == 1) {
        operation_name = "toString";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueFromJson) &&
        info.argument_count == 1) {
        operation_name = "fromJson";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueSetProperty) &&
        info.argument_count == 3) {
        operation_name = "setProperty";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCreateDictionary) &&
        info.argument_count == 0) {
        operation_name = "createDictionary";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueIsObject) &&
        info.argument_count == 1) {
        operation_name = "isObject";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCopyProperties) &&
        info.argument_count == 2) {
        operation_name = "copyProperties";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueLoadViewEngine) &&
        info.argument_count == 1) {
        operation_name = "loadViewEngine";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunctionWithCallback) &&
        info.argument_count == 2) {
        operation_name = "callFunctionWithCallback";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueJSONStringify) &&
        info.argument_count == 1) {
        operation_name = "stringify";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueTypeOf) &&
        info.argument_count == 1) {
        operation_name = "typeOf";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueLogError) &&
        info.argument_count == 1) {
        operation_name = "logError";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueTruncateNumber) &&
        info.argument_count == 1) {
        operation_name = "truncateNumber";
    }
    napi_value event = make_event(env, "effect");
    napi_value module{}, ordinal{}, operation{}, args{};
    napi_value request_id{};
    if (!event || !set_ticket(env, event, ticket) ||
        (info.live_request_id && (napi_create_bigint_uint64(env,info.live_request_id,&request_id)!=napi_ok ||
            !set_named(env,event,"requestId",request_id))) ||
        napi_create_uint32(env, info.host_module_index, &module) != napi_ok ||
        napi_create_uint32(env, info.host_function_ordinal, &ordinal) != napi_ok ||
        !operation_name || !make_string(env, operation_name, &operation) ||
        napi_create_array_with_length(env, info.argument_count, &args) != napi_ok ||
        !set_named(env, event, "module", module) || !set_named(env, event, "ordinal", ordinal) ||
        !set_named(env, event, "operation", operation) ||
        !set_named(env, event, "arguments", args)) return nullptr;
    for (std::uint32_t index = 0; index < info.argument_count; ++index) {
        const auto* argument = vj_cpp_product_session_external_effect_argument(
            host->session.get(), ticket, index, error.data(), error.size());
        napi_value value{};
        if (!argument || !value_from_argument(env, argument, error.data(), error.size(), &value) ||
            napi_set_element(env, args, index, value) != napi_ok) return throw_error(env, error.data());
    }
    return event;
}

napi_value pending_effect_event(InvocationState* invocation, std::uint64_t ticket) {
    return pending_effect_event(invocation->env, invocation->host, ticket);
}

napi_value task_result_event(InvocationState* invocation, int state) {
    napi_env env = invocation->env;
    if (state == VJ_CPP_PRODUCT_TASK_PENDING) return make_event(env, "pending");
    std::array<char, 2048> error{};
    napi_value event{};
    if (state == VJ_CPP_PRODUCT_TASK_FULFILLED) {
        auto settled = vj_cpp_product_result_settled_task_result(invocation->task.get(), error.data(), error.size());
        if (!settled) return throw_error(env, error.data());
        const auto* settled_value = vj_cpp_product_result_value(settled.get(), error.data(), error.size());
        if (!settled_value) return throw_error(env, error.data());
        const auto* settled_type = settled_value->type();
        if (!settled_type) return throw_error(env, "VJ Task result has no checked type");
        if (settled_type->kind == IR_TYPE_STRING) {
            std::string result_error;
            const auto text = settled_value->string(result_error);
            if (!text) return throw_error(env, result_error.c_str());
            event = make_event(env, "fulfilled");
            napi_value value{};
            if (!event || !make_node_string_from_wtf8(env, *text, &value) ||
                !set_named(env, event, "value", value)) return nullptr;
            return event;
        }
        if (settled_value->layouts()->layouts()[settled_value->type_word()-1].resource_kind ==
            static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)) {
            auto resource = vj_cpp_product_result_node_value_resource(settled.get(), error.data(), error.size());
            auto value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
            if (!value) return throw_error(env, error[0] ? error.data() : "VJ handler result is not a NodeValue");
            try {
                event = make_event(env, "fulfilled");
                if (!event || !set_named(env, event, "value", value->value())) return nullptr;
                return event;
            } catch (const std::exception& exception) {
                return throw_error(env, exception.what());
            }
        }
        if (settled_type->kind == IR_TYPE_VOID || settled_type->kind == IR_TYPE_I1 ||
            settled_type->kind == IR_TYPE_I64 || settled_type->kind == IR_TYPE_F64) {
            std::string result_error;
            const auto scalar = settled_value->scalar(result_error);
            if (!scalar) return throw_error(env, result_error.c_str());
            napi_value value{};
            event = make_event(env, "fulfilled");
            if (!event || !make_node_scalar_value(env, *scalar, &value) ||
                !set_named(env, event, "value", value)) return nullptr;
            return event;
        }
        napi_value host_object{};
        if (napi_get_reference_value(env, invocation->host_reference, &host_object) != napi_ok || !host_object)
            return throw_error(env, "could not retrieve the host for a retained VJ result");
        auto value = make_product_result_handle(env, host_object, invocation->host, std::move(settled));
        event = make_event(env, "fulfilled");
        return event && set_named(env, event, "value", value) ? event : nullptr;
    }
    auto resource = vj_cpp_product_result_task_rejection_node_value_resource(
        invocation->task.get(), error.data(), error.size());
    if (resource) {
        auto value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
        if (!value) return throw_error(env, "rejected VJ Task contains a foreign NodeValue resource");
        try {
            event = make_event(env, "rejected");
            if (!event || !set_named(env, event, "value", value->value())) return nullptr;
            return event;
        } catch (const std::exception& exception) {
            return throw_error(env, exception.what());
        }
    }
    int failure_kind = 0;
    std::size_t required = 0;
    char diagnostic[1024]{};
    if (!vj_cpp_product_result_task_rejection(invocation->task.get(), &failure_kind,
            diagnostic, sizeof(diagnostic), &required, error.data(), error.size())) {
        return throw_error(env, error.data());
    }
    napi_value message{}, js_error{};
    if (!make_string(env, diagnostic, &message) || napi_create_error(env, nullptr, message, &js_error) != napi_ok) {
        return throw_error(env, "could not create JavaScript rejection error");
    }
    event = make_event(env, "rejected");
    if (!event || !set_named(env, event, "value", js_error)) return nullptr;
    (void)failure_kind;
    (void)required;
    return event;
}

napi_value immediate_result_event(InvocationState* invocation) {
    bool failed=false;
    std::array<char,1024> error{};
    if(!vj_cpp_product_result_failed(invocation->task.get(),&failed,error.data(),error.size()))
        return throw_error(invocation->env,error.data());
    napi_value value{};
    if(failed){
        auto resource=vj_cpp_product_result_failure_node_value_resource(
            invocation->task.get(),error.data(),error.size());
        auto node_value=std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
        if(!node_value)return throw_error(invocation->env,error.data());
        try{value=node_value->value();}
        catch(const std::exception& exception){return throw_error(invocation->env,exception.what());}
    }else{
        const auto* result=vj_cpp_product_result_value(invocation->task.get(),error.data(),error.size());
        if(!result)return throw_error(invocation->env,error.data());
        const auto* type=result->type();
        if(!type)return throw_error(invocation->env,"synchronous VJ result has no checked type");
        if(type->kind==IR_TYPE_VOID){
            if(napi_get_undefined(invocation->env,&value)!=napi_ok)
                return throw_error(invocation->env,"could not create synchronous undefined result");
        }else if(type->kind==IR_TYPE_STRING){
            std::string result_error;
            const auto text=result->string(result_error);
            if(!text)return throw_error(invocation->env,result_error.c_str());
            if(!make_node_string_from_wtf8(invocation->env,*text,&value))
                return throw_error(invocation->env,"could not create synchronous String result");
        }else if(result->layouts()->layouts()[result->type_word()-1].resource_kind==
            static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
            auto resource=vj_cpp_product_result_node_value_resource(
                invocation->task.get(),error.data(),error.size());
            auto node_value=std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
            if(!node_value)return throw_error(invocation->env,error.data());
            try{value=node_value->value();}
            catch(const std::exception& exception){return throw_error(invocation->env,exception.what());}
        }else{
            if(type->kind!=IR_TYPE_I1 && type->kind!=IR_TYPE_I64 && type->kind!=IR_TYPE_F64){
                napi_value host_object{};
                if(napi_get_reference_value(invocation->env,invocation->host_reference,&host_object)!=napi_ok || !host_object)
                    return throw_error(invocation->env,"could not retrieve the host for a retained VJ result");
                value=make_product_result_handle(invocation->env,host_object,invocation->host,
                    std::move(invocation->task));
                if(!value)return nullptr;
                napi_value event=make_event(invocation->env,"fulfilled");
                return event && set_named(invocation->env,event,"value",value)?event:nullptr;
            }
            std::string result_error;
            const auto scalar=result->scalar(result_error);
            if(!scalar){
                result_error += " (checked result kind=" + std::to_string(static_cast<unsigned>(type->kind)) + ")";
                return throw_error(invocation->env,result_error.c_str());
            }
            if(!make_node_scalar_value(invocation->env,*scalar,&value))
                return throw_error(invocation->env,"could not create synchronous scalar result");
        }
    }
    napi_value event=make_event(invocation->env,failed?"thrown":"fulfilled");
    if(!event || !set_named(invocation->env,event,"value",value))return nullptr;
    return event;
}

napi_value invocation_step(napi_env env, napi_callback_info info) {
    napi_value self{};
    std::size_t count = 0;
    if (napi_get_cb_info(env, info, &count, nullptr, &self, nullptr) != napi_ok) {
        return throw_error(env, "could not read invocation receiver");
    }
    auto* invocation = unwrap_invocation(env, self);
    if (!invocation || !invocation->host || invocation->host->closed || !invocation->host->session) {
        return throw_error(env, "VJ invocation has no open Node host");
    }
    if(invocation->immediate)return immediate_result_event(invocation);
    if (invocation->pending_ticket) return throw_error(env, "resume the pending Node host effect before pumping again");
    int state = VJ_CPP_PRODUCT_TASK_PENDING;
    std::array<char, 1024> error{};
    if (!vj_cpp_product_result_task_state(invocation->task.get(), &state, error.data(), error.size())) {
        return throw_error(env, error.data());
    }
    if (state != VJ_CPP_PRODUCT_TASK_PENDING) return task_result_event(invocation, state);
    ParkedEffect parked{};
    const int turn = vj_cpp_product_session_pump_async_with_external_effect(
        invocation->host->session.get(), 1, park_node_effect, &parked, error.data(), error.size());
    if (turn < 0) return throw_error(env, error.data());
    if (!parked.tickets.empty()) {
        invocation->pending_ticket = parked.tickets.front();
        return pending_effect_event(invocation, invocation->pending_ticket);
    }
    if (!vj_cpp_product_result_task_state(invocation->task.get(), &state, error.data(), error.size())) {
        return throw_error(env, error.data());
    }
    return task_result_event(invocation, state);
}

napi_value invocation_complete_effect(napi_env env, napi_callback_info info, bool reject) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size()) {
        return throw_error(env, "Node host effect completion requires ticket and value");
    }
    auto* invocation = unwrap_invocation(env, self);
    if (!invocation || !invocation->host || invocation->host->closed || !invocation->host->session) {
        return throw_error(env, "VJ invocation has no open Node host");
    }
    bool lossless = false;
    std::uint64_t ticket = 0;
    if (napi_get_value_bigint_uint64(env, args[0], &ticket, &lossless) != napi_ok || !lossless ||
        !ticket || ticket != invocation->pending_ticket) return throw_error(env, "Node host effect ticket does not match");
    try {
        auto resource = std::make_shared<NodeValueResource>(env, args[1]);
        std::array<char, 1024> error{};
        auto argument = vj_cpp_product_node_value_argument_create(
            invocation->host->session.get(), std::move(resource), error.data(), error.size());
        if (!argument) return throw_error(env, error.data());
        bool succeeded = false;
        if (reject) {
            succeeded = vj_cpp_product_session_reject_external_effect_node_value(
                invocation->host->session.get(), ticket,
                vj_cpp_product_argument_value(argument.get()), error.data(), error.size());
        } else {
            succeeded = vj_cpp_product_session_resume_external_effect(
                invocation->host->session.get(), ticket,
                vj_cpp_product_argument_value(argument.get()), error.data(), error.size());
        }
        if (!succeeded) return throw_error(env, error.data());
        invocation->pending_ticket = 0;
        napi_value undefined{};
        (void)napi_get_undefined(env, &undefined);
        return undefined;
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

napi_value invocation_resume_string(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "Node String effect completion requires ticket and value");
    auto* invocation = unwrap_invocation(env, self);
    if (!invocation || !invocation->host || invocation->host->closed || !invocation->host->session)
        return throw_error(env, "VJ invocation has no open Node host");
    bool lossless = false;
    std::uint64_t ticket = 0;
    if (napi_get_value_bigint_uint64(env, args[0], &ticket, &lossless) != napi_ok || !lossless ||
        !ticket || ticket != invocation->pending_ticket)
        return throw_error(env, "Node host effect ticket does not match");
    std::string value;
    if (!read_node_string_wtf8(env, args[1], value))
        return throw_error(env, "could not read Node host String effect result");
    std::array<char, 1024> error{};
    if (!vj_cpp_product_session_resume_external_effect_string(invocation->host->session.get(), ticket,
            value.data(), value.size(), error.data(), error.size())) return throw_error(env, error.data());
    invocation->pending_ticket = 0;
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value invocation_resume(napi_env env, napi_callback_info info) {
    return invocation_complete_effect(env, info, false);
}

napi_value invocation_reject(napi_env env, napi_callback_info info) {
    return invocation_complete_effect(env, info, true);
}

napi_value host_complete_live_effect(napi_env env, napi_callback_info info, int mode) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "live Node host effect completion requires ticket and value");
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session)
        return throw_error(env, "VJ Node host is closed while completing a live effect");
    bool lossless = false;
    std::uint64_t ticket = 0;
    if (napi_get_value_bigint_uint64(env, args[0], &ticket, &lossless) != napi_ok || !lossless || !ticket)
        return throw_error(env, "live Node host effect ticket is invalid");
    std::array<char, 1024> error{};
    bool succeeded = false;
    if (mode == 2) {
        std::string value;
        if (!read_node_string_wtf8(env, args[1], value))
            return throw_error(env, "could not read live Node String effect result");
        succeeded = vj_cpp_product_session_resume_external_effect_string(
            host->session.get(), ticket, value.data(), value.size(), error.data(), error.size());
    } else {
        try {
            auto resource = std::make_shared<NodeValueResource>(env, args[1]);
            auto argument = vj_cpp_product_node_value_argument_create(
                host->session.get(), std::move(resource), error.data(), error.size());
            if (!argument) return throw_error(env, error.data());
            if (mode == 1) {
                succeeded = vj_cpp_product_session_reject_external_effect_node_value(
                    host->session.get(), ticket,
                    vj_cpp_product_argument_value(argument.get()), error.data(), error.size());
            } else {
                succeeded = vj_cpp_product_session_resume_external_effect(
                    host->session.get(), ticket,
                    vj_cpp_product_argument_value(argument.get()), error.data(), error.size());
            }
        } catch (const std::exception& exception) {
            return throw_error(env, exception.what());
        }
    }
    if (!succeeded) return throw_error(env, error.data());
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_resume_live_effect(napi_env env, napi_callback_info info) {
    return host_complete_live_effect(env, info, 0);
}

napi_value host_reject_live_effect(napi_env env, napi_callback_info info) {
    return host_complete_live_effect(env, info, 1);
}

napi_value host_resume_live_string(napi_env env, napi_callback_info info) {
    return host_complete_live_effect(env, info, 2);
}

napi_value make_invocation_handle(napi_env env, napi_value self, HostState* host,
    std::uint32_t function, std::span<const napi_value> node_values,
    ProductResultState* retained_result = nullptr, bool sync_only = false) {
    try {
        auto invocation = std::make_unique<InvocationState>();
        invocation->env = env;
        invocation->host = host;
        invocation->arguments.reserve(node_values.size() + (retained_result ? 1 : 0));
        std::vector<vj::engine::cpp::ValueConstruction*> values;
        values.reserve(node_values.size() + (retained_result ? 1 : 0));
        std::array<char, 1024> error{};
        if (retained_result) {
            if (retained_result->host != host || !retained_result->result) {
                return throw_error(env, "VJ result handle belongs to a different or closed host");
            }
            auto argument = vj_cpp_product_result_argument_create(
                host->session.get(), retained_result->result.get(), error.data(), error.size());
            if (!argument) return throw_error(env, error.data());
            values.push_back(vj_cpp_product_argument_value(argument.get()));
            invocation->arguments.push_back(std::move(argument));
        }
        for (napi_value node_value : node_values) {
            auto resource = std::make_shared<NodeValueResource>(env, node_value);
            auto argument = vj_cpp_product_node_value_argument_create(
                host->session.get(), std::move(resource), error.data(), error.size());
            if (!argument) return throw_error(env, error.data());
            values.push_back(vj_cpp_product_argument_value(argument.get()));
            invocation->arguments.push_back(std::move(argument));
        }
        const int asynchronous = vj_cpp_product_session_function_is_async(
            host->session.get(), function, error.data(), error.size());
        if (asynchronous < 0) return throw_error(env, error.data());
        if (sync_only && asynchronous) return throw_error(env, "Expected a synchronous VJ function");
        if (asynchronous) {
            invocation->task = vj_cpp_product_session_begin_async_values(
                host->session.get(), function, values, error.data(), error.size());
        } else {
            invocation->task = vj_cpp_product_session_submit_with_synchronous_external_effect(
                host->session.get(), function, values, synchronous_node_effect, host, error.data(), error.size());
            invocation->immediate = true;
        }
        if (!invocation->task) return throw_error(env, error.data());
        if (napi_create_reference(env, self, 1, &invocation->host_reference) != napi_ok) {
            return throw_error(env, "could not retain Node host during VJ invocation");
        }
        napi_value object{}, step{}, resume{}, resume_string{}, reject{}, synchronous{};
        if (napi_get_boolean(env, invocation->immediate, &synchronous) != napi_ok ||
            napi_create_object(env, &object) != napi_ok ||
            napi_create_function(env, "step", NAPI_AUTO_LENGTH, invocation_step, nullptr, &step) != napi_ok ||
            napi_create_function(env, "resume", NAPI_AUTO_LENGTH, invocation_resume, nullptr, &resume) != napi_ok ||
            napi_create_function(env, "resumeString", NAPI_AUTO_LENGTH, invocation_resume_string, nullptr, &resume_string) != napi_ok ||
            napi_create_function(env, "reject", NAPI_AUTO_LENGTH, invocation_reject, nullptr, &reject) != napi_ok ||
            !set_named(env, object, "step", step) || !set_named(env, object, "resume", resume) ||
            !set_named(env, object, "resumeString", resume_string) || !set_named(env, object, "reject", reject) ||
            !set_named(env, object, "synchronous", synchronous)) {
            return throw_error(env, "could not create VJ invocation handle");
        }
        if (napi_wrap(env, object, invocation.get(), finalize_invocation, nullptr, nullptr) != napi_ok) {
            return throw_error(env, "could not attach VJ invocation handle");
        }
        (void)invocation.release();
        return object;
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

std::optional<std::uint32_t> find_function(HostState* host, const std::string& name) {
    const auto names = host->program
        ? host->program->source()->function_names()
        : host->source_program->function_names();
    for (std::uint32_t index = 0; index < names.size(); ++index) {
        if (std::string_view(names[index].data(), names[index].size()) == name) return index;
    }
    return {};
}

template<bool sync_only>
napi_value host_invoke(napi_env env, napi_callback_info info) {
    std::vector<napi_value> args(129);
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count < 1 || count > 129) {
        return throw_error(env, "VJ host invoke requires a function name and up to 128 values");
    }
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    std::string name;
    if (!read_string(env, args[0], name) || name.empty()) return throw_error(env, "VJ function name must be a non-empty string");
    const auto function = find_function(host, name);
    if (!function) return throw_error(env, "VJ function was not found in the checked artifact");
    return make_invocation_handle(env, self, host, *function,
        std::span<const napi_value>(args.data() + 1, count - 1), nullptr, sync_only);
}

napi_value host_invoke_result(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 1) {
        return throw_error(env, "VJ host result invocation requires one exported function name");
    }
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    std::string name;
    if (!read_string(env, args[0], name) || name.empty()) return throw_error(env, "VJ function name must be a non-empty string");
    const auto function = find_function(host, name);
    if (!function) return throw_error(env, "VJ function was not found in the checked artifact");
    std::array<char, 1024> error{};
    const int asynchronous = vj_cpp_product_session_function_is_async(
        host->session.get(), *function, error.data(), error.size());
    if (asynchronous != 0) return throw_error(env, asynchronous < 0 ? error.data() : "VJ result factory must be synchronous");
    auto result = vj_cpp_product_session_submit_with_synchronous_external_effect(
        host->session.get(),*function,{},synchronous_node_effect,host,error.data(),error.size());
    if (!result) return throw_error(env, error.data());
    bool failed = false;
    if (!vj_cpp_product_result_failed(result.get(), &failed, error.data(), error.size()) || failed) {
        if(failed){
            std::string failure_type;
            std::string failure_module;
            std::string failure_name;
            std::string failure_message;
            std::array<char, 1024> failure_error{};
            if(vj_cpp_product_result_failure_type_name(result.get(),&failure_type,
                    failure_error.data(),failure_error.size()) && failure_type=="TypeError" &&
                vj_cpp_product_result_failure_type_defining_module(result.get(),&failure_module,
                    failure_error.data(),failure_error.size()) &&
                (failure_module=="vj_packages/backendBoot/src/types.vj" ||
                    failure_module.ends_with("/vj_packages/backendBoot/src/types.vj")) &&
                vj_cpp_product_result_failure_string_field(result.get(),"name",4,&failure_name,
                    failure_error.data(),failure_error.size()) &&
                vj_cpp_product_result_failure_string_field(result.get(),"message",7,&failure_message,
                    failure_error.data(),failure_error.size())){
                napi_value node_error=make_backendboot_type_error(env,failure_name,failure_message);
                if(!node_error)return nullptr;
                if(napi_throw(env,node_error)==napi_ok)return nullptr;
                return throw_error(env,"could not throw backendBoot TypeError from Node factory");
            }
            auto resource=vj_cpp_product_result_failure_node_value_resource(
                result.get(),error.data(),error.size());
            auto node_value=std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
            if(node_value){
                try{
                    const auto thrown=node_value->value();
                    if(napi_throw(env,thrown)==napi_ok)return nullptr;
                }catch(const std::exception& exception){
                    return throw_error(env,exception.what());
                }
            }
        }
        return throw_error(env, error[0] ? error.data() : "VJ result factory failed");
    }
    return make_product_result_handle(env,self,host,std::move(result));
}

napi_value host_result_field(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 2) {
        return throw_error(env, "VJ result field access requires a retained result and field name");
    }
    auto* host = unwrap_host(env, self);
    auto* result = unwrap_product_result(env, args[0]);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    if (!result || result->host != host || !result->result) {
        return throw_error(env, "VJ result field access requires a retained result from this host");
    }
    std::string field_name;
    if (!read_string(env, args[1], field_name) || field_name.empty()) {
        return throw_error(env, "VJ result field name must be a non-empty String");
    }
    std::array<char, 1024> error{};
    auto field = vj_cpp_product_result_record_field(result->result.get(), field_name.data(),
        field_name.size(), error.data(), error.size());
    if (!field) return throw_error(env, error.data());
    return make_product_result_handle(env, self, host, std::move(field));
}

napi_value host_result_array_index(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 2) {
        return throw_error(env, "VJ result Array access requires a retained result and index");
    }
    auto* host = unwrap_host(env, self);
    auto* result = unwrap_product_result(env, args[0]);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    if (!result || result->host != host || !result->result) {
        return throw_error(env, "VJ result Array access requires a retained result from this host");
    }
    napi_valuetype index_type{};
    std::uint32_t index = 0;
    if (napi_typeof(env, args[1], &index_type) != napi_ok || index_type != napi_number ||
        napi_get_value_uint32(env, args[1], &index) != napi_ok) {
        return throw_error(env, "VJ result Array index must be an unsigned Integer");
    }
    std::array<char, 1024> error{};
    auto item = vj_cpp_product_result_array_item(result->result.get(), index,
        error.data(), error.size());
    if (!item) return throw_error(env, error.data());
    return make_product_result_handle(env, self, host, std::move(item));
}

napi_value host_result_node_value(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 1) {
        return throw_error(env, "VJ Node value access requires one retained result");
    }
    auto* host = unwrap_host(env, self);
    auto* result = unwrap_product_result(env, args[0]);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    if (!result || result->host != host || !result->result) {
        return throw_error(env, "VJ Node value access requires a retained result from this host");
    }
    std::array<char, 1024> error{};
    auto resource = vj_cpp_product_result_node_value_resource(result->result.get(), error.data(), error.size());
    auto node_value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
    if (!node_value) return throw_error(env, error[0] ? error.data() : "VJ result is not a Node value");
    try {
        return node_value->value();
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

napi_value host_invoke_with_result(napi_env env, napi_callback_info info) {
    std::vector<napi_value> args(130);
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count < 2 || count > 130) {
        return throw_error(env, "VJ result invocation requires a function name, retained result, and up to 128 values");
    }
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    std::string name;
    if (!read_string(env, args[0], name) || name.empty()) return throw_error(env, "VJ function name must be a non-empty string");
    const auto function = find_function(host, name);
    if (!function) return throw_error(env, "VJ function was not found in the checked artifact");
    auto* retained = unwrap_product_result(env, args[1]);
    if (!retained) return throw_error(env, "VJ result invocation requires a retained VJ result handle");
    return make_invocation_handle(env, self, host, *function,
        std::span<const napi_value>(args.data() + 2, count - 2), retained);
}

napi_value create_host_handle(napi_env env, std::unique_ptr<HostState> host) {
    std::array<char, 1024> error{};
    napi_value object{}, invoke{}, invoke_sync{}, invoke_result{}, result_field{}, result_array_index{}, result_node_value{}, invoke_with_result{}, prepare_live_handler{};
    napi_value set_live_pump_notifier{};
    napi_value admit_live_request{}, receive_live_body{}, has_buffered_live_body{}, needs_live_body{};
    napi_value end_live_body{}, abort_live_body{}, handoff_live_request{}, complete_live_response{};
    napi_value pump_live{}, resume_live_effect{}, reject_live_effect{}, resume_live_string{}, close{};
    if (napi_create_object(env, &object) != napi_ok ||
        napi_create_function(env, "invoke", NAPI_AUTO_LENGTH, host_invoke<false>, nullptr, &invoke) != napi_ok ||
        napi_create_function(env, "invokeSync", NAPI_AUTO_LENGTH, host_invoke<true>, nullptr, &invoke_sync) != napi_ok ||
        napi_create_function(env, "invokeResult", NAPI_AUTO_LENGTH, host_invoke_result, nullptr, &invoke_result) != napi_ok ||
        napi_create_function(env, "resultField", NAPI_AUTO_LENGTH, host_result_field, nullptr, &result_field) != napi_ok ||
        napi_create_function(env, "resultArrayIndex", NAPI_AUTO_LENGTH, host_result_array_index, nullptr, &result_array_index) != napi_ok ||
        napi_create_function(env, "resultNodeValue", NAPI_AUTO_LENGTH, host_result_node_value, nullptr, &result_node_value) != napi_ok ||
        napi_create_function(env, "invokeWithResult", NAPI_AUTO_LENGTH, host_invoke_with_result, nullptr, &invoke_with_result) != napi_ok ||
        napi_create_function(env, "setLivePumpNotifier", NAPI_AUTO_LENGTH, host_set_live_pump_notifier, nullptr, &set_live_pump_notifier) != napi_ok ||
        napi_create_function(env, "prepareLiveHandler", NAPI_AUTO_LENGTH, host_prepare_live_handler, nullptr, &prepare_live_handler) != napi_ok ||
        napi_create_function(env, "admitLiveRequest", NAPI_AUTO_LENGTH, host_admit_live_request, nullptr, &admit_live_request) != napi_ok ||
        napi_create_function(env, "receiveLiveRequestBody", NAPI_AUTO_LENGTH, host_receive_live_request_body, nullptr, &receive_live_body) != napi_ok ||
        napi_create_function(env, "hasBufferedLiveRequestBody", NAPI_AUTO_LENGTH, host_has_buffered_live_request_body, nullptr, &has_buffered_live_body) != napi_ok ||
        napi_create_function(env, "needsLiveRequestBody", NAPI_AUTO_LENGTH, host_needs_live_request_body, nullptr, &needs_live_body) != napi_ok ||
        napi_create_function(env, "endLiveRequestBody", NAPI_AUTO_LENGTH, host_end_live_request_body, nullptr, &end_live_body) != napi_ok ||
        napi_create_function(env, "abortLiveRequestBody", NAPI_AUTO_LENGTH, host_abort_live_request_body, nullptr, &abort_live_body) != napi_ok ||
        napi_create_function(env, "handoffLiveRequest", NAPI_AUTO_LENGTH, host_handoff_live_request, nullptr, &handoff_live_request) != napi_ok ||
        napi_create_function(env, "completeLiveResponse", NAPI_AUTO_LENGTH, host_complete_live_response, nullptr, &complete_live_response) != napi_ok ||
        napi_create_function(env, "pumpLiveRequests", NAPI_AUTO_LENGTH, host_pump_live_requests, nullptr, &pump_live) != napi_ok ||
        napi_create_function(env, "resumeLiveEffect", NAPI_AUTO_LENGTH, host_resume_live_effect, nullptr, &resume_live_effect) != napi_ok ||
        napi_create_function(env, "rejectLiveEffect", NAPI_AUTO_LENGTH, host_reject_live_effect, nullptr, &reject_live_effect) != napi_ok ||
        napi_create_function(env, "resumeLiveString", NAPI_AUTO_LENGTH, host_resume_live_string, nullptr, &resume_live_string) != napi_ok ||
        napi_create_function(env, "close", NAPI_AUTO_LENGTH, host_close, nullptr, &close) != napi_ok ||
        !set_named(env, object, "invoke", invoke) ||
        !set_named(env, object, "invokeSync", invoke_sync) ||
        !set_named(env, object, "invokeResult", invoke_result) ||
        !set_named(env, object, "resultField", result_field) ||
        !set_named(env, object, "resultArrayIndex", result_array_index) ||
        !set_named(env, object, "resultNodeValue", result_node_value) ||
        !set_named(env, object, "invokeWithResult", invoke_with_result) ||
        !set_named(env, object, "setLivePumpNotifier", set_live_pump_notifier) ||
        !set_named(env, object, "prepareLiveHandler", prepare_live_handler) ||
        !set_named(env, object, "admitLiveRequest", admit_live_request) ||
        !set_named(env, object, "receiveLiveRequestBody", receive_live_body) ||
        !set_named(env, object, "hasBufferedLiveRequestBody", has_buffered_live_body) ||
        !set_named(env, object, "needsLiveRequestBody", needs_live_body) ||
        !set_named(env, object, "endLiveRequestBody", end_live_body) ||
        !set_named(env, object, "abortLiveRequestBody", abort_live_body) ||
        !set_named(env, object, "handoffLiveRequest", handoff_live_request) ||
        !set_named(env, object, "completeLiveResponse", complete_live_response) ||
        !set_named(env, object, "pumpLiveRequests", pump_live) ||
        !set_named(env, object, "resumeLiveEffect", resume_live_effect) ||
        !set_named(env, object, "rejectLiveEffect", reject_live_effect) ||
        !set_named(env, object, "resumeLiveString", resume_live_string) ||
        !set_named(env, object, "close", close)) {
        return throw_error(env, "could not create VJ Node host handle");
    }
    if(!retain_promise_rejection_handler(env,*host)){
        (void)host->close(error.data(),error.size());
        return throw_error(env,"could not retain native Promise rejection handling for synchronous factories");
    }
    if (napi_add_env_cleanup_hook(env, cleanup_host, host.get()) != napi_ok) {
        (void)host->close(error.data(), error.size());
        return throw_error(env, "could not register Node environment cleanup");
    }
    host->cleanup_registered = true;
    if (napi_wrap(env, object, host.get(), finalize_host, nullptr, nullptr) != napi_ok) {
        (void)napi_remove_env_cleanup_hook(env, cleanup_host, host.get());
        host->cleanup_registered = false;
        (void)host->close(error.data(), error.size());
        return throw_error(env, "could not attach VJ Node host handle");
    }
    (void)host.release();
    return object;
}

napi_value host_load(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    if (napi_get_cb_info(env, info, &count, args.data(), nullptr, nullptr) != napi_ok || count != args.size()) {
        return throw_error(env, "VJ Node host load requires artifact and producer paths");
    }
    std::string artifact_path, producer_path;
    if (!read_string(env, args[0], artifact_path) || !read_string(env, args[1], producer_path)) {
        return throw_error(env, "artifact and producer paths must be strings");
    }
    try {
        std::array<char, 2048> error{};
        std::string entry_source;
        bool aot_package = false;
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image;
        auto program = vj_cpp_product_read_artifact(artifact_path.c_str(), producer_path.c_str(),
            entry_source, error.data(), error.size(), nullptr, nullptr, &aot_package, &native_image);
        if (!program) return throw_error(env, error.data());
        std::string loop_error;
        if (!bind_node_event_loop(env, loop_error)) return throw_error(env, loop_error.c_str());
        auto host = std::make_unique<HostState>();
        host->env = env;
        host->program = program;
        host->session = vj_cpp_product_session_create_component(std::move(program), entry_source.c_str(),
            error.data(), error.size(), nullptr, nullptr, false, VjCppSqliteProfile::RollbackFull,
            stdout, aot_package, std::move(native_image));
        if (!host->session) return throw_error(env, error.data());
        if (!vj_cpp_product_session_prepare_embedded(host->session.get(), error.data(), error.size())) {
            (void)host->close(error.data(), error.size());
            return throw_error(env, error.data());
        }
        return create_host_handle(env, std::move(host));
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

napi_value host_load_source(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    if (napi_get_cb_info(env, info, &count, args.data(), nullptr, nullptr) != napi_ok || count != args.size()) {
        return throw_error(env, "VJ Node host source load requires source and executable paths");
    }
    std::string source_path, executable_path;
    if (!read_string(env, args[0], source_path) || !read_string(env, args[1], executable_path)) {
        return throw_error(env, "VJ source and executable paths must be strings");
    }
    try {
        vj::compiler::Frontend frontend;
        if (!frontend.read(source_path.c_str()) ||
            !frontend.check(nullptr, nullptr, executable_path.c_str())) {
            return throw_error(env, "VJ source compilation failed; compiler diagnostics were written to stderr");
        }
        std::array<char, 2048> error{};
        auto program = vj_cpp_product_compile(frontend.analyzer, "main", executable_path.c_str(),
            error.data(), error.size(), nullptr, nullptr, frontend.generation_token());
        if (!program) return throw_error(env, error.data());
        std::string loop_error;
        if (!bind_node_event_loop(env, loop_error)) return throw_error(env, loop_error.c_str());
        auto host = std::make_unique<HostState>();
        host->env = env;
        host->source_program = program;
        host->session = vj_cpp_product_session_create(std::move(program), frontend.path.c_str(),
            error.data(), error.size(), nullptr, nullptr, false, VjCppSqliteProfile::RollbackFull,
            stdout, false);
        if (!host->session) return throw_error(env, error.data());
        if (!vj_cpp_product_session_prepare_embedded(host->session.get(), error.data(), error.size())) {
            (void)host->close(error.data(), error.size());
            return throw_error(env, error.data());
        }
        return create_host_handle(env, std::move(host));
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

} // namespace

NAPI_MODULE_INIT() {
    napi_value load{}, load_source{};
    if (napi_create_function(env, "load", NAPI_AUTO_LENGTH, host_load, nullptr, &load) != napi_ok ||
        napi_set_named_property(env, exports, "load", load) != napi_ok ||
        napi_create_function(env, "loadSource", NAPI_AUTO_LENGTH, host_load_source, nullptr, &load_source) != napi_ok ||
        napi_set_named_property(env, exports, "loadSource", load_source) != napi_ok) {
        return throw_error(env, "VJ Node host initialization failed");
    }
    return exports;
}
