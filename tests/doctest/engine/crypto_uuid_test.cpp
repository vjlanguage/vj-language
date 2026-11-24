#include "vj/crypto_uuid.hpp"
#include "isolated_doctest.hpp"
#include "doctest/doctest.h"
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
        REQUIRE_UNARY(call_crypto_uuid(values, Identity::CryptoUuid,
            static_cast<std::uint32_t>(Type::String), {}, result, error) == VJ_STATUS_OK);
        const auto text = values.string_view(result, error);
        REQUIRE_UNARY(text && text->size() == 36);
        for (std::size_t index = 0; index < text->size(); ++index) {
            if (index == 8 || index == 13 || index == 18 || index == 23) {
                REQUIRE_UNARY((*text)[index] == '-');
            } else {
                REQUIRE_UNARY(((*text)[index] >= '0' && (*text)[index] <= '9') ||
                    ((*text)[index] >= 'a' && (*text)[index] <= 'f'));
            }
        }
        REQUIRE_UNARY((*text)[14] == '4');
        REQUIRE_UNARY((*text)[19] == '8' || (*text)[19] == '9' ||
            (*text)[19] == 'a' || (*text)[19] == 'b');
        REQUIRE_UNARY(identifiers.emplace(*text).second);
    }
    REQUIRE_UNARY(call_crypto_uuid(values, Identity::CryptoUuid,
        static_cast<std::uint32_t>(Type::Int), {}, result, error) == VJ_STATUS_FAILED);
    REQUIRE_UNARY(call_crypto_uuid(values, Identity::CryptoUuid,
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
        for (const auto& block : blocks) REQUIRE_UNARY(unique_blocks.emplace(block).second);
    }
}

#if !defined(_WIN32)
static void entropy_cache_is_refreshed_after_fork() {
    std::array<unsigned char, 16> before_fork{};
    crypto_uuid_random_block(before_fork);
    int pipe_fds[2]{};
    REQUIRE_UNARY(::pipe(pipe_fds) == 0);
    const pid_t child = ::fork();
    REQUIRE_UNARY(child >= 0);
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
        REQUIRE_UNARY(count > 0);
        received += static_cast<std::size_t>(count);
    }
    ::close(pipe_fds[0]);
    int child_status = 0;
    const pid_t waited = ::waitpid(child, &child_status, 0);
    REQUIRE_UNARY(waited == child);
    REQUIRE_UNARY(WIFEXITED(child_status) && WEXITSTATUS(child_status) == 0);
    std::array<unsigned char, 16> parent_next{};
    crypto_uuid_random_block(parent_next);
    REQUIRE_UNARY(child_block != parent_next);
}
#endif

TEST_CASE("uuid_format_uniqueness_and_argument_contract") {
    uuid_format_uniqueness_and_argument_contract();
}

TEST_CASE("entropy_blocks_are_unique_across_threads") {
    entropy_blocks_are_unique_across_threads();
}

#if !defined(_WIN32)
TEST_CASE("entropy_cache_is_refreshed_after_fork") {
    entropy_cache_is_refreshed_after_fork();
}

#endif

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "component crypto uuid");
}
