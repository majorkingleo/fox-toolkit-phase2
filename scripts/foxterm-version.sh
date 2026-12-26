#!/usr/bin/env bash
# Print the version used for the FOXTerm LCARS release artifacts.
#
# A tag named foxterm-lcars-vX.Y.Z is the release version.  Without an exact
# tag, use a development version based on git describe, so workflow_dispatch
# builds and local test builds still get a unique artifact name.
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)

if [ -n "${VERSION:-}" ]; then
  printf '%s\n' "$VERSION"
  exit 0
fi

if tag=$(git -C "$ROOT" describe --tags --match 'foxterm-lcars-v*' --exact-match 2>/dev/null); then
  printf '%s\n' "${tag#foxterm-lcars-v}"
  exit 0
fi
if desc=$(git -C "$ROOT" describe --tags --match 'foxterm-lcars-v*' --long --dirty 2>/dev/null); then
  printf '%s\n' "${desc#foxterm-lcars-v}"
  exit 0
fi
commit=$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo unknown)
printf '0.0.0-g%s\n' "$commit"
