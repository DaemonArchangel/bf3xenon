"""Synthetic ZIP provenance, integrity, bounded-input and coverage tests."""

import io
from pathlib import Path
import stat
import sys
import tempfile
import warnings
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
import archive_inventory as ai


def write(path, items):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for name, body in items:
            z.writestr(name, body)


def expect_error(callback):
    try:
        callback()
    except (ValueError, zipfile.BadZipFile):
        return
    raise AssertionError("Invalid input accepted")


with tempfile.TemporaryDirectory() as scratch:
    a, b = Path(scratch) / "a.zip", Path(scratch) / "b.zip"
    write(a, [("data/", b""), ("data/same.idx", b"ab"), ("data/changed.idx", b"cd"),
              ("data/resized.idx", b"e"), ("data/extra.idx", b"f")])
    write(b, [("data/same.idx", b"ab"), ("data/changed.idx", b"dc"),
              ("data/resized.idx", b"ef"), ("data/other.idx", b"f")])
    left, right = ai.inventory(a), ai.inventory(b)
    assert ai.compare(left, right) == {
        "first_files": 4, "second_files": 4, "first_bytes": 6, "second_bytes": 7,
        "shared_same_size_sha256": 1, "shared_same_size_different_sha256": 1,
        "shared_different_size": 1, "first_only": 1, "second_only": 1}
    listing = ai.load_stat(io.BytesIO(b"2 ./data/same.idx\n2 ./data/changed.idx\n"
                                    b"9 ./data/resized.idx\n1 ./data/missing.idx\n"
                                    b"3 ./unrelated file.dat\n"))
    assert ai.coverage(left, listing, ".idx") == {
        "expected_files": 4, "matched_path_size": 2, "shared_different_size": 1,
        "archive_only": 1, "listing_only": 1}
    for name in ("../escape", "/absolute", "a//b", "a/./b", "a\\b"):
        write(a, [(name, b"x")])
        expect_error(lambda: ai.inventory(a))
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", UserWarning)
        write(a, [("same.idx", b"a"), ("same.idx", b"b")])
    expect_error(lambda: ai.inventory(a))
    write(a, [("file", b"a"), ("file/child", b"b")])
    expect_error(lambda: ai.inventory(a))
    link = zipfile.ZipInfo("alias")
    link.create_system = 3
    link.external_attr = (stat.S_IFLNK | 0o777) << 16
    write(a, [(link, b"target")])
    expect_error(lambda: ai.inventory(a))
    write(a, [("file", b"12345")])
    original = ai.MAX_MEMBER
    ai.MAX_MEMBER = 4
    expect_error(lambda: ai.inventory(a))
    ai.MAX_MEMBER = original
    original = ai.MAX_TOTAL
    ai.MAX_TOTAL = 4
    expect_error(lambda: ai.inventory(a))
    ai.MAX_TOTAL = original
    original = ai.MAX_ARCHIVE
    ai.MAX_ARCHIVE = 1
    expect_error(lambda: ai.inventory(a))
    ai.MAX_ARCHIVE = original
    with zipfile.ZipFile(a, "w", zipfile.ZIP_STORED) as z:
        z.writestr("file", b"unique synthetic bytes")
    raw = a.read_bytes()
    assert raw.count(b"unique synthetic bytes") == 1
    a.write_bytes(raw.replace(b"unique synthetic bytes", b"unIque synthetic bytes"))
    expect_error(lambda: ai.inventory(a))
    a.write_bytes(b"not a ZIP")
    expect_error(lambda: ai.inventory(a))

for raw in (b"1 ./a\n2 ./a\n", b"-1 ./a\n", b"1 /absolute\n", b"1 ./../a\n",
            b"not a listing\n", b"9223372036854775808 ./a\n"):
    expect_error(lambda: ai.load_stat(io.BytesIO(raw)))

print("PASS: read-only ZIP hashes, coverage, CRC, path/type/duplicate and size rejection")
