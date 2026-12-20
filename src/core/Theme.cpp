#include "Theme.h"
#include "ShellSettings.h"
#include "UserLists.h"

namespace shapershell
{
namespace
{
    // ShaperBox's palette, measured from its editor (docs/shaperbox-palette.json).
    struct SlotInfo { const char* id; juce::uint32 argb; const char* where; };
    constexpr SlotInfo kSlots[] = {
        { "background",       0xff0f0f12, "Editor and browser background" },
        { "panel",            0xff1e1e22, "Panels, module bar" },
        { "panel-dark",       0xff18181c, "Preset list background" },
        { "panel-raised",     0xff2e2e32, "Buttons, raised panels" },
        { "grid",             0xff38383b, "Grid lines, header bar" },
        { "grid-strong",      0xff46464a, "Borders, major grid lines" },
        { "text",             0xfff5f5f5, "Headings, preset names" },
        { "text-dim",         0xffaeaeb2, "Labels, secondary text" },
        { "accent",           0xffec7a12, "Logo, selection, master mix" },
        { "module-time",      0xff7ac943, "Time module and its wave" },
        { "module-time-dark", 0xff5c9436, "Time wave fill" },
        { "module-filter",    0xff3294c6, "Filter module" },
        { "module-volume",    0xffbfa228, "Volume module" },
        { "module-pan",       0xffaf3b1c, "Pan module" },
        { "module-reverb",    0xff50a05c, "Reverb module" },
        { "module-comp",      0xffb25510, "Comp module" },
        { "dot-blue",         0xff47acf5, "Module dots: blue" },
        { "dot-yellow",       0xffffe12e, "Module dots: yellow" },
        { "dot-red",          0xffe85c38, "Module dots: red" },
        { "dot-green",        0xff44e274, "Module dots: green" },
        { "dot-magenta",      0xffdd3aef, "Module dots: magenta" },
    };

    constexpr float kGreySaturation = 0.15f;   // below: a grey slot, on the ramp
    constexpr float kAccentFull = 0.4f;        // pixels this saturated use the accent part only; greyer ones blend
    constexpr float kNearChroma = 0.06f;       // within this of a slot's hue: follows it fully
    constexpr float kFadeChroma = 0.05f;       // then fades out over about this much more
    constexpr float kPickSpread = 0.03f;       // how sharply the nearest slot wins between slots

    float saturationOf (const float* c)
    {
        const float mx = std::max ({ c[0], c[1], c[2] }), mn = std::min ({ c[0], c[1], c[2] });
        return (mx - mn) / std::max (mx, 0.2f);   // damped for dark colours, whose hue is noise
    }
    float lightnessOf (const float* c) { return (c[0] + c[1] + c[2]) / 3.0f; }
    void rgbOf (juce::Colour c, float* out) { out[0] = c.getFloatRed(); out[1] = c.getFloatGreen(); out[2] = c.getFloatBlue(); }

    Theme paletteTheme (const juce::String& name, std::initializer_list<std::pair<const char*, juce::uint32>> mapped)
    {
        Theme t;
        t.name = name;
        for (auto& s : kSlots)
            t.slots.add ({ s.id, juce::Colour (s.argb), std::nullopt });
        for (auto& [id, argb] : mapped)
            for (auto& s : t.slots)
                if (s.id == id) s.mapped = juce::Colour (argb);
        return t;
    }

    juce::var toJson (const Theme& t)
    {
        auto* colours = new juce::DynamicObject();
        for (auto& s : t.slots)
            if (s.mapped)
                colours->setProperty (s.id, "#" + s.mapped->toDisplayString (false).toLowerCase());
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", t.name);
        o->setProperty ("colours", juce::var (colours));
        return juce::var (o);
    }

    std::optional<Theme> fromFile (const juce::File& f)
    {
        const auto v = juce::JSON::parse (f.loadFileAsString());
        if (! v.isObject()) return std::nullopt;
        auto t = paletteTheme (v["name"].isString() ? v["name"].toString() : f.getFileNameWithoutExtension(), {});
        if (t.name.trim().isEmpty() || isBuiltinTheme (t.name)) return std::nullopt;
        if (auto* colours = v["colours"].getDynamicObject())
            for (auto& s : t.slots)
                if (colours->hasProperty (s.id))
                {
                    const auto hex = colours->getProperty (s.id).toString().trimCharactersAtStart ("#");
                    if (hex.length() == 6 && hex.containsOnly ("0123456789abcdefABCDEF"))
                        s.mapped = juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) hex.getHexValue32()));
                }
        return t;
    }
}

bool Theme::changesAnything() const
{
    for (auto& s : slots)
        if (s.mapped && *s.mapped != s.original) return true;
    return false;
}

juce::String slotDescription (const juce::String& id)
{
    for (auto& s : kSlots)
        if (id == s.id) return s.where;
    return {};
}

juce::Array<Theme> builtinThemes()
{
    return {
        paletteTheme ("Original", {}),
        paletteTheme ("Light", {
            // ShaperBox's greys turned over by perceived lightness (CIE L* = 97 - L*), so each
            // pair is as easy to tell apart as in the dark original.
            { "background", 0xffebebee }, { "panel-dark", 0xffe0e0e4 }, { "panel", 0xffd7d7dc },
            { "panel-raised", 0xffc2c2c8 }, { "grid", 0xffb5b5bc }, { "grid-strong", 0xffa3a3ab },
            { "text-dim", 0xff404047 }, { "text", 0xff111114 }, { "accent", 0xffdf6a00 },
            { "module-time-dark", 0xff6fae45 }, { "dot-yellow", 0xffd9b400 } }),
        paletteTheme ("Dusk", {
            { "background", 0xff14121f }, { "panel-dark", 0xff1b1829 }, { "panel", 0xff221e33 },
            { "panel-raised", 0xff322c48 }, { "grid", 0xff3b3452 }, { "grid-strong", 0xff4b4366 },
            { "text-dim", 0xffb3aacb }, { "text", 0xfff3efff }, { "accent", 0xffff5c8a } }),
    };
}

bool isBuiltinTheme (const juce::String& name)
{
    for (auto& n : { "Original", "Light", "Dusk" })
        if (name.equalsIgnoreCase (n)) return true;
    return false;
}

//==============================================================================
ThemeMapper::ThemeMapper (const Theme& t)
{
    for (auto& s : t.slots)
    {
        float o[3], m[3];
        rgbOf (s.original, o);
        rgbOf (s.target(), m);
        const float delta[3] = { m[0] - o[0], m[1] - o[1], m[2] - o[2] };
        if (saturationOf (o) < kGreySaturation)
        {
            if (s.mapped) greys.push_back ({ lightnessOf (o), { delta[0], delta[1], delta[2] } });
        }
        else
        {
            const float v = std::max ({ o[0], o[1], o[2] });
            accents.push_back ({ { o[0] / v, o[1] / v, o[2] / v }, v, { delta[0], delta[1], delta[2] } });
        }
    }
    std::sort (greys.begin(), greys.end(), [] (auto& a, auto& b) { return a.lightness < b.lightness; });
}

void ThemeMapper::map (float* c) const
{
    // Grey part: move by the ramp's change at this lightness (constant beyond its ends).
    float grey[3] = { c[0], c[1], c[2] };
    if (! greys.empty())
    {
        const float l = lightnessOf (c);
        const float* d = greys.front().delta;
        float lerped[3];
        if (l >= greys.back().lightness) d = greys.back().delta;
        else if (l > greys.front().lightness)
            for (size_t i = 1; i < greys.size(); ++i)
                if (l <= greys[i].lightness)
                {
                    auto& a = greys[i - 1];
                    auto& b = greys[i];
                    const float t = (l - a.lightness) / std::max (1e-6f, b.lightness - a.lightness);
                    for (int k = 0; k < 3; ++k) lerped[k] = a.delta[k] + (b.delta[k] - a.delta[k]) * t;
                    d = lerped;
                    break;
                }
        for (int k = 0; k < 3; ++k) grey[k] += d[k];
    }

    // Accent part: follow the slots of the same hue, scaled to this pixel's brightness.
    float accent[3] = { c[0], c[1], c[2] };
    const float v = std::max ({ c[0], c[1], c[2] });
    if (! accents.empty() && v > 1e-4f)
    {
        const float chroma[3] = { c[0] / v, c[1] / v, c[2] / v };
        std::vector<float> dist (accents.size()), score (accents.size());
        float nearest = 1e9f, best = -1e9f;
        for (size_t i = 0; i < accents.size(); ++i)
        {
            auto& a = accents[i];
            float d2 = 0;
            for (int k = 0; k < 3; ++k) d2 += (chroma[k] - a.chroma[k]) * (chroma[k] - a.chroma[k]);
            dist[i] = std::sqrt (d2);
            const float dv = 0.5f * (v - a.value);
            score[i] = -(d2 + dv * dv) / (2 * kPickSpread * kPickSpread);
            nearest = std::min (nearest, dist[i]);
            best = std::max (best, score[i]);
        }
        const float strength = nearest <= kNearChroma ? 1.0f
            : std::exp (-(nearest - kNearChroma) * (nearest - kNearChroma) / (2 * kFadeChroma * kFadeChroma));
        if (strength > 1e-5f)
        {
            float sum = 0, shift[3] = { 0, 0, 0 };
            for (size_t i = 0; i < accents.size(); ++i)
            {
                const float w = std::exp (score[i] - best);
                const float scale = std::min (2.0f, v / accents[i].value);
                for (int k = 0; k < 3; ++k) shift[k] += w * scale * accents[i].delta[k];
                sum += w;
            }
            for (int k = 0; k < 3; ++k) accent[k] += strength * shift[k] / sum;
        }
    }

    const float m = juce::jlimit (0.0f, 1.0f, (saturationOf (c) - kGreySaturation) / (kAccentFull - kGreySaturation));
    for (int k = 0; k < 3; ++k)
        c[k] = juce::jlimit (0.0f, 1.0f, grey[k] + (accent[k] - grey[k]) * m);
}

juce::Colour ThemeMapper::map (juce::Colour c) const
{
    float v[3];
    rgbOf (c, v);
    map (v);
    return juce::Colour::fromFloatRGBA (v[0], v[1], v[2], c.getFloatAlpha());
}

juce::MemoryBlock buildCube (const Theme& theme, int size)
{
    const ThemeMapper mapper (theme);
    juce::MemoryBlock m ((size_t) size * (size_t) size * (size_t) size * 4 * sizeof (float));
    auto* f = static_cast<float*> (m.getData());
    const float step = 1.0f / (float) (size - 1);
    for (int b = 0; b < size; ++b)
        for (int g = 0; g < size; ++g)
            for (int r = 0; r < size; ++r)
            {
                float rgb[3] = { (float) r * step, (float) g * step, (float) b * step };
                mapper.map (rgb);
                *f++ = rgb[0]; *f++ = rgb[1]; *f++ = rgb[2]; *f++ = 1.0f;
            }
    return m;
}

//==============================================================================
juce::File ThemeStore::defaultDir() { return UserLists::defaultRoot().getChildFile ("Themes"); }

ThemeStore::ThemeStore (juce::File d, juce::File s)
    : dir (std::move (d)), settingsFile (s == juce::File() ? ShellSettings::defaultFile() : std::move (s)) {}

juce::File ThemeStore::fileFor (const juce::String& name) const
{
    return dir.getChildFile (juce::File::createLegalFileName (name) + ".json");
}

juce::Array<Theme> ThemeStore::all() const
{
    auto out = builtinThemes();
    juce::Array<Theme> mine;
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.json"))
        if (auto t = fromFile (f))
            mine.add (*t);
    std::sort (mine.begin(), mine.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
    out.addArray (mine);
    return out;
}

std::optional<Theme> ThemeStore::find (const juce::String& name) const
{
    for (auto& t : all())
        if (t.name.equalsIgnoreCase (name)) return t;
    return std::nullopt;
}

Theme ThemeStore::active() const
{
    if (auto t = find (ShellSettings (settingsFile).theme())) return *t;
    return builtinThemes()[0];
}

void ThemeStore::setActive (const juce::String& name)
{
    ShellSettings (settingsFile).setTheme (name);
    sendSynchronousChangeMessage();
}

bool ThemeStore::save (const Theme& t)
{
    if (t.name.trim().isEmpty() || isBuiltinTheme (t.name)) return false;
    dir.createDirectory();
    const auto f = fileFor (t.name);
    const auto tmp = f.getSiblingFile (f.getFileName() + ".tmp");
    if (! tmp.replaceWithText (juce::JSON::toString (toJson (t))) || ! tmp.moveFileTo (f)) return false;
    sendSynchronousChangeMessage();
    return true;
}

bool ThemeStore::rename (const juce::String& from, const juce::String& to)
{
    const auto name = to.trim();
    if (isBuiltinTheme (from) || name.isEmpty() || isBuiltinTheme (name)) return false;
    auto t = find (from);
    if (! t || (find (name) && ! name.equalsIgnoreCase (from))) return false;
    const bool wasActive = active().name.equalsIgnoreCase (from);
    const auto oldFile = fileFor (t->name);
    t->name = name;
    dir.createDirectory();
    if (! fileFor (name).replaceWithText (juce::JSON::toString (toJson (*t)))) return false;
    if (oldFile != fileFor (name)) oldFile.deleteFile();
    if (wasActive) ShellSettings (settingsFile).setTheme (name);
    sendSynchronousChangeMessage();
    return true;
}

juce::String ThemeStore::duplicate (const juce::String& name)
{
    auto t = find (name);
    if (! t) return {};
    auto copy = t->name + " copy";
    for (int n = 2; find (copy); ++n)
        copy = t->name + " copy " + juce::String (n);
    t->name = copy;
    return save (*t) ? copy : juce::String();
}

bool ThemeStore::trash (const juce::String& name)
{
    if (isBuiltinTheme (name) || ! find (name)) return false;
    const bool wasActive = active().name.equalsIgnoreCase (name);
    if (! fileFor (find (name)->name).moveToTrash()) return false;
    if (wasActive) ShellSettings (settingsFile).setTheme ("Original");
    sendSynchronousChangeMessage();
    return true;
}
}
