# Historical LL(*) parser decision matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Historical proposal from February 2026. Its RD/LL(*) hybrid recommendation,
> heuristic, performance estimates, cost estimates, and production-readiness
> claims do not describe the current parser or release baseline.

The selected C++ parser path uses the LL(*) parser and grammar constructors.
See [parser ownership](../../../design/PARSER.md), the [partial grammar
reference](../../../design/grammar.md), and the [language
reference](../../../reference/language-reference.md). The grammar builder and
parser implementation are syntax authorities; the EBNF page is not an executable
grammar.

Parser performance claims use the maintained `zig build bench-parser` lane and
its bootstrap snapshot, as defined in the [release compile-latency
contract](../../../project/RELEASE.md#compile-latency-baseline-target). The old
hybrid proposal and its measured/estimated numbers are not current evidence.
