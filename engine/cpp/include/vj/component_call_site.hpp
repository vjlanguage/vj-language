#pragma once

#include "vj/component_frame_layout.hpp"
#include "vj/component_transfer.hpp"

namespace vj::engine::cpp {

// One target map per admitted function, shared by all direct/indirect callers.
class ComponentCallTarget final {
    friend class ComponentJobFrames;
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    std::shared_ptr<const ComponentFrameLayout> frame_;
    std::uint32_t signature_, result_shape_, completion_shape_;
    bool asynchronous_ = false;
    CandidateVector<ComponentParameter> parameters_;
    ComponentCallTarget() = default;
    static std::shared_ptr<ComponentCallTarget> create_owner(
        const std::shared_ptr<ComponentCandidateMemory>& memory) {
        if (!memory) return std::shared_ptr<ComponentCallTarget>(new ComponentCallTarget());
        void* storage = memory->allocate(sizeof(ComponentCallTarget), alignof(ComponentCallTarget));
        ComponentCallTarget* target = nullptr;
        try { target = ::new (storage) ComponentCallTarget(); }
        catch (...) {
            memory->deallocate(storage, sizeof(ComponentCallTarget), alignof(ComponentCallTarget));
            throw;
        }
        const auto destroy = [memory](const ComponentCallTarget* value) noexcept {
            auto* mutable_value = const_cast<ComponentCallTarget*>(value);
            mutable_value->~ComponentCallTarget();
            memory->deallocate(mutable_value, sizeof(ComponentCallTarget), alignof(ComponentCallTarget));
        };
        return std::shared_ptr<ComponentCallTarget>(target, destroy,
            ComponentCandidateAllocator<std::byte>{memory});
    }
public:
    bool asynchronous() const noexcept { return asynchronous_; }
    const auto& frame() const noexcept { return frame_; }
    std::uint32_t signature() const noexcept { return signature_; }
    std::uint32_t result_shape() const noexcept { return result_shape_; }
    std::uint32_t completion_shape() const noexcept { return completion_shape_; }
    const auto& parameters() const noexcept { return parameters_; }
    static std::shared_ptr<const ComponentCallTarget> freeze(
        std::shared_ptr<const ComponentFrameLayout> frame, std::uint32_t signature_word,
        std::span<const ComponentParameter> parameters, std::string& error,
        std::optional<std::uint32_t> async_completion_word = {}) {
        error.clear();
        if(!frame || !signature_word || frame->owner()->graph().identity(signature_word-1)!=std::optional(signature_word)){
            error="call target requires its canonical frame and signature";return {};
        }
        const auto& graph=frame->owner()->graph();const auto& signature=graph.nodes()[signature_word-1];
        if(signature.kind!=IR_TYPE_FUNCTION || signature.children.empty() ||
            (signature.variadic && (signature.children.size() < 2 ||
                signature.children.back() >= graph.nodes().size() ||
                graph.nodes()[signature.children.back()].kind != IR_TYPE_ANY))){
            error="call target requires a complete callable shape";return {};
        }
        const auto memory = frame->candidate_memory();
        auto target=create_owner(memory);
        target->frame_=std::move(frame);target->signature_=signature_word;target->result_shape_=signature.children[0];
        target->completion_shape_=target->result_shape_;
        if(async_completion_word){
            const auto result=target->result_shape_;
            if(!*async_completion_word || graph.identity(*async_completion_word-1)!=async_completion_word ||
                graph.nodes()[result].kind!=IR_TYPE_TASK || graph.identity(graph.nodes()[result].children[0])!=async_completion_word){
                error="async target Task differs from its body completion";return {};
            }
            target->asynchronous_=true;target->completion_shape_=*async_completion_word-1;
        }
        CandidateVector<std::uint8_t> bound(signature.children.size()-1, 0,
            ComponentCandidateAllocator<std::uint8_t>{memory});
        CandidateVector<std::uint8_t> destinations(target->frame_->ranges().values.size(), 0,
            ComponentCandidateAllocator<std::uint8_t>{memory});
        for(const auto parameter:parameters){
            const auto& ranges=target->frame_->ranges().values;
            if(parameter.argument>=bound.size() || parameter.destination>=ranges.size() ||
                ranges[parameter.destination].shape==UINT32_MAX || destinations[parameter.destination] ||
                graph.identity(ranges[parameter.destination].shape)!=graph.identity(signature.children[parameter.argument+1])){
                error="call target formal range is invalid or duplicated";return {};
            }
            bound[parameter.argument]=1;destinations[parameter.destination]=1;
        }
        if(std::any_of(bound.begin(),bound.end(),[](auto v){return !v;})){error="call target has an unbound formal";return {};}
        CandidateVector<ComponentParameter> admitted_parameters{
            ComponentCandidateAllocator<ComponentParameter>{memory}};
        admitted_parameters.assign(parameters.begin(),parameters.end());
        target->parameters_ = std::move(admitted_parameters);
        return target;
    }
};

// One caller map per checked call. Indirect dispatch joins it to a retained
// target map without constructing a caller-by-target metadata matrix.
class ComponentCallSite final {
    friend class ComponentJobFrames;
    friend class ComponentJobScheduler;
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    std::shared_ptr<const ComponentFrameLayout> caller_;
    std::shared_ptr<const ComponentCallTarget> target_;
    CandidateVector<std::uint32_t> arguments_;
    std::uint32_t signature_ = 0, result_shape_ = 0;
    std::optional<std::uint32_t> receiver_;
    std::optional<std::uint32_t> interface_receiver_;
    std::uint32_t interface_method_index_ = UINT32_MAX;
    // Semantic publication intentionally leaves the callee target object
    // unmaterialized. Keep the checked async calling convention on the site
    // itself so dispatch does not mistake an async edge for a synchronous
    // managed call merely because its target plan is lazy.
    bool asynchronous_ = false;
    ComponentCallSite() = default;
    static std::shared_ptr<ComponentCallSite> create_owner(
        const std::shared_ptr<ComponentCandidateMemory>& memory) {
        if (!memory) return std::shared_ptr<ComponentCallSite>(new ComponentCallSite());
        void* storage = memory->allocate(sizeof(ComponentCallSite), alignof(ComponentCallSite));
        ComponentCallSite* site = nullptr;
        try { site = ::new (storage) ComponentCallSite(); }
        catch (...) {
            memory->deallocate(storage, sizeof(ComponentCallSite), alignof(ComponentCallSite));
            throw;
        }
        const auto destroy = [memory](const ComponentCallSite* value) noexcept {
            auto* mutable_value = const_cast<ComponentCallSite*>(value);
            mutable_value->~ComponentCallSite();
            memory->deallocate(mutable_value, sizeof(ComponentCallSite), alignof(ComponentCallSite));
        };
        return std::shared_ptr<ComponentCallSite>(site, destroy,
            ComponentCandidateAllocator<std::byte>{memory});
    }
public:
    bool asynchronous() const noexcept { return asynchronous_ || (target_ && target_->asynchronous()); }
    const auto& target() const noexcept { return target_; }
    std::uint32_t result_shape() const noexcept { return result_shape_; }
    std::uint32_t signature() const noexcept { return signature_; }
    std::size_t argument_count() const noexcept { return arguments_.size(); }
    static std::shared_ptr<const ComponentCallSite> restore_unbound_authenticated(
        std::shared_ptr<const ComponentFrameLayout> caller,
        std::uint32_t signature_word, std::span<const std::uint32_t> arguments,
        std::optional<std::uint32_t> receiver, std::string& error,
        std::optional<std::uint32_t> interface_receiver = {},
        std::uint32_t interface_method_index = UINT32_MAX) {
        error.clear();
        if (!caller || !signature_word ||
            caller->owner()->graph().identity(signature_word - 1) != std::optional(signature_word)) {
            error = "authenticated indirect call site signature is invalid";
            return {};
        }
        const auto& node = caller->owner()->graph().nodes()[signature_word - 1];
        if (node.kind != IR_TYPE_FUNCTION || node.children.size() != arguments.size() + 1 ||
            (node.variadic && (node.children.size() < 2 ||
                node.children.back() >= caller->owner()->graph().nodes().size() ||
                caller->owner()->graph().nodes()[node.children.back()].kind != IR_TYPE_ANY))) {
            error = "authenticated indirect call site shape is invalid";
            return {};
        }
        if (interface_receiver && (interface_method_index == UINT32_MAX ||
            *interface_receiver >= caller->ranges().values.size() ||
            caller->ranges().values[*interface_receiver].shape == UINT32_MAX ||
            caller->ranges().values[*interface_receiver].shape >= caller->owner()->graph().nodes().size() ||
            caller->owner()->graph().nodes()[caller->ranges().values[*interface_receiver].shape].kind != IR_TYPE_PTR ||
            !checked_type_node_is_interface_nominal(
                caller->owner()->graph().nodes()[caller->ranges().values[*interface_receiver].shape]) ||
            caller->owner()->layouts()[caller->ranges().values[*interface_receiver].shape].words != 1)) {
            error = "authenticated interface call site has an invalid receiver or method index";
            return {};
        }
        const auto memory = caller->candidate_memory();
        auto site = create_owner(memory);
        site->caller_ = std::move(caller);
        site->signature_ = signature_word;
        site->result_shape_ = node.children[0];
        site->receiver_ = receiver;
        site->interface_receiver_ = interface_receiver;
        site->interface_method_index_ = interface_method_index;
        CandidateVector<std::uint32_t> admitted_arguments{
            ComponentCandidateAllocator<std::uint32_t>{memory}};
        admitted_arguments.assign(arguments.begin(), arguments.end());
        site->arguments_ = std::move(admitted_arguments);
        return site;
    }
    static std::shared_ptr<const ComponentCallSite> freeze_caller(
        std::shared_ptr<const ComponentFrameLayout> caller, std::uint32_t signature_word,
        std::span<const std::uint32_t> arguments, std::optional<std::uint32_t> receiver,
        std::string& error, std::shared_ptr<const ComponentCallTarget> target = {},
        bool asynchronous = false, std::optional<std::uint32_t> interface_receiver = {},
        std::uint32_t interface_method_index = UINT32_MAX) {
        error.clear();
        if(!caller || !signature_word || caller->owner()->graph().identity(signature_word-1)!=std::optional(signature_word)){
            error="call site signature is not canonical";return {};
        }
        const auto& owner=*caller->owner();const auto& signature=owner.graph().nodes()[signature_word-1];
        if(signature.kind!=IR_TYPE_FUNCTION || signature.children.size()!=arguments.size()+1 ||
            (signature.variadic && (signature.children.size() < 2 ||
                signature.children.back() >= owner.graph().nodes().size() ||
                owner.graph().nodes()[signature.children.back()].kind != IR_TYPE_ANY))){
            error="call site argument count or signature is invalid";return {};
        }
        const auto matches=[&](std::uint32_t value,std::uint32_t expected){
            const auto& ranges=caller->ranges().values;
            return value<ranges.size() && ranges[value].shape!=UINT32_MAX &&
                (owner.graph().structurally_equivalent(ranges[value].shape, expected) ||
                 owner.graph().relocatable_equivalent(ranges[value].shape, expected));
        };
        for(std::size_t i=0;i<arguments.size();++i)if(!matches(arguments[i],signature.children[i+1])){
            error="call site argument differs from its exact formal shape";return {};
        }
        if (interface_receiver) {
            const auto& ranges = caller->ranges().values;
            if (interface_method_index == UINT32_MAX || *interface_receiver >= ranges.size() ||
                ranges[*interface_receiver].shape == UINT32_MAX ||
                ranges[*interface_receiver].shape >= owner.graph().nodes().size() ||
                owner.graph().nodes()[ranges[*interface_receiver].shape].kind != IR_TYPE_PTR ||
                !checked_type_node_is_interface_nominal(owner.graph().nodes()[ranges[*interface_receiver].shape]) ||
                owner.layouts()[ranges[*interface_receiver].shape].words != 1) {
                error = "call site interface receiver differs from its checked interface shape";
                return {};
            }
        }
        const auto result=signature.children[0];
        if(receiver && (owner.graph().nodes()[result].kind==IR_TYPE_VOID || !matches(*receiver,result))){
            error="call site receiver differs from its exact result shape";return {};
        }
        if(target && (target->frame()->owner().get()!=caller->owner().get() || target->signature()!=signature_word)){
            error="call site target differs from its shape owner or signature";return {};
        }
        const auto memory = caller->candidate_memory();
        auto site=create_owner(memory);
        site->caller_=std::move(caller);site->target_=std::move(target);site->signature_=signature_word;
        site->result_shape_=result;site->receiver_=receiver;site->asynchronous_=asynchronous;
        site->interface_receiver_=interface_receiver;
        site->interface_method_index_=interface_method_index;
        CandidateVector<std::uint32_t> admitted_arguments{
            ComponentCandidateAllocator<std::uint32_t>{memory}};
        admitted_arguments.assign(arguments.begin(),arguments.end());
        site->arguments_ = std::move(admitted_arguments);
        return site;
    }
    static std::shared_ptr<const ComponentCallSite> freeze(
        std::shared_ptr<const ComponentFrameLayout> caller,std::shared_ptr<const ComponentFrameLayout> callee,
        std::uint32_t signature,std::span<const std::uint32_t> arguments,std::span<const ComponentParameter> parameters,
        std::optional<std::uint32_t> receiver,std::string& error,std::optional<std::uint32_t> async_completion={}){
        auto target=ComponentCallTarget::freeze(std::move(callee),signature,parameters,error,async_completion);if(!target)return {};
        return freeze_caller(std::move(caller),signature,arguments,receiver,error,std::move(target));
    }
};

} // namespace vj::engine::cpp
