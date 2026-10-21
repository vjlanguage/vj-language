#pragma once

#include "vj/checked_module_initialization.hpp"

namespace vj::engine::cpp {

// A bounded graph section. Its enclosing checked catalog must authenticate
// semantic edges and exact storage authority; this is not a program certificate.
class CheckedModuleInitializationCodec final {
    static constexpr std::size_t header_bytes=128;
    static constexpr std::size_t row_bytes=104;
    static constexpr std::size_t owner_bytes=96;
    static constexpr std::size_t function_bytes=40;
    static void append(std::vector<std::uint8_t>& bytes,std::uint64_t word,unsigned width) {
        for (unsigned i=0;i<width;++i) bytes.push_back(static_cast<std::uint8_t>(word>>(8*i)));
    }
    static std::uint64_t read(std::span<const std::uint8_t> bytes,std::size_t at,unsigned width) {
        std::uint64_t word=0;
        for (unsigned i=0;i<width;++i) word|=std::uint64_t(bytes[at+i])<<(8*i);
        return word;
    }
    static void append_owner(std::vector<std::uint8_t>& bytes,const CheckedModuleOwner& owner) {
        for (const auto* value:{&owner.package.digest,&owner.identity,&owner.generation})
            bytes.insert(bytes.end(),value->begin(),value->end());
    }
    static CheckedModuleOwner read_owner(std::span<const std::uint8_t> bytes,std::size_t at) {
        CheckedModuleOwner owner;
        for (auto* value:{&owner.package.digest,&owner.identity,&owner.generation}) {
            std::copy_n(bytes.begin()+at,32,value->begin());at+=32;
        }
        return owner;
    }
    static bool contains_root(const CheckedModuleInitializationGraph& graph,const CheckedModuleOwner& root) {
        const auto& modules=graph.modules();
        const auto found=std::lower_bound(modules.begin(),modules.end(),root.identity,
            [](const auto& row,const auto& identity) {return row.owner.identity<identity;});
        return found!=modules.end() && found->owner==root;
    }
public:
    static constexpr std::size_t default_byte_limit=128*1024*1024;
    struct Decoded final {
        CheckedModuleInitializationGraph graph;
        CheckedModuleOwner root;
    };

    static std::optional<std::vector<std::uint8_t>> encode(
        const CheckedModuleInitializationGraph& graph,const CheckedModuleOwner& root,
        std::string& error,std::size_t byte_limit=default_byte_limit) {
        error.clear();
        const auto& modules=graph.modules();
        if (modules.empty() || modules.size()>CheckedModuleInitializationGraph::maximum_modules ||
            !contains_root(graph,root) || byte_limit<header_bytes) {
            error="initialization graph transport has an invalid root, module count or byte limit";return {};
        }
        std::size_t size=header_bytes,edges=0,initializers=0;
        for (const auto& row:modules) {
            if (row.dependencies.size()>CheckedModuleInitializationGraph::maximum_edges-edges ||
                row.initializers.size()>CheckedModuleInitializationGraph::maximum_initializers-initializers ||
                row_bytes>byte_limit-size) {
                error="initialization graph transport exceeds limits";return {};
            }
            size+=row_bytes;edges+=row.dependencies.size();initializers+=row.initializers.size();
            if (row.dependencies.size()>(byte_limit-size)/owner_bytes) {
                error="initialization graph dependency transport exceeds byte limits";return {};
            }
            size+=row.dependencies.size()*owner_bytes;
            if (row.initializers.size()>(byte_limit-size)/function_bytes) {
                error="initialization graph initializer transport exceeds byte limits";return {};
            }
            size+=row.initializers.size()*function_bytes;
        }
        std::vector<std::uint8_t> bytes;bytes.reserve(size);
        append(bytes,0x47494a56,4);append(bytes,1,4); // VJIG1.
        append(bytes,modules.size(),4);append(bytes,edges,4);append(bytes,initializers,4);
        append(bytes,0,4);append(bytes,0,8);append_owner(bytes,root);
        for (const auto& row:modules) {
            append_owner(bytes,row.owner);append(bytes,row.dependencies.size(),4);append(bytes,row.initializers.size(),4);
            for (const auto& dependency:row.dependencies) append_owner(bytes,dependency);
            for (const auto& id:row.initializers) {
                bytes.insert(bytes.end(),id.package.digest.begin(),id.package.digest.end());append(bytes,id.symbol,8);
            }
        }
        return bytes;
    }

    static std::optional<Decoded> decode(std::span<const std::uint8_t> bytes,
        std::span<const CheckedInitializerOwner> initializer_owners,
        const CheckedLinkedProgramMetadata& metadata,std::string& error,
        std::size_t byte_limit=default_byte_limit) {
        error.clear();
        const auto reject=[&]()->std::optional<Decoded> {
            error="initialization graph transport is malformed, noncanonical or oversized";return {};
        };
        if (bytes.size()<header_bytes || bytes.size()>byte_limit || read(bytes,0,4)!=0x47494a56 ||
            read(bytes,4,4)!=1 || read(bytes,20,4) || read(bytes,24,8)) return reject();
        const auto count=read(bytes,8,4),edge_count=read(bytes,12,4),initializer_count=read(bytes,16,4);
        if (!count || count>CheckedModuleInitializationGraph::maximum_modules ||
            count>(bytes.size()-header_bytes)/row_bytes ||
            edge_count>CheckedModuleInitializationGraph::maximum_edges ||
            initializer_count>CheckedModuleInitializationGraph::maximum_initializers) return reject();
        const auto root=read_owner(bytes,32);
        std::size_t at=header_bytes,edges=0,initializers=0;
        std::vector<CheckedModuleInitialization> rows;rows.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i=0;i<count;++i) {
            if (bytes.size()-at<row_bytes) return reject();
            CheckedModuleInitialization row;row.owner=read_owner(bytes,at);at+=owner_bytes;
            const auto dependencies=read(bytes,at,4),functions=read(bytes,at+4,4);at+=8;
            if ((!rows.empty() && !(rows.back().owner.identity<row.owner.identity)) ||
                dependencies>edge_count-edges || functions>initializer_count-initializers ||
                dependencies>(bytes.size()-at)/owner_bytes) return reject();
            const auto dependency_end=at+static_cast<std::size_t>(dependencies)*owner_bytes;
            if (functions>(bytes.size()-dependency_end)/function_bytes) return reject();
            row.dependencies.reserve(static_cast<std::size_t>(dependencies));
            for (std::uint64_t j=0;j<dependencies;++j) {
                row.dependencies.push_back(read_owner(bytes,at));at+=owner_bytes;
            }
            row.initializers.reserve(static_cast<std::size_t>(functions));
            for (std::uint64_t j=0;j<functions;++j) {
                CheckedFunctionId id;std::copy_n(bytes.begin()+at,32,id.package.digest.begin());
                id.symbol=read(bytes,at+32,8);at+=function_bytes;row.initializers.push_back(id);
            }
            edges+=static_cast<std::size_t>(dependencies);initializers+=static_cast<std::size_t>(functions);
            rows.push_back(std::move(row));
        }
        if (at!=bytes.size() || edges!=edge_count || initializers!=initializer_count) return reject();
        auto graph=CheckedModuleInitializationGraph::admit(rows,initializer_owners,metadata,error);
        if (!graph) return {};
        if (!contains_root(*graph,root)) return reject();
        return Decoded{std::move(*graph),root};
    }
};

} // namespace vj::engine::cpp
