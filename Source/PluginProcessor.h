#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Song.h"
#include "Generator.h"
#include "OllamaGenerator.h"
#include "DrumSynth.h"
#include "ToneSynth.h"
#include "Tweaks.h"

class RhythmAIProcessor : public juce::AudioProcessor,
                          public juce::ChangeBroadcaster
{
public:
    RhythmAIProcessor();
    ~RhythmAIProcessor() override = default;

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
    void cancelGeneration() { ollama.cancel(); }
    bool isGenerating() const { return ollama.isBusy(); }

    const std::vector<Variation>& getVariations() const { return variations; }
    int getSelectedIndex() const { return selected; }
    const Variation* getSelected() const;          // tal como suena (con los ajustes en vivo)
    void select (int index);
    // Ajustes en vivo sobre la variación elegida (no hace falta regenerar).
    void setLiveDensity (Instrument, int shift);   // -2..+2
    void setLiveSwing (int choice);                // -1 = original
    int getLiveDensity (Instrument) const;
    int getLiveSwing() const;
    void settingsChanged() { publishSelected(); }   // p. ej. nota de salida de la percusión
    void toggleNote (Instrument, int step, int pitch, int velocity);   // edición manual

    // Para arrastrar al DAW (percusión: un elemento → su .mid en C5; varios → un .mid, una nota por elemento).
    juce::File exportTrackToTemp (Instrument) const;
    juce::String dragLabel (Instrument) const;
    juce::File exportAll (const juce::File& folder) const;
    double getExportBpm() const;

    juce::String getOllamaModel() const;
    void setOllamaModel (const juce::String&);
    juce::String getOllamaHost() const;
    void setOllamaHost (const juce::String&);

    // --- Compartido con el hilo de audio ---
    std::atomic<bool> previewSound { true };
    // Salida MIDI (para que suene con otro canal de FL, p. ej. Serum 2).
    enum MidiOutMode { MidiOff = 0, MidiVisible = 1, MidiAll = 2, MidiFirstInstrument = 3 };   // 3 + índice = un instrumento
    std::atomic<int> midiOutMode { MidiVisible };
    std::atomic<int> viewedInstrument { 0 };
    static juce::StringArray midiOutModeNames();
    // Canal MIDI de cada instrumento en el modo "por instrumento" (0 = no sale; 1..16).
    std::array<std::atomic<int>, kNumInstruments> midiChannelFor;
    std::atomic<bool> internalPlay { false };
    std::atomic<int>  soloInstrument { -1 };     // -1 = todos
    std::atomic<double> playheadStep { -1.0 };
    std::atomic<double> hostBpm { 0.0 };

private:
    void publishSelected();
    void addVariation (Variation v);
    void generateWithRules (const std::optional<Variation>& locked, const juce::String& status);

    struct Event { int sample; bool on; Instrument type; int note; int velocity; bool external = false; int tune = 0; };
    void schedule (const Variation&, double ppqStart, double ppqEnd, double samplesPerBeat, int numSamples, std::vector<Event>&);

    std::vector<Variation> variations;     // tal como se generaron (+ ajustes en vivo guardados)
    int selected = -1;
    Variation selectedView;                // la elegida con los ajustes aplicados

    struct Playback
    {
        Variation v;
        std::array<int, 128> drumOut {};   // nota interna de percusión → nota de salida (C5 si va sola)
    };
    juce::SpinLock activeLock;
    std::shared_ptr<const Playback> active;
    int lastMidiTarget = -100;

    OllamaGenerator ollama;
    DrumSynth drumSynth;
    ToneSynth toneSynth;
    std::unique_ptr<juce::PropertiesFile> userSettings;

    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    bool wasPlaying = false;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RhythmAIProcessor)
};
