# Spike #4: RAM of a minimal Vulkan app (lavapipe, SC emulation, radv)

*2026-12-18 · ticket #4 · code: [`spikes/render/`](../../spikes/render) · reproduce: `spikes/render/ram.sh`
(`RADV=1` adds the real-GPU runs) · machine: x86-64 Linux 7.0, Mesa 26.2.4 (lavapipe on LLVM 22.1.2, radv on an
RX 6700 XT), Vulkan loader 1.4.341, Khronos Vulkan SC 1.0.22 emulation stack*

## Result

The library's own memory is tiny and the driver's is large, as the plan expected. After one frame:

| | lavapipe | SC emulation on lavapipe | radv (RX 6700 XT) |
|---|---|---|---|
| **Process RSS** | **90.8 MiB** | **93.7 MiB** | **58.2 MiB** |
| of which shared-library pages (RssFile) | 66.6 MiB | 69.1 MiB | 53.1 MiB |
| of which anonymous (RssAnon) | 15.7 MiB | 16.0 MiB | 5.1 MiB |
| of which device memory mapped into the process (RssShmem) | 8.6 MiB | 8.6 MiB | 0 |
| PSS (shared pages split across processes) | 37.3 MiB | 41.7 MiB | not measured |
| Driver malloc heap in use (`mallinfo2`; our code never mallocs) | 30.2 MiB | 30.7 MiB | 0.7 MiB |
| GPU memory, process total (amdgpu fdinfo) | lives in RSS (CPU driver) | lives in RSS | 9.1 MiB VRAM + 2.6 MiB GTT |
| GPU memory, `VK_EXT_memory_budget` heapUsage | not usable (reports system RAM use) | not usable | 9.7 MiB |
| **Library-requested GPU memory** (`vkAllocateMemory` sum) | 8.5 MiB | 8.5 MiB | 9.1 MiB |
| of which the 1080p RGBA8 target | 7.9 MiB (8,294,400 B) | 7.9 MiB | 8.5 MiB (tiling padding) |
| of which atlas, instance, uniform, staging buffers | 9 KiB | 9 KiB | 9 KiB |
| of which the test-only 512×320 readback buffer | 640 KiB | 640 KiB | 640 KiB |
| **Library-owned CPU memory** (static, from `size`/`nm`) | 217 KiB bss + 1.4 KiB data + 25 KiB code | 153 KiB bss + 1.6 KiB data + 42 KiB code (incl. 16.4 KiB embedded pipeline cache) | same binary as lavapipe |
| ...of which a real renderer needs | ≈ 7 KiB (state 0.8 KiB, 32 instances 1.75 KiB, 64×64 atlas 4 KiB) | same | same |
| Wall time, process start to first frame done | 105 ms | 112 ms | 34 ms |

Every run passed 15 pixel checks. Each driver also had one run with the Khronos validation layer loaded (plain
Vulkan with synchronisation validation, or the SC layer) and **zero validation messages**.

So, for the plan's §2 table:
- "A bare Vulkan device is ~71 MB RSS (lavapipe)" holds: we measured **70.7 MiB** after `vkCreateDevice`.
- On a real GPU the device costs less: **57.0 MiB** on radv. **52 MiB** of that is shared-library pages,
  mostly libLLVM, which this distro's radv links (see below).
- A full first frame adds about 20 MiB on lavapipe and 1.2 MiB on radv. lavapipe compiles the pipeline with
  LLVM, and its "GPU" memory is CPU memory.
- **≤1 MiB library-owned CPU RAM is easy for the render backend**: it needs a few KiB of state. The 217 KiB of
  bss in the spike binary is scaffolding (below).

## Method

`quad_vk` (plain Vulkan 1.2 API) and `quad_sc` (Vulkan SC 1.0) do the same steps. After each step they print
a probe line:

| Step | What happens |
|---|---|
| start | `main` entered, nothing loaded |
| instance | `vkCreateInstance` (loader + one ICD; implicit layers off through their `disable_environment` variables) |
| device | the physical device is selected **by name** and its name is logged. `vkCreateDevice` (+ `VK_EXT_memory_budget` if present) |
| target | 1920×1080 RGBA8 colour image, OPTIMAL tiling, device-local, plus view, render pass and framebuffer. Offscreen stands in for one swapchain image (see "Not measured") |
| pipeline | shader module from naga's SPIR-V (plain), or the offline pipeline cache (SC). Set layout, pipeline layout, one graphics pipeline |
| resources | uniform (viewport), instance buffer (32 × 56 B), 64×64 R8 glyph atlas and its staging buffer, sampler, descriptors, command pool/buffer, fence; also the test-only 512×320 readback buffer |
| first_draw | one command buffer: atlas upload, clear, `vkCmdDraw(4, 10 instances)`, copy of the 512×320 crop to the readback buffer; submit, wait on the fence |

Each probe records:
- `/proc/self/status`: VmRSS, RssAnon, RssFile and RssShmem.
- `/proc/self/smaps_rollup`: Private_Dirty.
- `mallinfo2()`: in-use bytes across all arenas. Our code never calls `malloc`, so all of it belongs to the
  driver, loader and libc.
- The amdgpu DRM fdinfo of every `/dev/dri/*` descriptor the process holds (`drm-total-vram`, `drm-total-gtt`).
- `VK_EXT_memory_budget` heapUsage, summed over heaps.
- The sum of our own `vkAllocateMemory` sizes.

`ram.sh` runs each configuration as one validation run plus three measurement runs, and the tables show the
median. Validation layers are never loaded during measurement runs. A final `--linger` run keeps the lavapipe
and SC processes alive for 2 s after the first frame, so that `tools/smaps_top.py` can break down
`/proc/<pid>/smaps` by mapping.

### Driver-owned against library-owned

- **Library-owned CPU**: the binary's static storage. The spike is the library stand-in, and it has no heap,
  no `malloc` and no mmap.
  - `nm` splits the 217 KiB of bss as follows:
    - 130 KiB: a 512-entry `VkExtensionProperties` scratch array for the extension query. A real library asks
      for a count first and checks a handful of names, so this drops to a few KiB.
    - 64 KiB: a SPIR-V load buffer. A real library embeds the 5.4 KiB module as `const`.
    - 16.3 KiB: the `/proc` reader scratch, which is measurement only.
    - About 7 KiB: what a renderer really needs.
  - Code is 25 KiB.
- **Library-owned GPU**: what the library asks `vkAllocateMemory` for. The driver chooses the real footprint:
  radv pads the 1080p target from 7.9 to 8.5 MiB.
- **Driver-owned**: everything else in the process: loader, ICD, LLVM, the driver's heap and its device
  memory bookkeeping.

## Detailed tables (median, KiB)

### lavapipe, plain Vulkan (3 runs)

| step | RSS | anon | file | shmem | private dirty | malloc heap | library GPU | ms |
|---|---|---|---|---|---|---|---|---|
| start | 2176 | 112 | 2064 | 0 | 148 | 0 | 0 | 3 |
| instance | 56464 | 4584 | 51880 | 0 | 4616 | 489 | 0 | 25 |
| device | 72364 | 14208 | 58156 | 0 | 14240 | 28773 | 0 | 64 |
| target | 72364 | 14208 | 58156 | 0 | 14240 | 28776 | 8100 | 71 |
| pipeline | 73856 | 14508 | 59348 | 0 | 14540 | 30133 | 8100 | 79 |
| resources | 73892 | 14528 | 59348 | 16 | 14576 | 30208 | 8749 | 86 |
| first_draw | 92960 | 16060 | 68176 | 8760 | 24852 | 30913 | 8749 | 105 |

Notes:
- lavapipe allocates device memory as memfd shared memory and touches it lazily. The 8.1 MiB target appears
  in RSS (as `shmem`) only when the first draw writes it.
- The 28 MiB heap at `device` is mostly reserved, not touched. Anonymous RSS rises by only 9.4 MiB.
- `VK_EXT_memory_budget` on lavapipe reports host-wide RAM use (about 35 GiB on this machine), so it is useless
  for per-process accounting. The column is left out.

### Vulkan SC 1.0 emulation on lavapipe (3 runs)

The chain is: SC loader, then the emulation ICD, then the system Vulkan loader, then lavapipe. The pipeline
comes from an offline cache that `pcconvk` built from naga's SPIR-V and a pipeline JSON. Every object count is
reserved up front through `VkDeviceObjectReservationCreateInfo`: 4 buffers, 2 images, 6 memories, 1 sampler,
3 descriptor bindings, and so on.

| step | RSS | anon | file | shmem | private dirty | malloc heap | library GPU | ms |
|---|---|---|---|---|---|---|---|---|
| start | 2680 | 128 | 2552 | 0 | 180 | 0 | 0 | 3 |
| instance | 58068 | 4968 | 53096 | 0 | 5016 | 907 | 0 | 27 |
| device | 74112 | 14628 | 59480 | 0 | 14676 | 29245 | 0 | 68 |
| target | 74112 | 14628 | 59480 | 0 | 14676 | 29248 | 8100 | 75 |
| pipeline | 76824 | 14880 | 61940 | 0 | 14928 | 30621 | 8100 | 85 |
| resources | 76852 | 14892 | 61940 | 16 | 14956 | 30696 | 8749 | 91 |
| first_draw | 95956 | 16420 | 70768 | 8760 | 25228 | 31401 | 8749 | 112 |

The emulation layer costs about **3 MiB of RSS** on top of plain lavapipe: `libvksconvk.so` is 2.1 MiB, plus
the second loader. The SC-specific numbers the program prints:
- pipeline pool entry: 10,800 B;
- command buffer: 324 B used out of a 64 KiB reservation;
- `vkGetFaultData`: 0 faults.

### radv, plain Vulkan, RX 6700 XT (2 runs)

The binary is the same one that ran on lavapipe in the same `ram.sh` invocation. Only `VK_DRIVER_FILES`
(radv's ICD JSON) and `--device AMD` differ.

| step | RSS | anon | file | malloc heap | VRAM (fdinfo) | GTT (fdinfo) | budget heapUsage | library GPU | ms |
|---|---|---|---|---|---|---|---|---|---|
| start | 2268 | 112 | 2156 | 0 | 0 | 0 | 0 | 0 | 2 |
| instance | 55940 | 4664 | 51280 | 505 | 0 | 0 | 0 | 0 | 16 |
| device | 58400 | 5048 | 53352 | 659 | 28 | 2052 | 8 | 0 | 22 |
| target | 58528 | 5048 | 53480 | 662 | 8720 | 2052 | 8696 | 8688 | 25 |
| pipeline | 58820 | 5076 | 53744 | 674 | 8984 | 2052 | 8952 | 8688 | 28 |
| resources | 58892 | 5084 | 53808 | 704 | 9072 | 2704 | 9692 | 9337 | 31 |
| first_draw | 59592 | 5252 | 54340 | 753 | 9328 | 2704 | 9948 | 9337 | 34 |

Notes:
- The device itself costs **2 MiB of GTT** (ring buffers and the like) and 28 KiB of VRAM. The pipeline adds
  264 KiB of VRAM (shader upload), and the first frame another 256 KiB.
- radv holds **0.75 MiB of heap**, against lavapipe's 30 MiB.
- Its 52 MiB of file-backed RSS appears at `vkCreateInstance`, when the loader opens the ICD. This distro's
  `libvulkan_radeon.so` links `libLLVM.so.22.1` (143 MiB on disk) and `libz3`, although radv compiles shaders
  with ACO.
- A Mesa built with `-Dllvm=disabled` for radv would drop most of these pages. Android vendor drivers have
  different and unknown footprints.

### Where lavapipe's 90.8 MiB goes (smaps after the first frame)

| mapping | RSS KiB | PSS KiB | anonymous KiB |
|---|---|---|---|
| libLLVM.so.22.1 | 56816 | 7902 | 2264 |
| [heap] | 9080 | 9080 | 9080 |
| memfd:allocation (device memory) | 8760 | 8760 | 0 |
| libvulkan_lvp.so | 6956 | 6956 | 380 |
| [anonymous] | 3644 | 3644 | 3644 |
| libc.so.6 | 1808 | 28 | 24 |
| libstdc++.so.6 | 1472 | 111 | 72 |
| libz3.so.4 | 824 | 226 | 184 |
| libvulkan.so.1.4.341 | 536 | 536 | 8 |
| **all** | 92928 | 38220 | 15996 |

libLLVM's 55 MiB of resident pages are mostly shared with other processes that map the same library, such as
the desktop's GL driver. That is why PSS is only 7.7 MiB. RSS overstates what one more JUI process costs; PSS
is closer to it.

## What this means for JUI

1. **Budget wording (decision J1) is confirmed.** Library-owned CPU memory for the render backend is a few KiB
   plus code. Library-owned GPU memory is about one framebuffer-sized image per swapchain image, plus the atlas
   and buffers. The driver alone is 57–71 MiB of RSS (radv, lavapipe), and nothing JUI does changes that.
2. **CI should gate on library-owned numbers**, which are deterministic:
   - static `.bss/.data` from `size`;
   - the sum of `vkAllocateMemory` sizes;
   - zero `malloc` (a `mallinfo2` delta around library calls is a cheap runtime check).

   RSS and PSS should only be reported. They move with the Mesa build, LLVM linkage and system load.
3. **lavapipe overstates both RAM and time** against a real GPU: 91 against 58 MiB, and 105 against 34 ms to
   the first frame. Use it for correctness, not for performance budgets.
4. **SC emulation adds about 3 MiB** and no extra steps per frame. Its object reservation (exact counts) fits
   JUI's static design.
5. Sizing scratch arrays to need takes the spike's 217 KiB of bss to under 10 KiB:
   - query the extension count first;
   - embed the SPIR-V as `const`;
   - drop the probe.

## Not measured, and why

- **A real swapchain.**
  - The runs use an offscreen 1080p image. A FIFO swapchain on Wayland holds 2–4 such images: 7.9 MiB each
    on lavapipe and 8.5 MiB on radv. The compositor holds its own copies.
  - Creating a Wayland window needs `libwayland-client` development headers, which the machine lacks and
    which would need root to install.
  - It would also mean extra real-GPU work and a window on the owner's desktop, beyond the one approved
    measurement.
- **PSS and the smaps breakdown on radv.** They would need a lingering process on the real GPU. Only the
  approved short runs were made: 3 processes, each under 0.16 s.
- **Other GPUs**: anv, NVIDIA, Adreno, Mali. None is available on this machine.

## GPU safety record

- **lavapipe and SC runs**:
  - `VK_DRIVER_FILES` pointed at the lavapipe ICD only. The SC stack pins its inner loader to lavapipe through
    `VKSC_EMU_VK_DRIVER_FILES`.
  - Every probe line in these runs reports `drm_nodes=0`: the processes never opened `/dev/dri`.
- **radv**: 3 processes, run one after another, once in the whole spike. One was the validation run and two
  were measurement runs.
  - Each took 95–151 ms from start to exit, for one clear, one 10-instance draw, a 4 KiB upload and a 640 KiB
    readback. There were no compute dispatches and no loops.
  - The binary refuses any non-CPU device unless `JUI_REAL_GPU_APPROVED=1` is set, and logs the selected device:
    `AMD Radeon RX 6700 XT (RADV NAVI22)`.
  - The desktop and all other sessions kept running. The kernel log is not readable without the `adm` group,
    so the only evidence of "no fault" is that nothing visible happened and all three runs exited 0.
- After the radv runs, the source changed only by a `--linger` option, used on lavapipe only, and identifier
  renames. The radv logs come from the binary built in that earlier invocation.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `5e29ed0e4`.

```bash
export JUI_CACHE=/path/on/a/big/disk/jui-render      # build + results directory
spikes/render/deps.sh                                 # Vulkan-Headers + VVL (vulkan-sdk-1.4.341.0) from KhronosGroup
export VKSC_ROOT=/path/to/vksc                        # Khronos SC stack built per the earlier Simple trial (env.sh)
export NAGA=/path/to/naga                             # naga 31.0.1
spikes/render/ram.sh                                  # lavapipe + SC emulation
RADV=1 spikes/render/ram.sh                           # also radv: only with the owner's approval
```
