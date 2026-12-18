# Source this file. Vulkan SC loader -> emulation ICD -> system Vulkan loader -> lavapipe only.
# VKSC_WORK defaults to work/ beside this file; LVP is the lavapipe ICD (lvp_icd.json, or lvp_icd.x86_64.json on Ubuntu 24.04).
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
W=${VKSC_WORK:-$R/work}
LVP=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json 2> /dev/null | head -n 1)
[ -n "$LVP" ] || { echo "env.sh: no lavapipe ICD in /usr/share/vulkan/icd.d (install mesa-vulkan-drivers)" >&2; return 1; }
export TMPDIR=$W/tmp
export PATH=$W/install/bin:$PATH
export LD_LIBRARY_PATH=$W/install/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}

# Vulkan SC loader (libvulkansc.so): only the emulation ICD.
export VK_DRIVER_FILES=$W/install/share/vulkansc/icd.d/vksconvk.json
export VK_ICD_FILENAMES=$VK_DRIVER_FILES
export VK_ADD_LAYER_PATH=$W/install/share/vulkansc/explicit_layer.d

# The emulation ICD unsets every VK_* loader variable before it calls the normal
# Vulkan loader and substitutes the VKSC_EMU_-prefixed ones. These pin the
# underlying Vulkan driver to lavapipe (the AMD GPU must never be touched).
export VKSC_EMU_VK_DRIVER_FILES=$LVP
export VKSC_EMU_VK_ICD_FILENAMES=$LVP

