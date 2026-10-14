#pragma once

#include <memory>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>

namespace vj::engine::cpp {

class ComponentTaskStore;

// Execution-local one-shot notifications. The retained await owner, not the
// queue or Task node, owns a token. Destruction removes borrowed queue links.
class ComponentReadyQueue final {
public:
    struct Route {
        std::uint32_t domain;
        std::size_t slot;
        std::uint64_t generation;
        constexpr Route(std::uint32_t owner = 0, std::size_t index = 0,
                        std::uint64_t epoch = 0) noexcept
            : domain(owner), slot(index), generation(epoch) {}
    };
    class Token;
private:
    struct State {
        Token* first = nullptr;
        Token* last = nullptr;
        const std::thread::id thread = std::this_thread::get_id();
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();
public:
    class Token final : public std::enable_shared_from_this<Token> {
        friend class ComponentReadyQueue;
        friend class ComponentTaskStore;
        enum class Phase { Waiting, Queued, Taken, Cancelled };
        std::shared_ptr<State> owner_;
        const Route route_;
        Token* older_ = nullptr;
        Token* newer_ = nullptr;
        Phase phase_ = Phase::Waiting;
        bool bound_ = false;
        explicit Token(std::shared_ptr<State> owner, Route route)
            : owner_(std::move(owner)), route_(route) {}
        bool on_thread() const noexcept { return owner_->thread == std::this_thread::get_id(); }
        bool can_bind() const noexcept { return on_thread() && !bound_ && phase_ == Phase::Waiting; }
        void detach() noexcept {
            if (phase_ != Phase::Queued) return;
            if (older_) older_->newer_ = newer_; else owner_->first = newer_;
            if (newer_) newer_->older_ = older_; else owner_->last = older_;
            older_ = newer_ = nullptr;
        }
        void notify() noexcept {
            if (!on_thread()) std::terminate();
            if (phase_ != Phase::Waiting) return;
            older_ = owner_->last;
            if (older_) older_->newer_ = this; else owner_->first = this;
            owner_->last = this; phase_ = Phase::Queued;
        }
    public:
        Token(const Token&) = delete;
        Token& operator=(const Token&) = delete;
        ~Token() { if (!on_thread()) std::terminate(); detach(); }
        bool taken() const noexcept { return on_thread() && phase_ == Phase::Taken; }
        Route route() const noexcept { return route_; }
        bool cancel(std::string& error) {
            error.clear();
            if (!on_thread()) { error = "ready token requires its execution thread"; return false; }
            detach(); phase_ = Phase::Cancelled; return true;
        }
    };
    ComponentReadyQueue() = default;
    ComponentReadyQueue(const ComponentReadyQueue&) = delete;
    ComponentReadyQueue& operator=(const ComponentReadyQueue&) = delete;
    std::shared_ptr<Token> token(std::string& error, Route route = Route()) {
        error.clear();
        if (state_->thread != std::this_thread::get_id()) { error = "ready queue requires its execution thread"; return {}; }
        return std::shared_ptr<Token>(new Token(state_, route));
    }
    std::shared_ptr<Token> pop(std::string& error) {
        error.clear();
        if (state_->thread != std::this_thread::get_id()) { error = "ready queue requires its execution thread"; return {}; }
        if (!state_->first) return {};
        auto token = state_->first->shared_from_this();
        token->detach(); token->phase_ = Token::Phase::Taken; return token;
    }
};

} // namespace vj::engine::cpp
