"""Add ShaperBox 3 states to ShaperBox's own preset library, the way ShaperBox saves a preset.

Library = ~/Library/Cableguys/ShaperBox3: presets.db (row in `presets` + pending rows in `queue`)
and <h0>/<h1>/<hash>.dat holding the '#zip#' state. Every added hash is logged so undo() can remove it.
"""
import json, os, sqlite3, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sbstate import info

ALIAS = {"dynamics": "compressor"}


def custom(i: dict) -> list:
    """The module list ShaperBox stores for a preset: its visible modules, 'time' first."""
    mods = [ALIAS.get(m, m) for m in i["visible"]]
    return sorted(mods, key=lambda m: m != "time")


def _dat(lib, h):
    return os.path.join(lib, h[0], h[1], h + ".dat")


def install(lib: str, items: list, log_path: str, timeout: float = 5.0) -> list:
    """items: [(display name, '#zip#' state)]. All rows go in one transaction; returns the new hashes."""
    db = sqlite3.connect(os.path.join(lib, "presets.db"), timeout=timeout, isolation_level=None)
    try:
        try:
            db.execute("begin immediate")
        except sqlite3.OperationalError as e:
            raise RuntimeError(f"ShaperBox's preset database is in use ({e}); quit Ableton/FL first") from e
        hashes, written = [], []
        try:
            with open(log_path, "a", encoding="utf-8") as log:
                for name, blob in items:
                    i = info(blob)
                    h = uuid.uuid4().hex
                    p = _dat(lib, h)
                    os.makedirs(os.path.dirname(p), exist_ok=True)
                    log.write(json.dumps({"hash": h, "name": name}, ensure_ascii=False) + "\n"); log.flush()
                    with open(p, "xb") as f:
                        f.write(blob); f.flush(); os.fsync(f.fileno())
                    written.append(p)
                    mods = ",".join(custom(i))
                    db.execute("insert into presets(hash,name,author,liked,version,custom) values(?,?,?,?,?,?)",
                               (h, name, "", "0", i["version"], mods))
                    q = [("new__begin", "", "")] + [("new__part", c, v) for c, v in
                         (("author", ""), ("custom", mods), ("liked", "0"), ("name", name), ("version", str(i["version"])))] \
                        + [("new__end", "", "")]
                    db.executemany("insert into queue(command,table_name,row_key,row_subkey,column,value,state) "
                                   "values(?,'presets',?,'',?,?,0)", [(c, h, col, v) for c, col, v in q])
                    hashes.append(h)
            db.execute("commit")
        except BaseException:
            db.execute("rollback")
            for p in written:
                os.remove(p)  # our own just-written files; the database never referenced them
            raise
        return hashes
    finally:
        db.close()


def rename(lib: str, names: dict, timeout: float = 5.0) -> int:
    """names: {hash: new name}. Updates the preset row and its pending 'name' queue entry."""
    db = sqlite3.connect(os.path.join(lib, "presets.db"), timeout=timeout, isolation_level=None)
    try:
        try:
            db.execute("begin immediate")
        except sqlite3.OperationalError as e:
            raise RuntimeError(f"ShaperBox's preset database is in use ({e}); quit Ableton/FL first") from e
        n = 0
        for h, name in names.items():
            n += db.execute("update presets set name=? where hash=?", (name, h)).rowcount
            db.execute("update queue set value=? where row_key=? and command='new__part' and column='name'", (name, h))
        db.execute("commit")
        return n
    finally:
        db.close()


def undo(lib: str, log_path: str, trash, timeout: float = 5.0) -> int:
    """Remove every preset the log added. `trash(path)` disposes of each .dat file."""
    hs = [json.loads(l)["hash"] for l in open(log_path, encoding="utf-8") if l.strip()]
    db = sqlite3.connect(os.path.join(lib, "presets.db"), timeout=timeout, isolation_level=None)
    try:
        db.execute("begin immediate")
        for h in hs:
            db.execute("delete from presets where hash=?", (h,))
            db.execute("delete from queue where row_key=?", (h,))
        db.execute("commit")
    finally:
        db.close()
    for h in hs:
        if os.path.exists(_dat(lib, h)):
            trash(_dat(lib, h))
    return len(hs)
