#pragma once
// Identidad de Rhythm AI 2. Convive con Rhythm AI 1 (decidido por Pablo, 11 dic 2026):
// otro plugin para FL, otra carpeta de datos, otro servidor MCP y otros puertos, para que
// los proyectos viejos sigan abriendo con la 1 y las dos puedan estar abiertas a la vez.
namespace rai
{
    constexpr const char* kAppName = "Rhythm AI 2";
    constexpr const char* kDataFolder = "RhythmAI2";        // %APPDATA%, %TEMP%
    constexpr const char* kMcpName = "rhythm-ai-2";         // servidor MCP y entrada de Claude
    constexpr const char* kMcpScript = "rhythm-ai-2-mcp.ps1";
    constexpr const char* kPresetType = "rhythm-ai-preset"; // igual que la 1: lee sus presets
}
