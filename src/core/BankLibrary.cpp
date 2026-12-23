#include "BankLibrary.h"
#include "UserLists.h"
#include "Naming.h"
#include <juce_cryptography/juce_cryptography.h>

namespace shapershell
{
namespace
{
    juce::CriticalSection libraryLock;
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
    return UserLists::defaultRoot().getChildFile ("Banks");
}

BankLibrary::BankLibrary (juce::File root, TrashFn trash)
    : rootDir (std::move (root)),
      trashFn (trash ? std::move (trash) : TrashFn ([] (const juce::File& f) { return f.moveToTrash(); }))
{
    rootDir.createDirectory();
}

juce::Array<BankInfo> BankLibrary::banks() const
{
    const juce::ScopedLock lock (libraryLock);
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
        b.madeHere = (bool) j.getProperty ("madeHere", false);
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
    const juce::ScopedLock lock (libraryLock);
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
            r.id = p.getProperty ("id", {}).toString();
            r.legacyKey = p.getProperty ("key", {}).toString();
            r.legacyId = p.getProperty ("legacyId", "bank:" + bankId + "/" + r.file.getFileName()).toString();
            r.key = r.id.isEmpty() ? r.legacyKey : "bank:" + r.id;
            out.add (r);
        }
    return out;
}

juce::String BankLibrary::createBank (const juce::String& displayName, const juce::String& sourceFolder, bool madeHere)
{
    const juce::ScopedLock lock (libraryLock);
    auto name = toNFC (displayName).trim();
    if (name.isEmpty()) return {};
    juce::StringArray taken, order;
    for (auto& b : banks()) { taken.add (b.displayName); order.add (b.id); }
    auto unique = name;
    for (int n = 2; taken.contains (unique); ++n)
        unique = name + " " + juce::String (n);

    auto dir = uniqueChild (rootDir, safeFileName (unique), {});
    if (! dir.createDirectory()) return {};
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("displayName", unique);
    obj->setProperty ("sourceFolder", sourceFolder);
    obj->setProperty ("madeHere", madeHere);
    obj->setProperty ("imported", juce::Time::getCurrentTime().toISO8601 (true));
    obj->setProperty ("presets", juce::Array<juce::var>());
    if (! writeJson (dir.getChildFile (kBankJson), juce::var (obj))) return {};

    order.add (dir.getFileName());
    writeJson (rootDir.getChildFile (kOrderJson), toVar (order));
    return dir.getFileName();
}

juce::String BankLibrary::addPreset (const juce::String& bankId, const juce::String& displayName,
                             const juce::MemoryBlock& blob, const juce::StringArray& modules, int index)
{
    return addPresets (bankId, { { displayName, blob, modules } }, {}, index)[0];
}

juce::StringArray BankLibrary::addPresets (const juce::String& bankId, const std::vector<NewPreset>& presets,
                                           const std::function<void()>& written, int index)
{
    const juce::ScopedLock lock (libraryLock);
    juce::StringArray ids, none;
    for (size_t i = 0; i < presets.size(); ++i) none.add ({});
    if (bankId.isEmpty()) return none;
    auto dir = rootDir.getChildFile (bankId);
    auto jf = dir.getChildFile (kBankJson);
    auto j = readJson (jf);
    auto* list = j.getProperty ("presets", {}).getArray();
    if (list == nullptr) return none;

    juce::Array<juce::File> files;
    for (auto& preset : presets)
    {
        auto name = toNFC (preset.name).trim();
        auto file = uniqueChild (dir, safeFileName (name), ".sbstate");
        if (file.replaceWithData (preset.blob.getData(), preset.blob.getSize()))
        {
            files.add (file);
            ids.add (juce::Uuid().toDashedString());
            auto* p = new juce::DynamicObject();
            p->setProperty ("id", ids[ids.size() - 1]);
            p->setProperty ("legacyId", juce::String());
            p->setProperty ("name", name);
            p->setProperty ("file", file.getFileName());
            p->setProperty ("modules", toVar (preset.modules));
            p->setProperty ("key", juce::MD5 (preset.blob.getData(), preset.blob.getSize()).toHexString());
            list->insert (index < 0 ? list->size() : juce::jmin (index++, list->size()), juce::var (p));
        }
        else ids.add ({});
        if (written) written();
    }
    if (writeJson (jf, j)) return ids;
    for (auto& f : files) f.deleteFile();   // written just above, and nothing refers to them
    return none;
}

bool BankLibrary::renameBank (const juce::String& bankId, const juce::String& newName)
{
    const juce::ScopedLock lock (libraryLock);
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
    const juce::ScopedLock lock (libraryLock);
    juce::StringArray order;
    for (auto& b : banks()) order.add (b.id);
    auto i = order.indexOf (bankId);
    if (i < 0) return false;
    order.move (i, juce::jlimit (0, order.size() - 1, newIndex));
    return writeJson (rootDir.getChildFile (kOrderJson), toVar (order));
}

bool BankLibrary::trashBank (const juce::String& bankId)
{
    const juce::ScopedLock lock (libraryLock);
    if (bankId.isEmpty()) return false;
    auto dir = rootDir.getChildFile (bankId);
    if (! dir.getChildFile (kBankJson).existsAsFile() || dir.getParentDirectory() != rootDir) return false;
    if (! trashFn (dir)) return false;
    auto order = toStrings (readJson (rootDir.getChildFile (kOrderJson)));
    order.removeString (bankId);
    writeJson (rootDir.getChildFile (kOrderJson), toVar (order));
    return true;
}

namespace
{
    int presetIndex (const juce::Array<juce::var>* rows, const juce::String& id)
    {
        if (rows == nullptr || id.isEmpty()) return -1;
        for (int i = 0; i < rows->size(); ++i)
            if (rows->getReference (i).getProperty ("id", {}).toString() == id) return i;
        return -1;
    }
}

std::map<juce::String, juce::String> BankLibrary::ensureIds()
{
    const juce::ScopedLock lock (libraryLock);
    std::map<juce::String, juce::String> migrated;
    for (const auto& bank : banks())
    {
        auto file = rootDir.getChildFile (bank.id).getChildFile (kBankJson);
        auto model = readJson (file);
        auto rows = model.getProperty ("presets", {});
        if (auto* array = rows.getArray())
        {
            std::map<juce::String, juce::String> keys;
            for (auto& row : *array)
                if (auto* preset = row.getDynamicObject(); preset != nullptr
                    && preset->getProperty ("id").toString().isEmpty())
                {
                    auto id = juce::Uuid().toDashedString();
                    auto alias = "bank:" + bank.id + "/" + preset->getProperty ("file").toString();
                    preset->setProperty ("id", id);
                    preset->setProperty ("legacyId", alias);
                    keys.emplace (alias, "bank:" + id);
                    auto oldKey = preset->getProperty ("key").toString();
                    if (oldKey.isNotEmpty()) keys.emplace (oldKey, "bank:" + id);
                }
            if (! keys.empty() && writeJson (file, model))
                migrated.insert (keys.begin(), keys.end());
        }
    }
    return migrated;
}

std::optional<PresetRef> BankLibrary::findPreset (const juce::String& id) const
{
    const juce::ScopedLock lock (libraryLock);
    if (id.isNotEmpty())
        for (const auto& bank : banks())
            for (const auto& preset : presets (bank.id))
                if (preset.id == id) return preset;
    return {};
}

bool BankLibrary::renamePreset (const juce::String& bank, const juce::String& id, const juce::String& name)
{
    const juce::ScopedLock lock (libraryLock);
    auto label = toNFC (name).trim();
    if (label.isEmpty()) return false;
    auto file = rootDir.getChildFile (bank).getChildFile (kBankJson);
    auto model = readJson (file);
    auto rows = model.getProperty ("presets", {});
    auto* array = rows.getArray();
    const int i = presetIndex (array, id);
    if (i < 0) return false;
    array->getReference (i).getDynamicObject()->setProperty ("name", label);
    return writeJson (file, model);
}

bool BankLibrary::replacePreset (const juce::String& bank, const juce::String& id,
                                 const juce::MemoryBlock& blob, const juce::StringArray& modules)
{
    const juce::ScopedLock lock (libraryLock);
    auto dir = rootDir.getChildFile (bank);
    auto file = dir.getChildFile (kBankJson);
    auto model = readJson (file);
    if (! (bool) model.getProperty ("madeHere", false) || blob.isEmpty()) return false;
    auto rows = model.getProperty ("presets", {});
    auto* array = rows.getArray();
    const int i = presetIndex (array, id);
    if (i < 0) return false;
    auto* entry = array->getReference (i).getDynamicObject();
    auto state = dir.getChildFile (entry->getProperty ("file").toString());
    juce::MemoryBlock previous;
    if (! state.loadFileAsData (previous) || ! state.replaceWithData (blob.getData(), blob.getSize())) return false;
    entry->setProperty ("modules", toVar (modules));
    if (writeJson (file, model)) return true;
    state.replaceWithData (previous.getData(), previous.getSize());
    return false;
}

bool BankLibrary::reorderPreset (const juce::String& bank, const juce::String& id, int index)
{
    const juce::ScopedLock lock (libraryLock);
    auto file = rootDir.getChildFile (bank).getChildFile (kBankJson);
    auto model = readJson (file);
    auto rows = model.getProperty ("presets", {});
    auto* array = rows.getArray();
    const int i = presetIndex (array, id);
    if (i < 0) return false;
    array->move (i, juce::jlimit (0, array->size() - 1, index));
    return writeJson (file, model);
}

bool BankLibrary::movePreset (const juce::String& from, const juce::String& id, const juce::String& to)
{
    const juce::ScopedLock lock (libraryLock);
    if (from == to || from.isEmpty() || to.isEmpty()) return false;
    auto source = rootDir.getChildFile (from).getChildFile (kBankJson);
    auto target = rootDir.getChildFile (to).getChildFile (kBankJson);
    auto sourceModel = readJson (source), targetModel = readJson (target);
    auto sourceRows = sourceModel.getProperty ("presets", {}), targetRows = targetModel.getProperty ("presets", {});
    auto* fromArray = sourceRows.getArray();
    auto* toArray = targetRows.getArray();
    const int index = presetIndex (fromArray, id);
    if (index < 0 || toArray == nullptr || presetIndex (toArray, id) >= 0) return false;
    const auto entry = fromArray->getReference (index).clone();
    auto* record = entry.getDynamicObject();
    auto oldFile = source.getSiblingFile (record->getProperty ("file").toString());
    auto newFile = uniqueChild (target.getParentDirectory(), oldFile.getFileNameWithoutExtension(), ".sbstate");
    if (! oldFile.moveFileTo (newFile)) return false;
    if (! record->hasProperty ("legacyId"))
        record->setProperty ("legacyId", "bank:" + from + "/" + oldFile.getFileName());
    record->setProperty ("file", newFile.getFileName());
    toArray->add (entry);
    if (writeJson (target, targetModel))
    {
        fromArray->remove (index);
        if (writeJson (source, sourceModel)) return true;
        toArray->removeLast();
        writeJson (target, targetModel);
    }
    newFile.moveFileTo (oldFile);
    return false;
}

bool BankLibrary::trashPreset (const juce::String& bank, const juce::String& id)
{
    const juce::ScopedLock lock (libraryLock);
    auto file = rootDir.getChildFile (bank).getChildFile (kBankJson);
    auto model = readJson (file);
    auto rows = model.getProperty ("presets", {});
    auto* array = rows.getArray();
    const int i = presetIndex (array, id);
    if (i < 0) return false;
    auto entry = array->getReference (i);
    auto state = file.getSiblingFile (entry.getProperty ("file", {}).toString());
    if (! state.hasFileExtension ("sbstate")) return false;
    array->remove (i);
    if (! writeJson (file, model)) return false;
    if (! state.existsAsFile() || trashFn (state)) return true;   // already gone: just drop it from the list
    array->insert (i, entry);
    writeJson (file, model);
    return false;
}
}
