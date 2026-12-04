#pragma once

#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include "vj/sqlite_connection.hpp"
#include "vj/checked_host_record.hpp"
#include <bit>
#include <limits>

namespace vj::engine::cpp {

// Worker data owns its bytes. Only this execution-thread boundary touches VJ.
class ComponentSqlCodec final {
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    unsigned value_=0,row_=0,rows_=0;
    std::array<unsigned,5> fields_{};
    std::array<std::int64_t,5> tags_{};
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false;
    struct Busy {bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;}};
    struct PendingRoots {
        std::shared_ptr<ConstructionRoots> registry;
        std::vector<VjValue> values;
        ConstructionRoots::Node node;
        static bool enumerate(const void* context,RootSink sink,void* data,std::string& error){
            const auto& owner=*static_cast<const PendingRoots*>(context);
            return sink(data,owner.values,error);
        }
        PendingRoots(std::shared_ptr<ConstructionRoots> roots,std::size_t capacity):registry(std::move(roots)){
            values.reserve(capacity);node.source={nullptr,this,enumerate};registry->attach(node);
        }
        ~PendingRoots(){registry->detach(node);}
    };
    ComponentSqlCodec(std::shared_ptr<ComponentHeap> heap,std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots)
        :heap_(std::move(heap)),references_(std::move(references)),roots_(std::move(roots)){}
    bool enter(std::string& error) const {
        error.clear();if(thread_!=std::this_thread::get_id() || busy_ || !roots_->belongs_to(*references_)){
            error="SQL codec requires its idle execution/reference owner";return false;
        }return true;
    }
    static bool charge(std::size_t count,std::size_t unit,std::size_t& remaining,std::string& error){
        if(count>remaining/unit){error="SQL value byte budget exhausted";return false;}remaining-=count*unit;return true;
    }
public:
    ComponentSqlCodec(const ComponentSqlCodec&)=delete;
    ComponentSqlCodec& operator=(const ComponentSqlCodec&)=delete;
    ~ComponentSqlCodec(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();}
    // All identities come from admitted host signatures; result rows may be
    // absent for an execution-only program. No whole-graph array search occurs.
    static std::unique_ptr<ComponentSqlCodec> bind(std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,
        unsigned value_word,unsigned row_word,unsigned rows_word,std::string& error){
        error.clear();
        if(!heap || !references || !references->context || !references->validate || !roots || !heap->belongs_to(*references) || !roots->belongs_to(*references)){
            error="SQL codec needs its exact managed domain";return {};
        }
        const auto& shapes=*heap->shapes();const auto& graph=shapes.graph();const auto nodes=graph.nodes();
        const auto valid=[&](unsigned word){return word && word<=nodes.size();};
        if(!valid(value_word) || !valid(row_word) || (rows_word && !valid(rows_word))){error="SQL codec identity is outside its checked graph";return {};}
        const auto& value=nodes[value_word-1];const std::array<std::string_view,5> names{"Null","Bool","Integer","Float","String"};
        const std::array kinds{IR_TYPE_VOID,IR_TYPE_I1,IR_TYPE_I64,IR_TYPE_F64,IR_TYPE_STRING};std::array<std::size_t,5> fields;
        if(value.kind!=IR_TYPE_STRUCT || !value.is_variant || value.name.empty() || value.defining_module.empty() ||
            !value.has_declaration_offset || !value.nominal_arguments.empty() || value.variant_tags.size()!=5 ||
            !checked_host_record_fields(value,names,fields)){
            error="SQL codec requires its compiler-selected SqlValue schema";return {};
        }
        const auto array_of=[&](unsigned word,unsigned child){const auto& n=nodes[word-1];return n.kind==IR_TYPE_ARRAY && !n.array_fixed_length && n.children.size()==1 && graph.structurally_equivalent(n.children[0],child-1);};
        if(!array_of(row_word,value_word) || (rows_word && !array_of(rows_word,row_word))){error="SQL row/result array signature differs";return {};}
        auto owner=std::unique_ptr<ComponentSqlCodec>(new ComponentSqlCodec(std::move(heap),std::move(references),std::move(roots)));
        owner->value_=value_word;owner->row_=row_word;owner->rows_=rows_word;
        for(unsigned i=0;i<5;++i){
            const auto field=fields[i];const auto tag=value.variant_tags[field];
            if(nodes[value.children[field]].kind!=kinds[i] || std::count(value.variant_tags.begin(),value.variant_tags.end(),tag)!=1){error="SQL enum payload or tag differs";return {};}
            owner->fields_[i]=static_cast<unsigned>(field);owner->tags_[i]=tag;
        }
        return owner;
    }
    std::optional<std::vector<SqliteValue>> detach_parameters(VjValue row,std::string& error,
        std::size_t budget=std::numeric_limits<std::size_t>::max()){
        if(!enter(error))return {};Busy guard(busy_);
        if(!heap_->validate(row_-1,row,error))return {};
        const auto count=heap_->array_count(row,error);if(!count || !charge(*count,sizeof(SqliteValue),budget,error))return {};
        std::vector<SqliteValue> values;values.reserve(*count);
        const auto& shapes=*heap_->shapes();const auto& node=shapes.graph().nodes()[value_-1];const auto& layout=shapes.layouts()[value_-1];
        for(std::size_t i=0;i<*count;++i){
            auto item=heap_->array_element(row,i,error);if(!item)return {};
            const auto tag=std::bit_cast<std::int64_t>((*item)[0]);auto found=std::find(tags_.begin(),tags_.end(),tag);
            if(found==tags_.end()){error="SQL value discriminator is unknown";return {};}
            const auto kind=static_cast<unsigned>(found-tags_.begin());if(!kind){values.emplace_back(std::monostate{});continue;}
            const auto payload=(*item)[layout.child_offsets[fields_[kind]]];
            if(kind==1){if(payload>1){error="SQL Bool payload is not canonical";return {};}values.emplace_back(payload!=0);}
            else if(kind==2)values.emplace_back(std::bit_cast<std::int64_t>(payload));
            else if(kind==3)values.emplace_back(std::bit_cast<double>(payload));
            else{
                const VjValue ref{VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),payload};
                if(!heap_->validate(node.children[fields_[4]],ref,error))return {};
                auto text=heap_->string(ref,error);if(!text || !charge(text->size(),1,budget,error))return {};
                values.emplace_back(std::string(*text));
            }
        }
        return values;
    }
    bool publish_rows(SqliteRows&& rows,ValueConstruction& output,std::string& error,
        std::size_t budget=std::numeric_limits<std::size_t>::max()){
        if(!enter(error))return false;Busy guard(busy_);
        if(!rows_ || !output.belongs_to(*heap_->shapes(),*references_,rows_,*roots_)){error="SQL output differs from its checked result domain";return false;}
        const auto& shapes=*heap_->shapes();const auto& node=shapes.graph().nodes()[value_-1];const auto& layout=shapes.layouts()[value_-1];
        if(!charge(rows.size(),sizeof(std::uint64_t),budget,error) || rows.size()==SIZE_MAX)return false;
        std::size_t handles=rows.size()+1;
        for(const auto& row:rows){
            if(!charge(row.size(),std::size_t(layout.words)*sizeof(std::uint64_t),budget,error))return false;
            for(const auto& value:row){
                if(value.valueless_by_exception()){error="SQL native value has no active alternative";return false;}
                if(const auto* text=std::get_if<std::string>(&value)){
                    if(handles==SIZE_MAX || !charge(text->size(),1,budget,error)){if(error.empty())error="SQL publication handle count overflow";return false;}++handles;
                }
            }
        }
        PendingRoots pending(roots_,handles);std::vector<std::uint64_t> outer;outer.reserve(rows.size());
        for(auto& row:rows){
            auto count=heap_->array_component_count(row_,row.size(),error);if(!count)return false;
            std::vector<std::uint64_t> cells(*count);
            for(std::size_t i=0;i<row.size();++i){
                const auto kind=row[i].index();auto cell=std::span(cells).subspan(i*layout.words,layout.words);cell[0]=std::bit_cast<std::uint64_t>(tags_[kind]);
                const auto offset=layout.child_offsets[fields_[kind]];
                if(kind==1)cell[offset]=std::get<bool>(row[i])?1:0;
                else if(kind==2)cell[offset]=std::bit_cast<std::uint64_t>(std::get<std::int64_t>(row[i]));
                else if(kind==3)cell[offset]=std::bit_cast<std::uint64_t>(std::get<double>(row[i]));
                else if(kind==4){
                    auto text=heap_->make_string_owned(*shapes.graph().identity(node.children[fields_[4]]),std::move(std::get<std::string>(row[i])),error);if(!text)return false;
                    pending.values.push_back(*text);cell[offset]=text->payload;
                }
            }
            auto value=heap_->make_array_owned(row_,row.size(),std::move(cells),error);if(!value)return false;pending.values.push_back(*value);outer.push_back(value->payload);
        }
        auto value=heap_->make_array_owned(rows_,rows.size(),std::move(outer),error);if(!value)return false;pending.values.push_back(*value);
        const std::array words{value->payload};return output.write({},words,error);
    }
};
} // namespace vj::engine::cpp
