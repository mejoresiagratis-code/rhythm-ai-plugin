#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <functional>
#include <map>

// Cliente del bridge v2 de FL (bridge/device_ClaudeBridge2.py) por loopMIDI.
// Todo es asíncrono: send() vuelve al momento y la respuesta llega por callback en el hilo
// de mensajes. Nunca se espera a FL en el hilo de mensajes (el script de FL corre en el
// mismo hilo que la interfaz del plugin: esperar ahí colgaría FL).
class FlLink : private juce::MidiInputCallback
{
public:
    struct Reply
    {
        bool ok = false;        // 'O' = bien, 'E' = error o sin respuesta
        bool timeout = false;
        juce::String text;
        int chunks = 1;
        double ms = 0;
    };
    using Callback = std::function<void (const Reply&)>;

    FlLink();
    ~FlLink() override;

    // Abre los puertos por nombre (o parte del nombre). Devuelve un texto con lo que pasó.
    juce::String open (const juce::String& toFl = "FLStudioMCP RX", const juce::String& fromFl = "FLStudioMCP TX");
    void close();
    bool isOpen() const { return (output != nullptr || winmmOut) && input != nullptr; }
    bool usingWinmm() const { return winmmOut; }

    // Si una orden vuelve con "token incorrecto" (FL reinició el script), manda "hola" con el
    // token del plugin y repite la orden una vez.
    void setAutoHello (bool b) { autoHello = b; }

    void setToken (const juce::String& t) { token = t.substring (0, 8).paddedRight ('-', 8); }
    juce::String getToken() const { return token; }
    int getClient() const { return client; }

    // Lee el token de %APPDATA%\RhythmAI\fl\token.txt. Devuelve "" si no existe.
    static juce::String readTokenFile();
    // Crea token.txt si no existe (8 letras o cifras). El bridge solo lo lee: en FL 26.1.3
    // los scripts no pueden escribir archivos. Devuelve el token, o "" si no se pudo escribir.
    static juce::String ensureTokenFile();
    // Escribe el token en la línea TOKEN_FIJO = "..." del bridge (device_ClaudeBridge2.py):
    // en FL 26.1.3 el script no puede leer archivos, así que el token tiene que ir dentro.
    // Devuelve "" si fue bien, o el error.
    static juce::String writeTokenIntoScript (const juce::File& script, const juce::String& token);
    static juce::File defaultBridgeScript();
    static juce::File dataDir();

    void send (const juce::String& command, Callback cb, int timeoutMs = 4000);
    // Empareja el token del plugin con el bridge (sin archivos).
    void hello (Callback cb) { send ("hola", std::move (cb)); }

    // Utilidades para pruebas sin FL: codificar y decodificar el protocolo.
    static juce::MemoryBlock encodeRequest (int client, int id, char kind, const juce::String& token, const juce::String& text);
    static juce::String escape (const juce::String& s);
    static juce::String unescape (const juce::String& s);

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void sendRaw (const juce::MemoryBlock& sysexBody);
    void sendInternal (const juce::String& command, Callback cb, int timeoutMs, bool retried);
    void finish (int id, Reply r);
    void checkTimeouts();

    struct Pending
    {
        Callback cb;
        juce::String acc;
        int chunks = 0;
        double start = 0;
        int timeoutMs = 4000;
        juce::String command;
        bool retried = false;
    };

    // Envíos por winmm en un hilo propio (abrir, mandar, cerrar): nunca en el hilo de FL.
    struct WinmmSender : juce::Thread
    {
        WinmmSender() : juce::Thread ("RAI winmm") {}
        void run() override;
        void push (juce::MemoryBlock mb);
        juce::String port;
        juce::CriticalSection qlock;
        std::vector<juce::MemoryBlock> queue;
        juce::WaitableEvent wake;
        std::function<void (const juce::String&)> onError;
        juce::String lastError; // protegido por qlock
    };

    juce::CriticalSection lock;
    std::unique_ptr<juce::MidiOutput> output;
    std::unique_ptr<juce::MidiInput> input;
    std::map<int, Pending> pending;
    juce::String token { "--------" };
    int client = 1;
    int nextId = 1;
    bool winmmOut = false;
    bool autoHello = true;
    WinmmSender winmm;

    struct TimeoutTimer : juce::Timer
    {
        FlLink& owner;
        explicit TimeoutTimer (FlLink& o) : owner (o) {}
        void timerCallback() override { owner.checkTimeouts(); }
    } timeoutTimer { *this };

    JUCE_DECLARE_WEAK_REFERENCEABLE (FlLink)
    JUCE_DECLARE_NON_COPYABLE (FlLink)
};
