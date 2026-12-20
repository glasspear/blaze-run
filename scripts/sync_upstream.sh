#!/usr/bin/env bash
set -euo pipefail

# Sync upstream una-sdk RunLVGL changes into the `upstream-runlvgl` branch so
# `main` can rebase cleanly onto future SDK updates.
UNA_SDK="${UNA_SDK:-$(cd "$(dirname "$0")/../.." && pwd)/una-sdk}"
SRC="${UNA_SDK}/Examples/Apps/RunLVGL"
REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

if [[ ! -d "$SRC" ]]; then
  echo "ERROR: RunLVGL source not found at $SRC" >&2
  exit 1
fi

cd "$REPO_ROOT"
if [[ -n "$(git status --porcelain)" ]]; then
  echo "ERROR: Working tree is dirty. Commit or stash changes first." >&2
  exit 1
fi

git checkout upstream-runlvgl
rsync -a --delete \
  --exclude='.git' \
  --exclude='Output/*.uapp' \
  --exclude='Output/*.elf*' \
  --exclude='build*' \
  "$SRC/" "$REPO_ROOT/"

if [[ -n "$(git status --porcelain)" ]]; then
  git add -A
  git commit -m "chore: sync upstream una-sdk RunLVGL"
  echo "Updated upstream-runlvgl. Switch back to main and run: git rebase upstream-runlvgl"
else
  echo "upstream-runlvgl is already up to date."
fi
git checkout main
