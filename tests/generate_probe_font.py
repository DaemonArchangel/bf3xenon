"""Original compact diagnostic glyphs for the independent native probe.

The patterns below were authored for BF3Xenon's report, not extracted,
translated or traced from the upstream console font or any other font.
Produce the documented input shape expected by the public console driver.
The build replaces only that header in the isolated upstream source copy.
"""
import argparse
import hashlib
import pathlib
import re
import struct
import subprocess

from audit_native_candidate import ADDRESS_ADJUST, compare, load, require, within

# Seven 5-bit rows per printable ASCII glyph; each row is doubled vertically
# and inset in the eight-pixel-wide cell. The asymmetric zero, one and letters
# are deliberately distinguishable for manual transcription of hex reports.
PATTERNS = {
    " ": "00 00 00 00 00 00 00",
    "!": "04 04 04 04 04 00 04",
    '"': "0a 0a 0a 00 00 00 00",
    "#": "0a 0a 1f 0a 1f 0a 0a",
    "$": "04 0f 14 0e 05 1e 04",
    "%": "19 1a 02 04 08 0b 13",
    "&": "0c 12 14 08 15 12 0d",
    "'": "04 04 08 00 00 00 00",
    "(": "02 04 08 08 08 04 02",
    ")": "08 04 02 02 02 04 08",
    "*": "00 0a 04 1f 04 0a 00",
    "+": "00 04 04 1f 04 04 00",
    ",": "00 00 00 00 00 04 08",
    "-": "00 00 00 1f 00 00 00",
    ".": "00 00 00 00 00 00 04",
    "/": "01 01 02 04 08 10 10",
    "0": "0e 11 13 15 19 11 0e",
    "1": "04 0c 14 04 04 04 1f",
    "2": "0e 11 01 06 08 10 1f",
    "3": "1e 01 01 0e 01 01 1e",
    "4": "02 06 0a 12 1f 02 02",
    "5": "1f 10 10 1e 01 11 0e",
    "6": "06 08 10 1e 11 11 0e",
    "7": "1f 01 02 04 04 08 08",
    "8": "0e 11 11 0e 11 11 0e",
    "9": "0e 11 11 0f 01 02 0c",
    ":": "00 04 00 00 04 00 00",
    ";": "00 04 00 00 04 04 08",
    "<": "01 02 04 08 04 02 01",
    "=": "00 00 1f 00 1f 00 00",
    ">": "10 08 04 02 04 08 10",
    "?": "0e 11 01 06 04 00 04",
    "@": "0e 11 17 15 17 10 0e",
    "A": "04 0a 11 11 1f 11 11",
    "B": "1e 11 11 1e 11 11 1e",
    "C": "07 08 10 10 10 08 07",
    "D": "1c 12 11 11 11 12 1c",
    "E": "1f 10 10 1c 10 10 1f",
    "F": "1f 10 10 1c 10 10 10",
    "G": "0f 10 10 13 11 11 0f",
    "H": "11 11 11 1f 11 11 11",
    "I": "0e 04 04 04 04 04 0e",
    "J": "07 02 02 02 12 12 0c",
    "K": "11 12 14 18 14 12 11",
    "L": "10 10 10 10 10 10 1f",
    "M": "11 1b 15 15 11 11 11",
    "N": "11 19 19 15 13 13 11",
    "O": "0e 11 11 11 11 11 0e",
    "P": "1e 11 11 1e 10 10 10",
    "Q": "0e 11 11 11 15 12 0d",
    "R": "1e 11 11 1e 14 12 11",
    "S": "0f 10 10 0e 01 01 1e",
    "T": "1f 04 04 04 04 04 04",
    "U": "11 11 11 11 11 11 0e",
    "V": "11 11 11 0a 0a 04 04",
    "W": "11 11 11 15 15 1b 11",
    "X": "11 11 0a 04 0a 11 11",
    "Y": "11 11 0a 04 04 04 04",
    "Z": "1f 01 02 04 08 10 1f",
    "[": "0e 08 08 08 08 08 0e",
    "\\": "10 10 08 04 02 01 01",
    "]": "0e 02 02 02 02 02 0e",
    "^": "04 0a 11 00 00 00 00",
    "_": "00 00 00 00 00 00 1f",
    "`": "08 04 02 00 00 00 00",
    "a": "00 00 0e 01 0f 11 0f",
    "b": "10 10 1c 12 11 11 1e",
    "c": "00 00 07 08 10 08 07",
    "d": "01 01 07 09 11 11 0f",
    "e": "00 00 0e 11 1f 10 0f",
    "f": "06 09 08 1e 08 08 08",
    "g": "00 0f 11 11 0f 01 1e",
    "h": "10 10 16 19 11 11 11",
    "i": "04 00 0c 04 04 04 0e",
    "j": "02 00 06 02 02 12 0c",
    "k": "10 10 11 12 1c 12 11",
    "l": "0c 04 04 04 04 04 06",
    "m": "00 00 1a 15 15 15 11",
    "n": "00 00 16 19 11 11 11",
    "o": "00 00 0e 11 11 11 0e",
    "p": "00 1e 11 11 1e 10 10",
    "q": "00 0f 11 11 0f 01 01",
    "r": "00 00 16 19 10 10 10",
    "s": "00 00 0f 10 0e 01 1e",
    "t": "08 08 1e 08 08 09 06",
    "u": "00 00 11 11 11 13 0d",
    "v": "00 00 11 11 11 0a 04",
    "w": "00 00 11 11 15 15 0a",
    "x": "00 00 11 0a 04 0a 11",
    "y": "00 11 11 13 0d 01 0e",
    "z": "00 00 1f 02 04 08 1f",
    "{": "03 04 04 18 04 04 03",
    "|": "04 04 04 04 04 04 04",
    "}": "18 04 04 03 04 04 18",
    "~": "00 00 08 15 02 00 00",
}


def glyph(pattern):
    rows = [int(v,16) for v in pattern.split()]
    require(len(rows)==7 and all(0<=v<=31 for v in rows), "invalid original glyph")
    return bytes([0]+[v<<2 for v in rows for _ in range(2)]+[0])


def make_font():
    require(set(PATTERNS)=={chr(c) for c in range(32,127)}, "incomplete printable ASCII")
    blank, fallback = glyph(PATTERNS[" "]), glyph(PATTERNS["?"])
    return b"".join(glyph(PATTERNS[chr(c)]) if chr(c) in PATTERNS else
                    blank if c<32 or c==127 else fallback for c in range(256))


def header():
    font=make_font()
    lines=["/* Independently authored BF3Xenon diagnostic font. Generated; do not edit. */",
           "#ifndef BX_ORIGINAL_PROBE_FONT_H", "#define BX_ORIGINAL_PROBE_FONT_H",
           "#define FONTDATAMAX 4096", "const unsigned char fontdata_8x16[FONTDATAMAX] = {"]
    for i in range(0,len(font),16):
        lines.append("    "+", ".join(f"0x{v:02x}" for v in font[i:i+16])+",")
    lines.extend(["};","#endif",""])
    return "\n".join(lines)


def bytes_at(data, address, size):
    # Call only after the existing native ELF pair audit has validated geometry.
    phoff=struct.unpack_from(">I",data,28)[0]
    phentsize,phnum=struct.unpack_from(">HH",data,42)
    require(phentsize==32 and 0<phnum<=128 and within(phoff,32*phnum,len(data)),
            "font audit program headers")
    found=[]
    for i in range(phnum):
        typ,offset,virtual,_,filesz,_,_,_=struct.unpack_from(">8I",data,phoff+32*i)
        if typ==1 and virtual<=address and size<=filesz-(address-virtual):
            start=offset+address-virtual
            require(within(start,size,len(data)), "font bytes outside file")
            found.append(data[start:start+size])
    require(len(found)==1,"font address not uniquely file backed")
    return found[0]


def verify_font(linked,converted):
    a,b=load(linked),load(converted)
    result=compare(a,b)
    text=subprocess.run(["readelf","-Ws",str(linked)],check=True,text=True,
                        stdout=subprocess.PIPE,timeout=15).stdout
    hits=[]
    for line in text.splitlines():
        if re.match(r"\s*\d+:",line):
            parts=line.split(maxsplit=7)
            if len(parts)==8 and parts[7]=="fontdata_8x16":
                require(parts[3]=="OBJECT" and parts[6].isdigit() and int(parts[2])==4096,
                        "wrong linked diagnostic font symbol")
                hits.append(int(parts[1],16))
    require(len(hits)==1, "missing/duplicate linked diagnostic font")
    address=hits[0]
    relative=address-ADDRESS_ADJUST
    require(any(not s["nobits"] and s["relative_address"]<=relative and
                4096<=s["bytes"]-(relative-s["relative_address"])
                for s in result["linked"]["sections"].values()),"font outside allocated section")
    font=make_font()
    require(bytes_at(a,address,len(font))==font and bytes_at(b,relative,len(font))==font,
            "native candidate does not contain the exact original diagnostic font")
    return hashlib.sha256(font).hexdigest()


def main():
    p=argparse.ArgumentParser()
    sub=p.add_subparsers(dest="action",required=True)
    generate=sub.add_parser("header")
    generate.add_argument("output",type=pathlib.Path)
    verify=sub.add_parser("verify")
    verify.add_argument("linked",type=pathlib.Path)
    verify.add_argument("converted",type=pathlib.Path)
    args=p.parse_args()
    try:
        if args.action=="header":
            args.output.write_text(header(),encoding="ascii")
            print("Generated original probe font:",hashlib.sha256(make_font()).hexdigest())
        else:
            print("PASS: exact original diagnostic font in linked and converted images:",
                  verify_font(args.linked,args.converted))
    except (OSError,ValueError,struct.error,subprocess.SubprocessError) as e:
        p.exit(1,f"FAIL: {e}\n")


if __name__=="__main__":
    main()
