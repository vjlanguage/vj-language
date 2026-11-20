#include "vj/crypto_uuid.hpp"
#include "support/isolated_module_runner.hpp"
#include "support/require.hpp"
#include <array>
#include <cstdio>
#include <set>
#include <thread>
#include <vector>
#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace vj::engine::cpp;

static void uuid_format_uniqueness_and_argument_contract() {
    ValueStore values;
    std::string error;
    VjValue result{};
    using Identity = VJCompilerHostIdentity;
    using Type = VJCompilerHostType;
    std::set<std::string> identifiers;
    for (std::size_t generated = 0; generated < 300; ++generated) {
        VJ_TEST_REQUIRE(call_crypto_uuid(values, Identity::CryptoUuid,
            static_cast<std::uint32_t>(Type::String), {}, result, error) == VJ_STATUS_OK);
        const auto text = values.string_view(result, error);
        VJ_TEST_REQUIRE(text && text->size() == 36);
        for (std::size_t index = 0; index < text->size(); ++index) {
            if (index == 8 || index == 13 || index == 18 || index == 23) {
                VJ_TEST_REQUIRE((*text)[index] == '-');
            } else {
                VJ_TEST_REQUIRE(((*text)[index] >= '0' && (*text)[index] <= '9') ||
                    ((*text)[index] >= 'a' && (*text)[index] <= 'f'));
            }
        }
        VJ_TEST_REQUIRE((*text)[14] == '4');
        VJ_TEST_REQUIRE((*text)[19] == '8' || (*text)[19] == '9' ||
            (*text)[19] == 'a' || (*text)[19] == 'b');
        VJ_TEST_REQUIRE(identifiers.emplace(*text).second);
    }
    VJ_TEST_REQUIRE(call_crypto_uuid(values, Identity::CryptoUuid,
        static_cast<std::uint32_t>(Type::Int), {}, result, error) == VJ_STATUS_FAILED);
    VJ_TEST_REQUIRE(call_crypto_uuid(values, Identity::CryptoUuid,
        static_cast<std::uint32_t>(Type::String), std::array{VjValue{VJ_VALUE_INT, 0, 1}},
        result, error) == VJ_STATUS_FAILED);
}

static void entropy_blocks_are_unique_across_threads() {
    constexpr std::size_t thread_count = 4;
    constexpr std::size_t blocks_per_thread = 256;
    std::array<std::vector<std::array<unsigned char, 16>>, thread_count> thread_blocks;
    std::array<std::thread, thread_count> threads;
    for (std::size_t thread = 0; thread < thread_count; ++thread) {
        threads[thread] = std::thread([&, thread] {
            auto& blocks = thread_blocks[thread];
            blocks.reserve(blocks_per_thread);
            for (std::size_t index = 0; index < blocks_per_thread; ++index) {
                std::array<unsigned char, 16> block{};
                crypto_uuid_random_block(block);
                blocks.push_back(block);
            }
        });
    }
    for (auto& thread : threads) thread.join();
    std::set<std::array<unsigned char, 16>> unique_blocks;
    for (const auto& blocks : thread_blocks) {
        for (const auto& block : blocks) VJ_TEST_REQUIRE(unique_blocks.emplace(block).second);
    }
}

#if !defined(_WIN32)
static void entropy_cache_is_refreshed_after_fork() {
    std::array<unsigned char, 16> before_fork{};
    crypto_uuid_random_block(before_fork);
    int pipe_fds[2]{};
    VJ_TEST_REQUIRE(::pipe(pipe_fds) == 0);
    const pid_t child = ::fork();
    VJ_TEST_REQUIRE(child >= 0);
    if (child == 0) {
        ::close(pipe_fds[0]);
        std::array<unsigned char, 16> child_block{};
        crypto_uuid_random_block(child_block);
        const auto written = ::write(pipe_fds[1], child_block.data(), child_block.size());
        ::close(pipe_fds[1]);
        ::_exit(written == static_cast<ssize_t>(child_block.size()) ? 0 : 1);
    }
    ::close(pipe_fds[1]);
    std::array<unsigned char, 16> child_block{};
    std::size_t received = 0;
    while (received < child_block.size()) {
        const auto count = ::read(pipe_fds[0], child_block.data() + received,
            child_block.size() - received);
        VJ_TEST_REQUIRE(count > 0);
        received += static_cast<std::size_t>(count);
    }
    ::close(pipe_fds[0]);
    int child_status = 0;
    const pid_t waited = ::waitpid(child, &child_status, 0);
    VJ_TEST_REQUIRE(waited == child);
    VJ_TEST_REQUIRE(WIFEXITED(child_status) && WEXITSTATUS(child_status) == 0);
    std::array<unsigned char, 16> parent_next{};
    crypto_uuid_random_block(parent_next);
    VJ_TEST_REQUIRE(child_block != parent_next);
}
#endif

int main(int argc, char** argv) {
    vj::test::IsolatedModuleRunner modules;
    const int configured = modules.configure(argc, argv, "component crypto uuid");
    if (configured != 0) return configured;
    modules.run("uuid_format_uniqueness_and_argument_contract",
        uuid_format_uniqueness_and_argument_contract);
    modules.run("entropy_blocks_are_unique_across_threads", entropy_blocks_are_unique_across_threads);
#if !defined(_WIN32)
    modules.run("entropy_cache_is_refreshed_after_fork", entropy_cache_is_refreshed_after_fork);
#endif
    return modules.finish();
}
