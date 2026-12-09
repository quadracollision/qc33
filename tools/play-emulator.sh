#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if flock -n -F -E 73 emulator/blacklang-virtual.lock python3 tools/virtual.py "$@"; then
    exit 0
else
    status=$?
    if [ "$status" -eq 73 ]; then
        printf '%s\n' 'Close the running Virtual FM-1 before launching it again.' >&2
    fi
    exit "$status"
fi
