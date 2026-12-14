#pragma once
#include "vj/compiler_host_contract.hpp"

namespace vj::engine::cpp {
    // Static implementation/effect catalogue; no session or heap authority.
class ComponentStringContract {
public:
    static bool supports(VJCompilerHostIdentity id) noexcept {
        using I=VJCompilerHostIdentity;
        switch(id){
        case I::StringEqual:case I::StringNotEqual:case I::StringCompare:case I::StringConcat:case I::StringIntegerToString:case I::StringFloatToString:
        case I::StringHostByteLength:case I::StringByteLength:case I::StringHostScalarLength:case I::StringHostSliceScalars:case I::StringScalarAtByte:case I::StringHostConcat:
        case I::StringHostTrim:case I::StringHostToLower:case I::StringHostToUpper:case I::StringHostContains:
        case I::StringHostStartsWith:case I::StringHostEndsWith:case I::StringHostIndexOf:case I::StringHostReplace:
        case I::StringHostSplit:case I::StringHostIntegerToString:case I::StringHostConcatParts:
        case I::StringHostIndexOfFrom:case I::StringHostAllAsciiIn:case I::StringCallableName:
        case I::StringHostNormalize:return true;
        default:return false;
        }
    }
    static bool allocates(VJCompilerHostIdentity id) noexcept {
        using I=VJCompilerHostIdentity;
        switch(id){
        case I::StringConcat:case I::StringIntegerToString:case I::StringFloatToString:case I::StringHostSliceScalars:case I::StringScalarAtByte:case I::StringHostConcat:case I::StringHostTrim:
        case I::StringHostToLower:case I::StringHostToUpper:case I::StringHostReplace:case I::StringHostSplit:
        case I::StringHostNormalize:case I::StringCallableName:
        case I::StringHostIntegerToString:case I::StringHostConcatParts:return true;
        default:return false;
        }
    }
    // These operations have bounded, synchronous allocation and no external
    // effect. They are safe to execute from the checked baseline when the
    // activation has already admitted its heap and frame owners. Other
    // allocating string operations may require input-dependent storage or
    // remain a host boundary.
    static bool baseline_safe(VJCompilerHostIdentity id) noexcept {
        return id == VJCompilerHostIdentity::StringHostSliceScalars ||
            id == VJCompilerHostIdentity::StringScalarAtByte ||
            id == VJCompilerHostIdentity::StringHostTrim ||
            id == VJCompilerHostIdentity::StringHostIntegerToString;
    }
    // Trace regions require a stricter contract than the checked baseline:
    // the operation must return a scalar and publish no heap object. Keep
    // this separate from baseline_safe(), whose bounded synchronous
    // allocation is valid only with an admitted heap owner.
    static bool trace_safe_nonallocating(VJCompilerHostIdentity id) noexcept {
        using I = VJCompilerHostIdentity;
        switch (id) {
        case I::StringEqual:
        case I::StringNotEqual:
        case I::StringCompare:
        case I::StringHostByteLength:
        case I::StringByteLength:
        case I::StringHostScalarLength:
        case I::StringHostContains:
        case I::StringHostStartsWith:
        case I::StringHostEndsWith:
        case I::StringHostIndexOf:
        case I::StringHostIndexOfFrom:
        case I::StringHostAllAsciiIn:
            return true;
        default:
            return false;
        }
    }
};
} // namespace vj::engine::cpp
