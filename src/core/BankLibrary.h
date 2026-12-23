#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <map>
#include <optional>

namespace shapershell
{
    struct PresetRef
    {
        juce::String bank;          // bank id
        juce::String name;          // display name
        juce::File file;            // the .sbstate file holding the raw state blob
        juce::StringArray modules;  // visible modules, ShaperBox's library order
        juce::String key, id, legacyKey, legacyId;
    };

    struct BankInfo
    {
        juce::String id, displayName, sourceFolder;
        juce::Time imported;
        int count = 0;
        bool madeHere = false;
    };

    // ShaperShell's own library of banks: <root>/<bank id>/<preset>.sbstate + bank.json,
    // and <root>/order.json for the user's bank order.
    class BankLibrary
    {
    public:
        using TrashFn = std::function<bool (const juce::File&)>;

        static juce::File defaultRoot();   // ~/Music/Unbox/Banks
        explicit BankLibrary (juce::File root = defaultRoot(), TrashFn trash = {});

        juce::Array<BankInfo> banks() const;
        juce::Array<PresetRef> presets (const juce::String& bankId) const;
        juce::String createBank (const juce::String& displayName, const juce::String& sourceFolder, bool madeHere = false);
        juce::String addPreset (const juce::String& bankId, const juce::String& displayName,
                        const juce::MemoryBlock& blob, const juce::StringArray& modules, int index = -1);
        // Adds many at once, at the end, writing the bank's index once. Returns each one's id, or an
        // empty string where it couldn't be written. `written` is called after each.
        struct NewPreset { juce::String name; juce::MemoryBlock blob; juce::StringArray modules; };
        juce::StringArray addPresets (const juce::String& bankId, const std::vector<NewPreset>&,
                                      const std::function<void()>& written = {}, int index = -1);
        bool replacePreset (const juce::String& bank, const juce::String& id, const juce::MemoryBlock&, const juce::StringArray&);
        bool renamePreset (const juce::String& bank, const juce::String& id, const juce::String& name);
        bool movePreset (const juce::String& from, const juce::String& id, const juce::String& to);
        bool reorderPreset (const juce::String& bank, const juce::String& id, int index);
        bool trashPreset (const juce::String& bank, const juce::String& id);
        std::optional<PresetRef> findPreset (const juce::String& id) const;
        std::map<juce::String, juce::String> ensureIds();
        bool renameBank (const juce::String& bankId, const juce::String& newName);
        bool moveBank (const juce::String& bankId, int newIndex);
        bool trashBank (const juce::String& bankId);

        const juce::File& root() const { return rootDir; }

    private:
        juce::File rootDir;
        TrashFn trashFn;
    };
}
