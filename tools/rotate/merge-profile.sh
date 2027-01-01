#!/bin/bash
# Keep the raw and merged profiles private. No writes on the handheld.
set -eo pipefail
umask 077
source "$(dirname "$0")/environment.sh"
source "$GAME/tools/android/env.sh"
need_ndk
cd "$GAME"
serial=${1:?Pass the RG Rotate adb serial}
[[ "$(adb -s "$serial" shell getprop ro.product.model | tr -d '\r')" == 'RG Rotate' ]] ||
  { echo 'Expected an RG Rotate' >&2; exit 1; }
adb -s "$serial" shell -T 'run-as outrun.recomp sh -c '\''cd files/game && grep -q "Rotate race profile dump returned 0" "$(ls -t logs/outrun_*.log | head -1)"'\''' ||
  { echo 'The most recent run has no completed race profile' >&2; exit 1; }
mkdir -p private/profiles
dir=$(mktemp -d "$GAME/private/profiles/run.XXXXXXXX")
adb -s "$serial" exec-out run-as outrun.recomp cat files/game/rotate-race.profraw > "$dir/race.profraw"
"$LLVM/bin/llvm-profdata" merge -o "$dir/race.profdata" "$dir/race.profraw"
"$LLVM/bin/llvm-profdata" show "$dir/race.profdata" >&2
printf '%s\n' "$dir/race.profdata"
