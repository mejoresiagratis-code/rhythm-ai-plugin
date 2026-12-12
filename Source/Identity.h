#pragma once
// Identidad de Rhythm AI 2. Plan original (PR 49, ADR 0005 y ADR 0009; Pablo, 12 dic 2026):
// Rhythm AI 2 es la evolución de Rhythm AI, no un plugin aparte. Usa la misma identidad que la 1
// para FL (PLUGIN_CODE Rhai), el mismo instalador (que la actualiza encima), la misma carpeta de
// datos y el mismo y único servidor MCP para Claude ("rhythm-ai", puertos 37645-37652).
// El nombre visible es "Rhythm AI 2" (Pablo, 11 dic).
namespace rai
{
    constexpr const char* kAppName = "Rhythm AI 2";
    constexpr const char* kDataFolder = "RhythmAI";         // %APPDATA%, %TEMP% (la misma que la 1)
    constexpr const char* kMcpName = "rhythm-ai";           // único servidor MCP y entrada de Claude
    constexpr const char* kMcpScript = "rhythm-ai-mcp.ps1";
    constexpr const char* kPresetType = "rhythm-ai-preset"; // igual que la 1: lee sus presets
}
