# C++ application write workload: historical probe

This 2026 benchmark plan described a VJBlog category PATCH workload and recorded
a failed native login before its measured loop. That failure was tied to the
then-retained product and is not a current product result: the current component
host owner includes `JsonIsValid`, JSON parsing, random-token, SHA-256 and bcrypt
operations.

The old `zig-out/performance` capture is not available as current qualification.
This report establishes neither a successful VJ write cohort nor equivalent
Node/VJ performance. Retain it as a dated failed probe only.
