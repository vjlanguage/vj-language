#include "vj/component_sql_codec.hpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace vj::engine::cpp;
static thread_local int fail_after=-1;
void* operator new(std::size_t size){if(fail_after>=0 && fail_after--==0){fail_after=-1;throw std::bad_alloc{};}if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
struct Fixture {
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::unique_ptr<ComponentSqlCodec> codec;
    Fixture(unsigned malformed=0,unsigned entries=1024){
        auto value=node(IR_TYPE_STRUCT,{5,1,3,2,4});value.name="SqlValue";value.defining_module="std.dbTypes";value.has_declaration_offset=true;value.declaration_offset=8;value.nominal_declaration_id=1;value.is_variant=true;
        value.field_names={"String","Null","Integer","Bool","Float"};value.variant_tags={77,31,5,-2,9};
        if(malformed==1)value.variant_tags[0]=value.variant_tags[1];
        if(malformed==2)value.children[3]=3;
        auto row=node(IR_TYPE_ARRAY,{0});if(malformed==3){row.array_fixed_length=true;row.array_length=2;}
        auto shadow=value;shadow.declaration_offset=9;shadow.nominal_declaration_id=2;
        auto graph=CheckedTypeGraph::admit_owned({value,node(IR_TYPE_VOID),node(IR_TYPE_I1),node(IR_TYPE_I64),node(IR_TYPE_F64),node(IR_TYPE_STRING),row,node(IR_TYPE_ARRAY,{6}),shadow,node(IR_TYPE_ARRAY,{8})},{0,6,7,8,9},error);
        if(!graph){assert(malformed==1);return;}
        auto layout=CheckedValueLayouts::build(*graph,4096,error);assert(layout);shapes=std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        heap=std::make_shared<ComponentHeap>(shapes,entries,16384);
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),17,heap,[](void* p,const CheckedValueLayouts& s,unsigned id,VjValue v,std::string& e){auto& h=*static_cast<ComponentHeap*>(p);return h.shapes().get()==&s && h.validate(id,v,e);}});
        assert(heap->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        codec=ComponentSqlCodec::bind(heap,refs,roots,1,7,8,error);
        if(malformed){assert(!codec);return;}assert(codec);
        assert(!ComponentSqlCodec::bind(heap,refs,roots,1,10,8,error));
        assert(!ComponentSqlCodec::bind(heap,refs,roots,1,7,7,error));
        assert(!ComponentSqlCodec::bind(heap,refs,roots,0,7,8,error));
        auto impostor=std::make_shared<const ComponentReferenceOwner>(*refs);
        auto other_roots=std::make_shared<ConstructionRoots>(impostor);
        assert(!ComponentSqlCodec::bind(heap,impostor,other_roots,1,7,8,error));
    }
    auto output(){auto out=ValueConstruction::create(shapes,roots,8,error);assert(out);return out;}
    VjValue outer(ValueConstruction& out){VjValue value{VJ_VALUE_HEAP_HANDLE,heap->arena_id(),0};assert(out.borrow([&](auto words,auto&){value.payload=words[0];return true;},error));return value;}
    auto row(ValueConstruction& out,unsigned index=0){auto array=heap->array_element(outer(out),index,error);assert(array && array->size()==1);return VjValue{VJ_VALUE_HEAP_HANDLE,heap->arena_id(),(*array)[0]};}
    void collect(){auto lease=ConstructionRoots::freeze(roots,error);assert(lease);auto source=lease->root_source();assert(heap->collect(&source,error));}
};
static void equal(const std::vector<SqliteValue>& left,const std::vector<SqliteValue>& right){assert(left.size()==right.size());for(std::size_t i=0;i<left.size();++i){assert(left[i].index()==right[i].index());if(const auto* number=std::get_if<double>(&left[i]))assert(std::bit_cast<std::uint64_t>(*number)==std::bit_cast<std::uint64_t>(std::get<double>(right[i])));else assert(left[i]==right[i]);}}
int main(){
    for(unsigned malformed:{1u,2u,3u}){Fixture f(malformed);}
    Fixture f;const std::string text("owned\0text",10);
    {
        SqliteRows owned{{std::string(256, 'v')}};
        const auto* backing = std::get<std::string>(owned[0][0]).data();
        auto materialized = f.output();
        assert(f.codec->publish_rows(std::move(owned), *materialized, f.error));
        f.collect();
        const auto cell = f.heap->array_element(f.row(*materialized), 0, f.error);
        assert(cell);
        const auto offset = f.shapes->layouts()[0].child_offsets[0];
        const VjValue reference{VJ_VALUE_HEAP_HANDLE, f.heap->arena_id(), (*cell)[offset]};
        const auto value = f.heap->string(reference, f.error);
        assert(value && value->data() == backing && *value == std::string(256, 'v'));
    }
    const std::vector<SqliteValue> all{std::monostate{},true,false,INT64_MIN,INT64_MAX,1.25,-0.0,text,std::string(""),std::string("UTF-8 \xc3\xa9")};
    auto output=f.output();assert(f.codec->publish_rows({all,{},all},*output,f.error));f.collect();
    auto detached=f.codec->detach_parameters(f.row(*output),f.error);assert(detached);equal(*detached,all);
    auto empty=f.codec->detach_parameters(f.row(*output,1),f.error);assert(empty && empty->empty());
    assert(!f.codec->detach_parameters(f.row(*output),f.error,all.size()*sizeof(SqliteValue)));
    assert(f.codec->detach_parameters(f.row(*output),f.error,all.size()*sizeof(SqliteValue)+text.size()+6+2));
    auto rejected=f.output();assert(!f.codec->publish_rows({all},*rejected,f.error,0));assert(!rejected->borrow([](auto,auto&){return true;},f.error));f.collect();
    auto invalid=f.output();assert(!f.codec->publish_rows({{std::string("\xc0\xaf",2)}},*invalid,f.error));f.collect();
    assert(!f.codec->publish_rows({{}},*output,f.error));f.collect();equal(*f.codec->detach_parameters(f.row(*output),f.error),all);
    Fixture foreign;auto foreign_output=foreign.output();assert(!f.codec->publish_rows({all},*foreign_output,f.error));
    assert(!foreign.codec->detach_parameters(f.row(*output),foreign.error));
    auto execution_only=ComponentSqlCodec::bind(f.heap,f.refs,f.roots,1,7,0,f.error);assert(execution_only && !execution_only->publish_rows({},*rejected,f.error));
    const auto borrowed=f.row(*output);
    std::thread other([&]{std::string error;assert(!f.codec->detach_parameters(borrowed,error));});
    other.join();
    SqliteError error;auto connection=SqliteConnection::open(":memory:",{},error);assert(connection);
    const std::vector<SqliteValue> parameters{std::monostate{},true,INT64_MIN,1.25,text};
    auto bound=f.output();assert(f.codec->publish_rows({parameters},*bound,f.error));auto native=f.codec->detach_parameters(f.row(*bound),f.error);assert(native);
    auto rows=connection->query("SELECT ?, ?, ?, ?, ?",*native,error);assert(rows && rows->size()==1);
    auto actual=f.output();assert(f.codec->publish_rows(std::move(*rows),*actual,f.error));auto result=f.codec->detach_parameters(f.row(*actual),f.error);assert(result);auto expected=parameters;expected[1]=std::int64_t{1};equal(*result,expected);assert(connection->close(error));
    for(int budget=0;budget<80;++budget){Fixture trial(0,9);auto candidate=trial.output();fail_after=budget;bool success=false;try{success=trial.codec->publish_rows({all,all},*candidate,trial.error);}catch(const std::bad_alloc&){}fail_after=-1;
        trial.collect();
        if(success){
            equal(*trial.codec->detach_parameters(trial.row(*candidate),trial.error),all);
            // Six Strings, two rows and one outer array; cells stay inline.
            assert(!trial.heap->make_string(6,"extra",trial.error));
        }else{
            assert(!candidate->borrow([](auto,auto&){return true;},trial.error));
            // No candidate graph remains rooted after failed publication.
            for(unsigned i=0;i<9;++i)assert(trial.heap->make_string(6,"reclaimed",trial.error));
            assert(!trial.heap->make_string(6,"extra",trial.error));
        }
    }
    std::cout<<"typed SQL parameters, inline rows, native SQLite, bounds, roots and allocation retirement passed\n";
}
