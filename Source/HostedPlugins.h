#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "SamplePlayer.h"

// ============================================================================
// Tus VST3 dentro de Rhythm AI: cada pista (o el kit) puede sonar con un sinte
// tuyo (Serum 2, Sylenth1...). Se carga una instancia propia del sinte, se abre
// su ventana para elegir el preset y la escucha le manda las notas. Su estado
// (el preset) se guarda con el proyecto de FL.
// Solo VST3: los VST2 (.dll) no se pueden cargar.
// ============================================================================
class HostedPlugins
{
public:
    HostedPlugins();
    ~HostedPlugins();

    void prepare (double sampleRate, int blockSize);

    // Hilo de mensajes.
    bool loadFile (int slot, const juce::File& vst3, juce::String& error);
    bool loadFromState (int slot, const juce::String& descriptionXml, const juce::String& stateBase64, juce::String& error);
    void unload (int slot);
    void unloadAll();
    bool has (int slot) const;
    juce::String nameIn (int slot) const;
    juce::String pathIn (int slot) const;
    void showWindow (int slot);
    juce::var toVar() const;                       // para guardar con el proyecto
    juce::StringArray restore (const juce::var&);  // devuelve los que no se pudieron cargar

    // Hilo de audio.
    void addMidi (int slot, const juce::MidiMessage&, int samplePos);
    void allNotesOff();
    void render (juce::AudioBuffer<float>& out, int numSamples);

private:
    struct Slot
    {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::PluginDescription description;
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> temp;
        std::unique_ptr<juce::DocumentWindow> window;
    };
    bool install (int slot, std::unique_ptr<juce::AudioPluginInstance>, const juce::PluginDescription&);

    juce::AudioPluginFormatManager formats;
    std::array<Slot, Samples::kNumSlots> slots;
    juce::CriticalSection lock;
    double sampleRate = 44100.0;
    int blockSize = 512;
    bool notesOffPending = false;
};
