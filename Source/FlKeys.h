#pragma once
#include <string>

// Enviar a FL (#32), de la prueba P-04 de la Fase 0: pone FL delante y pulsa Ctrl+Alt+Y ("Run last script
// again" del piano roll) con SendInput y teclas virtuales (no depende de la distribución del teclado).
// Devuelve true si se enviaron las teclas; en info, lo que pasó. Solo hace algo en Windows.
bool flSendCtrlAltY (bool bringFlToFront, std::string& info);
