#include "StateExtract.h"
#include <zlib.h>

namespace shapershell
{
namespace
{
    constexpr char kMagic[] = { '#', 'z', 'i', 'p', '#', 0 };

    // Length of the complete zlib stream starting at p, or 0 if it is invalid or truncated.
    size_t zlibStreamLength (const unsigned char* p, size_t available)
    {
        z_stream z {};
        if (inflateInit (&z) != Z_OK) return 0;
        z.next_in = const_cast<unsigned char*> (p);
        z.avail_in = (uInt) juce::jmin<size_t> (available, std::numeric_limits<uInt>::max());
        unsigned char sink[16384];
        int rc = Z_OK;
        while (rc == Z_OK)
        {
            z.next_out = sink;
            z.avail_out = sizeof (sink);
            rc = inflate (&z, Z_NO_FLUSH);
        }
        const size_t consumed = (size_t) z.total_in;
        inflateEnd (&z);
        return rc == Z_STREAM_END ? consumed : 0;
    }
}

PresetFormat detectFormat (const juce::File& f)
{
    auto ext = f.getFileExtension().toLowerCase();
    if (ext == ".fst") return PresetFormat::Fst;
    if (ext == ".fxp") return PresetFormat::Fxp;
    if (ext == ".vstpreset") return PresetFormat::VstPreset;
    if (ext == ".aupreset") return PresetFormat::AuPreset;
    return PresetFormat::Unknown;
}

std::optional<juce::MemoryBlock> extractState (const juce::File& f)
{
    juce::MemoryBlock data;
    if (! f.loadFileAsData (data)) return std::nullopt;
    auto* p = static_cast<const unsigned char*> (data.getData());
    const size_t size = data.getSize();
    for (size_t i = 0; i + sizeof (kMagic) <= size; ++i)
    {
        if (std::memcmp (p + i, kMagic, sizeof (kMagic)) != 0) continue;
        const size_t start = i + sizeof (kMagic);
        const size_t len = zlibStreamLength (p + start, size - start);
        if (len == 0) return std::nullopt;   // first state found is broken: same as the reference tool
        return juce::MemoryBlock (p + i, sizeof (kMagic) + len);
    }
    return std::nullopt;
}
}
