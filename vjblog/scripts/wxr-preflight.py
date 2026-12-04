"""Inspect a WordPress export and compare it with a VJ Blog destination."""

import argparse
from collections import Counter
from datetime import datetime
import json
from pathlib import Path
import re
import sqlite3
import subprocess
from urllib.parse import quote, urlsplit
import xml.etree.ElementTree as ET


class ExportTree(ET.TreeBuilder):
    def doctype(self, name, public_id, system_id):
        raise ValueError("WXR exports must not declare a document type")


CONTENT = "{http://purl.org/rss/1.0/modules/content/}encoded"
CREATOR = "{http://purl.org/dc/elements/1.1/}creator"
NAMESPACE = re.compile(r"^https?://wordpress\.org/export/(1\.[012])/$")
BLOCK = re.compile(r"<!--\s*wp:([\w/-]+)")
HTML = re.compile(r"<[!?/a-zA-Z][^>]*>")
PAGE_BREAK = re.compile(
    r"<!--\s*wp:nextpage\s*-->\s*<!--\s*nextpage\s*-->\s*<!--\s*/wp:nextpage\s*-->"
    r"|<!--\s*wp:nextpage\s*/\s*-->|<!--\s*nextpage\s*-->"
)
STATUSES = {"publish": "published", "draft": "draft", "pending": "draft", "future": "scheduled", "private": "published"}


def convert_content_markdown(content):
    marker = "VJBLOGWORDPRESSPAGEBREAK"
    while marker in content:
        marker = f"{marker}X"
    conversion_input = PAGE_BREAK.sub(f"<p>{marker}</p>", content)
    converted = subprocess.run(
        ["pandoc", "--sandbox", "--from=html", "--to=gfm-raw_html", "--wrap=none"],
        input=conversion_input, capture_output=True, encoding="utf-8", check=True, timeout=30,
    )
    return re.sub(rf"(?m)^{marker}$", "[[page-break]]", converted.stdout)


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


def menu_record(item, wp, source_id):
    keys = ("type", "object", "object_id", "menu_item_parent", "url")
    metadata = {
        node.findtext(f"{wp}meta_key", ""): node.findtext(f"{wp}meta_value", "").strip()
        for node in item.findall(f"{wp}postmeta")
    }
    kind, target_type, target_id, parent_id, url = (
        metadata.get(f"_menu_item_{key}", "") for key in keys
    )
    candidate = "manual"
    if kind == "post_type" and target_type in {"post", "page"}:
        candidate = target_type
    elif kind == "custom":
        candidate = "custom_link"
    elif kind == "taxonomy" and target_type in {"category", "post_tag"}:
        candidate = "category" if target_type == "category" else "tag"
    return {
        "source_id": source_id,
        "menus": sorted({term.get("nicename") for term in item.findall("category")
                         if term.get("domain") == "nav_menu" and term.get("nicename")}),
        "label": item.findtext("title", "").strip(),
        "order": item.findtext(f"{wp}menu_order", "").strip(),
        "parent_menu_item_id": parent_id if parent_id != "0" else "",
        "target_kind": candidate, "target_source_id": target_id, "url": url,
    }


def preflight(filename, destination, author_map, slug_map, include_source=False):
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
    wp = f"{{{namespace}}}"

    with sqlite3.connect(f"{(destination / 'data/vjblog.db').resolve().as_uri()}?mode=ro", uri=True) as db:
        users = dict(db.execute("SELECT username, CAST(id AS TEXT) FROM users WHERE is_active = 1"))
        existing = {kind: set(row[0] for row in db.execute(f"SELECT slug FROM {table}"))
                    for kind, table in (("post", "posts"), ("page", "pages"))}

    authors, items = {}, []
    attachments, menu_items = [], []
    for author in channel.findall(f"{wp}author"):
        login = author.findtext(f"{wp}author_login", "").strip()
        if login:
            authors[login] = author_map.get(login, login)

    source_items = channel.findall("item")
    restricted_parents = {
        item.findtext(f"{wp}post_id", "").strip()
        for item in source_items
        if item.findtext(f"{wp}post_type", "").strip() in existing
        and (item.findtext(f"{wp}status", "").strip() == "private" or item.findtext(f"{wp}post_password", ""))
    }
    source_ids = Counter(item.findtext(f"{wp}post_id", "").strip() for item in source_items)
    def destination_slug(item):
        kind = item.findtext(f"{wp}post_type", "").strip()
        source_id = item.findtext(f"{wp}post_id", "").strip()
        slug = item.findtext(f"{wp}post_name", "").strip()
        if kind in existing and source_id in slug_map:
            return slug_map[source_id]
        return post_slug(slug.lower()) if kind == "post" else slug

    content_ids = {item.findtext(f"{wp}post_id", "").strip() for item in source_items
                   if item.findtext(f"{wp}post_type", "").strip() in existing}
    unknown_overrides = slug_map.keys() - content_ids
    if unknown_overrides:
        raise ValueError(f"Slug overrides reference unknown post or page IDs: {', '.join(sorted(unknown_overrides))}")
    source_slugs = Counter((item.findtext(f"{wp}post_type", "").strip(), destination_slug(item))
                           for item in source_items)
    for item in source_items:
        source_id = item.findtext(f"{wp}post_id", "").strip()
        kind = item.findtext(f"{wp}post_type", "").strip()
        status = item.findtext(f"{wp}status", "").strip()
        source_slug = item.findtext(f"{wp}post_name", "").strip()
        slug = destination_slug(item)
        issues = []
        if not re.fullmatch(r"[1-9]\d*", source_id):
            issues.append("invalid_source_id")
        elif source_ids[source_id] > 1:
            issues.append("duplicate_source_id")

        if kind == "attachment":
            if item.findtext(f"{wp}post_parent", "").strip() in restricted_parents:
                issues.append("restricted_attachment_parent")
            url = item.findtext(f"{wp}attachment_url", "").strip()
            try:
                parsed = urlsplit(url)
                valid_url = parsed.scheme in {"http", "https"} and parsed.hostname and not parsed.username and not parsed.password
            except ValueError:
                valid_url = False
            if not valid_url:
                issues.append("invalid_attachment_url")
            alt_text = next(
                (meta.findtext(f"{wp}meta_value", "").strip() for meta in item.findall(f"{wp}postmeta")
                 if meta.findtext(f"{wp}meta_key") == "_wp_attachment_image_alt"),
                "",
            )
            caption = exported_excerpt(item).strip()
            warnings = ["caption_too_long"] if len(caption) > 500 else []
            attachments.append({"source_id": source_id, "url": url, "alt_text": alt_text,
                                "caption": caption, "issues": issues, "warnings": warnings})
            continue

        if kind == "nav_menu_item":
            menu_items.append(menu_record(item, wp, source_id))

        author = item.findtext(CREATOR, "").strip()
        target_user = authors.setdefault(author, author_map.get(author, author)) if author else ""
        target_status = STATUSES.get(status) if kind in existing else None
        if kind not in existing:
            issues.append("unsupported_type")
        else:
            if item.findtext(f"{wp}post_password", ""):
                issues.append("password_protected")
                target_status = None
            if status not in STATUSES or (kind == "page" and status == "future"):
                issues.append("unsupported_status")
                target_status = None
            if not slug:
                issues.append("missing_slug")
            elif slug in existing[kind]:
                issues.append("destination_slug_conflict")
            if slug and source_slugs[kind, slug] > 1:
                issues.append("duplicate_source_slug")
            if kind == "post" and target_user not in users:
                issues.append("unmapped_author")
            if status == "future" and item.findtext(f"{wp}post_date_gmt", "").strip() in {"", "0000-00-00 00:00:00"}:
                issues.append("missing_schedule_time")

        content = item.findtext(CONTENT, "")
        blocks = sorted(set(BLOCK.findall(content)))
        requires_markdown = kind in existing and bool(blocks or HTML.search(content))
        if blocks:
            issues.append("blocks_require_conversion")
        cover_ids = {
            meta.findtext(f"{wp}meta_value", "").strip()
            for meta in item.findall(f"{wp}postmeta")
            if meta.findtext(f"{wp}meta_key") == "_thumbnail_id"
        } - {"", "0", "-1"}
        cover_id = next(iter(cover_ids)) if len(cover_ids) == 1 else ""
        if cover_ids and not re.fullmatch(r"[1-9][0-9]*", cover_id):
            issues.append("invalid_featured_image")
        eligible_comments, skipped_comments = review_comments(item, wp) if kind == "post" else ([], [])
        parent_source_id = item.findtext(f"{wp}post_parent", "").strip() if kind == "page" else ""
        if parent_source_id == "0":
            parent_source_id = ""

        items.append({"source_id": source_id, "kind": kind, "source_slug": source_slug, "slug": slug, "source_status": status,
                      "target_status": target_status, "target_visibility": ("private" if status == "private" else "public") if target_status else None,
                      "source_author": author, "target_author_id": users.get(target_user),
                      "parent_source_id": parent_source_id,
                      "cover_source_id": cover_id, "accepting_comments": kind == "post" and
                      item.findtext(f"{wp}comment_status", "").strip() == "open",
                      "comment_count": len(item.findall(f"{wp}comment")),
                      "eligible_comment_count": len(eligible_comments), "skipped_comments": skipped_comments,
                      "blocks": blocks, "requires_markdown": requires_markdown, "issues": issues})

        if include_source:
            items[-1]["source"] = item
            items[-1]["namespace"] = wp
            items[-1]["eligible_comments"] = eligible_comments
    pages_by_source = {
        item["source_id"]: item for item in items if item["kind"] == "page" and
        not {"invalid_source_id", "duplicate_source_id"}.intersection(item["issues"])
    }
    posts_by_source = {
        item["source_id"]: item for item in items if item["kind"] == "post" and
        not {"invalid_source_id", "duplicate_source_id"}.intersection(item["issues"])
    }
    taxonomy_targets = {
        "category": ("categories", {term.findtext(f"{wp}term_id", "").strip(): term.findtext(f"{wp}category_nicename", "").strip()
                                    for term in channel.findall(f"{wp}category")}),
        "tag": ("tags", {term.findtext(f"{wp}term_id", "").strip(): term.findtext(f"{wp}tag_slug", "").strip()
                         for term in channel.findall(f"{wp}tag")}),
    }
    for entry in menu_items:
        if entry["target_kind"] == "custom_link":
            href = entry["url"]
            if href in {"", "#"}:
                entry["target_state"] = "group_placeholder"
            elif len(href) <= 512 and re.fullmatch(
                r"https://[A-Za-z0-9.-]+(?:[/?#][A-Za-z0-9:/._~%?\#\[\]!$&'()*+,;=\-]*)?", href,
            ):
                entry["target_state"] = "external_link"
                entry["target_href"] = href
            else:
                entry["target_state"] = "requires_review"
        if entry["target_kind"] in taxonomy_targets:
            route, terms = taxonomy_targets[entry["target_kind"]]
            slug = terms.get(entry["target_source_id"], "")
            entry["target_slug"] = slug
            if re.fullmatch(r"(?:[a-zA-Z0-9_-]|[^\x00-\x7f])+", slug):
                entry["target_href"] = f"/{route}/{quote(slug, safe='')}"
        if entry["target_kind"] in {"page", "post"}:
            targets = pages_by_source if entry["target_kind"] == "page" else posts_by_source
            target = targets.get(entry["target_source_id"])
            entry["target_slug"] = target["slug"] if target else ""
    for item in items:
        parent_source_id = item["parent_source_id"]
        if not parent_source_id:
            continue
        parent = pages_by_source.get(parent_source_id)
        if parent and parent_source_id != item["source_id"]:
            item["parent_slug"] = parent["slug"]
            item["navigation_review"] = "source_parent_requires_review"
        else:
            item["navigation_review"] = "source_parent_unresolved"
    return {"format": "vjblog-wxr-preflight", "version": 1, "wxr_version": version,
            "authors": [{"source_login": key, "target_username": target, "target_id": users.get(target)}
                        for key, target in sorted(authors.items())],
            "counts": dict(Counter(item["kind"] for item in items) + Counter({"attachment": len(attachments)})),
            "items": items, "attachments": attachments, "menu_review": menu_items}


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
    comments = element.findall(f"{namespace}comment")
    ids = Counter(node.findtext(f"{namespace}comment_id", "").strip() for node in comments)
    supported = []
    skipped = []
    source_post_id = element.findtext(f"{namespace}post_id", "").strip()

    def skip(source_id, reason):
        skipped.append({"post_source_id": source_post_id, "comment_source_id": source_id, "reason": reason})

    for node in comments:
        def field(name):
            return node.findtext(f"{namespace}comment_{name}", "").strip()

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
    items = []
    restricted_attachments = {
        item["source_id"] for item in report["attachments"] if "restricted_attachment_parent" in item["issues"]
    }

    def record(item, status, **details):
        items.append({"source_id": item["source_id"], "kind": item["kind"],
                      "slug": item["slug"], "status": status, **details})
        outcomes[status] += 1

    with sqlite3.connect(f"{database.resolve().as_uri()}?mode=rw", uri=True) as db:
        db.execute("BEGIN IMMEDIATE")
        if db.execute("SELECT 1 FROM site_settings WHERE key = 'wordpress_importer_enabled' AND value = '0'").fetchone():
            raise ValueError("Enable the WordPress importer before staging content.")
        for item in report["items"]:
            kind = item["kind"]
            source_id = item["source_id"]
            if kind not in {"post", "page"}:
                record(item, "unsupported", issues=item["issues"])
                continue
            prior = db.execute("SELECT content_id FROM wxr_imports WHERE source = ? AND source_id = ?",
                               (source, source_id)).fetchone()
            if prior:
                record(item, "already_imported", content_id=prior[0])
                continue
            issues = [issue for issue in item["issues"] if issue != "blocks_require_conversion"]
            if issues:
                record(item, "needs_review", issues=issues)
                continue
            element, namespace = item["source"], item["namespace"]
            content = element.findtext(CONTENT, "")
            converted = markdown_dir / f"{source_id}.md" if markdown_dir else None
            if converted and converted.is_file():
                content = converted.read_text(encoding="utf-8")
            elif item["requires_markdown"]:
                record(item, "needs_markdown", blocks=item["blocks"])
                continue
            cover_media_id = None
            cover_source_id = item["cover_source_id"]
            restricted_cover = cover_source_id in restricted_attachments
            if restricted_cover:
                pending_covers.append({"source_id": source_id, "cover_source_id": cover_source_id,
                                       "reason": "restricted_attachment_parent"})
            elif cover_source_id:
                prefix = f"wxr-{source}-{cover_source_id}."
                matches = db.execute(
                    "SELECT id, mime_type FROM media WHERE substr(original_name, 1, ?) = ? LIMIT 2",
                    (len(prefix), prefix),
                ).fetchall()
                if len(matches) != 1 or matches[0][1] not in {"image/png", "image/jpeg", "image/webp", "image/gif"}:
                    pending_covers.append({"source_id": source_id, "cover_source_id": cover_source_id})
                    record(item, "pending_cover", cover_source_id=cover_source_id)
                    continue
                cover_media_id = matches[0][0]
            title = element.findtext("title", "").strip() or item["slug"]
            excerpt = exported_excerpt(element)
            is_private = int(item["target_visibility"] == "private")
            table = {"post": "posts", "page": "pages"}[kind]
            if db.execute(f"SELECT 1 FROM {table} WHERE slug = ?", (item["slug"],)).fetchone():
                record(item, "needs_review", issues=["destination_slug_conflict"])
                continue
            if kind == "post":
                author_id = item["target_author_id"]
                if not db.execute("SELECT 1 FROM users WHERE id = ? AND is_active = 1", (author_id,)).fetchone():
                    record(item, "needs_review", issues=["unmapped_author"])
                    continue
                destination_id = db.execute(
                    "INSERT INTO posts(title,slug,excerpt,body_source,status,author_id,cover_media_id,is_private) VALUES(?,?,?,?,'draft',?,?,?)",
                    (title, item["slug"], excerpt, content, author_id, cover_media_id, is_private),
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
                    existing_term = db.execute(f"SELECT id FROM {term_table} WHERE slug = ?", (slug,)).fetchone()
                    if existing_term:
                        term_id = existing_term[0]
                    else:
                        name = term.text or slug
                        candidate = name
                        suffix = 1
                        while db.execute(f"SELECT 1 FROM {term_table} WHERE name = ?", (candidate,)).fetchone():
                            candidate = f"{name} ({slug})" if suffix == 1 else f"{name} ({slug} {suffix})"
                            suffix += 1
                        term_id = db.execute(f"INSERT INTO {term_table}(name,slug) VALUES(?,?)",
                                             (candidate, slug)).lastrowid
                    db.execute(f"INSERT INTO {link_table}(post_id,{column}) VALUES(?,?) ON CONFLICT DO NOTHING", (destination_id, term_id))
            else:
                destination_id = db.execute(
                    "INSERT INTO pages(title,slug,excerpt,body_source,status,cover_media_id,is_private) VALUES(?,?,?,?,'draft',?,?)",
                    (title, item["slug"], excerpt, content, cover_media_id or 0, is_private),
                ).lastrowid
            db.execute("INSERT INTO wxr_imports(source,source_id,kind,content_id,source_status,source_published_at) VALUES(?,?,?,?,?,?)",
                       (source, source_id, kind, destination_id, item["source_status"], element.findtext(f"{namespace}post_date_gmt", "")))
            path = legacy_path(element)
            if path:
                recorded = db.execute("INSERT INTO wxr_redirects(path,kind,content_id) VALUES(?,?,?) ON CONFLICT(path) DO NOTHING",
                                      (path, kind, destination_id))
                outcomes["redirects_created" if recorded.rowcount else "redirect_collisions"] += 1
            elif element.findtext("link", "").strip():
                outcomes["redirects_unsupported"] += 1
            record(item, "imported", content_id=destination_id)
        imported_page_targets = {
            source_id: (content_id, slug, state) for source_id, content_id, slug, state in db.execute(
                "SELECT i.source_id, i.content_id, p.slug, CASE WHEN t.page_id IS NOT NULL THEN 'trash' "
                "WHEN p.is_private = 1 THEN 'private' ELSE p.status END "
                "FROM wxr_imports i JOIN pages p ON p.id = i.content_id "
                "LEFT JOIN page_trash t ON t.page_id = p.id WHERE i.source = ? AND i.kind = 'page'", (source,),
            )
        }
        imported_pages = {source_id: target[0] for source_id, target in imported_page_targets.items()}
        imported_post_targets = {
            source_id: (content_id, slug, state) for source_id, content_id, slug, state in db.execute(
                "SELECT i.source_id, i.content_id, p.slug, CASE WHEN t.post_id IS NOT NULL THEN 'trash' "
                "WHEN p.is_private = 1 THEN 'private' ELSE p.status END "
                "FROM wxr_imports i JOIN posts p ON p.id = i.content_id "
                "LEFT JOIN post_trash t ON t.post_id = p.id WHERE i.source = ? AND i.kind = 'post'", (source,),
            )
        }
        navigation_review = []
        for item in report["items"]:
            if "navigation_review" not in item:
                continue
            entry = {key: item[key] for key in
                     ("source_id", "slug", "parent_source_id", "parent_slug", "navigation_review") if key in item}
            entry["content_id"] = imported_pages.get(item["source_id"])
            entry["parent_content_id"] = imported_pages.get(item["parent_source_id"]) if "parent_slug" in item else None
            navigation_review.append(entry)

        menu_review = []
        tables = {"category": "categories", "tag": "tags"}
        for entry in report["menu_review"]:
            kind = entry["target_kind"]
            reviewed = {**entry, "target_content_id": None}
            if kind in {"page", "post"}:
                targets = imported_page_targets if kind == "page" else imported_post_targets
                target = targets.get(entry["target_source_id"])
                reviewed["target_state"] = target[2] if target else "not_imported"
                if target:
                    reviewed["target_content_id"] = target[0]
                    reviewed["target_href"] = f"/{kind}s/{quote(target[1], safe='')}"
            if kind in tables:
                term = db.execute(f"SELECT id FROM {tables[kind]} WHERE slug = ?", (entry["target_slug"],)).fetchone()
                reviewed["target_term_id"] = term[0] if term else None
            menu_review.append(reviewed)

    result = {key: outcomes[key] for key in ("imported", "already_imported", "needs_review", "needs_markdown", "unsupported", "redirects_created", "redirect_collisions", "redirects_unsupported")}
    return {**result, "items": items, "pending_covers": pending_covers,
            "navigation_review": navigation_review, "menu_review": menu_review,
            "comments_imported": outcomes["comments_imported"], "comments_skipped": len(skipped_comments),
            "skipped_comments": skipped_comments}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wxr", type=Path)
    parser.add_argument("runtime_root", type=Path)
    parser.add_argument("--authors", type=Path, help="JSON map from WordPress login to VJ Blog username")
    parser.add_argument("--slugs", type=Path, help="JSON map from WordPress post or page ID to reviewed destination slug")
    parser.add_argument("--apply", action="store_true", help="Import eligible items as drafts")
    parser.add_argument("--source", help="Stable source site identifier required for --apply")
    parser.add_argument("--markdown", type=Path, help="Directory of reviewed Markdown named by source ID")
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--extract-html", type=Path, help="Export bodies needing conversion into a new directory")
    output.add_argument("--convert-markdown", type=Path, help="Generate Markdown candidates with Pandoc in a new directory")
    parser.add_argument("--comments", action="store_true", help="Include eligible historical comments on newly staged posts")
    args = parser.parse_args()
    if args.apply and not (args.source or "").strip():
        parser.error("--apply requires a stable --source identifier")
    conversion_dir = args.convert_markdown or args.extract_html
    if args.apply and conversion_dir:
        parser.error("Conversion output is available in preflight mode")
    try:
        mapping = json.loads(args.authors.read_text(encoding="utf-8")) if args.authors else {}
        if not isinstance(mapping, dict) or any(not isinstance(value, str) or not value for value in mapping.values()):
            raise ValueError("Author mapping must be a JSON object of nonempty usernames")
        slugs = json.loads(args.slugs.read_text(encoding="utf-8")) if args.slugs else {}
        if not isinstance(slugs, dict) or any(
            not re.fullmatch(r"[1-9][0-9]*", key) or not isinstance(value, str) or len(value) > 200
            or not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", value) for key, value in slugs.items()
        ):
            raise ValueError("Slug overrides must map positive source IDs to lowercase slugs of at most 200 characters")
        report = preflight(args.wxr, args.runtime_root, mapping, slugs, include_source=bool(args.apply or conversion_dir))
        if args.apply:
            result = import_drafts(report, args.runtime_root, args.source.strip(), args.markdown, args.comments)
            print(json.dumps(result, ensure_ascii=False, indent=2))
        else:
            if conversion_dir:
                if args.convert_markdown:
                    subprocess.run(["pandoc", "--version"], stdout=subprocess.DEVNULL, check=True, timeout=10)
                conversion_dir.mkdir()
                for item in report["items"]:
                    element = item.pop("source")
                    del item["namespace"], item["eligible_comments"]
                    if not item["requires_markdown"] or {"invalid_source_id", "duplicate_source_id"}.intersection(item["issues"]):
                        continue
                    content = element.findtext(CONTENT, "")
                    if args.convert_markdown:
                        filename = f'{item["source_id"]}.md'
                        try:
                            converted = convert_content_markdown(content)
                        except subprocess.SubprocessError:
                            item["issues"].append("markdown_conversion_failed")
                            continue
                        if not converted.strip():
                            item["issues"].append("markdown_conversion_empty")
                            continue
                        (conversion_dir / filename).write_text(converted, encoding="utf-8")
                        item["markdown_candidate"] = filename
                    else:
                        filename = f'{item["source_id"]}.html'
                        (conversion_dir / filename).write_text(content, encoding="utf-8")
                        item["html_file"] = filename
            print(json.dumps(report, ensure_ascii=False, indent=2))
    except (OSError, ValueError, ET.ParseError, sqlite3.Error, subprocess.SubprocessError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
