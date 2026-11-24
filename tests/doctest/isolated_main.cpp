#include "isolated_doctest.hpp"

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "doctest");
}
