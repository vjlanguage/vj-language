#pragma once

#include "vj/component_scalar_cfg_abi.h"
#include "vj/component_candidate_allocator.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace vj::engine::cpp {

// Immutable derived facts in a checked FunctionPlan. The body's identity and
// publication are owned by that plan, not by an activation or a second cache.
class CheckedCfgBackedges final {
    using ByteVector = std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>>;
    ByteVector successors_;
    ByteVector resume_successors_;
public:
    explicit CheckedCfgBackedges(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : successors_(ComponentCandidateAllocator<std::uint8_t>{memory}),
          resume_successors_(ComponentCandidateAllocator<std::uint8_t>{std::move(memory)}) {}
    template<class Index>
    static CheckedCfgBackedges derive(std::span<const VjCppScalarCfgBlock> blocks,
                                      std::span<const Index> indices,
                                      std::uint32_t entry,
                                      std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        CheckedCfgBackedges result(std::move(memory));
        const auto count=blocks.size();
        // Preserve the existing bounded advisory-feedback policy. Larger
        // functions still execute normally, without this derived observation.
        if(!count || count>64 || entry>=indices.size() || indices[entry]>=count)return result;
        for(std::size_t index=0;index<count;++index) {
            if(blocks[index].id>=indices.size() || indices[blocks[index].id]!=index)return result;
            const auto& term=blocks[index].terminator;
            const auto valid=[&](std::uint32_t target) {
                return target<indices.size() && indices[target]<count && blocks[indices[target]].id==target;
            };
            if((term.kind==VJ_CPP_TERMINATOR_BRANCH || term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) &&
                !valid(term.first_block))return result;
            if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH && !valid(term.second_block))return result;
            if(term.kind==VJ_CPP_TERMINATOR_SUSPEND && !valid(term.first_block))return result;
        }
        if(blocks[indices[entry]].id!=entry)return result;
        std::array<std::uint64_t,64> dominators{},predecessors{};
        const auto all=count==64?UINT64_MAX:((UINT64_C(1)<<count)-1);
        const auto entry_index=indices[entry];
        for(std::size_t index=0;index<count;++index) {
            const auto& term=blocks[index].terminator;
            if(term.kind==VJ_CPP_TERMINATOR_BRANCH || term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)
                predecessors[indices[term.first_block]]|=UINT64_C(1)<<index;
            if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)
                predecessors[indices[term.second_block]]|=UINT64_C(1)<<index;
            if(term.kind==VJ_CPP_TERMINATOR_SUSPEND)
                predecessors[indices[term.first_block]]|=UINT64_C(1)<<index;
            dominators[index]=index==entry_index?(UINT64_C(1)<<index):all;
        }
        bool changed=true;
        while(changed) {
            changed=false;
            for(std::size_t index=0;index<count;++index) {
                if(index==entry_index)continue;
                auto next=predecessors[index]?all:0;
                for(std::size_t previous=0;previous<count;++previous)
                    if(predecessors[index]&(UINT64_C(1)<<previous))next&=dominators[previous];
                next|=UINT64_C(1)<<index;
                if(next!=dominators[index]){dominators[index]=next;changed=true;}
            }
        }
        for(std::size_t index=0;index<count;++index) {
            const auto& term=blocks[index].terminator;
            std::uint8_t flags=0;
            if((term.kind==VJ_CPP_TERMINATOR_BRANCH || term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) &&
                (dominators[index]&(UINT64_C(1)<<indices[term.first_block])))flags|=1;
            if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH &&
                (dominators[index]&(UINT64_C(1)<<indices[term.second_block])))flags|=2;
            if(flags) {
                // Acyclic functions retain no additional heap allocation.
                if(result.successors_.empty())result.successors_.resize(count);
                result.successors_[index]=flags;
            }
            if(term.kind==VJ_CPP_TERMINATOR_SUSPEND &&
               (dominators[index]&(UINT64_C(1)<<indices[term.first_block]))) {
                if(result.resume_successors_.empty())result.resume_successors_.resize(count);
                result.resume_successors_[index]=1;
            }
        }
        return result;
    }
    template<class Index,std::size_t BlockCount,std::size_t IndexCount>
    static CheckedCfgBackedges derive(const std::array<VjCppScalarCfgBlock,BlockCount>& blocks,
                                      const std::array<Index,IndexCount>& indices,
                                      std::uint32_t entry,
                                      std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        return derive(std::span<const VjCppScalarCfgBlock>(blocks),
            std::span<const Index>(indices),entry,std::move(memory));
    }

    [[nodiscard]] bool observes(const VjCppScalarCfgBlock& block,std::size_t index,
                                std::uint32_t target) const noexcept {
        if(index>=successors_.size())return false;
        const auto& term=block.terminator;
        if(term.kind!=VJ_CPP_TERMINATOR_BRANCH && term.kind!=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)return false;
        const auto flags=successors_[index];
        return ((flags&1) && target==term.first_block) ||
            (term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH && (flags&2) && target==term.second_block);
    }

    [[nodiscard]] bool observes_resume(const VjCppScalarCfgBlock& block,std::size_t index,
                                        std::uint32_t target) const noexcept {
        if(index>=resume_successors_.size() || !resume_successors_[index] ||
           block.terminator.kind!=VJ_CPP_TERMINATOR_SUSPEND)
            return false;
        return target==block.terminator.first_block;
    }
};

} // namespace vj::engine::cpp
