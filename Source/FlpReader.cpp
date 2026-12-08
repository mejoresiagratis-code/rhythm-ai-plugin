#include "FlpReader.h"
#include "Text.h"

namespace
{
    juce::uint32 le32 (const juce::uint8* p) { return (juce::uint32) p[0] | ((juce::uint32) p[1] << 8) | ((juce::uint32) p[2] << 16) | ((juce::uint32) p[3] << 24); }
    juce::uint16 le16 (const juce::uint8* p) { return (juce::uint16) (p[0] | (p[1] << 8)); }

    // Desde FL 11.5 los textos van en UTF-16; antes en ASCII/ANSI.
    juce::String text (const juce::uint8* p, size_t n)
    {
        if (n >= 2 && n % 2 == 0)
        {
            size_t zeros = 0;
            for (size_t i = 1; i < n; i += 2) zeros += p[i] == 0 ? 1 : 0;
            if (zeros * 2 >= n / 2)
            {
                juce::String s;
                for (size_t i = 0; i + 1 < n; i += 2)
                {
                    const auto c = (juce::juce_wchar) le16 (p + i);
                    if (c == 0) break;
                    s += juce::String::charToString (c);
                }
                return s.trim();
            }
        }
        size_t len = 0;
        while (len < n && p[len] != 0) ++len;
        return juce::String::fromUTF8 ((const char*) p, (int) len).trim();
    }
}

namespace Flp
{
juce::String Project::channelName (int id) const
{
    auto it = channels.find (id);
    return it != channels.end() && it->second.isNotEmpty() ? it->second : "Canal " + juce::String (id + 1);
}

const Pattern* Project::pattern (int id) const
{
    for (auto& p : patterns) if (p.id == id) return &p;
    return nullptr;
}

std::vector<Project::Part> Project::parts() const
{
    std::vector<Part> out;
    for (auto& p : patterns)
    {
        std::map<int, int> count;
        for (auto& n : p.notes) ++count[n.channel];
        for (auto& c : count)
        {
            const auto pname = p.name.isNotEmpty() ? p.name : "Pattern " + juce::String (p.id);
            out.push_back ({ p.id, c.first, c.second, pname + juce::String::fromUTF8 (" \xc2\xb7 ") + channelName (c.first)
                                                      + " (" + juce::String (c.second) + " notas)" });
        }
    }
    std::stable_sort (out.begin(), out.end(), [] (const Part& a, const Part& b) { return a.notes > b.notes; });
    return out;
}

juce::MidiFile Project::toMidi (int patternId, int channelId) const
{
    juce::MidiMessageSequence seq;
    if (bpm > 0.0) seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    if (auto* p = pattern (patternId))
        for (auto& n : p->notes)
        {
            if (n.channel != channelId) continue;
            const auto key = juce::jlimit (0, 127, n.key);
            const auto vel = (juce::uint8) juce::jlimit (1, 127, n.velocity);
            seq.addEvent (juce::MidiMessage::noteOn (1, key, vel), (double) n.position);
            seq.addEvent (juce::MidiMessage::noteOff (1, key), (double) (n.position + juce::jmax ((juce::int64) 1, n.length)));
        }
    seq.updateMatchedPairs();
    juce::MidiFile f;
    f.setTicksPerQuarterNote (juce::jmax (1, ppq));
    f.addTrack (seq);
    return f;
}

bool read (const juce::File& file, Project& out, juce::String& error)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data)) { error = "no se pudo leer " + file.getFileName(); return false; }
    return parse (data, out, error);
}

bool parse (const juce::MemoryBlock& data, Project& out, juce::String& error)
{
    out = Project();
    const auto* b = (const juce::uint8*) data.getData();
    const size_t size = data.getSize();
    if (size < 22 || std::memcmp (b, "FLhd", 4) != 0) { error = "no es un proyecto de FL Studio (.flp)"; return false; }
    const auto headerLen = le32 (b + 4);
    if (headerLen < 6 || 8 + (size_t) headerLen + 8 > size) { error = "cabecera del .flp dañada"; return false; }
    out.ppq = juce::jmax (1, (int) le16 (b + 12));
    size_t pos = 8 + headerLen;
    if (std::memcmp (b + pos, "FLdt", 4) != 0) { error = "falta el bloque de datos del .flp"; return false; }
    const size_t end = juce::jmin (size, pos + 8 + (size_t) le32 (b + pos + 4));
    pos += 8;

    int currentPattern = 0, currentChannel = -1;
    bool channelNamed = false, channelInternal = false;
    std::map<int, Pattern> patterns;
    while (pos < end)
    {
        const int id = b[pos++];
        size_t len = 0;
        if (id < 64) len = 1;
        else if (id < 128) len = 2;
        else if (id < 192) len = 4;
        else
        {
            int shift = 0;
            while (pos < end)
            {
                const auto c = b[pos++];
                len |= (size_t) (c & 0x7f) << shift;
                shift += 7;
                if ((c & 0x80) == 0 || shift > 28) break;
            }
        }
        if (pos + len > end) break;
        const auto* p = b + pos;
        pos += len;

        switch (id)
        {
            case TempoOld: if (out.bpm <= 0.0) out.bpm = le16 (p); break;
            case Tempo:    out.bpm = le32 (p) / 1000.0; break;
            case FlVersion: out.version = text (p, len); break;
            case PatNew:   currentPattern = le16 (p); patterns[currentPattern].id = currentPattern; break;
            case PatName:  patterns[currentPattern].id = currentPattern; patterns[currentPattern].name = text (p, len); break;
            case ChanNew:  currentChannel = le16 (p); channelNamed = channelInternal = false; out.channels[currentChannel]; break;
            case ChanName:
                // El primer nombre tras "canal nuevo" es el del canal (los siguientes son de efectos del mezclador).
                if (currentChannel >= 0 && ! channelNamed) { out.channels[currentChannel] = text (p, len); channelNamed = true; }
                break;
            case ChanInternalName:
                if (currentChannel >= 0 && ! channelNamed && ! channelInternal) { out.channels[currentChannel] = text (p, len); channelInternal = true; }
                break;
            case PatNotes:
            {
                auto& pat = patterns[currentPattern];
                pat.id = currentPattern;
                for (size_t i = 0; i + 24 <= len; i += 24)
                {
                    const auto* n = p + i;
                    Note note;
                    note.position = le32 (n);
                    note.channel = le16 (n + 6);
                    note.length = le32 (n + 8);
                    note.key = le16 (n + 12);
                    note.velocity = juce::jlimit (1, 127, (int) n[21]);
                    pat.notes.push_back (note);
                }
                break;
            }
            default: break;
        }
    }
    for (auto& entry : patterns)
        if (! entry.second.notes.empty())
        {
            auto pat = entry.second;
            std::sort (pat.notes.begin(), pat.notes.end(), [] (const Note& x, const Note& y) { return x.position < y.position; });
            out.patterns.push_back (std::move (pat));
        }
    if (out.patterns.empty()) { error = U ("el proyecto no tiene notas en ningún pattern"); return false; }
    return true;
}
}
