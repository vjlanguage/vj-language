#pragma once
#include "vj/component_native_invocation.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/component_reference_owner.hpp"
#include "vj/component_transfer.hpp"
#include "vj/component_value_walk.hpp"
#include <cstring>
namespace vj::engine::cpp {
class ComponentAggregateExecutor;
class ComponentJobOperations;
class ComponentAdmittedExecutionKey;

// Capability carried by a checked operation session. It is intentionally
// unconstructible outside the operation owner, so the admitted accessors
// cannot be reached without the owner having authenticated the package and
// frame boundary first.
class ComponentAdmittedExecutionKey final {
    friend class ComponentAggregateExecutor;
    friend class ComponentJobOperations;
    friend class ComponentJobFrames;
    ComponentAdmittedExecutionKey() = default;
};
// One nonowning typed access contract for an admitted lexical storage borrow.
class ComponentValueAccess final {
        friend class ComponentFrame;
        friend class ComponentAggregateExecutor;
        friend class ComponentJobFrames;
        friend class ComponentModuleState;
        friend class ComponentEnvironmentStore;

        // These are owned snapshots of the admitted domains. Keeping
        // references to a Record's shared_ptr members is unsafe while nested
        // calls grow or retire the frame stack; the Record can move or be
        // released while this borrow is still active.
        std::shared_ptr<const ComponentFrameLayout> layout_;
        std::shared_ptr<const ComponentReferenceOwner> references_;
        const CheckedValueLayouts* const owner_; // Retained by layout_.
        std::span<std::uint64_t> components_,staging_,traversal_;
        std::span<std::uint8_t> initialized_,destinations_;
        std::uint8_t initialization_tag_=1;
        std::span<const VjValue> cells_;
        std::span<const std::uint64_t> bindings_;
        std::span<const std::uint64_t*> borrowed_values_;
        std::uint64_t mutation_epoch_=0;
        void mutated() noexcept { if(++mutation_epoch_==0)std::terminate(); }
        bool has_live_binding(std::uint32_t value) const noexcept {
            if (bindings_.empty()) return false;
            const auto binding = layout_->binding_index(value);
            return binding != UINT32_MAX && bindings_[binding] != 0;
        }
        bool is_initialized(std::uint32_t value) const noexcept {
            return is_borrowed(value) ||
                (value < initialized_.size() && initialized_[value] == initialization_tag_);
        }
        bool is_borrowed(std::uint32_t value) const noexcept {
            return value < borrowed_values_.size() && borrowed_values_[value] != nullptr;
        }
        std::span<const std::uint64_t> value_words(std::uint32_t value,
            const ValueRange& at) const noexcept {
            const auto count = owner_->layouts()[at.shape].words;
            if (is_borrowed(value)) return {borrowed_values_[value], count};
            return std::span<const std::uint64_t>(components_).subspan(at.offset,count);
        }
        bool writable(std::uint32_t value, std::string& error, bool preserve = true) {
            if (!is_borrowed(value)) return true;
            if (value >= layout_->ranges().values.size()) {
                error = "borrowed component destination is outside its checked frame";
                return false;
            }
            const auto& at = layout_->ranges().values[value];
            if (at.shape == UINT32_MAX || at.shape >= owner_->layouts().size()) {
                error = "borrowed component destination has an invalid checked shape";
                return false;
            }
            const auto words = owner_->layouts()[at.shape].words;
            if (at.offset > components_.size() || words > components_.size() - at.offset) {
                error = "borrowed component destination exceeds its checked frame";
                return false;
            }
            // Preserve untouched fields for partial record/aggregate writes.
            // The alias remains live until the complete old value is copied.
            if (preserve && words)
                std::memmove(components_.data() + at.offset, borrowed_values_[value],
                    std::size_t(words) * sizeof(std::uint64_t));
            borrowed_values_[value] = nullptr;
            return true;
        }
        void mark_initialized(std::uint32_t value) noexcept {
            initialized_[value] = initialization_tag_;
        }
        void set_initialization_tag(std::uint8_t value) noexcept {
            initialization_tag_ = value ? value : 1;
        }
        ComponentValueAccess(const std::shared_ptr<const ComponentFrameLayout>& layout,
            const std::shared_ptr<const ComponentReferenceOwner>& references,
            std::span<std::uint64_t> components,std::span<std::uint64_t> staging,
            std::span<std::uint8_t> initialized,std::span<std::uint8_t> destinations,
            std::span<std::uint64_t> traversal,std::span<const VjValue> cells={},
            std::span<const std::uint64_t> bindings={},std::uint8_t initialization_tag=1,
            std::span<const std::uint64_t*> borrowed_values={})
            :layout_(layout),references_(references),owner_(layout_->owner().get()),components_(components),staging_(staging),traversal_(traversal),initialized_(initialized),destinations_(destinations),initialization_tag_(initialization_tag ? initialization_tag : 1),cells_(cells),bindings_(bindings),borrowed_values_(borrowed_values){}
        ComponentValueAccess(const ComponentValueAccess&)=delete;
        ComponentValueAccess& operator=(const ComponentValueAccess&)=delete;
        const ValueRange* range(std::uint32_t value,std::string& error)const{
            if(value>=layout_->ranges().values.size() || layout_->ranges().values[value].shape==UINT32_MAX){
                error="component value has no admitted shape (value="+std::to_string(value)+
                    ", ranges="+std::to_string(layout_->ranges().values.size())+")";return nullptr;
            }
            if(!cells_.empty() && cells_[value].payload){error="shared local requires its canonical cell owner";return nullptr;}
            if(has_live_binding(value)){error="shared local requires its canonical cell owner";return nullptr;}
            return &layout_->ranges().values[value];
        }
        const ValueRange* range_admitted(std::uint32_t value,
            const ComponentAdmittedExecutionKey&,std::string& error)const{
            if(value>=initialized_.size() || value>=layout_->ranges().values.size()){
                error="admitted component value is outside its checked frame";return nullptr;
            }
            const auto* at=&layout_->ranges().values[value];
            if(!cells_.empty() && cells_[value].payload){error="shared local requires its canonical cell owner";return nullptr;}
            if(has_live_binding(value)){error="shared local requires its canonical cell owner";return nullptr;}
            return at;
        }
        VjValue reference(IRTypeKind kind,std::uint64_t payload)const noexcept{
            if(kind==IR_TYPE_TASK)return {VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
            if(kind==IR_TYPE_FUNCTION)return {VJ_VALUE_FUNCTION_ID,references_->value_arena,payload};
            return {VJ_VALUE_HEAP_HANDLE,references_->value_arena,payload};
        }
        template<class Visit> bool walk(std::uint32_t shape,std::span<const std::uint64_t> words,Visit visit,std::string& error){
            return walk_component_value(*owner_,shape,words,{},true,traversal_,[&](std::uint32_t at,IRTypeKind kind,std::uint64_t payload){return visit(at,kind,reference(kind,payload));},error);
        }
        bool publish_payload(std::uint32_t value,std::span<const std::uint64_t> words,std::string& error){
            const auto* at=range(value,error);if(!at)return false;const auto count=owner_->layouts()[at->shape].words;
            if(words.size()!=count){error="component publication size differs from its shape";return false;}
            if(!walk(at->shape,words,[&](std::uint32_t shape,IRTypeKind,VjValue value){return references_->validate(references_->context.get(),*owner_,shape,value,error);},error)){
                error += " [publication_value=" + std::to_string(value) +
                    ", shape=" + std::to_string(at->shape) +
                    ", kind=" + std::to_string(static_cast<unsigned>(owner_->graph().nodes()[at->shape].kind)) + "]";
                return false;
            }
            if(!writable(value,error,false))return false;
            if(!words.empty())std::memmove(components_.data()+at->offset,words.data(),words.size_bytes());
            mark_initialized(value);return true;
        }
        template<bool Admitted,class ResolveRange>
        bool transfer_payload_impl(std::span<const ComponentTransfer> transfers,
            std::string& error,ResolveRange&& resolve_range){
            const bool singleton = transfers.size() == 1;
            if (!singleton) {
                for (const auto transfer : transfers) {
                    if (transfer.destination < destinations_.size())
                        destinations_[transfer.destination] = 0;
                }
            }
            std::size_t cursor=0;
            for(const auto transfer:transfers){const auto* to=resolve_range(transfer.destination,error);const auto* from=resolve_range(transfer.source,error);if(!to||!from)return false;
                if constexpr (!Admitted) {
                    if(to->shape!=from->shape){error="component transfer source and destination shapes differ";return false;}
                }
                if(!is_initialized(transfer.source)){error="component transfer reads uninitialized source value "+std::to_string(transfer.source)+" for destination "+std::to_string(transfer.destination);return false;}
                if(!singleton && destinations_[transfer.destination]){error="component transfer writes a destination more than once";return false;}
                const auto count=owner_->layouts()[to->shape].words;if(count>staging_.size()-cursor){error="component transfer exceeds staging capacity";return false;}
                const auto source_words=value_words(transfer.source,*from);
                if (singleton) {
                    if(!writable(transfer.destination,error,false))return false;
                    if (count == 1)
                        components_[to->offset] = source_words.front();
                    else if (count)
                        std::memmove(components_.data()+to->offset,source_words.data(),source_words.size_bytes());
                    mark_initialized(transfer.destination);
                    return true;
                }
                std::copy_n(source_words.begin(),count,staging_.begin()+cursor);cursor+=count;destinations_[transfer.destination]=1;
            }
            for(const auto transfer:transfers)
                if(!writable(transfer.destination,error,false))return false;
            cursor=0;for(const auto transfer:transfers){const auto to=layout_->ranges().values[transfer.destination];const auto count=owner_->layouts()[to.shape].words;
                std::copy_n(staging_.begin()+cursor,count,components_.begin()+to.offset);cursor+=count;
            }
            for(const auto transfer:transfers)mark_initialized(transfer.destination);return true;
        }
        bool transfer_payload(std::span<const ComponentTransfer> transfers,std::string& error){
            return transfer_payload_impl<false>(transfers,error,
                [&](std::uint32_t value,std::string& detail){return range(value,detail);});
        }
        bool transfer_payload_admitted(std::span<const ComponentTransfer> transfers,
            const ComponentAdmittedExecutionKey& key,std::string& error){
            return transfer_payload_impl<true>(transfers,error,
                [&](std::uint32_t value,std::string& detail){return range_admitted(value,key,detail);});
        }
        bool transfer_local_admitted(std::uint32_t destination,const ValueRange& destination_range,
            std::uint32_t source,const ValueRange& source_range,std::uint32_t words,
            std::string& error){
            if(destination>=initialized_.size() || source>=initialized_.size() ||
                destination_range.shape==UINT32_MAX || source_range.shape!=destination_range.shape){
                error="admitted local transfer has an invalid checked slot";return false;
            }
            if(!is_initialized(source)){
                error="component transfer reads uninitialized source value "+std::to_string(source)+
                    " for destination "+std::to_string(destination);return false;
            }
            if(!cells_.empty() && (cells_[source].payload || cells_[destination].payload)){
                error="shared local requires its canonical cell owner";return false;
            }
            if(has_live_binding(source) || has_live_binding(destination)){
                error="shared local requires its canonical cell owner";return false;
            }
            if(words!=owner_->layouts()[destination_range.shape].words ||
                source_range.offset>components_.size() || words>components_.size()-source_range.offset ||
                destination_range.offset>components_.size() || words>components_.size()-destination_range.offset){
                error="admitted local transfer exceeds its checked frame";return false;
            }
            const auto input=value_words(source,source_range);
            if(input.size()!=words){error="admitted local transfer source width differs from its certificate";return false;}
            if(!writable(destination,error,false))return false;
            if(words==1)components_[destination_range.offset]=input[0];
            else if(words)std::memmove(components_.data()+destination_range.offset,input.data(),
                std::size_t(words)*sizeof(std::uint64_t));
            mark_initialized(destination);mutated();
            return true;
        }
        ComponentNativeFrame native_frame(void* context,ComponentNativeFrame::PublishReference publish,
            ComponentNativeFrame::ParallelTransfer parallel,ComponentNativeFrame::SynchronousOperation synchronous,
            ComponentNativeFrame::SynchronousOperationBatch batch,
            ComponentNativeFrame::DirectCall direct=nullptr,
            ComponentNativeFrame::IndirectCall indirect=nullptr,
            ComponentNativeFrame::ClosureOperation closure=nullptr,
            ComponentNativeFrame::GlobalOperation global=nullptr)noexcept{
            ComponentNativeFrame frame{components_.data(),initialized_.data(),staging_.data(),destinations_.data(),layout_->ranges().words,initialized_.size(),context,publish,parallel,synchronous,batch,nullptr,direct,indirect,closure,global};
            frame.borrowed_values = borrowed_values_.empty() ? nullptr : borrowed_values_.data();
            return frame;
        }
    public:
        // Evidence is lexical, noncopyable and bound to this exact physical
        // borrow. A write invalidates earlier views before another commit.
        class CanonicalValue final {
            friend class ComponentValueAccess;
            friend class ComponentEnvironmentStore;
            const ComponentValueAccess* borrow_;
            std::uint64_t epoch_;
            std::uint32_t shape_;
            std::span<const std::uint64_t> words_;
            CanonicalValue(const ComponentValueAccess& borrow,std::uint32_t shape,
                std::span<const std::uint64_t> words)
                :borrow_(&borrow),epoch_(borrow.mutation_epoch_),
                 shape_(*borrow.owner_->graph().identity(shape)-1),words_(words){}
        public:
            CanonicalValue(const CanonicalValue&)=delete;
            CanonicalValue& operator=(const CanonicalValue&)=delete;
            CanonicalValue(CanonicalValue&&)=delete;
            std::span<const std::uint64_t> words() const noexcept { return words_; }
        };
        template<class Consumer>
        bool with_value(std::uint32_t value,Consumer&& consume,std::string& error) const {
            const auto* at=range(value,error);if(!at)return false;
            if(!is_initialized(value)){error="canonical borrow requires an initialized value";return false;}
            const CanonicalValue input(*this,at->shape,value_words(value,*at));
            return consume(input);
        }
        bool valid(const CanonicalValue& value,std::string& error) const {
            if(value.borrow_!=this || value.epoch_!=mutation_epoch_){
                error="canonical value has a foreign or invalidated physical borrow";return false;
            }
            return true;
        }
        template<class Consumer>
        bool with_child(const CanonicalValue& value,std::uint32_t child,Consumer&& consume,std::string& error) const {
            if(!valid(value,error))return false;
            const auto& node=owner_->graph().nodes()[value.shape_];
            const auto& layout=owner_->layouts()[value.shape_];
            if(child>=node.children.size() || layout.kind==ValueLayoutKind::Scalar || layout.kind==ValueLayoutKind::Reference){
                error="canonical projection names an absent inline child";return false;
            }
            if(layout.kind!=ValueLayoutKind::Record){
                const auto active=component_alternative(node,value.words_[0],error);
                if(!active)return false;
                if(*active!=child){error="canonical projection requires the active alternative";return false;}
            }
            const auto shape=node.children[child];
            const CanonicalValue projected(*this,shape,value.words_.subspan(
                layout.child_offsets[child],owner_->layouts()[shape].words));
            return consume(projected);
        }
        bool publish(std::uint32_t destination,const CanonicalValue& value,std::string& error){
            if(!valid(value,error))return false;
            const auto* to=range(destination,error);if(!to)return false;
            if(to->shape!=value.shape_ &&
               !owner_->graph().relocatable_equivalent(to->shape, value.shape_)){
                error="canonical publication differs from its exact destination shape";return false;
            }
            if(!writable(destination,error,false))return false;
            if(!value.words_.empty())std::memmove(components_.data()+to->offset,
                value.words_.data(),value.words_.size_bytes());
            mark_initialized(destination);mutated();return true;
        }
        const auto& layout() const noexcept { return layout_; }
        const auto& references() const noexcept { return references_; }
        std::span<const std::uint64_t> read(std::uint32_t value,std::string& error) const {
            const auto* at=range(value,error);if(!at)return {};
            if(!is_initialized(value)){error="component frame value is uninitialized";return {};}
            return value_words(value,*at);
        }
    private:
        // The checked aggregate plan has already admitted the value index,
        // exact shape and CFG initialization state.  Keep the public read
        // path defensive, but let that internal plan access the canonical slot
        // directly like a typed VM operand array.
        std::span<const std::uint64_t> read_admitted(std::uint32_t value,
            const ValueRange& at,const ComponentAdmittedExecutionKey&,std::string& error) const {
            // The operation/frame identity is checked once by the admitted
            // kernel.  Keep only the per-slot initialization and shared-owner
            // checks here; the range lookup and shape lookup are already part
            // of the immutable checked operation plan.
            if(value>=initialized_.size() || at.shape==UINT32_MAX){
                error="component admitted operand has an invalid checked slot";
                return {};
            }
            if(!cells_.empty() && cells_[value].payload){
                error="component admitted operand requires its canonical cell owner";
                return {};
            }
            if(has_live_binding(value)){
                error="component admitted operand requires its canonical cell owner";
                return {};
            }
            if(!is_initialized(value)){
                error="component admitted operand is uninitialized (value="+std::to_string(value)+")";
                return {};
            }
            const auto words = owner_->layouts()[at.shape].words;
            if (at.offset > components_.size() || words > components_.size() - at.offset) {
                error="component admitted operand range exceeds its borrowed frame";
                return {};
            }
            if (is_borrowed(value)) return {borrowed_values_[value],words};
            return std::span<const std::uint64_t>(components_).subspan(at.offset,words);
        }
    public:
        bool publish(std::uint32_t value,std::span<const std::uint64_t> words,std::string& error){
            if(!publish_payload(value,words,error))return false;
            mutated();return true;
        }
    private:
        template<class Append>
        bool publish_after_certified_append(std::uint32_t value, std::uint32_t shape,
            std::uint64_t payload, Append&& append, std::string& error) {
            if (value >= initialized_.size()) {
                error = "certified array append destination is outside its frame";
                return false;
            }
            const auto* at = range(value, error);
            if (!at || !writable(value, error)) return false;
            if (at->shape != shape || shape >= owner_->layouts().size() ||
                owner_->layouts()[shape].words != 1 || at->offset >= components_.size()) {
                error = "certified array append destination differs from its checked shape";
                return false;
            }
            if (!append()) return false;
            components_[at->offset] = payload;
            mark_initialized(value);
            mutated();
            return true;
        }
        bool publish_admitted(std::uint32_t value,const ValueRange& at,
            std::span<const std::uint64_t> words,const ComponentAdmittedExecutionKey&,std::string& error) {
            return publish_validated(value,at,words,error);
        }
        bool publish_validated(std::uint32_t value,const ValueRange& at,
            std::span<const std::uint64_t> words,std::string& error) {
            if(value>=initialized_.size() || at.shape==UINT32_MAX){
                error="component admitted destination has an invalid checked slot";
                return false;
            }
            if(!cells_.empty() && cells_[value].payload){
                error="component admitted destination requires its canonical cell owner";
                return false;
            }
            if(has_live_binding(value)){
                error="component admitted destination requires its canonical cell owner";
                return false;
            }
            const auto count=owner_->layouts()[at.shape].words;
            if(words.size()!=count){error="component admitted publication size differs from its destination shape";return false;}
            // The checked shape and publication certificate establish the
            // managed-edge invariant. Internal frame publication may copy the
            // frozen words directly; recursive ownership validation belongs at
            // external decode and heap publication boundaries.
            if(!writable(value,error,false))return false;
            if(!words.empty())std::memmove(components_.data()+at.offset,words.data(),words.size_bytes());
            mark_initialized(value);mutated();return true;
        }
    public:
        bool scalar(std::uint32_t value,std::uint64_t& output,std::string& error) const {
            const auto* at=range(value,error);if(!at)return false;
            if(!is_initialized(value) || owner_->layouts()[at->shape].words!=1){
                error="execution scalar requires an initialized one-word value";return false;
            }
            output=value_words(value,*at)[0];return true;
        }
        bool scalar_admitted(std::uint32_t value,const ValueRange& at,
            std::uint64_t& output,std::string& error) const {
            const auto binding = bindings_.empty() ? UINT32_MAX : layout_->binding_index(value);
            return scalar_admitted(value,at,binding,output,error);
        }
        bool scalar_admitted(std::uint32_t value,const ValueRange& at,
            std::uint32_t binding,std::uint64_t& output,std::string& error) const {
            if(value>=initialized_.size() || at.shape==UINT32_MAX){error="execution scalar has an invalid checked slot";return false;}
            if(!cells_.empty() && cells_[value].payload){error="execution scalar requires its canonical cell owner";return false;}
            if(binding!=UINT32_MAX && !bindings_.empty() && bindings_[binding]){error="execution scalar requires its canonical cell owner";return false;}
            if(!is_initialized(value) || owner_->layouts()[at.shape].words!=1){error="execution scalar requires an initialized one-word value";return false;}
            output=value_words(value,at)[0];return true;
        }
        bool scalar_admitted(const NativeValueSlot& slot,std::uint64_t& output,
            std::string& error) const {
            if(slot.value>=initialized_.size() || slot.shape==UINT32_MAX ||
               !slot.scalar || slot.words!=1){error="execution scalar has an invalid frozen slot";return false;}
            if(!cells_.empty() && cells_[slot.value].payload){error="execution scalar requires its canonical cell owner";return false;}
            if(slot.binding!=UINT32_MAX && !bindings_.empty() && bindings_[slot.binding]){error="execution scalar requires its canonical cell owner";return false;}
            if(!is_initialized(slot.value)){error="execution scalar requires an initialized one-word value";return false;}
            output=value_words(slot.value,layout_->ranges().values[slot.value])[0];return true;
        }
        bool initialized(std::uint32_t value,std::string& error) const {
            if(!range(value,error))return false;
            if(!is_initialized(value)){error="execution return value is uninitialized";return false;}
            return true;
        }
        bool publish_scalar(std::uint32_t value,std::uint64_t word,std::string& error) {
            const auto* at=range(value,error);if(!at)return false;
            const auto& layout=owner_->layouts()[at->shape];
            if(layout.kind!=ValueLayoutKind::Scalar || layout.words!=1){error="execution scalar producer has a non-scalar destination";return false;}
            if(owner_->graph().nodes()[at->shape].kind==IR_TYPE_I1 && word>1){error="component Bool payload is invalid";return false;}
            if(!writable(value,error,false))return false;
            components_[at->offset]=word;mark_initialized(value);mutated();return true;
        }
        bool publish_scalar_admitted(std::uint32_t value,const ValueRange& at,
            std::uint64_t word,std::string& error) {
            const auto binding = bindings_.empty() ? UINT32_MAX : layout_->binding_index(value);
            return publish_scalar_admitted(value,at,binding,word,error);
        }
        bool publish_scalar_admitted(std::uint32_t value,const ValueRange& at,
            std::uint32_t binding,std::uint64_t word,std::string& error) {
            if(value>=initialized_.size() || at.shape==UINT32_MAX){error="execution scalar producer has an invalid checked slot";return false;}
            if(!cells_.empty() && cells_[value].payload){error="execution scalar producer requires its canonical cell owner";return false;}
            if(binding!=UINT32_MAX && !bindings_.empty() && bindings_[binding]){error="execution scalar producer requires its canonical cell owner";return false;}
            const auto& shape=owner_->layouts()[at.shape];
            if(shape.kind!=ValueLayoutKind::Scalar || shape.words!=1){error="execution scalar producer has a non-scalar destination";return false;}
            if(owner_->graph().nodes()[at.shape].kind==IR_TYPE_I1 && word>1){error="component Bool payload is invalid";return false;}
            if(!writable(value,error,false))return false;
            components_[at.offset]=word;mark_initialized(value);mutated();return true;
        }
        bool publish_scalar_admitted(const NativeValueSlot& slot,std::uint64_t word,
            std::string& error) {
            if(slot.value>=initialized_.size() || slot.shape==UINT32_MAX ||
               !slot.scalar || slot.words!=1){error="execution scalar producer has an invalid frozen slot";return false;}
            if(!cells_.empty() && cells_[slot.value].payload){error="execution scalar producer requires its canonical cell owner";return false;}
            if(slot.binding!=UINT32_MAX && !bindings_.empty() && bindings_[slot.binding]){error="execution scalar producer requires its canonical cell owner";return false;}
            if(slot.boolean && word>1){error="component Bool payload is invalid";return false;}
            if(!writable(slot.value,error,false))return false;
            components_[slot.offset]=word;mark_initialized(slot.value);mutated();return true;
        }
        bool publish_reference(std::uint32_t value,std::uint64_t word,std::string& error) {
            const auto* at=range(value,error);if(!at)return false;
            const std::uint64_t words[]{word};
            if(!walk(at->shape,words,[&](std::uint32_t shape,IRTypeKind,VjValue ref){
                return references_->validate(references_->context.get(),*owner_,shape,ref,error);
            },error))return false;
            if(!writable(value,error,false))return false;
            components_[at->offset]=word;mark_initialized(value);mutated();return true;
        }
        bool publish_interface_method_reference(std::uint32_t value,std::uint32_t target_shape,
            std::uint64_t target,std::string& error) {
            const auto* at=range(value,error);if(!at)return false;
            if(at->shape>=owner_->graph().nodes().size() ||
               owner_->graph().nodes()[at->shape].kind!=IR_TYPE_FUNCTION ||
               owner_->layouts()[at->shape].kind!=ValueLayoutKind::Reference ||
               owner_->layouts()[at->shape].words!=1 ||
               target_shape>=owner_->graph().nodes().size() ||
               owner_->graph().nodes()[target_shape].kind!=IR_TYPE_FUNCTION ||
               target>UINT32_MAX){
                error="interface method reference has an invalid checked destination or target";
                return false;
            }
            if(!references_->validate(references_->context.get(),*owner_,target_shape,
                VjValue{VJ_VALUE_FUNCTION_ID,references_->value_arena,target},error))return false;
            if(!writable(value,error,false))return false;
            components_[at->offset]=target;mark_initialized(value);mutated();return true;
        }
        bool copy(std::uint32_t destination,std::uint32_t source,std::string& error) {
            return with_value(source,[&](const auto& input){return publish(destination,input,error);},error);
        }
        bool copy_admitted(std::uint32_t destination,const ValueRange& destination_range,
            std::uint32_t source,const ValueRange& source_range,std::string& error) {
            const auto destination_binding = bindings_.empty() ? UINT32_MAX : layout_->binding_index(destination);
            const auto source_binding = bindings_.empty() ? UINT32_MAX : layout_->binding_index(source);
            return copy_admitted(destination,destination_range,destination_binding,
                source,source_range,source_binding,error);
        }
        bool copy_admitted(std::uint32_t destination,const ValueRange& destination_range,
            std::uint32_t destination_binding,std::uint32_t source,const ValueRange& source_range,
            std::uint32_t source_binding,std::string& error) {
            if(destination>=initialized_.size() || source>=initialized_.size() ||
                destination_range.shape==UINT32_MAX || source_range.shape==UINT32_MAX ||
                !is_initialized(source) || (!cells_.empty() && cells_[source].payload) ||
                (!cells_.empty() && cells_[destination].payload)){
                error="admitted component copy has an invalid checked slot";return false;
            }
            if((source_binding!=UINT32_MAX && !bindings_.empty() && bindings_[source_binding]) ||
                (destination_binding!=UINT32_MAX && !bindings_.empty() && bindings_[destination_binding])){
                error="admitted component copy requires canonical cell owners";return false;
            }
            const auto words=owner_->layouts()[source_range.shape].words;
            if(words!=owner_->layouts()[destination_range.shape].words ||
                !owner_->graph().structurally_equivalent(source_range.shape,destination_range.shape)){
                error="admitted component copy differs from its checked shape";return false;
            }
            const auto source_words=value_words(source,source_range);
            if(source_words.size()!=words){error="admitted component copy source range is invalid";return false;}
            if(!writable(destination,error,false))return false;
            if(words)std::memmove(components_.data()+destination_range.offset,source_words.data(),words*sizeof(std::uint64_t));
            mark_initialized(destination);mutated();return true;
        }
        bool copy_admitted(const NativeValueSlot& destination,const NativeValueSlot& source,
            std::string& error) {
            if(destination.value>=initialized_.size() || source.value>=initialized_.size() ||
                destination.shape==UINT32_MAX || source.shape==UINT32_MAX ||
                !is_initialized(source.value) ||
                (!cells_.empty() && cells_[source.value].payload) ||
                (!cells_.empty() && cells_[destination.value].payload)){
                error="admitted component copy has an invalid frozen slot";return false;
            }
            if((source.binding!=UINT32_MAX && !bindings_.empty() && bindings_[source.binding]) ||
                (destination.binding!=UINT32_MAX && !bindings_.empty() && bindings_[destination.binding])){
                error="admitted component copy requires canonical cell owners";return false;
            }
            if(source.words!=destination.words ||
                !owner_->graph().structurally_equivalent(source.shape,destination.shape)){
                error="admitted component copy differs from its checked shape";return false;
            }
            const auto source_words=value_words(source.value,layout_->ranges().values[source.value]);
            if(source_words.size()!=source.words){error="admitted component copy source range is invalid";return false;}
            if(!writable(destination.value,error,false))return false;
            if(source.words)std::memmove(components_.data()+destination.offset,source_words.data(),source.words*sizeof(std::uint64_t));
            mark_initialized(destination.value);mutated();return true;
        }
        // Record composition consumes canonical borrows from this exact frame.
        // Every field is already complete and reference-validated, so walking
        // the newly assembled record again would repeat the same recursive
        // checks without adding an ownership guarantee.
        template<class Sources>
        bool publish_record_build(std::uint32_t destination,
            const Sources& sources,std::string& error) {
            const auto* at=range(destination,error);if(!at)return false;
            if(!writable(destination,error))return false;
            const auto& layout=owner_->layouts()[at->shape];const auto& node=owner_->graph().nodes()[at->shape];
            if(layout.kind!=ValueLayoutKind::Record || sources.size()!=node.children.size()){
                error="canonical record publication has the wrong destination or field count";return false;
            }
            std::fill(staging_.begin()+at->offset,staging_.begin()+at->offset+layout.words,0);
            for(std::size_t index=0;index<sources.size();++index){
                bool accepted=false;
                if(!with_value(sources[index].value,[&](const auto& input){
                    const auto child=node.children[index];
                    if(!owner_->graph().equivalent(input.shape_,child) ||
                        input.words_.size()!=owner_->layouts()[child].words){error="canonical record field shape differs";return false;}
                    std::copy(input.words_.begin(),input.words_.end(),staging_.begin()+at->offset+layout.child_offsets[index]);
                    accepted=true;return true;
                },error))return false;
                if(!accepted)return false;
            }
            if(!walk(at->shape,std::span<const std::uint64_t>(staging_).subspan(at->offset,layout.words),
                [&](std::uint32_t shape,IRTypeKind,VjValue value){
                    return references_->validate(references_->context.get(),*owner_,shape,value,error);
                },error))return false;
            std::copy_n(staging_.begin()+at->offset,layout.words,components_.begin()+at->offset);
            mark_initialized(destination);mutated();return true;
        }
        bool publish_record_update(std::uint32_t destination,std::uint32_t source,
            std::uint32_t field,std::uint32_t replacement,std::string& error) {
            const auto* at=range(destination,error);if(!at)return false;
            if(!writable(destination,error))return false;
            const auto& layout=owner_->layouts()[at->shape];const auto& node=owner_->graph().nodes()[at->shape];
            if(layout.kind!=ValueLayoutKind::Record || field>=node.children.size()){
                error="canonical record update has an invalid destination or field";return false;
            }
            bool copied=false;
            if(!with_value(source,[&](const auto& input){
                if(!owner_->graph().equivalent(input.shape_,at->shape) ||
                    input.words_.size()!=layout.words){error="canonical record update source shape differs";return false;}
                std::copy(input.words_.begin(),input.words_.end(),staging_.begin()+at->offset);
                copied=true;return true;
            },error) || !copied)return false;
            bool replaced=false;
            if(!with_value(replacement,[&](const auto& input){
                const auto child=node.children[field];
                if(!owner_->graph().equivalent(input.shape_,child) ||
                    input.words_.size()!=owner_->layouts()[child].words){error="canonical record update field shape differs";return false;}
                std::copy(input.words_.begin(),input.words_.end(),staging_.begin()+at->offset+layout.child_offsets[field]);
                replaced=true;return true;
            },error) || !replaced)return false;
            std::copy_n(staging_.begin()+at->offset,layout.words,components_.begin()+at->offset);
            mark_initialized(destination);mutated();return true;
        }
        bool parallel(std::span<const ComponentTransfer> transfers,std::string& error) {
            if(!transfer_payload(transfers,error))return false;
            mutated();return true;
        }
        bool parallel_admitted(std::span<const ComponentTransfer> transfers,
            const ComponentAdmittedExecutionKey& key,std::string& error) {
            if(!transfer_payload_admitted(transfers,key,error))return false;
            mutated();return true;
        }
    };
} // namespace vj::engine::cpp
