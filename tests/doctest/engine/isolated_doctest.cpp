#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest/doctest.h"

#include "isolated_doctest.hpp"
#include "support/isolated_module_runner.hpp"

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

constexpr std::string_view port_prefix = "port=";

class ModuleListReporter final : public doctest::IReporter {
public:
    explicit ModuleListReporter(const doctest::ContextOptions& options) : output_(*options.cout) {}

    void report_query(const doctest::QueryData& query) override {
        for (unsigned i = 0; i < query.num_data; ++i) {
            const auto& test = *query.data[i];
            output_ << test.m_name;
            const std::string_view description = test.m_description ? test.m_description : "";
            if (description.starts_with(port_prefix))
                output_ << '\t' << description.substr(port_prefix.size());
            output_ << '\n';
        }
    }

    void test_run_start() override {}
    void test_run_end(const doctest::TestRunStats&) override {}
    void test_case_start(const doctest::TestCaseData&) override {}
    void test_case_reenter(const doctest::TestCaseData&) override {}
    void test_case_end(const doctest::CurrentTestCaseStats&) override {}
    void test_case_exception(const doctest::TestCaseException&) override {}
    void subcase_start(const doctest::SubcaseSignature&) override {}
    void subcase_end() override {}
    void log_assert(const doctest::AssertData&) override {}
    void log_message(const doctest::MessageData&) override {}
    void test_case_skipped(const doctest::TestCaseData&) override {}

private:
    std::ostream& output_;
};

DOCTEST_REGISTER_REPORTER("vj-module-list", 0, ModuleListReporter);

} // namespace

namespace vj::test {

int run_doctest_modules(int argc, char** argv, const char* suite) {
    IsolatedModuleRunner modules;
    char list_switch[] = "--list-modules";
    char module_switch[] = "--module";
    constexpr std::string_view case_prefix = "--test-case=";
    char* args[] = {argv[0], nullptr, nullptr};
    if (argc == 2 && std::string_view(argv[1]) == "--list-test-cases") {
        args[1] = list_switch;
        argv = args;
    } else if (argc == 2 && std::string_view(argv[1]).starts_with(case_prefix)) {
        args[1] = module_switch;
        args[2] = argv[1] + case_prefix.size();
        argv = args;
        argc = 3;
    }
    const int configured = modules.configure(argc, argv, suite);
    if (configured != 0) return configured;

    // Discover cases in the parent. Each child owns its doctest run and evidence.
    std::stringstream names;
    const char* selected = std::getenv("VJ_GA_TEST_MODULE");
    const bool include_skipped = argc > 1 || (selected && selected[0]);
    const char* query_args[] = {
        "", "--reporters=vj-module-list", "--order-by=file", "--list-test-cases", "--no-skip",
    };
    doctest::Context query(include_skipped ? 5 : 4, query_args);
    query.setCout(&names);
    const int listed = query.run();
    if (listed != 0) return listed;
    if (names.peek() == std::char_traits<char>::eof()) {
        std::fprintf(stderr, "No doctest cases registered for %s\n", suite);
        return 2;
    }

    for (std::string name; std::getline(names, name);) {
        unsigned fixed_port = 0;
        if (const auto delimiter = name.find('\t'); delimiter != std::string::npos) {
            const char* end = name.data() + name.size();
            const auto [parsed, error] = std::from_chars(name.data() + delimiter + 1, end, fixed_port);
            if (error != std::errc{} || parsed != end || fixed_port == 0 || fixed_port > 65535) {
                std::fprintf(stderr, "Invalid test port lease: %s\n", name.c_str());
                return 2;
            }
            name.resize(delimiter);
        }
        modules.run(name, [&] {
            doctest::Context test;
            test.setOption("case-sensitive", true);
            test.setOption("no-skip", true);
            std::string filter;
            filter.reserve(name.size());
            for (const char character : name) {
                if (character == ',' || character == '\\') filter.push_back('\\');
                filter.push_back(character);
            }
            test.addFilter("test-case", filter.c_str());
            const int result = test.run();
            std::cout.flush();
            if (result != 0) {
                std::fflush(nullptr);
                std::_Exit(result);
            }
        }, fixed_port);
    }
    return modules.finish();
}

} // namespace vj::test
