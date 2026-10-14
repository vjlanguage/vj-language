#!/usr/bin/env bash
# Authoritative supported glibc ABI baseline for each published Linux target.

release_linux_glibc_baseline() {
    case "$1" in
        linux-x86_64|linux-aarch64) printf '%s\n' '2.35' ;;
        *)
            echo "unsupported Linux release target: $1" >&2
            return 2
            ;;
    esac
}
