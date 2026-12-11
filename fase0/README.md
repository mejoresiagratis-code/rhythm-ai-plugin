# Fase 0: plugin de prueba y bridge v2

- `Source/`: plugin de prueba "RAI Fase 0" (instrumento) y "RAI Fase 0 Oido" (efecto). Cliente del bridge v2 asíncrono (`FlLink`), Ctrl+Alt+Y por SendInput (`WinKeys`) y scripts del piano roll (`Pyscripts`).
- `tests/`: prueba cruzada del protocolo (cliente C++ contra el bridge en Python) y de los `.pyscript` generados.
- `GUIA.md`: las pruebas P-01 a P-12 en el PC de Pablo.
- El bridge v2 está en [`../bridge/`](../bridge/) con sus pruebas A8 (FL falso).

Compila la CI en `.github/workflows/fase0.yml` (solo cuando cambian `fase0/` o `bridge/`). El zip `RAI-Fase0-<run>` lleva los dos VST3, el bridge v2 y la guía.
