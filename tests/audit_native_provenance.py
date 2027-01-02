"""Correlate compile-only candidate receipts; never a launch authorization."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re

from audit_native_candidate import MAX_FILE, require
from audit_native_link_map import MAX_AUDIT, PASS, analyze, read_bounded, unique_object
from generate_probe_font import make_font

UPSTREAM = "261b721f15cb83dbe5d875c07b06130dfc298cc4"
IMAGE = "docker.io/free60/toolchain@sha256:e22e7f62f110b7cda0ea85d7f581ce4b0efaed58af9b81371ff975fa99616b49"
# OCI config previously independently checked in M2f; the runtime input
# digests below are from M2l's actual isolated build (not source clearance).
IMAGE_ID = "sha256:f5569425d9ec1623db52e06d3409b327b2fca6ca7c47f2ec5ba7fad8c398d871"
RUNTIME_SHA256 = {
    "libstdc++.a": "bbe2807ec706bf91f9dd886731fc3c6bbe5a41c80a9181f4001e516813ef55a2",
    "crtbeginT.o": "c21c23833ccc532584465b36e12ec89c042084c3a4c7be8eae00e9ba0560d230",
    "crtend.o": "1fe3d26880d425eb2589882cf39ae0a95878c2c9fe3238ae9a73e233072756d5",
    "libgcc.a": "72fde6d1263df347bc5470edaebebe555a274d46b6ca7d4173c4dce331fd090d",
    "libc.a": "efa4f4cc567c26a7c9e66395782b1fdbe5111f2938e539388ae3251924a05fcb",
    "libm.a": "750248c081817a9c5314394b4500a4a4c10375ee300e2306c2093e0ab849abb4",
}
SOURCE_BLOBS = {
    "libxenon/startup/xenon/crt1.c": "36e0917c2fe31f03a1cc68d876cf6941ecfa8206",
    "libxenon/startup/xenon/startup_from_xell.S": "6e856052b700b0c8e3333ce14004b53c59cee56c",
    "libxenon/startup/xenon/argv.c": "7a49c9f679e98cbc674b7b2f0dafc91891932567",
    "libxenon/ports/xenon/crti.s": "8f98cd84990d4e76605aeabefac7b45813749fce",
    "libxenon/ports/xenon/crtn.s": "c8e40c3a77d2a363315aed606c3b7319a817243b",
    "libxenon/ports/xenon/Makefile": "a4fbeb290f0e07f6ac544fbd11b0b818bb7a0dcc",
    "libxenon/drivers/newlib/newlib.c": "402885b8053d06b3605dd961b4a6afaaa0921ac1",
    "libxenon/drivers/newlib/xenon_syscalls.c": "f5d193119601d28e2a32217d1d1d71cb819a804c",
    "libxenon/drivers/xenon_nand/xenon_config.c": "d380e96563bc3973960493372acd358c82c45f2b",
    "libxenon/drivers/xenos/xenos.c": "33b84c3aa24f1b66dd3822e633befe21aa82f493",
    "libxenon/drivers/console/console.c": "704c8640ccab40dad2f940bb1483bef4d59b7584",
    "libxenon/drivers/console/font_8x16.h": "4f69d9e5d9c6cf987c45272a944f662a87e2a2f0",
    "libxenon/drivers/time/time.c": "7dca5445acdd9bfbbb2111a75f358c6665d091cf",
    "libxenon/LICENSE": "dfe5307618d8f54f82e83fed3606ee6325d60915",
    "devkitxenon/app.lds": "ee6ed820640d4b70754eaa3dc3288f3c56ea31f1",
    "devkitxenon/rules": "48f50380000cbaedfa9283a9bb7cc8b46265bbd9",
    "toolchain/build-xenon-toolchain": "572a2f32ae4d3ac43a263ef09cb8e33b9b0ebacc",
    "toolchain/newlib-4.6.0.20260123.diff": "cf8a227bf99c3271e8f1d38f84fe5d246fb937a3",
}
MAP_PASS = "PASS: selected and allocated link members correlated with ELF section extents"
HASH = r"[0-9a-f]{64}"
INPUT_ROW = re.compile(rf"({HASH})  (\S+)")
ARCHIVES = {"libxenon.a", "libgcc.a", "libc.a", "libm.a", "libstdc++.a"}
CRT = {"crt1.o", "crti.o", "crtn.o", "crtbeginT.o", "crtend.o"}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def source_receipt(root, blobs=SOURCE_BLOBS):
    result = {}
    for path, expected in sorted(blobs.items()):
        file = root / path
        require(file.is_file() and not file.is_symlink() and
                file.resolve().is_relative_to(root.resolve()), "missing/unsafe reviewed source")
        # Raw bytes matter (some of the public sources use CRLF).
        data = read_bounded(file, MAX_FILE)
        blob = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
        require(blob == expected, f"reviewed source changed: {path}")
        result[path] = {"git_blob": blob, "sha256": sha(data)}
    return result


def decode_report(raw, marker):
    result, end = json.JSONDecoder(object_pairs_hook=unique_object).raw_decode(raw)
    require(type(result) is dict and raw[end:].strip() == marker, "failed/malformed audit report")
    return result


def named_value(receipt, name):
    rows = [line[len(name)+1:] for line in receipt.splitlines()
            if line.startswith(name+"=")]
    require(len(rows) == 1, f"missing/duplicate receipt field: {name}")
    return rows[0]


def recorded_hash(receipt, path):
    values = [m[1] for line in receipt.splitlines()
              if (m := INPUT_ROW.fullmatch(line)) and m[2] == path]
    require(len(values) == 1, f"missing/duplicate receipt hash: {path}")
    return values[0]


def input_receipt(raw, members):
    rows = {}
    for line in raw.splitlines():
        m = INPUT_ROW.fullmatch(line)
        require(m is not None and m[2] not in rows, "malformed/duplicate link input hash")
        rows[m[2]] = m[1]
    expected = set(members["archives"]) | set(members["direct_objects"])
    require(rows.keys() == expected, "link input hash set differs from GNU map")
    # Known pinned build inputs only; no unreviewed runtime archive or CRT.
    require({PurePosixPath(p).name for p in members["archives"]} == ARCHIVES
            and len(members["archives"]) == len(ARCHIVES), "unexpected archive set")
    external = {p for p in members["direct_objects"] if not p.startswith("./")}
    require({PurePosixPath(p).name for p in external} == CRT
            and len(external) == len(CRT), "unexpected external CRT set")
    require(all(p.startswith(("/output/sdk/", "/usr/local/xenon/"))
                for p in set(members["archives"]) | external), "unexpected runtime input location")
    return {p: rows[p] for p in sorted(rows)}


def correlate(build, root, commit):
    require(re.fullmatch(r"[0-9a-f]{40}", commit) is not None, "invalid expected project SHA")
    def read(name, limit=MAX_AUDIT):
        return read_bounded(build/name, limit).decode("utf-8")
    receipt = read("receipt.txt", MAX_FILE)
    require(named_value(receipt,"project_commit") == commit, "wrong project commit")
    require(named_value(receipt,"upstream_commit") == UPSTREAM, "wrong source pin")
    require(named_value(receipt,"compiler_image") == IMAGE, "wrong compiler pin")
    image_id = named_value(receipt,"image_id")
    require(image_id == IMAGE_ID, "unexpected compiler image config identity")
    audit_text = read("audit.txt")
    audit = decode_report(audit_text, PASS)
    map_text = read("link-map.txt", MAX_FILE)
    members = decode_report(read("link-members.txt"), MAP_PASS)
    require(members == analyze(map_text, audit_text), "link member audit differs from recomputation")
    outputs = {}
    for name, expected in (("native-probe.elf",audit["linked"]["sha256"]),
                           ("native-probe.elf32",audit["converted"]["sha256"]),
                           ("link-map.txt",members["map_sha256"])):
        actual = sha_binary(build/name)
        require(re.fullmatch(HASH, expected) and expected == actual
                and recorded_hash(receipt,"build/native-candidate/"+name) == actual,
                f"candidate artifact digest mismatch: {name}")
        outputs[name] = actual
    font = sha(make_font())
    require(read("font-audit.txt").strip() ==
            "PASS: exact original diagnostic font in linked and converted images: "+font,
            "wrong original diagnostic font receipt")
    inputs = input_receipt(read("link-inputs.txt"), members)
    runtime = {PurePosixPath(path).name: digest for path,digest in inputs.items()
               if path.startswith("/usr/local/xenon/")}
    require(runtime == RUNTIME_SHA256, "pinned compiler runtime input changed")
    for path in ("/output/sdk/xenon/lib/crt1.o","/output/sdk/xenon/lib/crti.o",
                 "/output/sdk/xenon/lib/crtn.o","/output/sdk/usr/lib/libxenon.a"):
        require(inputs[path] == recorded_hash(receipt,path), "SDK link input differs from build receipt")
    return {"schema": 1, "status": "compile_static_only", "project_commit": commit,
            "upstream_commit": UPSTREAM, "compiler_image": IMAGE, "image_id": image_id,
            "outputs": outputs, "link_inputs": inputs, "original_font_sha256": font,
            "reviewed_public_sources": source_receipt(root),
            "entry_relative": audit["linked"]["entry_relative"],
            "load_memory_bytes": audit["linked"]["load_memory_bytes"],
            "pending": ["runtime_dependency_notice_and_source_review",
                        "existing_launcher_and_native_lifecycle_validation",
                        "owner_approval_before_execution"],
            "scope": "hash correlation, not a signature, reproducible-build proof or runtime approval"}


def sha_binary(path):
    with path.open("rb") as f:
        data = f.read(MAX_FILE+1)
    require(0 < len(data) <= MAX_FILE, "binary size outside bounds")
    return sha(data)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("build", type=Path)
    p.add_argument("upstream", type=Path)
    p.add_argument("commit")
    args = p.parse_args()
    try:
        print(json.dumps(correlate(args.build,args.upstream,args.commit), indent=2, sort_keys=True))
        print("PASS: candidate outputs, loaded inputs and reviewed public source identities correlated")
    except (OSError, ValueError, TypeError, KeyError) as e:
        p.exit(1, f"FAIL: {e}\n")


if __name__ == "__main__":
    main()
