# Checked method parameter scope

This 2026-10-18 proposal records a method-checking failure and a proposed shared
parameter environment. Its linked acquisition directory is absent from this
checkout. Current `CheckedCallableDeclaration` admission does preserve enclosing
structure or implementation parameter identities before a callable's own
parameters, and validates the own binder order against its checked signature.
That runtime admission contract does not establish that semantic method body
checking uses the same environment. The proposal's source-to-AOT acceptance and
performance claims are not current qualification results.
