"""End-to-end JSONL and exact chunked-comparison tests; synthetic inputs only."""
import json
import pathlib
import struct
import subprocess
import tempfile

def fixture(media, payload):
    b = bytearray(128)
    struct.pack_into(">6I", b, 0, 0x58455832, 1, len(b), 0, 64, 1)
    struct.pack_into(">2I", b, 24, 0x40006, 80)
    struct.pack_into(">2I", b, 64, 8, 4096)
    struct.pack_into(">4I4BI", b, 80, media, 1, 1, 0x12345678, 0, 0, 1, 2, 0)
    return bytes(b) + payload

def main():
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        a, b, c, invalid = [root / name for name in ('a"quoted.xex','b\nline.xex','c.xex','bad.xex')]
        payload = bytes(range(256))*513
        a.write_bytes(fixture(1, payload))
        b.write_bytes(fixture(2, payload))
        c.write_bytes(fixture(1, payload[:-1] + b"\x00"))
        invalid.write_bytes(b"bad")
        run = subprocess.run(["./build/xex-inspect","--jsonl",str(a),str(b),str(c),str(invalid)],
                             capture_output=True, text=True)
        assert run.returncode == 1 and not run.stderr
        rows = [json.loads(line) for line in run.stdout.splitlines()]
        assert [r["type"] for r in rows] == ["file","file","file","error","summary"]
        assert [r["payload_group"] for r in rows[:3]] == [1,1,2]
        assert rows[0]["path"] == str(a) and rows[1]["path"] == str(b)
        assert rows[0]["payload_bytes"] == len(payload)
        assert rows[0]["execution"]["media_id"] == 1 and rows[1]["execution"]["media_id"] == 2
        assert rows[0]["entry_point"] is None and rows[0]["imports"] == []
        assert rows[0]["exports"] == {"title_flag": False, "security_table_declared": None,
                                       "named_directory": "absent"}
        # Full synthetic descriptor with declared ordinal-table field and
        # named directory; confirm booleans, no address values are exposed.
        e = bytearray(512)
        struct.pack_into(">6I",e,0,0x58455832,2,len(e),0,80,1)
        struct.pack_into(">2I",e,24,0x00e10402,448)
        struct.pack_into(">2I",e,80,0x164,4096)
        struct.pack_into(">I",e,80+0x160,42)
        struct.pack_into(">2I",e,448,99,20)
        export = root / "exports.xex"
        export.write_bytes(e+b"x")
        exp_run = subprocess.run(["./build/xex-inspect","--jsonl",str(export)],capture_output=True,text=True)
        assert exp_run.returncode == 0
        assert json.loads(exp_run.stdout.splitlines()[0])["exports"] == {
            "title_flag": True, "security_table_declared": True, "named_directory": "declared"}
        assert rows[-1] == {"type":"summary","succeeded":3,"failed":1,"unique_payload_groups":2}
        clean = subprocess.run(["./build/xex-inspect","--jsonl",str(a),str(b)],
                               capture_output=True, text=True)
        assert clean.returncode == 0 and json.loads(clean.stdout.splitlines()[-1])["unique_payload_groups"] == 1
    print("PASS: JSONL schema, escaped paths, multi-chunk exact grouping and error exit")

if __name__ == "__main__":
    main()
