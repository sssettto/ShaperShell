#include "ShaperBoxLibrary.h"
#include <sqlite3.h>

namespace shapershell
{
namespace
{
    constexpr const char* kBanksPrefix = "Banks@";

    juce::String col (sqlite3_stmt* s, int i)
    {
        auto* t = sqlite3_column_text (s, i);
        return t != nullptr ? juce::String::fromUTF8 ((const char*) t) : juce::String();
    }

    // One attempt at reading the whole index; false if the database could not be read.
    bool readIndex (const juce::File& dir, SbIndex& out)
    {
        auto dbFile = dir.getChildFile ("presets.db");
        if (! dbFile.existsAsFile()) return false;

        // Read-only URI: SQLite will not create, write or lock the file for writing.
        auto uri = "file:" + juce::URL::addEscapeChars (dbFile.getFullPathName(), false).replace ("%2F", "/") + "?mode=ro";
        sqlite3* db = nullptr;
        if (sqlite3_open_v2 (uri.toRawUTF8(), &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr) != SQLITE_OK)
        {
            sqlite3_close (db);
            return false;
        }
        sqlite3_busy_timeout (db, 250);

        const char* sql =
            "select p.hash, p.name, p.author, p.custom, pp.pack, pp.position "
            "from presets p left join pack_positions pp on pp.preset = p.hash "
            "order by pp.pack, pp.position, p.rowid";
        sqlite3_stmt* st = nullptr;
        bool ok = sqlite3_prepare_v2 (db, sql, -1, &st, nullptr) == SQLITE_OK;
        int rc = SQLITE_ROW;
        while (ok && (rc = sqlite3_step (st)) == SQLITE_ROW)
        {
            SbPreset p;
            p.hash = col (st, 0);
            p.name = col (st, 1);
            p.author = col (st, 2);
            p.modules.addTokens (col (st, 3), ",", {});
            p.modules.trim();
            p.modules.removeEmptyStrings();
            if (p.hash.length() >= 2)
                p.datFile = dir.getChildFile (p.hash.substring (0, 1)).getChildFile (p.hash.substring (1, 2))
                               .getChildFile (p.hash + ".dat");
            auto pack = col (st, 4);

            if (pack.startsWith (kBanksPrefix))       out.banksPacks[pack.fromFirstOccurrenceOf (kBanksPrefix, false, false)].add (p);
            else if (pack.isNotEmpty())               out.factory[pack].add (p);
            else if (p.author.trim().isNotEmpty())    out.community.add (p);
            else                                      out.mine.add (p);
        }
        ok = ok && rc == SQLITE_DONE;
        sqlite3_finalize (st);
        sqlite3_close (db);
        return ok;
    }
}

juce::File ShaperBoxLibrary::defaultDir()
{
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Cableguys/ShaperBox3");
}

ShaperBoxLibrary::ShaperBoxLibrary (juce::File libDir) : dir (std::move (libDir)) {}

SbIndex ShaperBoxLibrary::refresh()
{
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        SbIndex fresh;
        if (readIndex (dir, fresh))
        {
            lastGood = fresh;
            return fresh;
        }
        if (! dir.getChildFile ("presets.db").existsAsFile()) break;
    }
    auto cached = lastGood;
    cached.fromCache = true;
    return cached;
}
}
