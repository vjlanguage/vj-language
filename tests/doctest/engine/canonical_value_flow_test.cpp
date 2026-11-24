#include "doctest/doctest.h"
#include "vj/value_construction.hpp"
#include "vj/value_store.hpp"
#include <type_traits>

using namespace vj::engine::cpp;
namespace vj::engine::cpp {
class ComponentNativeInvocationFixture {
public:
    template<class Call> static bool execute(RegisteredComponentFrame& token,Call&& call,std::string& error){
        return token.frame()->execute(&token,std::forward<Call>(call),error);
    }
    static bool prune(ComponentFrame& frame,const std::vector<std::uint8_t>& live,std::string& error){
        return frame.retain_live(live,error);
    }
};
}
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){
    CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());
    if(kind==IR_TYPE_STRUCT)for(std::size_t i=0;i<n.children.size();++i){
        const auto name="field"+std::to_string(i);n.field_names.emplace_back(name.data(),name.size());
    }
    return n;
}
struct Heap {
    ValueStore values;std::size_t validations=0;
    static bool validate(void* p,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error){
        auto& h=*static_cast<Heap*>(p);++h.validations;REQUIRE((shapes.graph().nodes()[shape].kind==IR_TYPE_STRING));
        return h.values.string_view(value,error).has_value();
    }
};
TEST_CASE("canonical component value flow preserves ownership and roots") {
    using B=ComponentFrame::ExecutionBorrow;
    static_assert(!std::is_copy_constructible_v<B::CanonicalValue> && !std::is_move_constructible_v<B::CanonicalValue>);
    std::string error;auto variant=node(IR_TYPE_STRUCT,{1,6});variant.name="Choice";variant.defining_module="flow";
    variant.has_declaration_offset=true;variant.declaration_offset=1;variant.is_variant=true;variant.variant_tags={7,9};
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRUCT,{8,2,3,4,5,6,7}),node(IR_TYPE_I64),node(IR_TYPE_I1),
        node(IR_TYPE_STRING),node(IR_TYPE_NULLABLE,{8}),variant,node(IR_TYPE_VOID),node(IR_TYPE_STRUCT,{1,3}),node(IR_TYPE_I64)},{0},error);REQUIRE((graph && graph->equivalent(1,8)));
    auto layouts=CheckedValueLayouts::build(std::move(*graph),4096,error);REQUIRE((layouts));
    auto owner=std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    auto heap=std::make_shared<Heap>();auto refs=std::make_shared<const ComponentReferenceOwner>(
        ComponentReferenceOwner{heap->values.arena_id(),7,heap,Heap::validate});auto roots=std::make_shared<ConstructionRoots>(refs);
    const auto type=[&](unsigned i){return *owner->graph().identity(i);};
    const std::uint32_t types[]{type(0),type(1),type(2),type(3),type(4),type(5),type(6),type(7),type(0),type(0)};
    auto layout=ComponentFrameLayout::freeze(owner,types,4096,error);REQUIRE((layout));
    const auto make=[&]{std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(layout,refs,error));REQUIRE((frame));
        auto token=RegisteredComponentFrame::create(roots,frame,error);REQUIRE((token));return token;};
    auto token=make(),foreign=make();auto frame=token->frame();
    const auto text=*heap->values.make_string("retained projection",error);
    const auto& record=owner->layouts()[0];std::vector<std::uint64_t> words(record.words);
    words[record.child_offsets[0]]=UINT64_MAX;words[record.child_offsets[1]]=1;words[record.child_offsets[2]]=text.payload;
    const auto optional=record.child_offsets[3];words[optional]=1;words[optional+owner->layouts()[4].child_offsets[0]]=64;
    const auto choice=record.child_offsets[4];words[choice]=7;words[choice+owner->layouts()[5].child_offsets[0]]=87;
    const auto nested=record.child_offsets[6];words[nested]=23;words[nested+1]=text.payload;
    REQUIRE((frame->publish(0,words,error)));auto validations=heap->validations;
    REQUIRE((ComponentNativeInvocationFixture::execute(*token,[&](B& borrow){
        REQUIRE((!borrow.with_value(9,[&](const auto&){return true;},error)));error.clear();
        for(unsigned child=0;child<7;++child){
            REQUIRE((borrow.with_value(0,[&](const auto& input){return borrow.with_child(input,child,[&](const auto& value){
                return borrow.publish(child+1,value,error);
            },error);},error)));
        }
        REQUIRE((borrow.with_value(0,[&](const auto& input){
            REQUIRE((!borrow.with_child(input,7,[&](const auto&){return true;},error)));error.clear();
            return borrow.publish(8,input,error);
        },error)));
        REQUIRE((borrow.with_value(7,[&](const auto& input){return borrow.with_child(input,1,[&](const auto& value){
            REQUIRE((!borrow.publish(1,value,error)));error.clear();return borrow.publish(3,value,error);
        },error);},error)));
        REQUIRE((borrow.with_value(4,[&](const auto& input){return borrow.with_child(input,0,[&](const auto& value){
            return borrow.publish(1,value,error);
        },error);},error)));
        REQUIRE((borrow.with_value(5,[&](const auto& input){
            REQUIRE((!borrow.with_child(input,1,[&](const auto&){return true;},error)));error.clear();
            return borrow.with_child(input,0,[&](const auto& value){return borrow.publish(1,value,error);},error);
        },error)));
        REQUIRE((borrow.with_value(3,[&](const auto& input){
            REQUIRE((ComponentNativeInvocationFixture::execute(*foreign,[&](B& other){
                REQUIRE((!other.publish(3,input,error)));error.clear();return true;
            },error)));
            REQUIRE((!borrow.with_child(input,0,[&](const auto&){return true;},error)));error.clear();
            return borrow.publish(3,input,error); // Overlap-safe identical source/destination.
        },error)));
        REQUIRE((borrow.with_value(1,[&](const auto& input){
            REQUIRE((borrow.publish_scalar(1,99,error)));
            REQUIRE((!borrow.publish(1,input,error)));error.clear();return true;
        },error)));
        REQUIRE((borrow.with_value(2,[&](const auto& input){
            const std::uint64_t bad[]{2};REQUIRE((!borrow.publish(2,bad,error)));error.clear();
            return borrow.publish(2,input,error); // Failed publication does not invalidate prior evidence.
        },error)));
        const std::uint64_t absent[]{0,UINT64_MAX};REQUIRE((borrow.publish(4,absent,error)));
        REQUIRE((borrow.with_value(4,[&](const auto& input){
            REQUIRE((!borrow.with_child(input,0,[&](const auto&){return true;},error)));error.clear();return true;
        },error)));
        const auto& v=owner->layouts()[5];std::vector<std::uint64_t> empty(v.words,UINT64_MAX);empty[0]=9;REQUIRE((borrow.publish(5,empty,error)));
        REQUIRE((borrow.with_value(5,[&](const auto& input){return borrow.with_child(input,1,[&](const auto& value){
            REQUIRE((value.words().empty()));return borrow.publish(6,value,error);
        },error);},error)));
        return true;
    },error)));
    REQUIRE((heap->validations==validations));REQUIRE((frame->read(1,error)[0]==99 && frame->read(2,error)[0]==1));
    REQUIRE((frame->read(3,error)[0]==text.payload && frame->read(7,error)[0]==23 && std::equal(frame->read(8,error).begin(),frame->read(8,error).end(),words.begin(),words.end())));
    REQUIRE((frame->read(6,error).empty() && error.empty()));
    auto bad=words;bad[record.child_offsets[1]]=2;REQUIRE((!frame->publish(0,bad,error)));
    bad=words;bad[choice]=123;REQUIRE((!frame->publish(0,bad,error)));
    bad=words;bad[record.child_offsets[2]]=UINT64_MAX;REQUIRE((!frame->publish(0,bad,error)));
    std::vector<std::uint8_t> live(std::size(types));live[3]=1;REQUIRE((ComponentNativeInvocationFixture::prune(*frame,live,error)));
    auto source=roots->root_source();std::vector<VjValue> reachable;REQUIRE((heap->values.trace_root_sources(&source,reachable,error)));
    REQUIRE((heap->values.prepare_collection(error) && heap->values.sweep_traced(reachable)));REQUIRE((heap->values.string_view(text,error)));
}
