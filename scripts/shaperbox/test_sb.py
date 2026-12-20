import json, os, sqlite3, sys, tempfile, unittest
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sbstate import state_from_fst, info
import sbinstall

BLOB = open(os.path.join(HERE, "fixtures", "state.dat"), "rb").read()


class TestState(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.tmp.cleanup()

    def fst(self, name="A.fst", blob=BLOB):
        p = os.path.join(self.tmp.name, name)
        open(p, "wb").write(b"FLhd\x06\x00\x00\x00junkjunk" + blob + b"\x00trailing FL events")
        return p

    def test_extracts_state_byte_for_byte(self):
        self.assertEqual(state_from_fst(self.fst()), BLOB)

    def test_rejects_file_without_state(self):
        p = os.path.join(self.tmp.name, "x.fst"); open(p, "wb").write(b"FLhd nothing")
        with self.assertRaises(ValueError):
            state_from_fst(p)

    def test_info_reads_name_version_and_db_modules(self):
        i = info(BLOB)
        self.assertEqual((i["name"], i["version"], i["product"]), ("test", 75, "ShaperBox3"))
        self.assertEqual(set(sbinstall.custom(i)), {"time", "noise", "crush", "volume", "reverb"})


class TestInstall(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.lib = os.path.join(self.tmp.name, "ShaperBox3")
        os.makedirs(self.lib)
        db = sqlite3.connect(os.path.join(self.lib, "presets.db"))
        db.executescript(open(os.path.join(HERE, "fixtures", "schema.sql")).read()); db.commit(); db.close()
        self.log = os.path.join(self.tmp.name, "log.jsonl")

    def tearDown(self):
        self.tmp.cleanup()

    def rows(self, sql):
        db = sqlite3.connect(os.path.join(self.lib, "presets.db"))
        try:
            return db.execute(sql).fetchall()
        finally:
            db.close()

    def test_install_writes_dat_preset_row_and_queue_like_shaperbox(self):
        h = sbinstall.install(self.lib, [("MIRACLE [GOXAN]", BLOB)], self.log)[0]
        self.assertRegex(h, r"^[0-9a-f]{32}$")
        self.assertEqual(open(os.path.join(self.lib, h[0], h[1], h + ".dat"), "rb").read(), BLOB)
        self.assertEqual(self.rows("select name,author,liked,version from presets"), [("MIRACLE [GOXAN]", "", "0", 75)])
        q = self.rows("select command,column,value,state from queue order by rowid")
        self.assertEqual([c for c, *_ in q], ["new__begin"] + ["new__part"] * 5 + ["new__end"])
        self.assertIn(("new__part", "name", "MIRACLE [GOXAN]", 0), q)
        self.assertEqual([json.loads(l)["hash"] for l in open(self.log)], [h])

    def test_rename_updates_preset_row_and_pending_queue_name(self):
        h = sbinstall.install(self.lib, [("[SHAPERBOX] 001 ALX [BLOSSOM]", BLOB)], self.log)[0]
        self.assertEqual(sbinstall.rename(self.lib, {h: "001 ALX [BLOSSOM]"}), 1)
        self.assertEqual(self.rows("select name from presets"), [("001 ALX [BLOSSOM]",)])
        self.assertEqual(self.rows("select value from queue where column='name'"), [("001 ALX [BLOSSOM]",)])

    def test_undo_removes_rows_queue_and_files(self):
        h = sbinstall.install(self.lib, [("A", BLOB), ("B", BLOB)], self.log)
        sbinstall.undo(self.lib, self.log, trash=lambda p: os.remove(p))
        self.assertEqual(self.rows("select count(*) from presets")[0][0], 0)
        self.assertEqual(self.rows("select count(*) from queue")[0][0], 0)
        self.assertFalse(any(os.path.exists(os.path.join(self.lib, x[0], x[1], x + ".dat")) for x in h))

    def test_refuses_while_shaperbox_db_is_locked(self):
        db = sqlite3.connect(os.path.join(self.lib, "presets.db"))
        db.execute("begin exclusive")
        try:
            with self.assertRaises(RuntimeError):
                sbinstall.install(self.lib, [("A", BLOB)], self.log, timeout=0.2)
        finally:
            db.rollback(); db.close()
        self.assertEqual(self.rows("select count(*) from presets")[0][0], 0)


class TestNames(unittest.TestCase):
    def test_display_names(self):
        from catalog import display_name
        self.assertEqual(display_name("[SHAPERBOX] 001 ALX", "BLOSSOM"), "001 ALX [BLOSSOM]")
        self.assertEqual(display_name("。.☆･' SH3 - 404 [エクソディア]", "SPACELOVE"), "404 [SPACELOVE]")
        self.assertEqual(display_name("A NEW MUSIQUE [Strella]", "MUSIQUE"), "A NEW MUSIQUE [Strella] [MUSIQUE]")
        self.assertEqual(display_name("GEL [MUSIQUE]", "MUSIQUE"), "GEL [MUSIQUE]")


if __name__ == "__main__":
    unittest.main()
