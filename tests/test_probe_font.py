"""Hosted, deterministic checks of our original diagnostic font."""
import hashlib
import re
import struct
import subprocess
import sys

from generate_probe_font import make_font, header, glyph, bytes_at

font=make_font()
assert len(font)==4096
assert hashlib.sha256(font).hexdigest()=="88cb5e8c5db984b0f5a844fd6b09ae020545ebac8e66a567ed1d4f4fa7b97071"
cells=[font[i:i+16] for i in range(0,len(font),16)]
assert len(set(cells[32:127]))==95
assert cells[32]==b"\0"*16 and all(c==cells[32] for c in cells[:32]+cells[127:128])
assert all(c==cells[ord("?")] for c in cells[128:])
assert all(c[0]==c[-1]==0 and all(c[i]==c[i+1] and not c[i]&0x83
                                  for i in range(1,15,2)) for c in cells)
rendered=bytes(int(v,16) for v in re.findall(r"0x([0-9a-f]{2})\b",header()))
assert rendered==font
report=subprocess.check_output([sys.argv[1],"--report"]).decode("ascii")
characters=set(report+"BXH2 DISPLAY TOO SMALL")-{"\n","\r"}
assert all(32<=ord(c)<=126 for c in characters)
assert all(c==" " or any(cells[ord(c)]) for c in characters)
assert len({cells[ord(c)] for c in characters})==len(characters)
assert glyph("04 0a 11 11 1f 11 11")==cells[ord("A")]

# Test the address-to-file mapping with synthetic program header data only.
data=bytearray(0x1100)
struct.pack_into(">I",data,28,52)
struct.pack_into(">HH",data,42,32,1)
struct.pack_into(">8I",data,52,1,0x100,0x80001000,0x80001000,4096,8192,4,16)
data[0x100:]=font
assert bytes_at(data,0x80001000,4096)==font
rejected=0
for address,size in [(0x80000fff,4096),(0x80001001,4096),(0x80002000,1)]:
    try:
        bytes_at(data,address,size)
    except ValueError:
        rejected+=1
    else:
        raise AssertionError("accepted unmapped/unbacked font span")
print(f"PASS: 95 unique printable glyphs, 256 cells, {len(characters)} report characters, "
      f"{rejected} invalid file-backed font spans, deterministic original bitmap")
