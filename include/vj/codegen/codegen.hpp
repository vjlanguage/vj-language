#pragma once
/**
 * @file codegen/codegen.hpp
 * @brief C++20 optimizer pass abstractions for codegen migration
 *
 * Heavy IR/PGO includes live in codegen_passes.cpp (PIMPL) so TUs that only
 * need PassManager wiring do not parse ir.h / pgo.hpp.
 */

#include <memory>
#include <functional>
#include <string>
#include <utility>

struct IRModule;

namespace vj::codegen {

/**
 * @class OptPass
 * @brief Abstract optimizer pass over an IRModule.
 *
 * Concrete passes (`LoopOptimizationPass`, `ProfileGuidedOptPass`, …) implement
 * `run()` and are orchestrated by `PassManager`.
 */
class OptPass {
   public:
    virtual ~OptPass() = default;
    OptPass() = default;
    OptPass(const OptPass&) = delete;
    OptPass& operator=(const OptPass&) = delete;
    OptPass(OptPass&&) = default;
    OptPass& operator=(OptPass&&) = default;
    virtual std::string name() const = 0;
    virtual bool run(IRModule& module) = 0;
};

/**
 * @class LambdaPass
 * @brief C++-native pass adapter for typed module callbacks.
 *
 * This keeps callback ownership in the C++ pass object.  The legacy C pass
 * table remains an ABI boundary, but C++ pipelines can compose passes without
 * constructing a C descriptor or carrying `void*` userdata.
 */
class LambdaPass final : public OptPass {
   public:
    using Function = std::function<bool(IRModule&)>;

    LambdaPass(std::string name, Function function)
        : name_(std::move(name)), function_(std::move(function)) {}

    std::string name() const override { return name_; }

    bool run(IRModule& module) override {
        return function_ ? function_(module) : false;
    }

   private:
    std::string name_;
    Function function_;
};

/**
 * @class PassManager
 * @brief Ordered collection of optimizer passes with fixpoint iteration.
 *
 * Implementation is hidden behind PIMPL (`codegen_passes.cpp`) so callers do not
 * include heavy IR headers.
 */
class PassManager {
   public:
    PassManager();
    ~PassManager();
    PassManager(const PassManager&) = delete;
    PassManager& operator=(const PassManager&) = delete;
    PassManager(PassManager&&) noexcept;
    PassManager& operator=(PassManager&&) noexcept;

    void add_pass(std::unique_ptr<OptPass> pass);
    bool run_once(IRModule& module);
    bool run_to_fixpoint(IRModule& module, size_t max_iterations = 8);
    size_t pass_count() const;

   private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

class LoopOptimizationPass final : public OptPass {
   public:
    LoopOptimizationPass();
    ~LoopOptimizationPass() override;

    std::string name() const override;
    bool run(IRModule& module) override;

   private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

class ProfileGuidedOptPass final : public OptPass {
   public:
    ProfileGuidedOptPass();
    ~ProfileGuidedOptPass() override;
    ProfileGuidedOptPass(const ProfileGuidedOptPass&) = delete;
    ProfileGuidedOptPass& operator=(const ProfileGuidedOptPass&) = delete;
    ProfileGuidedOptPass(ProfileGuidedOptPass&&) noexcept;
    ProfileGuidedOptPass& operator=(ProfileGuidedOptPass&&) noexcept;

    std::string name() const override;
    bool run(IRModule& module) override;

   private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace vj::codegen
