#!/bin/bash
# Keep the original STFS file read-only. Link only verified data into this checkout.
set -eo pipefail
umask 077
source "$(dirname "$0")/environment.sh"
cd "$GAME"
mkdir -p private generated/default
expected=1e97c08af72dd19f674a03da1b7dc15c8825ec2283f985d71dcc92b97b6775f0
verify() {
  test -f "$1/default.xex" && test "$(shasum -a 256 "$1/default.xex" | cut -d' ' -f1)" = "$expected" ||
    { echo "Unsupported or missing default.xex. Expected 58410968 revision 0.0.1.5." >&2; exit 1; }
}
if [[ ! -e private/assets ]]; then
  [[ -f "$1" ]] || { echo "Pass the base game STFS file as an argument." >&2; exit 1; }
  stage=$(mktemp -d "$GAME/private/import.XXXXXX")
  trap 'rm -rf "$stage"' EXIT
  python3 tools/extract_stfs.py "$1" "$stage"
  verify "$stage"
  mv "$stage" private/assets
  trap - EXIT
else
  verify private/assets
fi
echo 'Verified OutRun 58410968 0.0.1.5 (default.xex SHA-256)'
