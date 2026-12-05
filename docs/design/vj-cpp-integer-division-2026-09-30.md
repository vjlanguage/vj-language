# C++ integer division and remainder

Checked CFG lowering admits integer divide and remainder through
`IntegerOperation` in `engine/cpp/include/vj/checked_expression_cfg.hpp`.
`ComponentHostExecutor` rejects zero divisors and handles the signed minimum
divided by negative one without invoking undefined C++ division.

The current source fixtures are `tests/misc/testSignedDivisionContract.vj`
and `tests/misc/testSignedRemainderContract.vj`. The former note's five-build
count and VJBlog F64 rejection belong to an older source generation and do not
describe current execution coverage.
