#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <functional>

// ============================================================================
// Audio → MIDI dentro del plugin, sin internet y sin coste.
//  · Melodías (lead, screech, bajo, pad, acordes): Basic Pitch de Spotify
//    (licencia Apache 2.0) ejecutado con ONNX Runtime, que se carga al usarlo.
//  · Batería: detector de golpes propio (kick por subida de graves, hats por
//    agudos, snare/clap por medios).
//  · Tempo y primer tiempo: autocorrelación de los ataques y ajuste fino de la rejilla.
// ============================================================================

namespace AudioToMidi
{
    // Audio en mono. Lee wav, aiff, flac, ogg y mp3 con JUCE; en Windows, el resto
    // (m4a, aac, wma...) con Media Foundation, que viene con el sistema.
    bool loadMono (const juce::File&, std::vector<float>& out, double& sampleRate, juce::String& error);
    std::vector<float> resample (const std::vector<float>& in, double fromRate, double toRate);

    // ---- Tempo -------------------------------------------------------------
    struct Grid
    {
        double bpm = 0.0;
        double firstBeat = 0.0;   // segundos del audio donde cae un tiempo (el primero >= 0)
        double confidence = 0.0;  // 0..1: lo bien que caen los ataques en la rejilla de semicorcheas
        double secondsToBeats (double t) const { return (t - firstBeat) * bpm / 60.0; }
    };
    // Ataques (en segundos) y su fuerza, en una pasada por bandas.
    struct Onset { double time; float strength; float low, mid, high, lowRise, earlyRise = 0; };
    std::vector<Onset> detectOnsets (const std::vector<float>& mono, double sampleRate);
    // preferredBpm: si el tempo es ambiguo (doble o mitad), el más cercano a este.
    Grid detectGrid (const std::vector<Onset>&, double preferredBpm, double minBpm = 60.0, double maxBpm = 200.0);

    // ---- Batería -----------------------------------------------------------
    enum class Piece { Kick = 0, Snare, Hat };
    struct DrumHit { double time; Piece piece; int velocity; };
    std::vector<DrumHit> classifyDrums (const std::vector<Onset>&);

    // ---- Melodías (Basic Pitch) ------------------------------------------
    struct NoteEvent { double start, end; int pitch; float amplitude; };

    struct PitchOptions
    {
        float onsetThreshold = 0.5f;     // 0..1: más alto = menos notas
        float frameThreshold = 0.3f;
        double minNoteMs = 58.0;
        int minPitch = 0, maxPitch = 127;
        bool inferOnsets = true, melodiaTrick = true;
    };

    // Salida del modelo: matrices [frame][88 notas] (nota y ataque), 86 frames por segundo.
    struct Posteriorgram { int frames = 0; std::vector<float> note, onset; };
    // Paso de la salida del modelo a notas: copia exacta del de Basic Pitch (note_creation.py).
    std::vector<NoteEvent> notesFromPosteriorgram (Posteriorgram, const PitchOptions&);
    // Une las notas iguales que Basic Pitch corta en dos aunque el sonido sigue (un golpe de batería que se cuela,
    // o un ataque detectado dos veces). Solo une si la nota no baja del umbral antes del corte: una nota
    // repetida de verdad se apaga un momento entre las dos.
    std::vector<NoteEvent> joinHeldNotes (std::vector<NoteEvent>, const Posteriorgram&, float frameThreshold);

    // ¿Está ONNX Runtime junto al plugin? Si no, error dice qué falta.
    bool basicPitchAvailable (juce::String& error);
    // Audio a 22050 Hz mono → salida del modelo. progress (0..1) puede devolver false para cancelar.
    bool runBasicPitch (const std::vector<float>& mono22050, Posteriorgram& out, juce::String& error,
                        std::function<bool (double)> progress = {});

    constexpr double kModelRate = 22050.0;

    // ---- Alinear dos audios (stems de un tema, aunque duren distinto) ------
    // Huella: subida de energía en 24 bandas, 50 veces por segundo.
    struct Fingerprint { std::vector<std::vector<float>> bands; double fps = 50.0; bool empty() const { return bands.empty(); } };
    Fingerprint fingerprint (const std::vector<float>& mono, double sampleRate);
    // Segundos que hay que sumar a un tiempo de "other" para llevarlo al de "ref" (other empieza en ref + offset).
    // quality: pico frente al segundo mejor (1 = sin parecido claro; los stems de un mismo tema dan 1,9 o más).
    double alignOffset (const Fingerprint& ref, const Fingerprint& other, double& quality);

    // ---- Todo junto --------------------------------------------------------
    struct Conversion
    {
        bool drums = false;
        juce::String name;
        double seconds = 0.0;
        Grid grid;
        std::vector<NoteEvent> notes;   // melodía, en segundos
        std::vector<DrumHit> hits;      // batería, en segundos
        Fingerprint print;              // para alinear con otros audios
        double nudgeBeats = 0.0;        // "Mover": desplazamiento a mano, en negras
    };
    // Usa el tempo y el primer tiempo de una referencia (tema completo o batería): las negras quedan contadas
    // desde el primer tiempo de la referencia, así el MIDI cae en su sitio del tema.
    void alignTo (Conversion&, const Grid& referenceGrid, double offsetSeconds);
    // Lee el audio, saca el tempo y lo pasa a notas o golpes. Para la batería no hace falta ONNX Runtime.
    bool convert (const juce::File&, bool drums, double preferredBpm, Conversion&, juce::String& error,
                  std::function<bool (double)> progress = {});

    // Notas en negras desde el primer tiempo, ajustadas a semicorcheas (o a tresillos si encajan mejor).
    // La batería sale con su nota General MIDI (kick 36, snare 38, hat 42).
    struct BeatNote { double start, end; int pitch, velocity; };
    std::vector<BeatNote> toBeats (const Conversion&);
    int gmNoteFor (Piece);
    // Compás (desde 0) donde empiezan los maxBars compases con más notas.
    int busiestWindow (const std::vector<BeatNote>&, int maxBars);
    // .mid con todas las notas; pitch >= 0 = todas en esa nota (C5 = 60 para samples en FL).
    bool writeMidi (const std::vector<BeatNote>&, double bpm, const juce::File&, const juce::String& trackName, int pitch = -1);

    // Dónde busca ONNX Runtime (junto al .vst3 o al .exe). Las pruebas pueden cambiarlo.
    juce::File runtimeLibrary();
    void setRuntimeLibraryOverride (const juce::File&);
}
