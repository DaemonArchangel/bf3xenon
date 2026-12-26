"""Audit an original freestanding relocatable object, never a retail image."""
import argparse
import os
import re
import subprocess

MACHINES = {
    "x86_64": ("ELF64", "little endian", "Advanced Micro Devices X86-64"),
    "ppc32": ("ELF32", "big endian", "PowerPC"),
    "ppc64": ("ELF64", "big endian", "PowerPC64"),
}

def readelf(path, option):
    return subprocess.check_output(["readelf", option, path], text=True,
                                   env={**os.environ, "LC_ALL": "C"})

def audit(path, machine):
    elfclass, endian, label = MACHINES[machine]
    header = readelf(path, "-h")
    fields = dict(line.strip().split(":", 1) for line in header.splitlines()
                  if ":" in line)
    assert fields["Class"].strip() == elfclass
    assert endian in fields["Data"]
    assert fields["Machine"].strip() == label
    assert fields["Type"].strip().startswith("REL "), fields["Type"]
    symbols = readelf(path, "-Ws")
    exports = []
    unresolved = []
    for line in symbols.splitlines():
        if not re.match(r"\s*\d+:", line):
            continue
        parts = line.split(maxsplit=7)
        if len(parts) != 8:
            continue  # unnamed null symbol
        _, _, _, kind, binding, _, index, name = parts
        if index == "UND" and name:
            # ELFv1 PPC64 uses a linker-provided table-of-contents anchor;
            # do not confuse it with a function/runtime library dependency.
            if machine != "ppc64" or name != ".TOC.":
                unresolved.append(name)
        if kind == "FUNC" and binding == "GLOBAL" and index != "UND":
            exports.append(name)
    assert {"bx_arch_probe", "bx_arch_atomic_roundtrip"} <= set(exports), exports
    assert not unresolved, f"Unresolved external symbols: {unresolved}"
    print(header)
    print(symbols)
    print(readelf(path, "-rW"))
    print(f"PASS: {machine} relocatable object, probe and atomic roundtrip defined, "
          "no unresolved runtime/library symbols")

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("object")
    parser.add_argument("machine", choices=MACHINES)
    args = parser.parse_args()
    audit(args.object, args.machine)
