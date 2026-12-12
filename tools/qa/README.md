# Herramientas de QA (10 dic 2026)

Las usó el departamento de Calidad para el informe de Rhythm AI 2.0 (`docs/2.0/calidad.md`). No forman parte de la compilación: son la base de los bloques A2, A5 y A7 del plan de pruebas y se integrarán en `tests/` en la fase 1 (ver `ROADMAP.md`).

| Archivo | Qué hace |
| --- | --- |
| `Probe.cpp` | Sondeo de ajustes: genera cada género × emoción × Variar y vuelca el valor real de cada ajuste por pista, su origen y si cambia entre las 8 variaciones (sale `docs/2.0/ajustes-por-genero-v1.0.51.csv`) |
| `alertas.py` | Añade la columna `alerta` al CSV (muerto, pisado, contradictorio, igual en todos los géneros, azar sin control) |
| `HostQA.cpp` | (Movido a `tests/HostQA.cpp`, objetivo `RhythmAIHostQA`, fase 1) Host simulado: carga el procesador, genera, comprueba la salida MIDI a un canal de FL y que el estado se guarda y recarga idéntico (habría detectado F1) |
| `mcp_qa.py` | Cliente MCP: `initialize`, `tools/list`, una llamada válida y otra no válida por herramienta, Origin, GET, JSON roto y lotes |

Se compilan enlazando las fuentes de `Source/` igual que `RhythmAITests` (ver `CMakeLists.txt`). Los scripts de Python se ejecutan con `python -I`.
