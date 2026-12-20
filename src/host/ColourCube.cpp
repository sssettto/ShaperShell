#include "ColourCube.h"

namespace shapershell::host
{
template <typename Fn>
static juce::MemoryBlock makeCube (int size, Fn&& map)
{
    juce::MemoryBlock m ((size_t) size * (size_t) size * (size_t) size * 4 * sizeof (float));
    auto* f = static_cast<float*> (m.getData());
    const float step = 1.0f / (float) (size - 1);
    for (int b = 0; b < size; ++b)
        for (int g = 0; g < size; ++g)
            for (int r = 0; r < size; ++r)
            {
                float rgb[3] = { (float) r * step, (float) g * step, (float) b * step };
                map (rgb);
                *f++ = rgb[0]; *f++ = rgb[1]; *f++ = rgb[2]; *f++ = 1.0f;
            }
    return m;
}

juce::MemoryBlock identityCube (int size)
{
    return makeCube (size, [] (float*) {});
}

juce::MemoryBlock hueRotationCube (int size, float degrees)
{
    return makeCube (size, [degrees] (float* rgb)
    {
        auto c = juce::Colour::fromFloatRGBA (rgb[0], rgb[1], rgb[2], 1.0f);
        auto h = std::fmod (c.getHue() + degrees / 360.0f, 1.0f);
        auto out = c.withHue (h);
        rgb[0] = out.getFloatRed(); rgb[1] = out.getFloatGreen(); rgb[2] = out.getFloatBlue();
    });
}
}
