#pragma once
#include "FlProject.h"
#include "FlSend.h"

// ============================================================================
// Enviar a FL (Fase 2, #32): manda las pistas de la variación elegida a los canales reales
// del proyecto que elige Pablo. Reglas de la Fase 0 (ADR 0008):
//   - una orden a la vez, en grupos pequeños, y solo cuando el usuario lo pide (nunca al cargar);
//   - batería en 1/16: setGridBit primero y luego la velocity, en el pattern actual;
//   - lo demás: .pyscript del piano roll + Ctrl+Alt+Y con FL delante (la primera vez en cada sesión
//     de FL hay que lanzarlo a mano desde el menú Scripts del piano roll);
//   - antes de escribir se guarda lo que había: Deshacer último envío lo vuelve a poner (Ctrl+Z de FL no sirve).
// Todo asíncrono en el hilo de mensajes: nunca espera a FL bloqueando.
// ============================================================================

class FlSender
{
public:
    struct Job
    {
        Engine::Clip clip;
        int channel = -1;          // índice del canal en FL (0 = el primero)
        juce::String channelName;
    };
    using Done = std::function<void (bool ok, const juce::String& text)>;

    explicit FlSender (FlProject& f) : fl (f) {}

    void send (std::vector<Job> jobs, bool copyPattern, Done done);
    void undo (Done done);
    bool canUndo() const { return ! last.steps.empty() || ! last.rolls.empty(); }
    bool isRunning() const { return running; }
    juce::String undoSummary() const { return last.summary; }

    std::function<void (const juce::String&)> onProgress;   // en el hilo de mensajes

    // Carpeta de los .pyscript (Settings\Piano roll scripts\Rhythm AI): el script y lo guardado para Deshacer.
    static juce::File scriptFile();
    static juce::String firstTimeHint();

private:
    struct StepUndo { int channel = -1; std::vector<int> before; std::map<int, int> after; };
    struct RollUndo { int channel = -1; juce::File backup; };
    struct Last { int pattern = -1; std::vector<StepUndo> steps; std::vector<RollUndo> rolls; juce::String summary; };

    using Next = std::function<void (bool ok, const juce::String& error)>;
    void command (const juce::String& c, std::function<void (const FlLink::Reply&)> cb, int timeoutMs = 5000);
    void runAll (std::shared_ptr<juce::StringArray> commands, int i, std::shared_ptr<juce::StringArray> replies, Next next);
    // Escribe el .pyscript, abre el piano roll del canal, pulsa Ctrl+Alt+Y y espera el acuse.
    void runScript (int channel, const juce::String& script, Next next);
    void waitAck (int seq, double start, bool hinted, Next next);
    void progress (const juce::String& t) { if (onProgress) onProgress (t); }

    FlProject& fl;
    Last last;
    bool running = false;
    int seq = 0;

    JUCE_DECLARE_WEAK_REFERENCEABLE (FlSender)
};
