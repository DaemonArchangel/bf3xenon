"""Bounded static ELF audit for the independent Free60 candidate.

Do not execute either input. This checks file geometry, declared entry and
conversion identity; it does not establish actual console loadability,
runtime safety, licensing or execution provenance.
"""
import argparse
import hashlib
import json
import pathlib
import re
import struct
import subprocess

MAX_FILE = 16 * 1024 * 1024
MAX_MEMORY = 64 * 1024 * 1024
ADDRESS_ADJUST = 0x80000000


def require(condition, message):
    if not condition:
        raise ValueError(message)


def within(offset, size, bound):
    return 0 <= offset <= bound and 0 <= size <= bound - offset


def parse(data, base):
    require(52 <= len(data) <= MAX_FILE, "file length outside bounds")
    require(data[:7] == b"\x7fELF\x01\x02\x01", "expected ELF32 BE version 1")
    (kind, machine, version, entry, phoff, shoff, flags, ehsize, phentsize,
     phnum, shentsize, shnum, shstr) = struct.unpack_from(">HHIIIIIHHHHHH", data, 16)
    require(kind == 2 and machine == 20 and version == 1 and ehsize == 52, "wrong executable ABI")
    require(0 < phnum <= 128 and phentsize == 32 and within(phoff, phnum * 32, len(data)),
            "bad program header table")
    require(0 < shnum <= 4096 and shentsize == 40 and 0 < shstr < shnum and
            within(shoff, shnum * 40, len(data)), "bad section header table")
    loads = []
    for i in range(phnum):
        (ptype, offset, vaddr, paddr, filesz, memsz, pflags, align) = struct.unpack_from(
            ">8I", data, phoff + i * 32)
        require(ptype not in (2, 3), "dynamic/interpreter header")
        require(within(offset, filesz, len(data)), "program contents outside file")
        if ptype != 1:
            continue
        require(filesz <= memsz and memsz > 0 and vaddr >= base and
                within(vaddr - base, memsz, MAX_MEMORY), "load segment extent invalid")
        require(align in (0, 1) or (align & (align-1)) == 0, "bad segment alignment")
        if align > 1:
            require((offset % align) == (vaddr % align), "miscongruent segment")
        loads.append((offset, vaddr, paddr, filesz, memsz, pflags, align))
    require(loads and sum(l[4] for l in loads) <= MAX_MEMORY, "load memory budget")
    require(any(v <= entry < v+fs and fl & 1 for _,v,_,fs,_,fl,_ in loads),
            "entry not in file-backed executable segment")
    require(entry % 4 == 0, "unaligned entry")
    sections = [struct.unpack_from(">10I", data, shoff+i*40) for i in range(shnum)]
    _, stype, _, _, stoffset, stsize, *_ = sections[shstr]
    require(stype == 3 and within(stoffset, stsize, len(data)), "bad section names")
    names = data[stoffset:stoffset+stsize]
    allocated = {}
    for nameoff, typ, sflags, addr, offset, size, _, _, align, _ in sections:
        require(nameoff < len(names), "section name out of bounds")
        end = names.find(b"\0", nameoff)
        require(end >= 0, "unterminated section name")
        if typ != 8:
            require(within(offset, size, len(data)), "section contents outside file")
        if not (sflags & 2) or not size:
            continue
        name = names[nameoff:end].decode("ascii")
        require(name and name not in allocated, "duplicate allocated section")
        require(typ not in (4, 6, 9, 11) and not sflags & 0x400,
                "dynamic, relocation or TLS allocated section")
        require(addr >= base and within(addr-base, size, MAX_MEMORY), "section extent invalid")
        require(any(v <= addr and addr+size <= v+ms and
                    (typ == 8 or (v <= addr and addr+size <= v+fs and offset == off+addr-v))
                    for off,v,_,fs,ms,_,_ in loads), "allocated section outside load")
        digest = None if typ == 8 else hashlib.sha256(data[offset:offset+size]).hexdigest()
        allocated[name] = {"relative_address": addr-base, "bytes": size,
                           "nobits": typ == 8, "flags": sflags, "sha256": digest}
    require(any(s["flags"] & 4 and s["relative_address"] <= entry-base <
                s["relative_address"] + s["bytes"] and not s["nobits"]
                for s in allocated.values()), "entry not in allocated code section")
    return {"entry": entry, "entry_relative": entry-base, "flags": flags,
            "segments": len(loads), "load_memory_bytes": sum(l[4] for l in loads),
            "rwx_segments": sum((l[5] & 7) == 7 for l in loads),
            "sections": allocated, "sha256": hashlib.sha256(data).hexdigest()}


def compare(linked, converted):
    a, b = parse(linked, ADDRESS_ADJUST), parse(converted, 0)
    require(a["entry_relative"] == b["entry_relative"], "entry conversion mismatch")
    require(a["sections"] == b["sections"], "allocated section conversion mismatch")
    return {"linked": a, "converted": b, "scope": "static candidate only; never executed"}


def verify_symbols(path, entry):
    result = subprocess.run(["readelf", "-Ws", str(path)], check=True, text=True,
                            stdout=subprocess.PIPE, timeout=15)
    symbols, undefined = {}, []
    for row in result.stdout.splitlines():
        if not re.match(r"\s*\d+:", row):
            continue
        parts = row.split(maxsplit=7)
        if len(parts) != 8:
            continue
        _, value, _, kind, bind, _, ndx, name = parts
        if ndx == "UND":
            if bind != "WEAK":
                undefined.append(name)
        else:
            symbols[name] = int(value, 16)
    require(not undefined, "non-weak unresolved symbol")
    require(symbols.get("_start") == entry, "CRT _start/entry mismatch")
    for name in ("main", "bx_probe_entry", "bx_workload_entry"):
        require(name in symbols, f"missing required symbol {name}")
    for fragment in ("standalone3run", "RouteFollower7advance", "motion_probe3run", "motion_probe15encode_controls", "MatchAdapter7advance", "MotionBridge7advance", "MotionBridge15project_control", "MotionBridge13claim_control", "MotionBridge13select_target", "MotionBridge18project_perception", "MotionBridge16claim_perception", "GoalPool4step"):
        require(any(fragment in name for name in symbols), f"missing {fragment}")


def load(path):
    with path.open("rb") as f:
        return f.read(MAX_FILE+1)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("linked", type=pathlib.Path)
    p.add_argument("converted", type=pathlib.Path)
    args = p.parse_args()
    try:
        result = compare(load(args.linked), load(args.converted))
        verify_symbols(args.linked, result["linked"]["entry"])
        print(json.dumps(result, sort_keys=True, indent=2))
        print("PASS: static original native candidate, entry and allocated bytes preserved")
    except (OSError, ValueError, subprocess.SubprocessError, struct.error) as e:
        p.exit(1, f"FAIL: {e}\n")


if __name__ == "__main__":
    main()
