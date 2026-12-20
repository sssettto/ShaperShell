#include "ShaperShellState.h"

namespace shapershell
{
namespace
{
    constexpr char kMagic[4] = { 'S', 'P', 'S', 'H' };
    constexpr juce::uint32 kVersion = 1;
}

juce::MemoryBlock ShaperShellState::pack (const juce::MemoryBlock& sbState, const juce::var& shellBlock)
{
    juce::MemoryOutputStream out;
    out.write (kMagic, 4);
    out.writeInt ((int) kVersion);
    out.writeInt ((int) sbState.getSize());
    out.write (sbState.getData(), sbState.getSize());
    out << juce::JSON::toString (shellBlock, true);
    return out.getMemoryBlock();
}

bool ShaperShellState::unpack (const juce::MemoryBlock& data, juce::MemoryBlock& sbState, juce::var& shellBlock)
{
    sbState.reset();
    shellBlock = juce::var();
    if (data.isEmpty()) return false;

    if (data.getSize() < 4 || std::memcmp (data.getData(), kMagic, 4) != 0)
    {
        sbState = data;   // an early ShaperShell project: all of it is ShaperBox's state
        return true;
    }
    if (data.getSize() < 12) return false;
    juce::MemoryInputStream in (data, false);
    in.skipNextBytes (4);
    if ((juce::uint32) in.readInt() != kVersion) return false;
    const auto len = (juce::uint32) in.readInt();
    if ((juce::uint64) len > (juce::uint64) in.getNumBytesRemaining()) return false;
    sbState.setSize (len);
    in.read (sbState.getData(), (int) len);
    shellBlock = juce::JSON::parse (in.readEntireStreamAsString());
    return true;
}
}
