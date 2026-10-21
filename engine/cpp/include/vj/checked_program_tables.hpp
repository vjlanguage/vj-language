#ifndef VJ_CHECKED_PROGRAM_TABLES_HPP
#define VJ_CHECKED_PROGRAM_TABLES_HPP

#include "vj/checked_type_graph.hpp"
#include "vj/checked_program_literals.hpp"
#include "vj/checked_global_identity.hpp"

namespace vj::engine::cpp {

// Owned, unbound compiler/decoder construction data. This transport owner does
// not authorize execution or authenticate source/host anchors. Layout plans,
// canonical representatives and runtime views are derived at admission/binding.
// No source pointer, bound heap handle or executable callback is stored here.
struct CheckedProgramTables {
    std::unordered_map<uint32_t, uint32_t> host_nominals_;
    std::unordered_map<uint32_t, uint32_t> host_signatures_;
    std::vector<uint32_t> function_signatures_;
    std::vector<uint32_t> function_results_;
    std::vector<std::string> function_names_;
    std::vector<VjCppScalarCfgGlobal> globals_;
    std::vector<uint32_t> global_types_; // Canonical graph identities, parallel to globals.
    // Empty only for anonymous embedding construction. Named source and units
    // retain every local global view's exact data declaration and ownership role.
    std::vector<CheckedGlobalBinding> global_bindings_;
    std::vector<uint32_t> initializers_;
    std::vector<VjCppScalarCfgCapture> captures_;
    std::vector<uint32_t> capture_types_; // Canonical declaration types, parallel to captures.
    CheckedProgramLiterals literals_;
    CheckedTypeGraph checked_types_;
    // UINT32_MAX denotes storage with no product entry (for example initializers only).
    uint32_t entry_ = 0;
    std::vector<CheckedFunctionTables> functions_;
};
} // namespace vj::engine::cpp
#endif
