#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "FlLink.h"
#include <atomic>

// Plugin de prueba de la fase 0. No suena: abre el bridge de FL, lanza las pruebas P-xx y
// apunta cada resultado en pantalla y en %APPDATA%\RhythmAI\fase0\registro.txt.
class PocProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    PocProcessor();
    ~PocProcessor() override = default;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    // Hilo de mensajes.
    void log (const juce::String& line);
    juce::String getLogText() const { return lines.joinIntoString ("\n"); }
    static juce::File logFile();

    FlLink link;
    juce::File scriptsFolder;
    int p04Round = 1;

    // Picos de entrada (P-08), escritos en el hilo de audio.
    std::atomic<float> peakMain { 0.0f }, peakSide { 0.0f };
    std::atomic<int> sideChannels { 0 }, mainChannels { 0 };

private:
    static BusesProperties makeBuses();
    juce::StringArray lines;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocProcessor)
};
