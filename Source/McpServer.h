#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <functional>

// ============================================================================
// Servidor MCP dentro del plugin: escucha en 127.0.0.1 (HTTP, JSON-RPC) y
// atiende las peticiones en el hilo de mensajes. Claude Desktop solo arranca
// servidores por stdio, así que "Conectar con Claude" instala un puente mínimo
// de PowerShell (incluido en Windows) que reenvía cada línea a este servidor.
// ============================================================================

class McpServer : private juce::Thread
{
public:
    static constexpr int kPort = 37645;

    // El manejador recibe un mensaje JSON-RPC y devuelve la respuesta (void = notificación).
    explicit McpServer (std::function<juce::var (const juce::var&)> handler);
    ~McpServer() override;

    void start();
    void stop();
    bool isListening() const { return listening.load(); }
    juce::String statusText() const;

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

    std::function<juce::var (const juce::var&)> handler;
    std::unique_ptr<juce::StreamingSocket> listener;
    std::atomic<bool> listening { false };
    std::shared_ptr<std::atomic<bool>> alive;
    juce::CriticalSection pendingLock;
    std::shared_ptr<juce::WaitableEvent> pending;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (McpServer)
};
