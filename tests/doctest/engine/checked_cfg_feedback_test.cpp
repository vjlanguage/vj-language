#include "vj/checked_cfg_feedback.hpp"
#include "doctest/doctest.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <vector>

using namespace vj::engine::cpp;

static std::vector<std::size_t> indices(const std::vector<VjCppScalarCfgBlock>& blocks) {
    std::size_t size=0;
    for (const auto& block:blocks) size=std::max(size,static_cast<std::size_t>(block.id)+1);
    std::vector<std::size_t> result(size,SIZE_MAX);
    for (std::size_t index=0;index<blocks.size();++index) result[blocks[index].id]=index;
    return result;
}

// Independent dominance oracle: remove the target block and search for a
// remaining path from entry to source. It does not build dominator sets.
static bool reachable(const std::vector<VjCppScalarCfgBlock>& blocks,
                      const std::vector<std::size_t>& map,std::uint32_t entry,
                      std::uint32_t destination,std::uint32_t removed=UINT32_MAX) {
    std::vector<std::uint32_t> pending{entry};std::vector<bool> visited(blocks.size());
    while(!pending.empty()) {
        const auto id=pending.back();pending.pop_back();
        if(id==removed || id>=map.size() || map[id]>=blocks.size() || visited[map[id]])continue;
        if(id==destination)return true;
        visited[map[id]]=true;const auto& term=blocks[map[id]].terminator;
        if(term.kind==VJ_CPP_TERMINATOR_BRANCH || term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)
            pending.push_back(term.first_block);
        if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)pending.push_back(term.second_block);
    }
    return false;
}

static void check(const std::vector<VjCppScalarCfgBlock>& blocks,std::uint32_t entry) {
    const auto map=indices(blocks);
    const auto facts=CheckedCfgBackedges::derive<std::size_t>(blocks,map,entry);
    for(std::size_t index=0;index<blocks.size();++index) {
        const auto& source=blocks[index];
        for(const auto& target:blocks) {
            const auto& term=source.terminator;
            const bool edge=(term.kind==VJ_CPP_TERMINATOR_BRANCH && target.id==term.first_block) ||
                (term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH &&
                 (target.id==term.first_block || target.id==term.second_block));
            const bool expected=edge && blocks.size()<=64 && reachable(blocks,map,entry,source.id) &&
                !reachable(blocks,map,entry,source.id,target.id);
            // Fixtures keep all blocks reachable, preserving the previous
            // advisory algorithm's domain without redefining dead CFGs.
            REQUIRE_UNARY(reachable(blocks,map,entry,source.id));
            REQUIRE_UNARY(facts.observes(source,index,target.id)==expected);
        }
        REQUIRE_UNARY(!facts.observes(source,index,UINT32_MAX));
    }
    REQUIRE_UNARY(!facts.observes(blocks.front(),blocks.size(),entry));
}

TEST_CASE("Checked CFG feedback tracks dominating backedges and generation isolation") {
    // An authenticated suspend/resume edge is advisory feedback too. It is
    // admitted only when the resume target dominates the suspend block.
    const std::vector<VjCppScalarCfgBlock> suspended={
        {.id=0,.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.first_block=0}},
    };
    const auto suspended_facts=CheckedCfgBackedges::derive<std::size_t>(suspended,indices(suspended),0);
    REQUIRE_UNARY(suspended_facts.observes_resume(suspended.front(),0,0));
    REQUIRE_UNARY(!suspended_facts.observes(suspended.front(),0,0));
    // Sparse IDs and intentionally shuffled storage order. 3->11 is a
    // numerically increasing true backedge; 11->2 decreases but is forward.
    std::vector<VjCppScalarCfgBlock> loop={
        {.id=3,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=11}},
        {.id=11,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.first_block=3,.second_block=2}},
        {.id=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN}},
        {.id=7,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=11}}};
    check(loop,7);
    check({{.id=9,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.first_block=9,.second_block=9}}},9);
    // Cross edges in an irreducible SCC are not necessarily dominance edges.
    check({{.id=0,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.first_block=1,.second_block=2}},
           {.id=1,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=2}},
           {.id=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}}},0);
    for(const auto count:{1u,63u,64u,65u}) {
        std::vector<VjCppScalarCfgBlock> ring(count);
        for(std::uint32_t index=0;index<count;++index) {
            ring[index].id=index;ring[index].terminator.kind=VJ_CPP_TERMINATOR_BRANCH;
            ring[index].terminator.first_block=(index+1)%count;
        }
        check(ring,0);
    }
    const auto old_blocks=loop;
    auto old=std::make_shared<const CheckedCfgBackedges>(CheckedCfgBackedges::derive<std::size_t>(loop,indices(loop),7));
    REQUIRE_UNARY(old->observes(loop[0],0,11));
    loop[3].terminator.first_block=3; // New entry now reaches 3 before 11.
    auto replacement=CheckedCfgBackedges::derive<std::size_t>(loop,indices(loop),7);
    REQUIRE_UNARY(!replacement.observes(loop[0],0,11));
    REQUIRE_UNARY(old->observes(old_blocks[0],0,11));
    check(loop,7);
    // Invalid or aliased ID maps and invalid successors must not publish
    // partial feedback, even when some earlier edges were valid.
    const auto rejects=[&](const auto& blocks,const auto& map,std::uint32_t entry) {
        const auto facts=CheckedCfgBackedges::derive<std::size_t>(blocks,map,entry);
        for(std::size_t index=0;index<blocks.size();++index)
            for(const auto& target:blocks)
                REQUIRE_UNARY(!facts.observes(blocks[index],index,target.id));
    };
    auto map=indices(loop);map[loop[0].id]=loop.size();rejects(loop,map,7);
    map=indices(loop);map[loop[0].id]=map[loop[1].id];rejects(loop,map,7);
    map=indices(loop);rejects(loop,map,UINT32_MAX);
    map.resize(1);rejects(loop,map,0);
    auto malformed=loop;malformed[0].terminator.first_block=100;
    rejects(malformed,indices(malformed),7);
    malformed=loop;malformed[1].terminator.second_block=100;
    rejects(malformed,indices(malformed),7);
    // All nodes stay reachable through the first-successor ring, while a
    // deterministic second successor adds cross edges and nested cycles.
    std::uint32_t state=0x12345678;
    for(std::uint32_t count=2;count<=12;++count) {
        for(unsigned round=0;round<8;++round) {
            std::vector<VjCppScalarCfgBlock> blocks(count);
            for(std::uint32_t index=0;index<count;++index) {
                state=state*1664525u+1013904223u;
                auto& block=blocks[index];block.id=index*3+2;
                block.terminator.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH;
                block.terminator.first_block=((index+1)%count)*3+2;
                block.terminator.second_block=(state%count)*3+2;
            }
            std::reverse(blocks.begin(),blocks.end());check(blocks,2);
        }
    }
    REQUIRE_UNARY(!CheckedCfgBackedges::derive<std::size_t>({}, {}, 0).observes({},0,0));
    std::cout<<"checked CFG successor facts match independent path-removal oracle\n";
}
