"""ShaperBox 3 state: pull it out of an FL .fst, and read what the preset database needs."""
import os, re, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vtree import parse

MAGIC = b"#zip#\0"
NOT_MODULES = {"PluginStateMetaData", "MidiState", "AudioTriggerState"}


def state_from_fst(path: str) -> bytes:
    """The '#zip#…' blob ShaperBox saved, exactly as stored inside the .fst."""
    b = open(path, "rb").read()
    i = b.find(MAGIC)
    if i < 0:
        raise ValueError("no ShaperBox state in file")
    z = zlib.decompressobj()
    z.decompress(b[i + 6:])
    if not z.eof:
        raise ValueError("state is truncated")
    end = len(b) - len(z.unused_data)
    return b[i:end]


def info(blob: bytes) -> dict:
    """name, version and visible modules (in slot order) of a '#zip#' state."""
    root, end = parse(zlib.decompress(blob[6:]))
    if root["type"] != "PluginState":
        raise ValueError("not a ShaperBox state")
    meta = next((c for c in root["children"] if c["type"] == "PluginStateMetaData"), None)
    product = None
    if meta:
        for s in meta["children"]:
            if s["props"].get("id") == "productName":
                product = s["props"].get("value")
    mods, vis = [], []
    for c in root["children"]:
        if c["type"].endswith("State") and c["type"] not in NOT_MODULES:
            mods.append(c["props"]["id"])
            f = {g["props"].get("id"): g["props"].get("value") for g in c["children"]}
            if f.get("VISIBLE"):
                vis.append(c["props"]["id"])
    return {"name": root["props"].get("ProgramName", ""), "version": int(root["props"].get("version", 0)),
            "product": product, "modules": mods, "visible": vis}
