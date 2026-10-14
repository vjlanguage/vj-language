/**
 * @file codegen_passes.cpp
 * @brief PIMPL implementations for vj::codegen optimizer pass wrappers (Week 16 Day 79).
 */

#include "vj/codegen/codegen.hpp"

#include <memory>
#include <cstddef>
#include <string>
#include <cstdint>
#include <utility>
#include <vector>
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/loop_opt.hpp"
#include "vj/pgo.hpp"

namespace vj::codegen {

struct PassManager::Impl {
    std::vector<std::unique_ptr<OptPass>> passes;
};

PassManager::PassManager() : impl_(std::make_unique<Impl>()) {}
PassManager::~PassManager() = default;
PassManager::PassManager(PassManager&&) noexcept = default;
PassManager& PassManager::operator=(PassManager&&) noexcept = default;

void PassManager::add_pass(std::unique_ptr<OptPass> pass) {
    if (pass && impl_) {
        impl_->passes.push_back(std::move(pass));
    }
}

bool PassManager::run_once(IRModule& module) {
    if (!impl_) {
        return false;
    }
    bool changed = false;
    for (const auto& pass : impl_->passes) {
        changed = pass->run(module) || changed;
    }
    return changed;
}

bool PassManager::run_to_fixpoint(IRModule& module, size_t max_iterations) {
    bool changed_any = false;
    for (size_t i = 0; i < max_iterations; ++i) {
        bool const changed = run_once(module);
        changed_any = changed_any || changed;
        if (!changed) {
            break;
        }
    }
    return changed_any;
}

size_t PassManager::pass_count() const {
    return impl_ ? impl_->passes.size() : 0;
}

struct LoopOptimizationPass::Impl {
    LoopOptConfig config;
};

LoopOptimizationPass::LoopOptimizationPass()
    : impl_(std::make_unique<Impl>(Impl{loop_opt_default_config()})) {}

LoopOptimizationPass::~LoopOptimizationPass() = default;

std::string LoopOptimizationPass::name() const {
    return "loop-opt";
}

bool LoopOptimizationPass::run(IRModule& module) {
    if (!impl_) {
        return false;
    }
    bool changed = false;
    for (IRFunction* fn = module.first_function; fn; fn = fn->next) {
        LoopOptStats stats{};
        changed = loop_opt_function(fn, &impl_->config, &stats) || changed;
    }
    return changed;
}

struct ProfileGuidedOptPass::Impl {
private:
    VjProfileConfig config;
    std::unique_ptr<VjProfileManager, void (*)(VjProfileManager*)> manager;

public:
    Impl()
        : config(vj_profile_default_config()),
          manager(vj_profile_manager_create_with_config(&config), &vj_profile_manager_destroy) {}

    VjProfileManager* profile_manager() const { return manager.get(); }
};

ProfileGuidedOptPass::ProfileGuidedOptPass() : impl_(std::make_unique<Impl>()) {}

ProfileGuidedOptPass::~ProfileGuidedOptPass() = default;
ProfileGuidedOptPass::ProfileGuidedOptPass(ProfileGuidedOptPass&&) noexcept = default;
ProfileGuidedOptPass& ProfileGuidedOptPass::operator=(ProfileGuidedOptPass&&) noexcept = default;

std::string ProfileGuidedOptPass::name() const {
    return "pgo";
}

bool ProfileGuidedOptPass::run(IRModule& module) {
    if (!impl_ || !impl_->profile_manager()) {
        return false;
    }

    bool changed = false;
    uint32_t func_idx = 0;
    auto fn_view = vj::IRModuleView{&module}.first_function();
    while (fn_view) {
        if (fn_view.name().empty()) {
            fn_view = fn_view.next();
            ++func_idx;
            continue;
        }

        const uint64_t hot_threshold = 100;
        VjFunctionProfile* profile =
            vj_profile_get_function(impl_->profile_manager(), nullptr, func_idx);
        if (profile && vj_profile_is_hot_function(profile, hot_threshold)) {
            changed = true;
        }
        fn_view = fn_view.next();
        ++func_idx;
    }

    return changed;
}

}  // namespace vj::codegen
