#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <functional>
#include <vector>

// ============================================================================
// Servidor MCP dentro del plugin: escucha en 127.0.0.1 (HTTP, JSON-RPC) y
// atiende las peticiones en el hilo de mensajes. Claude Desktop solo arranca
// servidores por stdio, así que "Conectar con Claude" instala un puente mínimo
// de PowerShell (incluido en Windows) que reenvía cada línea a este servidor.
// ============================================================================

class McpServer : private juce::Thread
{
public:
    // Cada Rhythm AI abierto escucha en el primer puerto libre de este rango. Claude habla con el
    // primero que responde y este reenvía la llamada a la instancia que se pida por su nombre.
    static constexpr int kFirstPort = 37645, kLastPort = 37652; // los mismos que la 1: un solo servidor MCP (ADR 0005)
    static constexpr int kPort = kFirstPort;

    // El manejador recibe un mensaje JSON-RPC y devuelve la respuesta (void = notificación).
    explicit McpServer (std::function<juce::var (const juce::var&)> handler);
    ~McpServer() override;

    void start();
    void stop();

    // Herramientas que se atienden en el hilo del servidor, sin pasar por el hilo de mensajes
    // (las fl_*, que esperan a FL: ADR 0003). Devuelve void si la herramienta no es suya.
    using DirectHandler = std::function<juce::var (const juce::String& tool, const juce::var& args)>;
    void setDirectHandler (DirectHandler h) { const juce::ScopedLock sl (infoLock); direct = std::move (h); }
    bool isListening() const { return listening.load(); }
    int getPort() const { return port.load(); }                  // 0 = sin puerto todavía
    bool isPrimary() const { return port.load() == kFirstPort; }
    juce::String statusText() const;

    // Nombre de esta instancia para Claude: el que elija el usuario, o el del canal de FL, o "Rhythm AI N".
    void setInstanceName (const juce::String& custom);
    void setHostName (const juce::String& channel);
    juce::String getInstanceName() const;
    juce::String getCustomName() const;

    // Lo último que hizo Claude con esta instancia (para comprobar que de verdad está conectado).
    struct Activity
    {
        juce::String client;          // "claude-ai 0.14.1"
        juce::Time clientTime;        // cuándo se conectó (initialize)
        juce::Time lastContact;       // cualquier petición
        juce::String tool;            // última herramienta usada
        juce::Time toolTime;
        int calls = 0;
    };
    Activity getActivity() const;
    static juce::var activityToVar (const Activity&);

    // Petición JSON-RPC a otro Rhythm AI de este PC (void si no responde).
    static juce::var postLocal (int port, const juce::var& message, int timeoutMs);
    static juce::var infoRequest();                              // {"method":"rhythm/info"}
    static juce::Array<juce::var> findInstances (int timeoutMs, int skipPort = 0); // [{nombre, puerto, principal, ...}]

    // ¿Está Rhythm AI en la configuración de Claude Desktop y el puente en su sitio?
    struct ConfigCheck { bool configured = false; bool bridgeOk = false; juce::String detail; };
    static ConfigCheck checkClaudeDesktop();
    static void refreshBridgeIfInstalled();                       // pone al día el puente ya instalado

    static juce::var toolList();                 // resultado de tools/list
    static juce::String serverInstructions();

    // Instala el puente y la entrada "rhythm-ai" en la configuración de Claude Desktop.
    static bool installForClaudeDesktop (juce::String& report);
    static juce::String claudeCodeCommand();
    static juce::File bridgeFolder();

private:
    void run() override;
    void serve (juce::StreamingSocket&);
    juce::var dispatch (const juce::var& message);
    juce::var infoVar() const;
    juce::var forward (const juce::var& message, const juce::String& target);

    std::function<juce::var (const juce::var&)> handler;
    DirectHandler direct;
    std::unique_ptr<juce::StreamingSocket> listener;
    std::atomic<bool> listening { false };
    std::atomic<int> port { 0 };
    mutable juce::CriticalSection infoLock;
    juce::String customName, hostName;
    Activity activity;
    std::shared_ptr<std::atomic<bool>> alive;
    juce::CriticalSection pendingLock;
    std::vector<std::shared_ptr<juce::WaitableEvent>> pending;   // órdenes esperando al plugin (una por conexión)
    void wakeAll();                                              // al parar: nadie se queda esperando
    static constexpr int kConnections = 8;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (McpServer)
};
