#!/usr/bin/env bash
# Re-creates $VKSC_WORK/src at the exact commits used. KhronosGroup repositories only.
# VKSC_WORK defaults to work/ beside this script (ignored by git).
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
W=${VKSC_WORK:-$R/work}
S=$W/src
export TMPDIR=$W/tmp
mkdir -p "$S" "$TMPDIR"
cd "$S"
pin() {
  local repo=$1 commit=$2
  [ -d "$repo/.git" ] && return 0
  mkdir -p "$repo"
  git -C "$repo" init -q
  git -C "$repo" remote add origin "https://github.com/KhronosGroup/$repo.git"
  git -C "$repo" fetch -q --depth 1 origin "$commit"
  git -C "$repo" checkout -q FETCH_HEAD
}
sparse() {
  local repo=$1 commit=$2 path=$3
  [ -d "$repo/.git" ] && return 0
  git clone -q --filter=blob:none --no-checkout --sparse "https://github.com/KhronosGroup/$repo.git"
  git -C "$repo" sparse-checkout set "$path"
  git -C "$repo" checkout -q "$commit"
}
pin VulkanSC-Headers           af2afa321073f88b799f7cca595bad8ce6045d1c
pin VulkanSC-Loader            76315592a7eba979352647e00df50445682bbec8
pin VulkanSC-Utility-Libraries 6a2ce6380cbe2eecda0d4c3cf27ed095918bf07b
pin VulkanSC-pcutil            0f8728d4b4e6fc4ac0c78bf9a42c9c38bb326c7c
pin VulkanSC-Emulation         948bd4bfd752e3a4ea607e8bf5d9ecd29550d609
pin VulkanSC-Tools             4c528341ee777454ccf0e223d2103fc4e9c4e401
pin VulkanSC-ValidationLayers  9df0b1b1b06462aee9a2a1681e2d1291c89a994c
pin VulkanSC-SDK               b4d329c1bd28d1fee878f706f82c8cfbdd68cd17
pin SPIRV-Headers              fef168c54ed2e37c314eb251806aaf9877f38465
pin SPIRV-Tools                28f99f74a2a922ff85fc8fd966d6b3d6a45be795
pin glslang                    e1b562a8bed273a02f30b59b66a5d499793cede5
sparse OpenXR-SDK   24a1f2b92d212501a2b1b8d30ffd53abf55fcfa8 src/external/jsoncpp
sparse KTX-Software 8a7324de7d5739591fbe3804ac62bcf94a53bf12 external/cxxopts
