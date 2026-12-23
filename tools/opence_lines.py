#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Which lines of this fork's files are OpenCE's AGPL code (docs/license.md,
"This fork's own code").

This fork's own code is GPL-3.0-or-later, so that ChupathingyCE can take it.
What it can't take under the GPL is OpenCE's work since OpenCE changed to the
AGPL (2026-10-19, 4b09168e7). In a file both have worked on, this tells the
two apart: it prints the lines found in OpenCE's code from after the change
and neither in OpenCE's from before it (CC0) nor in ChupathingyCE's (GPL).

    git fetch https://github.com/OpenCommunityEdition/OpenCE main:refs/upstream/opence
    git fetch https://github.com/ChupathingyCE/chupathingyce main:refs/upstream/chupa
    python tools/opence_lines.py port/linux/game/network_distributed.c
    python tools/opence_lines.py --headers

A guide, not a verdict: lines are compared by their text (short ones left
out), so a common idiom can be listed that nobody copied, and a line OpenCE
wrote and this fork then changed is not. Look at what is around a listed line.
--headers checks that no file marked GPL-3.0-or-later has more than a stray
few such lines."""

import argparse
import re
import subprocess
import sys

ROOT_OF_AGPL = "4b09168e7"
SHORTEST = 28
CODE = re.compile(r"\.(c|h|inl|cpp|m|mm|py|js|mjs|ts|java|html|css|rs|sh|ps1|xml|yml)$")
MARK = b"SPDX-License-Identifier: GPL-3.0-or-later"


def git(*arguments, data=None):
    return subprocess.run(["git", *arguments], input=data, stdout=subprocess.PIPE, check=True).stdout


def plain(line):
    return re.sub(r"\s+", " ", line.strip())


def lines_of(data):
    return {text for text in map(plain, data.decode("utf-8", "replace").split("\n")) if len(text) >= SHORTEST}


def tree_lines(revision):
    """every line of a revision's own code"""
    paths = [path for path in git("ls-tree", "-r", "--name-only", revision).decode().splitlines()
             if CODE.search(path) and "third_party" not in path]
    data = git("cat-file", "--batch", data="".join(f"{revision}:{path}\n" for path in paths).encode())
    found, at = set(), 0
    while at < len(data):
        end = data.index(b"\n", at)
        size = int(data[at:end].split()[-1])
        found |= lines_of(data[end + 1:end + 1 + size])
        at = end + 1 + size + 1
    return found


def opence_only(opence, chupa):
    log = git("log", "-p", "--no-merges", "--format=", f"{ROOT_OF_AGPL}..{opence}", "--", "port", "source", "tools",
              "services").decode("utf-8", "replace")
    added = {text for text in (plain(line[1:]) for line in log.split("\n") if line.startswith("+"))
             if len(text) >= SHORTEST}
    return (tree_lines(opence) | added) - tree_lines(f"{ROOT_OF_AGPL}^") - tree_lines(chupa)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("files", nargs="*")
    parser.add_argument("--opence", default="refs/upstream/opence", help="OpenCE's main")
    parser.add_argument("--chupa", default="refs/upstream/chupa", help="ChupathingyCE's main")
    parser.add_argument("--headers", action="store_true", help="check the files marked GPL-3.0-or-later")
    arguments = parser.parse_args()
    if not arguments.files and not arguments.headers:
        parser.error("name a file, or --headers")
    for revision in (arguments.opence, arguments.chupa):
        if subprocess.run(["git", "rev-parse", "-q", "--verify", f"{revision}^{{commit}}"], stdout=subprocess.DEVNULL).returncode:
            parser.error(f"{revision} is not here: fetch both upstreams first (--help says how), "
                         "or name them with --opence and --chupa")
    theirs = opence_only(arguments.opence, arguments.chupa)
    for path in arguments.files:
        text = open(path, "rb").read().decode("utf-8", "replace").split("\n")
        listed = [(number, line) for number, line in enumerate(text, 1) if plain(line) in theirs]
        print(f"{path}: {len(listed)} of {len(text)} lines")
        for number, line in listed:
            print(f"{number}: {line.rstrip()}")
    bad = 0
    if arguments.headers:
        for path in git("ls-files", "-z").decode().split("\0"):
            if not path or "third_party" in path or not CODE.search(path):
                continue
            data = open(path, "rb").read()
            # (one naming its authors has their own word for it:
            # docs/permissions.md)
            if MARK not in data[:4096] or b"SPDX-FileCopyrightText" in data[:4096]:
                continue
            mine = lines_of(data)
            shared = mine & theirs
            if len(shared) > max(5, len(mine) // 20):
                print(f"{path}: {len(shared)} of {len(mine)} lines are OpenCE's")
                bad += 1
        print("the headers are right" if not bad else f"{bad} files to look at")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
