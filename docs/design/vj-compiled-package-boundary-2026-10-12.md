# Compiled package boundary proposal

This 2026 proposal describes a body-complete package as the sole ordinary runtime
owner. It is not the current architecture: `cpp_product_compile.cpp` still
handles semantic-interface owners and source construction, while
`CheckedPackageUnit` is a view over immutable checked tables in a linked
program. Checked artifacts carry producer identity, a content digest, linked
program data and complete storage-unit catalogs; their acceptance is governed
by the artifact codecs and checked-program admission.

The proposed one-package-graph compilation flow, five-tier package model and
package-wide replacement gates are not implemented or evidenced by this page.
Treat the remaining design as historical direction, not an implementation
contract or performance claim.
