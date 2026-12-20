"""List every ShaperBox .fst with the name it will get in ShaperBox; drop exact duplicates."""
import unicodedata, glob, hashlib, json, os, re, sqlite3, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sbstate import state_from_fst, info

TAGS = [("SPACELOVE", "SPACELOVE"), ("GOXAN", "GOXAN"), ("AUDiOTRAUMA", "AUDiOTRAUMA"), ("MUSIQUE", "MUSIQUE"),
        ("EUROPE", "EUROPE"), ("Life's Good", "Life's Good"), ("BLOSSOM", "BLOSSOM")]
def display_name(stem: str, tag) -> str:
    """The name shown in ShaperBox: file name without pack decorations, bank tag at the end."""
    s = unicodedata.normalize("NFC", stem).strip()
    s = re.sub(r"^\[SHAPERBOX\]\s*", "", s, flags=re.I)
    if tag == "SPACELOVE":  # "。.☆･' SH3 - 404 [エクソディア]" -> "404"
        s = re.sub(r"^.*?SH3 - ", "", s).replace(unicodedata.normalize("NFC", "[エクソディア]"), "").strip()
    if tag and not s.lower().endswith(f"[{tag.lower()}]"):
        s = f"{s} [{tag}]"
    return s


SOURCES = ["/Volumes/SANDISK USB/banks/shaperbox", os.path.expanduser("~/Documents/Cableguys/ShaperBox 3/Presets")]


def catalog(existing_states=()):
    seen = {hashlib.md5(s).hexdigest() for s in existing_states}
    out, dupes, first = [], [], {}
    for base in SOURCES:
        for d, ds, fs in os.walk(base):
            ds.sort()
            for f in sorted(fs):
                if not f.lower().endswith(".fst") or f.startswith("._"):
                    continue
                p = os.path.join(d, f)
                rel = os.path.relpath(p, base)
                tag = next((t for k, t in TAGS if k.lower() in rel.lower()), None)
                blob = state_from_fst(p)
                key = hashlib.md5(blob).hexdigest()
                stem = os.path.splitext(f)[0]
                name = display_name(stem, tag)
                if key in seen:
                    dupes.append((p, name, key)); continue
                seen.add(key); first[key] = p
                out.append({"src": p, "bank": tag, "name": name, "version": info(blob)["version"]})
    return out, [(p, n, first.get(k)) for p, n, k in dupes]


if __name__ == "__main__":
    lib = os.path.expanduser("~/Library/Cableguys/ShaperBox3")
    existing = []
    for d, _, fs in os.walk(lib):
        existing += [open(os.path.join(d, f), "rb").read() for f in fs if f.endswith(".dat")]
    out, dupes = catalog(existing)
    B = "/Volumes/SANDISK USB/banks/shaperbox"
    json.dump(out, open(sys.argv[1], "w"), ensure_ascii=False, indent=1)
    from collections import Counter
    print(len(out), "to add;", len(dupes), "duplicates skipped")
    print(Counter(e["bank"] for e in out))
    print("untagged:", [e["src"] for e in out if not e["bank"]][:5])
    names = Counter(e["name"] for e in out); print("repeated names:", [n for n, c in names.items() if c > 1][:10])
    print("dupe examples:", [(os.path.relpath(p, B), os.path.relpath(o, B) if o else "already in ShaperBox") for p, _, o in dupes[:3] + dupes[-2:]])
    print("samples:", [e["name"] for e in out[::90]])
