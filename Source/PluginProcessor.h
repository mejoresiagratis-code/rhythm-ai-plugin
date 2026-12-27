#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Song.h"
#include "Generator.h"
#include "Arrange.h"
#include "OllamaGenerator.h"
#include "DrumSynth.h"
#include "ToneSynth.h"
#include "Tweaks.h"
#include "Melody.h"
#include "McpFormat.h"
#include "McpServer.h"
#include "FlProject.h"
#include "FlSender.h"
#include "SamplePlayer.h"
#include "HostedPlugins.h"
#include "FlpReader.h"
#include "Mood.h"
#include "Description.h"
#include "ClaudeBridge.h"
#include "AudioToMidi.h"
#include "Engine.h"
#include <map>

class RhythmAIProcessor : public juce::AudioProcessor,
                          public juce::ChangeBroadcaster,
                          private juce::Timer
{
public:
    RhythmAIProcessor();
    ~RhythmAIProcessor() override { aliveFlag->store (false); }

    // --- AudioProcessor ---
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Rhythm AI"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Lógica del plugin (hilo de la interfaz) ---
    SongSettings settings;
    juce::String statusText { "Elige instrumentos y pulsa Generar." };

    void generate (bool useAI);
    // La pista fijada manda en la armonía (Ajustes > General lo puede apagar).
    bool harmonizeWithLocked() const { return ! getUserFlag ("sinArmonizarFijada"); }

    // --- Descripción para Claude: petición pendiente que Claude atiende con sus herramientas ---
    juce::var claudeRequest;                        // void = ninguna
    bool claudeAvailable() const;                   // Claude Code instalado o Claude Desktop conectado
    // Fuentes de música (2.0.53, pedido de Pablo): IA local, Claude y motor de reglas se pueden encender y apagar por separado.
    // Con las reglas apagadas nada se rellena ni se descarta: se ve lo que escribió cada fuente. Se guardan entre sesiones. De fábrica solo están encendidas las Reglas (pedido de Pablo, 13 dic).
    bool sourceLocalAI() const { return userSettings->getBoolValue ("fuenteIA", false); }
    bool sourceClaude() const  { return userSettings->getBoolValue ("fuenteClaude", false); }
    bool sourceRules() const   { return userSettings->getBoolValue ("fuenteReglas", true); }
    void setSource (int which, bool on);   // 0 IA local, 1 Claude, 2 Reglas
    juce::String sourcesText() const;      // "IA local + Claude + Reglas" (lo que está encendido)
    bool sendDescriptionToClaude() const { return ! getUserFlag ("sinDescripcionAClaude"); }
    juce::var takeClaudeRequest();                  // herramienta peticion_pendiente
    juce::String claudeCodePath() const;            // vacío si no está
    void resetAll();   // botón "Nuevo": todo como recién instalado (ajustes, variaciones, samples, melodía)
    void cancelGeneration() { ollama.cancel(); }
    bool isGenerating() const { return ollama.isBusy(); }

    const std::vector<Variation>& getVariations() const { return variations; }
    int getSelectedIndex() const { return selected; }
    const Variation* getSelected() const;          // tal como suena (con los ajustes en vivo)
    void select (int index);
    // Ajustes en vivo sobre la variación elegida (no hace falta regenerar).
    void setLiveDensity (Instrument, int shift);   // -2..+2
    void setLiveSwing (int choice);                // -1 = original
    // Swing de la barra: el de los ajustes (-1 = según género) y, al momento, el de todas las variaciones.
    void setSongSwing (int choice);
    int getLiveDensity (Instrument) const;
    void setLivePieceDensity (int piece, int shift);   // se suma a la de toda la percusión
    int getLivePieceDensity (int piece) const;
    int getLiveSwing() const;
    void settingsChanged() { publishSelected(); }   // p. ej. nota de salida de la percusión
    // Cambió un ajuste de una pista (o pieza): se rehace solo esa pista en las variaciones, al momento
    // (con un respiro de 150 ms por si se está arrastrando un control). piece >= 0 = pieza de percusión.
    // switchOnly: solo se encendió o apagó la pista; la escucha sigue (lo demás no cambia y nada se queda colgado).
    void trackSettingsChanged (Instrument, int piece = -1, bool switchOnly = false);
    bool liveTrackChanges() const { return ! getUserFlag ("sinCambiosAlMomento"); }
    int regenerateTracksNow();                      // devuelve cuántas variaciones cambió
    // Edición manual: si hay nota de esa altura en la casilla [step, step + cell) se borra; si no, se añade.
    // Devuelve true si añadió una nota.
    bool toggleNote (Instrument, int step, int cell, int pitch, int velocity);
    void setNoteLength (Instrument, int step, int pitch, int length);   // al arrastrar el borde de una nota
    // Edición de notas ya puestas (identificadas por paso y altura). beginEdit guarda el estado para Deshacer.
    void beginEdit();
    bool moveNote (Instrument, int step, int pitch, int newStep, int newPitch);
    bool deleteNote (Instrument, int step, int pitch);
    void setNoteVelocity (Instrument, int step, int pitch, int velocity);
    bool undo();                                    // deshace la última edición manual de la variación elegida
    bool canUndo() const { return ! undoStack.empty(); }

    // Semilla (#23): la del último Generar con el motor de reglas. Fija = todos los Generar usan esa.
    juce::int64 getLastSeed() const { return lastSeed; }
    juce::int64 getFixedSeed() const { return fixedSeed; }
    void setFixedSeed (juce::int64 seed) { fixedSeed = juce::jlimit ((juce::int64) 0, Engine::kMaxSeed, seed); sendChangeMessage(); }
    void generateWithSeed (juce::int64 seed) { nextSeed = seed; generate (false); }   // una vez, sin fijarla
    // "¿Por qué suena así?": valores de la variación elegida y quién los decidió (vacío si no es del motor).
    std::vector<Engine::TraceRow> explainSelected() const;
    juce::String explainSelectedCsv() const;
    const SongSettings& getGeneratedWith() const { return generatedWith; }   // ajustes del último Generar (Patrones por género)
    juce::String undoName() const;   // "Generar", "Editar notas"... (vacío si no hay nada que deshacer)
    void pushUndo (const juce::String& name);

    // Para arrastrar al DAW (percusión: un elemento → su .mid en C5; varios → un .mid, una nota por elemento).
    // piece >= 0: solo esa pieza de percusión (kick, snare...), en su nota de salida (C5 por defecto).
    juce::File exportTrackToTemp (Instrument, int piece = -1) const;
    juce::String dragLabel (Instrument, int piece = -1) const;
    static Track pieceOnly (const Track& drums, int piece);
    static Track kitOnly (const Track& drums);      // percusión sin el riser (que va en el grupo FX, aparte)
    bool writePercussion (const Variation&, const Track& drums, const juce::File& folder, juce::File& written) const;
    // Guardar todo: pistas separadas (un .mid por pista y por pieza), un solo .mid multipista o las dos cosas.
    enum class SaveMode { separate, multitrack, both };
    juce::File exportAll (const juce::File& folder, SaveMode mode = SaveMode::separate) const;
    bool exportMultitrack (const Variation&, const juce::File& file) const;
    double getExportBpm() const;

    // --- Tu melodía: cargar o grabar un MIDI propio y sacar variaciones ---
    Melody::Source melody;
    Melody::Options melodyOptions;
    bool loadMelodyFile (const juce::File&);        // deja el resultado en statusText
    // Notas de un pattern y canal de un proyecto de FL (.flp) como "Tu melodía"; -1 = la parte con más notas.
    // También pone el tempo del proyecto.
    bool loadMelodyFromFlp (const juce::File&, int pattern = -1, int channel = -1);
    juce::String melodySummary() const;             // tonalidad, acordes y notas que chocan
    void createMelodyVariations();                  // sustituye la lista de variaciones
    void startRecording();
    void stopRecording();                           // también para solo cuando FL se para
    bool isRecording() const { return recordArmed.load(); }
    int recordedNoteCount() const { return (int) recNotes.size(); }

    // --- Audio a MIDI: un instrumento (Basic Pitch) va a Tu melodía; la batería, a la lista de variaciones ---
    // Corre en segundo plano. Guarda además los .mid completos en Documentos/Rhythm AI/Audio a MIDI/<nombre>.
    // Opciones de la ventana "Desde audio".
    struct AudioImport
    {
        Instrument as = Instrument::Lead;   // Drums = batería (detector de golpes); el resto, Basic Pitch
        int align = 0;                      // 0 = busca el tiempo 1 solo, 1 = con el último audio con golpes, 2 = con un archivo
        juce::File referenceFile;           // align == 2: el tema completo o su batería
        bool fresh = false;                 // empezar de cero (si no, se añade a lo que hay)
        bool saveFirst = false;             // guardar un preset antes de cambiar nada
        bool drums() const { return as == Instrument::Drums; }
    };
    void convertAudio (const juce::File&, const AudioImport&);
    void convertAudio (const juce::File& f, bool drums) { AudioImport o; o.as = drums ? Instrument::Drums : melodyOptions.as; convertAudio (f, o); }
    bool hasAudioReference() const { return ! audioReference.print.empty(); }
    juce::String audioReferenceName() const { return audioReference.name; }
    // Mover lo último que se pasó desde audio (en negras: 0.25 = una semicorchea). Rehace la melodía o la batería.
    bool canNudgeAudio() const { return lastConversion != nullptr && ! isConvertingAudio(); }
    void nudgeAudio (double beats);
    double audioNudge() const { return lastConversion != nullptr ? lastConversion->nudgeBeats : 0.0; }
    void cancelAudioConversion() { if (audioJob != nullptr) audioJob->cancel = true; }
    bool isConvertingAudio() const { return audioJob != nullptr && audioJob->running.load(); }
    double audioConversionProgress() const { return audioJob != nullptr ? audioJob->progress.load() : 0.0; }
    static bool isAudioFile (const juce::String& path);
    static juce::File audioToMidiFolder();

    // --- Tus samples para escuchar (un slot por instrumento y por pieza de percusión) ---
    bool loadSample (int slot, const juce::File&);      // deja el resultado en statusText
    void clearSample (int slot);
    std::shared_ptr<const SampleSlot> sampleIn (int slot) const;
    int getSampleRoot (int slot) const { return sampleRoot[(size_t) slot].load(); }
    void setSampleRoot (int slot, int note) { sampleRoot[(size_t) slot] = juce::jlimit (0, 127, note); }

    // --- Claude (servidor MCP dentro del plugin, en 127.0.0.1) ---
    juce::var handleMcpCommand (const juce::var&);  // devuelve la respuesta
    juce::String mcpStatus() const { return mcp.statusText(); }
    McpServer& getMcp() { return mcp; }
    FlProject& getFl() { return flProject; }   // FL Link en solo lectura (#28)
    // Enviar a FL (#32): pistas y piezas de la variación elegida (sin las silenciadas) y el mapa pista -> canal de FL.
    FlSender& getFlSender() { return flSender; }
    std::vector<Engine::Clip> clipsToSend() const;
    juce::String flMapName (const juce::String& track) const;     // nombre del canal de FL guardado ("" = no enviar)
    int flMapIndex (const juce::String& track) const;             // -1 si no hay
    void setFlMap (const juce::String& track, int index, const juce::String& name);
    bool flCopyPattern = true;                                    // copia del pattern antes de enviar (por defecto, sí)
    // Nombre de esta instancia para Claude (vacío = el del canal de FL o "Rhythm AI N"); se guarda con el proyecto.
    void setInstanceName (const juce::String& name) { mcp.setInstanceName (name); }
    void updateTrackProperties (const TrackProperties& props) override { mcp.setHostName (props.name); }

    // Lo que Claude pide ver en la interfaz (pista a la vista, vista Todas). La interfaz lo recoge.
    struct ViewRequest { int instrument = -1, piece = -1; bool all = false; };
    std::atomic<int> viewRequestVersion { 0 };
    ViewRequest viewRequest;

    // --- Presets de configuración (ajustes, pistas y sonidos; sin variaciones) ---
    static juce::File presetFolder();               // Documentos\Rhythm AI\Presets
    juce::Array<juce::File> listPresets() const;
    bool savePreset (const juce::String& name, juce::File& written, juce::String& error);
    bool loadPreset (const juce::File&, juce::String& error);
    std::atomic<int> settingsVersion { 0 };         // sube cuando los ajustes cambian desde fuera (para la interfaz)

    bool getUserFlag (const juce::String& key) const;          // preferencias del usuario en este PC (p. ej. guía vista)
    void setUserFlag (const juce::String& key, bool value);
    double getUserNumber (const juce::String& key, double fallback) const;
    void setUserNumber (const juce::String& key, double value);
    juce::String getOllamaModel() const;
    void setOllamaModel (const juce::String&);
    juce::String getOllamaHost() const;
    void setOllamaHost (const juce::String&);

    // --- Sonido de cada pista al escuchar (una por instrumento y una por pieza de percusión; índice = slot de Samples) ---
    enum SoundSource { SoundInternal = 0, SoundSample = 1, SoundFl = 2, SoundVst = 3 };
    int getSoundSource (int slot) const { return juce::isPositiveAndBelow (slot, Samples::kNumSlots) ? soundSource[(size_t) slot].load() : 0; }
    void setSoundSource (int slot, int source);     // "Canal de FL" solo puede tenerlo una pista: las demás vuelven a su sonido
    int flSlot() const;                             // la pista que sale por MIDI a FL (-1 = ninguna)
    juce::String slotLabel (int slot) const;        // "Bajo", "Kick", "Percusión"
    juce::String soundLabel (int slot) const;       // texto corto del sonido: "Interno", "bass.wav", "Canal de FL"
    void sendTestNotes (int slot) { testRequest = slot; }   // 4 notas por MIDI para comprobar la conexión con FL
    // VST3 dentro del plugin (hilo de mensajes).
    bool loadVst (int slot, const juce::File&);    // deja el resultado en statusText
    void unloadVst (int slot);
    void showVstWindow (int slot) { hosted.showWindow (slot); }
    juce::String vstName (int slot) const { return hosted.nameIn (slot); }
    juce::StringArray recentVsts() const;          // últimos .vst3 usados en este PC

    // --- Compartido con el hilo de audio ---
    std::atomic<bool> previewSound { true };
    std::atomic<int> viewedInstrument { 0 };
    std::atomic<bool> internalPlay { false };
    // Al editar notas se para la escucha (y se cortan las que suenan) para que nada se solape.
    void stopForEdit();
    // Las pistas de unas variaciones nuevas (Tu melodía, Claude, IA) se encienden: solo suena lo activado.
    void enableTracksIn (const std::vector<Variation>&);
    juce::uint64 enabledMask() const;
    std::atomic<bool> followHost { false };   // sonar también con el play de FL (por defecto no)
    std::atomic<int>  soloInstrument { -1 };     // -1 = todos
    std::atomic<int>  soloPiece { -1 };          // con la percusión en solo: -1 = todas las piezas
    std::atomic<int>  viewedPiece { -1 };        // pestaña de una pieza de percusión (-1 = todas)
    // Mute por pista o pieza (varias a la vez), solo para la escucha: no cambia lo que se genera ni lo que se guarda.
    bool isMuted (Instrument, int piece) const;
    void setMuted (Instrument, int piece, bool muted);
    int  mutedCount() const;
    // Una voz (como "Mono" en el canal de FL: cada nota corta la anterior) o notas que se solapan.
    // Afecta a lo que suena y a los .mid que se guardan o arrastran.
    bool isMono (Instrument) const;
    void setMono (Instrument, bool mono);
    std::atomic<double> playheadStep { -1.0 };
    std::atomic<double> hostBpm { 0.0 };

private:
    void timerCallback() override;
    // Aviso a FL de cambios sin guardar (#20).
    juce::int64 stateHash();
    void checkUnsavedChanges();
    juce::int64 knownStateHash = 0;
    int dirtyTicks = 0;
    juce::var soundsToVar() const;                  // fuentes, samples y VST3 (con su preset)
    void soundsFromVar (const juce::var&, juce::StringArray& missing);
    juce::var handleMcpTool (const juce::var& cmd, juce::StringArray& done, juce::StringArray& errors, bool& ok);   // herramientas v1.0.23
    bool applyNoteEdits (Instrument, int piece, const juce::var& changes, int stepsPerBar, juce::StringArray& done, juce::StringArray& errors);                  // recoge las notas grabadas y las órdenes de Claude
    void drainRecording();
    std::array<bool, kNumInstruments> pendingTracks {};
    std::array<bool, DrumMap::kNumPieces> pendingPieces {};
    juce::uint32 pendingSince = 0;
    bool pendingSwitchOnly = true;
    juce::var stateForMcp (bool withSelectedNotes) const;
    void finishRecording();
    void publishSelected();
    std::atomic<bool> flushVoices { false };
    std::atomic<juce::uint64> muteMask { 0 };    // bits como enabledMask: 0-6 instrumentos, 16+ piezas
    static int muteBit (Instrument t, int piece) { return t == Instrument::Drums && piece >= 0 ? 16 + piece : (int) t; }
    std::array<int, kNumInstruments> voiceMode {};   // Track::voices de cada instrumento (0 = según instrumento)
    void applyVoices (Variation&) const;
    // Notas que están sonando (por instrumento y nota): si su pista deja de sonar (apagada, mute, solo
    // de otra o editada), se cortan al momento y ninguna se queda colgada.
    std::array<std::array<juce::uint8, 128>, kNumInstruments> held {};
    std::array<juce::uint64, kNumInstruments> heardHash {};
    juce::uint64 publishedMask = 0;
    void addVariation (Variation v);
    void generateWithRules (const std::optional<Variation>& locked, const juce::String& status);
    juce::String lastDescriptionApplied;            // la descripción ya pasó tempo, tonalidad y pistas a los ajustes
    juce::String prepareForGeneration (const std::optional<Variation>& locked);   // devuelve el aviso para el estado
    void askClaude (const juce::String& understood);
    std::shared_ptr<std::atomic<bool>> aliveFlag = std::make_shared<std::atomic<bool>> (true);
    struct AudioJob { std::atomic<bool> running { true }, cancel { false }; std::atomic<double> progress { 0.0 }; };
    std::shared_ptr<AudioJob> audioJob;
    // Último audio con golpes (o el archivo elegido para alinear): los demás audios se cuadran con él.
    struct AudioReference { AudioToMidi::Fingerprint print; AudioToMidi::Grid grid; juce::String name; };
    AudioReference audioReference;
    std::unique_ptr<AudioToMidi::Conversion> lastConversion;   // para "Mover"
    AudioImport lastImport;
    void applyAudioConversion (AudioToMidi::Conversion, const AudioImport&, bool fromNudge, const juce::String& alignNote);
    juce::String detectAudioSettings (const std::vector<AudioToMidi::BeatNote>&, const AudioImport&, int bars, double bpm);
    mutable juce::String cachedClaudePath;
    mutable juce::uint32 cachedClaudeTime = 0;

    struct Event { int sample; bool on; Instrument type; int note; int velocity; bool external = false; int tune = 0; float seconds = 0.0f; };
    void schedule (const Variation&, double ppqStart, double ppqEnd, double samplesPerBeat, int numSamples, std::vector<Event>&);

    std::vector<Variation> variations;     // tal como se generaron (+ ajustes en vivo guardados)
    int selected = -1;
    Variation selectedView;
    // Deshacer por transacciones con nombre (#20): cada paso guarda las variaciones y la elegida.
    struct UndoStep
    {
        juce::String name;
        std::vector<Variation> variations;
        int selected = -1;
        juce::int64 seed = 0;
        SongSettings generatedWith;
    };
    std::vector<UndoStep> undoStack;

    struct Playback
    {
        Variation v;
        std::array<int, 128> drumOut {};   // nota interna de percusión → nota de salida (C5 si va sola)
        std::array<int, DrumMap::kNumPieces> aloneOut {};   // nota de cada pieza cuando sale sola (pestaña de la pieza)
        std::array<juce::uint64, kNumInstruments> hash {};   // huella de las notas de cada pista (0 = no está)
    };
    juce::SpinLock activeLock;
    std::shared_ptr<const Playback> active;
    int lastMidiTarget = -100;
    std::array<std::atomic<int>, Samples::kNumSlots> soundSource {};
    std::atomic<int> testRequest { -1 };
    HostedPlugins hosted;
    int testSlot = -1;
    juce::int64 testPos = 0;

    SampleSet samples;                                       // hilo de mensajes
    std::shared_ptr<const SampleSet> activeSamples;          // copia para el hilo de audio (con activeLock)
    std::vector<std::shared_ptr<const SampleSlot>> retiredSamples;   // se liberan fuera del hilo de audio
    std::vector<std::shared_ptr<const SampleSet>> retiredSets;
    std::array<std::atomic<int>, Samples::kNumSlots> sampleRoot;
    void publishSamples();
    SamplePlayer samplePlayer;

    OllamaGenerator ollama;
    juce::StringArray lastBatchChords;   // acordes de las 3 últimas tandas de reglas (para no repetirlos en la siguiente)
    juce::StringArray recentBatches;     // una entrada por tanda: sus acordes unidos con |
    DrumSynth drumSynth;
    ToneSynth toneSynth;
    std::unique_ptr<juce::PropertiesFile> userSettings;

    // Grabación: el hilo de audio deja las notas aquí y un temporizador las recoge.
    struct RecEvent { double beat; int pitch; int velocity; bool on; };
    static constexpr int kRecFifoSize = 4096;
    juce::AbstractFifo recFifo { kRecFifoSize };
    std::array<RecEvent, kRecFifoSize> recBuffer {};
    std::atomic<bool> recordArmed { false }, recHostStopped { false };
    std::atomic<int> recordAs { (int) Instrument::Lead };
    double recFreeBeat = 0.0;       // reloj propio si FL está parado
    bool recWasPlaying = false;
    double recLastBeat = 0.0;
    std::vector<Melody::RecordedNote> recNotes;
    std::map<int, std::pair<double, int>> recOpen;   // nota → (inicio, velocity)

    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    bool wasPlaying = false;
    juce::Random rng;
    juce::int64 lastSeed = 0, fixedSeed = 0, nextSeed = 0;
    SongSettings generatedWith;      // ajustes del último Generar (para explicar sus variaciones)

    // Antes que mcp: el servidor (que lo usa desde su hilo) se destruye primero.
    FlProject flProject;
    FlSender flSender { flProject };
    juce::var flMap { new juce::DynamicObject() };   // pista -> { "canal": índice, "nombre": nombre }; se guarda con el proyecto

    // El último miembro: se destruye el primero y deja de atender a Claude antes que nada.
    McpServer mcp { [this] (const juce::var& cmd) { return handleMcpCommand (cmd); } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RhythmAIProcessor)
};
