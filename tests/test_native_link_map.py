"""Synthetic GNU map/ELF audit correlation cases, no platform binaries."""
import json

from audit_native_link_map import analyze, INCLUDED, DISCARDED, MEMORY_MAP, PASS

sections = {
    ".text": {"relative_address": 0x100, "bytes": 32, "flags": 6},
    ".bss": {"relative_address": 0x140, "bytes": 16, "flags": 3},
}
receipt = {"linked": {"sections": sections}, "converted": {"sections": sections}}
audit = json.dumps(receipt)+"\n"+PASS+"\n"
fixture = f"""{INCLUDED}

/sdk/libbase.a(active.o)
                              ./probe.o (output)
/sdk/libbase.a(dead.o)
                              /sdk/libbase.a(active.o) (unused_dependency)

{DISCARDED}

 .text.unused   0x00000000       0x20 /sdk/libbase.a(dead.o)

{MEMORY_MAP}

LOAD ./probe.o
LOAD /sdk/libbase.a
LOAD /sdk/libm.a
.text           0x80000100     0x20
 .text.start
                0x80000100        0x8 ./probe.o
 .text.active   0x80000108       0x18 /sdk/libbase.a(active.o)
.bss
                0x80000140       0x10
 .bss.active    0x80000140        0x8 /sdk/libbase.a(active.o)
 .bss.probe     0x80000148        0x8 ./probe.o
 .bss.empty     0x80000150        0x0 /sdk/libbase.a(dead.o)
.debug_info     0x00000000       0x20
 .debug_info    0x00000000       0x20 /sdk/libbase.a(dead.o)
"""
r = analyze(fixture,audit)
assert r["allocated_sections_checked"] == [".bss",".text"]
assert r["archives"]["/sdk/libbase.a"] == {
    "selected": ["active.o","dead.o"],
    "allocated_members": {"active.o": {".bss": 8, ".text": 24}},
    "selected_without_nonzero_allocated_contribution":["dead.o"],
}
assert r["archives"]["/sdk/libm.a"]["selected"] == []
assert r["direct_objects"]["./probe.o"] == {".bss":8,".text":8}

rejected = 0
def reject(map_text, audit_text=audit):
    global rejected
    try:
        analyze(map_text,audit_text)
    except ValueError:
        rejected+=1
        return
    raise AssertionError("accepted malformed map or receipt")

for old,new in [
    (INCLUDED, "wrong header"),
    (DISCARDED, DISCARDED+"\n"+DISCARDED),
    (MEMORY_MAP, ""),
    ("/sdk/libbase.a(active.o)\n", "/sdk/libbase.a(active.o)\n/sdk/libbase.a(active.o)\n"),
    ("/sdk/libbase.a(dead.o)\n", "/sdk/libbase.a(dead.o extra)\n"),
    ("LOAD /sdk/libbase.a", ""),
    ("LOAD ./probe.o", "LOAD ./other.o"),
    (".text           0x80000100     0x20", ".text           0x80000104     0x20"),
    (".bss\n                0x80000140       0x10", ".bss\n                0x80000140       0x11"),
    (".bss\n                0x80000140       0x10", ".bss\ninvalid"),
    (".bss\n                0x80000140       0x10", ".text\n                0x80000140       0x10"),
    (".text.active   0x80000108       0x18", ".text.active   0x80000108       0x19"),
    (".text.active   0x80000108       0x18", ".text.active   0x80000107       0x18"),
    (".text.active   0x80000108       0x18 /sdk/libbase.a(active.o)",
     ".text.active   0x80000108       0x18 /sdk/libbase.a(unknown.o)"),
    (".text.active   0x80000108       0x18 /sdk/libbase.a(active.o)",
     ".text.active   not-an-address /sdk/libbase.a(active.o)"),
    (".text.active   0x80000108       0x18 /sdk/libbase.a(active.o)",
     ".text.active   0x80000108       0x18 /sdk/libbase.a(active.o)\n"
     " .text.overlap  0x80000110        0x4 /sdk/libbase.a(active.o)"),
    (".debug_info    0x00000000       0x20 /sdk/libbase.a(dead.o)",
     ".debug_info    0x80000100       0x20 /sdk/libbase.a(dead.o)"),
]:
    reject(fixture.replace(old,new,1))
reject(fixture,audit.replace(PASS,"FAIL"))
reject(fixture,audit.replace('"flags": 6','"flags": 6, "flags": 6',1))
reject(fixture,audit.replace('"bytes": 32','"bytes": 33',1))
reject(fixture,audit.replace('"flags": 6','"flags": 4'))
reject(fixture,audit.replace('"relative_address": 320','"relative_address": 264'))
reject(fixture+"\n"+"x"*4097)
assert rejected==23
print(f"PASS: allocated vs discarded/debug-only archive correlation; {rejected} malformed maps/receipts rejected")
