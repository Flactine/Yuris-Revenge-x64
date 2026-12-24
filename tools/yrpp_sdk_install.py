# SPDX-License-Identifier: GPL-3.0-or-later
"""Stage public headers in a NEW directory. Never merge over a provider tree."""
import argparse
import hashlib
from pathlib import Path
import re
from zipfile import ZipFile


def stage(archive, expected, destination, legacy_names=False):
    # Validate the exact bytes being consumed, including the manifest itself.
    files = {}
    with archive.open("rb") as stream:
        if hashlib.sha256(stream.read()).hexdigest() != expected.lower():
            raise ValueError("archive SHA256 mismatch")
        stream.seek(0)
        with ZipFile(stream) as package:
            names = package.namelist()
            if len(names) != len(set(n.casefold() for n in names)):
                raise ValueError("duplicate archive member")
            lines = package.read("SHA256SUMS").decode("utf-8").splitlines()
            manifest = {name: digest for digest, name in (v.split("  ", 1) for v in lines)}
            if len(lines) != len(manifest) or set(manifest) != set(names) - {"SHA256SUMS"}:
                raise ValueError("invalid SDK manifest")
            for name, digest in manifest.items():
                if not name.startswith("sdk/"):
                    continue
                leaf = name[4:]
                if not re.fullmatch(r"[A-Za-z0-9_]+\.(h|hpp|inc)", leaf):
                    raise ValueError(f"invalid SDK path: {name}")
                data = package.read(name)
                if hashlib.sha256(data).hexdigest() != digest:
                    raise ValueError(f"invalid digest: {name}")
                files[leaf] = data
    if not {"extension.h", "yrpp_sdk.hpp", "yrpp_contracts.inc"} <= files.keys():
        raise ValueError("incomplete SDK")
    if legacy_names:
        for stem in ("selected_display", "cameo_order", "sw_sidebar"):
            api = stem + "_api.h"
            if api not in files or stem + ".h" in files:
                raise ValueError(f"ambiguous include: {api}")
            files[stem + ".h"] = f'#pragma once\n#include "{api}"\n'.encode()
    destination.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        with (destination / name).open("xb") as out:
            out.write(data)
    return len(files)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("sha256")
    parser.add_argument("destination", type=Path)
    parser.add_argument("--legacy-names", action="store_true",
                        help="add three forwarding headers, never private provider declarations")
    args = parser.parse_args()
    print(stage(args.archive, args.sha256, args.destination, args.legacy_names), "files staged")
