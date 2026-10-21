# Package Admission Owner

Package admission publishes the `VJModule*` returned by the current package
session's authenticated admission directly into `definition_owner_index_` and
the typed product. It does not consult `module_loader_get_definition_owner`
after admission.

The admitted module has already passed the body-complete check, package-session
identity check, type-context check, and checked-program identity checks. A
second lookup through the loader's source-hydration definition map could return
a retained interface view or another loader-generation owner, so it was a
legacy authority and is removed from the ordinary checked package path.

The owner invariant is now: successful `PackageCompilationSession::admit_module`
returns the same canonical owner that is indexed and published. Definition-map
lookups remain available only to pre-package loader clients that have not yet
entered package admission; they cannot override a package publication.

Acceptance: the ReleaseSafe component-product suite passes after the change,
and package admission/owner, source-free execution, generation, and collision
tests remain assertion-active.
