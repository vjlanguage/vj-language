"""Inspect a WordPress export and compare it with a VJ Blog destination."""

import argparse
from collections import Counter
from datetime import datetime
import json
from pathlib import Path
import re
import sqlite3
from urllib.parse import urlsplit
import xml.etree.ElementTree as ET


class ExportTree(ET.TreeBuilder):
    def doctype(self, name, public_id, system_id):
        raise ValueError("WXR exports must not declare a document type")


CONTENT = "{http://purl.org/rss/1.0/modules/content/}encoded"
CREATOR = "{http://purl.org/dc/elements/1.1/}creator"
NAMESPACE = re.compile(r"^https?://wordpress\.org/export/(1\.[012])/$")
BLOCK = re.compile(r"<!--\s*wp:([\w/-]+)")
STATUSES = {"publish": "published", "draft": "draft", "pending": "draft", "future": "scheduled"}


def exported_excerpt(item):
    for child in item:
        if child.tag.startswith("{") and "/excerpt/" in child.tag and child.tag.endswith("}encoded"):
            return child.text or ""
    return ""


def post_slug(value):
    for before, after in ((" ", "-"), ("_", "-"), ("/", "-"), ("\\", "-"), ("?", ""), ("!", ""),
                          ("&", "and"), ("@", "at"), ("#", ""), (".", ""), (":", ""), (";", "")):
        value = value.replace(before, after)
    return value.replace("--", "-")


def preflight(filename, destination, author_map, include_source=False):
    root = ET.parse(filename, parser=ET.XMLParser(target=ExportTree())).getroot()
    channel = root.find("channel")
    if root.tag != "rss" or channel is None:
        raise ValueError("Expected a WordPress RSS channel")
    namespaces = [(node.tag[1:].split("}", 1)[0], node.text) for node in channel
                  if node.tag.startswith("{") and node.tag.endswith("}wxr_version")]
    if len(namespaces) != 1:
        raise ValueError("Expected one WXR version declaration")
    namespace, version = namespaces[0]
    version = (version or "").strip()
    match = NAMESPACE.fullmatch(namespace)
    if not match or version != match.group(1):
        raise ValueError("Unsupported WXR namespace or version")
    wp = "{" + namespace + "}"

    with sqlite3.connect((destination / "data/vjblog.db").resolve().as_uri() + "?mode=ro", uri=True) as db:
        users = dict(db.execute("SELECT username, CAST(id AS TEXT) FROM users WHERE is_active = 1"))
        existing = {kind: set(row[0] for row in db.execute(f"SELECT slug FROM {table}"))
                    for kind, table in (("post", "posts"), ("page", "pages"))}

    authors, items = {}, []
    attachments = []
    for author in channel.findall(wp + "author"):
        login = author.findtext(wp + "author_login", "").strip()
        if login:
            authors[login] = author_map.get(login, login)

    source_items = channel.findall("item")
    source_ids = Counter(item.findtext(wp + "post_id", "").strip() for item in source_items)
    source_slugs = Counter((kind, post_slug(slug.lower()) if kind == "post" else slug)
                           for item in source_items
                           for kind, slug in [(item.findtext(wp + "post_type", "").strip(),
                                               item.findtext(wp + "post_name", "").strip())])
    for item in source_items:
        source_id = item.findtext(wp + "post_id", "").strip()
        kind = item.findtext(wp + "post_type", "").strip()
        status = item.findtext(wp + "status", "").strip()
        source_slug = item.findtext(wp + "post_name", "").strip()
        slug = post_slug(source_slug.lower()) if kind == "post" else source_slug
        issues = []
        if not re.fullmatch(r"[1-9]\d*", source_id):
            issues.append("invalid_source_id")
        elif source_ids[source_id] > 1:
            issues.append("duplicate_source_id")

        if kind == "attachment":
            url = item.findtext(wp + "attachment_url", "").strip()
            try:
                parsed = urlsplit(url)
                valid_url = parsed.scheme in {"http", "https"} and parsed.hostname and not parsed.username and not parsed.password
            except ValueError:
                valid_url = False
            if not valid_url:
                issues.append("invalid_attachment_url")
            alt_text = next(
                (meta.findtext(wp + "meta_value", "").strip() for meta in item.findall(wp + "postmeta")
                 if meta.findtext(wp + "meta_key") == "_wp_attachment_image_alt"),
                "",
            )
            caption = exported_excerpt(item).strip()
            warnings = ["caption_too_long"] if len(caption) > 500 else []
            attachments.append({"source_id": source_id, "url": url, "alt_text": alt_text,
                                "caption": caption, "issues": issues, "warnings": warnings})
            continue

        author = item.findtext(CREATOR, "").strip()
        target_user = authors.setdefault(author, author_map.get(author, author)) if author else ""
        target_status = STATUSES.get(status) if kind in existing else None
        if kind not in existing:
            issues.append("unsupported_type")
        else:
            if not target_status or (kind == "page" and status == "future") or item.findtext(wp + "post_password", ""):
                issues.append("unsupported_status_or_visibility")
                target_status = None
            if not slug:
                issues.append("missing_slug")
            elif slug in existing[kind]:
                issues.append("destination_slug_conflict")
            if slug and source_slugs[kind, slug] > 1:
                issues.append("duplicate_source_slug")
            if kind == "post" and target_user not in users:
                issues.append("unmapped_author")
            if status == "future" and item.findtext(wp + "post_date_gmt", "").strip() in {"", "0000-00-00 00:00:00"}:
                issues.append("missing_schedule_time")

        blocks = sorted(set(BLOCK.findall(item.findtext(CONTENT, ""))))
        if blocks:
            issues.append("blocks_require_conversion")
        cover_ids = {
            meta.findtext(wp + "meta_value", "").strip()
            for meta in item.findall(wp + "postmeta")
            if meta.findtext(wp + "meta_key") == "_thumbnail_id"
        } - {"", "0", "-1"}
        cover_id = next(iter(cover_ids)) if len(cover_ids) == 1 else ""
        if cover_ids and not re.fullmatch(r"[1-9][0-9]*", cover_id):
            issues.append("invalid_featured_image")
        eligible_comments, skipped_comments = review_comments(item, wp) if kind == "post" else ([], [])
        items.append({"source_id": source_id, "kind": kind, "source_slug": source_slug, "slug": slug, "source_status": status,
                      "target_status": target_status, "source_author": author, "target_author_id": users.get(target_user),
                      "cover_source_id": cover_id, "accepting_comments": kind == "post" and
                      item.findtext(wp + "comment_status", "").strip() == "open",
                      "comment_count": len(item.findall(wp + "comment")),
                      "eligible_comment_count": len(eligible_comments), "skipped_comments": skipped_comments,
                      "blocks": blocks, "issues": issues})

        if include_source:
            items[-1]["source"] = item
            items[-1]["namespace"] = wp
            items[-1]["eligible_comments"] = eligible_comments
    return {"format": "vjblog-wxr-preflight", "version": 1, "wxr_version": version,
            "authors": [{"source_login": key, "target_username": target, "target_id": users.get(target)}
                        for key, target in sorted(authors.items())],
            "counts": dict(Counter(item["kind"] for item in items) + Counter({"attachment": len(attachments)})),
            "items": items, "attachments": attachments}


def legacy_path(element):
    try:
        link = urlsplit(element.findtext("link", "").strip())
        if link.scheme not in {"http", "https"} or not link.hostname or link.query:
            return ""
        path = link.path
    except ValueError:
        return ""
    if not re.fullmatch(r"/[A-Za-z0-9%._~/-]+", path) or path.startswith("//"):
        return ""
    first_segment = path.strip("/").split("/", 1)[0]
    if first_segment in {"api", "admin", "media", "assets", "posts", "pages", "archive", "search", "categories", "tags"}:
        return ""
    if any(segment in {".", ".."} for segment in path.split("/")) or re.search(r"%(?:2e|2f|5c)", path, re.I):
        return ""
    return path.rstrip("/")


def review_comments(element, namespace):
    comments = element.findall(namespace + "comment")
    ids = Counter(node.findtext(namespace + "comment_id", "").strip() for node in comments)
    supported = []
    skipped = []
    source_post_id = element.findtext(namespace + "post_id", "").strip()

    def skip(source_id, reason):
        skipped.append({"post_source_id": source_post_id, "comment_source_id": source_id, "reason": reason})

    for node in comments:
        def field(name):
            return node.findtext(namespace + "comment_" + name, "").strip()

        source_id = field("id")
        kind = field("type")
        state = {"0": "pending", "1": "approved"}.get(field("approved"))
        author, body, stamp = field("author"), field("content"), field("date_gmt")
        try:
            parsed_stamp = datetime.strptime(stamp, "%Y-%m-%d %H:%M:%S").isoformat(sep=" ")
        except ValueError:
            parsed_stamp = ""
        if not re.fullmatch(r"[1-9][0-9]*", source_id) or ids[source_id] != 1:
            skip(source_id, "invalid_or_duplicate_id")
        elif kind not in {"", "comment"} or not state:
            skip(source_id, "unsupported_type_or_status")
        elif parsed_stamp != stamp or not stamp:
            skip(source_id, "invalid_utc_timestamp")
        elif not 1 <= len(author) <= 80 or not 1 <= len(body) <= 4000:
            skip(source_id, "invalid_author_or_body_length")
        elif re.search(r"<[!?/a-zA-Z][^>]*>", body):
            skip(source_id, "markup_requires_review")
        else:
            supported.append((source_id, field("parent") or "0", author, body, state, stamp))

    root_ids = {source_id for source_id, parent, *_ in supported if parent == "0"}
    eligible = []
    for comment in supported:
        source_id, parent, *_ = comment
        if parent == "0" or parent in root_ids:
            eligible.append(comment)
        else:
            skip(source_id, "parent_unavailable_or_nested")
    eligible.sort(key=lambda item: (item[1] != "0", item[-1], len(item[0]), item[0]))
    return eligible, skipped


def import_comments(db, post_id, comments):
    roots = {}
    for source_id, parent, author, body, state, stamp in comments:
        comment_id = db.execute(
            "INSERT INTO comments(post_id,parent_comment_id,author_name,author_email,body,status,created_at) "
            "VALUES(?,?,?,'',?,?,?)",
            (post_id, roots.get(parent, 0), author, body, state, stamp),
        ).lastrowid
        if parent == "0":
            roots[source_id] = comment_id


def import_drafts(report, destination, source, markdown_dir, include_comments=False):
    database = destination / "data/vjblog.db"
    outcomes = Counter()
    pending_covers = []
    skipped_comments = []
    with sqlite3.connect(database.resolve().as_uri() + "?mode=rw", uri=True) as db:
        db.execute("BEGIN IMMEDIATE")
        if db.execute("SELECT 1 FROM site_settings WHERE key = 'wordpress_importer_enabled' AND value = '0'").fetchone():
            raise ValueError("Enable the WordPress importer before staging content.")
        for item in report["items"]:
            kind = item["kind"]
            source_id = item["source_id"]
            if kind not in {"post", "page"}:
                outcomes["unsupported"] += 1
                continue
            if db.execute("SELECT 1 FROM wxr_imports WHERE source = ? AND source_id = ?", (source, source_id)).fetchone():
                outcomes["already_imported"] += 1
                continue
            if set(item["issues"]) - {"blocks_require_conversion"}:
                outcomes["needs_review"] += 1
                continue
            element, namespace = item["source"], item["namespace"]
            content = element.findtext(CONTENT, "")
            converted = markdown_dir / f"{source_id}.md" if markdown_dir else None
            if converted and converted.is_file():
                content = converted.read_text(encoding="utf-8")
            elif item["blocks"] or re.search(r"<[!?/a-zA-Z][^>]*>", content):
                outcomes["needs_markdown"] += 1
                continue
            cover_media_id = None
            cover_source_id = item["cover_source_id"]
            if cover_source_id:
                prefix = f"wxr-{source}-{cover_source_id}."
                matches = db.execute(
                    "SELECT id, mime_type FROM media WHERE substr(original_name, 1, ?) = ? LIMIT 2",
                    (len(prefix), prefix),
                ).fetchall()
                if len(matches) != 1 or matches[0][1] not in {"image/png", "image/jpeg", "image/webp", "image/gif"}:
                    pending_covers.append({"source_id": source_id, "cover_source_id": cover_source_id})
                    continue
                cover_media_id = matches[0][0]
            title = element.findtext("title", "").strip() or item["slug"]
            excerpt = exported_excerpt(element)
            table = {"post": "posts", "page": "pages"}[kind]
            if db.execute(f"SELECT 1 FROM {table} WHERE slug = ?", (item["slug"],)).fetchone():
                outcomes["needs_review"] += 1
                continue
            if kind == "post":
                author_id = item["target_author_id"]
                if not db.execute("SELECT 1 FROM users WHERE id = ? AND is_active = 1", (author_id,)).fetchone():
                    outcomes["needs_review"] += 1
                    continue
                destination_id = db.execute(
                    "INSERT INTO posts(title,slug,excerpt,body_source,status,author_id,cover_media_id) VALUES(?,?,?,?,'draft',?,?)",
                    (title, item["slug"], excerpt, content, author_id, cover_media_id),
                ).lastrowid
                if item["accepting_comments"]:
                    db.execute("INSERT INTO post_discussion(post_id) VALUES (?)", (destination_id,))
                if include_comments:
                    import_comments(db, destination_id, item["eligible_comments"])
                    outcomes["comments_imported"] += item["eligible_comment_count"]
                    skipped_comments.extend(item["skipped_comments"])
                for term in element.findall("category"):
                    domain, slug = term.get("domain"), term.get("nicename", "")
                    if domain not in {"category", "post_tag"} or not slug:
                        continue
                    term_table, link_table, column = ("categories", "post_categories", "category_id") if domain == "category" else ("tags", "post_tags", "tag_id")
                    db.execute(f"INSERT INTO {term_table}(name,slug) VALUES(?,?) ON CONFLICT(slug) DO NOTHING", (term.text or slug, slug))
                    term_id = db.execute(f"SELECT id FROM {term_table} WHERE slug = ?", (slug,)).fetchone()[0]
                    db.execute(f"INSERT INTO {link_table}(post_id,{column}) VALUES(?,?) ON CONFLICT DO NOTHING", (destination_id, term_id))
            else:
                destination_id = db.execute(
                    "INSERT INTO pages(title,slug,excerpt,body_source,status,cover_media_id) VALUES(?,?,?,?,'draft',?)",
                    (title, item["slug"], excerpt, content, cover_media_id or 0),
                ).lastrowid
            db.execute("INSERT INTO wxr_imports(source,source_id,kind,content_id,source_status,source_published_at) VALUES(?,?,?,?,?,?)",
                       (source, source_id, kind, destination_id, item["source_status"], element.findtext(namespace + "post_date_gmt", "")))
            path = legacy_path(element)
            if path:
                recorded = db.execute("INSERT INTO wxr_redirects(path,kind,content_id) VALUES(?,?,?) ON CONFLICT(path) DO NOTHING",
                                      (path, kind, destination_id))
                outcomes["redirects_created" if recorded.rowcount else "redirect_collisions"] += 1
            elif element.findtext("link", "").strip():
                outcomes["redirects_unsupported"] += 1
            outcomes["imported"] += 1
    result = {key: outcomes[key] for key in ("imported", "already_imported", "needs_review", "needs_markdown", "unsupported", "redirects_created", "redirect_collisions", "redirects_unsupported")}
    return {**result, "pending_covers": pending_covers,
            "comments_imported": outcomes["comments_imported"], "comments_skipped": len(skipped_comments),
            "skipped_comments": skipped_comments}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wxr", type=Path)
    parser.add_argument("runtime_root", type=Path)
    parser.add_argument("--authors", type=Path, help="JSON map from WordPress login to VJ Blog username")
    parser.add_argument("--apply", action="store_true", help="Import eligible items as drafts")
    parser.add_argument("--source", help="Stable source site identifier required for --apply")
    parser.add_argument("--markdown", type=Path, help="Directory of reviewed Markdown named by source ID")
    parser.add_argument("--comments", action="store_true", help="Include eligible historical comments on newly staged posts")
    args = parser.parse_args()
    if args.apply and not (args.source or "").strip():
        parser.error("--apply requires a stable --source identifier")
    try:
        mapping = json.loads(args.authors.read_text(encoding="utf-8")) if args.authors else {}
        if not isinstance(mapping, dict) or any(not isinstance(value, str) or not value for value in mapping.values()):
            raise ValueError("Author mapping must be a JSON object of nonempty usernames")
        report = preflight(args.wxr, args.runtime_root, mapping, include_source=args.apply)
        if args.apply:
            result = import_drafts(report, args.runtime_root, args.source.strip(), args.markdown, args.comments)
            print(json.dumps(result, ensure_ascii=False, indent=2))
        else:
            print(json.dumps(report, ensure_ascii=False, indent=2))
    except (OSError, ValueError, ET.ParseError, sqlite3.Error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
