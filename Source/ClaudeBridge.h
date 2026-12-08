#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <functional>
#include "Text.h"

// ============================================================================
// La descripción también se le pasa a Claude (con tu plan, sin API de pago).
//
// Un servidor MCP no puede hablarle a Claude por su cuenta: es Claude quien llama
// a las herramientas. Así que el plugin deja una "petición pendiente" (herramienta
// peticion_pendiente y campo del estado) y:
//  - si Claude Code está instalado, lo lanza sin ventana ("claude -p") conectado al
//    servidor MCP de este Rhythm AI para que la atienda solo;
//  - si no, con Claude Desktop conectado basta con decirle "atiende Rhythm AI".
// ============================================================================

namespace ClaudeBridge
{
    // claude.exe / claude.cmd de Claude Code en este PC (vacío si no está).
    juce::File findClaudeCode();

    // Lo que hay que decirle a Claude Desktop para que atienda la petición.
    juce::String desktopPrompt();

    // Lanza Claude Code en segundo plano con el servidor MCP de esta instancia (puerto) para que
    // atienda la petición. done(ok, texto) llega en el hilo de mensajes. false si no se pudo lanzar.
    bool runHeadless (const juce::File& claudeExe, int port, int timeoutSeconds,
                      std::function<void (bool ok, juce::String output)> done);
    bool isRunning();
}
