"""Synthetic ELF32 BE pair tests. Fixtures never represent real homebrew."""
import struct
from audit_native_candidate import compare, parse, ADDRESS_ADJUST

def fixture(base):
    # One 16-byte synthetic code section, one 8-byte data and 16-byte NOBITS.
    strings = b"\0.text\0.data\0.bss\0.shstrtab\0"
    data = bytearray(0x240)
    data[:16] = b"\x7fELF\x01\x02\x01" + b"\0" * 9
    struct.pack_into(">HHIIIIIHHHHHH", data, 16, 2,20,1,base+0x100,52,0x170,0,52,32,1,40,5,4)
    struct.pack_into(">8I", data,52,1,0x100,base+0x100,base+0x100,24,40,7,4)
    data[0x100:0x110] = bytes(range(16))
    data[0x110:0x118] = b"fixture!"
    data[0x140:0x140+len(strings)] = strings
    sh=0x170
    struct.pack_into(">10I",data,sh+40,1,1,6,base+0x100,0x100,16,0,0,4,0)
    struct.pack_into(">10I",data,sh+80,7,1,3,base+0x110,0x110,8,0,0,4,0)
    struct.pack_into(">10I",data,sh+120,13,8,3,base+0x118,0x118,16,0,0,4,0)
    struct.pack_into(">10I",data,sh+160,18,3,0,0,0x140,len(strings),0,0,1,0)
    return bytes(data)


linked, converted = fixture(ADDRESS_ADJUST), fixture(0)
result = compare(linked,converted)
assert result["linked"]["entry_relative"] == 0x100
assert result["linked"]["rwx_segments"] == 1
assert result["linked"]["load_memory_bytes"] == 40
assert len(result["linked"]["sections"]) == 3
rejected=0

def reject(a,b):
    global rejected
    try:
        compare(a,b)
    except ValueError:
        rejected+=1
        return
    raise AssertionError("accepted corrupt ELF pair")


def change(data,offset,fmt,value):
    other=bytearray(data);struct.pack_into(fmt,other,offset,value);return bytes(other)


# Every truncation below the end of the required section headers.
for size in range(0x170+5*40):
    reject(linked[:size],converted)
# Wrong architecture/type/endian, integer/table bounds, invalid segments,
# entry point, relocation/TLS, conversion loss, bad names and content.
for pos,fmt,val in [
    (5,">B",1),(16,">H",3),(18,">H",62),(20,">I",0),(24,">I",ADDRESS_ADJUST+0x118),
    (24,">I",ADDRESS_ADJUST+0x101),(28,">I",0xffffffff),(32,">I",0xffffffff),
    (42,">H",31),(44,">H",129),(46,">H",39),(48,">H",4097),(50,">H",5),
    (52,">I",2),(52,">I",3),(56,">I",0xffffffff),(60,">I",0),(68,">I",41),
    (72,">I",0x4000001),(76,">I",6),(80,">I",3),
    (0x170+40,">I",0xffffffff),(0x170+44,">I",6),(0x170+48,">I",0x406),
    (0x170+52,">I",0),(0x170+56,">I",0xffffffff),(0x170+60,">I",0x1000),
    (0x170+84,">I",9),(0x170+120,">I",7),
]:
    reject(change(linked,pos,fmt,val),converted)
reject(linked,change(converted,24,">I",0x104))
reject(linked,change(converted,0x100,">B",0xff))
reject(linked,change(converted,0x110,">B",0xff))
reject(linked,change(converted,0x170+124,">I",1)) # BSS changed
reject(linked,linked)
assert parse(converted,0)["entry"]==0x100
print(f"PASS: synthetic native ELF conversion, {rejected} malformed/inconsistent pairs rejected")
