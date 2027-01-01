#!/bin/bash
# Stream only verified files, leaving the previous assets and preferences alone on update.
set -eo pipefail
umask 077
source "$(dirname "$0")/environment.sh"
cd "$GAME"
serial=${1:?Pass the RG Rotate adb serial explicitly}
rotate_adb() { adb -s "$serial" "$@"; }
[[ "$(rotate_adb shell getprop ro.product.model | tr -d '\r')" == 'RG Rotate' ]] ||
  { echo 'Not an RG Rotate.' >&2; exit 1; }
app=outrun.recomp
apk="$OUTRUN_ROOT/apk/outrun.apk"
dest=files/game
app_shell() { rotate_adb shell -T "run-as $app sh -c '$1'"; }
pack() { COPYFILE_DISABLE=1 tar -C "$1" --format=ustar -cf - "${@:2}"; }
bash tools/rotate/import.sh
apksigner verify "$apk"
[[ "$(aapt2 dump packagename "$apk")" == "$app" ]]
first=1
if rotate_adb shell pm path "$app" | grep -q '^package:'; then
  # Refuse to replace an app that does not permit a private backup.
  app_shell 'pwd' >/dev/null
  rotate_adb shell am force-stop "$app"
  backup=$(mktemp -d "$OUTRUN_ROOT/backup.XXXXXXXX")
  for item in userdata pc-settings.toml outrun.toml env.txt; do
    if app_shell "test -e $dest/$item"; then
      app_shell "tar -C $dest -cf - $item" >"$backup/$item.tar"
      tar -tf "$backup/$item.tar" >/dev/null
    fi
  done
  if app_shell "test -d $dest/assets"; then
    first=0
    [[ "$(app_shell "sha256sum -b $dest/assets/default.xex")" == "$(shasum -a 256 private/assets/default.xex | cut -d' ' -f1)" ]] ||
      { echo "Existing assets differ. Preserved app data." >&2; exit 1; }
  fi
fi
available=$(rotate_adb shell df -k /data | awk 'END {print $4}')
need=$(( $(du -sk "$OUTRUN_ROOT/apk/lib" | awk '{print $1}') + $(wc -c <"$apk") / 1024 + 131072 ))
if [[ $first == 1 ]]; then
  need=$((need + 366000))
  python3 - <<'PY'
import os, hashlib
from pathlib import Path
src = Path('private/assets')
with (Path(os.environ['OUTRUN_ROOT']) / 'assets.sha256').open('w') as manifest:
    for f in sorted(src.rglob('*')):
        if f.is_symlink(): raise SystemExit('Unexpected link in imported assets')
        if not f.is_file(): continue
        with f.open('rb') as data:
            print(hashlib.file_digest(data, 'sha256').hexdigest(), f.relative_to(src), sep='  ', file=manifest)
PY
fi
(( available > need )) || { echo "Need $need KiB free, found $available KiB. No files deleted." >&2; exit 1; }
rotate_adb install --no-incremental -r "$apk"
app_shell "mkdir -p $dest"
if [[ $first == 1 ]]; then
  # An interrupted transfer is resumable by rerunning install.sh. Only
  # promote the staging directory after every file passes verification.
  app_shell "mkdir -p $dest/assets.incoming"
  pack private/assets . | app_shell "cd $dest/assets.incoming && tar -xf -"
  app_shell "cd $dest/assets.incoming && sha256sum -cs -" <"$OUTRUN_ROOT/assets.sha256"
  app_shell "mv $dest/assets.incoming $dest/assets"
fi
pack "$OUTRUN_ROOT/apk/files" hud native_pipelines.bin defaults.toml | app_shell "cd $dest && tar -xf -"
if ! app_shell "test -e $dest/outrun.toml"; then
  pack "$OUTRUN_ROOT/apk/files" outrun.toml | app_shell "cd $dest && tar -xf -"
fi
echo "OutRun installed on $serial"
