# D14K/v1 Dataset Admission Design

Status: Fixed generator contract; product and performance admission are separate.

The dataset uses the complete schema and indexes from an explicitly identified admitted VJBlog template database. Only schema and the public seeded admin bcrypt credential are inherited; template business rows are not reused. Both runtime lanes receive identical database copies. The generator records the template, schema, database and oracle hashes and refuses to replace an existing output directory.

The fixed population is 14,500 posts (10,000 published, 2,500 draft, 1,000 due scheduled, 1,000 future scheduled), 500 users, 200 categories, 200 tags, 1,000 media records and 200 pages. Each post has one category and four distinct tags. Each published post has two approved and one pending comment, for 30,000 comments. Other mutable application tables start empty. Seeded dates use 2024 month/day buckets with ordering ties; future scheduling uses year 9999. The fixture is valid only while UTC time is after 2024-12-31 and before 9999-01-01. No wall-clock value or PRNG enters data construction.

All nonempty timestamp columns are explicit. The model describes exact body content, user/cover joins and link ownership. The response oracle constructs public ordering, pagination, visibility and projection from Python records rather than production SQL or either server's responses. Small literal checkpoints independently check visibility, tie ordering, page clamping and counts. Dataset integrity and orphan-link checks are required separately from response checks.

Media records represent metadata joins; this admission does not qualify binary upload/download content or asset delivery. Fixture credential reuse is a public benchmark convention, not an application credential policy. Full write, concurrency and lifecycle contracts remain separate gates.

Source audit found a further work-plan difference: VJ search uses window count with a fallback on an empty high page; the current Node search control always counts separately before pagination. Oracle agreement does not establish equal statement costs. Record this difference before any CPU attribution or measurement; do not describe it as engine overhead.

Placement: benchmark fixture/oracle only. Backend value: realistic larger reads and mutation starting state. Agent verification: deterministic identities and literal expected responses. Complexity: data generation and response modeling do not alter the engine or create product shortcuts.
