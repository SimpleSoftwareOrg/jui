# Vulkan SC developer stack on lavapipe: feasibility trial (2026-12-06)

*Imported into JUI from Simple's UI exploration; see [../README.md](../README.md) for what carries over. Everything the
scripts make (sources, build trees, the installed SDK, logs) goes to `$VKSC_WORK`, by default `work/` here, ignored by git.*

**Result: it works.** The Khronos open-source Vulkan SC stack builds from source on this machine. A minimal
Vulkan SC 1.0 C program runs end to end on the CPU through this chain:

```
hello_sc  ->  libvulkansc.so (VulkanSC-Loader)
          ->  VK_LAYER_KHRONOS_validation (VulkanSC-ValidationLayers, the SC build)
          ->  libvksconvk.so (VulkanSC-Emulation ICD, "Vulkan SC Emulation on Vulkan")
          ->  libvulkan.so.1 (distro Vulkan loader 1.4.341)
          ->  lavapipe (Mesa 26.2.4, llvmpipe, LLVM 22.1.2)
```

The program does three things:
- A compute pipeline writes a 4096-word pattern. The program checks all 4096 words.
- A graphics pipeline draws a full-screen triangle into a 256x256 offscreen image. The image is read back to
  `build/hello/hello_sc.ppm` and converted to [`hello_sc.png`](hello_sc.png).
- It calls `vkGetFaultData` once.

The run passes with the SC validation layer on and reports 0 validation errors. An edit-build-run cycle takes
about **0.5 s**.

Nothing touched the hardware GPU:
- The emulation ICD reaches the real Vulkan loader only through `VKSC_EMU_VK_DRIVER_FILES` and
  `VKSC_EMU_VK_ICD_FILENAMES`. Both are set to `/usr/share/vulkan/icd.d/lvp_icd.json` (see "Safety" below).
- The program aborts unless the device name contains `llvmpipe`.

## Layout

| Path | What |
|---|---|
| `$VKSC_WORK/src/` | Source checkouts. Every one is from github.com/KhronosGroup. |
| `$VKSC_WORK/build/` | CMake/Ninja build trees, `build/logs/*.log`, and `build/hello/` (pipeline cache, binary, image). |
| `$VKSC_WORK/install/` | Installed SDK: `bin/` (pcconvk, vkscpcinfo, vkscpcctool, vulkanscinfo, glslangValidator, spirv-*), `lib/`, `share/vulkansc/{icd.d,pcc.d,explicit_layer.d}`. |
| `shims/` | Small stand-ins for third-party dependencies that are not on KhronosGroup (see "Dependencies"). |
| `hello/` | `hello_sc.c`, GLSL and WGSL shaders, and pipeline JSON (`pipelines/fill.json`, `pipelines/tri.json`). |
| `fetch_sources.sh` | Re-creates `$VKSC_WORK/src/` at the exact commits listed below. |
| `build_stack.sh` | Builds and installs the whole stack, or the named components: `./build_stack.sh emulation vvl`. |
| `env.sh` | Environment for running: SC loader -> emulation ICD -> lavapipe only. |
| `run.sh` | Rebuilds `hello_sc` (shaders, pipeline cache, C) and runs it. |
| `hello_sc.png` | Output image from the GLSL run (identical to the naga run with `--keep-coordinate-space`). |
| `naga_flipped_y.png` | The same scene with naga's default WGSL->SPIR-V coordinate flip. |

The work tree takes 701 MB (src 268M, build 319M, install 114M). Every tool runs with `TMPDIR=$VKSC_WORK/tmp`.

## What was built

The Vulkan SC SDK is version **1.0.22**. The tag is `vksc1.0.22`, and VulkanSC-SDK pins it. I built the current
`sc_main`/`main` tips instead, which are later than the tag. Each repository's `known_good.json` pins exactly
these commits for its siblings, so the set is self-consistent.

| Repository (github.com/KhronosGroup/...) | Commit | Date | Licence | Built |
|---|---|---|---|---|
| VulkanSC-Headers (`sc_main`) | af2afa321073 | 2026-11-16 | Apache-2.0 (+MIT) | yes, `GEN_VULKANSC_COMBINED=ON` |
| VulkanSC-Loader (`sc_main`) | 76315592a7eb | 2026-11-17 | Apache-2.0 (+MIT, misc.) | yes, `libvulkansc.so.1.0.22`, no WSI |
| VulkanSC-Utility-Libraries (`sc_main`) | 6a2ce6380cbe | 2026-11-17 | Apache-2.0 | yes |
| VulkanSC-pcutil (`main`) | 0f8728d4b4e6 | 2026-12-03 | Apache-2.0 | yes: `libvkscpcjson.a`, `vkscpcinfo`, `vkscpcctool`; JSON-gen layer **no** |
| VulkanSC-Emulation (`main`) | 948bd4bfd752 | 2026-12-01 | Apache-2.0 | yes: ICD `libvksconvk.so` + PCC `pcconvk`, no WSI |
| VulkanSC-Tools (`sc_main`) | 4c528341ee77 | 2026-11-17 | Apache-2.0 | `vulkanscinfo` only; cube, devsim, mock ICD **no** |
| VulkanSC-ValidationLayers (`sc_main`) | 9df0b1b1b064 | 2026-12-03 | Apache-2.0 (+MIT, BSD-2, BSL-1.0) | yes: `libVkSCLayer_khronos_validation.so` |
| VulkanSC-SDK (`main`) | b4d329c1bd28 | 2026-09-08 | Apache-2.0 | read only (packaging and docs) |
| SPIRV-Headers | fef168c54ed2 | 2026-10-28 | MIT (Khronos) | yes |
| SPIRV-Tools | 28f99f74a2a9 | 2026-10-27 | Apache-2.0 | yes, with executables (`spirv-val`, `spirv-dis`, ...) |
| glslang | e1b562a8bed2 | 2026-09-11 | BSD-3/BSD-2/MIT/Apache mix (see its LICENSE.txt) | yes, `glslangValidator`, no HLSL, no optimizer |
| OpenXR-SDK (sparse: `src/external/jsoncpp`) | 24a1f2b92d21 | 2026-10-16 | jsoncpp: MIT / public domain | jsoncpp 1.9.6 static lib |
| KTX-Software (sparse: `external/cxxopts`) | 8a7324de7d57 | 2026-12-02 | cxxopts: MIT | header only (cxxopts 3.1.1) |

Related repositories that were not used: VulkanSC-Docs, VulkanSC-Registry, and VulkanTools-ForSC (last pushed
2025-08). The Vulkan SC CTS (VK-GL-CTS) was not built.

Pipeline cache tooling:
- **`pcconvk`**: the emulation PCC. It turns pipeline JSON + SPIR-V into a cache binary.
- **`vkscpcinfo`**: dumps a cache. Example: `vkscpcinfo -d build/hello/pipeline_cache.bin`.
- **`vkscpcctool`**: the pcutil cache tool.
- The pipeline JSON schema is `src/VulkanSC-pcutil/json/vksc_pipeline_schema.json`.

### Toolchain on the trial machine
- cmake 4.2 and ninja 1.13.2.
- The default `c++`/`cc` is clang 22.1.2. gcc 16 (experimental) is also installed.
- git.
- Two Pythons:
  - the default `python3` on `PATH` had neither `pyparsing` nor `jsonschema`;
  - `/usr/bin/python3` 3.14 had `pyparsing` 3.3.2 but not `jsonschema`.
  - The headers generator needs pyparsing, so the build passes `-DPython3_EXECUTABLE=$PYTHON3` (default
    `/usr/bin/python3`). jsonschema is only needed for optional code generation.
- No glslang, SPIRV-Tools, jsoncpp-dev or X11/xcb/wayland dev headers were installed. glslang and SPIRV-Tools
  were built from Khronos source.
- naga 31.0.1 (`cargo install naga-cli@31.0.1 --locked`); `run.sh` takes it from `NAGA_BIN`, default `naga` on `PATH`.

### Dependencies that are not on KhronosGroup, and how they were handled
The Khronos `update_deps.py` would clone several of these from other GitHub organisations. That is not
allowed here, so `UPDATE_DEPS=OFF` everywhere, and:

| Dependency | Needed by | Resolution |
|---|---|---|
| jsoncpp 1.9.6 (open-source-parsers) | emulation, pcutil, VVL, tools | Built from the copy **vendored inside KhronosGroup/OpenXR-SDK**. Same version as known_good. |
| cxxopts 3.2.1 / 3.3.1 (jarro2783) | `pcconvk`, `vkscpcctool` | Used the **3.1.1 header vendored in KhronosGroup/KTX-Software**, with a 4-line CMake config (`shims/cxxopts`). It compiles and works. |
| valijson (tristanpenman) | emulation and pcutil CMake (`find_package`), devsim layer | Emulation and pcutil link it but never include it, so a stub CMake config is enough (`shims/valijson`). The **devsim layer really uses it, so devsim was not built.** |
| hashlib (Cra3z), MD5 only | pcjson (only for the JSON-gen layer's optional MD5 pipeline-UUID mode) | Own 100-line `hashlib/md5.hpp` (`shims/hashlib`). Checked against the RFC 1321 test vectors. |
| googletest, mimalloc, Detours, magic_enum, robin-hood | tests / Windows / optional | Not needed: tests off, `USE_MIMALLOC=OFF`, `USE_CUSTOM_HASH_MAP=OFF`. |

## Build commands

```bash
cd prototypes/vksc
./fetch_sources.sh          # sources into $VKSC_WORK/src
J=8 ./build_stack.sh        # headers spvheaders spvtools glslang jsoncpp utils loader pcutil emulation tools vvl
```

`build_stack.sh` runs this for each component (logs go to `build/logs/<name>.{configure,build,install}.log`):

```
cmake -S src/<repo> -B build/<name> -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX=$PWD/install -DCMAKE_PREFIX_PATH=$PWD/install -DCMAKE_INSTALL_LIBDIR=lib \
      -DPython3_EXECUTABLE=/usr/bin/python3 \
      -Dvalijson_DIR=$PWD/shims/valijson -Dhashlib_DIR=$PWD/shims/hashlib -Dcxxopts_DIR=$PWD/shims/cxxopts \
      <component options>
cmake --build build/<name> -j 8 && cmake --install build/<name>
```

Component options:

| Component | Options |
|---|---|
| headers | `-DGEN_VULKANSC_COMBINED=ON -DVULKAN_HEADERS_ENABLE_TESTS=OFF` (all SC repos expect the combined `vulkan/vulkan.h`) |
| spvheaders | `-DSPIRV_HEADERS_ENABLE_TESTS=OFF` |
| spvtools | `-DSPIRV-Headers_SOURCE_DIR=src/SPIRV-Headers -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF` |
| glslang | `-DENABLE_OPT=OFF -DGLSLANG_TESTS=OFF -DENABLE_HLSL=OFF` |
| jsoncpp | `-DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON -DBUILD_OBJECT_LIBS=OFF -DJSONCPP_WITH_TESTS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON` |
| utils | `-DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF` |
| loader | `-DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF -DBUILD_WSI_{XCB,XLIB,XLIB_XRANDR,WAYLAND}_SUPPORT=OFF` |
| pcutil | `-DBUILD_TESTS=OFF -DBUILD_WERROR=OFF -DBUILD_JSON_GEN_LAYER=OFF -DPCU_ENABLE_INSTALL=ON -DPCJSON_ENABLE_INSTALL=ON` |
| emulation | `-DBUILD_TESTS=OFF -DBUILD_WERROR=OFF -DBUILD_WSI_XCB_SUPPORT=OFF` |
| tools | `-DBUILD_CUBE=OFF -DBUILD_ICD=OFF -DBUILD_VKSC_DEVSIM=OFF -DVULKAN_UTILITY_LIBRARIES_INSTALL_DIR=$PWD/install -DBUILD_WSI_*=OFF` |
| vvl | `-DBUILD_TESTS=OFF -DBUILD_WERROR=OFF -DUSE_MIMALLOC=OFF -DUSE_CUSTOM_HASH_MAP=OFF -DBUILD_WSI_*=OFF` (`-j 8`) |

Wall-clock build times were measured on a heavily loaded machine: load average 100-145, and the shared
agents.slice cgroup was at its memory.high.

| Component | Time |
|---|---|
| headers | 3 s |
| utils | 5 s |
| loader | 3 s |
| SPIRV-Tools | 84 s |
| glslang | 12 s |
| pcutil | 10 s |
| emulation | 8 s |
| tools | 8 s |
| validation layers | 51 s |
| **Whole stack** | **about 3-4 minutes** |

No step came near the memory cap.

## Running

```bash
cd prototypes/vksc
./run.sh                    # GLSL shaders, SC validation layer on
VALIDATION=0 ./run.sh       # without the validation layer
NAGA=1 ./run.sh             # compute shader from WGSL via naga
NAGA=1 NAGA_GFX=1 NAGA_FLAGS=--keep-coordinate-space ./run.sh   # all three shaders from WGSL via naga
NAGA=1 NAGA_COMPUTE=fill_atomic.wgsl ./run.sh                  # SC-rule violation demo (atomics)
. ./env.sh && vulkanscinfo --summary
```

`run.sh` does these steps:
1. glslang (or naga) compiles the shaders into `build/hello/pc/*.spv`.
2. It copies the pipeline JSON next to them.
3. `pcconvk` writes `pipeline_cache.bin` and a C hex array, `pipeline_cache.h`.
4. `cc -std=c11 -Wall -Wextra -Werror -pedantic` builds `hello_sc.c` against the **pure SC header**
   (`src/VulkanSC-Headers/include/vulkan/vulkan_sc.h`, so non-SC entry points do not compile) and links
   `libvulkansc`.
5. It runs the program and converts the PPM to `hello_sc.png`.

### Output (logs/run_glslang_validation.log)

```
compute shader: glslang from fill.comp
graphics shaders: glslang from tri.vert, tri.frag
validation layer: VK_LAYER_KHRONOS_validation (Vulkan SC)
[debug-utils WARN] Layer "VK_LAYER_KHRONOS_validation" forced enabled due to env var 'VK_LOADER_LAYERS_ENABLE'
[debug-utils WARN] Layer "VK_LAYER_MESA_anti_lag" forced disabled because name matches filter of env var 'VK_LOADER_LAYERS_DISABLE'.
[debug-utils WARN] Layer "VK_LAYER_MESA_device_select" forced disabled because name matches filter of env var 'VK_LOADER_LAYERS_DISABLE'.
physical device: llvmpipe (LLVM 22.1.2, 256 bits) (driver api 1.0.22)
sc properties: maxRenderPassSubpasses=1 maxCommandBufferSize=268435456 recyclePipelineMemory=1
pipeline pool entry sizes from cache: compute=880 graphics=2156
command buffer memory: 268 bytes (pool reserved 1048576)
compute: 4096/4096 words match, data[0..3] = a5a5a5a5 3b92dc14 99cb56c7 7f03c8b6
graphics: pixel(0,0)=0,0,64 center=128,128,64
wrote $VKSC_WORK/build/hello/hello_sc.ppm
vkGetFaultData: result=0 faults=0 unrecorded=0
validation errors: 0
PASS
timing: shaders 0.26s, pipeline cache 0.01s, C compile 0.14s, run 0.05s, total 0.46s
```

The "forced disabled" lines come from the inner Vulkan loader. The emulation ICD turns off implicit Vulkan
layers (`~implicit~`), and the debug-utils messenger relays those notices. They are harmless.

![hello_sc](hello_sc.png)

## What hello_sc.c does (Vulkan SC rules followed)

It is C11 with static storage only: no `malloc`, fixed arrays for devices, queue families and faults.

- **`VkDeviceObjectReservationCreateInfo` with exact counts:**

  | Object | Count |
  |---|---|
  | buffers | 2 |
  | images | 1 |
  | image views | 1 |
  | device memories | 3 |
  | descriptor-set layouts | 1 |
  | descriptor-set layout bindings | 1 |
  | descriptor-set layout binding limit | 1 |
  | pipeline layouts | 2 |
  | render passes | 1 |
  | subpass descriptions | 1 |
  | attachment descriptions | 1 |
  | framebuffers | 1 |
  | descriptor pools | 1 |
  | descriptor sets | 1 |
  | command pools | 1 |
  | command buffers | 1 |
  | fences | 1 |
  | pipeline caches | 1 |
  | compute pipelines | 1 |
  | graphics pipelines | 1 |
  | max image view mip levels | 1 |
  | max image view array layers | 1 |

  It also passes `VkPhysicalDeviceVulkanSC10Features` (atomics off).
- **Pipeline pool sizes** are not guessed. At start-up the program parses the embedded cache header
  (`VkPipelineCacheHeaderVersionSafetyCriticalOne` and `VkPipelineCacheSafetyCriticalIndexEntry`). It uses each
  pipeline's `pipelineMemorySize` (880 and 2156 bytes) as `poolEntrySize`.
- **Offline pipelines:**
  - The cache is created with `READ_ONLY | USE_APPLICATION_STORAGE` from the embedded bytes.
  - Pipelines are created with `VkPipelineOfflineCreateInfo` (16-byte ID, `APPLICATION_UUID_EXACT_MATCH`).
  - The shader stages use `module = VK_NULL_HANDLE` (there is no `vkCreateShaderModule` in SC).
- **The command pool** takes `VkCommandPoolMemoryReservationCreateInfo`. The program prints
  `vkGetCommandPoolMemoryConsumption` (268 bytes used).
- **`vkGetFaultData`** is called once at the end with `GET_AND_CLEAR_ALL_FAULTS`.
- **Teardown** follows SC: there is no `vkFreeMemory`, `vkDestroyCommandPool` or `vkDestroyDescriptorPool` in
  SC, so those resources die with the device.
- **Exit status:** the program exits non-zero on any validation error, a pattern mismatch, or bad pixels.

Checks I ran against the stack:
- **SC validation catches SC-only rules.** My first version set `basePipelineIndex = -1`, which is the plain
  Vulkan idiom. The SC layer rejected it:
  `vkCreateComputePipelines(): pCreateInfos[0].basePipelineIndex (4294967295) is not zero. ... VUID-VkComputePipelineCreateInfo-basePipelineIndex-05025`
  (and the same for graphics).
- **Under-reservation is caught.** With `bufferRequestCount = 1`:
  - The validation layer reports `VUID-vkCreateBuffer-device-05068`.
  - The emulation ICD itself, without validation, reports "Ran out of the reserved number of VkBuffer objects",
    and `vkCreateBuffer` returns -1000011001.
- **Over-reservation is accepted silently.** With counts of 50 the run still passes. "Exact" counts are
  self-discipline, not enforced.

## The offline pipeline workflow in practice

1. Write the shader (GLSL, or WGSL via naga), then compile it to SPIR-V for a Vulkan 1.2 target.
2. Write a **pipeline JSON** per pipeline. It is a JSON image of the create-info structs:
   - descriptor-set layouts, pipeline layout and render pass (graphics),
   - the full `VkGraphicsPipelineCreateInfo` / `VkComputePipelineCreateInfo` state,
   - `ShaderFileNames` mapping each stage to a `.spv`,
   - `PipelineUUID`.

   In this trial that is 57 lines for the compute pipeline and 186 for the graphics pipeline.
3. `pcconvk --path <dir> --out cache.bin`, and `-x` to emit a C array.
   - The emulation PCC validates the SPIR-V with spirv-val (Vulkan 1.2 env) and applies specialisation
     constants.
   - It only *embeds* JSON + SPIR-V: the cache is "device independent", and there is no GPU code generation.
   - A real SC driver ships a vendor PCC that consumes the same JSON+SPIR-V and emits device binaries. The SDK's
     CMake package abstracts this as `add_vksc_pipeline_cache(...)` with `-DVulkanSC_PCC="Emulation - Portable"`.
4. At runtime the application still builds the full create-info structs in C, identical in substance to the
   JSON. The emulation ICD looks up the SPIR-V by UUID, creates the real Vulkan shader modules, and calls
   `vkCreate*Pipelines` on lavapipe with the application's create info.
   - Nothing checks that the C struct and the JSON agree, beyond what the validation layer inspects with the
     debug info.
   - Keeping the two in sync by hand is the main friction point.
5. Khronos's intended alternative for step 2 is to run a plain-Vulkan build of the app under
   `VK_LAYER_KHRONOS_json_gen` (in VulkanSC-pcutil), which dumps the JSON + SPIR-V. I did not build it: it needs
   the regular (non-SC) Vulkan-Headers/Loader from KhronosGroup as well, and a plain-Vulkan code path in the app.

## naga / WGSL findings (step 5)

- **Output format.** naga 31.0.1 SPIR-V for `fill.wgsl` is SPIR-V **1.0** with only:
  - `OpCapability Shader`,
  - `OpExtension "SPV_KHR_storage_buffer_storage_class"`,
  - `OpMemoryModel Logical GLSL450`.
- **Validation.** `spirv-val --target-env vulkan1.0|vulkan1.2|vulkan1.3` all pass.
  - SPIRV-Tools has **no `vulkansc` target env**.
  - The SC tools use `SPV_ENV_VULKAN_1_2`: pcconvk's `target_env`, the emulation's `GetSpirvEnvironment()`,
    and `PickSpirvEnv(api_version)` in the SC validation layer.
  - On top of that, the layer runs its stateless SPIR-V checks against the enabled SC features when the pipeline
    is created from the cache's debug info.
- **naga compute shader:** `pcconvk` and the SC validation layer accept it. The program produces the same 4096
  words: `logs/run_naga_compute_and_gfx.log`, PASS, 0 validation errors. naga's module is smaller: 652 vs
  880 bytes of pool entry.
- **naga vertex and fragment shaders:** also accepted and PASS.
  - By default naga flips Y for SPIR-V output, so the image comes out upside down (`naga_flipped_y.png`).
  - With `--keep-coordinate-space` the PNG is **byte-identical** to the GLSL one
    (`logs/run_naga_keep_coordinate_space.log`).
- **Atomics are rejected.** A WGSL shader using `atomicStore`/`atomicAdd` (`OpAtomicStore`, `OpAtomicIAdd`) is
  flagged by the SC layer:
  `contains pipeline identifier {53434845-...} with SPIR-V module data for stage index entry 0 that is using atomic instructions, but shaderAtomicInstructions was not enabled. ... [SCID-1] VUID-RuntimeSpirv-OpAtomic-05091`
  (`logs/run_naga_atomic.log`).
  - This is the SC-specific SPIR-V rule that bites first.
  - WGSL `atomic<T>` needs `VkPhysicalDeviceVulkanSC10Features::shaderAtomicInstructions`. The emulation
    reports it as supported, but real SC devices may not.
  - The emulation ran the shader anyway: validation reports, it does not block.
- **Other SC SPIR-V checks.** The SC layer otherwise applies the usual Vulkan runtime-SPIR-V checks:
  capability-vs-feature rules (e.g. Int64/Float64/Float16 only with the matching feature), subgroup, float
  controls, image formats, and so on. Plain WGSL rarely emits those beyond `Shader`.
- **Unverified for naga:** debug info from `-g`, `OpArrayLength` rules, and the Vulkan memory model.

## What did not work or was not built, and why

| Item | Status / exact reason |
|---|---|
| WSI (XCB/Xlib/Wayland) in loader, emulation and tools | Off. No `xcb.pc`, `x11.pc` or `wayland-client.pc` (dev packages absent). On-screen output through the emulation's `VK_KHR_display` would need root to install `libxcb1-dev` (and `libx11-dev`, `libwayland-dev` for the other WSIs). Offscreen rendering does not need them. |
| `vksccube` demo | Not built (needs WSI, see above). |
| devsim layer (VulkanSC-Tools) | Fails without real valijson: `profiles_json.cpp:23:10: fatal error: 'valijson/adapters/jsoncpp_adapter.hpp' file not found`. valijson is only on tristanpenman's GitHub, so it is not allowed here. |
| JSON-gen layer (pcutil) | Not built. It needs the non-SC Vulkan-Headers, Loader and Tools from KhronosGroup. That is feasible as a follow-up. |
| Unit tests / CTS | Not built (googletest is not on KhronosGroup; CTS out of scope). |
| First headers build | `ModuleNotFoundError: No module named 'pyparsing'` with `~/bin/python3`. Fixed by using `/usr/bin/python3`. |
| First utils build | `'vulkan/vulkan.h' file not found`. The SC stack needs `-DGEN_VULKANSC_COMBINED=ON` headers. Fixed. |
| First tools configure | `Imported target "Vulkan::LayerSettings" includes non-existent path "/include/vulkan"`. Fixed with `-DVULKAN_UTILITY_LIBRARIES_INSTALL_DIR`. |
| cxxopts from KTX | Its trimmed copy lacks `packaging/cxxopts-config.cmake.in`. Replaced by `shims/cxxopts`. |

## Safety: how lavapipe is enforced

The task rule was "set `VK_ICD_FILENAMES`/`VK_DRIVER_FILES` to lvp_icd.json for the underlying driver". With the
emulation stack, the literal reading would be unsafe:
- Two loaders are in play: the Vulkan SC loader (`libvulkansc`) and the regular Vulkan loader (`libvulkan`).
  Both read the same variable names.
- The emulation ICD (`icd/icd_env_helper.cpp`) **unsets** every `VK_*` loader variable before it calls the
  regular Vulkan loader.
- It then substitutes only the `VKSC_EMU_`-prefixed ones.
- So `VK_ICD_FILENAMES=lvp` alone would leave the inner loader free to enumerate every system ICD, including
  radeon.

`env.sh` therefore sets:
- the **underlying** Vulkan driver: `VKSC_EMU_VK_DRIVER_FILES` and `VKSC_EMU_VK_ICD_FILENAMES`, both
  `/usr/share/vulkan/icd.d/lvp_icd.json`;
- the **SC loader**: `VK_DRIVER_FILES` and `VK_ICD_FILENAMES`, both `install/share/vulkansc/icd.d/vksconvk.json`,
  so the emulation ICD is the only SC driver.

Two outputs confirm that only lavapipe was reached:
- `vulkanscinfo --summary` shows exactly one device: `llvmpipe (LLVM 22.1.2, 256 bits)`, `driverInfo = Vulkan
  driver: llvmpipe (Mesa 26.2.4...)`, `deviceType = CPU`.
- `hello_sc` refuses to run unless the name contains `llvmpipe`.

## Is this usable as the dev loop for a UI library?

**Iteration speed is a non-issue.** Measured: `run.sh` takes about 0.5 s per edit-build-run:

| Step | Time |
|---|---|
| glslang, 3 shaders | 0.26 s |
| pcconvk | 0.01 s |
| cc | 0.14 s |
| run, validation on | 0.05-0.10 s |

lavapipe renders 256x256 instantly, so a UI test suite rendering hundreds of small frames offscreen with pixel
checks would take seconds. Rebuilding the whole stack from scratch takes about 3-4 minutes and is only needed
when bumping Khronos versions.

**The real costs are structural:**

1. **The pipeline description is duplicated.** Each pipeline exists twice, as a C create-info and as JSON, kept
   in sync by hand. A UI library has a small, fixed set of pipelines (solid fill, textured quad, glyphs,
   gradients, blur), so this is manageable. Even so, the right move is to describe each pipeline once in a
   table and generate both the JSON and the C initialisers, or to use the json_gen layer from a plain-Vulkan
   build. Estimate: 1-2 days for the generator.
2. **Everything is allocated up front.**
   - There is no `vkFreeMemory` or pool destruction.
   - Every object count is fixed at device creation.
   - Command-pool memory is reserved.

   This matches a static-arrays C design well, but it means a resource budget (max textures, glyph atlas pages,
   framebuffers) must be designed in. Window resize needs headroom reserved for re-created framebuffers and
   image views.
3. **The emulation is permissive in places.**
   - It accepts over-reservation.
   - It runs shaders even when the SC layer flags them.
   - It reports features (e.g. atomics) that a certified SC GPU may lack.
   - Its PCC does no device compilation.

   CI must therefore treat **any SC validation error as a failure** (hello_sc does) and should simulate a
   conservative device profile. The devsim layer would help here, but needs valijson.
4. **Shaders.** WGSL via naga works for simple shaders if `--keep-coordinate-space` is used and atomics are
   avoided. Real validation against a vendor PCC is only possible with vendor SDKs.
5. **On-screen output is blocked by missing X11 dev headers.**
   - Offscreen (render, read back, PNG) needs nothing more and is the better fit for automated UI tests.
   - Seeing frames live through the emulated `VK_KHR_display` requires installing `libxcb1-dev` with root.

**Verdict:** feasible. The toolchain is open, builds in minutes, runs safely on the CPU, and has a sub-second
loop. Expect about a week to turn `hello_sc` into a reusable harness:
- a pipeline table that generates both the JSON and the C;
- a resource budget;
- a PNG golden-image compare;
- a validation-must-be-silent CI gate.
