#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace shapershell
{
    // Remembers the last moments of the stereo input, so bypassed audio can be played with the
    // same delay as ShaperBox and stay in time with the other tracks.
    class DryDelay
    {
    public:
        static constexpr int kLongest = 1 << 16;   // samples; a power of two
        DryDelay() { ring.clear(); }

        void clear() { ring.clear(); }

        void write (const juce::AudioBuffer<float>& in)
        {
            const int channels = juce::jmin (2, in.getNumChannels());
            for (int ch = 0; ch < channels; ++ch)
                for (int i = 0; i < in.getNumSamples(); ++i)
                    ring.setSample (ch, (position + i) & (kLongest - 1), in.getSample (ch, i));
            position = (position + in.getNumSamples()) & (kLongest - 1);
        }

        // The block just written, but delayed.
        void read (juce::AudioBuffer<float>& out, int delay) const
        {
            const int n = out.getNumSamples(), channels = juce::jmin (2, out.getNumChannels());
            const int start = position - n - juce::jlimit (0, juce::jmax (0, kLongest - n), delay);
            for (int ch = 0; ch < channels; ++ch)
                for (int i = 0; i < n; ++i)
                    out.setSample (ch, i, ring.getSample (ch, (start + i) & (kLongest - 1)));
        }

    private:
        juce::AudioBuffer<float> ring { 2, kLongest };
        int position = 0;
    };
}
