#include "Migration.h"
#include "Naming.h"

namespace shapershell
{
int migrateBanksPacks (const SbIndex& index, BankLibrary& library)
{
    auto marker = library.root().getChildFile (".migrated");
    if (marker.existsAsFile()) return 0;

    int migrated = 0;
    for (auto& [bank, presets] : index.banksPacks)
    {
        auto id = library.createBank (bank, "ShaperBox BANKS section");
        if (id.isEmpty()) continue;
        const auto tag = " [" + toNFC (bank) + "]";
        for (auto& p : presets)
        {
            juce::MemoryBlock blob;
            if (! p.datFile.loadFileAsData (blob)) continue;
            auto name = toNFC (p.name).trim();
            if (name.endsWithIgnoreCase (tag)) name = name.dropLastCharacters (tag.length()).trim();
            if (library.addPreset (id, name, blob, p.modules).isNotEmpty()) ++migrated;
        }
    }
    marker.replaceWithText (juce::Time::getCurrentTime().toISO8601 (true));
    return migrated;
}
}
