#pragma once

#include "vj/ir_view.hpp"
#include <cstddef>
#include <cstdint>

namespace vj {

// The descriptor reserves eight bits for the parameter count, three bits per
// parameter, one variadic flag, and three bits for the return class. This
// leaves room for seventeen parameter classes. Keep signature production and
// closure invocation on the same limit so a callable ABI cannot silently lose
// its trailing parameter metadata.
inline constexpr std::size_t kNativeAbiMaxEncodedParameters = 17;

// Bit 59 is outside the parameter-count, parameter-category, variadic, and
// return-category fields. It carries the compiler-owned effect bit used by
// native task scheduling; it is not part of the callable value ABI itself.
inline constexpr uint64_t kNativeAbiMaySuspendBit = UINT64_C(1) << 59;

// A native async body with this bit owns a compiler-generated heap
// continuation and resume entry. It is separate from the suspend effect:
// a function may suspend yet still require the guarded-stack fallback until
// its resume regions have been proven safe.
inline constexpr uint64_t kNativeAbiStacklessAsyncBit = UINT64_C(1) << 58;

// Shared by named dispatch metadata and compiler-owned closure descriptors.
// Category 7 carries tagged VjValue bits; 4 and 6 remain aggregate/raw pointer.
inline uint64_t native_abi_category(IRType const* type, bool result = false) {
    if (!type) return 0;
    IRTypeView const view{type};
    // Keep bool distinct from integer values at dynamic/native boundaries.
    // The native ABI carries bool as i1, while Promise/Any values carry the
    // NaN-boxed boolean tag; treating both as category 1 loses that tag.
    if (view.kind() == IRTypeKindEnum::I1) return 0;
    if (view.kind() == IRTypeKindEnum::Any) return 7;
    if (view.kind() == IRTypeKindEnum::F32 || view.kind() == IRTypeKindEnum::F64) return 2;
    if (view.kind() == IRTypeKindEnum::String) return 3;
    if (view.is_pointer()) return 6;
    if (view.is_function() || view.is_array() || view.is_struct()) return 4;
    if (result && view.kind() == IRTypeKindEnum::Void) return 5;
    return 1;
}

inline uint64_t native_abi_signature(IRType const* type) {
    IRTypeView const view{type};
    if (!type || !view.is_function()) return 0;
    auto const params = view.function_parameters();
    uint64_t signature = static_cast<uint64_t>(params.size() & 0xffU);
    if (view.is_variadic()) signature |= UINT64_C(1) << 63;
    signature |= native_abi_category(view.function_return_type().raw(), true) << 60;
    size_t const count = params.size() < kNativeAbiMaxEncodedParameters
        ? params.size() : kNativeAbiMaxEncodedParameters;
    for (size_t index = 0; index < count; ++index) {
        signature |= native_abi_category(params[index]) << (8 + index * 3);
    }
    return signature;
}

} // namespace vj
