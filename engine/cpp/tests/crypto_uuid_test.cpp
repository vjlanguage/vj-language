#include "vj/crypto_uuid.hpp"
#include <cassert>
#include <iostream>
using namespace vj::engine::cpp;
int main() {
    ValueStore values;std::string error;VjValue result{};
    using I=VJCompilerHostIdentity;using T=VJCompilerHostType;
    assert(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::String),{},result,error)==VJ_STATUS_OK);
    auto text=values.string_view(result,error);assert(text && text->size()==36);
    for(std::size_t i=0;i<text->size();++i) {
        if(i==8||i==13||i==18||i==23) assert((*text)[i]=='-');
        else assert(((*text)[i]>='0'&&(*text)[i]<='9')||((*text)[i]>='a'&&(*text)[i]<='f'));
    }
    assert((*text)[14]=='4');
    assert((*text)[19]=='8'||(*text)[19]=='9'||(*text)[19]=='a'||(*text)[19]=='b');
    const auto first=*text;
    assert(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::String),{},result,error)==VJ_STATUS_OK);
    assert(values.string_view(result,error)!=first);
    assert(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::Int),{},result,error)==VJ_STATUS_FAILED);
    assert(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::String),
        std::array{VjValue{VJ_VALUE_INT,0,1}},result,error)==VJ_STATUS_FAILED);
    std::cout<<"C++ cryptographic UUID tests passed\\n";
}
