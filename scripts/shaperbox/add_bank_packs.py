"""Give every imported bank its own button under BANKS (a Banks@<bank> pack), A–Z, Banks first.
Also clears the author-field experiment so the BLOSSOM presets are plain user presets again."""
import json, re, sqlite3, sys, collections


def run(db_path, logs):
    groups = collections.defaultdict(list)
    for log in logs:
        for l in open(log, encoding="utf-8"):
            r = json.loads(l)
            m = re.search(r"\[([^\]]+)\]$", r["name"])
            if m:
                groups[m.group(1)].append(r["hash"])
    db = sqlite3.connect(db_path, isolation_level=None, timeout=5)
    try:
        db.execute("begin immediate")
        db.execute("update presets set author='' where author='BLOSSOM'")
        for bank, hs in groups.items():
            pack = f"Banks@{bank}"
            names = dict(db.execute(f"select hash,name from presets where hash in ({','.join('?' * len(hs))})", hs).fetchall())
            hs = sorted((h for h in hs if h in names), key=lambda h: names[h].lower())
            db.execute("delete from pack_positions where pack=?", (pack,))
            if not db.execute("select 1 from packs where name=?", (pack,)).fetchone():
                db.execute("insert into packs(name,teaser,image_hash) values(?,'','')", (pack,))
            db.executemany("insert into pack_positions(preset,pack,position) values(?,?,?)",
                           [(h, pack, i + 1) for i, h in enumerate(hs)])
        rows = db.execute("select name,teaser,image_hash from packs order by rowid").fetchall()
        banks = sorted((r for r in rows if r[0].startswith("Banks@")), key=lambda r: r[0].lower())
        ordered = banks + [r for r in rows if not r[0].startswith("Banks@")]
        db.execute("delete from packs")
        db.executemany("insert into packs(rowid,name,teaser,image_hash) values(?,?,?,?)",
                       [(i + 1,) + r for i, r in enumerate(ordered)])
        db.execute("commit")
        return db.execute("select pack,count(*) from pack_positions where pack like 'Banks@%' "
                          "group by pack order by (select rowid from packs where name=pack)").fetchall()
    finally:
        db.close()


if __name__ == "__main__":
    for r in run(sys.argv[1], sys.argv[2:]):
        print(" ", r)
