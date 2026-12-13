"""Refresh unchanged VJ website copy in a stopped CMS database."""
import argparse
import json
import sqlite3
from pathlib import Path


def documents(seed):
    return {(doc.get("id", "site"), doc["locale"]): doc
            for doc in seed["pages"] + seed["sites"]}


def refresh(db, previous, current):
    old = documents(previous)
    new = documents(current)
    for name, locale, content in db.execute("SELECT id, locale, content FROM cms_documents").fetchall():
        key = name, locale
        if key not in old or key not in new:
            continue
        saved = json.loads(content)
        updated = saved.copy()
        for field in old[key]:
            if old[key][field] == new[key].get(field):
                continue
            if saved.get(field) == new[key].get(field):
                continue
            if saved.get(field) != old[key][field]:
                print("Keep custom field:", name, locale, field)
                continue
            if field in new[key]:
                updated[field] = new[key][field]
            else:
                updated.pop(field)
        if updated != saved:
            db.execute("UPDATE cms_documents SET content = ? WHERE id = ? AND locale = ?",
                       (json.dumps(updated, ensure_ascii=False), name, locale))
            print("Updated:", name, locale)
    urls = {link["id"]: link["url"] for link in current["destinations"]}
    for link in previous["destinations"]:
        key = link["id"]
        if key in urls and urls[key] != link["url"]:
            count = db.execute("UPDATE cms_destinations SET url = ? WHERE id = ? AND url = ?",
                               (urls[key], key, link["url"])).rowcount
            if count:
                print("Updated URL:", key)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("database", type=Path)
    parser.add_argument("previous_bootstrap", type=Path)
    args = parser.parse_args()
    current_path = Path(__file__).resolve().parents[1] / "content/bootstrap.json"
    with sqlite3.connect(args.database.resolve().as_uri() + "?mode=rw", uri=True) as connection:
        refresh(connection, json.loads(args.previous_bootstrap.read_text(encoding="utf-8")),
                json.loads(current_path.read_text(encoding="utf-8")))
