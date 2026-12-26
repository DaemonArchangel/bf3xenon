"""Resolve *metadata only* for the public Free60 compiler candidate.

No container pull, layer extraction or execution. A digest identifies bytes;
it does not establish that the publisher or compiler is trustworthy.
"""
import hashlib
import json
import re
import urllib.request

REPO = "free60/toolchain"
REGISTRY = "https://registry-1.docker.io/v2/" + REPO
ACCEPT = ", ".join((
    "application/vnd.oci.image.index.v1+json",
    "application/vnd.oci.image.manifest.v1+json",
    "application/vnd.docker.distribution.manifest.list.v2+json",
    "application/vnd.docker.distribution.manifest.v2+json",
))
LIMIT = 4 * 1024 * 1024


def read(url, headers=None):
    with urllib.request.urlopen(urllib.request.Request(url, headers=headers or {}),
                                timeout=30) as response:
        body = response.read(LIMIT + 1)
        if len(body) > LIMIT:
            raise ValueError("Registry metadata exceeds limit")
        return body, response.headers.get("Docker-Content-Digest")


def verify(body, digest):
    if not isinstance(digest, str) or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
        raise ValueError("Expected a SHA-256 registry identity")
    if "sha256:" + hashlib.sha256(body).hexdigest() != digest:
        raise ValueError("Registry digest mismatch")
    return digest


def resolve():
    auth, _ = read("https://auth.docker.io/token?service=registry.docker.io"
                   "&scope=repository:free60/toolchain:pull")
    headers = {"Authorization": "Bearer " + json.loads(auth)["token"], "Accept": ACCEPT}
    body, digest = read(REGISTRY + "/manifests/latest", headers)
    root = verify(body, digest)
    manifest = json.loads(body)
    if "manifests" in manifest:
        matches = [m for m in manifest["manifests"]
                   if m.get("platform", {}).get("os") == "linux"
                   and m.get("platform", {}).get("architecture") == "amd64"]
        if len(matches) != 1:
            raise ValueError("Expected exactly one linux/amd64 candidate")
        digest = matches[0]["digest"]
        if not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
            raise ValueError("Invalid descriptor")
        body, returned = read(REGISTRY + "/manifests/" + digest, headers)
        verify(body, digest)
        if returned != digest:
            raise ValueError("Registry returned a different descriptor")
        manifest = json.loads(body)
    else:
        digest = root
    config = manifest["config"]["digest"]
    if not re.fullmatch(r"sha256:[0-9a-f]{64}", config):
        raise ValueError("Invalid config descriptor")
    body, _ = read(REGISTRY + "/blobs/" + config, headers)
    verify(body, config)
    metadata = json.loads(body)
    if metadata.get("os") != "linux" or metadata.get("architecture") != "amd64":
        raise ValueError("Candidate is not linux/amd64")
    layers = [layer["digest"] for layer in manifest["layers"]]
    if not layers or not all(re.fullmatch(r"sha256:[0-9a-f]{64}", l) for l in layers):
        raise ValueError("Missing or invalid layer identities")
    return {"repository": "docker.io/" + REPO, "tag_observed": "latest",
            "root_digest": root, "manifest_digest": digest, "config_digest": config,
            "declared_layer_digests": layers, "os": metadata["os"],
            "architecture": metadata["architecture"], "created": metadata.get("created"),
            "labels": (metadata.get("config", {}) or {}).get("Labels"),
            "scope": "metadata identity only; layers not fetched or executed"}


if __name__ == "__main__":
    print(json.dumps(resolve(), indent=2, sort_keys=True))
