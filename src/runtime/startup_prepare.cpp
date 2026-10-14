#include "vj/startup_prepare.hpp"
#include "vj/bytecode.hpp"
#include "vj/types.hpp"

#include "utils/vj_alloc.hpp"
#include "vj/vm_call_value_impl.hpp"
#include "vm/vm_call_value_internal.hpp"
#include "vj/vm_closure_impl.hpp"
#include "vj/runtime_feedback.hpp"

#include <cstring>

namespace {

bool materialize_startup_image_checksum(const BCModule* module) {
    if (!module) return false;
    size_t serialized_size = 0;
    uint8_t* serialized = bc_serialize_startup_image(module, &serialized_size);
    if (!serialized || serialized_size < 12) {
        if (serialized) vj_heap_free(serialized);
        return false;
    }
    uint32_t checksum = 0;
    for (size_t byte = 0; byte < sizeof(checksum); ++byte) {
        checksum |= static_cast<uint32_t>(serialized[8 + byte]) << (byte * 8);
    }
    vj_heap_free(serialized);
    if (checksum == 0) return false;
    // The prepared state records function identities against the exact
    // startup-image payload. The in-memory linker module has no file header
    // checksum yet, and the ordinary deployment checksum describes a
    // different (non-compact) serialization. Publish the exact startup-image
    // identity before the preparation VM creates function values.
    const_cast<BCModule*>(module)->header.checksum = checksum;
    return true;
}

bool is_qualified_lifecycle_function(const char* name, const char* local_name) {
    if (!name || !local_name) return false;
    const size_t name_length = std::strlen(name);
    const size_t local_length = std::strlen(local_name);
    const size_t separator_length = 2;
    return name_length > separator_length + local_length &&
           std::memcmp(name + name_length - local_length, local_name, local_length) == 0 &&
           std::memcmp(name + name_length - local_length - separator_length, "::",
                       separator_length) == 0;
}

bool prepare_named_lifecycle_function(VjVM* vm, const BCModule* module,
                                      const VjStartupPrepareConfig& config,
                                      const char* local_name, size_t* selected_count,
                                      size_t* executed_count, uint32_t skip_function_index,
                                      const char** failure_reason) {
    if (!vm || !module || !config.initializer_policy || !local_name || !selected_count ||
        !executed_count) {
        return false;
    }

    for (size_t index = 0; index < module->func_table.count; ++index) {
        if (index == skip_function_index) continue;
        const BCFuncDef* function = bc_func_get(module, static_cast<uint32_t>(index));
        const BCConstant* name_constant =
            function ? bc_const_get(module, function->name_idx) : nullptr;
        const char* name = name_constant && name_constant->type == BC_TYPE_STRING
                               ? bc_const_get_string(module, name_constant)
                               : nullptr;
        if (!name || !is_qualified_lifecycle_function(name, local_name) ||
            !config.initializer_policy(name, config.initializer_policy_context)) {
            continue;
        }

        ++*selected_count;
        VjClosure* lifecycle =
            vj::vm::vj_vm_get_module_function_impl(vm, const_cast<BCModule*>(module),
                                                   static_cast<uint32_t>(index));
        VjValue result{};
        if (!lifecycle || vj::vm::vj_vm_call_value_impl(vm, vj_value_closure(lifecycle), nullptr, 0, &result) !=
                                VJ_RESULT_OK) {
            if (failure_reason) *failure_reason = "a selected lifecycle function failed";
            return false;
        }
        ++*executed_count;
    }
    return true;
}

bool prepare_initializers(VjVM* vm, const BCModule* module,
                          const VjStartupPrepareConfig& config,
                          const char** failure_reason) {
    if (failure_reason) *failure_reason = nullptr;
    if (!config.initializer_policy) {
        if (failure_reason) *failure_reason = "initializer policy is missing";
        return false;
    }
    size_t selected_count = 0;
    size_t executed_count = 0;
    // The compiler-generated preparation wrapper owns source-level global
    // initialization. It is deliberately not part of the public initializer
    // selection: treating it as an ordinary wildcard entry can recurse into
    // the lifecycle boundary. Run the wrapper once, before module initializers
    // and before the user hook, so hooks observe the same initialized globals
    // as ordinary __vj_init execution.
    const bool has_user_prepare =
        bc_func_find(module, "__vj_generated_prepare") != UINT32_MAX;
    if (has_user_prepare) {
        const uint32_t generated_prepare_index =
            bc_func_find(module, "__vj_generated_prepare");
        VjClosure* generated_prepare = vj::vm::vj_vm_get_module_function_impl(
            vm, const_cast<BCModule*>(module), generated_prepare_index);
        VjValue result{};
        if (!generated_prepare ||
            vj::vm::vj_vm_call_value_impl(vm, vj_value_closure(generated_prepare), nullptr, 0, &result) !=
                VJ_RESULT_OK) {
            if (failure_reason) *failure_reason = "generated preparation failed";
            return false;
        }
    }
    // The preparation VM follows the same lifecycle boundary as a snapshot
    // builder: dependency/module initialization must establish imported
    // globals before the application-specific preparation hook observes or
    // replaces them.  Calling __vj_prepare first lets a later module init
    // silently erase the object graph that the image is meant to capture.
    for (size_t index = 0; index < module->initializer_count; ++index) {
        const char* name = module->initializer_names[index];
        // Lifecycle hooks are selected and invoked by the dedicated path
        // below. Never execute them as ordinary module initializers as well;
        // wildcard selection must not turn one explicit preparation hook into
        // two calls.
        if (name && (std::strcmp(name, "__vj_prepare") == 0 ||
                     std::strcmp(name, "__vj_generated_prepare") == 0 ||
                     is_qualified_lifecycle_function(name, "__vj_prepare"))) {
            continue;
        }
        if (!name || !config.initializer_policy ||
            !config.initializer_policy(name, config.initializer_policy_context)) {
            continue;
        }
        ++selected_count;
        VjValue result{};
        if (vj_vm_call(vm, name, nullptr, 0, &result) != VJ_RESULT_OK) {
            if (failure_reason) *failure_reason = "an initializer call failed";
            return false;
        }
        ++executed_count;
    }
    uint32_t prepare_index = UINT32_MAX;
    const bool prepare_requested =
        config.initializer_policy("__vj_prepare", config.initializer_policy_context);
    const size_t prepare_selected_before = selected_count;
    if (prepare_requested) {
        prepare_index = bc_func_find(module, "__vj_prepare");
        if (prepare_index != UINT32_MAX) {
            VjClosure* prepare = vj::vm::vj_vm_get_module_function_impl(
                vm, const_cast<BCModule*>(module), prepare_index);
            VjValue result{};
            if (!prepare || vj::vm::vj_vm_call_value_impl(vm, vj_value_closure(prepare), nullptr, 0, &result) !=
                    VJ_RESULT_OK) {
                if (failure_reason) *failure_reason = "__vj_prepare is missing or failed";
                return false;
            }
            ++selected_count;
            ++executed_count;
        }
    }
    if (!prepare_named_lifecycle_function(vm, module, config, "__vj_prepare", &selected_count,
                                          &executed_count, prepare_index, failure_reason)) {
        return false;
    }
    if (prepare_requested && selected_count == prepare_selected_before) {
        if (failure_reason) *failure_reason = "__vj_prepare is missing";
        return false;
    }
    // A policy that names an entry not represented by the module's explicit
    // initializer table is not a preparation contract. Reject it instead of
    // silently producing an image whose state was never initialized.
    if (selected_count != executed_count) {
        if (failure_reason) *failure_reason = "initializer execution count mismatch";
        return false;
    }
    if (selected_count == 0) {
        if (failure_reason) *failure_reason = "no initializer was selected";
        return false;
    }
    return true;
}

} // namespace

VjStartupPrepareConfig vj_startup_prepare_default_config(void) {
    return VjStartupPrepareConfig{
        .native_symbol_resolver = nullptr,
        .native_symbol_resolver_context = nullptr,
        // A preparation hook is allowed to use pure standard-library
        // operations such as fs.scriptDir and env.get.  Native capabilities
        // are registrations only; live resources remain rejected by the
        // startup-state serializer and never become image-owned state.
        .stdlib_capabilities = VJ_VM_STDLIB_ALL,
        .initializer_policy = nullptr,
        .initializer_policy_context = nullptr,
        .state_selector = nullptr,
        .state_selector_context = nullptr,
    };
}

VjStartupImageStatus vj_startup_image_prepare_module(
    const BCModule* module,
    const VjStartupPrepareConfig* supplied_config,
    const char* image_path) {
    if (!module || !image_path) return VJ_STARTUP_IMAGE_INVALID_ARGUMENT;
    const VjStartupPrepareConfig config = supplied_config
        ? *supplied_config
        : vj_startup_prepare_default_config();

    if (!materialize_startup_image_checksum(module)) {
        return VJ_STARTUP_IMAGE_PREPARATION_REJECTED;
    }

    VjVMConfig vm_config = vj_vm_default_config();
    vm_config.native_symbol_resolver = config.native_symbol_resolver;
    vm_config.native_symbol_resolver_context = config.native_symbol_resolver_context;
    vm_config.stdlib_capabilities = config.stdlib_capabilities;
    // Prepared-image construction executes the linked artifact in an
    // isolated VM. Linked calls carry authenticated qualified function names
    // and resolve through the VM function-identity index; without the same
    // lazy publication policy used by ordinary artifact execution, private
    // forward calls are incorrectly treated as ordinary globals and fail
    // during __vj_prepare.
    vm_config.lazy_function_publication = true;
    if (config.native_symbol_resolver) {
        vm_config.native_argument_scope_begin =
            reinterpret_cast<VjVMNativeArgumentScopeFn>(config.native_symbol_resolver(
                "vj_native_argument_scope_begin", config.native_symbol_resolver_context));
        vm_config.native_argument_scope_end =
            reinterpret_cast<VjVMNativeArgumentScopeFn>(config.native_symbol_resolver(
                "vj_native_argument_scope_end", config.native_symbol_resolver_context));
    }
    VjVM* vm = vj_vm_create_with_config(&vm_config);
    if (!vm) return VJ_STARTUP_IMAGE_IO_ERROR;

    VjStartupImageStatus status = VJ_STARTUP_IMAGE_OK;
    const char* failure_reason = nullptr;
    // Publish dependency descriptors before VM admission so function call
    // contracts bind to stable runtime type IDs before __vj_prepare creates
    // typed handler objects.
    bool metadata_ready = true;
    // A linked module can carry dependency-owned type descriptors in its
    // call-type graph table.  The ordinary application runner registers these
    // artifacts as dependencies are admitted; the isolated preparation VM
    // must perform the same publication before __vj_prepare builds typed
    // handler objects.  Otherwise valid objects are rejected as type_id-only
    // values with no registry descriptor.
    for (size_t index = 0; metadata_ready && index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (graph.size == 24) continue;
        if (!graph.data || graph.size == 0 ||
            !vj_metadata_register_artifact(graph.data, graph.size)) {
            metadata_ready = false;
        }
    }
    // The compiler and linker may have torn down their process-local metadata
    // registry before preparation starts. Re-register the exact linked
    // artifact at the preparation boundary so typed objects receive metadata
    // owned by this VM lifetime.
    if (metadata_ready && module->metadata_size > 0) {
        metadata_ready = vj_metadata_register_artifact(module->metadata, module->metadata_size);
    }
    const bool module_loaded = vj_vm_load_module(vm, const_cast<BCModule*>(module)) == VJ_RESULT_OK;
    if (!module_loaded || !metadata_ready ||
        vj_vm_select_entry_module(vm, const_cast<BCModule*>(module)) != VJ_RESULT_OK ||
        !prepare_initializers(vm, module, config, &failure_reason)) {
        status = VJ_STARTUP_IMAGE_PREPARATION_REJECTED;
    } else {
        // A prepared image must have a process-local handoff point. Ordinary
        // top-level execution is intentionally not accepted as a substitute:
        // it would make it impossible to prove that sockets, credentials, and
        // other external resources are opened only after restoration.
        VjValue deserialize_main = vj_value_null();
        if (!vj_vm_get_global(vm, "__vj_deserialize_main", &deserialize_main) ||
            (!vj_is_function(deserialize_main) && !vj_is_closure(deserialize_main))) {
            vj_vm_destroy(vm);
            return VJ_STARTUP_IMAGE_PREPARATION_REJECTED;
        }
        uint8_t* state = nullptr;
        size_t state_size = 0;
        const VjStartupStateStatus state_status =
            vj_startup_state_serialize_selected_with_feedback(
                vm, config.state_selector, config.state_selector_context,
                &state, &state_size);
        if (state_status != VjStartupStateStatus::VJ_STARTUP_STATE_OK) {
            status = VJ_STARTUP_IMAGE_PREPARATION_REJECTED;
        } else {
            status = vj_startup_image_write_prepared(
                module, state, state_size, image_path);
        }
        vj_startup_state_free(state);
    }
    vj_vm_destroy(vm);
    return status;
}
