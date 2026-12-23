#include "Importer.h"
#include "Naming.h"
#include "StateExtract.h"
#include "StateInfo.h"
#include <juce_cryptography/juce_cryptography.h>

namespace shapershell
{
namespace
{
    // Mac metadata that is never reported: resource forks, Finder files.
    bool isJunk (const juce::File& f)
    {
        auto n = f.getFileName();
        return n.startsWith ("._") || n == ".DS_Store" || n == "Icon\r" || n.startsWith (".");
    }

    struct Found
    {
        juce::String name, relPath;
        juce::MemoryBlock blob;
        juce::String md5;
    };
}

ImportReport importFolder (const juce::File& folder, const juce::String& bankName, BankLibrary& library)
{
    ImportReport report;

    auto files = folder.findChildFiles (juce::File::findFiles, true, "*", juce::File::FollowSymlinks::no);
    files.sort();   // stable, path order: decides which copy counts as the duplicate

    std::vector<Found> found;
    std::set<juce::String> seen;
    for (auto& f : files)
    {
        if (isJunk (f)) continue;
        auto rel = f.getRelativePathFrom (folder);
        if (detectFormat (f) == PresetFormat::Unknown) { report.notImported.add (rel); continue; }
        auto blob = extractState (f);
        if (! blob) { report.notImported.add (rel); continue; }
        auto md5 = juce::MD5 (blob->getData(), blob->getSize()).toHexString();
        if (! seen.insert (md5).second) { report.duplicates.add (rel); continue; }
        found.push_back ({ cleanPresetName (f.getFileNameWithoutExtension()), rel, std::move (*blob), md5 });
    }

    std::stable_sort (found.begin(), found.end(), [] (const Found& a, const Found& b)
                      { return a.name.compareIgnoreCase (b.name) < 0; });

    if (found.empty()) return report;
    report.bankId = library.createBank (bankName, folder.getFullPathName());
    if (report.bankId.isEmpty()) return report;
    for (auto& p : found)
        if (library.addPreset (report.bankId, p.name, p.blob, visibleModules (p.blob)).isNotEmpty())
            ++report.imported;
        else
            report.notImported.add (p.relPath);
    return report;
}
}
