#include "PocProcessor.h"
#include "PocEditor.h"
#include "Pyscripts.h"

juce::AudioProcessor::BusesProperties PocProcessor::makeBuses()
{
    auto stereo = juce::AudioChannelSet::stereo();
   #if RAI_ES_EFECTO
    return juce::AudioProcessor::BusesProperties()
        .withInput ("Entrada", stereo, true)
        .withOutput ("Salida", stereo, true)
        .withInput ("Sidechain", stereo, true);
   #else
    return juce::AudioProcessor::BusesProperties()
        .withOutput ("Salida", stereo, true)
        .withInput ("Sidechain", stereo, true);
   #endif
}

PocProcessor::PocProcessor() : juce::AudioProcessor (makeBuses())
{
    scriptsFolder = Pyscripts::defaultFolder();
}

bool PocProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

static float busPeak (juce::AudioBuffer<float>& b)
{
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c)
        p = juce::jmax (p, b.getMagnitude (c, 0, b.getNumSamples()));
    return p;
}

void PocProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    midi.clear();
    float side = 0.0f, mainIn = 0.0f;
    int sideCh = 0, mainCh = 0;
   #if RAI_ES_EFECTO
    auto mainBus = getBusBuffer (buffer, true, 0);
    mainIn = busPeak (mainBus);
    mainCh = mainBus.getNumChannels();
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        side = busPeak (sc);
        sideCh = sc.getNumChannels();
    }
   #else
    if (getBusCount (true) > 0 && getBus (true, 0)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 0);
        side = busPeak (sc);
        sideCh = sc.getNumChannels();
    }
    buffer.clear(); // el instrumento no suena
   #endif
    peakMain.store (juce::jmax (peakMain.load() * 0.95f, mainIn));
    peakSide.store (juce::jmax (peakSide.load() * 0.95f, side));
    sideChannels.store (sideCh);
    mainChannels.store (mainCh);
}

juce::File PocProcessor::logFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("RhythmAI").getChildFile ("fase0").getChildFile ("registro.txt");
}

void PocProcessor::log (const juce::String& line)
{
    auto stamped = juce::Time::getCurrentTime().formatted ("%H:%M:%S") + "  " + line;
    lines.addLines (stamped);
    if (lines.size() > 3000)
        lines.removeRange (0, lines.size() - 3000);
    auto f = logFile();
    f.getParentDirectory().createDirectory();
    f.appendText (stamped + "\n", false, false, "\r\n");
    sendChangeMessage();
}

juce::AudioProcessorEditor* PocProcessor::createEditor()
{
    return new PocEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PocProcessor();
}
