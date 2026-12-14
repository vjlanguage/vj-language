#pragma once

#include "vj/component_heap.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/component_string_contract.hpp"
#include "vj/string_unicode.hpp"
#include "vj/template_float_format.hpp"
#include <array>
#include <bit>
#include <charconv>

namespace vj::engine::cpp {

// Noncollecting typed string operations. Inputs remain rooted by the activation;
// only heap-issued views may bypass repeated whole-input UTF-8 validation.
class ComponentString final : public ComponentStringContract {
    friend class ComponentHostExecutor;
    friend class ComponentJobOperations;
public:
    // A successful word must be rooted by the caller before the next safepoint.
    // Evaluation never collects; failures leave the caller's word unchanged.
    static bool execute(ComponentHeap& heap,VJCompilerHostIdentity identity,std::span<const std::span<const std::uint64_t>> arguments,
        std::uint32_t result_word,std::uint64_t& output,const ComponentReferenceOwner& references,std::string& error){
        try {
        if(!heap.belongs_to(references)){error="String evaluation requires its exact bound heap authority";return false;}
        error.clear();const auto* contract=vj_compiler_host_contract(identity);
        if(!supports(identity) || !contract || arguments.size()!=contract->arity || arguments.size()>3){error="typed String operation has an invalid identity/arity";return false;}
        if(!validate_result(*heap.shapes(),identity,result_word,error))return false;
        for(const auto argument:arguments)if(argument.size()!=1){error="String operand is not a scalar/reference word";return false;}
        return compute(heap,identity,arguments,result_word,output,error);
        }catch(const std::bad_alloc&){error="String operation allocation failed";return false;}
    }
    static bool validate_result(const CheckedValueLayouts& shapes,VJCompilerHostIdentity identity,
        std::uint32_t result_word,std::string& error){
        const auto* contract=vj_compiler_host_contract(identity);
        if(!contract || !supports(identity)){error="String result has no implemented contract";return false;}
        const auto& graph=shapes.graph();
        if(!result_word || graph.identity(result_word-1)!=std::optional(result_word)){error="String result type word is not canonical";return false;}
        const auto& result=graph.nodes()[result_word-1];
        const bool result_matches=contract->result==VJCompilerHostType::Bool ? result.kind==IR_TYPE_I1 :
            contract->result==VJCompilerHostType::Int ? result.kind==IR_TYPE_I64 :
            contract->result==VJCompilerHostType::String ? result.kind==IR_TYPE_STRING :
            contract->result==VJCompilerHostType::StringArray && result.kind==IR_TYPE_ARRAY && result.children.size()==1 &&
                graph.nodes()[result.children[0]].kind==IR_TYPE_STRING;
        if(!result_matches){error="String result category differs from its compiler contract";return false;}
        return true;
    }
    struct PlanFacts {
        const VJCompilerHostContract* contract = nullptr;
        std::optional<std::uint32_t> signature;
        std::uint32_t result = 0;
        std::array<std::uint32_t, 3> parameters{};
    };
    // Derive source-independent contract facts once per host identity. The
    // operation-specific validator below still checks exact frame ownership
    // and operand/result identities for every plan.
    static std::optional<PlanFacts> facts(const CheckedComponentProgram& program,
        VJCompilerHostIdentity identity, std::string& error) {
        error.clear();
        PlanFacts result;
        result.contract = vj_compiler_host_contract(identity);
        if (!result.contract || !supports(identity) || result.contract->arity > 3 ||
            result.contract->parameters.size() != result.contract->arity) {
            error = "String plan has no exact admitted operation contract";
            return {};
        }
        const auto& graph = program.shapes()->graph();
        const auto category = [&](std::uint32_t shape, VJCompilerHostType type) {
            if (shape >= graph.nodes().size()) return false;
            const auto& node = graph.nodes()[shape];
            return type == VJCompilerHostType::String ? node.kind == IR_TYPE_STRING :
                type == VJCompilerHostType::Int ? node.kind == IR_TYPE_I64 :
                type == VJCompilerHostType::Float ? node.kind == IR_TYPE_F64 :
                type == VJCompilerHostType::Bool ? node.kind == IR_TYPE_I1 :
                type == VJCompilerHostType::Any ? node.kind == IR_TYPE_ANY :
                type == VJCompilerHostType::StringArray && node.kind == IR_TYPE_ARRAY &&
                    node.children.size() == 1 && graph.nodes()[node.children[0]].kind == IR_TYPE_STRING;
        };
        const auto primitive = [&](VJCompilerHostType type) -> std::optional<std::uint32_t> {
            for (std::uint32_t i = 0; i < graph.nodes().size(); ++i)
                if (category(i, type)) return graph.identity(i);
            return {};
        };
        result.signature = program.source()->host_signature({result.contract->module,
            static_cast<unsigned>(result.contract->identity)});
        if (!result.signature && result.contract->publication == VJCompilerHostPublication::SourceIntrinsic) {
            error = "String plan lacks its declared source signature";
            return {};
        }
        if (result.signature) {
            const auto& node = graph.nodes()[*result.signature];
            if (node.kind != IR_TYPE_FUNCTION || node.children.size() != result.contract->arity + 1) {
                error = "String plan signature arity differs";
                return {};
            }
            result.result = graph.identity(node.children[0]).value_or(0);
            for (std::size_t i = 0; i < result.contract->arity; ++i)
                result.parameters[i] = graph.identity(node.children[i + 1]).value_or(0);
        } else {
            result.result = primitive(result.contract->result).value_or(0);
            for (std::size_t i = 0; i < result.contract->arity; ++i)
                result.parameters[i] = primitive(result.contract->parameters.begin()[i]).value_or(0);
        }
        if (!result.result) {
            error = "String plan result has no canonical contract shape";
            return {};
        }
        return result;
    }
    static bool validate_plan(const CheckedComponentProgram& program,const ComponentOperationPlan& plan,
        std::string& error, std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}) {
        if(!owner)owner=program.function_plan(plan.function(),error);
        if(!owner)return false;
        const auto cached = facts(program, plan.string_identity(), error);
        return cached && validate_plan(program, plan, *cached, *owner, error);
    }
    static bool validate_plan(const CheckedComponentProgram& program,const ComponentOperationPlan& plan,
        const PlanFacts& facts,const CheckedComponentProgram::FunctionPlan& function, std::string& error){
        const auto* contract=facts.contract;
        if(plan.kind()!=ComponentOperationPlan::Kind::String || !contract ||
            plan.function()>=program.functions().size() || plan.instruction()>=function.operations.size() ||
            &function.operations[plan.instruction()]!=&plan || plan.operands().size()!=contract->arity){error="String plan has no exact admitted operation contract";return false;}
        const auto& shapes=*program.shapes();const auto& graph=shapes.graph();
        if(!function.frame || function.frame->owner().get()!=program.shapes().get() ||
            plan.frame()!=function.frame.get() || plan.module()!=contract->module){
            error="String plan differs from its bound module or frame";return false;
        }
        const auto category=[&](std::uint32_t shape,VJCompilerHostType type){const auto& node=graph.nodes()[shape];
            return type==VJCompilerHostType::String?node.kind==IR_TYPE_STRING:type==VJCompilerHostType::Int?node.kind==IR_TYPE_I64:type==VJCompilerHostType::Float?node.kind==IR_TYPE_F64:
                type==VJCompilerHostType::Bool?node.kind==IR_TYPE_I1:type==VJCompilerHostType::Any?node.kind==IR_TYPE_ANY:type==VJCompilerHostType::StringArray && node.kind==IR_TYPE_ARRAY && node.children.size()==1 && graph.nodes()[node.children[0]].kind==IR_TYPE_STRING;
        };
        if(graph.identity(plan.result_shape()) != facts.result ||
            !validate_result(shapes,plan.string_identity(),facts.result,error)){
            if(error.empty())error="String plan result differs from its exact signature";return false;
        }
        for(std::size_t i=0;i<plan.operands().size();++i){const auto shape=function.frame->ranges().values[plan.operands()[i].value].shape;
            const auto expected=facts.parameters[i];
            if(!expected || graph.identity(shape)!=expected || !category(shape,contract->parameters.begin()[i]) || shapes.layouts()[shape].words!=1){error="String plan operand differs from its exact scalar signature";return false;}
        }return true;
    }
private:
    static bool unchanged_ascii_lowercase(std::string_view text) noexcept {
        for (const unsigned char byte : text)
            if (byte >= 0x80 || (byte >= 'A' && byte <= 'Z')) return false;
        return true;
    }
    template<class Consumer>
    static bool each_split_part(const ComponentHeap::StringView& input,std::string_view delimiter,Consumer&& consume){
        if(delimiter.empty())return input.each_scalar(consume);
        const auto text=input.text();std::size_t at=0;
        for(;;){const auto found=text.find(delimiter,at);if(found==std::string_view::npos)break;
            if(!consume(text.substr(at,found-at)))return false;at=found+delimiter.size();}
        return consume(text.substr(at));
    }
    // Trusted admitted operands only. This inspection publishes nothing and
    // retains no view, so the job may release its borrow before collection.
    static std::optional<std::size_t> allocation_entries(ComponentHeap& heap,VJCompilerHostIdentity identity,
        std::span<const std::span<const std::uint64_t>> arguments,std::uint32_t result_word,std::string& error){
        if(!allocates(identity))return 0;
        if(identity==VJCompilerHostIdentity::StringHostToLower){
            if(arguments.size()!=1 || arguments[0].size()!=1){error="String lowercase requires one String";return {};}
            const auto input=heap.string_info({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[0][0]},error);
            if(!input)return {};
            return unchanged_ascii_lowercase(input->text())?0:1;
        }
        // Concat-parts borrows the existing array elements and publishes only
        // the final joined String; its temporary views/vector do not consume
        // managed heap entries.
        if(identity!=VJCompilerHostIdentity::StringHostSplit)return 1;
        const auto input=heap.string_info({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[0][0]},error);if(!input)return {};
        const auto delimiter=heap.string_info({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[1][0]},error);if(!delimiter)return {};
        std::size_t parts=0;
        if(!each_split_part(*input,delimiter->text(),[&](std::string_view){
            if(parts==SIZE_MAX-1){error="String split entry count overflows";return false;}++parts;return true;
        }))return {};
        if(!heap.array_component_count(result_word,parts,error))return {};
        return parts+1;
    }
    // Only the exact host owner may invoke this after immutable binding
    // validation. Dynamic heap-issued views and indices are still checked.
    static bool compute(ComponentHeap& heap,VJCompilerHostIdentity identity,
        std::span<const std::span<const std::uint64_t>> arguments,std::uint32_t result_word,
        std::uint64_t& output,std::string& error){
        auto origin = heap.allocation_origin_scope(ComponentHeap::AllocationOrigin::StringRuntime);
        try{
        using I=VJCompilerHostIdentity;
        const auto scalar=[&](std::uint64_t n){output=n;return true;};
        const auto publish=[&](std::string_view text){const auto value=heap.make_string(result_word,text,error);return value && scalar(value->payload);};
        if(identity==I::StringFloatToString){
            const auto text=format_template_float(std::bit_cast<double>(arguments[0][0]));
            if(!text){error="float formatting failed";return false;}return publish(*text);
        }
        if(identity==I::StringHostIntegerToString || identity==I::StringIntegerToString){
            std::array<char,32> buffer{};const auto converted=std::to_chars(buffer.data(),buffer.data()+buffer.size(),std::bit_cast<std::int64_t>(arguments[0][0]));
            if(converted.ec!=std::errc{}){error="integer formatting failed";return false;}return publish({buffer.data(),static_cast<std::size_t>(converted.ptr-buffer.data())});
        }
        if(identity==I::StringHostConcatParts){
            if(arguments.size()!=1 || arguments[0].size()!=1){error="String concat-parts requires one String array";return false;}
            const VjValue array{VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[0][0]};
            const auto count=heap.array_count(array,error);if(!count)return false;
            std::size_t total=0;
            std::vector<std::string_view> parts;parts.reserve(*count);
            for(std::size_t index=0;index<*count;++index){
                const auto element=heap.array_element(array,index,error);if(!element || element->size()!=1)return false;
                const auto text=heap.string_info({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),(*element)[0]},error);if(!text)return false;
                const auto part=text->text();
                if(part.size()>SIZE_MAX-total){error="String concat-parts length overflows";return false;}
                total+=part.size();parts.push_back(part);
            }
            std::string joined;joined.reserve(total);
            for(const auto part:parts)joined.append(part);
            return publish(joined);
        }
        if (identity == I::StringEqual || identity == I::StringNotEqual ||
            identity == I::StringCompare || identity == I::StringHostTrim) {
            const auto left = heap.string({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[0][0]},error);
            if (!left) return false;
            if (identity == I::StringHostTrim) {
                const auto trimmed = unicode_trim_space(*left);
                return trimmed.size() == left->size() ? scalar(arguments[0][0]) : publish(trimmed);
            }
            if (arguments[0][0] == arguments[1][0])
                return scalar(identity == I::StringEqual);
            const auto right = heap.string({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[1][0]},error);
            if (!right) return false;
            if (identity == I::StringEqual) return scalar(*left == *right);
            if (identity == I::StringNotEqual) return scalar(*left != *right);
            const auto comparison = left->compare(*right);
            return scalar(std::bit_cast<std::uint64_t>(std::int64_t(comparison < 0 ? -1 : comparison > 0 ? 1 : 0)));
        }
        std::array<std::optional<ComponentHeap::StringView>,3> views;
        // SliceScalars reads its numeric bounds directly from the argument
        // words. IndexOfFrom still needs both string views before it reads
        // the numeric start position directly.
        const auto count=(identity==I::StringHostSliceScalars || identity==I::StringScalarAtByte)?1:
            (identity==I::StringHostIndexOfFrom?2:arguments.size());
        for(std::size_t i=0;i<count;++i){views[i]=heap.string_info({VJ_VALUE_HEAP_HANDLE,heap.arena_id(),arguments[i][0]},error);if(!views[i])return false;}
        const auto text=views[0]->text();
        if (identity == I::StringHostNormalize)
            return publish(unicode_normalize(text, views[1]->text()));
        switch(identity){
        case I::StringHostByteLength:case I::StringByteLength:case I::StringHostScalarLength:{
            const auto n=identity==I::StringHostScalarLength?views[0]->scalars():text.size();
            if(n>INT64_MAX){error="String length exceeds the integer range";return false;}return scalar(n);
        }
        case I::StringHostSliceScalars:{
            const auto sliced=heap.make_string_slice(result_word,*views[0],arguments[1][0],arguments[2][0],error);
            if(!sliced)return false; output=sliced->payload; return true;
        }
        case I::StringScalarAtByte:{
            const auto item=heap.make_string_scalar_at_byte(result_word,*views[0],arguments[1][0],error);
            if(!item)return false; output=item->payload; return true;
        }
        case I::StringConcat:case I::StringHostConcat:{std::string joined(text);joined.append(views[1]->text());return publish(joined);}
        case I::StringHostToLower:
            if(unchanged_ascii_lowercase(text)){output=arguments[0][0];return true;}
            return publish(unicode_simple_case(text,false));
        case I::StringHostToUpper:return publish(unicode_simple_case(text,true));
        case I::StringHostContains:return scalar(text.find(views[1]->text())!=std::string_view::npos);
        case I::StringHostStartsWith:return scalar(text.starts_with(views[1]->text()));
        case I::StringHostEndsWith:return scalar(text.ends_with(views[1]->text()));
        case I::StringHostIndexOf:{
            const auto found=text.find(views[1]->text());if(found==std::string_view::npos)return scalar(UINT64_MAX);
            const auto index=views[0]->scalar_position(found,error);if(!index)return false;
            if(*index>INT64_MAX){error="String index exceeds the integer range";return false;}return scalar(*index);
        }
        case I::StringHostIndexOfFrom:{
            const auto start=std::bit_cast<std::int64_t>(arguments[2][0]);
            if(start<0){error="String index start is negative";return false;}
            const auto byte_start=views[0]->byte_position(static_cast<std::size_t>(start),error);
            if(!byte_start)return false;
            const auto found=text.find(views[1]->text(),*byte_start);
            if(found==std::string_view::npos)return scalar(UINT64_MAX);
            const auto index=views[0]->scalar_position(found,error);if(!index)return false;
            if(*index>INT64_MAX){error="String index exceeds the integer range";return false;}return scalar(*index);
        }
        case I::StringHostAllAsciiIn:{
            const auto allowed = views[1]->text();
            if (text.size() < 32) {
                for (const unsigned char byte : text)
                    if (byte >= 0x80 || allowed.find(static_cast<char>(byte)) == std::string_view::npos)
                        return scalar(false);
                return scalar(true);
            }
            std::array<std::uint64_t, 2> allowed_ascii{};
            for (const unsigned char byte : allowed)
                if (byte < 0x80) allowed_ascii[byte >> 6] |= std::uint64_t{1} << (byte & 63);
            for (const unsigned char byte : text)
                if (byte >= 0x80 ||
                    (allowed_ascii[byte >> 6] & (std::uint64_t{1} << (byte & 63))) == 0)
                    return scalar(false);
            return scalar(true);
        }
        case I::StringHostReplace:{
            const auto needle=views[1]->text(),replacement=views[2]->text();std::string result;std::size_t at=0;
            if(needle.empty()){
                result.append(replacement);
                if(!views[0]->each_scalar([&](std::string_view part){result.append(part);result.append(replacement);return true;}))return false;
            }else{
                for(;;){const auto found=text.find(needle,at);if(found==std::string_view::npos)break;
                    result.append(text.substr(at,found-at));result.append(replacement);at=found+needle.size();}
                result.append(text.substr(at));
            }
            return publish(result);
        }
        case I::StringHostSplit:{
            const auto& graph=heap.shapes()->graph();
            if(!result_word || graph.identity(result_word-1)!=std::optional(result_word) || graph.nodes()[result_word-1].kind!=IR_TYPE_ARRAY ||
                graph.nodes()[graph.nodes()[result_word-1].children[0]].kind!=IR_TYPE_STRING){error="String split requires a typed String array";return false;}
            const auto child=*graph.identity(graph.nodes()[result_word-1].children[0]);
            const auto delimiter=views[1]->text();
            // Count and construction share one segmentation algorithm. Collection
            // and reentry are excluded throughout this lexical kernel invocation.
            const auto each_part=[&](auto&& consume){return each_split_part(*views[0],delimiter,consume);};
            const auto capacity=heap.available_entries(error);if(!capacity)return false;
            if(!*capacity){error="String split exceeds available heap entries";return false;}
            std::size_t count=0;
            if(!each_part([&](std::string_view){
                if(count>=*capacity-1){error="String split exceeds available heap entries";return false;}
                ++count;return true;
            }))return false;
            if(!heap.array_component_count(result_word,count,error))return false;
            std::vector<std::uint64_t> parts;parts.reserve(count);
            if(!each_part([&](std::string_view part){const auto value=heap.make_string(child,part,error);if(!value)return false;parts.push_back(value->payload);return true;}))return false;
            const auto array=heap.make_array(result_word,parts.size(),parts,error);return array && scalar(array->payload);
        }
        default:error="typed String operation is unsupported";return false;
        }
        }catch(const std::bad_alloc&){error="String operation allocation failed";return false;}
    }
};

} // namespace vj::engine::cpp
