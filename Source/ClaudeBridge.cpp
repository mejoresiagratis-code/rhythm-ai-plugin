#include "ClaudeBridge.h"
#include "Identity.h"
#include <atomic>
#include <thread>

namespace ClaudeBridge
{
namespace
{
    std::atomic<bool> running { false };

    // Solo ASCII: la línea de órdenes pasa por cmd.exe cuando Claude Code es un .cmd de npm.
    const char* const kPrompt =
        "Atiende la peticion pendiente de Rhythm AI 2: llama a la herramienta peticion_pendiente del servidor rhythm-ai-2 "
        "y cumple lo que pide con las herramientas de rhythm-ai-2 (sin preguntar nada). Al terminar, responde en espanol en una frase.";
}

juce::File findClaudeCode()
{
    juce::Array<juce::File> candidates;
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    const auto appData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
#if JUCE_WINDOWS
    candidates.add (home.getChildFile (".local").getChildFile ("bin").getChildFile ("claude.exe"));     // instalador nativo
    candidates.add (appData.getChildFile ("npm").getChildFile ("claude.cmd"));                           // npm install -g
    const auto local = juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {}));
    if (local != juce::File()) candidates.add (local.getChildFile ("Programs").getChildFile ("claude").getChildFile ("claude.exe"));
#else
    candidates.add (home.getChildFile (".local").getChildFile ("bin").getChildFile ("claude"));
    candidates.add (juce::File ("/usr/local/bin/claude"));
    candidates.add (juce::File ("/opt/homebrew/bin/claude"));
    juce::ignoreUnused (appData);
#endif
    for (auto& f : candidates) if (f.existsAsFile()) return f;

    // En el PATH.
    const auto path = juce::SystemStats::getEnvironmentVariable ("PATH", {});
#if JUCE_WINDOWS
    const auto dirs = juce::StringArray::fromTokens (path, ";", "\"");
    const char* const names[] = { "claude.exe", "claude.cmd" };
#else
    const auto dirs = juce::StringArray::fromTokens (path, ":", "");
    const char* const names[] = { "claude" };
#endif
    for (auto& d : dirs)
        if (d.trim().isNotEmpty() && juce::File::isAbsolutePath (d.trim()))
            for (auto* n : names)
                if (auto f = juce::File (d.trim()).getChildFile (n); f.existsAsFile()) return f;
    return {};
}

juce::String desktopPrompt()
{
    return U ("Atiende Rhythm AI: mira su petición pendiente (herramienta peticion_pendiente) y cúmplela.");
}

bool isRunning() { return running.load(); }

bool runHeadless (const juce::File& exe, int port, int timeoutSeconds, std::function<void (bool, juce::String)> done)
{
    if (! exe.existsAsFile() || port <= 0 || running.exchange (true)) return false;

    // Configuración MCP de esta instancia (solo para esta ejecución).
    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (rai::kDataFolder);
    folder.createDirectory();
    auto config = folder.getChildFile ("claude-mcp-" + juce::String (port) + ".json");
    config.replaceWithText ("{\"mcpServers\":{\"rhythm-ai-2\":{\"type\":\"http\",\"url\":\"http://127.0.0.1:" + juce::String (port) + "/mcp\"}}}");

    juce::StringArray args;
    args.add (exe.getFullPathName());
    args.addArray ({ "-p", kPrompt, "--mcp-config", config.getFullPathName(), "--allowedTools", "mcp__rhythm-ai-2", "--output-format", "text" });
    juce::String commandLine;   // vacío = se usa args
#if JUCE_WINDOWS
    if (exe.hasFileExtension (".cmd"))
    {
        // Un .cmd de npm se abre con cmd.exe; con /s solo quita las comillas de fuera y respeta las de dentro.
        juce::StringArray quoted;
        for (auto& a : args) quoted.add (a.containsAnyOf (" \t") || a.isEmpty() ? a.quoted() : a);
        commandLine = "cmd.exe /d /s /c \"" + quoted.joinIntoString (" ") + "\"";
    }
#endif

    std::thread ([args, commandLine, timeoutSeconds, done]
    {
        juce::ChildProcess process;
        bool ok = false;
        juce::String output;
        const int streams = juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr;
        const bool started = commandLine.isNotEmpty() ? process.start (commandLine, streams) : process.start (args, streams);
        if (started)
        {
            // "claude -p" solo escribe al terminar (una frase): se espera con límite y luego se lee.
            if (! process.waitForProcessToFinish (juce::jmax (10, timeoutSeconds) * 1000))
            {
                process.kill();
                output = U ("Claude Code tardó demasiado y se paró.");
            }
            else
            {
                output = process.readAllProcessOutput();
                ok = process.getExitCode() == 0;
            }
        }
        else output = U ("No se pudo abrir Claude Code.");
        running = false;
        output = output.trim();
        if (output.length() > 300) output = output.substring (output.length() - 300);
        const auto callback = done;
        juce::MessageManager::callAsync ([callback, ok, output] { if (callback) callback (ok, output); });
    }).detach();
    return true;
}
}
