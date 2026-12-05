# Package admission owner

`PackageCompilationSession::admit_module` authenticates the retained module owner, checks body completeness and package semantic context, stores that owner in `definition_owner_index_`, and publishes it into the typed product. Authenticated executable modules use the external-module publication path. `definition_owner` reads the session index only while admission is active or sealed; `seal_typed_product` admits the checked compilation graph and publishes its owners.

Owners: `include/vj/package_compilation.hpp`, `src/module/package_compilation.cpp`, `include/vj/package_compilation.hpp:PackageTypedProduct`.

This record maps current ownership. It does not establish workload or performance acceptance.
