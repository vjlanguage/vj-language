# Package Type Context Ownership

`PackageCompilationSession::semantic_type_context()` supplies the semantic type
context to package-owned source analyzers. Admission checks that a module's
analyzer belongs to the active session and uses that context. A loader without a
package session creates a private module-local context during source hydration.

The public loader attachment carries the package session; the session owns the
package semantic owner and its type context. Implementation: [`PackageCompilationSession`](../../include/vj/package_compilation.hpp), [`module_loader_attach_package_session`](../../src/module/module.cpp), and [package admission checks](../../src/module/package_compilation.cpp).
