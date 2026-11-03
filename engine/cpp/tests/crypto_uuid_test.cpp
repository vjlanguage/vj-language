#include "vj/crypto_uuid.hpp"
#include "support/require.hpp"
#include <array>
#include <set>
#include <thread>
#include <vector>
#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif
using namespace vj::engine::cpp;
void crypto_uuid_entropy_cache_tests() {
    ValueStore values;std::string error;VjValue result{};
    using I=VJCompilerHostIdentity;using T=VJCompilerHostType;
    std::set<std::string> identifiers;
    for (std::size_t generated=0;generated<300;++generated) {
        VJ_TEST_REQUIRE(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::String),{},result,error)==VJ_STATUS_OK);
        const auto text=values.string_view(result,error);VJ_TEST_REQUIRE(text && text->size()==36);
        for(std::size_t i=0;i<text->size();++i) {
            if(i==8||i==13||i==18||i==23) VJ_TEST_REQUIRE((*text)[i]=='-');
            else VJ_TEST_REQUIRE(((*text)[i]>='0'&&(*text)[i]<='9')||((*text)[i]>='a'&&(*text)[i]<='f'));
        }
        VJ_TEST_REQUIRE((*text)[14]=='4');
        VJ_TEST_REQUIRE((*text)[19]=='8'||(*text)[19]=='9'||(*text)[19]=='a'||(*text)[19]=='b');
        VJ_TEST_REQUIRE(identifiers.emplace(*text).second);
    }

    constexpr std::size_t thread_count=4;
    constexpr std::size_t blocks_per_thread=256;
    std::array<std::vector<std::array<unsigned char,16>>,thread_count> thread_blocks;
    std::array<std::thread,thread_count> threads;
    for(std::size_t thread=0;thread<thread_count;++thread) {
        threads[thread]=std::thread([&,thread]{
            auto& blocks=thread_blocks[thread];
            blocks.reserve(blocks_per_thread);
            for(std::size_t index=0;index<blocks_per_thread;++index) {
                std::array<unsigned char,16> block{};
                crypto_uuid_random_block(block);
                blocks.push_back(block);
            }
        });
    }
    for(auto& thread:threads) thread.join();
    std::set<std::array<unsigned char,16>> entropy_blocks;
    for(const auto& blocks:thread_blocks)
        for(const auto& block:blocks) VJ_TEST_REQUIRE(entropy_blocks.emplace(block).second);

#if !defined(_WIN32)
    // After fork, the child's first block must come from fresh entropy instead
    // of matching the parent's next buffered block.
    std::array<unsigned char,16> before_fork{};
    crypto_uuid_random_block(before_fork);
    int pipe_fds[2]{};
    const int pipe_result=::pipe(pipe_fds);
    VJ_TEST_REQUIRE(pipe_result==0);
    const pid_t child=::fork();
    VJ_TEST_REQUIRE(child>=0);
    if(child==0) {
        ::close(pipe_fds[0]);
        std::array<unsigned char,16> child_block{};
        crypto_uuid_random_block(child_block);
        const auto written=::write(pipe_fds[1],child_block.data(),child_block.size());
        ::close(pipe_fds[1]);
        ::_exit(written==static_cast<ssize_t>(child_block.size())?0:1);
    }
    ::close(pipe_fds[1]);
    std::array<unsigned char,16> child_block{};
    std::size_t received=0;
    while(received<child_block.size()) {
        const auto count=::read(pipe_fds[0],child_block.data()+received,child_block.size()-received);
        VJ_TEST_REQUIRE(count>0);
        received+=static_cast<std::size_t>(count);
    }
    ::close(pipe_fds[0]);
    int child_status=0;
    const pid_t waited=::waitpid(child,&child_status,0);
    VJ_TEST_REQUIRE(waited==child);
    VJ_TEST_REQUIRE(WIFEXITED(child_status) && WEXITSTATUS(child_status)==0);
    std::array<unsigned char,16> parent_next{};
    crypto_uuid_random_block(parent_next);
    VJ_TEST_REQUIRE(child_block!=parent_next);
#endif

    VJ_TEST_REQUIRE(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::Int),{},result,error)==VJ_STATUS_FAILED);
    VJ_TEST_REQUIRE(call_crypto_uuid(values,I::CryptoUuid,static_cast<std::uint32_t>(T::String),
        std::array{VjValue{VJ_VALUE_INT,0,1}},result,error)==VJ_STATUS_FAILED);
}
