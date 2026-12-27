"""Bounded, read-only ZIP member comparison; output aggregate metadata only."""

import argparse
import hashlib
import json
import os
import stat
import sys
import zipfile
import zlib

from disc_inventory import MAX_LINE, MAX_FILES, validate

MAX_ARCHIVE = 64 * 1024 * 1024
MAX_MEMBER = 16 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024
MAX_ENTRIES = 8192
CHUNK = 65536


def inventory(path):
    """Hash members without writing or interpreting their payloads."""
    with open(path, "rb") as source:
        attributes = os.fstat(source.fileno())
        if not stat.S_ISREG(attributes.st_mode):
            raise ValueError("Expected a regular archive file")
        if attributes.st_size > MAX_ARCHIVE:
            raise ValueError("Archive exceeds compressed size budget")
        with zipfile.ZipFile(source) as archive:
            entries = archive.infolist()
            if len(entries) > MAX_ENTRIES:
                raise ValueError("Too many archive entries")
            seen = {}
            total = 0
            for entry in entries:
                name = entry.filename
                directory = entry.is_dir()
                normalized = name[:-1] if directory else name
                if name != entry.orig_filename:
                    raise ValueError("Ambiguous ZIP path")
                validate(normalized, entry.file_size)
                if normalized in seen:
                    raise ValueError("Duplicate archive path")
                seen[normalized] = directory
                kind = stat.S_IFMT(entry.external_attr >> 16)
                if kind not in (0, stat.S_IFDIR if directory else stat.S_IFREG):
                    raise ValueError("Non-regular archive member")
                if entry.flag_bits & 1:
                    raise ValueError("Encrypted archive member")
                if entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                    raise ValueError("Unsupported compression")
                if directory and entry.file_size != 0:
                    raise ValueError("Nonempty directory entry")
                if entry.file_size > MAX_MEMBER:
                    raise ValueError("Archive member exceeds size budget")
                total += entry.file_size
                if total > MAX_TOTAL:
                    raise ValueError("Archive exceeds uncompressed size budget")
            for name in seen:
                segments = name.split("/")
                for i in range(1, len(segments)):
                    parent = "/".join(segments[:i])
                    if parent in seen and not seen[parent]:
                        raise ValueError("File used as directory")
            result = {}
            for entry in entries:
                digest = hashlib.sha256()
                count = 0
                with archive.open(entry) as member:
                    while block := member.read(CHUNK):
                        count += len(block)
                        if count > entry.file_size:
                            raise ValueError("Unexpected expanded size")
                        digest.update(block)
                if count != entry.file_size:
                    raise ValueError("Unexpected expanded size")
                if not entry.is_dir():
                    result[entry.filename] = (count, digest.digest())
            return result


def compare(first, second):
    common = first.keys() & second.keys()
    equal = sum(first[name] == second[name] for name in common)
    equal_size = sum(first[name][0] == second[name][0] for name in common)
    return {
        "first_files": len(first),
        "second_files": len(second),
        "first_bytes": sum(size for size, _ in first.values()),
        "second_bytes": sum(size for size, _ in second.values()),
        "shared_same_size_sha256": equal,
        "shared_same_size_different_sha256": equal_size - equal,
        "shared_different_size": len(common) - equal_size,
        "first_only": len(first.keys() - second.keys()),
        "second_only": len(second.keys() - first.keys()),
    }


def load_stat(stream):
    """Read macOS find/stat '%z %N' results, with paths relative to disc root."""
    result = {}
    while raw := stream.readline(MAX_LINE + 1):
        if len(raw) > MAX_LINE:
            raise ValueError("Stat line exceeds byte budget")
        size_text, sep, path = raw.decode("utf-8").rstrip("\r\n").partition(" ")
        if not sep or not size_text.isascii() or not size_text.isdecimal() or len(size_text) > 19:
            raise ValueError("Expected decimal size and relative file name")
        if path.startswith("./"):
            path = path[2:]
        size = int(size_text)
        validate(path, size)
        if path in result or len(result) >= MAX_FILES:
            raise ValueError("Duplicate path or record budget exceeded")
        result[path] = size
    return result


def coverage(archive, listing, suffix):
    expected = {name: size for name, size in listing.items() if name.endswith(suffix)}
    shared = archive.keys() & expected.keys()
    matched = sum(archive[name][0] == expected[name] for name in shared)
    return {
        "expected_files": len(expected),
        "matched_path_size": matched,
        "shared_different_size": len(shared) - matched,
        "archive_only": len(archive.keys() - expected.keys()),
        "listing_only": len(expected.keys() - archive.keys()),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first")
    parser.add_argument("second")
    parser.add_argument("--stat-listings", nargs=2, metavar=("FIRST", "SECOND"))
    parser.add_argument("--suffix", help="Scope of expected members, e.g. .idx")
    args = parser.parse_args()
    if bool(args.stat_listings) != bool(args.suffix):
        parser.error("--stat-listings and --suffix must be supplied together")
    try:
        first, second = inventory(args.first), inventory(args.second)
        result = compare(first, second)
        if args.stat_listings:
            for key, archive, listing in zip(("first", "second"), (first, second), args.stat_listings):
                with open(listing, "rb") as stream:
                    result[key + "_coverage"] = coverage(archive, load_stat(stream), args.suffix)
        print(json.dumps(result, indent=2))
        return 0
    except (ValueError, OSError, RuntimeError, NotImplementedError, EOFError, zipfile.BadZipFile, zlib.error) as error:
        print("Archive comparison failed:", type(error).__name__, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
