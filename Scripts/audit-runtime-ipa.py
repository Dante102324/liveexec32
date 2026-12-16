#!/usr/bin/env python3
"""Audit a built LiveExec32 IPA on macOS, without extracting its bundle."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import plistlib
import re
import stat
import subprocess
import tempfile
import zipfile


HOST_FRAMEWORKS = ("LiveExec32Shared", "LC32HelpUI")
GUEST_FRAMEWORKS = ("LC32", "Foundation", "AudioToolbox", "OpenGLES", "UIKit")


def read_member(archive, path):
    entries = [entry for entry in archive.infolist() if entry.filename == path]
    if len(entries) != 1:
        raise ValueError(f"expected exactly one {path}")
    entry = entries[0]
    if entry.is_dir() or stat.S_ISLNK(entry.external_attr >> 16):
        raise ValueError(f"expected a regular file at {path}")
    return archive.read(entry)


def architectures(data):
    # Let Apple's tool read the Mach-O headers, including universal guest dyld.
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "image"
        path.write_bytes(data)
        result = subprocess.run(["xcrun", "lipo", "-archs", str(path)],
                                capture_output=True, text=True, check=True)
        return result.stdout.split()


def audit(ipa, commit):
    with zipfile.ZipFile(ipa) as archive:
        plists = [entry.filename for entry in archive.infolist()
                  if re.fullmatch(r"Payload/[^/]+\.app/Info\.plist", entry.filename)]
        if len(plists) != 1:
            raise ValueError("expected exactly one top-level app Info.plist")
        root = plists[0].rsplit("/", 1)[0]
        info = plistlib.loads(read_member(archive, plists[0]))
        if (info.get("LC32BitTranslationLayer") is not True
                or info.get("CFBundleExecutable") != "LiveExec32"
                or info.get("CFBundleSupportedPlatforms") != ["iPhoneOS"]):
            raise ValueError("expected the LiveContainer iPhoneOS runtime bundle")

        images = {}

        def check_image(relative, expected, allow_other=False):
            data = read_member(archive, f"{root}/{relative}")
            try:
                archs = architectures(data)
            except subprocess.CalledProcessError as error:
                raise ValueError(f"{relative}: cannot read Mach-O: {error.stderr.strip()}") from error
            if not set(archs).intersection(expected) or (not allow_other and len(archs) != 1):
                raise ValueError(f"{relative}: expected {expected}, found {archs}")
            images[relative] = archs
            return data

        check_image("LiveExec32", ("arm64",))
        for name in HOST_FRAMEWORKS:
            bundle = f"Frameworks/{name}.framework"
            framework = plistlib.loads(read_member(archive, f"{root}/{bundle}/Info.plist"))
            if (framework.get("CFBundleExecutable") != name
                    or framework.get("CFBundleShortVersionString") != info["CFBundleShortVersionString"]):
                raise ValueError(f"{name}: executable or release version mismatch")
            binary = check_image(f"{bundle}/{name}", ("arm64",))
            # log.m embeds the short commit as a C string in the shared runtime.
            if name == "LiveExec32Shared" and (commit[:7] + "\0").encode("ascii") not in binary:
                raise ValueError("LiveExec32Shared does not contain the expected startup commit")

        check_image("RootFS/usr/lib/dyld", ("armv7", "armv7s"), allow_other=True)
        for name in GUEST_FRAMEWORKS:
            check_image(f"RootFS/System/Library/Frameworks/{name}.framework/{name}", ("armv7s",))

    with ipa.open("rb") as file:
        sha256 = hashlib.sha256()
        for chunk in iter(lambda: file.read(1024 * 1024), b""):
            sha256.update(chunk)
    return {
        "commit": commit,
        "ipa": ipa.name,
        "sha256": sha256.hexdigest(),
        "bundle_id": info["CFBundleIdentifier"],
        "version": info["CFBundleShortVersionString"],
        "build": info["CFBundleVersion"],
        "frame_diagnostics": os.environ.get("LC32_FRAME_DIAGNOSTICS", "0") == "1",
        "architectures": images,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ipa", type=Path)
    parser.add_argument("--commit", required=True, help="full Git commit for this build")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        parser.error("--commit must be a full Git SHA")
    try:
        report = audit(args.ipa, args.commit)
        args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    except (KeyError, OSError, ValueError, plistlib.InvalidFileException, zipfile.BadZipFile) as error:
        parser.exit(1, f"IPA audit failed: {error}\n")
    print(f"IPA audit passed: {report['ipa']} (SHA-256 {report['sha256']})")


if __name__ == "__main__":
    main()
