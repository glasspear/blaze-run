#!/usr/bin/env bash
export REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
exec "${UNA_APP_KIT:-$REPO_ROOT/../una-app-kit}/scripts/install_app_watch.sh" "$@"
