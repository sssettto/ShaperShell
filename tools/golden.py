"""Golden answers for ShaperShell's state extraction, from the reference Python tool.

Usage: python3 -I tools/golden.py <out.csv> <folder>...
Writes "relative path,md5,modules" for every .fst/.fxp under each folder (subfolders included,
macOS '._' files skipped); md5 is of sbstate.state_from_fst(file), or NONE if it fails; modules is the
';'-joined list ShaperBox's library stores (sbinstall.custom: visible modules, time first).
Paths are relative to the folder given.
"""
import csv, hashlib, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scripts", "shaperbox"))
from sbstate import state_from_fst, info
from sbinstall import custom


def rows(folder):
    for dp, _, fs in os.walk(folder):
        for f in sorted(fs):
            if f.startswith("._") or os.path.splitext(f)[1].lower() not in (".fst", ".fxp"):
                continue
            p = os.path.join(dp, f)
            try:
                blob = state_from_fst(p)
                md5, mods = hashlib.md5(blob).hexdigest(), ";".join(custom(info(blob)))
            except Exception:
                md5, mods = "NONE", ""
            yield os.path.relpath(p, folder), md5, mods


if __name__ == "__main__":
    out, folders = sys.argv[1], sys.argv[2:]
    with open(out, "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        n = 0
        for folder in folders:
            for r in rows(folder):
                w.writerow(r); n += 1
    print(n, "rows")
