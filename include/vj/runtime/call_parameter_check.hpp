#pragma once

#include "vj/types.hpp"

namespace vj::runtime {

// Scalar rejection only. Aggregate and nominal assignability requires the
// execution-owned type graph and is not established by returning false here.
struct ScalarCallValueTags {
    bool is_null;
    bool is_bool;
    bool is_int;
    bool is_float;
    bool is_string;
};

inline bool scalar_call_argument_mismatch(uint32_t kind, ScalarCallValueTags value) {
    switch (kind) {
        case VJ_TYPE_NULL: return !value.is_null;
        case VJ_TYPE_BOOL: return !value.is_bool;
        case VJ_TYPE_INT: return !value.is_int;
        case VJ_TYPE_FLOAT: return !value.is_float;
        case VJ_TYPE_STRING: return !value.is_string;
        default: return false;
    }
}

} // namespace vj::runtime
