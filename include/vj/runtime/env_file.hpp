#pragma once

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include "vj/utf8_scalars.hpp"

namespace vj::runtime {

inline bool env_space(char c) { return c==' ' || c=='\t' || c=='\n' || c=='\r'; }
inline bool env_key_start(char c) { return (c>='A' && c<='Z') || (c>='a' && c<='z') || c=='_'; }
inline bool env_key_part(char c) { return env_key_start(c) || (c>='0' && c<='9'); }

inline std::optional<std::string> require_environment_variable(std::string_view name,
                                                               std::string& error) {
    error.clear();
    const std::string key(name);
    if (const auto* value = std::getenv(key.c_str())) return std::string(value);
    error = "required environment variable is not set: " + key;
    return std::nullopt;
}

// Parse first, then install defaults on the startup thread. Never evaluate text.
inline bool parse_env_file(std::string_view text,std::map<std::string,std::string>& values,std::string& error) {
    error.clear();values.clear();
    if(text.find('\0')!=text.npos){error="environment file contains NUL";return false;}
    if(!vj::engine::cpp::utf8_scalar_count(text)){error="environment file is not valid UTF-8";return false;}
    if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
    std::string normalized;
    for(std::size_t i=0;i<text.size();++i){if(text[i]=='\r' && i+1<text.size() && text[i+1]=='\n')continue;normalized+=text[i];}
    if(normalized.find('\r')!=normalized.npos){error="environment file contains a lone carriage return";return false;}
    text=normalized;std::size_t at=0,line=1;
    const auto fail=[&](){error="invalid environment assignment at line "+std::to_string(line);values.clear();return false;};
    const auto skip_horizontal=[&](){while(at<text.size() && (text[at]==' ' || text[at]=='\t' || text[at]=='\r'))++at;};
    while(at<text.size()){
        skip_horizontal();
        if(at==text.size())break;
        if(text[at]=='\n'){++at;++line;continue;}
        if(text[at]=='#'){while(at<text.size() && text[at]!='\n')++at;continue;}
        if(text.substr(at,7)=="export ") {
            auto candidate=at+7;while(candidate<text.size() && (text[candidate]==' ' || text[candidate]=='\t'))++candidate;
            if(candidate<text.size() && env_key_start(text[candidate]))at=candidate;
        }
        if(at==text.size() || !env_key_start(text[at]))return fail();
        const auto key_begin=at++;while(at<text.size() && env_key_part(text[at]))++at;
        std::string key(text.substr(key_begin,at-key_begin));skip_horizontal();
        if(at==text.size() || text[at++]!='=')return fail();
        const auto value_start=at;
        skip_horizontal();std::string value;
        if(at>value_start && (at==text.size() || text[at]=='\n' || text[at]=='#'))return fail();
        if(at<text.size() && (text[at]=='\'' || text[at]=='"')){
            const auto quote=text[at++];bool closed=false;
            while(at<text.size()){
                const auto c=text[at++];if(c==quote){closed=true;break;}
                if(c=='\n')++line;
                if(quote=='"' && c=='\\' && at<text.size() && text[at]=='n'){value+='\n';++at;}
                else value+=c;
            }
            if(!closed)return fail();skip_horizontal();
            if(at<text.size() && text[at]!='\n' && text[at]!='#')return fail();
            if(at<text.size() && text[at]=='#')while(at<text.size() && text[at]!='\n')++at;
        }else{
            const auto begin=at;while(at<text.size() && text[at]!='\n' && text[at]!='#')++at;
            auto end=at;while(end>begin && env_space(text[end-1]))--end;
            value=text.substr(begin,end-begin);
            if(at<text.size() && text[at]=='#')while(at<text.size() && text[at]!='\n')++at;
        }
        values[std::move(key)]=std::move(value);
    }
    return true;
}

inline bool load_env_file(const std::filesystem::path& path,bool required,std::string& error) {
    error.clear();std::error_code ec;
    const bool present=std::filesystem::exists(path,ec);
    if(ec || (!present && required)){error="environment file is unavailable: "+path.string();return false;}
    if(!present)return true;
    std::ifstream file(path,std::ios::binary);
    if(!file){error="environment file cannot be read: "+path.string();return false;}
    std::string bytes;char chunk[4096];
    while(file){file.read(chunk,sizeof(chunk));bytes.append(chunk,static_cast<std::size_t>(file.gcount()));}
    if(!file.eof()){error="environment file read failed: "+path.string();return false;}
    std::map<std::string,std::string> values;
    if(!parse_env_file(bytes,values,error)){error=path.string()+": "+error;return false;}
    for(const auto& [key,value]:values){
        if(std::getenv(key.c_str())!=nullptr)continue;
#if defined(_WIN32)
        const auto result=_putenv_s(key.c_str(),value.c_str());
#else
        const auto result=setenv(key.c_str(),value.c_str(),0);
#endif
        if(result!=0){error="environment default installation failed";return false;}
    }
    return true;
}

inline std::filesystem::path entry_env_file(const std::filesystem::path& entry) {
    auto directory=std::filesystem::absolute(entry).parent_path();
    for(auto candidate=directory;!candidate.empty();candidate=candidate.parent_path()){
        std::error_code error;
        if(std::filesystem::is_regular_file(candidate/"vj.json",error))return candidate/".env";
        if(candidate==candidate.root_path())break;
    }
    return directory/".env";
}

} // namespace vj::runtime
