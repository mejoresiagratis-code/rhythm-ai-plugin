#pragma once
#include "Generator.h"
#include <juce_events/juce_events.h>
#include <optional>
#include <functional>

// Por qué se descartó lo que escribió la IA (para afinar los filtros con datos reales; 13 dic).
struct IaRejects
{
    int missing = 0, few = 0, oneNote = 0, padShort = 0, chordsLoose = 0, sameRhythm = 0, poorDrums = 0, farCount = 0, farLen = 0;
    void add (const IaRejects& o) { missing += o.missing; few += o.few; oneNote += o.oneNote; padShort += o.padShort; chordsLoose += o.chordsLoose;
                                    sameRhythm += o.sameRhythm; poorDrums += o.poorDrums; farCount += o.farCount; farLen += o.farLen; }
    int total() const { return missing + few + oneNote + padShort + chordsLoose + sameRhythm + poorDrums + farCount + farLen; }
    // Texto corto para el aviso (solo lo que no es cero) y completo para el registro.
    juce::String shortText() const;
    juce::String fullText() const;
};

// IA local y gratuita: habla con Ollama (http://localhost:11434) en el mismo PC.
// Pide una variación por llamada, con un esquema JSON que obliga al formato,
// y el motor de teoría corrige el resultado antes de convertirlo a MIDI.
class OllamaGenerator : private juce::Thread
{
public:
    using VariationCallback = std::function<void (Variation, int index)>;
    using StatusCallback = std::function<void (juce::String status, bool finished)>;

    OllamaGenerator();
    ~OllamaGenerator() override;

    bool start (const SongSettings&, const juce::String& model, const juce::String& host,
                std::optional<Variation> locked, VariationCallback, StatusCallback, bool rulesOn = true);
    bool isBusy() const { return isThreadRunning(); }
    void cancel() { signalThreadShouldExit(); }

    static juce::String defaultModel() { return "qwen2.5:3b"; }
    static juce::String defaultHost()  { return "http://localhost:11434"; }

    // Públicos para poder probarlos sin red.
    static juce::String buildRequestBody (const SongSettings&, const Theory::Progression&, const juce::String& model,
                                          const std::vector<Instrument>& wanted);
    static bool parseVariation (const juce::String& responseBody, const SongSettings&, const Theory::Progression&,
                                const std::vector<Instrument>& wanted, Variation& out, juce::String& error, IaRejects* rejects = nullptr, bool critics = true);

private:
    void run() override;
    void post (std::function<void()>);

    SongSettings settings;
    bool rulesOn = true;   // false: nada se rellena ni se descarta; se ve lo que escribió la IA
    juce::String modelName, hostUrl;
    std::optional<Variation> lockedSource;
    VariationCallback onVariation;
    StatusCallback onStatus;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
