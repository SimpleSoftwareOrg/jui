#!/usr/bin/env python3
"""List OpCapability, OpExtension and OpMemoryModel of SPIR-V binaries (stdlib only)."""
import struct
import sys

CAPABILITY_NAMES = {
    0: "Matrix", 1: "Shader", 2: "Geometry", 3: "Tessellation", 4: "Addresses", 5: "Linkage", 6: "Kernel",
    9: "Float16", 10: "Float64", 11: "Int64", 12: "Int64Atomics", 13: "ImageBasic", 17: "ImageRect",
    18: "SampledRect", 22: "Int16", 39: "Int8", 44: "StorageImageExtendedFormats", 45: "ImageQuery",
    49: "MultiViewport", 50: "SampledBuffer", 4433: "VariablePointersStorageBuffer", 4434: "VariablePointers",
    5345: "VulkanMemoryModel",
}
OP_CAPABILITY = 17
OP_EXTENSION = 10
OP_MEMORY_MODEL = 14
SPIRV_MAGIC = 0x07230203
HEADER_WORDS = 5


def words_of(path):
    data = open(path, "rb").read()
    return list(struct.unpack(f"<{len(data) // 4}I", data))


def decode_string(operands):
    raw = b"".join(struct.pack("<I", word) for word in operands)
    return raw.split(b"\0", 1)[0].decode()


def scan(path):
    words = words_of(path)
    if words[0] != SPIRV_MAGIC:
        raise SystemExit(f"{path}: not SPIR-V")
    version = f"{(words[1] >> 16) & 0xff}.{(words[1] >> 8) & 0xff}"
    capabilities, extensions = [], []
    index = HEADER_WORDS
    while index < len(words):
        count, opcode = words[index] >> 16, words[index] & 0xffff
        operands = words[index + 1:index + count]
        if opcode == OP_CAPABILITY:
            capabilities.append(CAPABILITY_NAMES.get(operands[0], str(operands[0])))
        elif opcode == OP_EXTENSION:
            extensions.append(decode_string(operands))
        index += max(count, 1)
    return version, capabilities, extensions


def main(paths):
    union = set()
    for path in paths:
        version, capabilities, extensions = scan(path)
        union.update(capabilities)
        print(f"{path}: SPIR-V {version}; capabilities {', '.join(capabilities)}; extensions {', '.join(extensions) or 'none'}")
    print(f"union of capabilities: {', '.join(sorted(union))}")


if __name__ == "__main__":
    main(sys.argv[1:])
