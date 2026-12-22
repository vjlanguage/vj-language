#!/usr/bin/env python3
"""Exercise the installed artifacts through a clean Codex app-server."""

import argparse
import json
import os
from pathlib import Path
import subprocess
from threading import Timer


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", type=Path, help="Isolated CODEX_HOME with vj-docs registered")
    parser.add_argument("home", type=Path, help="Isolated user home")
    parser.add_argument("workspace", type=Path, help="External workspace with both VJ Skills installed")
    parser.add_argument("release")
    args = parser.parse_args()
    environment = {
        "PATH": os.environ["PATH"], "HOME": str(args.home.resolve()),
        "CODEX_HOME": str(args.profile.resolve()),
    }
    workspace = args.workspace.resolve()

    with subprocess.Popen(
        ["codex", "app-server", "--stdio"], cwd=workspace, env=environment,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
    ) as process:
        sequence = 0

        def send(method, params=None, notification=False):
            nonlocal sequence
            sequence += 1
            request = {"method": method}
            if params is not None:
                request["params"] = params
            if not notification:
                request["id"] = sequence
            process.stdin.write(json.dumps(request) + "\n")
            process.stdin.flush()
            if notification:
                return None
            for line in process.stdout:
                message = json.loads(line)
                if message.get("id") == sequence:
                    if "error" in message:
                        raise RuntimeError(message["error"])
                    return message["result"]
            raise RuntimeError(f"Codex stopped during {method}")

        timeout = Timer(60, process.kill)
        timeout.start()
        try:
            server = send("initialize", {
                "clientInfo": {"name": "vj-release-check", "version": "1"},
                "capabilities": {"experimentalApi": True},
            })
            send("initialized", notification=True)
            response = send("skills/list", {"cwds": [str(workspace)], "forceReload": True})
            skills = {
                skill["name"]: Path(skill["path"])
                for skill in response["data"][0]["skills"]
                if skill["enabled"] and skill["name"].startswith("vj-")
            }
            expected = {"vj-development", "vj-editor-debugging"}
            assert skills.keys() == expected, skills
            for name, path in skills.items():
                assert path == workspace / ".agents" / "skills" / name / "SKILL.md", path
                assert path.with_name("VERSION").read_text().strip() == args.release
            thread = send("thread/start", {"cwd": str(workspace), "ephemeral": True})["thread"]["id"]

            def call(tool, arguments):
                return send("mcpServer/tool/call", {
                    "threadId": thread, "server": "vj-docs", "tool": tool, "arguments": arguments,
                })

            release = json.loads(call("vj_release", {})["content"][0]["text"])
            assert release["release"] == args.release, release
            catalog = json.loads(call("vj_docs_find", {})["content"][0]["text"])
            assert catalog["release"] == args.release
            assert len(catalog["pages"]) == release["pageCount"]
            results = json.loads(call("vj_docs_find", {"query": "modules imports"})["content"][0]["text"])
            url = "https://vjlanguage.github.io/vj-docs/guide/modules.md"
            assert any(page["url"] == url for page in results["pages"]), results
            body_search = json.loads(call("vj_docs_find", {"query": "same directory"})["content"][0]["text"])
            assert any(page["url"] == url for page in body_search["pages"])
            document = json.loads(call("vj_docs_read", {"url": url})["content"][0]["text"])
            assert document["release"] == args.release and document["url"] == url
            assert document["markdown"].startswith("# Modules and imports\n")
            assert 'import { greeting } from "./greetings"' in document["markdown"]
            assert call("vj_docs_read", {"url": "https://example.com/other.md"})["isError"]
            print(json.dumps({
                "client": server["userAgent"], "skills": sorted(skills),
                "release": release, "verifiedDocument": url,
            }, ensure_ascii=False, indent=2))
        finally:
            timeout.cancel()
            process.terminate()
            process.wait(timeout=10)


if __name__ == "__main__":
    main()
