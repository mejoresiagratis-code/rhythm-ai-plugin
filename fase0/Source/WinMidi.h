#pragma once
#include <string>

// Salida MIDI por winmm como hace flbridge.ps1: abrir el puerto, mandar un SysEx y cerrarlo en
// cada envío (midiOutOpen con flags 0). Sirve cuando JUCE no puede dejar el puerto abierto
// (por ejemplo, si FL tiene ese mismo puerto abierto como salida). Solo en Windows.
bool raiWinmmSendSysex (const std::string& portName, const unsigned char* data, size_t size, std::string& error);

// Intenta abrir y cerrar la salida y devuelve el texto del resultado (para el registro).
std::string raiWinmmProbe (const std::string& portName);
