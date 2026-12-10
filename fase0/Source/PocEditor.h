#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PocProcessor.h"

class PocEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PocEditor (PocProcessor&);
    ~PocEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Step = std::function<juce::String (const juce::StringArray& previous)>;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void addButton (const juce::String& id, const juce::String& text, std::function<void()> fn);

    // Ejecuta órdenes una tras otra (cada una puede usar las respuestas anteriores) sin
    // bloquear nunca el hilo de mensajes. Una orden vacía se salta.
    void runSteps (const juce::String& title, std::vector<Step> steps, std::function<void (const juce::StringArray&)> done = {});
    void runNext (std::shared_ptr<std::vector<Step>> steps, size_t index, std::shared_ptr<juce::StringArray> results,
                  juce::String title, std::function<void (const juce::StringArray&)> done);

    void openPorts();
    void fixToken();
    void p03Install();
    void p03Read();
    void p04Install();
    void p04Fire (int delayMs);
    void p12Burst();
    int channel() const { return (int) channelBox.getValue(); }
    int pattern() const { return (int) patternBox.getValue(); }

    PocProcessor& proc;
    juce::Label title, status, tokenLabel, channelLabel, patternLabel, folderLabel, meterLabel;
    juce::TextEditor tokenEdit, logView;
    juce::Slider channelBox, patternBox;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::StringArray buttonIds;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> meterArea;
    bool busy = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocEditor)
};
