#pragma once

#include "vj/checked_component_program.hpp"

namespace vj::engine::cpp {

// Immutable admitted code leaves. Their module/signature belong to the checked
// catalogue; the payload contains no native pointer or managed environment.
struct ComponentNativeCallable final {
    static constexpr std::uint64_t native_bit=std::uint64_t{1}<<62;
    struct Identity { VjHostFunctionId function; std::uint32_t signature; };
    static bool is_native(std::uint64_t payload) noexcept {
        return (payload & (std::uint64_t{3}<<62))==native_bit;
    }
    static std::uint64_t encode(std::uint32_t ordinal) noexcept {return native_bit|ordinal;}
    static std::optional<Identity> lookup(const CheckedComponentProgram& program,std::uint64_t payload,std::string& error){
        const auto ordinal=static_cast<std::uint32_t>(payload);
        const auto* contract=vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(ordinal));
        if(!is_native(payload) || payload!=encode(ordinal) || !contract){error="native callable has an invalid declaration encoding";return {};}
        const VjHostFunctionId function{contract->module,ordinal};
        const auto signature=program.source()->host_signature(function);
        if(!signature){error="native callable is absent from the admitted host catalogue";return {};}
        return Identity{function,*program.shapes()->graph().identity(*signature)};
    }
    static bool validate(const CheckedComponentProgram& program,std::uint32_t shape,VjValue value,std::string& error){
        const auto identity=lookup(program,value.payload,error);if(!identity)return false;
        if(value.tag!=VJ_VALUE_FUNCTION_ID || shape>=program.shapes()->graph().nodes().size() ||
            program.shapes()->graph().nodes()[shape].kind!=IR_TYPE_FUNCTION ||
            program.shapes()->graph().identity(shape)!=std::optional(identity->signature)){
            error="native callable differs from its exact admitted signature";return false;
        }
        return true;
    }
};

} // namespace vj::engine::cpp
