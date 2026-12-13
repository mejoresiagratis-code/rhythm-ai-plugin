# Hoja de ruta: Rhythm AI 2.0 integrado en FL Studio

Rhythm AI 2.0 se rehace desde cero e integrado en FL Studio 2026, con el bridge "Claude Bridge" (SysEx por loopMIDI). Mantiene todas las funciones de la v1.0.51, con una interfaz nueva más sencilla y grande y un motor que explica de dónde sale cada valor.

- Informe aprobado (10 dic 2026): [`docs/2.0/informe.md`](docs/2.0/informe.md)
- Informes de cada área: [arquitectura](docs/2.0/arquitectura.md), [motor](docs/2.0/motor.md), [diseño](docs/2.0/diseno.md), [calidad](docs/2.0/calidad.md) y [decisiones entre áreas](docs/2.0/decisiones.md)
- Decisiones de arquitectura (ADR): [`docs/adr/`](docs/adr/)
- Maqueta: [`docs/2.0/maqueta/`](docs/2.0/maqueta/)

## Dónde estamos (13 dic 2026)

- **Versión 1 cerrada:** la v1.0.58 (PR 49, 11 dic) es la última 1.x.x. Funciona y sigue disponible en Releases; no recibe funciones nuevas.
- **Hechas:** fase Ya (issues #7-#9) y Fase 0 (issues #10-#19, probada en el FL 26.1.3 de Pablo con el kit RAI-Fase0-0.1.12).
- **Ahora:** Fase 1 · Base y verdad (issues #20-#30), compilada como **v2.0.N** con el nombre **Rhythm AI 2**. Desde el 12 dic vuelve al plan original: es la evolución de la 1, no un plugin aparte ([ADR 0009](docs/adr/0009-un-solo-rhythm-ai.md)). En el PR #54 están hechos #20-#25 y #27-#30: estilo en archivos, motor con semilla y "¿Por qué suena así?", datos pisados arreglados sin cambiar el sonido, MCP 2.0, botón Proyecto FL (solo lectura) y ventana Patrones por género. #26: Newstyle con reglas propias (lead AAAB, el pito repite y cae; distinto de Hardstyle). Probada en el FL de Pablo y publicada como **v2.0.21** (12 dic). Después, **v2.0.25** (PR #56): un solo Rhythm AI; en la lista de FL se llama "Rhythm AI" y abre los proyectos de la 1 (probado en su FL con la 2.0.23). Siguiente: Fase 2, con el plan detallado semana a semana (qué verá y oirá Pablo, pruebas en su FL y qué no cambia) en [`docs/2.0/fase-2.md`](docs/2.0/fase-2.md); **Pablo dijo "empieza la Fase 2" el 13 dic (00:14)** y va solo en VST3 (Standalone aparcado, #62). Semana 1 en curso en el PR #59 (borrador): #31 compose y slice, #34 valores por género y emoción. **Auditoría del 13 dic (aprobada por Pablo):** se reabrieron #20, #24, #25 y #27 (cerrados a medias, ahora en el hito de la Fase 2) y se crearon #60 (pruebas en FL de lo que la v1 dejó sin probar), #61 (Ollama no responde), #62 (Standalone), #63 (ideas hardcore), #64 (¿qué eran los "presets con botón"?) y #65 (propuesta de mezcla de medipronew126). Pendientes conocidos que entran en ella: Generar marca la variación 1 (semana 2-3, #37 y #36), el aviso del script del piano roll en Proyecto FL (semana 2, #32) y el PR #57 (acento de "Versión", ya fusionado como v2.0.29). Decisión de Pablo (11 dic): las recetas de variación atadas al número de tarjeta pasan a la Fase 2 (#36).
- Propuesta completa con todo marcado: [`docs/2.0/propuesta-completa.html`](docs/2.0/propuesta-completa.html). Skills de música aplicables: [`docs/2.0/music-skills.md`](docs/2.0/music-skills.md). Qué aporta Ollama: [`docs/2.0/ollama.md`](docs/2.0/ollama.md). Plan detallado de la Fase 2: [`docs/2.0/fase-2.md`](docs/2.0/fase-2.md).

## Cómo se sigue el trabajo

- Cada fase es un **hito (milestone)** en GitHub. Cada tarea es un **issue** dentro de su hito, con criterio de aceptación.
- Las **etiquetas** dicen el área (`área: …`), el tipo (`tipo: …`) y la prioridad (`prioridad: …`). `necesita: Pablo` marca lo que espera una decisión o una prueba en el PC de Pablo.
- Cada PR enlaza sus issues (`Cierra #N`) y sigue la plantilla de PR. La compilación de Windows tiene que pasar las pruebas y pluginval.
- Las pruebas en FL de la fase 0 usan una **copia** de un proyecto, nunca el bueno.

## Fases

| Hito | Estado | Qué se hace | Duración | Hecho cuando |
| --- | --- | --- | --- | --- |
| **Ya · v1 estable** | ✅ Hecha (v1.0.58) | Arreglo del fallo F1 al guardar el estado y pluginval en la compilación de Windows | 1 día | pluginval en verde en Windows y M2 (guardar, cerrar y abrir FL) bien en el PC de Pablo |
| **Fase 0 · Pruebas en FL** | ✅ Hecha (11 dic) | Plugin mínimo de prueba + bridge v2 en una copia de un proyecto: P-01, P-03, P-04, P-05, P-06, P-08 (y P-02, P-09, P-11 a P-13 si da tiempo) | 1 semana | Se sabe qué camino funciona en cada caso y la tabla de capacidades de `arquitectura.md` §3 queda confirmada (S → V) |
| **Fase 1 · Base y verdad** | ✅ Hecha, probada en FL y publicada (v2.0.21; un solo Rhythm AI en v2.0.25, 12 dic) | Modelo con deshacer, MCP por tabla con varias conexiones, presets v2 que leen los v1, FL Link en solo lectura (pestaña Proyecto FL). Motor: estilo como datos, traza y semilla visibles, datos muertos arreglados, duplicados unidos. Pestaña Patrones por género | 2-3 semanas | Las pruebas de la v1 pasan en la 2.0, el plugin ve FL sin escribir y la tabla de patrones no tiene valores muertos |
| **Fase 2 · Envío y mejor música** | **En marcha** desde el 13 dic, solo VST3 (versión 2.1.0); semana 1 en el PR #59 | Envío con 4 modos, mapa pista → canal, copia del patrón. Motor: capas, motivos, crítico 32 → 8, emoción en la batería, modo Fácil. Interfaz nueva completa | 4 semanas | M4-M7 bien con 6 pistas y comparativa a ciegas v1 / 2.0 en 5 géneros |
| **Fase 3 · Vuelta y mixer** | Pendiente | Traer desde FL con comparación, picos en vivo, efecto "Rhythm AI Oído", curvas de energía, groove de los MIDIs de Pablo | 2 semanas | M8-M10 bien: ida y vuelta sin perder ajustes |
| **Fase 4 · Instalador y skill** | Pendiente | Inno Setup con bridge v2 (3 copias + .bak), scripts del piano roll, Oído, skill `fl-studio-claude` v2 y asistente "Conectar con FL" | 1 semana | Instalación limpia y las 15 pruebas M1-M15 bien |
| **Fase 5 · Opcional** | A decidir | Escritura de `.flp` en copia (trozos en la playlist, automatizaciones) y modelos ONNX | A decidir | Abre en FL y suena igual; el modelo responde en menos de 10 s |

Total: unas 9-11 semanas sin contar la fase 5. Motor e integración avanzan en paralelo desde la fase 1.

## Requisitos

- FL Studio 26.1.3 o más nuevo, con las reglas de la [ADR 0008](docs/adr/0008-reglas-fl-2613.md): una orden a la vez y nada mientras el proyecto carga. La Fase 0 comprobó que así no se cuelga.
- loopMIDI con los puertos `FLStudioMCP RX` y `FLStudioMCP TX` (el de salida de FL en el puerto 11). Si el plugin no puede abrirlos dentro de FL, usa `RAIPuenteMidi.exe`.
- Windows 10/11, 16 GB de RAM. Uso personal, sin pagar por generación (Ollama solo en local).

## Lo que no llega al 100 %

Ver la sección "Lo que no llega al 100 %" de [`docs/2.0/informe.md`](docs/2.0/informe.md): lanzar el script del piano roll (un clic por sesión), cargar plugins y presets, crear automatizaciones y colocar clips en la playlist no tienen API en FL.
