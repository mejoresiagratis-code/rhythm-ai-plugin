#include "Golden.h"
#include "../Source/Generator.h"
#include "../Source/Mood.h"
#include <iostream>

namespace
{
    constexpr juce::int64 kSeed = 20261211;

    juce::String fileNameFor (const juce::String& style, const juce::String& mood)
    {
        auto clean = [] (juce::String s)
        {
            s = s.toLowerCase().replaceCharacters (" /+&'", "_____");
            return juce::File::createLegalFileName (s);
        };
        return clean (style) + "__" + clean (mood) + ".txt";
    }

    juce::String render (const juce::String& style, const juce::String& mood)
    {
        SongSettings s;
        s.style = style;
        s.mood = mood;
        applyGenreTracks (s);
        s.bpm = genreFor (style).bpm;
        juce::Random rng (kSeed);
        auto v = RuleGenerator::generateVariation (s, 0, rng, nullptr);

        juce::String out;
        out << "# " << style << " | " << mood << " | semilla " << juce::String (kSeed) << "\n";
        out << "compases " << v.bars << " | tono " << v.key << " | acordes " << v.chords
            << " | swing " << juce::String (v.swing, 3) << " | emocion " << v.mood << "\n";
        for (auto& t : v.tracks)
        {
            out << "[" << allInstruments()[(size_t) t.type].id << "] " << (int) t.notes.size() << " notas\n";
            auto notes = t.notes;
            std::sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b)
                       { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
            for (auto& n : notes)
                out << n.step << " " << n.length << " " << n.pitch << " " << n.velocity
                    << (n.tune != 0 ? " t" + juce::String (n.tune) : juce::String()) << "\n";
        }
        return out;
    }

    // Primeras líneas distintas, para enseñarlas en la CI.
    juce::String firstDifferences (const juce::String& expected, const juce::String& got, int maxLines = 6)
    {
        auto a = juce::StringArray::fromLines (expected), b = juce::StringArray::fromLines (got);
        juce::String out;
        int shown = 0;
        for (int i = 0; i < juce::jmax (a.size(), b.size()) && shown < maxLines; ++i)
        {
            auto x = a[i], y = b[i];
            if (x != y)
            {
                out << "    línea " << (i + 1) << ": antes «" << x << "» ahora «" << y << "»\n";
                ++shown;
            }
        }
        return out;
    }
}

int goldenCli (const juce::File& folder, bool update)
{
    if (update)
        folder.createDirectory();
    int checked = 0, changed = 0, missing = 0, written = 0;
    for (auto& style : availableStyles())
    {
        auto moods = Mood::namesFor (style);
        for (int m = 0; m < juce::jmin (3, moods.size()); ++m)
        {
            const auto mood = moods[m];
            const auto text = render (style, mood);
            // La misma semilla tiene que dar lo mismo dos veces seguidas.
            if (render (style, mood) != text)
            {
                std::cout << "NO DETERMINISTA: " << style << " / " << mood << "\n";
                ++changed;
                continue;
            }
            auto f = folder.getChildFile (fileNameFor (style, mood));
            ++checked;
            if (update)
            {
                if (! f.existsAsFile() || f.loadFileAsString() != text)
                {
                    f.replaceWithText (text, false, false, "\n");
                    ++written;
                }
                continue;
            }
            if (! f.existsAsFile())
            {
                std::cout << "FALTA: " << f.getFileName() << "\n";
                ++missing;
                continue;
            }
            const auto expected = f.loadFileAsString().replace ("\r\n", "\n");
            if (expected != text)
            {
                std::cout << "CAMBIA: " << style << " / " << mood << " (" << f.getFileName() << ")\n"
                          << firstDifferences (expected, text);
                ++changed;
            }
        }
    }
    if (update)
    {
        std::cout << "golden: " << checked << " casos, " << written << " reescritos en " << folder.getFullPathName() << "\n";
        return changed == 0 ? 0 : 1;
    }
    std::cout << "golden: " << checked << " casos, " << changed << " cambian, " << missing << " faltan\n";
    if (changed + missing > 0)
        std::cout << "Si el cambio es a propósito: RhythmAITests --golden tests/golden actualizar, y el commit dice \"regenerar golden\".\n";
    return changed + missing == 0 ? 0 : 1;
}
