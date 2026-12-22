#!/usr/bin/env bash
# Kept for compatibility: run.sh now runs every DiyRtkCore host test, including the ones RTK Lite added.
exec "$(dirname "$0")/run.sh" "$@"
