#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""List Soong module references in a git tree that a target AOSP tree lacks.

Static and approximate: scans Android.bp files of REV in a git repository for
module references (dependency lists, `defaults`, `tools` and ":module" source
references) and reports those not defined by the repository itself or listed
in --known (one module name per line, e.g. every `name:` in the target tree).

Usage: bp_refs.py --git DIR --rev REV [--rev REV2 --git DIR2 ...] --known FILE
"""
import argparse
import re
import subprocess
from collections import defaultdict

LIST_KEYS = ("shared_libs", "static_libs", "header_libs", "whole_static_libs", "defaults",
             "tools", "generated_headers", "generated_sources", "runtime_libs",
             "export_header_lib_headers", "export_generated_headers", "required",
             "host_required", "target_required", "export_static_lib_headers",
             "export_shared_lib_headers", "data_libs", "data_bins", "tool_files", "deps")
LIST_RE = re.compile(r"\b(%s)\s*:\s*\[([^\]]*)\]" % "|".join(LIST_KEYS), re.S)
COLON_RE = re.compile(r'"\s*:([A-Za-z0-9_.+\-]+)(?:\{[^}]*\})?\s*"')
NAME_RE = re.compile(r'^\s*name\s*:\s*"([^"]+)"', re.M)
STR_RE = re.compile(r'"([^"]+)"')


def git(repo, *args):
    return subprocess.run(["git", "-C", repo, *args], capture_output=True, text=True, check=True).stdout


def scan(repo, rev):
    files = [f for f in git(repo, "ls-tree", "-r", "--name-only", rev).splitlines() if f.endswith("Android.bp")]
    defined, refs = set(), defaultdict(set)
    for f in files:
        text = git(repo, "show", f"{rev}:{f}")
        text = re.sub(r"//[^\n]*", "", text)
        defined.update(NAME_RE.findall(text))
        for key, body in LIST_RE.findall(text):
            for name in STR_RE.findall(body):
                name = name.lstrip(":").split("{")[0]
                if "/" in name or "." in name and name.endswith((".cc", ".cpp", ".h", ".c", ".S", ".txt", ".json", ".xml", ".py")):
                    continue
                refs[name].add(f"{f}:{key}")
        for name in COLON_RE.findall(text):
            refs[name].add(f"{f}:src")
    return defined, refs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--git", action="append", required=True)
    ap.add_argument("--rev", action="append", required=True)
    ap.add_argument("--known", required=True)
    a = ap.parse_args()
    known = set(open(a.known).read().split())
    defined, refs = set(), defaultdict(set)
    for repo, rev in zip(a.git, a.rev):
        d, r = scan(repo, rev)
        defined |= d
        for k, v in r.items():
            refs[k] |= {f"{rev}:{x}" for x in v}
    missing = sorted(n for n in refs if n not in defined and n not in known)
    for n in missing:
        where = sorted(refs[n])
        print(f"{n}\t{len(where)}\t{where[0]}")
    print(f"# {len(missing)} unresolved of {len(refs)} referenced; {len(defined)} defined by scanned trees")


if __name__ == "__main__":
    main()
