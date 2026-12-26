#!/usr/bin/env python3
"""Verify the exact package contents and a signature from this PC's existing Tempest key."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import tomllib
import zipfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(package, built_dll=None):
    local = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home()/".config")/"com.lowrezstudio.tempest"
    key = local/"keys"/"tempest.pub"
    require(key.read_bytes() == (local/"signing"/"tempest.pub").read_bytes(), "Local public keys don't match")
    dll_name = "dlls/64/WolperPerformance.dll"
    payload = {"manifest.toml", "README.md", "icon.png", "SIGNER.pub", dll_name}
    with zipfile.ZipFile(package) as z:
        require(sorted(z.namelist()) == sorted(payload | {"CHECKSUMS", "CHECKSUMS.asc"}), "Unexpected files")
        require(all(0 < item.file_size < 16 * 1024**2 for item in z.infolist()), "Unexpected file size")
        require(z.read("SIGNER.pub").strip() == key.read_bytes().strip(), "Wrong package signer")
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)
            checksums = path/"CHECKSUMS"
            checksums.write_bytes(z.read("CHECKSUMS"))
            signature = path/"CHECKSUMS.asc"
            signature.write_bytes(z.read("CHECKSUMS.asc"))
            ring = path/"trusted.gpg"
            subprocess.run(["gpg", "--no-options", "--batch", "--homedir", folder,
                            "--output", ring, "--dearmor", key], check=True)
            subprocess.run(["gpgv", "--homedir", folder, "--keyring", ring, signature, checksums], check=True)
            lines = sorted(checksums.read_text(encoding="utf-8-sig").splitlines())
            expected = sorted(f"{hashlib.sha256(z.read(f)).hexdigest()} {f}" for f in payload)
            require(lines == expected, "The signed file list or file hashes differ")
        if built_dll:
            require(z.read(dll_name) == Path(built_dll).read_bytes(), "Packaged DLL differs from the build")
        manifest = tomllib.loads(z.read("manifest.toml").decode("utf-8-sig"))
        mod = manifest["mod"]
        require(mod["id"] == "wolper-performance-proton" and mod["incompatible"] == ["wolper-performance"],
                "Unexpected mod ID or missing conflict rule")
        require(manifest["build"]["format"] == 3, "Wrong format")
        print(f"Verified the local signature and all {len(payload)} payload files for {mod['id']} {mod['version']}")


if __name__ == "__main__":
    verify(*sys.argv[1:])
