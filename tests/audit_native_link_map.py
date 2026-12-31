"""Read-only correlation of a GNU link map with the passed native ELF audit.

Distinguishes archive members selected during link from those with nonzero
bytes in audited allocated output sections. This is dependency-review evidence,
not proof of license compliance, reachability, safe startup or launchability.
"""
import argparse
from collections import defaultdict
import hashlib
import json
import pathlib
import re

from audit_native_candidate import ADDRESS_ADJUST, MAX_FILE, MAX_MEMORY, require

INCLUDED = "Archive member included to satisfy reference by file (symbol)"
DISCARDED = "Discarded input sections"
MEMORY_MAP = "Linker script and memory map"
PASS = "PASS: static original native candidate, entry and allocated bytes preserved"
MEMBER = re.compile(r"([^\s()]+\.a)\(([^\s()]+\.o)\)")
OBJECT = re.compile(r"[^\s()]+\.o")
ARCHIVE = re.compile(r"[^\s()]+\.a")
HEX = r"0x[0-9a-fA-F]{1,8}"
SECTION = re.compile(rf"(\.[^\s]+)(?:\s+({HEX})\s+({HEX}))?\s*")
EXTENT = re.compile(rf"\s+({HEX})\s+({HEX})\s*")
CONTRIBUTION = re.compile(rf"\s+(?:\S+\s+)?({HEX})\s+({HEX})\s+(\S+)\s*")
MAX_AUDIT = 1024 * 1024
MAX_ROWS = 200000
MAX_LINE = 4096


def read_bounded(path, limit):
    with pathlib.Path(path).open("rb") as f:
        data = f.read(limit + 1)
    require(0 < len(data) <= limit, "text file size outside bounds")
    require(b"\0" not in data, "NUL in text")
    return data


def unique_object(pairs):
    value = {}
    for key, item in pairs:
        require(key not in value, "duplicate JSON key in ELF receipt")
        value[key] = item
    return value


def elf_ranges(audit):
    require(0 < len(audit) <= MAX_AUDIT, "ELF audit size outside bounds")
    result, end = json.JSONDecoder(object_pairs_hook=unique_object).raw_decode(audit)
    require(audit[end:].strip() == PASS, "ELF audit did not pass")
    require(isinstance(result, dict) and isinstance(result.get("linked"), dict) and
            isinstance(result.get("converted"), dict), "missing ELF pair")
    linked, converted = result["linked"], result["converted"]
    sections = linked.get("sections")
    require(isinstance(sections, dict) and 0 < len(sections) <= 4096 and
            sections == converted.get("sections"), "invalid allocated sections")
    ranges = {}
    for name, value in sections.items():
        require(isinstance(name, str) and re.fullmatch(r"\.[\w.+-]+", name) and
                isinstance(value, dict), "invalid section record")
        relative, size, flags = (value.get(k) for k in ("relative_address", "bytes", "flags"))
        require(type(relative) is int and type(size) is int and type(flags) is int and
                0 <= flags <= 0xffffffff and flags & 2 and 0 <= relative < MAX_MEMORY and
                0 < size <= MAX_MEMORY-relative, "invalid allocated section extent")
        ranges[name] = (ADDRESS_ADJUST + relative, size)
    ordered = sorted(ranges.values())
    require(all(a+size <= b for (a,size),(b,_) in zip(ordered, ordered[1:])),
            "overlapping ELF allocated sections")
    return ranges


def analyze(map_text, audit_text):
    require(0 < len(map_text) <= MAX_FILE, "link map size outside bounds")
    rows = map_text.splitlines()
    require(0 < len(rows) <= MAX_ROWS and all(len(l) <= MAX_LINE for l in rows),
            "link map row bounds")
    markers = [rows.index(tag) if rows.count(tag) == 1 else -1
               for tag in (INCLUDED, DISCARDED, MEMORY_MAP)]
    first, discarded, memory = markers
    require(first == 0 and first < discarded < memory, "unrecognized GNU map boundaries")
    ranges = elf_ranges(audit_text)
    selected = defaultdict(set)
    for row in rows[first+1:discarded]:
        # Archive selection starts at column zero; indented rows explain
        # references, and do not assert member selection.
        if row and not row[0].isspace() and ".a(" in row:
            match = MEMBER.fullmatch(row.rstrip())
            require(match, "malformed archive selection record")
            archive, member = match.groups()
            require(member not in selected[archive], "duplicate selected archive member")
            selected[archive].add(member)
    require(selected, "no selected archive members")
    archive_loads, object_loads = set(), set()
    payload = defaultdict(lambda: defaultdict(int))
    claimed = defaultdict(list)
    observed_sections = set()
    current = None
    for i in range(memory+1,len(rows)):
        row = rows[i]
        if row.startswith("LOAD "):
            path = row[5:].strip()
            if ARCHIVE.fullmatch(path):
                archive_loads.add(path)
            elif OBJECT.fullmatch(path):
                object_loads.add(path)
            else:
                raise ValueError("unrecognized linker LOAD input")
            continue
        if row.startswith("."):
            header = SECTION.fullmatch(row)
            require(header, "unrecognized output section header")
            current, address, size = header.groups()
            if current in ranges:
                require(current not in observed_sections, "duplicate allocated output section")
                if address is None:
                    require(i+1 < len(rows), "missing wrapped section extent")
                    extent = EXTENT.fullmatch(rows[i+1])
                    require(extent, "missing wrapped section extent")
                    address, size = extent.groups()
                require((int(address,16),int(size,16)) == ranges[current],
                        "map/ELF allocated section extent mismatch")
                observed_sections.add(current)
            continue
        match = CONTRIBUTION.fullmatch(row)
        if not match:
            require(current not in ranges or ".a(" not in row,
                    "unrecognized allocated archive contribution")
            continue
        address, size, source = match.groups()
        member = MEMBER.fullmatch(source)
        direct = OBJECT.fullmatch(source)
        if not member and not direct:
            require(current not in ranges or ".a(" not in row,
                    "malformed allocated archive contribution")
            continue
        address, size = int(address,16), int(size,16)
        if current not in ranges:
            # Nonallocated debug and zero-length sections are not evidence
            # of bytes surviving conversion into the load image.
            require(not size or not any(base <= address < base+length
                                        for base,length in ranges.values()),
                    "contribution inside ELF extent without matching output section")
            continue
        if member:
            archive, name = member.groups()
            require(name in selected.get(archive,()), "unselected archive member in output")
        else:
            require(source in object_loads, "unlisted direct object in output")
        base, length = ranges[current]
        require(base <= address <= base+length and size <= base+length-address,
                "input contribution outside allocated output extent")
        if size:
            payload[source][current] += size
            claimed[current].append((address,address+size))
    require(observed_sections == ranges.keys(), "missing allocated output section")
    require(selected.keys() <= archive_loads, "selected archive not loaded")
    for name, intervals in claimed.items():
        intervals.sort()
        require(all(a[1] <= b[0] for a,b in zip(intervals,intervals[1:])),
                f"overlapping input contributions in {name}")

    archives = {}
    for archive in sorted(archive_loads):
        members = sorted(selected.get(archive,()))
        retained = {m: dict(payload[f"{archive}({m})"])
                    for m in members if f"{archive}({m})" in payload}
        archives[archive] = {
            "selected": members, "allocated_members": retained,
            "selected_without_nonzero_allocated_contribution": [m for m in members if m not in retained],
        }
    return {"scope": "GNU map/ELF receipt correlation; no legal or runtime conclusion",
            "map_sha256": hashlib.sha256(map_text.encode("utf-8")).hexdigest(),
            "archives": archives,
            "direct_objects": {source: dict(payload.get(source,{})) for source in sorted(object_loads)},
            "allocated_sections_checked": sorted(observed_sections)}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("link_map")
    p.add_argument("elf_audit")
    args = p.parse_args()
    try:
        map_text = read_bounded(args.link_map,MAX_FILE).decode("utf-8")
        audit_text = read_bounded(args.elf_audit,MAX_AUDIT).decode("utf-8")
        print(json.dumps(analyze(map_text,audit_text),indent=2,sort_keys=True))
        print("PASS: selected and allocated link members correlated with ELF section extents")
    except (OSError, ValueError, UnicodeError) as e:
        p.exit(1,f"FAIL: {e}\n")


if __name__ == "__main__":
    main()
