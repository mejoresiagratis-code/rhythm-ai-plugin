#pragma once
#include "FlLink.h"

// ============================================================================
// FL Link en solo lectura (Fase 1, #28; ADR 0003 y 0008).
//
// Lee del proyecto de FL abierto, por el bridge v2: estado (tempo, play, pattern),
// canales, mixer y patterns. No escribe nada en FL.
//
// Nunca espera en el hilo de mensajes: read() avisa por callback y readBlocking()
// solo se llama desde otros hilos (el servidor MCP). Una orden a la vez (FlLink).
// ============================================================================

class FlProject : private juce::Timer
{
public:
    enum class State { Disconnected, NoScript, Busy, Ready, ReadyNoPyscript };
    static juce::String stateId (State);      // "desconectado", "sin_script", "ocupado", "listo", "listo_sin_pyscript"
    static juce::String stateText (State);    // para la interfaz

    FlProject();
    ~FlProject() override;

    // Abre los puertos (o el puente MIDI), empareja el token y comprueba el bridge. Asíncrono.
    void connect();
    void disconnect();
    State getState() const;
    juce::String getDetail() const;           // la última explicación (puertos, error de FL...)

    using ReadCallback = std::function<void (bool ok, const juce::var& data, const juce::String& error)>;
    // what: "estado", "canales", "mixer" o "patrones". cb en el hilo de mensajes.
    void read (const juce::String& what, ReadCallback cb, int timeoutMs = 4000);
    // Para el servidor MCP (otro hilo): espera la respuesta hasta timeoutMs + 1 s. Nunca en el hilo de mensajes.
    juce::var readBlocking (const juce::String& what, int timeoutMs = 4000);
    // Lo último leído de cada cosa (vacío si nada).
    juce::var lastRead (const juce::String& what) const;

    // Texto del bridge → lista de objetos (pura, para pruebas).
    static juce::var parse (const juce::String& what, const juce::String& text);

    // Comprueba el estado cada pocos segundos mientras algo lo mira (el panel de FL).
    void setWatching (bool on);

    std::function<void()> onChange;           // en el hilo de mensajes
    FlLink& link() { return flLink; }

    // Pruebas (A11): FL falso. sink recibe lo que se manda; responder con link().injectForTest.
    void startTestMode (std::function<void (const juce::MemoryBlock&)> sink, int timeoutMs);

    static juce::File pyscriptFolder();       // Settings\Piano roll scripts\Rhythm AI

private:
    void timerCallback() override;
    void setState (State, const juce::String& detail);
    void check();                             // ping → listo / sin_script
    static juce::String bridgeCommand (const juce::String& what);

    FlLink flLink;
    mutable juce::CriticalSection lock;
    State state = State::Disconnected;
    juce::String detail;
    std::map<juce::String, juce::var> cache;
    int defaultTimeout = 4000;
    bool checking = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (FlProject)
};
