"""Synthetic host provenance regressions; no console or game files."""
from pathlib import Path
import hashlib
import json
import tempfile
from unittest.mock import patch

import audit_native_provenance as p
from audit_native_link_map import INCLUDED, DISCARDED, MEMORY_MAP, analyze

rejected = 0
def reject(fn):
    global rejected
    try:
        fn()
    except ValueError:
        rejected += 1
        return
    raise AssertionError("accepted inconsistent evidence")

# Exact blob identity, CRLF handling, no source substitution.
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    data = b"public source\r\n"
    (root/"foo").write_bytes(data)
    blob = hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
    assert p.source_receipt(root, {"foo":blob}) == {
        "foo":{"git_blob":blob,"sha256":p.sha(data)}}
    reject(lambda: p.source_receipt(root,{"foo":"0"*40}))
    reject(lambda: p.source_receipt(root,{"missing":blob}))
    (root/"alias").symlink_to(root/"foo")
    reject(lambda: p.source_receipt(root,{"alias":blob}))
    (root/"foo").write_bytes(data.replace(b"\r",b""))
    reject(lambda: p.source_receipt(root,{"foo":blob}))

# Build a complete synthetic, correlated text-only audit set. The real CI
# separately generates the genuine ELF/byte/symbol/font checks before this gate.
with tempfile.TemporaryDirectory() as tmp:
    build = Path(tmp)
    def write(name, value):
        (build/name).write_text(value)
    commit = "1"*40
    arch = ["/output/sdk/usr/lib/libxenon.a"] + [
        "/usr/local/xenon/lib/"+n for n in sorted(p.ARCHIVES-{"libxenon.a"})]
    crt = ["/output/sdk/xenon/lib/"+n for n in ("crt1.o","crti.o","crtn.o")] + [
        "/usr/local/xenon/lib/"+n for n in ("crtbeginT.o","crtend.o")]
    names = arch+crt+["./probe.o"]
    digest = {n:p.sha(n.encode()) for n in names}
    sections = {".text":{"relative_address":0x100,"bytes":8,"flags":6}}
    linked, converted = b"linked dummy", b"converted dummy"
    (build/"native-probe.elf").write_bytes(linked)
    (build/"native-probe.elf32").write_bytes(converted)
    elf = {"linked":{"sections":sections,"sha256":p.sha(linked),
                     "entry_relative":0x100,"load_memory_bytes":4096},
           "converted":{"sections":sections,"sha256":p.sha(converted)}}
    audit = json.dumps(elf)+"\n"+p.PASS+"\n"
    write("audit.txt",audit)
    map_text = (INCLUDED+"\n\n"+arch[0]+"(active.o)\n                              ./probe.o (test)\n\n"+DISCARDED+"\n\n"+MEMORY_MAP+"\n\n"+
                "".join("LOAD "+n+"\n" for n in names)+
                ".text 0x80000100 0x8\n .text.probe 0x80000100 0x8 ./probe.o\n")
    write("link-map.txt",map_text)
    m = analyze(map_text,audit)
    member_text = json.dumps(m)+"\n"+p.MAP_PASS+"\n"
    write("link-members.txt",member_text)
    receipt = (f"project_commit={commit}\nupstream_commit={p.UPSTREAM}\ncompiler_image={p.IMAGE}\n"
               +f"image_id={p.IMAGE_ID}\n"+
               "".join(f"{digest[n]}  {n}\n" for n in crt[:3]+arch[:1])+
               "".join(f"{p.sha((build/n).read_bytes())}  build/native-candidate/{n}\n"
                       for n in ("native-probe.elf","native-probe.elf32","link-map.txt")))
    write("receipt.txt",receipt)
    inputs = "".join(f"{digest[n]}  {n}\n" for n in names)
    write("link-inputs.txt",inputs)
    font = "PASS: exact original diagnostic font in linked and converted images: "+p.sha(p.make_font())+"\n"
    write("font-audit.txt",font)
    runtime = {Path(n).name:digest[n] for n in names if n.startswith("/usr/local/xenon/")}
    with patch.object(p,"source_receipt",return_value={"reviewed":{"git_blob":"1"*40}}), \
         patch.object(p,"RUNTIME_SHA256",runtime):
        def check():
            return p.correlate(build, build, commit)
        manifest = check()
        assert manifest["status"]=="compile_static_only" and manifest["link_inputs"]==digest
        assert len(manifest["pending"])==3 and manifest["outputs"]["native-probe.elf"]==p.sha(linked)
        def change(name, old, new):
            write(name,new)
            try:
                reject(check)
            finally:
                write(name,old)
        change("receipt.txt",receipt,receipt.replace(commit,"2"*40))
        change("receipt.txt",receipt,receipt.replace(p.UPSTREAM,"3"*40))
        change("receipt.txt",receipt,receipt.replace(p.IMAGE,"unknown"))
        change("receipt.txt",receipt,receipt+f"project_commit={commit}\n")
        change("receipt.txt",receipt,receipt.replace("image_id=sha256:", "image_id="))
        change("receipt.txt",receipt,receipt.replace(p.IMAGE_ID,"sha256:"+"b"*64))
        change("receipt.txt",receipt,receipt.replace(p.sha(linked),"0"*64))
        change("receipt.txt",receipt,receipt+f"{p.sha(linked)}  build/native-candidate/native-probe.elf\n")
        change("receipt.txt",receipt,receipt.replace(digest[crt[0]],"0"*64))
        change("link-inputs.txt",inputs,inputs+inputs.splitlines()[0]+"\n")
        change("link-inputs.txt",inputs,inputs.replace(inputs.splitlines()[0]+"\n",""))
        change("link-inputs.txt",inputs,inputs+"0"*64+"  ./unknown.o\n")
        change("link-inputs.txt",inputs,inputs.replace(digest[crt[0]],"0"*64))
        change("link-inputs.txt",inputs,inputs.replace(digest[arch[1]],"0"*64))
        change("link-members.txt",member_text,member_text.replace(m["map_sha256"],"0"*64))
        change("link-members.txt",member_text,member_text.replace(p.MAP_PASS,"FAIL"))
        change("audit.txt",audit,audit.replace(p.PASS,"FAIL"))
        change("font-audit.txt",font,font.replace(p.sha(p.make_font()),"0"*64))
        change("native-probe.elf",linked.decode(),"changed bytes")
        change("link-map.txt",map_text,map_text+"\n")
        reject(lambda: p.correlate(build,build,"wrong"))
        assert check()==manifest
    odd = {**m,"archives":{**m["archives"],"/sdk/unexpected.a":{}}}
    reject(lambda:p.input_receipt(inputs+"0"*64+"  /sdk/unexpected.a\n",odd))
    odd = {**m,"direct_objects":{**m["direct_objects"],"/sdk/unexpected.o":{}}}
    reject(lambda:p.input_receipt(inputs+"0"*64+"  /sdk/unexpected.o\n",odd))

print(f"PASS: native provenance correlation and reviewed-source identity; {rejected} invalid evidence cases rejected")
