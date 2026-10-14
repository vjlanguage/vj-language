#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
label="com.vj.dev-resource-guard"
plist_path="${HOME}/Library/LaunchAgents/${label}.plist"

usage() {
    cat <<'EOF'
usage: vj_dev_resource_schedule.sh install|uninstall|status

Install a periodic user launchd maintenance job. The job runs only the safe
resource-guard prune action; it never deletes Docker volumes automatically.
EOF
}

launchd_domain="gui/$(id -u)"

install_schedule() {
    mkdir -p "$(dirname "$plist_path")"
    cat >"$plist_path" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key>
    <string>${label}</string>
    <key>ProgramArguments</key>
    <array>
        <string>/bin/bash</string>
        <string>${repo_root}/scripts/maintenance/vj_dev_resource_schedule_runner.sh</string>
    </array>
    <key>WorkingDirectory</key>
    <string>${repo_root}</string>
    <key>StartInterval</key>
    <integer>900</integer>
    <key>StandardOutPath</key>
    <string>/dev/null</string>
    <key>StandardErrorPath</key>
    <string>/dev/null</string>
</dict>
</plist>
EOF
    launchctl bootout "$launchd_domain/$label" 2>/dev/null || true
    launchctl bootstrap "$launchd_domain" "$plist_path"
    launchctl enable "$launchd_domain/$label"
    printf 'installed periodic VJ resource maintenance (every 15 minutes): %s\n' "$plist_path"
}

uninstall_schedule() {
    launchctl bootout "$launchd_domain/$label" 2>/dev/null || true
    if [[ -e "$plist_path" ]]; then
        /usr/bin/trash "$plist_path"
    fi
    printf 'uninstalled periodic VJ resource maintenance\n'
}

case "${1:-}" in
    install) install_schedule ;;
    uninstall) uninstall_schedule ;;
    status) launchctl print "$launchd_domain/$label" ;;
    *) usage >&2; exit 2 ;;
esac
