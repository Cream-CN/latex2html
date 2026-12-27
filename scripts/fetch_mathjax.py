#!/usr/bin/env python3
# Copyright (C) 2026 latex2html contributors
# SPDX-License-Identifier: GPL-3.0-only
"""Fetch and verify the pinned MathJax tex-svg build and its license."""

import base64
import hashlib
import io
import json
import pathlib
import sys
import tarfile
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "third_party" / "mathjax"


def main() -> int:
    version = sys.argv[1] if len(sys.argv) > 1 else "3.2.2"
    meta_url = f"https://registry.npmjs.org/mathjax/{version}"
    with urllib.request.urlopen(meta_url, timeout=60) as resp:
        meta = json.load(resp)
    integrity = meta["dist"]["integrity"]
    algo, expected_b64 = integrity.split("-", 1)
    tarball_url = meta["dist"]["tarball"]
    with urllib.request.urlopen(tarball_url, timeout=120) as resp:
        tar_bytes = resp.read()
    actual_b64 = base64.b64encode(hashlib.new(algo, tar_bytes).digest()).decode("ascii")
    if actual_b64 != expected_b64:
        raise SystemExit(f"SRI mismatch: expected {expected_b64}, got {actual_b64}")
    with tarfile.open(fileobj=io.BytesIO(tar_bytes), mode="r:gz") as tf:
        js = tf.extractfile("package/es5/tex-svg.js").read()
        lic = tf.extractfile("package/LICENSE").read()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    (OUT_DIR / "tex-svg.js").write_bytes(js)
    (OUT_DIR / "LICENSE").write_bytes(lic)
    print(f"mathjax {version}: tex-svg.js {len(js)} bytes, sha256={hashlib.sha256(js).hexdigest()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
