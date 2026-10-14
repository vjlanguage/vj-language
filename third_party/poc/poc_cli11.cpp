// Phase 2 PoC: CLI11 2.4.x integration test (single header)
// Compile with: -std=c++20 -I../vendor/CLI11/include
#include "CLI/CLI.hpp"
#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    CLI::App app{"VJ Language CLI PoC"};

    std::string input_file;
    std::string output;
    bool verbose = false;
    int opt_level = 2;

    app.add_option("-f,--file", input_file, "Input .vj file");
    app.add_option("-o,--output", output, "Output path");
    app.add_flag("-v,--verbose", verbose, "Enable verbose output");
    app.add_option("--opt", opt_level, "Optimisation level (0-3)")->check(CLI::Range(0, 3));

    CLI11_PARSE(app, argc, argv);

    std::cout << "CLI11 PoC: parsed successfully\n";
    std::cout << "  file    = " << (input_file.empty() ? "(none)" : input_file) << "\n";
    std::cout << "  output  = " << (output.empty() ? "(none)" : output) << "\n";
    std::cout << "  verbose = " << (verbose ? "true" : "false") << "\n";
    std::cout << "  opt     = " << opt_level << "\n";
    std::cout << "CLI11 PoC PASSED\n";
    return EXIT_SUCCESS;
}
