"""Raw worker output and database effect contracts."""
from __future__ import annotations

import copy
import datetime as dt
import json
from pathlib import Path

from check_vj_service_correctness import Process, json_equal, require, strict_json

MISSING = "VJBlog schema is not ready; run vjblog/migrate.vj before starting the publish worker"


def canonical_state(before: dict, after: dict, published: set[int], started: float, stopped: float,
                    released: bool = False) -> dict:
    """Validate complete effects before normalizing only proven commit clocks."""
    expected = copy.deepcopy(before)
    columns = None
    for entry in before["schema"]:
        if entry[0] == "table" and entry[1] == "posts":
            columns = entry
    require(columns is not None, "missing posts schema")
    # The fixed migrated Blog schema is explicit; do not omit unknown columns.
    names = ["id", "title", "slug", "excerpt", "body_source", "body_html", "status", "cover_media_id",
             "seo_title", "seo_description", "author_id", "published_at", "created_at", "updated_at"]
    require(all(len(row) == len(names) for row in before["rows"]["posts"]), "post layout differs from fixed dataset")
    require({row[0] for row in before["rows"]["posts"]} == set(range(1, 8)), "post population differs")
    require(before["schema"] == after["schema"], "publication changed schema")
    actual = copy.deepcopy(after)
    old_rows = {row[0]: list(row) for row in expected["rows"]["posts"]}
    new_rows = {row[0]: list(row) for row in actual["rows"]["posts"]}
    require(old_rows.keys() == new_rows.keys(), "publication changed post population")
    for identity, old in old_rows.items():
        new = new_rows[identity]
        if identity in published:
            stamp = dt.datetime.strptime(new[13], "%Y-%m-%d %H:%M:%S").replace(tzinfo=dt.timezone.utc).timestamp()
            require(int(started) <= stamp <= int(stopped), "unvalidated publication timestamp")
            old[6] = "published"
            old[13] = new[13] = "<validated-publication-clock>"
        if released and identity == 2:
            old[11] = "2000-01-01 00:00:00"
        require(json_equal(old, new), "unexpected post effect: " + str(identity))
    expected["rows"]["posts"] = [old_rows[key] for key in sorted(old_rows)]
    actual["rows"]["posts"] = [new_rows[key] for key in sorted(new_rows)]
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


