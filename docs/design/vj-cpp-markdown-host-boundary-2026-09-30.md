# C++ Markdown host boundary

Markdown conversion is implemented by `engine/cpp/src/markdown_host.cpp` and
the bundled cmark dependency. Build ownership is defined by the maintained
dependency and product build files.

`tests/doctest/engine/markdown_host_test.cpp` covers the component interface.
The original ordinary-source and full-application results belong to the
September 2026 product generation; they do not establish current application
qualification.
