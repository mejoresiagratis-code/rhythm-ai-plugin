#include "HostedPlugins.h"
#include "Text.h"

namespace
{
    // Ventana del sinte cargado (su propia interfaz, para elegir y retocar el preset).
    class PluginWindow : public juce::DocumentWindow
    {
    public:
        PluginWindow (juce::AudioPluginInstance& p, const juce::String& title)
            : juce::DocumentWindow (title, juce::Colour (0xff1a1d22), juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            if (auto* ed = p.createEditorIfNeeded()) setContentOwned (ed, true);
            else setContentOwned (new juce::GenericAudioProcessorEditor (p), true);
            setResizable (false, false);
            setAlwaysOnTop (true);
            centreWithSize (getWidth(), getHeight());
        }
        void closeButtonPressed() override { setVisible (false); }
    };
}

HostedPlugins::HostedPlugins()
{
    formats.addFormat (new juce::VST3PluginFormat());
}

HostedPlugins::~HostedPlugins() { unloadAll(); }

void HostedPlugins::prepare (double sr, int block)
{
    const juce::ScopedLock sl (lock);
    sampleRate = sr;
    blockSize = juce::jmax (16, block);
    for (auto& s : slots)
        if (s.instance != nullptr)
        {
            s.instance->releaseResources();
            s.instance->prepareToPlay (sampleRate, blockSize);
            s.temp.setSize (juce::jmax (2, s.instance->getTotalNumOutputChannels(), s.instance->getTotalNumInputChannels()), blockSize);
            s.midi.ensureSize (2048);
        }
}

bool HostedPlugins::install (int slot, std::unique_ptr<juce::AudioPluginInstance> inst, const juce::PluginDescription& desc)
{
    if (inst == nullptr || ! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) return false;
    inst->enableAllBuses();
    inst->setRateAndBufferSizeDetails (sampleRate, blockSize);
    inst->prepareToPlay (sampleRate, blockSize);
    std::unique_ptr<juce::AudioPluginInstance> old;
    std::unique_ptr<juce::DocumentWindow> oldWindow;
    {
        const juce::ScopedLock sl (lock);
        auto& s = slots[(size_t) slot];
        oldWindow = std::move (s.window);
        old = std::move (s.instance);
        s.instance = std::move (inst);
        s.description = desc;
        s.temp.setSize (juce::jmax (2, s.instance->getTotalNumOutputChannels(), s.instance->getTotalNumInputChannels()), blockSize);
        s.midi.clear();
        s.midi.ensureSize (2048);
    }
    oldWindow = nullptr;      // la ventana se cierra antes que su sinte
    if (old != nullptr) old->releaseResources();
    return true;
}

bool HostedPlugins::loadFile (int slot, const juce::File& file, juce::String& error)
{
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, file.getFullPathName());
    if (found.isEmpty())
    {
        error = file.getFileName() + U (" no es un VST3 que se pueda cargar (los VST2 .dll no valen).");
        return false;
    }
    // Un .vst3 puede traer varios: se elige el primero que sea instrumento.
    const juce::PluginDescription* pick = found[0];
    for (auto* d : found) if (d->isInstrument) { pick = d; break; }
    auto inst = formats.createPluginInstance (*pick, sampleRate, blockSize, error);
    if (inst == nullptr)
    {
        if (error.isEmpty()) error = U ("No se pudo abrir ") + file.getFileName();
        return false;
    }
    return install (slot, std::move (inst), *pick);
}

bool HostedPlugins::loadFromState (int slot, const juce::String& descriptionXml, const juce::String& stateBase64, juce::String& error)
{
    juce::PluginDescription desc;
    auto xml = juce::parseXML (descriptionXml);
    if (xml == nullptr || ! desc.loadFromXml (*xml)) { error = U ("descripción del VST3 dañada"); return false; }
    auto inst = formats.createPluginInstance (desc, sampleRate, blockSize, error);
    if (inst == nullptr) { if (error.isEmpty()) error = desc.name; return false; }
    juce::MemoryBlock state;
    if (state.fromBase64Encoding (stateBase64) && state.getSize() > 0)
        inst->setStateInformation (state.getData(), (int) state.getSize());
    return install (slot, std::move (inst), desc);
}

void HostedPlugins::unload (int slot)
{
    if (! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) return;
    std::unique_ptr<juce::AudioPluginInstance> old;
    std::unique_ptr<juce::DocumentWindow> oldWindow;
    {
        const juce::ScopedLock sl (lock);
        auto& s = slots[(size_t) slot];
        oldWindow = std::move (s.window);
        old = std::move (s.instance);
        s.description = {};
    }
    oldWindow = nullptr;
    if (old != nullptr) old->releaseResources();
}

void HostedPlugins::unloadAll()
{
    for (int i = 0; i < Samples::kNumSlots; ++i) unload (i);
}

bool HostedPlugins::has (int slot) const
{
    return juce::isPositiveAndBelow (slot, Samples::kNumSlots) && slots[(size_t) slot].instance != nullptr;
}

juce::String HostedPlugins::nameIn (int slot) const
{
    return has (slot) ? slots[(size_t) slot].description.name : juce::String();
}

juce::String HostedPlugins::pathIn (int slot) const
{
    return has (slot) ? slots[(size_t) slot].description.fileOrIdentifier : juce::String();
}

void HostedPlugins::showWindow (int slot)
{
    if (! has (slot)) return;
    auto& s = slots[(size_t) slot];
    if (s.window == nullptr) s.window = std::make_unique<PluginWindow> (*s.instance, s.description.name + U (" · Rhythm AI"));
    s.window->setVisible (true);
    s.window->toFront (true);
}

juce::var HostedPlugins::toVar() const
{
    juce::Array<juce::var> list;
    for (int i = 0; i < Samples::kNumSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        if (s.instance == nullptr) continue;
        juce::MemoryBlock state;
        s.instance->getStateInformation (state);
        auto* o = new juce::DynamicObject();
        o->setProperty ("slot", i);
        if (auto xml = s.description.createXml()) o->setProperty ("descripcion", xml->toString());
        o->setProperty ("estado", state.toBase64Encoding());
        list.add (juce::var (o));
    }
    return list;
}

juce::StringArray HostedPlugins::restore (const juce::var& v)
{
    unloadAll();
    juce::StringArray missing;
    if (auto* list = v.getArray())
        for (auto& o : *list)
        {
            const int slot = (int) o.getProperty ("slot", -1);
            juce::String error;
            if (! loadFromState (slot, o["descripcion"].toString(), o["estado"].toString(), error))
                missing.add (error);
        }
    return missing;
}

void HostedPlugins::addMidi (int slot, const juce::MidiMessage& m, int samplePos)
{
    if (! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) return;
    const juce::ScopedTryLock sl (lock);
    if (sl.isLocked() && slots[(size_t) slot].instance != nullptr) slots[(size_t) slot].midi.addEvent (m, samplePos);
}

void HostedPlugins::allNotesOff() { notesOffPending = true; }

void HostedPlugins::render (juce::AudioBuffer<float>& out, int numSamples)
{
    const juce::ScopedTryLock sl (lock);
    if (! sl.isLocked()) return;
    for (auto& s : slots)
    {
        if (s.instance == nullptr) continue;
        if (notesOffPending)
            for (int ch = 1; ch <= 16; ++ch) s.midi.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        const int chans = juce::jmax (2, s.instance->getTotalNumOutputChannels(), s.instance->getTotalNumInputChannels());
        if (s.temp.getNumChannels() < chans || s.temp.getNumSamples() < numSamples)
            s.temp.setSize (chans, numSamples, false, false, true);
        juce::AudioBuffer<float> view (s.temp.getArrayOfWritePointers(), chans, numSamples);
        view.clear();
        s.instance->processBlock (view, s.midi);
        s.midi.clear();
        const int outs = juce::jmin (out.getNumChannels(), juce::jmax (1, s.instance->getTotalNumOutputChannels()));
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
            out.addFrom (ch, 0, view, juce::jmin (ch, outs - 1), 0, numSamples);
    }
    notesOffPending = false;
}
