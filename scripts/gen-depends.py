#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Print runtime package dependencies for one staged KDE Connect package root."""

import os
import re
import subprocess
import sys
from pathlib import Path


def needed_sonames(path: Path):
    try:
        output = subprocess.check_output(
            ["readelf", "-dW", str(path)],
            text=True,
            stderr=subprocess.DEVNULL,
        )
    except (OSError, subprocess.CalledProcessError):
        return []
    result = []
    for line in output.splitlines():
        if "NEEDED" not in line:
            continue
        match = re.search(r"\[([^\]]+)\]", line)
        if match:
            result.append(match.group(1))
    return result


def ldconfig_paths():
    paths = {}
    output = None
    for command in ("ldconfig", "/sbin/ldconfig", "/usr/sbin/ldconfig"):
        try:
            output = subprocess.check_output([command, "-p"], text=True)
            break
        except (OSError, subprocess.CalledProcessError):
            continue
    if output is None:
        return paths
    for line in output.splitlines():
        fields = line.split()
        if "=>" not in fields:
            continue
        index = fields.index("=>")
        if index == 0 or index + 1 >= len(fields):
            continue
        paths.setdefault(fields[0], fields[index + 1])
    return paths


def main():
    if len(sys.argv) != 2:
        print("usage: gen-depends.py <stage-root>", file=sys.stderr)
        return 2

    root = Path(sys.argv[1])
    sonames = set()
    for path in root.joinpath("usr").rglob("*"):
        if not path.is_file() or path.is_symlink():
            continue
        try:
            with path.open("rb") as handle:
                if handle.read(4) != b"\x7fELF":
                    continue
        except OSError:
            continue
        sonames.update(needed_sonames(path))

    library_paths = ldconfig_paths()
    owners = set()
    for soname in sorted(sonames):
        if soname.startswith("libkdeconnectcore.so."):
            continue

        library = library_paths.get(soname)
        if not library:
            print(f"warning: system library not found: {soname}", file=sys.stderr)
            continue

        real_path = os.path.realpath(library)
        try:
            output = subprocess.check_output(
                ["dpkg", "-S", real_path],
                text=True,
                stderr=subprocess.DEVNULL,
            )
        except (OSError, subprocess.CalledProcessError):
            print(f"warning: no package owns {soname}: {real_path}", file=sys.stderr)
            continue

        owner = output.splitlines()[0].split(":", 1)[0].strip()
        if owner:
            owners.add(owner)

    # The daemon can use the Wayland QPA plugin depending on the session;
    # this library is loaded by Qt at runtime and is not a DT_NEEDED entry.
    for runtime_package in ("dbus", "qt6-wayland"):
        if subprocess.run(
            ["dpkg-query", "-W", "-f=${Status}", runtime_package],
            text=True,
            capture_output=True,
        ).returncode == 0:
            owners.add(runtime_package)

    print(", ".join(sorted(owners)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
