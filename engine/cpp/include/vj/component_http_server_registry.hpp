#pragma once
#include "vj/component_heap.hpp"
#include "vj/component_service_task.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/native_completion_inbox.hpp"
#include "vj/http_request_target.hpp"
#include "vj/http_keep_alive_timeout.hpp"
#include "vj/http_transport.hpp"
#include <chrono>
#include <array>
#include <algorithm>
#include <optional>
#include <vector>
#include <mutex>
#include <unordered_map>

namespace vj::engine::cpp {

// Shared worker control contains only native metadata and wake endpoints.
struct ComponentHttpServerGroup final {
    enum class Phase { Binding, Listening, Draining, Closed };
    std::mutex mutex;
    Phase phase = Phase::Binding;
    std::string host;
    unsigned requested_port = 0, port = 0;
    std::size_t body_limit = 0;
    HttpKeepAliveTimeouts keepAlive;
    HttpRequestTargetMode targetMode = HttpRequestTargetMode::strict;
    std::vector<bool> bound, drained;
    std::vector<std::weak_ptr<NativeCompletionWake>> wakes;
    std::optional<std::chrono::steady_clock::time_point> deadline;
    bool deadline_exceeded = false;
    explicit ComponentHttpServerGroup(std::size_t count) : bound(count), drained(count), wakes(count) {}
    void wake_locked() {
        for (const auto& weak : wakes) if (const auto wake = weak.lock()) wake->notify();
    }
};

class ComponentHttpServerRegistry final {
public:
    enum class Phase { Listening, Draining, Cancelling, Closed };
    struct Server final {
        std::size_t id = 0;
        std::string address;
        std::string family;
        unsigned port = 0;
        Phase phase = Phase::Listening;
        std::optional<std::chrono::steady_clock::time_point> deadline;
        bool deadline_exceeded = false;
        std::vector<std::unique_ptr<ComponentServiceTask>> observers;
        std::shared_ptr<ComponentHttpServerGroup> group;
    };
private:
    class Capability final : public NativeResource {
    public:
        const ComponentHttpServerRegistry* owner;
        std::shared_ptr<Server> server;
        Capability(const ComponentHttpServerRegistry* issuing, std::shared_ptr<Server> value)
            : owner(issuing), server(std::move(value)) {}
        std::uint32_t kind() const noexcept override {
            return static_cast<std::uint32_t>(VJCompilerHostType::HttpServerHandle);
        }
    };
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    unsigned handle_word_ = 0;
    std::vector<std::weak_ptr<Server>> servers_;
    std::unordered_map<std::uint64_t, std::shared_ptr<HttpTransportRequestBodyStream>> request_body_streams_;
    const std::thread::id thread_ = current_thread_id();

    bool owner(std::string& error) const {
        error.clear();
        if (thread_ != current_thread_id()) { error = "HTTP server registry requires its execution owner"; return false; }
        return true;
    }
public:
    bool register_request_body_stream(std::uint64_t token,
        std::shared_ptr<HttpTransportRequestBodyStream> stream, std::string& error) {
        if (!owner(error) || !token || !stream) {
            if (error.empty()) error = "HTTP request body stream registration requires a live token and stream";
            return false;
        }
        try {
            const auto [_, inserted] = request_body_streams_.emplace(token, std::move(stream));
            if (!inserted) error = "HTTP request body stream token is already registered";
            return inserted;
        } catch (const std::bad_alloc&) {
            error = "HTTP request body stream registration allocation failed";
            return false;
        }
    }
    void erase_request_body_stream(std::uint64_t token) noexcept {
        if (thread_ != current_thread_id()) std::terminate();
        request_body_streams_.erase(token);
    }
    void clear_request_body_streams() noexcept {
        if (thread_ != current_thread_id()) std::terminate();
        request_body_streams_.clear();
    }
    bool request_body_trailers(std::uint64_t token,
        std::vector<std::pair<std::string, std::string>>& trailers, std::string& error) const {
        if (!owner(error)) return false;
        if (!token) {
            trailers.clear();
            return true;
        }
        const auto found = request_body_streams_.find(token);
        if (found == request_body_streams_.end()) {
            error = "HTTP request body stream capability is no longer active";
            return false;
        }
        try {
            trailers = found->second->trailers();
            return true;
        } catch (const std::bad_alloc&) {
            error = "HTTP request trailer copy allocation failed";
            return false;
        }
    }
private:
    bool finish_observer(ComponentServiceTask& observer, const Server& server, std::string& error) {
        const auto state = tasks_->cancellation_requested(observer.task(), error);
        if (!state) return false;
        if (*state) { observer.cancel(); return true; }
        const auto shape = program_->source()->host_nominal_node(VJCompilerHostType::HttpShutdownResult);
        if (!shape) { error = "HTTP shutdown result has no admitted nominal shape"; return false; }
        const auto word = program_->shapes()->graph().identity(*shape);
        auto value = word ? ValueConstruction::create(program_->shapes(), roots_, *word, error) : nullptr;
        if (!value || !value->select({}, server.deadline_exceeded ? 1 : 0, error)) return false;
        return observer.fulfill(*value, error);
    }
public:
    ComponentHttpServerRegistry(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::shared_ptr<ComponentTaskStore> tasks)
        : program_(std::move(program)), heap_(std::move(heap)), references_(std::move(references)),
          roots_(std::move(roots)), tasks_(std::move(tasks)) {
        if (const auto shape = program_->source()->host_nominal_node(VJCompilerHostType::HttpServerHandle))
            handle_word_ = *program_->shapes()->graph().identity(*shape);
    }
    std::shared_ptr<Server> create(std::string address, std::string family,
        unsigned port, std::string& error) {
        if (!owner(error)) return {};
        auto server = std::make_shared<Server>();
        const auto available = std::find_if(servers_.begin(), servers_.end(), [](const auto& slot) { return slot.expired(); });
        server->id = static_cast<std::size_t>(available - servers_.begin());
        server->address = std::move(address); server->family = std::move(family); server->port = port;
        if (available == servers_.end()) servers_.push_back(server); else *available = server;
        return server;
    }
    bool publish(const std::shared_ptr<Server>& server, ValueConstruction& value, std::string& error) {
        if (!owner(error) || !handle_word_ || !server || server->id >= servers_.size() || servers_[server->id].lock() != server) {
            if (error.empty()) error = "HTTP server publication requires its admitted issuing registry";
            return false;
        }
        const auto capability = heap_->make_resource(handle_word_, std::make_shared<Capability>(this, server), error);
        return capability && value.write({}, std::array<std::uint64_t,1>{capability->payload}, error);
    }
    std::shared_ptr<Server> read(std::span<const std::uint64_t> words, std::string& error) const {
        if (!owner(error) || words.size() != 1 || !handle_word_) {
            if (error.empty()) error = "HTTP server argument requires its admitted capability";
            return {};
        }
        const auto resource = heap_->resource({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, handle_word_, error);
        const auto capability = std::dynamic_pointer_cast<Capability>(resource);
        if (!capability || capability->owner != this || capability->server->id >= servers_.size() ||
            servers_[capability->server->id].lock() != capability->server) {
            if (error.empty()) error = "HTTP server capability belongs to another issuing registry";
            return {};
        }
        return capability->server;
    }
    bool address(const std::shared_ptr<Server>& server, unsigned result_word, ValueConstruction& output, std::string& error) {
        if (!owner(error)) return false;
        const auto& shapes = *program_->shapes();
        const auto optional = component_optional_layout(shapes, result_word - 1, error);
        if (!optional) return false;
        std::vector<std::uint64_t> words(shapes.layouts()[result_word - 1].words, 0);
        bool listening = server->phase == Phase::Listening;
        if (server->group) {
            std::lock_guard lock(server->group->mutex);
            listening = server->group->phase == ComponentHttpServerGroup::Phase::Listening;
        }
        if (listening) {
            words[0] = optional->present;
            const auto address_shape = shapes.graph().nodes()[result_word - 1].children[optional->child];
            const auto& address = shapes.graph().nodes()[address_shape];
            const auto& layout = shapes.layouts()[address_shape];
            for (std::size_t i = 0; i < address.field_names.size(); ++i) {
                const auto offset = optional->payload_offset + layout.child_offsets[i];
                if (address.field_names[i] == "address") {
                    auto text = heap_->make_string(*shapes.graph().identity(address.children[i]), server->address, error);
                    if (!text) return false;
                    words[offset] = text->payload;
                } else if (address.field_names[i] == "family") {
                    auto text = heap_->make_string(*shapes.graph().identity(address.children[i]), server->family, error);
                    if (!text) return false;
                    words[offset] = text->payload;
                } else if (address.field_names[i] == "port") words[offset] = server->port;
            }
        } else words[0] = optional->absent;
        return output.write({}, words, error);
    }
    std::unique_ptr<ComponentServiceTask> observer(const std::shared_ptr<Server>& server, unsigned task_word, std::string& error) {
        if (!owner(error)) return {};
        auto observer = ComponentServiceTask::create(program_->shapes(), references_, roots_, tasks_, task_word, error);
        if (observer && server->phase == Phase::Closed && !finish_observer(*observer, *server, error)) return {};
        return observer;
    }
    bool settle(const std::shared_ptr<Server>& server, std::string& error) {
        if (!owner(error)) return false;
        server->phase = Phase::Closed;
        for (auto& observer : server->observers)
            if (observer->pending() && !finish_observer(*observer, *server, error)) return false;
        server->observers.clear();
        return true;
    }
    bool poll(std::string& error) {
        if (!owner(error)) return false;
        for (const auto& slot : servers_) {
            const auto server = slot.lock();
            if (!server) continue;
            for (auto& observer : server->observers) {
                const auto cancelled = observer->cancellation_requested(error);
                if (!cancelled) return false;
                if (*cancelled) observer->cancel();
            }
            std::erase_if(server->observers, [](const auto& observer) { return !observer->pending(); });
        }
        return true;
    }
};
}
