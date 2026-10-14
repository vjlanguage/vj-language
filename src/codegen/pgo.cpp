/**
 * @file pgo.cpp
 * @brief VJ Language Profile-Guided Optimization Implementation
 * 
 * Implements profile collection and usage for optimization decisions:
 * - Runtime type profiling
 * - Branch frequency analysis
 * - Call site profiling
 * - Loop iteration counting
 * - Profile persistence
 */

#include <algorithm>
#include <cstdint>
#include <system_error>
#include "../utils/vj_alloc.hpp"
#include "vj/bytecode.hpp"
#include "vj/pgo.hpp"
#include "vj/pgo_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>

#ifndef _WIN32
#else
#include <windows.h>
#endif
#define vj_profile_default_config vj_profile_default_config_impl
#define vj_profile_manager_create vj_profile_manager_create_impl
#define vj_profile_manager_create_with_config vj_profile_manager_create_with_config_impl
#define vj_profile_manager_destroy vj_profile_manager_destroy_impl
#define vj_profile_start_collection vj_profile_start_collection_impl
#define vj_profile_stop_collection vj_profile_stop_collection_impl
#define vj_profile_get_module vj_profile_get_module_impl
#define vj_profile_get_function vj_profile_get_function_impl
#define vj_profile_get_call_site vj_profile_get_call_site_impl
#define vj_profile_get_branch vj_profile_get_branch_impl
#define vj_profile_get_loop vj_profile_get_loop_impl
#define vj_profile_get_type vj_profile_get_type_impl
#define vj_profile_record_invocation vj_profile_record_invocation_impl
#define vj_profile_record_branch vj_profile_record_branch_impl
#define vj_profile_record_call vj_profile_record_call_impl
#define vj_profile_record_type vj_profile_record_type_impl
#define vj_profile_record_loop_iteration vj_profile_record_loop_iteration_impl
#define vj_profile_record_loop_entry vj_profile_record_loop_entry_impl
#define vj_profile_record_loop_exit vj_profile_record_loop_exit_impl
#define vj_profile_record_value vj_profile_record_value_impl
#define vj_profile_branch_probability vj_profile_branch_probability_impl
#define vj_profile_call_frequency vj_profile_call_frequency_impl
#define vj_profile_is_monomorphic_call vj_profile_is_monomorphic_call_impl
#define vj_profile_dominant_type vj_profile_dominant_type_impl
#define vj_profile_is_constant vj_profile_is_constant_impl
#define vj_profile_avg_loop_iterations vj_profile_avg_loop_iterations_impl
#define vj_profile_is_hot_function vj_profile_is_hot_function_impl
#define vj_profile_inlining_score vj_profile_inlining_score_impl
#define vj_profile_save_all vj_profile_save_all_impl
#define vj_profile_save_module vj_profile_save_module_impl
#define vj_profile_load_module vj_profile_load_module_impl
#define vj_profile_load_all vj_profile_load_all_impl
#define vj_profile_export vj_profile_export_impl
#define vj_profile_merge vj_profile_merge_impl
#define vj_profile_clear_all vj_profile_clear_all_impl
#define vj_profile_clear_module vj_profile_clear_module_impl
#define vj_profile_validate vj_profile_validate_impl
#define vj_profile_print_summary vj_profile_print_summary_impl
#define vj_profile_print_function vj_profile_print_function_impl

namespace vj::codegen {


// ============================================================================
// Utility Functions
// ============================================================================

static uint64_t get_timestamp(void) {
    return (uint64_t)time(nullptr);
}

// May be used for profile persistence/hashing in future
__attribute__((unused))
static uint64_t hash_string(const char* str) {
    uint64_t hash = 5381;
    int c;
    while ((c = static_cast<unsigned char>(*str++)) != 0) {
        hash = ((hash << 5) + hash) + (uint64_t)c;
    }
    return hash;
}

// ============================================================================
// Default Configuration
// ============================================================================

VjProfileConfig vj_profile_default_config(void) {
    return VjProfileConfig{
        .enable_type_profiling = true,
        .enable_branch_profiling = true,
        .enable_call_profiling = true,
        .enable_loop_profiling = true,
        .enable_value_profiling = false,  // Expensive, off by default
        
        .sample_rate = 1,  // Every invocation
        .max_profiles = 1024,
        
        .enable_persistence = false,
        .profile_dir = nullptr,
    };
}

// ============================================================================
// Type Profile Functions
// ============================================================================

static void type_profile_init(VjTypeProfile* profile, uint32_t offset) {
    memset(profile, 0, sizeof(VjTypeProfile));
    profile->bytecode_offset = offset;
    profile->state = VJ_PROFILE_UNINITIALIZED;
}

static void type_profile_record(VjTypeProfile* profile, uint32_t type_id, uint8_t type_kind) {
    profile->total_count++;
    
    // Find existing type entry
    for (uint8_t i = 0; i < profile->type_count; i++) {
        if (profile->types[i].type_id == type_id) {
            profile->types[i].count++;
            
            // Bubble up if more frequent than predecessor
            if (i > 0 && profile->types[i].count > profile->types[i-1].count) {
                VjTypeEntry const tmp = profile->types[i];
                profile->types[i] = profile->types[i-1];
                profile->types[i-1] = tmp;
            }
            goto update_state;
        }
    }
    
    // Add new type if room
    if (profile->type_count < VJ_PGO_MAX_TYPES) {
        profile->types[profile->type_count].type_id = type_id;
        profile->types[profile->type_count].type_kind = type_kind;
        profile->types[profile->type_count].count = 1;
        profile->types[profile->type_count].is_shape = static_cast<uint8_t>(type_kind == 0xFF);
        profile->type_count++;
    } else {
        // Overflow - mark as megamorphic
        profile->state = VJ_PROFILE_MEGAMORPHIC;
        return;
    }
    
update_state:
    switch (profile->type_count) {
        case 0:
            profile->state = VJ_PROFILE_UNINITIALIZED;
            break;
        case 1:
            profile->state = VJ_PROFILE_MONOMORPHIC;
            break;
        case 2:
        case 3:
        case 4:
            profile->state = VJ_PROFILE_POLYMORPHIC;
            break;
        default:
            profile->state = VJ_PROFILE_MEGAMORPHIC;
            break;
    }
}

// ============================================================================
// Branch Profile Functions
// ============================================================================

static void branch_profile_init(VjBranchProfile* profile, uint32_t offset) {
    memset(profile, 0, sizeof(VjBranchProfile));
    profile->bytecode_offset = offset;
    profile->taken_probability = 0.5F;  // Default: 50/50
}

static void branch_profile_record(VjBranchProfile* profile, bool taken) {
    if (taken) {
        profile->taken_count++;
    } else {
        profile->not_taken_count++;
    }
    
    // Update probability
    uint64_t const total = profile->taken_count + profile->not_taken_count;
    if (total > 0) {
        profile->taken_probability = (float)profile->taken_count / (float)total;
    }
}

// ============================================================================
// Call Site Profile Functions
// ============================================================================

static void call_site_profile_init(VjCallSiteProfile* profile, uint32_t offset) {
    memset(profile, 0, sizeof(VjCallSiteProfile));
    profile->bytecode_offset = offset;
    type_profile_init(&profile->receiver_types, offset);
}

static void call_site_profile_record(VjCallSiteProfile* profile, uint32_t callee_idx) {
    profile->call_count++;
    
    // Find existing callee
    for (uint8_t i = 0; i < profile->callee_count; i++) {
        if (profile->callees[i].func_idx == callee_idx) {
            profile->callees[i].call_count++;
            return;
        }
    }
    
    // Add new callee if room
    if (profile->callee_count < VJ_PGO_MAX_TYPES) {
        profile->callees[profile->callee_count].func_idx = callee_idx;
        profile->callees[profile->callee_count].call_count = 1;
        profile->callee_count++;
    }
}

// ============================================================================
// Loop Profile Functions
// ============================================================================

static void loop_profile_init(VjLoopProfile* profile, uint32_t header_offset) {
    memset(profile, 0, sizeof(VjLoopProfile));
    profile->loop_header_offset = header_offset;
    profile->min_iterations = UINT32_MAX;
}

static void loop_profile_record_exit(VjLoopProfile* profile, uint32_t iterations) {
    profile->invocation_count++;
    profile->total_iterations += iterations;

    profile->max_iterations = std::max(iterations, profile->max_iterations);
    profile->min_iterations = std::min(iterations, profile->min_iterations);

    profile->avg_iterations = (float)profile->total_iterations / (float)profile->invocation_count;
    
    // Heuristics
    profile->is_short = static_cast<uint8_t>(profile->avg_iterations < 16.0F);

    // Suggest unroll factor based on average iterations
    profile->unroll_factor = 4;
    if (profile->avg_iterations <= 4.0F) {
        profile->unroll_factor = (uint8_t)profile->avg_iterations;
    } else if (profile->avg_iterations <= 16.0F) {
        profile->unroll_factor = 8;
    }
}

// ============================================================================
// Value Profile Functions
// ============================================================================

static void value_profile_init(VjValueProfile* profile, uint32_t offset) {
    memset(profile, 0, sizeof(VjValueProfile));
    profile->bytecode_offset = offset;
    profile->min_value = INT64_MAX;
    profile->max_value = INT64_MIN;
}

static void value_profile_record(VjValueProfile* profile, int64_t value) {
    profile->sample_count++;
    profile->sum += (double)value;

    profile->min_value = std::min(value, profile->min_value);
    profile->max_value = std::max(value, profile->max_value);

    // Track common values
    for (uint8_t i = 0; i < profile->common_count; i++) {
        if (profile->common_values[i].value == value) {
            profile->common_values[i].count++;
            return;
        }
    }
    
    if (profile->common_count < 4) {
        profile->common_values[profile->common_count].value = value;
        profile->common_values[profile->common_count].count = 1;
        profile->common_count++;
    }
    
    // Compute characteristics
    profile->is_positive = static_cast<uint8_t>(profile->min_value >= 0);
    profile->is_small_range = static_cast<uint8_t>(profile->max_value - profile->min_value < 256);

    // Check for constant
    profile->is_constant = static_cast<uint8_t>(profile->min_value == profile->max_value);

    // Check for power of two
    if (profile->is_constant && value > 0) {
        profile->is_power_of_two = static_cast<uint8_t>((value & (value - 1)) == 0);
    }
}

// ============================================================================
// Function Profile Management
// ============================================================================

static VjFunctionProfile* function_profile_create(BCModule* module, uint32_t func_idx) {
    VjFunctionProfile* profile = static_cast<VjFunctionProfile*>(vj_heap_calloc(1, sizeof(VjFunctionProfile)));
    if (!profile) return nullptr;
    
    profile->module = module;
    profile->func_idx = func_idx;
    profile->version = VJ_PGO_VERSION;
    profile->timestamp = get_timestamp();
    profile->is_valid = true;
    
    return profile;
}

static void function_profile_destroy(VjFunctionProfile* profile) {
    if (!profile) return;
    
    vj_heap_free(profile->call_sites);
    vj_heap_free(profile->branches);
    vj_heap_free(profile->loops);
    vj_heap_free(profile->type_profiles);
    vj_heap_free(profile->value_profiles);
    vj_heap_free(profile);
}

static VjCallSiteProfile* function_profile_get_call_site(VjFunctionProfile* profile,
                                                          uint32_t offset, bool create) {
    // Search existing
    for (size_t i = 0; i < profile->call_site_count; i++) {
        if (profile->call_sites[i].bytecode_offset == offset) {
            return &profile->call_sites[i];
        }
    }
    
    if (!create) return nullptr;
    
    // Expand capacity if needed
    if (profile->call_site_count >= profile->call_site_capacity) {
        size_t new_cap = profile->call_site_capacity == 0 ? 16 : profile->call_site_capacity * 2;
        if (new_cap > VJ_PGO_MAX_CALL_SITES) new_cap = VJ_PGO_MAX_CALL_SITES;
        if (profile->call_site_count >= new_cap) return nullptr;
        
        VjCallSiteProfile* new_sites = static_cast<VjCallSiteProfile*>(vj_heap_realloc(profile->call_sites, 
                                                new_cap * sizeof(VjCallSiteProfile)));
        if (!new_sites) return nullptr;
        profile->call_sites = new_sites;
        profile->call_site_capacity = new_cap;
    }
    
    // Add new
    VjCallSiteProfile* site = &profile->call_sites[profile->call_site_count++];
    call_site_profile_init(site, offset);
    return site;
}

static VjBranchProfile* function_profile_get_branch(VjFunctionProfile* profile,
                                                     uint32_t offset, bool create) {
    for (size_t i = 0; i < profile->branch_count; i++) {
        if (profile->branches[i].bytecode_offset == offset) {
            return &profile->branches[i];
        }
    }
    
    if (!create) return nullptr;
    
    if (profile->branch_count >= profile->branch_capacity) {
        size_t new_cap = profile->branch_capacity == 0 ? 32 : profile->branch_capacity * 2;
        if (new_cap > VJ_PGO_MAX_BRANCH_SITES) new_cap = VJ_PGO_MAX_BRANCH_SITES;
        if (profile->branch_count >= new_cap) return nullptr;
        
        VjBranchProfile* new_branches = static_cast<VjBranchProfile*>(vj_heap_realloc(profile->branches,
                                                 new_cap * sizeof(VjBranchProfile)));
        if (!new_branches) return nullptr;
        profile->branches = new_branches;
        profile->branch_capacity = new_cap;
    }
    
    VjBranchProfile* branch = &profile->branches[profile->branch_count++];
    branch_profile_init(branch, offset);
    return branch;
}

static VjLoopProfile* function_profile_get_loop(VjFunctionProfile* profile,
                                                 uint32_t offset, bool create) {
    for (size_t i = 0; i < profile->loop_count; i++) {
        if (profile->loops[i].loop_header_offset == offset) {
            return &profile->loops[i];
        }
    }
    
    if (!create) return nullptr;
    
    if (profile->loop_count >= profile->loop_capacity) {
        size_t const new_cap = profile->loop_capacity == 0 ? 8 : profile->loop_capacity * 2;
        if (profile->loop_count >= new_cap) return nullptr;
        
        VjLoopProfile* new_loops = static_cast<VjLoopProfile*>(vj_heap_realloc(profile->loops,
                                            new_cap * sizeof(VjLoopProfile)));
        if (!new_loops) return nullptr;
        profile->loops = new_loops;
        profile->loop_capacity = new_cap;
    }
    
    VjLoopProfile* loop = &profile->loops[profile->loop_count++];
    loop_profile_init(loop, offset);
    return loop;
}

static VjTypeProfile* function_profile_get_type(VjFunctionProfile* profile,
                                                 uint32_t offset, bool create) {
    for (size_t i = 0; i < profile->type_profile_count; i++) {
        if (profile->type_profiles[i].bytecode_offset == offset) {
            return &profile->type_profiles[i];
        }
    }
    
    if (!create) return nullptr;
    
    if (profile->type_profile_count >= profile->type_profile_capacity) {
        size_t const new_cap =
            profile->type_profile_capacity == 0 ? 16 : profile->type_profile_capacity * 2;
        if (profile->type_profile_count >= new_cap) return nullptr;
        
        VjTypeProfile* new_types = static_cast<VjTypeProfile*>(vj_heap_realloc(profile->type_profiles,
                                            new_cap * sizeof(VjTypeProfile)));
        if (!new_types) return nullptr;
        profile->type_profiles = new_types;
        profile->type_profile_capacity = new_cap;
    }
    
    VjTypeProfile* tp = &profile->type_profiles[profile->type_profile_count++];
    type_profile_init(tp, offset);
    return tp;
}

static VjValueProfile* function_profile_get_value(VjFunctionProfile* profile,
                                                   uint32_t offset, bool create) {
    for (size_t i = 0; i < profile->value_profile_count; i++) {
        if (profile->value_profiles[i].bytecode_offset == offset) {
            return &profile->value_profiles[i];
        }
    }
    
    if (!create) return nullptr;
    
    if (profile->value_profile_count >= profile->value_profile_capacity) {
        size_t const new_cap =
            profile->value_profile_capacity == 0 ? 8 : profile->value_profile_capacity * 2;
        if (profile->value_profile_count >= new_cap) return nullptr;
        
        VjValueProfile* new_values = static_cast<VjValueProfile*>(vj_heap_realloc(profile->value_profiles,
                                              new_cap * sizeof(VjValueProfile)));
        if (!new_values) return nullptr;
        profile->value_profiles = new_values;
        profile->value_profile_capacity = new_cap;
    }
    
    VjValueProfile* vp = &profile->value_profiles[profile->value_profile_count++];
    value_profile_init(vp, offset);
    return vp;
}

// ============================================================================
// Module Profile Management
// ============================================================================

static VjModuleProfile* module_profile_create(BCModule* module) {
    VjModuleProfile* profile = static_cast<VjModuleProfile*>(vj_heap_calloc(1, sizeof(VjModuleProfile)));
    if (!profile) return nullptr;
    
    profile->module = module;
    profile->version = VJ_PGO_VERSION;
    profile->created_time = get_timestamp();
    profile->modified_time = profile->created_time;
    
    return profile;
}

static void module_profile_destroy(VjModuleProfile* profile) {
    if (!profile) return;
    
    for (size_t i = 0; i < profile->function_count; i++) {
        function_profile_destroy(profile->functions[i]);
    }
    vj_heap_free(profile->functions);
    vj_heap_free(profile->module_path);
    vj_heap_free(profile);
}

static VjFunctionProfile* module_profile_get_function(VjModuleProfile* profile,
                                                       uint32_t func_idx, bool create) {
    for (size_t i = 0; i < profile->function_count; i++) {
        if (profile->functions[i]->func_idx == func_idx) {
            return profile->functions[i];
        }
    }
    
    if (!create) return nullptr;
    
    if (profile->function_count >= profile->function_capacity) {
        size_t const new_cap =
            profile->function_capacity == 0 ? 32 : profile->function_capacity * 2;
        VjFunctionProfile** new_funcs = static_cast<VjFunctionProfile**>(vj_heap_realloc(profile->functions,
                                                 new_cap * sizeof(VjFunctionProfile*)));
        if (!new_funcs) return nullptr;
        profile->functions = new_funcs;
        profile->function_capacity = new_cap;
    }
    
    VjFunctionProfile* func = function_profile_create(profile->module, func_idx);
    if (!func) return nullptr;
    
    profile->functions[profile->function_count++] = func;
    return func;
}

// ============================================================================
// Profile Manager Lifecycle
// ============================================================================

VjProfileManager* vj_profile_manager_create(void) {
    VjProfileConfig config = vj_profile_default_config();
    return vj_profile_manager_create_with_config(&config);
}

VjProfileManager* vj_profile_manager_create_with_config(VjProfileConfig* config) {
    VjProfileManager* mgr = static_cast<VjProfileManager*>(vj_heap_calloc(1, sizeof(VjProfileManager)));
    if (!mgr) return nullptr;
    
    mgr->config = *config;
    
    return mgr;
}

void vj_profile_manager_destroy(VjProfileManager* mgr) {
    if (!mgr) return;
    
    for (size_t i = 0; i < mgr->module_count; i++) {
        module_profile_destroy(mgr->modules[i]);
    }
    vj_heap_free(mgr->modules);
    vj_heap_free(mgr);
}

void vj_profile_start_collection(VjProfileManager* mgr) {
    mgr->is_collecting = true;
    mgr->sample_counter = 0;
}

void vj_profile_stop_collection(VjProfileManager* mgr) {
    mgr->is_collecting = false;
}

// ============================================================================
// Profile Access
// ============================================================================

VjModuleProfile* vj_profile_get_module(VjProfileManager* mgr, BCModule* module) {
    for (size_t i = 0; i < mgr->module_count; i++) {
        if (mgr->modules[i]->module == module) {
            return mgr->modules[i];
        }
    }
    
    // Create new
    if (mgr->module_count >= mgr->module_capacity) {
        size_t const new_cap = mgr->module_capacity == 0 ? 8 : mgr->module_capacity * 2;
        if (mgr->module_count >= mgr->config.max_profiles) return nullptr;
        
        VjModuleProfile** new_mods = static_cast<VjModuleProfile**>(vj_heap_realloc(mgr->modules,
                                              new_cap * sizeof(VjModuleProfile*)));
        if (!new_mods) return nullptr;
        mgr->modules = new_mods;
        mgr->module_capacity = new_cap;
    }
    
    VjModuleProfile* prof = module_profile_create(module);
    if (!prof) return nullptr;
    
    mgr->modules[mgr->module_count++] = prof;
    return prof;
}

VjFunctionProfile* vj_profile_get_function(VjProfileManager* mgr,
                                            BCModule* module, uint32_t func_idx) {
    VjModuleProfile* mod = vj_profile_get_module(mgr, module);
    if (!mod) return nullptr;
    
    return module_profile_get_function(mod, func_idx, true);
}

VjCallSiteProfile* vj_profile_get_call_site(VjFunctionProfile* profile,
                                             uint32_t bytecode_offset) {
    return function_profile_get_call_site(profile, bytecode_offset, false);
}

VjBranchProfile* vj_profile_get_branch(VjFunctionProfile* profile,
                                        uint32_t bytecode_offset) {
    return function_profile_get_branch(profile, bytecode_offset, false);
}

VjLoopProfile* vj_profile_get_loop(VjFunctionProfile* profile,
                                    uint32_t loop_header_offset) {
    return function_profile_get_loop(profile, loop_header_offset, false);
}

VjTypeProfile* vj_profile_get_type(VjFunctionProfile* profile,
                                    uint32_t bytecode_offset) {
    return function_profile_get_type(profile, bytecode_offset, false);
}

// ============================================================================
// Profile Recording
// ============================================================================

void vj_profile_record_invocation(VjProfileManager* mgr, BCModule* module,
                                   uint32_t func_idx) {
    if (!mgr->is_collecting) return;
    
    // Sampling
    mgr->sample_counter++;
    if (mgr->config.sample_rate > 1 && 
        (mgr->sample_counter % mgr->config.sample_rate) != 0) {
        return;
    }
    
    VjFunctionProfile* profile = vj_profile_get_function(mgr, module, func_idx);
    if (profile) {
        profile->invocation_count++;
        profile->timestamp = get_timestamp();
    }
}

void vj_profile_record_branch(VjProfileManager* mgr, BCModule* module,
                               uint32_t func_idx, uint32_t offset, bool taken) {
    if (!mgr->is_collecting || !mgr->config.enable_branch_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    VjBranchProfile* branch = function_profile_get_branch(func, offset, true);
    if (branch) {
        branch_profile_record(branch, taken);
        mgr->stats.branch_samples++;
    }
}

void vj_profile_record_call(VjProfileManager* mgr, BCModule* module,
                             uint32_t func_idx, uint32_t offset,
                             uint32_t callee_idx) {
    if (!mgr->is_collecting || !mgr->config.enable_call_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    VjCallSiteProfile* call = function_profile_get_call_site(func, offset, true);
    if (call) {
        call_site_profile_record(call, callee_idx);
        mgr->stats.call_samples++;
    }
}

void vj_profile_record_type(VjProfileManager* mgr, BCModule* module,
                             uint32_t func_idx, uint32_t offset,
                             uint32_t type_id, uint8_t type_kind) {
    if (!mgr->is_collecting || !mgr->config.enable_type_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    VjTypeProfile* tp = function_profile_get_type(func, offset, true);
    if (tp) {
        type_profile_record(tp, type_id, type_kind);
        mgr->stats.type_samples++;
    }
}

void vj_profile_record_loop_iteration(VjProfileManager* mgr, BCModule* module,
                                       uint32_t func_idx, uint32_t loop_offset) {
    if (!mgr->is_collecting || !mgr->config.enable_loop_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    VjLoopProfile* loop = function_profile_get_loop(func, loop_offset, true);
    if (loop) {
        loop->total_iterations++;
        mgr->stats.loop_samples++;
    }
}

void vj_profile_record_loop_entry(VjProfileManager* mgr, BCModule* module,
                                   uint32_t func_idx, uint32_t loop_offset) {
    if (!mgr->is_collecting || !mgr->config.enable_loop_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    // Just ensure the loop profile exists
    function_profile_get_loop(func, loop_offset, true);
}

void vj_profile_record_loop_exit(VjProfileManager* mgr, BCModule* module,
                                  uint32_t func_idx, uint32_t loop_offset,
                                  uint32_t iterations) {
    if (!mgr->is_collecting || !mgr->config.enable_loop_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    VjLoopProfile* loop = function_profile_get_loop(func, loop_offset, true);
    if (loop) {
        loop_profile_record_exit(loop, iterations);
    }
}

void vj_profile_record_value(VjProfileManager* mgr, BCModule* module,
                              uint32_t func_idx, uint32_t offset, int64_t value) {
    if (!mgr->is_collecting || !mgr->config.enable_value_profiling) return;
    
    VjFunctionProfile* func = vj_profile_get_function(mgr, module, func_idx);
    if (!func) return;
    
    VjValueProfile* vp = function_profile_get_value(func, offset, true);
    if (vp) {
        value_profile_record(vp, value);
        mgr->stats.value_samples++;
    }
}

// ============================================================================
// Profile Queries
// ============================================================================

float vj_profile_branch_probability(VjFunctionProfile* profile,
                                     uint32_t bytecode_offset) {
    VjBranchProfile const* branch = function_profile_get_branch(profile, bytecode_offset, false);
    if (!branch) {
        return -1.0F;
    }
    return branch->taken_probability;
}

uint64_t vj_profile_call_frequency(VjFunctionProfile* profile,
                                    uint32_t bytecode_offset) {
    VjCallSiteProfile const* call = function_profile_get_call_site(profile, bytecode_offset, false);
    if (!call) return 0;
    return call->call_count;
}

bool vj_profile_is_monomorphic_call(VjFunctionProfile* profile,
                                     uint32_t bytecode_offset,
                                     uint32_t* out_callee_idx) {
    VjCallSiteProfile const* call = function_profile_get_call_site(profile, bytecode_offset, false);
    if (!call || call->callee_count != 1) return false;
    
    if (out_callee_idx) {
        *out_callee_idx = call->callees[0].func_idx;
    }
    return true;
}

uint32_t vj_profile_dominant_type(VjFunctionProfile* profile,
                                   uint32_t bytecode_offset,
                                   float* out_confidence) {
    VjTypeProfile const* tp = function_profile_get_type(profile, bytecode_offset, false);
    if (!tp || tp->type_count == 0) {
        if (out_confidence) {
            *out_confidence = 0.0F;
        }
        return 0;
    }
    
    if (out_confidence && tp->total_count > 0) {
        *out_confidence = (float)tp->types[0].count / (float)tp->total_count;
    }
    
    return tp->types[0].type_id;
}

bool vj_profile_is_constant(VjFunctionProfile* profile,
                             uint32_t bytecode_offset,
                             int64_t* out_value) {
    VjValueProfile const* vp = function_profile_get_value(profile, bytecode_offset, false);
    if (!vp || !vp->is_constant) return false;
    
    if (out_value) {
        *out_value = vp->min_value;  // min == max when constant
    }
    return true;
}

float vj_profile_avg_loop_iterations(VjFunctionProfile* profile,
                                      uint32_t loop_offset) {
    VjLoopProfile const* loop = function_profile_get_loop(profile, loop_offset, false);
    if (!loop || loop->invocation_count == 0) {
        return -1.0F;
    }
    return loop->avg_iterations;
}

bool vj_profile_is_hot_function(VjFunctionProfile* profile, uint64_t threshold) {
    return profile->invocation_count >= threshold;
}

int32_t vj_profile_inlining_score(VjFunctionProfile* profile,
                                   uint32_t call_offset,
                                   uint32_t callee_bytecode_size) {
    VjCallSiteProfile const* call = function_profile_get_call_site(profile, call_offset, false);
    if (!call) return 0;
    
    // Base score from call frequency
    int32_t score = 0;

    if (call->call_count > 10000) {
        score += 100;
    } else if (call->call_count > 1000) {
        score += 50;
    } else if (call->call_count > 100) {
        score += 25;
    } else if (call->call_count > 10) {
        score += 10;
    }

    // Bonus for monomorphic call sites
    if (call->callee_count == 1) score += 50;
    
    // Penalty for large callees
    if (callee_bytecode_size > 500) {
        score -= 50;
    } else if (callee_bytecode_size > 200) {
        score -= 25;
    } else if (callee_bytecode_size > 100) {
        score -= 10;
    } else if (callee_bytecode_size < 50) {
        score += 25;  // Bonus for small
    }

    // Penalty for recursive calls
    if (call->is_recursive) score -= 100;
    
    return score;
}

// ============================================================================
// Profile Persistence
// ============================================================================

bool vj_profile_save_all(VjProfileManager* mgr) {
    if (!mgr->config.enable_persistence || !mgr->config.profile_dir) {
        return false;
    }
    
    bool all_ok = true;
    for (size_t i = 0; i < mgr->module_count; i++) {
        if (!vj_profile_save_module(mgr, mgr->modules[i])) {
            all_ok = false;
        }
    }
    
    return all_ok;
}

bool vj_profile_save_module(VjProfileManager* mgr, VjModuleProfile* profile) {
    if (!mgr || !profile || !mgr->config.profile_dir) return false;
    
    // Build profile file path
    char filepath[512];
    snprintf(filepath, sizeof(filepath), "%s/profile_%lu.vjpgo",
             mgr->config.profile_dir, (unsigned long)profile->source_hash);
    
    FILE* f = fopen(filepath, "wb");
    if (!f) return false;
    
    // Write header
    const char magic[] = "VJPG";
    fwrite(magic, 1, 4, f);
    
    uint32_t version = VJ_PGO_VERSION;
    fwrite(&version, sizeof(version), 1, f);
    
    // Write module metadata
    fwrite(&profile->source_hash, sizeof(profile->source_hash), 1, f);
    fwrite(&profile->created_time, sizeof(profile->created_time), 1, f);
    fwrite(&profile->modified_time, sizeof(profile->modified_time), 1, f);
    fwrite(&profile->total_invocations, sizeof(profile->total_invocations), 1, f);
    fwrite(&profile->total_branches, sizeof(profile->total_branches), 1, f);
    fwrite(&profile->total_calls, sizeof(profile->total_calls), 1, f);
    
    // Write function count
    uint32_t func_count = (uint32_t)profile->function_count;
    fwrite(&func_count, sizeof(func_count), 1, f);
    
    // Write each function profile
    for (size_t i = 0; i < profile->function_count; i++) {
        VjFunctionProfile* func = profile->functions[i];
        
        fwrite(&func->func_idx, sizeof(func->func_idx), 1, f);
        fwrite(&func->invocation_count, sizeof(func->invocation_count), 1, f);
        fwrite(&func->execution_time_ns, sizeof(func->execution_time_ns), 1, f);
        
        // Write call site count and data
        uint32_t cs_count = (uint32_t)func->call_site_count;
        fwrite(&cs_count, sizeof(cs_count), 1, f);
        for (size_t j = 0; j < func->call_site_count; j++) {
            fwrite(&func->call_sites[j], sizeof(VjCallSiteProfile), 1, f);
        }
        
        // Write branch count and data
        uint32_t br_count = (uint32_t)func->branch_count;
        fwrite(&br_count, sizeof(br_count), 1, f);
        for (size_t j = 0; j < func->branch_count; j++) {
            fwrite(&func->branches[j], sizeof(VjBranchProfile), 1, f);
        }
        
        // Write loop count and data
        uint32_t loop_count = (uint32_t)func->loop_count;
        fwrite(&loop_count, sizeof(loop_count), 1, f);
        for (size_t j = 0; j < func->loop_count; j++) {
            fwrite(&func->loops[j], sizeof(VjLoopProfile), 1, f);
        }
    }
    
    fclose(f);
    return true;
}

VjModuleProfile* vj_profile_load_module(VjProfileManager* mgr,
                                         const char* module_path) {
    if (!mgr || !module_path) return nullptr;
    
    FILE* f = fopen(module_path, "rb");
    if (!f) return nullptr;
    
    // Read and verify header
    char magic[4];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "VJPG", 4) != 0) {
        fclose(f);
        return nullptr;
    }
    
    uint32_t version;
    if (fread(&version, sizeof(version), 1, f) != 1 || version > VJ_PGO_VERSION) {
        fclose(f);
        return nullptr;
    }
    
    // Allocate profile
    VjModuleProfile* profile = static_cast<VjModuleProfile*>(vj_heap_calloc(1, sizeof(VjModuleProfile)));
    if (!profile) {
        fclose(f);
        return nullptr;
    }
    
    profile->version = version;
    profile->module_path = vj_heap_strdup(module_path);
    
    // Read module metadata
    fread(&profile->source_hash, sizeof(profile->source_hash), 1, f);
    fread(&profile->created_time, sizeof(profile->created_time), 1, f);
    fread(&profile->modified_time, sizeof(profile->modified_time), 1, f);
    fread(&profile->total_invocations, sizeof(profile->total_invocations), 1, f);
    fread(&profile->total_branches, sizeof(profile->total_branches), 1, f);
    fread(&profile->total_calls, sizeof(profile->total_calls), 1, f);
    
    // Read function count
    uint32_t func_count;
    if (fread(&func_count, sizeof(func_count), 1, f) != 1) {
        vj_heap_free(profile->module_path);
        vj_heap_free(profile);
        fclose(f);
        return nullptr;
    }
    
    // Allocate function profiles
    profile->function_capacity = func_count;
    profile->function_count = func_count;
    profile->functions = static_cast<decltype(profile->functions)>(vj_heap_calloc(func_count, sizeof(VjFunctionProfile*)));
    if (!profile->functions) {
        vj_heap_free(profile->module_path);
        vj_heap_free(profile);
        fclose(f);
        return nullptr;
    }
    
    // Read each function profile
    for (uint32_t i = 0; i < func_count; i++) {
        VjFunctionProfile* func = static_cast<VjFunctionProfile*>(vj_heap_calloc(1, sizeof(VjFunctionProfile)));
        if (!func) break;
        
        fread(&func->func_idx, sizeof(func->func_idx), 1, f);
        fread(&func->invocation_count, sizeof(func->invocation_count), 1, f);
        fread(&func->execution_time_ns, sizeof(func->execution_time_ns), 1, f);
        
        // Read call sites
        uint32_t cs_count;
        fread(&cs_count, sizeof(cs_count), 1, f);
        if (cs_count > 0) {
            func->call_sites = static_cast<decltype(func->call_sites)>(vj_heap_calloc(cs_count, sizeof(VjCallSiteProfile)));
            func->call_site_count = cs_count;
            func->call_site_capacity = cs_count;
            for (uint32_t j = 0; j < cs_count; j++) {
                fread(&func->call_sites[j], sizeof(VjCallSiteProfile), 1, f);
            }
        }
        
        // Read branches
        uint32_t br_count;
        fread(&br_count, sizeof(br_count), 1, f);
        if (br_count > 0) {
            func->branches = static_cast<decltype(func->branches)>(vj_heap_calloc(br_count, sizeof(VjBranchProfile)));
            func->branch_count = br_count;
            func->branch_capacity = br_count;
            for (uint32_t j = 0; j < br_count; j++) {
                fread(&func->branches[j], sizeof(VjBranchProfile), 1, f);
            }
        }
        
        // Read loops
        uint32_t loop_count;
        fread(&loop_count, sizeof(loop_count), 1, f);
        if (loop_count > 0) {
            func->loops = static_cast<decltype(func->loops)>(vj_heap_calloc(loop_count, sizeof(VjLoopProfile)));
            func->loop_count = loop_count;
            func->loop_capacity = loop_count;
            for (uint32_t j = 0; j < loop_count; j++) {
                fread(&func->loops[j], sizeof(VjLoopProfile), 1, f);
            }
        }
        
        profile->functions[i] = func;
    }
    
    fclose(f);
    return profile;
}

bool vj_profile_load_all(VjProfileManager* mgr) {
    if (!mgr || !mgr->config.profile_dir) return false;
    
#ifdef _WIN32
    // Windows directory scanning
    char pattern[512];
    snprintf(pattern, sizeof(pattern), "%s\\*.vjpgo", mgr->config.profile_dir);
    
    WIN32_FIND_DATA fd;
    HANDLE hFind = FindFirstFile(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return false;
    
    do {
        char filepath[512];
        snprintf(filepath, sizeof(filepath), "%s\\%s", 
                 mgr->config.profile_dir, fd.cFileName);
        
        VjModuleProfile* profile = vj_profile_load_module(mgr, filepath);
        if (profile) {
            // Add to manager's module list
            if (mgr->module_count >= mgr->module_capacity) {
                size_t new_cap = mgr->module_capacity == 0 ? 8 : mgr->module_capacity * 2;
                VjModuleProfile** new_mods = static_cast<VjModuleProfile**>(vj_heap_realloc(mgr->modules, new_cap * sizeof(VjModuleProfile*)));
                if (!new_mods) {
                    module_profile_destroy(profile);
                    continue;
                }
                mgr->modules = new_mods;
                mgr->module_capacity = new_cap;
            }
            mgr->modules[mgr->module_count++] = profile;
        }
    } while (FindNextFile(hFind, &fd));
    
    FindClose(hFind);
    return true;
#else
    // POSIX directory scanning with per-iterator state.
    std::error_code error;
    std::filesystem::directory_iterator entries{
        std::filesystem::path(mgr->config.profile_dir), error};
    if (error) return false;

    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        // Check for .vjpgo extension
        std::string const name = entries->path().filename().string();
        size_t const len = name.size();
        if (len < 7 || name.compare(len - 6, 6, ".vjpgo") != 0) {
            entries.increment(error);
            continue;
        }

        std::string const filepath = entries->path().string();
        
        VjModuleProfile* profile = vj_profile_load_module(mgr, filepath.c_str());
        if (profile) {
            // Add to manager's module list
            if (mgr->module_count >= mgr->module_capacity) {
                size_t const new_cap = mgr->module_capacity == 0 ? 8 : mgr->module_capacity * 2;
                VjModuleProfile** new_mods = static_cast<VjModuleProfile**>(vj_heap_realloc(mgr->modules, new_cap * sizeof(VjModuleProfile*)));
                if (!new_mods) {
                    module_profile_destroy(profile);
                    continue;
                }
                mgr->modules = new_mods;
                mgr->module_capacity = new_cap;
            }
            mgr->modules[mgr->module_count++] = profile;
        }
        entries.increment(error);
    }
    return true;
#endif
}

bool vj_profile_export(VjModuleProfile* profile, FILE* output, bool json) {
    if (!profile || !output) return false;
    
    if (json) {
        fprintf(output, "{\n");
        fprintf(output, "  \"version\": %u,\n", profile->version);
        fprintf(output, "  \"functions\": [\n");
        
        for (size_t i = 0; i < profile->function_count; i++) {
            VjFunctionProfile const* func = profile->functions[i];
            fprintf(output, "    {\n");
            fprintf(output, "      \"func_idx\": %u,\n", func->func_idx);
            fprintf(output, "      \"invocations\": %lu,\n", (unsigned long)func->invocation_count);
            fprintf(output, "      \"call_sites\": %zu,\n", func->call_site_count);
            fprintf(output, "      \"branches\": %zu,\n", func->branch_count);
            fprintf(output, "      \"loops\": %zu\n", func->loop_count);
            fprintf(output, "    }%s\n", i < profile->function_count - 1 ? "," : "");
        }
        
        fprintf(output, "  ]\n");
        fprintf(output, "}\n");
    } else {
        // Text format
        fprintf(output, "Profile Version: %u\n", profile->version);
        fprintf(output, "Functions: %zu\n\n", profile->function_count);
        
        for (size_t i = 0; i < profile->function_count; i++) {
            VjFunctionProfile const* func = profile->functions[i];
            fprintf(output, "Function %u:\n", func->func_idx);
            fprintf(output, "  Invocations: %lu\n", (unsigned long)func->invocation_count);
            fprintf(output, "  Call Sites: %zu\n", func->call_site_count);
            fprintf(output, "  Branches: %zu\n", func->branch_count);
            fprintf(output, "  Loops: %zu\n", func->loop_count);
            fprintf(output, "\n");
        }
    }
    
    return true;
}

VjModuleProfile* vj_profile_merge(VjModuleProfile* a, VjModuleProfile* b) { // NOLINT(readability-function-size): profile-map merge preserves one deterministic ownership/aggregation pass.
    if (!a && !b) return nullptr;
    if (!a) return b;
    if (!b) return a;
    
    // Create merged profile
    VjModuleProfile* merged = static_cast<VjModuleProfile*>(vj_heap_calloc(1, sizeof(VjModuleProfile)));
    if (!merged) return nullptr;
    
    merged->version = a->version > b->version ? a->version : b->version;
    merged->source_hash = a->source_hash;  // Assume same source
    merged->created_time = a->created_time < b->created_time ? a->created_time : b->created_time;
    merged->modified_time = get_timestamp();
    
    // Merge module-level stats
    merged->total_invocations = a->total_invocations + b->total_invocations;
    merged->total_branches = a->total_branches + b->total_branches;
    merged->total_calls = a->total_calls + b->total_calls;
    
    // Merge function profiles
    // First, count unique functions
    size_t const max_funcs = a->function_count + b->function_count;
    merged->functions = static_cast<decltype(merged->functions)>(vj_heap_calloc(max_funcs, sizeof(VjFunctionProfile*)));
    if (!merged->functions) {
        vj_heap_free(merged);
        return nullptr;
    }
    merged->function_capacity = max_funcs;
    
    // Add all functions from a
    for (size_t i = 0; i < a->function_count; i++) {
        VjFunctionProfile const* func_a = a->functions[i];

        // Find matching function in b
        VjFunctionProfile const* func_b = nullptr;
        for (size_t j = 0; j < b->function_count; j++) {
            if (b->functions[j]->func_idx == func_a->func_idx) {
                func_b = b->functions[j];
                break;
            }
        }
        
        // Create merged function profile
        VjFunctionProfile* func_merged = static_cast<VjFunctionProfile*>(vj_heap_calloc(1, sizeof(VjFunctionProfile)));
        if (!func_merged) continue;
        
        func_merged->func_idx = func_a->func_idx;
        func_merged->invocation_count = func_a->invocation_count;
        func_merged->execution_time_ns = func_a->execution_time_ns;
        
        if (func_b) {
            func_merged->invocation_count += func_b->invocation_count;
            func_merged->execution_time_ns += func_b->execution_time_ns;
        }
        
        // Copy call sites from a (simplified - just use a's data)
        if (func_a->call_site_count > 0) {
            func_merged->call_sites = static_cast<decltype(func_merged->call_sites)>(vj_heap_calloc(func_a->call_site_count, sizeof(VjCallSiteProfile)));
            if (func_merged->call_sites) {
                memcpy(func_merged->call_sites, func_a->call_sites, 
                       func_a->call_site_count * sizeof(VjCallSiteProfile));
                func_merged->call_site_count = func_a->call_site_count;
                func_merged->call_site_capacity = func_a->call_site_count;
            }
        }
        
        // Merge branch frequencies if both have data
        if (func_a->branch_count > 0) {
            func_merged->branches = static_cast<decltype(func_merged->branches)>(vj_heap_calloc(func_a->branch_count, sizeof(VjBranchProfile)));
            if (func_merged->branches) {
                memcpy(func_merged->branches, func_a->branches,
                       func_a->branch_count * sizeof(VjBranchProfile));
                func_merged->branch_count = func_a->branch_count;
                func_merged->branch_capacity = func_a->branch_count;
                
                // Add b's branch counts
                if (func_b && func_b->branch_count == func_a->branch_count) {
                    for (size_t j = 0; j < func_merged->branch_count; j++) {
                        func_merged->branches[j].taken_count += func_b->branches[j].taken_count;
                        func_merged->branches[j].not_taken_count += func_b->branches[j].not_taken_count;
                    }
                }
            }
        }
        
        merged->functions[merged->function_count++] = func_merged;
    }
    
    // Add functions only in b
    for (size_t i = 0; i < b->function_count; i++) {
        VjFunctionProfile const* func_b = b->functions[i];

        // Check if already added
        bool found = false;
        for (size_t j = 0; j < merged->function_count; j++) {
            if (merged->functions[j]->func_idx == func_b->func_idx) {
                found = true;
                break;
            }
        }
        
        if (!found) {
            VjFunctionProfile* func_merged = static_cast<VjFunctionProfile*>(vj_heap_calloc(1, sizeof(VjFunctionProfile)));
            if (!func_merged) continue;
            
            func_merged->func_idx = func_b->func_idx;
            func_merged->invocation_count = func_b->invocation_count;
            func_merged->execution_time_ns = func_b->execution_time_ns;
            
            merged->functions[merged->function_count++] = func_merged;
        }
    }
    
    return merged;
}

// ============================================================================
// Profile Utilities
// ============================================================================

void vj_profile_clear_all(VjProfileManager* mgr) {
    for (size_t i = 0; i < mgr->module_count; i++) {
        module_profile_destroy(mgr->modules[i]);
    }
    vj_heap_free(mgr->modules);
    
    mgr->modules = nullptr;
    mgr->module_count = 0;
    mgr->module_capacity = 0;
    
    memset(&mgr->stats, 0, sizeof(mgr->stats));
}

void vj_profile_clear_module(VjProfileManager* mgr, BCModule* module) {
    for (size_t i = 0; i < mgr->module_count; i++) {
        if (mgr->modules[i]->module == module) {
            module_profile_destroy(mgr->modules[i]);
            
            // Remove from array
            for (size_t j = i; j < mgr->module_count - 1; j++) {
                mgr->modules[j] = mgr->modules[j + 1];
            }
            mgr->module_count--;
            return;
        }
    }
}

bool vj_profile_validate(VjModuleProfile* profile, BCModule* module) {
    if (!profile || !module) return false;
    
    // Validate version compatibility
    if (profile->version > VJ_PGO_VERSION) {
        return false;  // Profile from newer version
    }
    
    // Compute current source hash from module
    uint64_t current_hash = 5381;
    
    // Hash module name
    if (module->name) {
        const char* p = module->name;
        while (*p) {
            current_hash = ((current_hash << 5) + current_hash) + (uint64_t)*p++;
        }
    }
    
    // Hash bytecode content
    for (size_t i = 0; i < module->code_size; i++) {
        current_hash = ((current_hash << 5) + current_hash) + module->code[i];
    }
    
    // Hash function count and signatures
    current_hash = ((current_hash << 5) + current_hash) + module->func_table.count;
    
    for (size_t i = 0; i < module->func_table.count; i++) {
        BCFuncDef const* func = &module->func_table.functions[i];
        current_hash = ((current_hash << 5) + current_hash) + func->code_offset;
        current_hash = ((current_hash << 5) + current_hash) + func->code_size;
        current_hash = ((current_hash << 5) + current_hash) + func->param_count;
    }
    
    // Compare hashes
    if (profile->source_hash != 0 && profile->source_hash != current_hash) {
        return false;  // Source has changed
    }
    
    // Validate function count matches
    if (profile->function_count > module->func_table.count) {
        return false;  // Profile has more functions than module
    }
    
    // Validate each function index is valid
    for (size_t i = 0; i < profile->function_count; i++) {
        if (profile->functions[i]->func_idx >= module->func_table.count) {
            return false;  // Invalid function index
        }
    }
    
    return true;
}

void vj_profile_print_summary(VjProfileManager* mgr, FILE* output) {
    fprintf(output, "=== Profile Manager Summary ===\n");
    fprintf(output, "Collecting: %s\n", mgr->is_collecting ? "yes" : "no");
    fprintf(output, "Modules: %zu\n", mgr->module_count);
    
    size_t total_functions = 0;
    size_t total_call_sites = 0;
    size_t total_branches = 0;
    size_t total_loops = 0;
    
    for (size_t i = 0; i < mgr->module_count; i++) {
        VjModuleProfile const* mod = mgr->modules[i];
        total_functions += mod->function_count;
        
        for (size_t j = 0; j < mod->function_count; j++) {
            VjFunctionProfile const* func = mod->functions[j];
            total_call_sites += func->call_site_count;
            total_branches += func->branch_count;
            total_loops += func->loop_count;
        }
    }
    
    fprintf(output, "Total Functions: %zu\n", total_functions);
    fprintf(output, "Total Call Sites: %zu\n", total_call_sites);
    fprintf(output, "Total Branches: %zu\n", total_branches);
    fprintf(output, "Total Loops: %zu\n", total_loops);
    
    fprintf(output, "\nSample Counts:\n");
    fprintf(output, "  Type Samples: %lu\n", (unsigned long)mgr->stats.type_samples);
    fprintf(output, "  Branch Samples: %lu\n", (unsigned long)mgr->stats.branch_samples);
    fprintf(output, "  Call Samples: %lu\n", (unsigned long)mgr->stats.call_samples);
    fprintf(output, "  Loop Samples: %lu\n", (unsigned long)mgr->stats.loop_samples);
    fprintf(output, "  Value Samples: %lu\n", (unsigned long)mgr->stats.value_samples);
}

void vj_profile_print_function(VjFunctionProfile* profile, FILE* output) {
    fprintf(output, "=== Function %u Profile ===\n", profile->func_idx);
    fprintf(output, "Invocations: %lu\n", (unsigned long)profile->invocation_count);
    fprintf(output, "Hot: %s\n", profile->is_hot ? "yes" : "no");
    fprintf(output, "Leaf: %s\n", profile->is_leaf ? "yes" : "no");
    fprintf(output, "Recursive: %s\n", profile->is_recursive ? "yes" : "no");
    
    if (profile->call_site_count > 0) {
        fprintf(output, "\nCall Sites:\n");
        for (size_t i = 0; i < profile->call_site_count; i++) {
            VjCallSiteProfile const* cs = &profile->call_sites[i];
            fprintf(output, "  @%u: %lu calls, %u callees\n",
                    cs->bytecode_offset,
                    (unsigned long)cs->call_count,
                    cs->callee_count);
        }
    }
    
    if (profile->branch_count > 0) {
        fprintf(output, "\nBranches:\n");
        for (size_t i = 0; i < profile->branch_count; i++) {
            VjBranchProfile const* br = &profile->branches[i];
            fprintf(output, "  @%u: %.1f%% taken\n", br->bytecode_offset,
                    br->taken_probability * 100.0F);
        }
    }
    
    if (profile->loop_count > 0) {
        fprintf(output, "\nLoops:\n");
        for (size_t i = 0; i < profile->loop_count; i++) {
            VjLoopProfile const* lp = &profile->loops[i];
            fprintf(output, "  @%u: avg %.1f iters, unroll=%u\n",
                    lp->loop_header_offset,
                    lp->avg_iterations,
                    lp->unroll_factor);
        }
    }
}

} // namespace vj::codegen
