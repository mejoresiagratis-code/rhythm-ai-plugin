# ADR 0004: Motor como librería pura, estilo como datos y traza de cada valor

Estado: Aceptada · 10 dic 2026

## Contexto

Calidad midió que densidad, octava, voicing, figura y agrupación son iguales en los 22 géneros, que hay ritmos iguales entre géneros con la misma semilla, valores pisados y azar que no se ve. Pablo pidió la lista de patrones por género con el valor real de cada ajuste.

## Decisión

El motor es una librería sin estado global ni dependencia de FL (`generate`, `regenerateTrack`, `vary`, `compose`, `slice`, `importEdited`, `diff`, `isStepGrid`, `explain`, `styleTable`, `score`). Cada género es un archivo de datos. Cada valor guarda su origen (G género, E emoción, P parte, U usuario, D descripción o Claude, A azar con semilla, C crítico) y la semilla se ve.

## Consecuencias

La pestaña Patrones por género y el CSV salen de `styleTable`/`explain`. Prueba A2: 0 valores muertos, pisados o contradictorios. Los presets y el JSON MCP v1 se traducen al cargar.

## Referencias

`docs/2.0/motor.md` §3, §5.1 y §8; `docs/2.0/decisiones.md`
