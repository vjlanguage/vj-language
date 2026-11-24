#include "vj/cpp_product_options.hpp"
#include "doctest/doctest.h"
#include <string>
#include <vector>

struct Args {
    std::vector<std::string> storage;
    std::vector<char*> argv;
    int argc;
    Args(std::initializer_list<const char*> values) : argc(int(values.size())) {
        for (auto value : values) storage.emplace_back(value);
        for (auto& value : storage) argv.push_back(value.data());
        argv.push_back(nullptr);
    }
};
TEST_CASE("cpp product option parsing") {
    using P = VjCppSqliteProfile;
    REQUIRE(!vj::engine::cpp::sqlite_storage_policy(static_cast<P>(99)));
    for (const auto& policy : vj::engine::cpp::sqlite_storage_policies)
        REQUIRE(vj::engine::cpp::sqlite_storage_policy(policy.profile) == &policy);
    const char* error = nullptr;
    for (const char* flag : {"--sqlite-profile=auto", "--sqlite-profile=rollback-full", "--sqlite-profile=rollback-persist-full", "--sqlite-profile=wal-full-local"}) {
        for (bool first : {false, true}) {
            Args a = first ? Args{"vj", "run", flag, "--no-cache", "app.vj", "--", "--sqlite-profile=application"}
                           : Args{"vj", "run", "--no-cache", flag, "app.vj", "--", "--sqlite-profile=application"};
            P profile = P::RollbackFull;
            REQUIRE(vj_cpp_parse_storage_option(a.argc, a.argv.data(), profile, error));
            REQUIRE((!error && a.argc == 6 && a.argv[a.argc] == nullptr));
            REQUIRE(std::string_view(a.argv[2]) == "--no-cache");
            REQUIRE(std::string_view(a.argv[3]) == "app.vj");
            REQUIRE(std::string_view(a.argv[5]) == "--sqlite-profile=application");
            REQUIRE(profile == (std::string_view(flag) == "--sqlite-profile=wal-full-local" ? P::WalFullLocal :
                std::string_view(flag) == "--sqlite-profile=rollback-persist-full" ? P::RollbackPersistFull : P::RollbackFull));
        }
    }
    for (const char* flag : {"--sqlite-profile", "--sqlite-profile=", "--sqlite-profile=normal", "--sqlite-profileX=auto"}) {
        Args a{"vj", "run", flag, "app.vj"}; P p=P::RollbackFull;
        REQUIRE((!vj_cpp_parse_storage_option(a.argc,a.argv.data(),p,error) && error));
    }
    Args duplicate{"vj","run","--sqlite-profile=auto","--sqlite-profile=auto","app.vj"};P p=P::RollbackFull;
    REQUIRE((!vj_cpp_parse_storage_option(duplicate.argc,duplicate.argv.data(),p,error) && error));
    Args mode{"vj","run","--sqlite-profile=auto","--workflow","main","app.vj"};
    REQUIRE((!vj_cpp_parse_storage_option(mode.argc,mode.argv.data(),p,error) && error));
    Args missing{"vj","run","--sqlite-profile=auto"};
    REQUIRE((!vj_cpp_parse_storage_option(missing.argc,missing.argv.data(),p,error) && error));
    Args missing_cached{"vj","run","--sqlite-profile=wal-full-local","--no-cache"};
    REQUIRE((!vj_cpp_parse_storage_option(missing_cached.argc,missing_cached.argv.data(),p,error) && error));
    Args application{"vj","run","app.vj","--sqlite-profile=normal"};
    REQUIRE(vj_cpp_parse_storage_option(application.argc,application.argv.data(),p,error));
    REQUIRE(application.argc==4);
    Args other{"vj","lex","--sqlite-profile=normal"};
    REQUIRE((vj_cpp_parse_storage_option(other.argc,other.argv.data(),p,error) && other.argc==3));
}
