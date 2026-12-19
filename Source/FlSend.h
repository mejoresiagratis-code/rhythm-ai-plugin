#pragma once
#include "Engine.h"
#include <map>

// ============================================================================
// Enviar a FL (Fase 2, #32; ADR 0002 y 0008). Funciones puras, sin FL ni interfaz:
//   - mapa pista/pieza -> canal real del proyecto (propuesto por nombre, lo elige Pablo)
//   - batería en 1/16 -> pasos del step sequencer (setGridBit primero, luego velocity)
//   - lo demás -> .pyscript del piano roll (guarda lo que había para Deshacer y deja un acuse)
// El que habla con FL es FlSender (solo en el plugin).
// ============================================================================

namespace FlSend
{
    struct Channel { int index = -1; juce::String name; };

    // Canales de FlProject::lastRead ("canales").
    std::vector<Channel> channelsFrom (const juce::var& canales);

    bool isDrumPiece (const juce::String& trackId);
    juce::String labelFor (const juce::String& trackId);       // "Kick", "Bajo"...

    // Canal propuesto por el nombre (kick -> "Kick 909", bajo -> "Bass"...), sin repetir los usados. -1 si ninguno.
    int propose (const juce::String& trackId, const std::vector<Channel>&, const std::vector<int>& used);

    // Pasos de 1/16 del clip (paso -> velocity 1-127) y pasos totales (compases x 16). false si no cabe en pasos.
    bool toSteps (const Engine::Clip&, std::map<int, int>& steps, int& totalSteps);

    // Llamadas para dejar el canal como "after": apaga lo que sobra, enciende lo nuevo y luego pone la velocity
    // (en un paso apagado FL no guarda la velocity: ADR 0008). before = bits de antes (0/1), vacío si no se leyeron.
    juce::StringArray stepCalls (int channel, int pattern, const std::vector<int>& before, const std::map<int, int>& after, int totalSteps);
    // Las mismas llamadas para volver a "before" desde "after" (Deshacer).
    juce::StringArray undoStepCalls (int channel, const std::vector<int>& before, const std::map<int, int>& after);
    // Agrupa llamadas en órdenes "multi" pequeñas (ADR 0008: sin ráfagas).
    juce::StringArray batch (const juce::StringArray& calls, int perBatch = 8);
    // Respuesta de un "multi" de getGridBit -> bits (los errores cuentan como 0).
    std::vector<int> parseBits (const juce::String& reply);

    // .pyscript del piano roll: guarda las notas que había en backup (json), pone las del clip y escribe seq en ack.
    // Las piezas de percusión van en C5 (60), como su canal en FL.
    juce::String sendScript (const Engine::Clip&, bool drumPiece, const juce::File& backup, const juce::File& ack, int seq);
    // .pyscript que vuelve a poner lo guardado en backup (Deshacer).
    juce::String restoreScript (const juce::File& backup, const juce::File& ack, int seq);
}
