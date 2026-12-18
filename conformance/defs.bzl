"""The conformance runner binary, defined only with `-c jui.conformance=1` (conformance/run.sh).

Its case table, generated/cases.c, is written from an a2ui checkout by tools/gen_cases.py and is never committed, so `//...` builds
without it everywhere else. The gate's BUCK reader sees the call as a c_binary with no source of its own; its code is the library //conformance:runner.
"""

load("@gate//rules:c.bzl", "c_binary")

def conformance_binary(name, srcs, deps):
    if read_config("jui", "conformance", "") == "1":
        c_binary(name = name, srcs = srcs + ["generated/cases.c"], deps = deps)
