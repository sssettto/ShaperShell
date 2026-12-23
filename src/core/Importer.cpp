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
        juce::StringArray modules;
    };
}

ImportReport importFolder (const juce::File& folder, const juce::String& bankName, BankLibrary& library,
                           const std::function<void (float)>& progress)
{
    ImportReport report;
    // Reading the files is the first half, writing the bank the second.
    auto step = [&progress] (float from, size_t done, size_t total)
    { if (progress) progress (from + 0.5f * (float) done / (float) total); };

    auto files = folder.findChildFiles (juce::File::findFiles, true, "*", juce::File::FollowSymlinks::no);
    files.sort();   // stable, path order: decides which copy counts as the duplicate

    std::vector<Found> found;
    std::set<juce::String> seen;
    size_t read = 0, written = 0;
    for (auto& f : files)
    {
        step (0.0f, read++, (size_t) files.size());
        if (isJunk (f)) continue;
        auto rel = f.getRelativePathFrom (folder);
        if (detectFormat (f) == PresetFormat::Unknown) { report.notImported.add (rel); continue; }
        auto blob = extractState (f);
        if (! blob) { report.notImported.add (rel); continue; }
        auto md5 = juce::MD5 (blob->getData(), blob->getSize()).toHexString();
        if (! seen.insert (md5).second) { report.duplicates.add (rel); continue; }
        found.push_back ({ cleanPresetName (f.getFileNameWithoutExtension()), rel, *blob, visibleModules (*blob) });
    }

    std::stable_sort (found.begin(), found.end(), [] (const Found& a, const Found& b)
                      { return a.name.compareIgnoreCase (b.name) < 0; });

    if (found.empty()) return report;
    report.bankId = library.createBank (bankName, folder.getFullPathName());
    if (report.bankId.isEmpty()) return report;
    std::vector<BankLibrary::NewPreset> presets;
    for (auto& p : found) presets.push_back ({ p.name, p.blob, p.modules });
    const auto ids = library.addPresets (report.bankId, presets, [&] { step (0.5f, ++written, found.size()); });
    for (size_t i = 0; i < found.size(); ++i)
        if (ids[(int) i].isNotEmpty()) ++report.imported;
        else report.notImported.add (found[i].relPath);
    return report;
}
}
