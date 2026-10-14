#!/usr/bin/env python3
"""Check the manual VJ website deployment contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
WORKFLOW = ROOT / ".github/workflows/website-deploy-manual.yml"
VITE_CONFIG = ROOT / "website/vite.config.ts"
APP = ROOT / "website/src/App.tsx"
INDEX = ROOT / "website/index.html"
GUIDE = ROOT / "website/DEPLOYMENT.md"


def main() -> int:
    failures: list[str] = []
    required_files = (WORKFLOW, VITE_CONFIG, APP, INDEX, GUIDE)
    for path in required_files:
        if not path.exists():
            failures.append(f"missing file: {path.relative_to(ROOT)}")

    if failures:
        print("status=FAILED")
        print("\n".join(failures))
        return 1

    workflow = WORKFLOW.read_text(encoding="utf-8")
    vite_config = VITE_CONFIG.read_text(encoding="utf-8")
    app = APP.read_text(encoding="utf-8")
    index = INDEX.read_text(encoding="utf-8")
    guide = GUIDE.read_text(encoding="utf-8")

    required_workflow = (
        "workflow_dispatch:",
        "actions/configure-pages@v5",
        "actions/setup-node@v4",
        "npm ci",
        "npm run lint",
        "npm run build",
        "VITE_BASE_PATH:",
        "cp website/dist/index.html website/dist/404.html",
        "actions/upload-pages-artifact@v3",
        "actions/deploy-pages@v4",
        "pages: write",
        "id-token: write",
    )
    for line in required_workflow:
        if line not in workflow:
            failures.append(f"missing workflow contract: {line}")

    for forbidden in ("\n  push:", "\n  pull_request:", "\n  schedule:"):
        if forbidden in workflow:
            failures.append(f"automatic website trigger is not allowed: {forbidden.strip()}")

    if "base: process.env.VITE_BASE_PATH || '/'" not in vite_config:
        failures.append("Vite base path is not controlled by VITE_BASE_PATH")
    if "<Router basename={routerBase}>" not in app:
        failures.append("React Router does not use the Vite base path")
    if 'href="%BASE_URL%vj-mark.svg"' not in index:
        failures.append("favicon is not base-path aware")
    for line in (
        "## Supported deployment path",
        "base_path=/",
        "gh workflow run website-deploy-manual.yml",
        "deployed URL",
        "deployed commit",
        "workflow run",
        "direct HTTPS smoke",
    ):
        if line not in guide:
            failures.append(f"missing deployment guide contract: {line}")

    if failures:
        print("status=FAILED")
        print("\n".join(failures))
        return 1

    print("status=OK")
    print("website_deployment=manual_workflow_dispatch_only")
    print("website_router=base_path_aware_with_404_fallback")
    print("website_publication=requires_real_pages_run_and_https_smoke")
    return 0


if __name__ == "__main__":
    sys.exit(main())
