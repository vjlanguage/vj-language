"""Raw worker output and database effect contracts."""
from __future__ import annotations

import copy
import datetime as dt
import json
from pathlib import Path

from check_vj_service_correctness import Process, json_equal, require, strict_json

MISSING = "VJBlog schema is not ready; run vjblog/migrate.vj before starting the publish worker"


def require_publication_clock(value: str, started: float, stopped: float) -> None:
    fractional = len(value) == 23 and value[19] == "." and value[20:].isascii() and value[20:].isdigit()
    require(len(value) == 19 or fractional, "invalid publication timestamp format")
    fmt = "%Y-%m-%d %H:%M:%S.%f" if fractional else "%Y-%m-%d %H:%M:%S"
    stamp = dt.datetime.strptime(value, fmt).replace(tzinfo=dt.timezone.utc).timestamp()
    scale = 1000 if fractional else 1
    require(int(started * scale) <= round(stamp * scale) <= int(stopped * scale),
            "unvalidated publication timestamp")


def validate_publication_history(expected: dict, actual: dict, posts: dict, published: set[int],
                                 batches: tuple[int, ...], started: float, stopped: float) -> None:
    require(all(count > 0 for count in batches) and sum(batches) == len(published),
            "publication batches differ from published posts")
    old_tables, new_tables = expected["rows"], actual["rows"]
    clock = "<validated-publication-clock>"

    old_revisions = old_tables["post_revisions"]
    new_revisions = new_tables["post_revisions"]
    appended_revisions = new_revisions[len(old_revisions):]
    require(len(appended_revisions) == len(published), "unexpected publication revision count")
    remaining = set(published)
    next_revision = max((row[0] for row in old_revisions), default=0) + 1
    normalized_revisions = []
    for revision_id, values in enumerate(appended_revisions, next_revision):
        row = list(values)
        require(len(row) == 19 and row[1] in remaining, "unexpected publication revision identity")
        identity = row[1]
        remaining.remove(identity)
        post = posts[identity]
        categories = ",".join(str(category) for owner, category in old_tables["post_categories"] if owner == identity)
        tags = ",".join(str(tag) for owner, tag in old_tables["post_tags"] if owner == identity)
        require_publication_clock(row[17], started, stopped)
        row[17] = clock
        wanted = [revision_id, identity, post["title"], post["slug"], post["excerpt"], post["body_source"],
                  post["body_html"], "published", post["cover_media_id"] or 0, post["seo_title"],
                  post["seo_description"], post["published_at"], categories, tags, 0, "",
                  "Scheduled publisher", clock, None]
        require(json_equal(row, wanted), "unexpected publication revision effect")
        normalized_revisions.append(wanted)
    old_tables["post_revisions"] = [*old_revisions, *normalized_revisions]
    new_tables["post_revisions"] = [*new_revisions[:len(old_revisions)], *normalized_revisions]

    old_runs = old_tables["publication_runs"]
    new_runs = new_tables["publication_runs"]
    appended_runs = new_runs[len(old_runs):]
    require(len(appended_runs) == len(batches), "unexpected publication run count")
    next_run = max((row[0] for row in old_runs), default=0) + 1
    normalized_runs = []
    for run_id, (count, values) in enumerate(zip(batches, appended_runs, strict=True), next_run):
        row = list(values)
        require(len(row) == 5, "invalid publication run layout")
        require_publication_clock(row[4], started, stopped)
        row[4] = clock
        wanted = [run_id, "ok", count, "", clock]
        require(json_equal(row, wanted), "unexpected publication run effect")
        normalized_runs.append(wanted)
    old_tables["publication_runs"] = [*old_runs, *normalized_runs]
    new_tables["publication_runs"] = [*new_runs[:len(old_runs)], *normalized_runs]


def canonical_state(before: dict, after: dict, published: set[int], started: float, stopped: float,
                    released: bool = False, *, publication_batches: tuple[int, ...] = ()) -> dict:
    """Validate complete effects before normalizing only proven commit clocks."""
    expected = copy.deepcopy(before)
    columns = before["postColumns"]
    require(before["schema"] == after["schema"] and columns == after["postColumns"],
            "publication changed schema")
    require(all(name in columns for name in ("id", "status", "published_at", "updated_at")),
            "missing publication columns")
    id_index, status_index, published_at_index, updated_at_index = (
        columns.index(name) for name in ("id", "status", "published_at", "updated_at")
    )
    require(all(len(row) == len(columns) for state in (before, after)
                for row in state["rows"]["posts"]), "post rows disagree with column metadata")
    actual = copy.deepcopy(after)
    old_rows = {row[id_index]: list(row) for row in expected["rows"]["posts"]}
    new_rows = {row[id_index]: list(row) for row in actual["rows"]["posts"]}
    require(set(old_rows) == set(range(1, 8)), "post population differs")
    require(old_rows.keys() == new_rows.keys(), "publication changed post population")
    for identity, old in old_rows.items():
        new = new_rows[identity]
        if identity in published:
            require_publication_clock(new[updated_at_index], started, stopped)
            old[status_index] = "published"
            old[updated_at_index] = new[updated_at_index] = "<validated-publication-clock>"
        if released and identity == 2:
            old[published_at_index] = "2000-01-01 00:00:00"
        require(json_equal(old, new), "unexpected post effect: " + str(identity))
    expected["rows"]["posts"] = [old_rows[key] for key in sorted(old_rows)]
    actual["rows"]["posts"] = [new_rows[key] for key in sorted(new_rows)]
    if publication_batches:
        posts = {identity: dict(zip(columns, row, strict=True)) for identity, row in old_rows.items()}
        validate_publication_history(expected, actual, posts, published, publication_batches, started, stopped)
    # sqlite tuples become arrays for the type-preserving JSON oracle.
    require(json_equal(json.loads(json.dumps(expected)), json.loads(json.dumps(actual))), "unrelated database effects")
    return actual


def read_output(process: Process, runtime: Path, *, interval: str = "", missing: bool = False,
                captured: str | None = None) -> list[dict]:
    lines = ((process.directory / "stdout").read_text() if captured is None else captured).splitlines()
    prefix = ["=== VJ Blog Publish Worker ===", "Root: " + str(runtime)]
    if interval:
        prefix.append("Starting background publish loop (interval_ms=" + interval + ")")
    if missing:
        prefix.append(MISSING)
    require(lines[:len(prefix)] == prefix, "worker header/mode/diagnostic differs")
    values = []
    for line in lines[len(prefix):]:
        raw = line if interval else line.removeprefix("[publish-worker] ")
        require(bool(interval) or line.startswith("[publish-worker] "), "unknown worker output")
        values.append(strict_json(raw.encode()))
    return values


