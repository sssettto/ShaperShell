"""Store the Banks@ packs first in the packs table, so ShaperBox lists the BANKS category first.
Every other pack keeps its relative order; nothing else in the database changes."""
import sqlite3, sys


def banks_first(db_path):
    db = sqlite3.connect(db_path, isolation_level=None, timeout=5)
    try:
        db.execute("begin immediate")
        rows = db.execute("select name,teaser,image_hash from packs order by rowid").fetchall()
        ordered = [r for r in rows if r[0].startswith("Banks@")] + [r for r in rows if not r[0].startswith("Banks@")]
        db.execute("delete from packs")
        db.executemany("insert into packs(rowid,name,teaser,image_hash) values(?,?,?,?)",
                       [(i + 1,) + r for i, r in enumerate(ordered)])
        db.execute("commit")
        return [r[0] for r in db.execute("select name from packs order by rowid")]
    finally:
        db.close()


if __name__ == "__main__":
    print(banks_first(sys.argv[1])[:4])
