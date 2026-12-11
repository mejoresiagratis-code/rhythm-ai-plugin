#pragma once
#include <string>

// P-04: pone FL delante y pulsa Ctrl+Alt+Y ("Run last script again" del piano roll) con
// SendInput y códigos de tecla virtuales (no depende de la distribución del teclado).
// Devuelve true si se enviaron las teclas; en info, lo que pasó. Solo hace algo en Windows.
bool raiSendCtrlAltY (bool bringFlToFront, std::string& info);
