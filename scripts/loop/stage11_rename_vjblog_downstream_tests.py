#!/usr/bin/env python3
from __future__ import annotations

import argparse
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
VJBLOG_ROOT = REPO_ROOT / "vjblog"
DOWNSTREAM_IDENTIFIER_MAPPING = {
    "blog_health_with_config": "blogHealthWithConfig",
    "config_ensure_dirs": "configEnsureDirs",
    "config_from_root": "configFromRoot",
    "content_dir": "contentDir",
    "create_post": "createPost",
    "data_dir": "dataDir",
    "db_url": "dbUrl",
    "derived_dir": "derivedDir",
    "find_by_username": "findByUsername",
    "find_post_by_id": "findPostById",
    "get_post_category_ids_csv": "getPostCategoryIdsCsv",
    "get_post_tag_ids_csv": "getPostTagIdsCsv",
    "handle_admin_dashboard": "handleAdminDashboard",
    "handle_home": "handleHome",
    "handle_login_submit": "handleLoginSubmit",
    "handle_post_show": "handlePostShow",
    "list_all": "listAll",
    "load_baseline": "loadBaseline",
    "lookup_user_id": "lookupUserId",
    "media_dir": "mediaDir",
    "register_routes": "registerRoutes",
    "root_dir": "rootDir",
    "schema_bootstrap": "schemaBootstrap",
    "schema_can_connect": "schemaCanConnect",
    "schema_health_value": "schemaHealthValue",
    "session_cookie_name": "sessionCookieName",
    "set_post_categories": "setPostCategories",
    "set_post_tags": "setPostTags",
    "should_listen_for_mode": "shouldListenForMode",
    "site_title": "siteTitle",
    "taxo_create_row": "taxoCreateRow",
    "taxo_find_by_id": "taxoFindById",
    "taxo_list_all": "taxoListAll",
    "uploads_dir": "uploadsDir",
}
DOWNSTREAM_PATH_MAPPING = {
    "vjblog/src/domain/post_states": "vjblog/src/domain/postStates",
    "vjblog/src/public/views/default_theme": "vjblog/src/public/views/defaultTheme",
    "vjblog/src/web/error_pages": "vjblog/src/web/errorPages",
    "vjblog/src/web/routes_admin": "vjblog/src/web/routesAdmin",
    "vjblog/src/web/routes_public": "vjblog/src/web/routesPublic",
}


def downstream_test_files() -> list[Path]:
    files = sorted((VJBLOG_ROOT / "tests").rglob("*.vj"))
    root_tests = sorted(VJBLOG_ROOT.glob("test_*.vj"))
    return files + root_tests


def replace_exact_paths(text: str, path_mapping: dict[str, str]) -> str:
    updated = text
    for old, new in sorted(path_mapping.items(), key=lambda item: len(item[0]), reverse=True):
        updated = updated.replace(f'"{old}"', f'"{new}"')
    return updated


def main() -> int:
    parser = argparse.ArgumentParser(description="Rename downstream vjblog test references to camelCase.")
    parser.add_argument("--write", action="store_true", help="Apply changes in place.")
    args = parser.parse_args()

    target_files = downstream_test_files()

    changed_files: list[Path] = []
    for path in target_files:
        text = path.read_text(encoding="utf-8")
        updated = text
        for old, new in sorted(DOWNSTREAM_IDENTIFIER_MAPPING.items(), key=lambda item: len(item[0]), reverse=True):
            updated = updated.replace(old, new)
        updated = replace_exact_paths(updated, DOWNSTREAM_PATH_MAPPING)
        if updated != text:
            changed_files.append(path)
            if args.write:
                path.write_text(updated, encoding="utf-8")

    print(f"identifier_rewrites={len(DOWNSTREAM_IDENTIFIER_MAPPING)}")
    print(f"path_rewrites={len(DOWNSTREAM_PATH_MAPPING)}")
    print(f"content_changed={len(changed_files)}")

    if changed_files:
        print("changed_files:")
        for path in changed_files:
            print(path.relative_to(REPO_ROOT).as_posix())

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
