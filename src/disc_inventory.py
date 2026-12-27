"""Read-only owner disc directory listing. No file contents or ISO extraction."""
import argparse
import json
import os
from pathlib import Path
import stat
import sys

MAX_FILES = 100_000
MAX_LINE = 65_536  # enough for a 4096-character JSON-escaped path
MAX_SIZE = (1 << 63) - 1
EXECUTABLE_SUFFIXES = {".xex", ".exe", ".dll"}
REFERENCE_SUFFIXES = {".ini", ".cfg", ".xml", ".json", ".txt", ".manifest", ".md"}


def validate(path, size):
    if not isinstance(path, str) or not path or len(path) > 4096:
        raise ValueError("Invalid path length/type")
    if "\\" in path or any(ord(char) < 32 or ord(char) == 127 for char in path):
        raise ValueError("Invalid path characters")
    if any(part in ("", ".", "..") for part in path.split("/")):
        raise ValueError("Expected a normalized relative file path")
    if type(size) is not int or not 0 <= size <= MAX_SIZE:
        raise ValueError("Invalid file size")


def capture(root):
    """Inspect directory/stat metadata only. Do not traverse symbolic links."""
    root = Path(root)
    if root.is_symlink() or not root.is_dir():
        raise ValueError("Expected an extracted directory, not a symlink or ISO")
    items = {}
    def fail(error):
        raise error
    for directory, dirs, files in os.walk(root, followlinks=False, onerror=fail):
        for name in dirs:
            if (Path(directory) / name).is_symlink():
                raise ValueError("Symlink directory in listing")
        for name in files:
            full = Path(directory) / name
            attributes = full.lstat()
            if not stat.S_ISREG(attributes.st_mode):
                raise ValueError("Non-regular file in listing")
            path = full.relative_to(root).as_posix()
            validate(path, attributes.st_size)
            if len(items) >= MAX_FILES:
                raise ValueError("Listing exceeds record budget")
            items[path] = attributes.st_size
    return items


def unique_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Duplicate record key")
        result[key] = value
    return result


def load(stream):
    items = {}
    while True:
        raw = stream.readline(MAX_LINE + 1)
        if not raw:
            break
        if len(raw) > MAX_LINE:
            raise ValueError("Listing line exceeds byte budget")
        item = json.loads(raw, object_pairs_hook=unique_keys)
        if not isinstance(item, dict) or set(item) != {"path", "size"}:
            raise ValueError("Expected path and size only")
        path, size = item["path"], item["size"]
        validate(path, size)
        if path in items or len(items) >= MAX_FILES:
            raise ValueError("Duplicate path or record budget exceeded")
        items[path] = size
    return items


def summary(first, second):
    names_a, names_b = set(first), set(second)
    shared = names_a & names_b
    def candidates(items):
        out = []
        for path, size in sorted(items.items()):
            suffix = Path(path).suffix.lower()
            if suffix in EXECUTABLE_SUFFIXES or suffix in REFERENCE_SUFFIXES:
                out.append({"path":path, "size":size,
                            "category":"module_name" if suffix in EXECUTABLE_SUFFIXES else "reference_name"})
        return out
    def case_collisions(items):
        seen, collisions = set(), set()
        for path in items:
            key = path.casefold()
            if key in seen:
                collisions.add(key)
            seen.add(key)
        return sorted(collisions)
    equal = sum(first[path] == second[path] for path in shared)
    return {"scope":"path and size only; equal names/sizes do not prove equal content, roles or runtime capabilities",
            "first_files":len(first), "second_files":len(second),
            "shared_path_same_size":equal, "shared_path_different_size":len(shared)-equal,
            "first_only_files":len(names_a - names_b), "second_only_files":len(names_b - names_a),
            "first_candidates":candidates(first), "second_candidates":candidates(second),
            "first_case_collisions":case_collisions(first), "second_case_collisions":case_collisions(second)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("capture").add_argument("directory")
    compare = sub.add_parser("compare")
    compare.add_argument("first")
    compare.add_argument("second")
    args = parser.parse_args()
    try:
        if args.command == "capture":
            for path, size in sorted(capture(args.directory).items()):
                print(json.dumps({"path":path, "size":size}, ensure_ascii=True))
        else:
            with open(args.first, "rb") as a, open(args.second, "rb") as b:
                print(json.dumps(summary(load(a), load(b)), indent=2, ensure_ascii=True))
    except (ValueError, OSError) as error:
        # Avoid revealing full extracted-directory paths from OS errors.
        print("Inventory failed:", type(error).__name__, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
