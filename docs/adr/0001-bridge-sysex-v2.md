# ADR 0001: Hablar con FL por el bridge SysEx v2 (loopMIDI)

Estado: Aceptada · 10 dic 2026

## Contexto

FL no deja a un VST tocar el proyecto. La API de scripting MIDI sí, desde un script de dispositivo. Pablo ya tiene el bridge "Claude Bridge" (`device_ClaudeBridge.py` + `flbridge.ps1`) funcionando por loopMIDI (`FLStudioMCP RX/TX`). Calidad encontró que `eval` y `call` dejan hacer cualquier cosa a cualquier programa que escriba en loopMIDI, que las respuestas troceadas se mezclan con dos clientes y que las tildes llegan como "?".

## Decisión

El plugin abre él mismo los puertos loopMIDI (`juce::MidiOutput/MidiInput`) y habla un protocolo **v2 compatible** con el del kit: byte de cliente, token de sesión, lista cerrada de órdenes, `eval` solo en "Modo experto", escape `\uXXXX` en la ida, id en "more" y eco ignorado. Los datos grandes van por archivo y una orden corta. Se exige FL 26.1.7 o más nuevo.

## Consecuencias

`flbridge.ps1` sigue funcionando. loopMIDI sigue siendo necesario (Windows MIDI Services loopback como alternativa futura, P-13). Hay que probar P-01 (el VST abre los puertos dentro de FL) y P-12 (varios clientes a la vez).

## Referencias

`docs/2.0/arquitectura.md` §2.5 y §6; `docs/2.0/calidad.md` §5
