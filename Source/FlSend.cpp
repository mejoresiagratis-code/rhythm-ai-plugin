#include "FlSend.h"
#include "Compose.h"
#include "Text.h"

namespace FlSend
{
std::vector<Channel> channelsFrom (const juce::var& canales)
{
    std::vector<Channel> out;
    if (auto* a = canales.getArray())
        for (auto& r : *a)
            if (r.isObject()) out.push_back ({ (int) r["indice"], r["nombre"].toString() });
    return out;
}

bool isDrumPiece (const juce::String& trackId)
{
    for (auto& t : juce::StringArray::fromTokens (trackId, "+", "")) if (DrumMap::noteFor (t) < 0) return false;
    return trackId.isNotEmpty();
}

juce::String labelFor (const juce::String& trackId)
{
    if (trackId.containsChar ('+'))
    {
        juce::StringArray parts;
        for (auto& t : juce::StringArray::fromTokens (trackId, "+", "")) parts.add (labelFor (t));
        return parts.joinIntoString (" + ");
    }
    for (auto& p : DrumMap::all()) if (trackId == p.id) return p.label;
    for (auto& i : allInstruments()) if (trackId == i.id) return i.label;
    return trackId;
}

namespace
{
    juce::StringArray keywords (const juce::String& id)
    {
        if (id == "kick")     return { "kick", "bombo", "bd", "kik" };
        if (id == "snare")    return { "snare", "caja", "sd" };
        if (id == "clap")     return { "clap", "palma" };
        if (id == "hat")      return { "closed hat", "hat", "hh", "hihat", "hi-hat", "charles" };
        if (id == "open_hat") return { "open hat", "open", "oh" };
        if (id == "hit")      return { "perc", "hit" };
        if (id == "shaker")   return { "shaker", "shake" };
        if (id == "tom")      return { "tom" };
        if (id == "cymbal")   return { "cymbal", "crash", "ride", "platillo" };
        if (id == "riser")    return { "riser", "fx", "sweep" };
        if (id == "bajo")     return { "bass", "bajo", "sub", "808" };
        if (id == "acordes")  return { "chord", "acorde", "keys", "piano" };
        if (id == "pad")      return { "pad", "string" };
        if (id == "lead")     return { "lead", "screech", "melod" };
        if (id == "pluck")    return { "pluck" };
        if (id == "synth")    return { "synth", "stab", "hoover" };
        return { id };
    }
}

int propose (const juce::String& trackId, const std::vector<Channel>& chans, const std::vector<int>& used)
{
    const auto words = keywords (trackId);
    for (auto& w : words)   // la palabra más clara primero
        for (auto& c : chans)
        {
            if (std::find (used.begin(), used.end(), c.index) != used.end()) continue;
            const auto name = c.name.toLowerCase();
            // Palabras cortas ("bd", "oh", "hh") solo como palabra entera; las largas, en cualquier sitio.
            const bool hit = w.length() <= 3 ? juce::StringArray::fromTokens (name.replaceCharacters ("_-.#()", "      "), " ", "").contains (w)
                                             : name.contains (w);
            // "open hat" no vale para el hat cerrado.
            if (hit && trackId == "hat" && w == "hat" && name.contains ("open")) continue;
            if (hit) return c.index;
        }
    return -1;
}

bool toSteps (const Engine::Clip& clip, std::map<int, int>& steps, int& totalSteps)
{
    steps.clear();
    const int sixteenth = juce::jmax (1, clip.ppq / 4);
    totalSteps = juce::jmax (1, clip.bars) * 16;
    if (clip.track.contains ("riser") || ! Compose::isStepGrid (clip)) return false;   // el riser es una nota larga: al piano roll
    for (auto& n : clip.notes)
    {
        const int s = n.tick / sixteenth;
        if (s < 0 || s >= totalSteps) continue;
        steps[s] = juce::jlimit (1, 127, juce::jmax (steps[s], n.velocity));
    }
    return true;
}

juce::StringArray stepCalls (int ch, int pattern, const std::vector<int>& before, const std::map<int, int>& after, int totalSteps)
{
    juce::StringArray off, on, vel;
    const auto c = juce::String (ch);
    for (int s = 0; s < totalSteps; ++s)
    {
        const bool was = s < (int) before.size() ? before[(size_t) s] != 0 : before.empty();   // sin lectura: se apaga todo
        const bool now = after.count (s) > 0;
        if (was && ! now) off.add ("call channels.setGridBit " + c + " " + juce::String (s) + " 0");
        if (now && ! (s < (int) before.size() && before[(size_t) s] != 0)) on.add ("call channels.setGridBit " + c + " " + juce::String (s) + " 1");
    }
    for (auto& [s, v] : after)   // velocity solo después de encender (ADR 0008)
        vel.add ("call channels.setStepParameterByIndex " + c + " " + juce::String (pattern) + " " + juce::String (s) + " 1 " + juce::String (v));
    off.addArray (on);
    off.addArray (vel);
    return off;
}

juce::StringArray undoStepCalls (int ch, const std::vector<int>& before, const std::map<int, int>& after)
{
    juce::StringArray out;
    const auto c = juce::String (ch);
    for (auto& [s, v] : after)
        if (! (s < (int) before.size() && before[(size_t) s] != 0)) out.add ("call channels.setGridBit " + c + " " + juce::String (s) + " 0");
    for (int s = 0; s < (int) before.size(); ++s)
        if (before[(size_t) s] != 0 && after.count (s) == 0) out.add ("call channels.setGridBit " + c + " " + juce::String (s) + " 1");
    return out;
}

juce::StringArray batch (const juce::StringArray& calls, int perBatch)
{
    juce::StringArray out;
    for (int i = 0; i < calls.size(); i += perBatch)
    {
        juce::StringArray part;
        for (int k = i; k < juce::jmin (calls.size(), i + perBatch); ++k) part.add (calls[k]);
        out.add ("multi " + part.joinIntoString (" | "));
    }
    return out;
}

std::vector<int> parseBits (const juce::String& reply)
{
    std::vector<int> out;
    for (auto& line : juce::StringArray::fromLines (reply))
    {
        const auto t = line.trim();
        if (t.isEmpty()) continue;
        out.push_back (t == "1" || t == "True" ? 1 : 0);
    }
    return out;
}

namespace
{
    juce::String pyPath (const juce::File& f) { return "r'" + f.getFullPathName().replace ("'", "") + "'"; }
}

juce::String sendScript (const Engine::Clip& clip, bool drumPiece, const juce::File& backup, const juce::File& ack, int seq)
{
    const double toFine = 96.0 / juce::jmax (1, clip.ppq);   // el script trabaja en 1/96 de negra
    juce::StringArray notes;
    for (auto& n : clip.notes)
        notes.add ("(" + juce::String (juce::roundToInt (n.tick * toFine)) + ", " + juce::String (juce::jmax (1, juce::roundToInt (n.length * toFine)))
                   + ", " + juce::String (drumPiece ? 60 : juce::jlimit (0, 127, n.pitch)) + ", " + juce::String (juce::jlimit (1, 127, n.velocity) / 127.0, 3) + ")");
    juce::String s;
    s << "\"\"\"Rhythm AI 2: pone en el piano roll abierto la pista '" << clip.track << "' (envio " << seq << ").\n"
         "Lo que habia se guarda para el boton Deshacer de Rhythm AI. Lo escribe el plugin en cada envio.\"\"\"\n"
         "import flpianoroll as flp\n"
         "import json\n\n"
         "ENVIO = " << seq << "\n"
         "NOTAS = [" << notes.joinIntoString (", ") << "]\n"
         "ANTES = " << pyPath (backup) << "\n"
         "HECHO = " << pyPath (ack) << "\n\n"
         "def apply(form=None):\n"
         "    ppq = flp.score.PPQ\n"
         "    viejas = []\n"
         "    for i in range(flp.score.noteCount):\n"
         "        n = flp.score.getNote(i)\n"
         "        viejas.append([n.time, n.length, n.number, n.velocity])\n"
         "    with open(ANTES, 'w') as f:\n"
         "        json.dump({'ppq': ppq, 'notas': viejas}, f)\n"
         "    escala = ppq / 96.0\n"
         "    flp.score.clearNotes(True)\n"
         "    for t, l, num, vel in NOTAS:\n"
         "        n = flp.Note()\n"
         "        n.time = int(t * escala)\n"
         "        n.length = max(1, int(l * escala))\n"
         "        n.number = num\n"
         "        n.velocity = vel\n"
         "        flp.score.addNote(n)\n"
         "    with open(HECHO, 'w') as f:\n"
         "        f.write(str(ENVIO))\n";
    return s;
}

juce::String restoreScript (const juce::File& backup, const juce::File& ack, int seq)
{
    juce::String s;
    s << "\"\"\"Rhythm AI 2: Deshacer el ultimo envio en el piano roll abierto (envio " << seq << ").\"\"\"\n"
         "import flpianoroll as flp\n"
         "import json\n\n"
         "ENVIO = " << seq << "\n"
         "ANTES = " << pyPath (backup) << "\n"
         "HECHO = " << pyPath (ack) << "\n\n"
         "def apply(form=None):\n"
         "    with open(ANTES, 'r') as f:\n"
         "        d = json.load(f)\n"
         "    escala = flp.score.PPQ / float(d.get('ppq', flp.score.PPQ))\n"
         "    flp.score.clearNotes(True)\n"
         "    for t, l, num, vel in d.get('notas', []):\n"
         "        n = flp.Note()\n"
         "        n.time = int(t * escala)\n"
         "        n.length = max(1, int(l * escala))\n"
         "        n.number = num\n"
         "        n.velocity = vel\n"
         "        flp.score.addNote(n)\n"
         "    with open(HECHO, 'w') as f:\n"
         "        f.write(str(ENVIO))\n";
    return s;
}
}
