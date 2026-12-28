"""JUI component packages on the web (docs/packages.md, plan J18): `window_module` links C libraries into one window of the render worker's
shared memory and table; `package_release` content-hashes the package modules and writes the release manifest.

`window_module` compiles its `deps` (c_library targets) for wasm32 through the gate's `to_wasm32` transition, as `c_wasm` does, and links
the archives of exactly those libraries, not of their dependencies, with the gate's freestanding string library through
tools/packages/link.sh. A package library depends on the core (//core/frame, which defines the SDK) so that it links and is graded
natively; in the window module the SDK stays undefined and becomes the package's imports (env.sdk_*, nothing else). The module
imports the memory and the table, and its data and stack lie in the window that catalogs/windows.tsv gives `window`: the link fails
when it leaves its window. `closure = True` links the deps' whole static closure instead: for the core (`window = "core"`), whose
exports must then include every SDK function the packages import. A package names its catalog (`catalog`, catalogs/<name>/catalog.json), which the release reads;
a part of the core that loads late has none (`part = True`).

Every module goes through a second pass of binaryen's wasm-opt before its checks (tools/packages/link.sh). `wasm_opt` is that program, pinned in
tools/packages/wasm_opt.sh; the action loads it itself, so it runs on this machine. `_SECOND_PASS = False` leaves the pass out everywhere.
"""

load("@gate//rules:wasm.bzl", "to_wasm32")
load("@prelude//linking:link_info.bzl", "LinkStrategy", "MergedLinkInfo")

_SECOND_PASS = True

PackageInfo = provider(fields = ["name", "window", "catalog", "wasm"])

_FSL_FLAGS = ["-ffreestanding", "-std=c17", "-O2", "-ftrivial-auto-var-init=zero", "-fstrict-flex-arrays=3"]

def _archives(label, deps):
    archives = []
    for dep in deps:
        outputs = dep[DefaultInfo].default_outputs
        if len(outputs) != 1 or not outputs[0].short_path.endswith(".a"):
            fail("{}: dep {} is not a c_library with one archive".format(label, dep.label))
        archives.append(outputs[0])
    return archives

def _closure(label, deps):
    files = []
    for dep in deps:
        for infos in dep[MergedLinkInfo]._infos[LinkStrategy("static")].traverse():
            if infos.default.pre_flags or infos.default.post_flags:
                fail("{}: dep {} links system libraries; a wasm32 module links none".format(label, dep.label))
            for linkable in infos.default.linkables:
                found = [linkable.archive.artifact] if hasattr(linkable, "archive") else (getattr(linkable, "objects", None) or [])
                files.extend([f for f in found if f not in files])
    return files

def _wasm_opt_impl(ctx):
    out = ctx.actions.declare_output("wasm-opt")
    ctx.actions.run(cmd_args("bash", ctx.attrs._fetch, out.as_output()), category = "wasm_opt_fetch", local_only = True)
    return [DefaultInfo(default_output = out), RunInfo(args = cmd_args(out))]

wasm_opt = rule(
    impl = _wasm_opt_impl,
    attrs = {"_fetch": attrs.source(default = "//tools/packages:wasm_opt.sh")},
)

def _window_module_impl(ctx):
    rt = ctx.actions.declare_output("rt/fsl.o")
    ctx.actions.run(
        cmd_args(ctx.attrs._cc[RunInfo], _FSL_FLAGS, "-c", ctx.attrs._fsl, "-o", rt.as_output()),
        category = "wasm_compile",
        identifier = "fsl.c",
    )
    out = ctx.actions.declare_output(ctx.attrs.window + ".wasm")
    second_pass = {"INTERFACE": ctx.attrs._interface, "OBJCOPY": cmd_args(ctx.attrs._objcopy[RunInfo]), "WASM_OPT": cmd_args(ctx.attrs._wasm_opt[RunInfo])} if _SECOND_PASS else {}
    ctx.actions.run(
        cmd_args(
            "bash",
            ctx.attrs._link,
            ctx.attrs._windows,
            ctx.attrs._checker,
            ctx.attrs.table,
            ctx.attrs.window,
            out.as_output(),
            ",".join(ctx.attrs.exports),
            ctx.attrs._ld[RunInfo],
            "--",
            rt,
            _closure(ctx.label, ctx.attrs.deps) if ctx.attrs.closure else _archives(ctx.label, ctx.attrs.deps),
        ),
        env = {"NAMES": ctx.attrs._names, "NM": cmd_args(ctx.attrs._nm[RunInfo]), "OBJDUMP": cmd_args(ctx.attrs._objdump[RunInfo]), "STACK": ctx.attrs._stack, "UNEXPORTED": ctx.attrs._unexported} | second_pass,
        category = "wasm_window_link",
        identifier = ctx.attrs.window,
    )
    providers = [DefaultInfo(default_output = out)]
    if ctx.attrs.catalog or ctx.attrs.part:
        providers.append(PackageInfo(name = ctx.attrs.window, window = ctx.attrs.window, catalog = ctx.attrs.catalog, wasm = out))
    return providers

window_module = rule(
    impl = _window_module_impl,
    attrs = {
        "catalog": attrs.option(attrs.source(), default = None),
        "closure": attrs.bool(default = False),
        "deps": attrs.list(attrs.transition_dep(cfg = to_wasm32)),
        "exports": attrs.list(attrs.string()),
        "part": attrs.bool(default = False),
        "table": attrs.source(default = "//catalogs:windows.tsv"),
        "window": attrs.string(),
        "_cc": attrs.exec_dep(default = "toolchains//:wasm_cc", providers = [RunInfo]),
        "_checker": attrs.source(default = "//tools/packages:window.awk"),
        "_fsl": attrs.source(default = "toolchains//:wasm_fsl.c"),
        "_interface": attrs.source(default = "//tools/packages:interface.awk"),
        "_ld": attrs.exec_dep(default = "toolchains//:wasm_ld", providers = [RunInfo]),
        "_link": attrs.source(default = "//tools/packages:link.sh"),
        "_names": attrs.source(default = "//catalogs:sdk_short.tsv"),
        "_nm": attrs.exec_dep(default = "toolchains//:llvm-nm", providers = [RunInfo]),
        "_objcopy": attrs.exec_dep(default = "toolchains//:llvm-objcopy", providers = [RunInfo]),
        "_objdump": attrs.exec_dep(default = "toolchains//:llvm-objdump", providers = [RunInfo]),
        "_stack": attrs.source(default = "//tools/packages:stack.awk"),
        "_unexported": attrs.source(default = "//catalogs:unexported.txt"),
        "_wasm_opt": attrs.exec_dep(default = "//tools/packages:wasm_opt", providers = [RunInfo]),
        "_windows": attrs.source(default = "//tools/packages:windows.sh"),
    },
)

def _package_release_impl(ctx):
    out = ctx.actions.declare_output("site", dir = True)
    rows = []
    for dep in ctx.attrs.packages:
        info = dep[PackageInfo]
        rows.extend([info.name, info.catalog or "-", info.wasm])
    ctx.actions.run(
        cmd_args("bash", ctx.attrs._release, ctx.attrs._windows, ctx.attrs._catalog, ctx.attrs.table, ctx.attrs.basic_id, out.as_output(), rows),
        category = "package_release",
    )
    return [DefaultInfo(default_output = out)]

package_release = rule(
    impl = _package_release_impl,
    attrs = {
        "basic_id": attrs.string(),
        "packages": attrs.list(attrs.dep(providers = [PackageInfo])),
        "table": attrs.source(default = "//catalogs:windows.tsv"),
        "_catalog": attrs.source(default = "//tools/packages:catalog.sh"),
        "_release": attrs.source(default = "//tools/packages:release.sh"),
        "_windows": attrs.source(default = "//tools/packages:windows.sh"),
    },
)
