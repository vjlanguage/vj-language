#pragma once
#include "vj/http_request_body_limit.hpp"
#include "vj/http_listen_host.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/component_heap.hpp"
#include "vj/http_decoded_request.hpp"
#include "vj/value_construction.hpp"
#include <array>
#include <bit>

namespace vj::engine::cpp {

// Frozen compiler-owned protocol shapes. Request/Header/Part/Response records
// stay inline; no ValueStore layouts or boxed record adapters are used.
class ComponentHttpValues final {
    template<std::size_t N> struct Record {
        unsigned node=0;
        std::array<unsigned,N> offsets{},children{};
        std::array<std::optional<ComponentOptionalLayout>,N> optionals{};
    };
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    Record<10> request_;
    Record<2> header_;
    Record<5> part_;
    Record<5> response_;
    Record<3> config_;
    unsigned headers_=0,parts_=0;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false;
    ComponentHttpValues(std::shared_ptr<const CheckedComponentProgram> program,std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots)
        :program_(std::move(program)),heap_(std::move(heap)),references_(std::move(references)),roots_(std::move(roots)){}
    struct Busy {bool& flag;explicit Busy(bool& f):flag(f){flag=true;}~Busy(){flag=false;}};
    unsigned word(unsigned node) const{return *program_->shapes()->graph().identity(node);}
    bool enter(std::string& error) const{
        error.clear();if(thread_!=std::this_thread::get_id() || busy_){error="HTTP values require their idle execution owner";return false;}return true;
    }
    template<std::size_t N> bool select(VJCompilerHostType identity,const std::array<std::string_view,N>& names,Record<N>& out,std::string& error){
        const auto node=program_->source()->host_nominal_node(identity);if(!node){error="HTTP value nominal anchor is missing";return false;}
        const auto& shapes=*program_->shapes();const auto& type=shapes.graph().nodes()[*node];const auto& layout=shapes.layouts()[*node];
        if(layout.kind!=ValueLayoutKind::Record || type.children.size()!=N){error="HTTP nominal is not its canonical inline record";return false;}
        out.node=*node;
        for(unsigned i=0;i<N;++i){const auto found=std::find(type.field_names.begin(),type.field_names.end(),names[i]);
            if(found==type.field_names.end()){error="HTTP nominal field is missing";return false;}
            const auto index=static_cast<std::size_t>(found-type.field_names.begin());out.offsets[i]=layout.child_offsets[index];out.children[i]=type.children[index];}
        return true;
    }
    VjValue reference(std::uint64_t payload) const{return {VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),payload};}
    template<std::size_t N> bool text(const Record<N>& record,unsigned field,std::string_view input,std::span<std::uint64_t> out,std::string& error){
        const auto value=heap_->make_string(word(record.children[field]),input,error);if(!value)return false;out[record.offsets[field]]=value->payload;return true;
    }
    template<std::size_t N> bool bytes(const Record<N>& record,unsigned field,std::span<const std::uint8_t> input,std::span<std::uint64_t> out,std::string& error){
        const auto value=heap_->make_bytes(word(record.children[field]),input,error);if(!value)return false;out[record.offsets[field]]=value->payload;return true;
    }
    template<std::size_t N> bool optional(const Record<N>& record,unsigned field,const std::optional<std::string>& input,std::span<std::uint64_t> out,std::string& error){
        const auto& layout=record.optionals[field];
        if(!layout){error="HTTP optional layout was not frozen";return false;}
        const auto offset=record.offsets[field];out[offset]=input?layout->present:layout->absent;
        if(!input)return true;
        const auto& type=program_->shapes()->graph().nodes()[record.children[field]];
        const auto value=heap_->make_string(word(type.children[layout->child]),*input,error);if(!value)return false;
        out[offset+layout->payload_offset]=value->payload;return true;
    }
    template<std::size_t N> bool freeze_optional(Record<N>& record,unsigned field,std::string& error){
        auto layout=component_optional_layout(*program_->shapes(),record.children[field],error);
        if(!layout)return false;
        const auto& type=program_->shapes()->graph().nodes()[record.children[field]];
        if(program_->shapes()->graph().nodes()[type.children[layout->child]].kind!=IR_TYPE_STRING){
            error="HTTP optional payload is not its admitted String";return false;}
        record.optionals[field]=*layout;return true;
    }

    bool owns(ValueConstruction& value,unsigned node,std::string& error) const{
        if(!value.belongs_to(*program_->shapes(),*references_,word(node),*roots_)){error="HTTP value has a foreign nominal or construction domain";return false;}return true;
    }
public:
    ComponentHttpValues(const ComponentHttpValues&)=delete;
    ~ComponentHttpValues(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();}
    unsigned request_word() const{return word(request_.node);}
    unsigned response_word() const{return word(response_.node);}
    unsigned config_word() const{return word(config_.node);}
    static std::unique_ptr<ComponentHttpValues> bind(std::shared_ptr<const CheckedComponentProgram> program,std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,std::string& error){
        error.clear();if(!program || !heap || !references || !roots || heap->shapes().get()!=program->shapes().get() || references->value_arena!=heap->arena_id() || !heap->belongs_to(*references) || !roots->belongs_to(*references)){
            error="HTTP values require exact admitted program and heap owners";return {};}
        // Source publication owns nominal provenance and complete field schemas.
        auto owner=std::unique_ptr<ComponentHttpValues>(new ComponentHttpValues(std::move(program),std::move(heap),std::move(references),std::move(roots)));
        if(!owner->select(VJCompilerHostType::HttpRequest,std::array<std::string_view,10>{"method","path","query","headers","body","bodyBytes","multipartParts","multipartError","remoteAddress","isSecure"},owner->request_,error) ||
            !owner->select(VJCompilerHostType::HttpHeader,std::array<std::string_view,2>{"name","value"},owner->header_,error) ||
            !owner->select(VJCompilerHostType::HttpMultipartPart,std::array<std::string_view,5>{"fieldName","fileName","contentType","text","bytes"},owner->part_,error) ||
            !owner->select(VJCompilerHostType::HttpResponse,std::array<std::string_view,5>{"status","headers","body","filePath","removeFileAfterOpen"},owner->response_,error) ||
            !owner->select(VJCompilerHostType::HttpServerConfig,std::array<std::string_view,3>{"host","port","maxRequestBodyBytes"},owner->config_,error))return {};
        if(!owner->freeze_optional(owner->request_,7,error))return {};
        for(unsigned field:{1u,2u,3u})if(!owner->freeze_optional(owner->part_,field,error))return {};
        owner->headers_=owner->request_.children[3];owner->parts_=owner->request_.children[6];return owner;
    }
    bool make_request(const HttpRequestValueInput& input,ValueConstruction& output,std::string& error){
        if(!enter(error) || !owns(output,request_.node,error))return false;Busy guard(busy_);
        auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::HttpInput);
        if(input.multipart_error && !input.multipart_parts.empty()){error="HTTP multipart parts and error are mutually exclusive";return false;}
        try{
            const auto hc=heap_->array_component_count(word(headers_),input.headers.size(),error);if(!hc)return false;
            const auto pc=heap_->array_component_count(word(parts_),input.multipart_parts.size(),error);if(!pc)return false;
            const auto& shapes=*program_->shapes();std::vector<std::uint64_t> headers(*hc),parts(*pc),request(shapes.layouts()[request_.node].words);
            const auto hs=shapes.layouts()[header_.node].words,ps=shapes.layouts()[part_.node].words;
            for(std::size_t i=0;i<input.headers.size();++i){auto row=std::span(headers).subspan(i*hs,hs);
                if(!text(header_,0,input.headers[i].first,row,error) || !text(header_,1,input.headers[i].second,row,error))return false;}
            for(std::size_t i=0;i<input.multipart_parts.size();++i){auto row=std::span(parts).subspan(i*ps,ps);const auto& part=input.multipart_parts[i];
                if(!text(part_,0,part.field_name,row,error) || !optional(part_,1,part.file_name,row,error) || !optional(part_,2,part.content_type,row,error) ||
                    !optional(part_,3,part.text,row,error) || !bytes(part_,4,part.bytes,row,error))return false;}
            const auto h=heap_->make_array_owned(word(headers_),input.headers.size(),std::move(headers),error);if(!h)return false;
            const auto p=heap_->make_array_owned(word(parts_),input.multipart_parts.size(),std::move(parts),error);if(!p)return false;
            request[request_.offsets[3]]=h->payload;request[request_.offsets[6]]=p->payload;request[request_.offsets[9]]=input.secure;
            if(!text(request_,0,input.method,request,error) || !text(request_,1,input.path,request,error) || !text(request_,2,input.query,request,error) ||
                !text(request_,4,input.body_text,request,error) || !bytes(request_,5,input.body_bytes,request,error) ||
                !optional(request_,7,input.multipart_error,request,error) || !text(request_,8,input.remote_address,request,error))return false;
            const bool written = output.write({},request,error);
            return written;
        }catch(const std::bad_alloc&){error="HTTP request component allocation failed";return false;}
    }
    struct ListenConfig {std::string host;unsigned port;std::size_t body_limit;};
    std::optional<ListenConfig> read_config(ValueConstruction& input,std::string& error){
        if(!enter(error) || !owns(input,config_.node,error))return {};Busy guard(busy_);
        try{
            std::optional<ListenConfig> result;
            if(!input.borrow([&](auto words,auto& detail){const auto host=heap_->string(reference(words[config_.offsets[0]]),detail);if(!host)return false;
                const auto port=std::bit_cast<std::int64_t>(words[config_.offsets[1]]),bytes=std::bit_cast<std::int64_t>(words[config_.offsets[2]]);
                if(bytes<=0 || std::uint64_t(bytes)>SIZE_MAX || !valid_http_request_body_limit(static_cast<std::size_t>(bytes))){detail="HTTP maxRequestBodyBytes must be in the range 1..67108864";return false;}
                if(!is_http_listen_ip_literal(*host)){detail="HTTP host must be an IP address";return false;}
                if(port<0 || port>65535){detail="HTTP listen port is invalid";return false;}
                result=ListenConfig{std::string(*host),static_cast<unsigned>(port),static_cast<std::size_t>(bytes)};return true;
            },error))return {};
            return result;
        }catch(const std::bad_alloc&){error="HTTP listen configuration copy failed";return {};}
    }
    std::optional<HttpTransportResponse> read_response(ValueConstruction& input,std::string& error){
        if(!enter(error) || !owns(input,response_.node,error))return {};Busy guard(busy_);
        try{
            std::optional<HttpTransportResponse> result;
            if(!input.borrow([&](auto words,auto& detail){
                const auto status=std::bit_cast<std::int64_t>(words[response_.offsets[0]]);
                if(status<200 || status>599){detail="HTTP final status is outside 200..599";return false;}
                const auto body=heap_->string(reference(words[response_.offsets[2]]),detail);if(!body)return false;
                const auto file=heap_->string(reference(words[response_.offsets[3]]),detail);if(!file)return false;
                const auto headers=reference(words[response_.offsets[1]]);if(!heap_->validate(headers_,headers,detail))return false;
                const auto count=heap_->array_count(headers,detail);if(!count)return false;
                HttpTransportResponse response;response.status=static_cast<unsigned>(status);response.body.assign(*body);response.file_path.assign(*file);
                response.remove_file_after_open=words[response_.offsets[4]]!=0;response.headers.reserve(*count);
                for(std::size_t i=0;i<*count;++i){const auto row=heap_->array_element(headers,i,detail);if(!row)return false;
                    const auto name=heap_->string(reference((*row)[header_.offsets[0]]),detail),value=heap_->string(reference((*row)[header_.offsets[1]]),detail);
                    if(!name || !value)return false;response.headers.emplace_back(*name,*value);}
                result=std::move(response);return true;
            },error))return {};
            return result;
        }catch(const std::bad_alloc&){error="HTTP response component copy failed";return {};}
    }
};
} // namespace vj::engine::cpp
