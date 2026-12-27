"""Synthetic metadata-only inventory regressions."""
import io
import json
import pathlib
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "src"))
from disc_inventory import capture, load, summary, MAX_LINE


def rejected(data):
    try:
        load(io.BytesIO(data))
    except (ValueError, TypeError):
        return
    raise AssertionError("malformed record accepted")


def record(path, size):
    return (json.dumps({"path":path, "size":size})+"\n").encode()


with tempfile.TemporaryDirectory() as scratch:
    root = pathlib.Path(scratch)
    (root / "folder").mkdir()
    (root / "folder" / "Demo.xex").write_bytes(b"x" * 7)
    (root / "folder" / "notes.txt").write_bytes(b"ok")
    (root / "other.bin").write_bytes(b"abc")
    a = capture(root)
    assert a == {"folder/Demo.xex":7, "folder/notes.txt":2, "other.bin":3}
    assert load(io.BytesIO(b"".join(record(k, v) for k, v in a.items()))) == a
    (root / "alias").symlink_to(root / "folder", target_is_directory=True)
    try:
        capture(root)
    except ValueError:
        pass
    else:
        raise AssertionError("symlink traversed")
b = {"folder/Demo.xex":7, "folder/notes.txt":4, "FOLDER/demo.XEX":9}
r = summary(a, b)
assert (r["shared_path_same_size"], r["shared_path_different_size"],
        r["first_only_files"], r["second_only_files"]) == (1,1,1,1)
assert r["second_case_collisions"] == ["folder/demo.xex"]
assert len(r["first_candidates"]) == 2 and len(r["second_candidates"]) == 3
for path in ("", "/absolute", "../bad", "a/../b", "a/./b", "a//b", "a\\b", "a\x00b", "a\nb"):
    rejected(record(path, 1))
for size in (-1, True, 1.5, "1", 2**63):
    rejected(record("a", size))
rejected(record("a",1)+record("a",2))
rejected(b'{"path":"a","size":1,"extra":null}\n')
rejected(b'{"path":"a","path":"b","size":1}\n')
rejected(b"not JSON\n")
rejected(b"x"*(MAX_LINE+1))
assert load(io.BytesIO(record("😀"*4096,1))) == {"😀"*4096:1}
print("PASS: metadata-only capture, comparison, candidate names, symlink/invalid/duplicate/bounded input rejection")
