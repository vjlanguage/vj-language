#ifndef VJ_CPP_EXECUTION_FRAME_STACK_HPP
#define VJ_CPP_EXECUTION_FRAME_STACK_HPP

#include <deque>
#include <memory>
#include <memory_resource>
#include <type_traits>
#include <utility>

namespace vj::engine::cpp {

// Each execution owns its frame sequence. The resource may supply shared backing
// blocks, but growth never moves an accepted frame or rewinds another execution.
// The resource owner must outlive this stack, including all frame destructors.
template<class Frame>
class ExecutionFrameStack final {
    static_assert(std::is_nothrow_move_constructible_v<Frame>);
    static_assert(std::is_nothrow_destructible_v<Frame>);
    std::pmr::deque<Frame> frames_;
public:
    explicit ExecutionFrameStack(std::pmr::memory_resource& memory) : frames_(&memory) {}
    ExecutionFrameStack(const ExecutionFrameStack&)=delete;
    ExecutionFrameStack& operator=(const ExecutionFrameStack&)=delete;
    ExecutionFrameStack(ExecutionFrameStack&&)=delete;
    ExecutionFrameStack& operator=(ExecutionFrameStack&&)=delete;

    [[nodiscard]] bool empty() const noexcept {return frames_.empty();}
    [[nodiscard]] std::size_t size() const noexcept {return frames_.size();}
    Frame& back() noexcept {return frames_.back();}
    const Frame& back() const noexcept {return frames_.back();}
    Frame& operator[](std::size_t index) noexcept {return frames_[index];}
    const Frame& operator[](std::size_t index) const noexcept {return frames_[index];}
    void push_back(Frame&& frame) {frames_.push_back(std::move(frame));}
    void pop_back() noexcept {frames_.pop_back();}
    // The replacement is fully prepared before entry. Retire only the current
    // frame; accepted ancestors keep their addresses and no allocation occurs.
    void replace_back(Frame replacement) noexcept {
        auto* destination = std::addressof(frames_.back());
        std::destroy_at(destination);
        std::construct_at(destination, std::move(replacement));
    }
    auto begin() noexcept {return frames_.begin();}
    auto end() noexcept {return frames_.end();}
    auto begin() const noexcept {return frames_.begin();}
    auto end() const noexcept {return frames_.end();}
};
}
#endif
