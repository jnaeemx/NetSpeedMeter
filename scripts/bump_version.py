#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
"""Raise the version number and turn "## [Unreleased]" in CHANGELOG.md into its release notes.

Usage:
  python3 scripts/bump_version.py minor      # 1.2.0 -> 1.3.0   (shown as v1.3)  new features
  python3 scripts/bump_version.py patch      # 1.2.0 -> 1.2.1   (shown as v1.2.1) small fixes
  python3 scripts/bump_version.py major      # 1.4.2 -> 2.0.0   (shown as v2.0)  big changes
  python3 scripts/bump_version.py 1.5.0      # a specific, higher number
  add --dry-run to only print the new number

Prints the new version (e.g. 1.3.0). Used by the Release workflow; works locally too.
"""
import datetime
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VERSION_FILE = os.path.join(ROOT, "VERSION")
CHANGELOG = os.path.join(ROOT, "CHANGELOG.md")


def parse(v):
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", v.strip())
    if not m:
        sys.exit("error: version must look like 1.2.0, got '%s'" % v.strip())
    return tuple(int(x) for x in m.groups())


def main():
    args = [a for a in sys.argv[1:] if a != "--dry-run"]
    dry = "--dry-run" in sys.argv
    if len(args) != 1:
        sys.exit(__doc__)
    kind = args[0]
    cur = parse(open(VERSION_FILE, encoding="utf-8").read())
    if kind == "major":
        new = (cur[0] + 1, 0, 0)
    elif kind == "minor":
        new = (cur[0], cur[1] + 1, 0)
    elif kind == "patch":
        new = (cur[0], cur[1], cur[2] + 1)
    else:
        new = parse(kind)
        if new <= cur:
            sys.exit("error: %s is not higher than the current version %s" % (kind, ".".join(map(str, cur))))
    version = ".".join(map(str, new))
    if dry:
        print(version)
        return

    text = open(CHANGELOG, encoding="utf-8").read()
    m = re.search(r"^## \[Unreleased\][^\n]*\n", text, re.M)
    if not m:
        sys.exit("error: CHANGELOG.md needs a '## [Unreleased]' section for the release notes")
    nxt = re.search(r"^## \[", text[m.end():], re.M)
    section = text[m.end(): m.end() + nxt.start()] if nxt else text[m.end():]
    if not re.search(r"^\s*- ", section, re.M):
        print("::warning::The '## [Unreleased]' section in CHANGELOG.md is empty, "
              "so the release notes will be short.", file=sys.stderr)
    today = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")
    text = text[:m.end()] + "\n## [%s] - %s\n" % (version, today) + text[m.end():]
    open(CHANGELOG, "w", encoding="utf-8").write(text)
    open(VERSION_FILE, "w", encoding="utf-8").write(version + "\n")
    print(version)


if __name__ == "__main__":
    main()
