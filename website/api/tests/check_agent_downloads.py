#!/usr/bin/env python3
"""Verify that the website uploads and serves actual VJ Agent release archives."""

import argparse
import os
from pathlib import Path
import secrets
import tempfile

from check_http import ADMIN, ENTRY, PUBLIC, USERNAME, available_port, endpoint, password_hash, server, upload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vj", type=Path)
    parser.add_argument("artifacts", type=Path)
    args = parser.parse_args()
    version = (ENTRY.parents[2] / "VERSION").read_text().strip()
    specs = (
        ("docs-mcp", f"vjlanguage-docs-mcp-{version.removeprefix('v')}.tgz"),
        ("agent-skills", f"vj-skills-{version}.tar.gz"),
    )
    password = secrets.token_urlsafe(24)
    with tempfile.TemporaryDirectory(prefix="vj-website-agent-") as directory:
        work = Path(directory)
        with endpoint(work) as (fixture, environment):
            env = {key: value for key, value in os.environ.items() if not key.startswith("WEBSITE_")}
            env.update(environment)
            env.update(WEBSITE_API_DB=str(work / "site.sqlite3"), WEBSITE_API_ADMIN_USERNAME=USERNAME,
                       WEBSITE_API_ADMIN_PASSWORD_HASH=password_hash(password),
                       WEBSITE_API_PORT=str(available_port()), WEBSITE_API_SECURE_COOKIE="0")
            with server(str(args.vj.resolve()), ENTRY, work, env) as api:
                api.login(password, origin=f"http://127.0.0.1:{api.port}")
                files = []
                for target, filename in specs:
                    body = (args.artifacts / filename).read_bytes()
                    asset, _ = upload(api, fixture, None, body, filename, "application/gzip", "bundle")
                    files.append((target, filename, body, asset["id"]))
                channel = "candidate" if "-" in version.split("+", 1)[0] else "production"
                release = dict(product="toolchain", version=version, channel=channel,
                               slug="agent-tools", issuerEvidence="",
                               translations=[dict(locale="en", title="VJ Agent Tools", summary="", notes="Agent tools.")],
                               assets=[dict(assetId=asset_id, kind="bundle", target=target)
                                       for target, _, _, asset_id in files])
                mismatched = [dict(release["assets"][0], target="agent-skills")]
                api.request("POST", ADMIN + "/releases", 400, dict(release, assets=mismatched))
                draft, _ = api.request("POST", ADMIN + "/releases", 201, release)
                release_path = PUBLIC + "/releases/agent-tools"
                for _, _, _, asset_id in files:
                    api.request("GET", f"{release_path}/assets/{asset_id}", 404)
                api.request("POST", ADMIN + f'/releases/{draft["id"]}/publish', 200)
                downloads, _ = api.request("GET", PUBLIC + "/downloads/toolchain?locale=zh", 200)
                links = {asset["target"]: asset for asset in downloads["items"][0]["assets"]}
                for target, filename, expected, _ in files:
                    asset = links[target]
                    assert asset["filename"] == filename
                    body, headers = api.request("GET", asset["href"], 200)
                    assert body == expected
                    assert headers["content-disposition"] == f'attachment; filename="{filename}"'
                    print(f"Verified upload and public download: {filename}")


if __name__ == "__main__":
    main()
