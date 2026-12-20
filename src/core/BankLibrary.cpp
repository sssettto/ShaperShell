#include "BankLibrary.h"
#include "Naming.h"
#include <juce_cryptography/juce_cryptography.h>

namespace shapershell
{
namespace
{
    constexpr const char* kBankJson = "bank.json";
    constexpr const char* kOrderJson = "order.json";

    juce::var readJson (const juce::File& f)
    {
        return f.existsAsFile() ? juce::JSON::parse (f) : juce::var();
    }

    // Write to a temp file, then rename over the target, so a crash never leaves half a file.
    bool writeJson (const juce::File& f, const juce::var& v)
    {
        juce::TemporaryFile tmp (f);
        if (! tmp.getFile().replaceWithText (juce::JSON::toString (v))) return false;
        return tmp.overwriteTargetFileWithTemporary();
    }

    // A file/folder name macOS accepts: no '/', ':' or control characters, not hidden, not too long.
    juce::String safeName (const juce::String& name)
    {
        juce::String s;
        for (auto c : toNFC (name))
            s << ((c == '/' || c == ':' || c == '\\' || c < 32) ? juce::juce_wchar ('_') : c);
        s = s.trim().trimCharactersAtStart (".");
        if (s.isEmpty()) s = "untitled";
        return s.substring (0, 120);
    }

    juce::File uniqueChild (const juce::File& dir, const juce::String& base, const juce::String& ext)
    {
        auto f = dir.getChildFile (base + ext);
        for (int n = 2; f.exists(); ++n)
            f = dir.getChildFile (base + " (" + juce::String (n) + ")" + ext);
        return f;
    }

    juce::StringArray toStrings (const juce::var& v)
    {
        juce::StringArray out;
        if (auto* a = v.getArray())
            for (auto& x : *a) out.add (x.toString());
        return out;
    }

    juce::var toVar (const juce::StringArray& s)
    {
        juce::Array<juce::var> a;
        for (auto& x : s) a.add (x);
        return a;
    }
}

juce::File BankLibrary::defaultRoot()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("ShaperShell/Banks");
}

BankLibrary::BankLibrary (juce::File root, TrashFn trash)
    : rootDir (std::move (root)),
      trashFn (trash ? std::move (trash) : TrashFn ([] (const juce::File& f) { return f.moveToTrash(); }))
{
    rootDir.createDirectory();
}

juce::Array<BankInfo> BankLibrary::banks() const
{
    juce::StringArray ids;
    for (auto& d : rootDir.findChildFiles (juce::File::findDirectories, false))
        if (d.getChildFile (kBankJson).existsAsFile())
            ids.add (d.getFileName());
    ids.sort (true);

    // User order first (from order.json), then any bank not listed there.
    juce::StringArray ordered;
    for (auto& id : toStrings (readJson (rootDir.getChildFile (kOrderJson))))
        if (ids.contains (id)) ordered.addIfNotAlreadyThere (id);
    for (auto& id : ids) ordered.addIfNotAlreadyThere (id);

    juce::Array<BankInfo> out;
    for (auto& id : ordered)
    {
        auto j = readJson (rootDir.getChildFile (id).getChildFile (kBankJson));
        BankInfo b;
        b.id = id;
        b.displayName = j.getProperty ("displayName", id).toString();
        b.sourceFolder = j.getProperty ("sourceFolder", {}).toString();
        b.imported = juce::Time::fromISO8601 (j.getProperty ("imported", {}).toString());
        if (auto* a = j.getProperty ("presets", {}).getArray()) b.count = a->size();
        out.add (b);
    }
    return out;
}

juce::Array<PresetRef> BankLibrary::presets (const juce::String& bankId) const
{
    juce::Array<PresetRef> out;
    if (bankId.isEmpty()) return out;
    auto dir = rootDir.getChildFile (bankId);
    auto j = readJson (dir.getChildFile (kBankJson));
    if (auto* a = j.getProperty ("presets", {}).getArray())
        for (auto& p : *a)
        {
            PresetRef r;
            r.bank = bankId;
            r.name = p.getProperty ("name", {}).toString();
            r.file = dir.getChildFile (p.getProperty ("file", {}).toString());
            r.modules = toStrings (p.getProperty ("modules", {}));
            r.key = p.getProperty ("key", {}).toString();
            out.add (r);
        }
    return out;
}

juce::String BankLibrary::createBank (const juce::String& displayName, const juce::String& sourceFolder)
{
    auto name = toNFC (displayName).trim();
    juce::StringArray taken;
    for (auto& b : banks()) taken.add (b.displayName);
    auto unique = name;
    for (int n = 2; taken.contains (unique); ++n)
        unique = name + " " + juce::String (n);

    auto dir = uniqueChild (rootDir, safeName (unique), {});
    if (! dir.createDirectory()) return {};
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("displayName", unique);
    obj->setProperty ("sourceFolder", sourceFolder);
    obj->setProperty ("imported", juce::Time::getCurrentTime().toISO8601 (true));
    obj->setProperty ("presets", juce::Array<juce::var>());
    if (! writeJson (dir.getChildFile (kBankJson), juce::var (obj))) return {};

    auto order = toStrings (readJson (rootDir.getChildFile (kOrderJson)));
    order.add (dir.getFileName());
    writeJson (rootDir.getChildFile (kOrderJson), toVar (order));
    return dir.getFileName();
}

bool BankLibrary::addPreset (const juce::String& bankId, const juce::String& displayName,
                             const juce::MemoryBlock& blob, const juce::StringArray& modules)
{
    if (bankId.isEmpty()) return false;
    auto dir = rootDir.getChildFile (bankId);
    auto jf = dir.getChildFile (kBankJson);
    auto j = readJson (jf);
    auto* list = j.getProperty ("presets", {}).getArray();
    if (list == nullptr) return false;

    auto name = toNFC (displayName).trim();
    auto file = uniqueChild (dir, safeName (name), ".sbstate");
    if (! file.replaceWithData (blob.getData(), blob.getSize())) return false;

    auto* p = new juce::DynamicObject();
    p->setProperty ("name", name);
    p->setProperty ("file", file.getFileName());
    p->setProperty ("modules", toVar (modules));
    p->setProperty ("key", juce::MD5 (blob.getData(), blob.getSize()).toHexString());
    list->add (juce::var (p));
    return writeJson (jf, j);
}

bool BankLibrary::renameBank (const juce::String& bankId, const juce::String& newName)
{
    if (bankId.isEmpty() || toNFC (newName).trim().isEmpty()) return false;
    auto jf = rootDir.getChildFile (bankId).getChildFile (kBankJson);
    auto j = readJson (jf);
    if (auto* o = j.getDynamicObject())
    {
        o->setProperty ("displayName", toNFC (newName).trim());
        return writeJson (jf, j);
    }
    return false;
}

bool BankLibrary::moveBank (const juce::String& bankId, int newIndex)
{
    juce::StringArray order;
    for (auto& b : banks()) order.add (b.id);
    auto i = order.indexOf (bankId);
    if (i < 0) return false;
    order.move (i, juce::jlimit (0, order.size() - 1, newIndex));
    return writeJson (rootDir.getChildFile (kOrderJson), toVar (order));
}

bool BankLibrary::trashBank (const juce::String& bankId)
{
    if (bankId.isEmpty()) return false;
    auto dir = rootDir.getChildFile (bankId);
    if (! dir.getChildFile (kBankJson).existsAsFile() || dir.getParentDirectory() != rootDir) return false;
    if (! trashFn (dir)) return false;
    auto order = toStrings (readJson (rootDir.getChildFile (kOrderJson)));
    order.removeString (bankId);
    writeJson (rootDir.getChildFile (kOrderJson), toVar (order));
    return true;
}
}
