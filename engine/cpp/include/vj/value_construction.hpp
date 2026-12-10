#pragma once
#include "vj/thread_identity.hpp"

#include "vj/component_frame.hpp"
#include "vj/component_owned_value.hpp"

namespace vj::engine::cpp {

// Temporary registrations are intrusive, so commit/abort unregister without
// allocating. The optional base chain is borrowed and must outlive this owner.
class ComponentJson;
class ComponentProductResult;
class ComponentProcessEnvironment;

class ConstructionRoots final {
    friend class ComponentProductResult;
    friend class ComponentLiteralPool;
    friend class ComponentHttpValues;
    friend class ComponentSqlCodec;
    friend class ValueConstruction;
    friend class RegisteredComponentFrame;
    friend class ComponentEnvironmentStore;
    friend class ComponentProcessEnvironment;
    friend class ComponentJobFrames;
    template<class Payload, class Lease> friend class ComponentNativeOperations;
    friend class ComponentServiceTask;
    struct Node { RootSource source{}; Node* older = nullptr; Node* newer = nullptr; bool attached = false; };
    std::shared_ptr<const ComponentReferenceOwner> references_;
    const RootSource* base_;
    Node* head_ = nullptr;
    const std::thread::id thread_ = current_thread_id();
    bool enumerating_ = false;
    bool collecting_ = false;

    bool idle() const noexcept { return on_thread() && !enumerating_ && !collecting_; }
    bool on_thread() const noexcept { return thread_ == current_thread_id(); }
    void attach(Node& node) {
        if (!idle() || node.attached) throw std::logic_error("construction root registration is not idle");
        node.older = head_;
        if (head_) head_->newer = &node;
        head_ = &node;
        node.attached = true;
    }
    void detach(Node& node) noexcept {
        if (!node.attached) return;
        if (!idle()) std::terminate(); // Destruction/commit cannot race root enumeration.
        if (node.newer) node.newer->older = node.older; else head_ = node.older;
        if (node.older) node.older->newer = node.newer;
        node.attached = false;
        node.older = node.newer = nullptr;
    }

public:
    ConstructionRoots(std::shared_ptr<const ComponentReferenceOwner> references,
        const RootSource* base = nullptr) : references_(std::move(references)), base_(base) {}
    ConstructionRoots(const ConstructionRoots&) = delete;
    ConstructionRoots& operator=(const ConstructionRoots&) = delete;
    class CollectionLease final {
        std::shared_ptr<ConstructionRoots> owner_;
        explicit CollectionLease(std::shared_ptr<ConstructionRoots> owner):owner_(std::move(owner)){owner_->collecting_=true;}
        friend class ConstructionRoots;
    public:
        CollectionLease(const CollectionLease&)=delete;
        ~CollectionLease(){if(!owner_->on_thread() || owner_->enumerating_)std::terminate();owner_->collecting_=false;}
        RootSource root_source() const noexcept{return {nullptr,owner_.get(),ConstructionRoots::enumerate};}
    };
    static std::unique_ptr<CollectionLease> freeze(std::shared_ptr<ConstructionRoots> owner,std::string& error){
        error.clear();if(!owner || !owner->idle()){error="collection requires its idle registered root domain";return {};}
        return std::unique_ptr<CollectionLease>(new CollectionLease(std::move(owner)));
    }
    bool belongs_to(const ComponentReferenceOwner& references) const noexcept{return idle() && references_.get()==&references;}
    [[nodiscard]] RootSource root_source() noexcept { return {nullptr, this, enumerate}; }
    static bool enumerate(const void* context, RootSink sink, void* sink_context, std::string& error) {
        if (!context || !sink) { error = "construction roots require an owner and sink"; return false; }
        auto& owner = *static_cast<ConstructionRoots*>(const_cast<void*>(context));
        if (!owner.on_thread() || owner.enumerating_) { error = "construction roots require their idle enumeration owner"; return false; }
        owner.enumerating_ = true;
        struct Guard { bool& flag; ~Guard() { flag = false; } } guard{owner.enumerating_};
        for (auto* node = owner.head_; node; node = node->older)
            if (!enumerate_root_sources(&node->source, sink, sink_context, error)) return false;
        return enumerate_root_sources(owner.base_, sink, sink_context, error);
    }
};

// A retained activation root registration is a publication capability: a
// construction cannot commit into an unregistered destination frame. Execution
// keeps this token for the frame's active/suspended lifetime.
class RegisteredComponentFrame final {
    friend class ComponentProductResult;
    friend class ValueConstruction;
    friend class ComponentProductResult;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<ComponentFrame> frame_;
    ConstructionRoots::Node registration_;
    void retire() noexcept {
        std::fill(frame_->initialized_.begin(), frame_->initialized_.end(), 0);
        std::fill(frame_->cells_.begin(), frame_->cells_.end(), VjValue{});
        roots_->detach(registration_);
        if (frame_->registration_owner_ == this) {
            frame_->registration_owner_ = nullptr;frame_->root_collection_=nullptr;frame_->root_enumeration_=nullptr;
        }
    }
    RegisteredComponentFrame(std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentFrame> frame) : roots_(std::move(roots)), frame_(std::move(frame)) {
        registration_.source = frame_->root_source();
        roots_->attach(registration_);
        frame_->registration_owner_ = this;
        frame_->root_collection_=&roots_->collecting_;frame_->root_enumeration_=&roots_->enumerating_;
    }
    bool reactivate(const std::shared_ptr<ConstructionRoots>& roots,std::string& error) {
        error.clear();
        if (!roots || roots_.get()!=roots.get() || registration_.attached || frame_->registration_owner_ ||
            !roots_->idle() || !frame_->enter(error)) {
            if (error.empty()) error="activation frame cannot be reactivated by its original root owner";
            return false;
        }
        registration_.source=frame_->root_source();
        roots_->attach(registration_);
        frame_->registration_owner_=this;
        frame_->root_collection_=&roots_->collecting_;
        frame_->root_enumeration_=&roots_->enumerating_;
        return true;
    }
public:
    RegisteredComponentFrame(const RegisteredComponentFrame&) = delete;
    [[nodiscard]] const auto& layout() const noexcept { return frame_->layout_; }
    [[nodiscard]] const auto& frame() const noexcept { return frame_; }
    [[nodiscard]] const auto& reference_owner() const noexcept { return frame_->references_; }
    [[nodiscard]] bool active() const noexcept { return roots_->idle() && registration_.attached; }
    [[nodiscard]] bool belongs_to(const ConstructionRoots& roots, const ComponentReferenceOwner& references) const noexcept {
        return active() && roots_.get() == &roots && frame_->references_.get() == &references;
    }
    RegisteredComponentFrame& operator=(const RegisteredComponentFrame&) = delete;
    ~RegisteredComponentFrame() {
        if (registration_.attached) retire();
    }
    [[nodiscard]] static std::unique_ptr<RegisteredComponentFrame> create(
        std::shared_ptr<ConstructionRoots> roots, std::shared_ptr<ComponentFrame> frame,
        std::string& error) {
        error.clear();
        if (!roots || !frame || !roots->idle() || !frame->enter(error) ||
            roots->references_.get() != frame->references_.get() || frame->registration_owner_) {
            if (error.empty()) error = "activation root registration requires matching idle owners";
            return {};
        }
        return std::unique_ptr<RegisteredComponentFrame>(
            new RegisteredComponentFrame(std::move(roots), std::move(frame)));
    }
};

// A write-once private component value registered from construction through
// commit or rollback. No child heap value is recursively freed on rollback;
// tracing retains shared values and reclaims newly unreachable managed values.
class ValueConstruction final {
    friend class ComponentJson;
    friend class ComponentEnvironmentStore;
    enum class State { Active, Committed, Aborted };
    std::shared_ptr<const CheckedValueLayouts> owner_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::uint32_t shape_;
    std::vector<std::uint64_t> storage_;
    std::span<std::uint64_t> words_, scratch_;
    std::span<std::uint8_t> initialized_;
    ConstructionRoots::Node registration_;
    State state_ = State::Active;
    bool busy_ = false;

    ValueConstruction(std::shared_ptr<const CheckedValueLayouts> owner,
        std::shared_ptr<ConstructionRoots> roots, std::uint32_t shape)
        : owner_(std::move(owner)), roots_(std::move(roots)), shape_(shape) {
        const auto& layout = owner_->layouts()[shape];
        const auto count = std::size_t(layout.words);
        const auto flag_words = (count + sizeof(std::uint64_t) - 1) / sizeof(std::uint64_t);
        storage_.resize(std::max(std::size_t{1}, count + flag_words + 2 * std::size_t(layout.traversal_depth)));
        words_ = std::span(storage_).first(count);
        initialized_ = {reinterpret_cast<std::uint8_t*>(storage_.data() + count), count};
        scratch_ = std::span(storage_).subspan(count + flag_words, 2 * std::size_t(layout.traversal_depth));
        registration_.source = {nullptr, this, enumerate};
        roots_->attach(registration_); // Last constructor action; no dangling registration on OOM.
    }
    bool enter(std::string& error) const {
        if (!roots_->idle() || busy_ || state_ != State::Active) {
            error = "value construction requires its active idle execution owner"; return false;
        }
        return true;
    }
    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    VjValue reference(IRTypeKind kind, std::uint64_t payload) const noexcept {
        const auto& refs = *roots_->references_;
        if (kind == IR_TYPE_TASK) return {VJ_VALUE_TASK_HANDLE, refs.task_arena, payload};
        if (kind == IR_TYPE_FUNCTION) return {VJ_VALUE_FUNCTION_ID, refs.value_arena, payload};
        return {VJ_VALUE_HEAP_HANDLE, refs.value_arena, payload};
    }
    std::optional<ValueRange> resolve(std::span<const std::uint32_t> path, std::string& error) const {
        ValueRange at{shape_, 0};
        for (const auto field : path) {
            const auto& node = owner_->graph().nodes()[at.shape];
            const auto& layout = owner_->layouts()[at.shape];
            if (layout.kind == ValueLayoutKind::Variant) {
                if (!initialized_[at.offset]) { error = "construction alternative is not selected"; return {}; }
                const auto alternative = component_alternative(node, words_[at.offset], error);
                if (!alternative) return {};
                if (*alternative == UINT32_MAX || field != *alternative) {
                    error = "construction path targets an inactive alternative"; return {};
                }
            } else if (layout.kind != ValueLayoutKind::Record) {
                error = "construction path descends through a scalar or reference"; return {};
            }
            if (field >= node.children.size()) { error = "construction field is outside its shape"; return {}; }
            at.offset += layout.child_offsets[field];
            at.shape = node.children[field];
        }
        return at;
    }
    bool unwritten(ValueRange at, std::string& error) const {
        const auto count = owner_->layouts()[at.shape].words;
        const auto flags = initialized_.subspan(at.offset, count);
        if (std::any_of(flags.begin(), flags.end(), [](auto flag) { return flag != 0; })) {
            error = "construction component range is already initialized"; return false;
        }
        return true;
    }
    bool complete(std::string& error) {
        return walk_component_value(*owner_, shape_, words_, initialized_, true, scratch_,
            [&](std::uint32_t shape, IRTypeKind kind, std::uint64_t payload) {
                const auto& authority = *roots_->references_;
                return authority.validate(authority.context.get(), *owner_, shape, reference(kind, payload), error);
            }, error);
    }
    void finish(State state) noexcept { state_ = state; roots_->detach(registration_); }

public:
    [[nodiscard]] std::uint32_t type_word() const noexcept { return shape_ + 1; }
    [[nodiscard]] bool belongs_to(const CheckedValueLayouts& shapes,
        const ComponentReferenceOwner& references, std::uint32_t type_word) const noexcept {
        return roots_->idle() && !busy_ && state_ == State::Active &&
            owner_.get() == &shapes && roots_->references_.get() == &references &&
            type_word && type_word <= owner_->graph().nodes().size() &&
            owner_->graph().structurally_equivalent(shape_, type_word - 1);
    }
    [[nodiscard]] bool belongs_to(const CheckedValueLayouts& shapes,
        const ComponentReferenceOwner& references, std::uint32_t type_word,
        const ConstructionRoots& registry) const noexcept {
        return roots_.get() == &registry && belongs_to(shapes, references, type_word);
    }
    ValueConstruction(const ValueConstruction&) = delete;
    ValueConstruction& operator=(const ValueConstruction&) = delete;
    ValueConstruction(ValueConstruction&&) = delete;
    ValueConstruction& operator=(ValueConstruction&&) = delete;
    ~ValueConstruction() { roots_->detach(registration_); }

    [[nodiscard]] static std::unique_ptr<ValueConstruction> create(
        std::shared_ptr<const CheckedValueLayouts> owner, std::shared_ptr<ConstructionRoots> roots,
        std::uint32_t type_word, std::string& error) {
        error.clear();
        if (!owner || !roots || !roots->idle() || !roots->references_ ||
            !roots->references_->context || !roots->references_->validate ||
            !roots->references_->value_arena || !roots->references_->task_arena || !type_word ||
            owner->graph().identity(type_word - 1) != std::optional<std::uint32_t>(type_word)) {
            error = "construction requires canonical shapes and idle retained reference owners"; return {};
        }
        return std::unique_ptr<ValueConstruction>(new ValueConstruction(std::move(owner),
            std::move(roots), type_word - 1));
    }
    [[nodiscard]] bool select(std::span<const std::uint32_t> path, std::uint64_t tag, std::string& error) {
        error.clear();
        if (!enter(error)) return false;
        Busy guard(busy_);
        const auto at = resolve(path, error);
        if (!at) return false;
        if (owner_->layouts()[at->shape].kind != ValueLayoutKind::Variant) {
            error = "construction selection requires a variant"; return false;
        }
        if (!unwritten(*at, error) || !component_alternative(owner_->graph().nodes()[at->shape], tag, error))
            return false;
        words_[at->offset] = tag;
        initialized_[at->offset] = 1;
        return true;
    }
    [[nodiscard]] bool write(std::span<const std::uint32_t> path,
        std::span<const std::uint64_t> words, std::string& error) {
        error.clear();
        if (!enter(error)) return false;
        Busy guard(busy_);
        const auto at = resolve(path, error);
        if (!at || !unwritten(*at, error)) return false;
        if (!walk_component_value(*owner_, at->shape, words, {}, true, scratch_,
            [&](std::uint32_t shape, IRTypeKind kind, std::uint64_t payload) {
                const auto& refs = *roots_->references_;
                return refs.validate(refs.context.get(), *owner_, shape, reference(kind, payload), error);
            }, error)) {
            return false;
        }
        std::copy(words.begin(), words.end(), words_.begin() + at->offset);
        std::fill_n(initialized_.begin() + at->offset, words.size(), 1);
        return true;
    }
private:
    // This entry is used by an internal decoder, but it still crosses the
    // construction ownership boundary. Validate recursively here so decoding
    // cannot publish a value whose first owner check is deferred to GC.
    [[nodiscard]] bool write_unchecked(std::span<const std::uint64_t> words,
        std::string& error) {
        error.clear();
        if (!enter(error)) return false;
        Busy guard(busy_);
        const auto at = resolve({}, error);
        if (!at || !unwritten(*at, error) || words.size() != owner_->layouts()[at->shape].words) {
            if (error.empty()) error = "construction payload has an invalid size";
            return false;
        }
        if (!walk_component_value(*owner_, at->shape, words, {}, true, scratch_,
            [&](std::uint32_t shape, IRTypeKind kind, std::uint64_t payload) {
                const auto& refs = *roots_->references_;
                return refs.validate(refs.context.get(), *owner_, shape, reference(kind, payload), error);
            }, error)) return false;
        std::copy(words.begin(), words.end(), words_.begin() + at->offset);
        std::fill_n(initialized_.begin() + at->offset, words.size(), 1);
        return true;
    }
public:
    // Admission must not collect or reenter these constructions. It performs all
    // fallible external preparation before returning true; publication is then noexcept.
    template<class Admission>
    [[nodiscard]] bool adopt_after(std::span<const std::uint32_t> path,
        ValueConstruction& child, Admission&& admission, std::string& error) {
        error.clear();
        if (&child == this || !enter(error) || !child.enter(error)) return false;
        Busy guard(busy_), child_guard(child.busy_);
        const auto at = resolve(path, error);
        if (!at || !unwritten(*at, error)) return false;
        if (owner_.get() != child.owner_.get() || roots_.get() != child.roots_.get() ||
            owner_->graph().identity(at->shape) != owner_->graph().identity(child.shape_)) {
            error = "nested construction crosses shape or reference owners"; return false;
        }
        if (!child.complete(error)) return false;
        if (!admission(error)) return false;
        std::copy(child.words_.begin(), child.words_.end(), words_.begin() + at->offset);
        std::fill_n(initialized_.begin() + at->offset, child.words_.size(), 1);
        child.finish(State::Committed); // Parent root publication precedes child unregister.
        return true;
    }
    [[nodiscard]] bool adopt(std::span<const std::uint32_t> path,
        ValueConstruction& child, std::string& error) {
        return adopt_after(path, child, [](std::string&) noexcept { return true; }, error);
    }
    [[nodiscard]] bool commit(RegisteredComponentFrame& destination, std::uint32_t value, std::string& error) {
        error.clear();
        if (roots_.get() != destination.roots_.get() || !destination.registration_.attached) {
            error = "construction destination is outside its registered collection owner"; return false;
        }
        auto& frame = *destination.frame_;
        if (!enter(error) || !frame.enter(error)) return false;
        Busy guard(busy_);
        ComponentFrame::Busy frame_guard(frame.busy_);
        const auto* at = frame.range(value, error);
        if (!at) return false;
        if (owner_.get() != frame.owner_.get() || roots_->references_.get() != frame.references_.get() ||
            owner_->graph().identity(at->shape) != owner_->graph().identity(shape_)) {
            error = "construction commit crosses shape or reference owners"; return false;
        }
        if (!complete(error)) return false;
        std::copy(words_.begin(), words_.end(), frame.components_.begin() + at->offset);
        frame.initialized_[value] = 1;
        finish(State::Committed);
        return true;
    }
    // Reader is noncollecting and cannot reenter or retain the borrowed span.
    template<class Reader> bool borrow(Reader&& reader,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(!complete(error))return false;return reader(std::span<const std::uint64_t>(words_),error);
    }
    // The receiver must publish the result into a traced node before any GC.
    // Allocation failure leaves the construction registered and unchanged.
    [[nodiscard]] std::unique_ptr<ComponentOwnedValue> seal(std::string& error) {
        error.clear();
        if (!enter(error)) return {};
        Busy guard(busy_);
        if (!complete(error)) return {};
        auto value = std::unique_ptr<ComponentOwnedValue>(new ComponentOwnedValue(
            owner_, roots_->references_, shape_, words_));
        finish(State::Committed);
        return value;
    }
    [[nodiscard]] std::shared_ptr<ComponentOwnedValue> seal_shared(std::string& error) {
        error.clear();
        if (!enter(error)) return {};
        Busy guard(busy_);
        if (!complete(error)) return {};
        auto value = std::shared_ptr<ComponentOwnedValue>(new ComponentOwnedValue(
            owner_, roots_->references_, shape_, words_));
        finish(State::Committed);
        return value;
    }
    [[nodiscard]] bool abort(std::string& error) {
        error.clear();
        if (!enter(error)) return false;
        finish(State::Aborted);
        return true;
    }
    static bool enumerate(const void* context, RootSink sink, void* sink_context, std::string& error) {
        if (!context || !sink) { error = "construction enumeration requires storage and sink"; return false; }
        auto& construction = *static_cast<ValueConstruction*>(const_cast<void*>(context));
        if (!construction.roots_->on_thread() || construction.busy_ || construction.state_ != State::Active) {
            error = "construction enumeration requires its active idle owner"; return false;
        }
        Busy guard(construction.busy_);
        return walk_component_value(*construction.owner_, construction.shape_, construction.words_,
            construction.initialized_, false, construction.scratch_,
            [&](std::uint32_t, IRTypeKind kind, std::uint64_t payload) {
                const auto reference = construction.reference(kind, payload);
                return sink(sink_context, std::span<const VjValue>(&reference, 1), error);
            }, error);
    }
};

} // namespace vj::engine::cpp
