#!/bin/bash
# Only source dependencies go here. Never fetch game data.
set -eo pipefail
source "$(dirname "$0")/environment.sh"
cd "$OUTRUN_ROOT"
pin() {
  local where="$1" repo="$2" commit="$3"
  if [[ ! -e "$where" ]]; then
    git init -q "$where"
    git -C "$where" remote add origin "https://github.com/$repo.git"
  fi
  if ! git -C "$where" rev-parse --verify HEAD >/dev/null 2>&1; then
    git -C "$where" fetch --no-tags --depth=1 origin "$commit"
    git -C "$where" checkout --detach FETCH_HEAD
  fi
  [[ "$(git -C "$where" rev-parse HEAD)" == "$commit" ]] || {
    echo "$where is at a different revision. Use a fresh build directory." >&2; exit 1;
  }
}
pin rexglue-sdk rexglue/rexglue-sdk 3eb9b511b4140d2769e27be63eae57d41bfa2afa
pin dxc microsoft/DirectXShaderCompiler 416fab6b5c4ba956a320d9131102304da995edfc
pin src/plume zolaware/plume e0c8871b930dc1a6544bf457f2348c456b9d7e13
pin src/XenosRecomp hedge-dev/XenosRecomp 990d03b28a27b50277ee5d8d942e1c5f873869d1
pin src/ncnn Tencent/ncnn 7e36d25cb153092ba87a60530455c7376fedf452
for dep in rexglue-sdk src/plume src/XenosRecomp; do
  git -C "$dep" submodule update --init --recursive --depth 1 --jobs 4
done
git -C dxc submodule update --init --depth 1 --jobs 4
git -C src/ncnn submodule update --init --depth 1 glslang
