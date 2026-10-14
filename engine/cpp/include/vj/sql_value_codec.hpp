#ifndef VJ_CPP_SQL_VALUE_CODEC_HPP
#define VJ_CPP_SQL_VALUE_CODEC_HPP
#include "vj/checked_host_record.hpp"
#include "vj/sqlite_connection.hpp"
#include <bit>
#include <limits>

namespace vj::engine::cpp {
// Program-owned checked layouts; no frontend pointers or borrowed row bytes escape.
class SqlValueCodec final {
public:
    // The compiler supplies the canonical nominal node authenticated by its
    // checked host contract. No IR or source declaration pointer is retained.
    static std::optional<SqlValueCodec> bind_checked(std::uint32_t variant_node,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        ValueStore& values, std::string& error) {
        return bind_layouts(variant_node, graph, values,
            [&](std::uint32_t node) { return layouts.layout(node, values); }, error);
    }
    static std::optional<SqlValueCodec> bind_prepared(std::uint32_t variant_node,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts, std::string& error) {
        error.clear();
        if (!layouts.belongs_to(graph, owner)) {
            error = "SqlValue codec requires its exact prepared graph and layout owner"; return std::nullopt;
        }
        return bind_layouts(variant_node, graph, owner.values(),
            [&](std::uint32_t node) { return layouts.layout(node); }, error);
    }
    [[nodiscard]] bool belongs_to(const ValueStore& values) const noexcept {
        return owner_ && owner_ == values.arena_id() && variant_layout_ && row_layout_;
    }
    [[nodiscard]] std::optional<SqlValueCodec> extend(const SqlValueCodec& next, std::string& error) const {
        error.clear();
        if (owner_ != next.owner_ || variant_layout_ != next.variant_layout_ || row_layout_ != next.row_layout_ ||
            tags_ != next.tags_ || (rows_layout_ && next.rows_layout_ && rows_layout_ != next.rows_layout_)) {
            error = "accepted SqlValue codec identities cannot be replaced"; return std::nullopt;
        }
        auto result = *this;
        if (!result.rows_layout_) result.rows_layout_ = next.rows_layout_;
        return result;
    }
private:
    template<class Layout>
    static std::optional<SqlValueCodec> bind_layouts(std::uint32_t variant_node,
        const CheckedTypeGraph& graph, ValueStore& values, Layout&& layout_for, std::string& error) {
        error.clear();
        const auto nodes = graph.nodes();
        if (!values.arena_id() || variant_node >= nodes.size()) {
            error = "SqlValue codec requires a valid checked node and live owner"; return std::nullopt;
        }
        const auto& node = nodes[variant_node];
        const auto layout = layout_for(variant_node);
        const std::array<std::string_view,5> names{"Null","Bool","Integer","Float","String"};
        const std::array kinds{IR_TYPE_VOID,IR_TYPE_I1,IR_TYPE_I64,IR_TYPE_F64,IR_TYPE_STRING};
        std::array<std::size_t,5> fields{};
        if (node.kind != IR_TYPE_STRUCT || !node.is_variant || node.name.empty() ||
            node.defining_module.empty() || !node.has_declaration_offset || !node.nominal_arguments.empty() ||
            !layout || node.variant_tags.size() != 5 || !checked_host_record_fields(node,names,fields)) {
            error = "SqlValue codec enum schema mismatch"; return std::nullopt;
        }
        SqlValueCodec result; result.owner_ = values.arena_id(); result.variant_layout_ = *layout;
        for (std::size_t j = 0; j < names.size(); ++j) {
            const auto payload = node.children[fields[j]];
            const auto tag = node.variant_tags[fields[j]];
            if (payload >= nodes.size() || nodes[payload].kind != kinds[j] ||
                std::count(node.variant_tags.begin(), node.variant_tags.end(), tag) != 1) {
                error = "SqlValue codec payload or tag mismatch"; return std::nullopt;
            }
            result.tags_[j] = tag;
        }
        for(std::uint32_t i=0;i<nodes.size();++i) {
            const auto& row=nodes[i];
            if(row.kind!=IR_TYPE_ARRAY || row.array_fixed_length || row.children.size()!=1 ||
                !graph.equivalent(row.children[0],variant_node))continue;
            const auto layout=layout_for(i);
            if(!layout || (result.row_layout_ && result.row_layout_!=*layout)) {
                error="SqlValue codec has conflicting row layouts";return std::nullopt;
            }
            result.row_layout_=*layout;
            for(std::uint32_t j=0;j<nodes.size();++j) {
                const auto& rows=nodes[j];
                if(rows.kind!=IR_TYPE_ARRAY || rows.array_fixed_length || rows.children.size()!=1 ||
                    !graph.equivalent(rows.children[0],i))continue;
                const auto outer=layout_for(j);
                if(!outer || (result.rows_layout_ && result.rows_layout_!=*outer)) {
                    error="SqlValue codec has conflicting result layouts";return std::nullopt;
                }
                result.rows_layout_=*outer;
            }
        }
        if(!result.row_layout_) {
            error="SqlValue codec requires a checked parameter-array layout";return std::nullopt;
        }
        return result;
    }
public:
    std::optional<std::vector<SqliteValue>> detach_parameters(
        ValueStore& values,VjValue array,std::string& error,
        std::size_t byte_budget=std::numeric_limits<std::size_t>::max()) const {
        error.clear();
        if(values.arena_id()!=owner_) {error="SqlValue codec owner mismatch";return std::nullopt;}
        const auto layout=values.array_layout(array,error);
        if(!layout || *layout!=row_layout_) {
            if(layout)error="SQL parameters have the wrong checked array layout";return std::nullopt;
        }
        auto length=values.array_length(array,error);if(!length)return std::nullopt;
        if(*length>byte_budget/sizeof(SqliteValue)) {
            error="SQL parameter byte budget exhausted";return std::nullopt;
        }
        std::size_t bytes=*length*sizeof(SqliteValue);
        std::vector<SqliteValue> result;result.reserve(*length);
        for(std::size_t i=0;i<*length;++i) {
            auto item=values.inspect_array_element(array,i,error);if(!item)return std::nullopt;
            auto tag=values.variant_tag(*item,variant_layout_,error);if(!tag)return std::nullopt;
            auto found=std::find(tags_.begin(),tags_.end(),*tag);
            if(found==tags_.end()) {error="Unknown SqlValue tag";return std::nullopt;}
            const auto alternative=static_cast<std::size_t>(found-tags_.begin());
            if(alternative==0) {result.emplace_back(std::monostate{});continue;}
            auto payload=values.variant_payload(*item,variant_layout_,*tag,error);if(!payload)return std::nullopt;
            switch(alternative) {
            case 1: result.emplace_back(payload->payload!=0);break;
            case 2: result.emplace_back(std::bit_cast<std::int64_t>(payload->payload));break;
            case 3: result.emplace_back(std::bit_cast<double>(payload->payload));break;
            case 4: {
                auto text=values.string_view(*payload,error);if(!text)return std::nullopt;
                if(text->size()>byte_budget-bytes) {
                    error="SQL parameter byte budget exhausted";return std::nullopt;
                }
                bytes+=text->size();result.emplace_back(std::string(*text));break;
            }
            default: std::terminate();
            }
        }
        return result;
    }
    std::optional<VjValue> publish_rows(ValueStore& values,const SqliteRows& rows,
        std::string& error) const {
        error.clear();
        if(values.arena_id()!=owner_ || !rows_layout_) {error="SqlValue row publication has no checked owner/layout";return std::nullopt;}
        std::vector<VjValue> published;published.reserve(rows.size());
        for(const auto& row:rows) {
            std::vector<VjValue> fields;fields.reserve(row.size());
            for(const auto& field:row) {
                const auto alternative=field.index();std::optional<VjValue> payload;
                switch(alternative) {
                case 0:break;
                case 1:payload=VjValue{VJ_VALUE_BOOL,0,std::get<bool>(field)?1U:0U};break;
                case 2:payload=VjValue{VJ_VALUE_INT,0,std::bit_cast<std::uint64_t>(std::get<std::int64_t>(field))};break;
                case 3:payload=VjValue{VJ_VALUE_FLOAT64,0,std::bit_cast<std::uint64_t>(std::get<double>(field))};break;
                case 4:payload=values.make_string(std::get<std::string>(field),error);if(!payload)return std::nullopt;break;
                default:std::terminate();
                }
                auto value=values.make_variant(variant_layout_,tags_[alternative],payload,error);
                if(!value)return std::nullopt;fields.push_back(*value);
            }
            auto value=values.make_typed_array(row_layout_,fields,error);if(!value)return std::nullopt;
            published.push_back(*value);
        }
        return values.make_typed_array(rows_layout_,published,error);
    }
std::uint32_t rows_layout() const noexcept { return rows_layout_; }
private:
    std::uint32_t owner_=0,variant_layout_=0,row_layout_=0,rows_layout_=0;
    std::array<std::int64_t,5> tags_{};
};
} // namespace vj::engine::cpp
#endif
