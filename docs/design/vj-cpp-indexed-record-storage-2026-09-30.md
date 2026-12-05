# C++ aggregate value storage

The current checked aggregate owner is `CheckedAggregateLayouts`; values and
copy-on-write storage are owned by `ValueStore` and the component heap. Checked
source lowering consumes aggregate shapes through `CheckedComponentProgram` and
`ComponentJobFrames`.

Source and component coverage lives in `tests/doctest/engine/aggregate_layout_publication_test.cpp`,
`tests/doctest/engine/component_product_session_test.cpp`, and the component
JSON and SQL codec tests. The old record-only binder, five-strategy build
counts, and statements that source record execution was absent belong to an
earlier implementation generation. They do not describe current aggregate
support or whole-application acceptance.
