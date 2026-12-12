# ADR 0009: Un solo Rhythm AI (la 2 es la evolución de la 1, no un plugin aparte)

Estado: Aceptada · 12 dic 2026 (Pablo: "Sigue el plan inicial")

## Contexto

El plan aprobado (PR 49, commit 26ee1d0) daba por hecho un solo producto que evoluciona: el instalador de siempre se amplía (`docs/2.0/arquitectura.md` §2.6), los estados y presets de la 1 se migran (`arquitectura.md` §4, `calidad.md` A5) y el plugin es el único servidor MCP (ADR 0005).

El 11 dic, al empezar la Fase 1, se preguntó a Pablo si Rhythm AI 2 "convive con la 1 o la sustituye" y se recomendó convivir. Esa pregunta no estaba en el plan y la tarjeta no avisaba de lo que arrastraba. El PR 54 (v2.0.21) hizo de la 2 un plugin aparte: `PLUGIN_CODE Rha2`, instalador `RhythmAI2.iss` con otro AppId, carpeta `RhythmAI2` y un segundo servidor MCP `rhythm-ai-2` en los puertos 37661-37668. Con la 1 instalada, Claude veía dos servidores, en contra de ADR 0005. Auditoría completa: https://claude.ai/artifact/9Sn1Gsn6vwPiyNYLwHg8ZX

## Decisión

Se vuelve al plan original:

- La 2 usa la identidad de la 1 para FL: `PLUGIN_CODE Rhai` (mismo fabricante `Pblo`). Los proyectos de la 1 abren con la 2; el estado de la 1 se lee igual (formato 2 lee el 1).
- Un solo instalador, `installer/RhythmAI.iss`, con el AppId de la 1: cada versión se instala encima, también encima de la 1. Borra el `Rhythm AI.vst3` de la 1 para que FL no vea dos plugins con la misma identidad.
- Una sola carpeta de datos, `%APPDATA%\RhythmAI` (presets de la 1 incluidos; al guardar encima queda `.v1.bak`).
- Un solo servidor MCP, `rhythm-ai`, en 37645-37652 (ADR 0005 vuelve a cumplirse).
- El nombre visible sigue siendo "Rhythm AI 2" (Pablo, 11 dic) y la numeración 2.0.N.

## Consecuencias

- Se conserva todo lo de la Fase 1 (motor, deshacer, MCP 2.0, FL Link, pruebas). Solo cambia la identidad.
- Antes de publicar hay que probar en el FL de Pablo, con copias: abrir un proyecto guardado con la 1.0.58 y otro con la 2.0.19/2.0.21 (prueba M2 + A5 con estados reales).
- En el PC de Pablo queda por limpiar lo de la 2 aparte: desinstalar la entrada "Rhythm AI 2" del AppId viejo (9D4C71E2-…) **antes** de instalar la nueva (su desinstalador borraría `Rhythm AI 2.vst3`), quitar la entrada `rhythm-ai-2` de Claude Desktop y la carpeta `%APPDATA%\RhythmAI2` (con copia).
- Si FL no reconociera los proyectos de la 1 por el cambio de nombre de la carpeta `.vst3`, el arreglo es instalar el VST3 como `Rhythm AI.vst3` manteniendo el nombre visible.
- Regla para todas las sesiones: una pregunta que se aparte del plan lo dice en la propia pregunta (qué dice el plan, qué cambia, qué arrastra).

## Referencias

ADR 0005; `docs/2.0/arquitectura.md` §2.6 y §4; `docs/2.0/calidad.md` A5; `Source/Identity.h`; `installer/RhythmAI.iss`

## Nombre en FL (12 dic 2026, prueba en el FL de Pablo)

Con la 2.0.22 instalada, la copia de un proyecto guardado con la 1.0.58 no encontraba el plugin: el identificador interno ya era el mismo (Pblo/Rhai), pero FL busca los plugins de un proyecto por su nombre y el VST3 se llamaba "Rhythm AI 2". Pablo eligió: **en FL se llama "Rhythm AI" (el nombre de la 1) y dentro del plugin se ve "Rhythm AI 2"** (`PRODUCT_NAME "Rhythm AI"`, `rai::kAppName = "Rhythm AI 2"`). El instalador pone `Rhythm AI.vst3` y borra el `Rhythm AI 2.vst3` que dejó la 2.0.22. Se aparta del plan solo en el nombre que muestra la lista de plugins de FL.
