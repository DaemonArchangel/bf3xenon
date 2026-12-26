"""Audit the original static link experiment; never execute the ELF."""
import argparse
import re

from audit_arch_object import MACHINES, readelf


def audit(path, machine, workload=False):
    elfclass, endian, label = MACHINES[machine]
    header = readelf(path, "-h")
    fields = dict(line.strip().split(":", 1) for line in header.splitlines()
                  if ":" in line)
    assert fields["Class"].strip() == elfclass
    assert endian in fields["Data"]
    assert fields["Machine"].strip() == label
    assert fields["Type"].strip().startswith("EXEC ")
    entry = int(fields["Entry point address"], 16)
    segments = readelf(path, "-lW")
    loads = []
    for line in segments.splitlines():
        parts = line.split()
        if not parts:
            continue
        assert parts[0] not in ("INTERP", "DYNAMIC", "TLS")
        if parts[0] == "LOAD":
            _, off, va, pa, filesz, memsz, *flags, align = parts
            assert flags == ["R", "E"], flags
            assert int(filesz, 16) == int(memsz, 16) > 0
            loads.append((int(va, 16), int(filesz, 16)))
    assert len(loads) == 1
    start, size = loads[0]
    assert start <= entry < start + size
    sections = readelf(path, "-SW")
    # Reject writable allocated sections even if the linker script accidentally
    # assigned them to the read-only segment. Readelf's Flag column is stable.
    for line in sections.splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+[0-9a-f]+\s+[0-9a-f]+\s+[0-9a-f]+\s+[0-9a-f]+\s+([A-Z]+)\s", line)
        if m:
            name, flags = m.groups()
            assert not ("A" in flags and "W" in flags), f"Writable allocated section {name}"
    symbols = readelf(path, "-Ws")
    functions = {}
    for line in symbols.splitlines():
        if not re.match(r"\s*\d+:", line):
            continue
        parts = line.split(maxsplit=7)
        if len(parts) != 8:
            continue
        _, value, size, kind, binding, _, index, name = parts
        assert index != "UND", f"Unresolved named symbol {name}"
        if kind == "FUNC" and binding == "GLOBAL":
            functions[name] = (int(value, 16), int(size))
    if workload:
        names = {"bx_workload_entry", "bx_workload_probe", "bx_workload_workspace_size",
                 "bx_workload_workspace_alignment", "memcpy", "memset"}
        entry_name = "bx_workload_entry"
    else:
        names = {"bx_probe_entry", "bx_arch_probe", "bx_arch_atomic_roundtrip"}
        entry_name = "bx_probe_entry"
    assert names <= functions.keys(), names-functions.keys()
    assert functions[entry_name][0] == entry
    for addr, length in functions.values():
        assert length > 0 and start <= addr and addr + length <= start + loads[0][1]
    relocs = readelf(path, "-rW")
    dynamic = readelf(path, "-d")
    assert "There are no relocations in this file." in relocs
    assert "There is no dynamic section in this file." in dynamic
    print(header, segments, sections, symbols, relocs, dynamic, sep="\n")
    print(f"PASS: {machine} static callable entry at {entry:#x}, "
          "one RX load segment, no dynamic sections or unresolved symbols")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("elf")
    parser.add_argument("machine", choices=("x86_64", "ppc32"))
    parser.add_argument("--workload", action="store_true")
    args = parser.parse_args()
    audit(args.elf, args.machine, args.workload)
