// sbprobe: command-line probe for hosting ShaperBox outside any DAW.
// Usage: sbprobe <command> [args]
#include <juce_audio_processors/juce_audio_processors.h>
#include "Commands.h"

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    if (args.isEmpty())
    {
        std::cerr << "usage: sbprobe <list";
        for (auto& c : sbprobe::commandNames())
            std::cerr << "|" << c;
        std::cerr << "> [args]\n";
        return 2;
    }
    return sbprobe::run (args[0], juce::StringArray (args.begin() + 1, args.size() - 1));
}
