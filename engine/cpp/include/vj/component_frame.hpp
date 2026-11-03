#pragma once

#include "vj/component_native_invocation.hpp"
#include "vj/component_reference_owner.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_transfer.hpp"
#include <exception>

#include "vj/component_value_walk.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/root_source.hpp"
#include <bit>
#include <memory>
#include <thread>
#include <type_traits>
#include <cstring>
#include <utility>

namespace vj::engine::cpp {

class RegisteredComponentFrame;

// Replacement frame storage: one canonical component array, not boxed shadow
// slots alongside an inline representation. Root enumeration borrows it directly.
class ComponentFrame final {
    friend class ValueConstruction;
    friend class RegisteredComponentFrame;
    friend class ComponentNativeInvocationFixture;
    static_assert(sizeof(std::size_t) >= 8, "component execution requires a 64-bit target");
    static_assert(std::is_same_v<std::uint8_t, unsigned char>);
    std::shared_ptr<const CheckedValueLayouts> owner_;
    std::shared_ptr<const ComponentFrameLayout> layout_;
    std::vector<std::uint64_t> storage_;
    std::vector<VjValue> cells_; // Empty for frames without promoted shared locals.
    std::span<std::uint64_t> components_, staging_, traversal_;
    std::span<std::uint8_t> initialized_, destinations_;
    const std::thread::id thread_ = std::this_thread::get_id();
    std::shared_ptr<const ComponentReferenceOwner> references_;
    bool busy_ = false;
    const RegisteredComponentFrame* registration_owner_ = nullptr;
    const bool* root_collection_ = nullptr;
    const bool* root_enumeration_ = nullptr;

    ComponentFrame(std::shared_ptr<const ComponentFrameLayout> layout,
        std::shared_ptr<const ComponentReferenceOwner> references)
        : owner_(layout->owner()), layout_(std::move(layout)),
          references_(std::move(references)) {
        const auto& dimensions=layout_->storage();
        const auto words=dimensions.component_words,values=dimensions.values;
        storage_.resize(dimensions.total_words);
        components_ = std::span(storage_).first(words);
        staging_ = std::span(storage_).subspan(words, words);
        auto* flags = reinterpret_cast<std::uint8_t*>(storage_.data() + 2 * words);
        initialized_ = {flags, values};
        destinations_ = {flags + values, values};
        traversal_ = std::span(storage_).subspan(2 * words + dimensions.flag_words,dimensions.traversal_words);
    }

    struct Busy {
        bool& flag;
        explicit Busy(bool& value) : flag(value) { flag = true; }
        ~Busy() { flag = false; }
    };
    bool enter(std::string& error) const {
        if (std::this_thread::get_id() != thread_ || busy_ ||
            (root_collection_ && (*root_collection_ || *root_enumeration_))) {
            error = "component frame operation requires its idle execution owner";
            return false;
        }
        return true;
    }
    const ValueRange* range(std::uint32_t value, std::string& error) const {
        if (value >= layout_->ranges().values.size() || layout_->ranges().values[value].shape == UINT32_MAX) {
            error = "component frame value has no admitted shape";
            return nullptr;
        }
        if (!cells_.empty() && cells_[value].payload) {
            error = "shared frame local requires its canonical cell owner"; return nullptr;
        }
        return &layout_->ranges().values[value];
    }
    VjValue reference(IRTypeKind kind, std::uint64_t payload) const noexcept {
        if (kind == IR_TYPE_TASK) return {VJ_VALUE_TASK_HANDLE, references_->task_arena, payload};
        if (kind == IR_TYPE_FUNCTION) return {VJ_VALUE_FUNCTION_ID, references_->value_arena, payload};
        return {VJ_VALUE_HEAP_HANDLE, references_->value_arena, payload};
    }

    // Frame values are complete; construction uses the same traversal with
    // a per-word bitmap, so discriminator and reference rules have one owner.
    template <typename Reference>
    bool walk(std::uint32_t shape, std::span<const std::uint64_t> words,
        Reference&& visit_reference, std::string& error) {
        return walk_component_value(*owner_, shape, words, {}, true, traversal_,
            [&](std::uint32_t shape, IRTypeKind kind, std::uint64_t payload) {
                return visit_reference(shape, kind, reference(kind, payload));
            }, error);
    }

public:
    [[nodiscard]] const auto& layout() const noexcept { return layout_; }
    ComponentFrame(const ComponentFrame&) = delete;
    ComponentFrame& operator=(const ComponentFrame&) = delete;
    ComponentFrame(ComponentFrame&&) = delete;
    ComponentFrame& operator=(ComponentFrame&&) = delete;

    [[nodiscard]] static std::unique_ptr<ComponentFrame> create(
        std::shared_ptr<const ComponentFrameLayout> layout,
        std::shared_ptr<const ComponentReferenceOwner> references, std::string& error) {
        error.clear();
        if (!layout || !references || !references->value_arena || !references->task_arena ||
            !references->context || !references->validate) {
            error = "component frame requires frozen layout and reference owners";
            return {};
        }
        return std::unique_ptr<ComponentFrame>(new ComponentFrame(std::move(layout), std::move(references)));
    }

    [[nodiscard]] std::span<const std::uint64_t> read(std::uint32_t value,
        std::string& error) const {
        error.clear();
        if (std::this_thread::get_id() != thread_ || busy_) {
            error = "component read requires its execution owner"; return {};
        }
        const auto* at = range(value, error);
        if (!at) return {};
        if (!initialized_[value]) { error = "component frame value is uninitialized"; return {}; }
        return std::span<const std::uint64_t>(components_).subspan(at->offset,
            owner_->layouts()[at->shape].words);
    }
    [[nodiscard]] std::span<const std::uint64_t> read_admitted(std::uint32_t value,
        const ValueRange& at,const ComponentAdmittedExecutionKey&,std::string& error) const {
        (void)at;
        return read(value,error);
    }

    // Input is a trusted producer's synchronous borrow, not a foreign ABI
    // admission path. Stage before validation so overlapping frame borrows work.
    [[nodiscard]] bool publish(std::uint32_t value, std::span<const std::uint64_t> words,
        std::string& error) {
        error.clear();
        if (!enter(error)) return false;
        Busy guard(busy_);
        return publish_payload(value,words,error);
    }
    [[nodiscard]] bool publish_admitted(std::uint32_t value,const ValueRange& at,
        std::span<const std::uint64_t> words,const ComponentAdmittedExecutionKey&,std::string& error) {
        (void)at;
        return publish(value,words,error);
    }
private:
    bool publish_payload(std::uint32_t value,std::span<const std::uint64_t> words,std::string& error) {
        const auto* at = range(value, error);
        if (!at) return false;
        const auto count = owner_->layouts()[at->shape].words;
        if (words.size() != count) { error = "component publication size differs from its shape"; return false; }
        std::copy(words.begin(), words.end(), staging_.begin());
        if (!walk(at->shape, std::span<const std::uint64_t>(staging_).first(count),
                [&](std::uint32_t shape, IRTypeKind, VjValue reference) {
                    return references_->validate(references_->context.get(), *owner_, shape, reference, error);
                }, error)) return false;
        std::copy_n(staging_.begin(), count, components_.begin() + at->offset);
        initialized_[value] = 1;
        return true;
    }

private:
    // Only an admitted activation may use this noncollecting physical borrow.
    // It does not escape the lexical execution callback or own a second frame.
    class NativeBorrow;
public:
    using ExecutionBorrow=ComponentValueAccess;

private:
    // Only generated invocations need a no-unwind helper envelope. The reference
    // executor uses the same frame operations with normal C++ RAII propagation.
    class NativeBorrow final {
        friend class ComponentFrame;
        ExecutionBorrow& borrow_;
        std::string& error_;
        std::exception_ptr exception_;
        using Operation=ComponentNativeHelperStatus(*)(void*,ExecutionBorrow&,const ComponentOperationPlan*,std::string&);
        using Batch=ComponentNativeHelperStatus(*)(void*,ExecutionBorrow&,const ComponentOperationPlan*,std::uint64_t,std::string&);
        void* operation_context_;
        void* batch_context_;
        Operation operation_;
        Batch batch_;
        NativeBorrow(ExecutionBorrow& borrow,std::string& error,void* operation_context,Operation operation,
            void* batch_context,Batch batch)
            :borrow_(borrow),error_(error),operation_context_(operation_context),batch_context_(batch_context),operation_(operation),batch_(batch){}
        static ComponentNativeHelperStatus synchronous(void* context,const ComponentOperationPlan* operation) noexcept {
            auto& native=*static_cast<NativeBorrow*>(context);
            try{return native.operation_(native.operation_context_,native.borrow_,operation,native.error_);}
            catch(...){native.exception_=std::current_exception();return ComponentNativeHelperStatus::Exception;}
        }
        static ComponentNativeHelperStatus reference(void* context,std::uint32_t value,std::uint64_t word) noexcept {
            auto& native=*static_cast<NativeBorrow*>(context);
            try { return native.borrow_.publish_reference(value,word,native.error_) ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected; }
            catch (...) { native.exception_=std::current_exception();return ComponentNativeHelperStatus::Exception; }
        }
        static ComponentNativeHelperStatus parallel(void* context,const ComponentTransfer* transfers,std::uint64_t count) noexcept {
            auto& native=*static_cast<NativeBorrow*>(context);
            try {
                if((count && !transfers) || count>native.borrow_.layout()->storage().values){
                    native.error_="native phi transfer lacks its bounded source map";return ComponentNativeHelperStatus::Rejected;
                }
                return native.borrow_.parallel({transfers,static_cast<std::size_t>(count)},native.error_) ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
            } catch (...) { native.exception_=std::current_exception();return ComponentNativeHelperStatus::Exception; }
        }
        static ComponentNativeHelperStatus synchronous_batch(void* context,const ComponentOperationPlan* first,std::uint64_t count) noexcept {
            auto& native=*static_cast<NativeBorrow*>(context);
            try{return native.batch_(native.batch_context_,native.borrow_,first,count,native.error_);}
            catch(...){native.exception_=std::current_exception();return ComponentNativeHelperStatus::Exception;}
        }
        ComponentNativeFrame frame() noexcept {
            return borrow_.native_frame(this,reference,parallel,synchronous,synchronous_batch);
        }
    };
    template<class Execution>
    auto execute(const RegisteredComponentFrame* token,Execution&& execution,std::string& error)
        -> decltype(execution(std::declval<ExecutionBorrow&>())) {
        if(!token || registration_owner_!=token || !enter(error)){
            if(error.empty())error="execution borrow requires its exact registered frame";
            return {};
        }
        Busy guard(busy_);ExecutionBorrow borrow(layout_,references_,components_,staging_,initialized_,destinations_,traversal_,cells_);return execution(borrow);
    }
    template<class Execution,class Operation,class Batch>
    auto execute_native(const RegisteredComponentFrame* token,Execution&& execution,std::string& error,Operation&& operation,Batch&& batch)
        -> decltype(execution(std::declval<ComponentNativeFrame&>())) {
        std::exception_ptr exception;
        auto result=execute(token,[&](ExecutionBorrow& borrow){
            using Op=std::remove_reference_t<Operation>;
            using BatchOp=std::remove_reference_t<Batch>;
            NativeBorrow native(borrow,error,std::addressof(operation),[](void* context,ExecutionBorrow& input,const ComponentOperationPlan* plan,std::string& detail){
                return (*static_cast<Op*>(context))(input,plan,detail);
            },std::addressof(batch),[](void* context,ExecutionBorrow& input,const ComponentOperationPlan* first,std::uint64_t count,std::string& detail){
                return (*static_cast<BatchOp*>(context))(input,first,count,detail);
            });auto frame=native.frame();
            auto outcome=execution(frame);
            if(native.exception_)exception=std::move(native.exception_);
            return outcome;
        },error);
        if(exception)std::rethrow_exception(exception);
        return result;
    }
    template<class Execution,class Operation>
    auto execute_native(const RegisteredComponentFrame* token,Execution&& execution,std::string& error,Operation&& operation)
        -> decltype(execution(std::declval<ComponentNativeFrame&>())) {
        return execute_native(token,std::forward<Execution>(execution),error,std::forward<Operation>(operation),
            [](ExecutionBorrow&,const ComponentOperationPlan*,std::uint64_t,std::string& detail){
                detail.clear();return ComponentNativeHelperStatus::Handoff;
            });
    }
    template<class Execution>
    auto execute_native(const RegisteredComponentFrame* token,Execution&& execution,std::string& error)
        -> decltype(execution(std::declval<ComponentNativeFrame&>())) {
        return execute_native(token,std::forward<Execution>(execution),error,
            [](ExecutionBorrow&,const ComponentOperationPlan*,std::string&){return ComponentNativeHelperStatus::Handoff;});
    }
    template<class Live> bool retain_live(const Live& live,std::string& error){
        if(!enter(error))return false;
        if(live.size()!=initialized_.size()){error="component root map differs from its exact frame layout";return false;}
        Busy guard(busy_);
        for(const auto slot:layout_->reference_values())
            if(!live[slot] && initialized_[slot] &&
                (cells_.empty() || !cells_[slot].payload))initialized_[slot]=0;
        return true;
    }
    // Parallel phi/copy transfer stages all sources before writing a destination.
    // Sources are already authenticated; no validation callback runs in commit.
    template<class Mapping>
    bool transfer_impl(const ComponentFrame& source, std::size_t count_transfers, Mapping at, std::string& error) {
        error.clear();
        if (!enter(error)) return false;
        if (&source != this && !source.enter(error)) return false;
        if (owner_.get() != source.owner_.get() || references_.get() != source.references_.get()) {
            error = "component transfer crosses shape or reference owners"; return false;
        }
        Busy guard(busy_);
        return transfer_payload(source,count_transfers,std::move(at),error);
    }
    // Both checked public transfer and an existing execution borrow use the same
    // simultaneous staging/commit algorithm after their owner admission.
    template<class Mapping>
    bool transfer_payload(const ComponentFrame& source,std::size_t count_transfers,Mapping at,std::string& error) {
        std::fill(destinations_.begin(), destinations_.end(), 0);
        std::size_t cursor = 0;
        for (std::size_t i=0;i<count_transfers;++i) {
            const auto transfer=at(i);
            const auto* to = range(transfer.destination, error);
            const auto* from = source.range(transfer.source, error);
            if (!to || !from) return false;
            if (to->shape != from->shape) {
                error = "component transfer source and destination shapes differ"; return false;
            }
            if (!source.initialized_[transfer.source]) {
                error = "component transfer reads an uninitialized source value"; return false;
            }
            if (destinations_[transfer.destination]) {
                error = "component transfer writes a destination more than once"; return false;
            }
            const auto count = owner_->layouts()[to->shape].words;
            if(count>staging_.size()-cursor){error="component transfer exceeds staging capacity";return false;}
            std::copy_n(source.components_.begin() + from->offset, count, staging_.begin() + cursor);
            cursor += count;
            destinations_[transfer.destination] = 1;
        }
        cursor = 0;
        for (std::size_t i=0;i<count_transfers;++i) {
            const auto transfer=at(i);
            const auto to = layout_->ranges().values[transfer.destination];
            const auto count = owner_->layouts()[to.shape].words;
            std::copy_n(staging_.begin() + cursor, count, components_.begin() + to.offset);
            cursor += count;
        }
        for (std::size_t i=0;i<count_transfers;++i) initialized_[at(i).destination] = 1;
        return true;
    }

public:
    [[nodiscard]] bool transfer(const ComponentFrame& source, std::span<const ComponentTransfer> transfers, std::string& error) {
        return transfer_impl(source,transfers.size(),[&](std::size_t i){return transfers[i];},error);
    }
    [[nodiscard]] bool transfer_arguments(const ComponentFrame& source, std::span<const std::uint32_t> arguments,
        std::span<const ComponentParameter> parameters, std::string& error) {
        // Call admission proves that caller and callee are distinct frames and
        // that the callee is fresh.  The general transfer path stages through
        // a second buffer to support overlapping copies and arbitrary phi
        // maps; argument binding has neither property, so copy each admitted
        // slot directly as mature activation records do.
        for(const auto parameter:parameters)if(parameter.argument>=arguments.size()){
            error="parameter transfer names an absent caller argument";return false;
        }
        error.clear();
        if (&source == this || !enter(error) || !source.enter(error) ||
            owner_.get()!=source.owner_.get() || references_.get()!=source.references_.get()) {
            if (error.empty()) error="component argument transfer crosses an invalid frame owner";
            return false;
        }
        Busy guard(busy_);
        std::fill(destinations_.begin(),destinations_.end(),0);
        for (const auto parameter:parameters) {
            const auto* to=range(parameter.destination,error);
            const auto* from=source.range(arguments[parameter.argument],error);
            if(!to || !from || to->shape!=from->shape ||
                !source.initialized_[arguments[parameter.argument]] ||
                destinations_[parameter.destination]) {
                if(error.empty()) error="component argument transfer shape, initialization or destination is invalid";
                return false;
            }
            const auto count=owner_->layouts()[to->shape].words;
            std::copy_n(source.components_.begin()+from->offset,count,components_.begin()+to->offset);
            destinations_[parameter.destination]=1;
        }
        for (const auto parameter:parameters) initialized_[parameter.destination]=1;
        return true;
    }

    // The checked synchronous call path has already authenticated the source
    // and destination layouts and the parameter map. Keep the remaining
    // initialization and owner checks, but use the frozen ranges directly so
    // activation setup does not repeat public range admission.
    [[nodiscard]] bool transfer_arguments_admitted(const ComponentFrame& source,
        std::span<const std::uint32_t> arguments,
        std::span<const ComponentParameter> parameters, std::string& error) {
        error.clear();
        if (&source == this || owner_.get() != source.owner_.get() ||
            references_.get() != source.references_.get()) {
            error = "admitted component argument transfer crosses its frozen frame owners";
            return false;
        }
        std::fill(destinations_.begin(), destinations_.end(), 0);
        for (const auto parameter : parameters) {
            if (parameter.argument >= arguments.size() ||
                parameter.destination >= layout_->ranges().values.size() ||
                arguments[parameter.argument] >= source.layout_->ranges().values.size()) {
                error = "admitted component argument transfer names an invalid slot";
                return false;
            }
            const auto to = layout_->ranges().values[parameter.destination];
            const auto from = source.layout_->ranges().values[arguments[parameter.argument]];
            if (to.shape == UINT32_MAX || from.shape == UINT32_MAX || to.shape != from.shape ||
                !source.initialized_[arguments[parameter.argument]] || destinations_[parameter.destination]) {
                error = "admitted component argument transfer differs from its frozen map";
                return false;
            }
            const auto count = owner_->layouts()[to.shape].words;
            std::copy_n(source.components_.begin() + from.offset, count, components_.begin() + to.offset);
            destinations_[parameter.destination] = 1;
        }
        for (const auto parameter : parameters) initialized_[parameter.destination] = 1;
        return true;
    }

    [[nodiscard]] RootSource root_source(const RootSource* parent = nullptr) noexcept {
        return {parent, this, enumerate};
    }
    [[nodiscard]] static bool enumerate(const void* context, RootSink sink,
        void* sink_context, std::string& error) {
        if (!context || !sink) { error = "component roots require a frame and sink"; return false; }
        auto& frame = *static_cast<ComponentFrame*>(const_cast<void*>(context));
        if (std::this_thread::get_id()!=frame.thread_ || frame.busy_ ||
            (frame.root_collection_ && *frame.root_collection_ && !*frame.root_enumeration_)) {
            error="component root enumeration requires its permitted collection scope";return false;
        }
        Busy guard(frame.busy_);
        for (const auto cell : frame.cells_)
            if (cell.payload && !sink(sink_context, std::span<const VjValue>(&cell, 1), error)) return false;
        for (const auto value:frame.layout_->reference_values()) {
            if (!frame.initialized_[value]) continue;
            const auto at = frame.layout_->ranges().values[value];
            const auto count = frame.owner_->layouts()[at.shape].words;
            if (!frame.walk(at.shape, std::span<const std::uint64_t>(frame.components_).subspan(at.offset, count),
                [&](std::uint32_t, IRTypeKind, VjValue reference) {
                    return sink(sink_context, std::span<const VjValue>(&reference, 1), error);
                }, error)) return false;
        }
        return true;
    }
};

} // namespace vj::engine::cpp
