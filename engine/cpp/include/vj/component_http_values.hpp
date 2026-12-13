#pragma once
#include "vj/http_response_body.hpp"
#include "vj/http_request_body_limit.hpp"
#include "vj/http_keep_alive_timeout.hpp"
#include "vj/http_listen_host.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/component_heap.hpp"
#include "vj/component_task_store.hpp"
#include "vj/http_decoded_request.hpp"
#include "vj/value_construction.hpp"
#include <algorithm>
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
    Record<18> request_;
    Record<2> header_;
    Record<5> part_;
    Record<6> response_;
    Record<5> config_;
    Record<4> transfer_;
    unsigned headers_=0,parts_=0;
    struct RequestTextEntry {
        ComponentHeap::StringView text;
        VjValue value;
    };
    template<std::size_t N> struct RequestTextCache {
        std::array<std::optional<RequestTextEntry>, N> entries;
        std::size_t next = 0;

        bool enumerate(RootSink sink, void* context, std::string& error) const {
            for (const auto& entry : entries)
                if (entry && !sink(context, std::span<const VjValue>(&entry->value, 1), error))
                    return false;
            return true;
        }
    };
    RequestTextCache<1> methods_, remote_addresses_;
    RequestTextCache<4> paths_;
    RequestTextCache<4> urls_;
    RequestTextCache<1> host_values_, user_agents_, accept_values_, accept_encodings_;
    std::array<std::optional<VjValue>, 4> empty_request_fields_;
    std::optional<VjValue> empty_multipart_parts_;
    std::optional<VjValue> empty_raw_headers_;
    std::optional<VjValue> empty_raw_trailers_;
    std::array<std::optional<VjValue>, ComponentHeap::http_header_name_count> header_names_;
    static constexpr std::size_t inline_header_words = 16;
    struct RequestHeaderBlock {
        VjValue value;
        std::size_t size = 0;
        std::array<std::uint64_t, inline_header_words> words{};
    };
    std::optional<RequestHeaderBlock> request_headers_;
    ConstructionRoots::Node request_constants_roots_;

    static bool enumerate_request_constants(const void* context, RootSink sink,
        void* sink_context, std::string& error) {
        const auto& owner = *static_cast<const ComponentHttpValues*>(context);
        for (const auto& field : owner.empty_request_fields_)
            if (field && !sink(sink_context, std::span<const VjValue>(&*field, 1), error))
                return false;
        for (const auto& name : owner.header_names_)
            if (name && !sink(sink_context, std::span<const VjValue>(&*name, 1), error))
                return false;
        if (!owner.methods_.enumerate(sink, sink_context, error) ||
            !owner.paths_.enumerate(sink, sink_context, error) ||
            !owner.urls_.enumerate(sink, sink_context, error) ||
            !owner.remote_addresses_.enumerate(sink, sink_context, error) ||
            !owner.host_values_.enumerate(sink, sink_context, error) ||
            !owner.user_agents_.enumerate(sink, sink_context, error) ||
            !owner.accept_values_.enumerate(sink, sink_context, error) ||
            !owner.accept_encodings_.enumerate(sink, sink_context, error))
            return false;
        if (owner.request_headers_ &&
            !sink(sink_context, std::span<const VjValue>(&owner.request_headers_->value, 1), error))
            return false;
        const auto& parts = owner.empty_multipart_parts_;
        if (parts && !sink(sink_context, std::span<const VjValue>(&*parts, 1), error))
            return false;
        const auto& raw_headers = owner.empty_raw_headers_;
        if (raw_headers && !sink(sink_context, std::span<const VjValue>(&*raw_headers, 1), error))
            return false;
        const auto& raw_trailers = owner.empty_raw_trailers_;
        return !raw_trailers || sink(sink_context, std::span<const VjValue>(&*raw_trailers, 1), error);
    }

    bool request_header_name(std::string&& input, std::span<std::uint64_t> out, std::string& error) {
        const auto slot = ComponentHeap::http_header_name_slot(input);
        if (!slot) return owned_text(header_, 0, std::move(input), out, error);
        auto& cached = header_names_[*slot];
        if (!cached) {
            cached = heap_->make_http_header_name(word(header_.children[0]), *slot, error);
            if (!cached) return false;
        }
        out[header_.offsets[0]] = cached->payload;
        return true;
    }

    template<std::size_t Width, std::size_t N>
    bool request_text(const Record<Width>& record, unsigned field, std::string&& input, RequestTextCache<N>& cache,
        std::span<std::uint64_t> out, std::string& error) {
        if (input.size() > 64)
            return owned_text(record, field, std::move(input), out, error);
        for (const auto& entry : cache.entries) {
            if (entry && entry->text.text() == input) {
                out[record.offsets[field]] = entry->value.payload;
                return true;
            }
        }
        const auto value = heap_->make_string_owned(word(record.children[field]), std::move(input), error);
        if (!value) return false;
        auto text = heap_->string_info(*value, error);
        if (!text) return false;
        cache.entries[cache.next].emplace(RequestTextEntry{std::move(*text), *value});
        cache.next = (cache.next + 1) % N;
        out[record.offsets[field]] = value->payload;
        return true;
    }

    bool request_header(std::pair<std::string, std::string>& header, std::span<std::uint64_t> out,
        bool& reusable, std::string& error) {
        auto& [name, value] = header;
        RequestTextCache<1>* cache = nullptr;
        if (name == "host") cache = &host_values_;
        else if (name == "user-agent") cache = &user_agents_;
        else if (name == "accept") cache = &accept_values_;
        else if (name == "accept-encoding") cache = &accept_encodings_;
        reusable = reusable && cache && value.size() <= 64;
        if (!request_header_name(std::move(name), out, error)) return false;
        return cache ? request_text(header_, 1, std::move(value), *cache, out, error)
                     : owned_text(header_, 1, std::move(value), out, error);
    }

    std::optional<VjValue> make_request_headers(HttpRequestValueInput& input, std::string& error) {
        const auto count = input.headers.size();
        const auto words = heap_->array_component_count(word(headers_), count, error);
        if (!words) return {};
        const auto stride = program_->shapes()->layouts()[header_.node].words;
        std::array<std::uint64_t, inline_header_words> small{};
        std::vector<std::uint64_t> overflow;
        bool reusable = *words <= small.size();
        if (!reusable) overflow.resize(*words);
        auto rows = overflow.empty() ? std::span(small).first(*words) : std::span(overflow);
        for (std::size_t i = 0; i < count; ++i) {
            if (!request_header(input.headers[i], rows.subspan(i * stride, stride), reusable, error))
                return {};
        }
        if (reusable && request_headers_ && request_headers_->size == rows.size() &&
            std::equal(rows.begin(), rows.end(), request_headers_->words.begin()))
            return request_headers_->value;
        auto result = overflow.empty()
            ? heap_->make_array(word(headers_), count, rows, error)
            : heap_->make_array_owned(word(headers_), count, std::move(overflow), error);
        if (result && reusable) {
            auto& block = request_headers_.emplace();
            block.value = *result;
            block.size = rows.size();
            std::copy(rows.begin(), rows.end(), block.words.begin());
        }
        return result;
    }

    std::optional<VjValue> make_raw_headers(const std::vector<std::pair<std::string, std::string>>& input,
        std::string& error) {
        const auto count = input.size() * 2;
        if (count == 0 && empty_raw_headers_)
            return empty_raw_headers_;
        const auto array_node = request_.children[11];
        const auto string_node = program_->shapes()->graph().nodes()[array_node].children[0];
        const auto array_word = word(array_node);
        const auto string_word = word(string_node);
        std::vector<std::uint64_t> fields;
        fields.reserve(count);
        for (const auto& [name, value] : input) {
            const auto name_value = heap_->make_string_owned(string_word, std::string(name), error);
            if (!name_value) return {};
            const auto field_value = heap_->make_string_owned(string_word, std::string(value), error);
            if (!field_value) return {};
            fields.push_back(name_value->payload);
            fields.push_back(field_value->payload);
        }
        const auto result = heap_->make_array_owned(array_word, count, std::move(fields), error);
        if (result && count == 0)
            empty_raw_headers_ = *result;
        return result;
    }

    std::optional<VjValue> make_raw_trailers(const std::vector<std::pair<std::string, std::string>>& input,
        std::string& error) {
        const auto count = input.size() * 2;
        if (count == 0 && empty_raw_trailers_)
            return empty_raw_trailers_;
        const auto array_node = request_.children[12];
        const auto string_node = program_->shapes()->graph().nodes()[array_node].children[0];
        const auto array_word = word(array_node);
        const auto string_word = word(string_node);
        std::vector<std::uint64_t> fields;
        fields.reserve(count);
        for (const auto& [name, value] : input) {
            const auto name_value = heap_->make_string_owned(string_word, std::string(name), error);
            if (!name_value) return {};
            const auto field_value = heap_->make_string_owned(string_word, std::string(value), error);
            if (!field_value) return {};
            fields.push_back(name_value->payload);
            fields.push_back(field_value->payload);
        }
        const auto result = heap_->make_array_owned(array_word, count, std::move(fields), error);
        if (result && count == 0)
            empty_raw_trailers_ = *result;
        return result;
    }

    template<class Input, class Publish>
    bool request_field(unsigned field, Input&& input, std::optional<VjValue>& empty,
        std::span<std::uint64_t> out, std::string& error, Publish publish) {
        const bool is_empty = input.empty();
        if (is_empty && empty) {
            out[request_.offsets[field]] = empty->payload;
            return true;
        }
        const auto value = (heap_.get()->*publish)(word(request_.children[field]), std::forward<Input>(input), error);
        if (!value) return false;
        if (is_empty) empty = *value;
        out[request_.offsets[field]] = value->payload;
        return true;
    }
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
    template<std::size_t N> bool owned_text(const Record<N>& record, unsigned field, std::string&& input,
        std::span<std::uint64_t> out, std::string& error) {
        const auto value = heap_->make_string_owned(word(record.children[field]), std::move(input), error);
        if (!value) return false;
        out[record.offsets[field]] = value->payload;
        return true;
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
    template<std::size_t N> bool optional_resource(const Record<N>& record,unsigned field,
        const std::shared_ptr<NativeResource>& input,std::span<std::uint64_t> out,std::string& error){
        const auto& layout=record.optionals[field];
        if(!layout){error="HTTP optional layout was not frozen";return false;}
        const auto offset=record.offsets[field];out[offset]=input?layout->present:layout->absent;
        if(!input)return true;
        const auto& type=program_->shapes()->graph().nodes()[record.children[field]];
        const auto value=heap_->make_resource(word(type.children[layout->child]),input,error);
        if(!value)return false;
        out[offset+layout->payload_offset]=value->payload;return true;
    }
    template<std::size_t N> bool freeze_optional(Record<N>& record,unsigned field,IRTypeKind payloadKind,std::string& error){
        auto layout=component_optional_layout(*program_->shapes(),record.children[field],error);
        if(!layout)return false;
        const auto& type=program_->shapes()->graph().nodes()[record.children[field]];
        if(program_->shapes()->graph().nodes()[type.children[layout->child]].kind!=payloadKind){
            error="HTTP optional payload differs from its admitted field type";return false;}
        record.optionals[field]=*layout;return true;
    }

    bool owns(ValueConstruction& value,unsigned node,std::string& error) const{
        if(!value.belongs_to(*program_->shapes(),*references_,word(node),*roots_)){error="HTTP value has a foreign nominal or construction domain";return false;}return true;
    }
public:
    ComponentHttpValues(const ComponentHttpValues&)=delete;
    ~ComponentHttpValues(){
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
        roots_->detach(request_constants_roots_);
    }
    unsigned request_word() const{return word(request_.node);}
    unsigned config_word() const{return word(config_.node);}
    static std::unique_ptr<ComponentHttpValues> bind(std::shared_ptr<const CheckedComponentProgram> program,std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,std::string& error){
        error.clear();if(!program || !heap || !references || !roots || heap->shapes().get()!=program->shapes().get() || references->value_arena!=heap->arena_id() || !heap->belongs_to(*references) || !roots->belongs_to(*references)){
            error="HTTP values require exact admitted program and heap owners";return {};}
        // Source publication owns nominal provenance and complete field schemas.
        auto owner=std::unique_ptr<ComponentHttpValues>(new ComponentHttpValues(std::move(program),std::move(heap),std::move(references),std::move(roots)));
        if(!owner->select(VJCompilerHostType::HttpRequest,std::array<std::string_view,18>{"method","path","query","headers","body","bodyBytes","multipartParts","multipartError","remoteAddress","isSecure","url","rawHeaders","rawTrailers","httpVersion","httpVersionMajor","httpVersionMinor","bodyStreamToken","nodeRequest"},owner->request_,error) ||
            !owner->select(VJCompilerHostType::HttpHeader,std::array<std::string_view,2>{"name","value"},owner->header_,error) ||
            !owner->select(VJCompilerHostType::HttpMultipartPart,std::array<std::string_view,5>{"fieldName","fileName","contentType","text","bytes"},owner->part_,error) ||
            !owner->select(VJCompilerHostType::HttpResponse,std::array<std::string_view,6>{"status","headers","body","filePath","removeFileAfterOpen","bodyBytes"},owner->response_,error) ||
            !owner->select(VJCompilerHostType::HttpServerConfig,std::array<std::string_view,5>{"host","port","maxRequestBodyBytes","keepAliveTimeout","keepAliveTimeoutBuffer"},owner->config_,error))return {};
        if(!owner->freeze_optional(owner->request_,7,IR_TYPE_STRING,error))return {};
        if(!owner->freeze_optional(owner->request_,17,IR_TYPE_STRUCT,error))return {};
        const auto& node_value_optional=owner->request_.optionals[17];
        const auto& node_value_type=owner->program_->shapes()->graph().nodes()[
            owner->request_.children[17]].children[node_value_optional->child];
        const auto& node_value_layout=owner->program_->shapes()->layouts()[node_value_type];
        if(node_value_layout.resource_kind!=static_cast<std::uint32_t>(VJCompilerHostType::NodeValue) ||
            node_value_layout.words!=1){error="HTTP request NodeValue has an invalid native resource shape";return {};}
        for(unsigned field:{1u,2u,3u})if(!owner->freeze_optional(owner->part_,field,IR_TYPE_STRING,error))return {};
        if(!owner->freeze_optional(owner->response_,5,IR_TYPE_BYTES,error))return {};
        owner->headers_=owner->request_.children[3];owner->parts_=owner->request_.children[6];
        owner->request_constants_roots_.source = {nullptr, owner.get(), enumerate_request_constants};
        owner->roots_->attach(owner->request_constants_roots_);
        return owner;
    }
    std::unique_ptr<ComponentOwnedValue> make_request(HttpRequestValueInput&& input,
        std::uint64_t body_stream_token,std::string& error){
        if(!enter(error))return {};
        if(!roots_->belongs_to(*references_)){
            error="HTTP request requires its idle construction roots";return {};
        }
        Busy guard(busy_);
        auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::HttpInput);
        if(input.multipart_error && !input.multipart_parts.empty()){error="HTTP multipart parts and error are mutually exclusive";return {};}
        try{
            const auto h = make_request_headers(input, error);
            if (!h) return {};
            const auto raw_headers = make_raw_headers(input.raw_headers, error);
            if (!raw_headers) return {};
            const auto raw_trailers = make_raw_trailers(input.raw_trailers, error);
            if (!raw_trailers) return {};
            const auto& shapes = *program_->shapes();
            std::vector<std::uint64_t> request(shapes.layouts()[request_.node].words);
            const auto ps = shapes.layouts()[part_.node].words;
            const auto part_count = input.multipart_parts.size();
            auto parts_value = part_count == 0 ? empty_multipart_parts_ : std::nullopt;
            if (!parts_value) {
                const auto components = heap_->array_component_count(word(parts_), part_count, error);
                if (!components) return {};
                std::vector<std::uint64_t> parts(*components);
                for (std::size_t i = 0; i < part_count; ++i) {
                    auto row = std::span(parts).subspan(i * ps, ps);
                    auto& part = input.multipart_parts[i];
                    if (!owned_text(part_, 0, std::move(part.field_name), row, error) ||
                        !optional(part_, 1, part.file_name, row, error) ||
                        !optional(part_, 2, part.content_type, row, error) ||
                        !optional(part_, 3, part.text, row, error) ||
                        !bytes(part_, 4, part.bytes, row, error)) return {};
                }
                parts_value = heap_->make_array_owned(word(parts_), part_count, std::move(parts), error);
                if (!parts_value) return {};
                if (part_count == 0) empty_multipart_parts_ = parts_value;
            }
            request[request_.offsets[3]]=h->payload;request[request_.offsets[6]]=parts_value->payload;request[request_.offsets[9]]=input.secure;
            request[request_.offsets[11]]=raw_headers->payload;
            request[request_.offsets[12]]=raw_trailers->payload;
            request[request_.offsets[14]]=std::bit_cast<std::uint64_t>(static_cast<std::int64_t>(input.http_version_major));
            request[request_.offsets[15]]=std::bit_cast<std::uint64_t>(static_cast<std::int64_t>(input.http_version_minor));
            request[request_.offsets[16]]=body_stream_token;
            if(!request_text(request_,0,std::move(input.method),methods_,request,error) || !request_text(request_,1,std::move(input.path),paths_,request,error) || !request_field(2,std::move(input.query),empty_request_fields_[0],request,error,&ComponentHeap::make_string_owned) ||
                !request_field(4,std::move(input.body_text),empty_request_fields_[1],request,error,&ComponentHeap::make_string_owned) ||
                !request_field(5,std::span<const std::uint8_t>(input.body_bytes),empty_request_fields_[2],request,error,&ComponentHeap::make_bytes) ||
                !optional(request_,7,input.multipart_error,request,error) || !request_text(request_,8,std::move(input.remote_address),remote_addresses_,request,error) ||
                !request_text(request_,10,std::move(input.url),urls_,request,error) ||
                !request_field(13,std::move(input.http_version),empty_request_fields_[3],request,error,&ComponentHeap::make_string_owned) ||
                !optional_resource(request_,17,input.node_request,request,error))return {};
            auto value = std::unique_ptr<ComponentOwnedValue>(new ComponentOwnedValue(
                program_->shapes(), references_, request_.node, std::move(request)));
            if (!value->visit([](VjValue) { return true; }, error)) return {};
            return value;
        }catch(const std::bad_alloc&){error="HTTP request component allocation failed";return {};}
    }
    unsigned request_body_bytes_word() const { return word(request_.children[5]); }
    std::unique_ptr<ValueConstruction> make_node_value(
        std::shared_ptr<NativeResource> resource,std::string& error){
        if(!enter(error) || !resource)return {};
        Busy guard(busy_);
        const auto& optional=*request_.optionals[17];
        const auto& type=program_->shapes()->graph().nodes()[request_.children[17]];
        const auto value_word=word(type.children[optional.child]);
        auto output=ValueConstruction::create(program_->shapes(),roots_,value_word,error);
        if(!output)return {};
        const auto handle=heap_->make_resource(value_word,std::move(resource),error);
        if(!handle)return {};
        const std::array<std::uint64_t,1> payload{handle->payload};
        if(!output->write({},payload,error))return {};
        return output;
    }
    bool write_request_body_bytes(ValueConstruction& value,std::span<const std::uint8_t> input,
        std::string& error) {
        if(!enter(error))return false;
        Busy guard(busy_);
        const auto bytes_value=heap_->make_bytes(request_body_bytes_word(),input,error);
        if(!bytes_value)return false;
        const std::array<std::uint64_t,1> payload{bytes_value->payload};
        return value.write({},payload,error);
    }
    std::optional<VjValue> make_request_trailers(
        const std::vector<std::pair<std::string, std::string>>& input, std::string& error) {
        if(!enter(error))return {};
        Busy guard(busy_);
        return make_raw_trailers(input,error);
    }
    struct ListenConfig {std::string host;unsigned port;std::size_t body_limit;HttpKeepAliveTimeouts keep_alive;};
    std::optional<ListenConfig> read_config(ValueConstruction& input,std::string& error){
        if(!enter(error) || !owns(input,config_.node,error))return {};Busy guard(busy_);
        try{
            std::optional<ListenConfig> result;
            if(!input.borrow([&](auto words,auto& detail){const auto host=heap_->string(reference(words[config_.offsets[0]]),detail);if(!host)return false;
                const auto port=std::bit_cast<std::int64_t>(words[config_.offsets[1]]),bytes=std::bit_cast<std::int64_t>(words[config_.offsets[2]]);
                if(bytes<=0 || std::uint64_t(bytes)>SIZE_MAX || !valid_http_request_body_limit(static_cast<std::size_t>(bytes))){detail="HTTP maxRequestBodyBytes must be in the range 1..4296015872";return false;}
                if(!is_valid_http_listen_host(*host)){detail="HTTP host must be non-empty and contain no NUL bytes";return false;}
                if(port<0 || port>65535){detail="HTTP listen port is invalid";return false;}
                const auto timeout_ms=std::bit_cast<std::int64_t>(words[config_.offsets[3]]);
                const auto buffer_ms=std::bit_cast<std::int64_t>(words[config_.offsets[4]]);
                if(!valid_http_keep_alive_timeouts(timeout_ms,buffer_ms)){detail="HTTP keepAliveTimeout and keepAliveTimeoutBuffer must not be negative";return false;}
                result=ListenConfig{std::string(*host),static_cast<unsigned>(port),static_cast<std::size_t>(bytes),
                    {static_cast<std::uint64_t>(timeout_ms),static_cast<std::uint64_t>(buffer_ms)}};return true;
            },error))return {};
            return result;
        }catch(const std::bad_alloc&){error="HTTP listen configuration copy failed";return {};}
    }
    bool bind_transfer(std::string& error) {
        return select(VJCompilerHostType::HttpTransferResult,
            std::array<std::string_view,4>{"status","httpStatus","error","headersSent"},transfer_,error);
    }

    std::unique_ptr<ValueConstruction> make_transfer(HttpTransportFileResult result, std::string& error) {
        auto value = ValueConstruction::create(program_->shapes(),roots_,word(transfer_.node),error);
        if (!value) return {};
        using State = HttpTransportFileResult::State;
        std::array<std::uint64_t,4> words{};
        words[transfer_.offsets[0]] = result.state == State::completed ? 0 : result.state == State::failed ? 1 : 2;
        words[transfer_.offsets[1]] = result.status;
        words[transfer_.offsets[3]] = result.headers_sent;
        if (!owned_text(transfer_,2,std::move(result.error),words,error) || !value->write({},words,error))
            return {};
        return value;
    }

    std::optional<std::vector<std::pair<HttpTransportText, HttpTransportText>>> read_headers(
        std::uint64_t header_word, std::string& error) {
        const auto headers = heap_->array_view(headers_,reference(header_word),error);
        if (!headers) return {};
        std::vector<std::pair<HttpTransportText, HttpTransportText>> fields;
        fields.reserve(headers->size());
        const auto header_text = [&](VjValue field) -> std::optional<HttpTransportText> {
            const auto text = heap_->string(field,error);
            if (!text) return {};
            if (text->size() >= sizeof(std::string)) {
                const auto backing = heap_->string_info(field,error);
                if (!backing) return {};
                if (backing->covers_backing()) return HttpTransportText(backing->share_data(),text->size());
            }
            return HttpTransportText(*text);
        };
        for (std::size_t i = 0; i < headers->size(); ++i) {
            const auto row = headers->get(i);
            if (!row) { error = "HTTP response header index is out of bounds"; return {}; }
            auto name = header_text(reference((*row)[header_.offsets[0]]));
            if (!name) return {};
            auto value = header_text(reference((*row)[header_.offsets[1]]));
            if (!value) return {};
            fields.emplace_back(std::move(*name),std::move(*value));
        }
        return fields;
    }

    std::optional<HttpTransportResponseHead> read_head(
        std::uint64_t status_word, std::uint64_t header_word, std::string& error) {
        const auto status = std::bit_cast<std::int64_t>(status_word);
        if (!validHttpFinalStatus(status)) { error = "HTTP final status is outside 200..999"; return {}; }
        auto headers = read_headers(header_word,error);
        if (!headers) return {};
        HttpTransportResponseHead head;
        head.status = static_cast<unsigned>(status);
        head.headers = std::move(*headers);
        return head;
    }

    std::optional<HttpTransportResponse> read_response_words(
        std::span<const std::uint64_t> words, std::string& error) {
        auto head = read_head(words[response_.offsets[0]],words[response_.offsets[1]],error);
        if (!head) return {};
        const auto body = heap_->string_info(reference(words[response_.offsets[2]]),error);
        if (!body) return {};
        const auto file = heap_->string(reference(words[response_.offsets[3]]),error);
        if (!file) return {};
        const auto& optional = response_.optionals[5];
        if (!optional) { error="HTTP response byte-body layout was not frozen"; return {}; }
        const auto body_bytes_tag = words[response_.offsets[5]];
        if (body_bytes_tag != optional->absent && body_bytes_tag != optional->present) {
            error="HTTP response byte-body discriminator is invalid"; return {};
        }
        HttpTransportText response_body(body->share_data(),body->text().size());
        if (body_bytes_tag == optional->present) {
            if (!body->text().empty() || !file->empty()) {
                error="HTTP response cannot combine byte body with text or file body"; return {};
            }
            const auto payload = heap_->bytes(reference(words[response_.offsets[5] + optional->payload_offset]),error);
            if (!payload) return {};
            std::string data;
            if (!payload->empty()) data.assign(reinterpret_cast<const char*>(payload->data()),payload->size());
            response_body = HttpTransportText(std::move(data));
        }
        return HttpTransportResponse{head->status,std::move(head->headers),std::move(response_body),std::string(*file),
            words[response_.offsets[4]] != 0};
    }

    std::optional<HttpTransportText> read_chunk(std::uint64_t payload, std::string& error) {
        const auto bytes = heap_->bytes(reference(payload),error);
        if (!bytes) return {};
        return bytes->empty() ? HttpTransportText{} :
            HttpTransportText(std::string(reinterpret_cast<const char*>(bytes->data()),bytes->size()));
    }

    std::optional<HttpTransportResponse> read_response(ComponentTaskStore& tasks,VjValue task,std::string& error){
        if(!enter(error))return {};
        const auto& shapes=*program_->shapes();
        if(!tasks.belongs_to(shapes,*references_)){
            error="HTTP response Task belongs to a foreign execution owner";return {};
        }
        Busy guard(busy_);
        try{
            std::optional<HttpTransportResponse> result;
            if(!tasks.borrow_result_with_shape(task,[&](auto shape,auto words,auto& detail){
                if(!shapes.graph().structurally_equivalent(shape,response_.node) ||
                   words.size()!=shapes.layouts()[response_.node].words){
                    detail="HTTP response Task result differs from the admitted Response shape";return false;
                }
                result = read_response_words(words,detail);
                return bool(result);
            },error))return {};
            return result;
        }catch(const std::bad_alloc&){error="HTTP response component copy failed";return {};}
    }
};
} // namespace vj::engine::cpp
