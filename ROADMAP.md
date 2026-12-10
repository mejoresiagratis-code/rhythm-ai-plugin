# Hoja de ruta: Rhythm AI 2.0 integrado en FL Studio

Rhythm AI 2.0 se rehace desde cero e integrado en FL Studio 2026, con el bridge "Claude Bridge" (SysEx por loopMIDI). Mantiene todas las funciones de la v1.0.51, con una interfaz nueva más sencilla y grande y un motor que explica de dónde sale cada valor.

- Informe aprobado (10 dic 2026): [`docs/2.0/informe.md`](docs/2.0/informe.md)
- Informes de cada área: [arquitectura](docs/2.0/arquitectura.md), [motor](docs/2.0/motor.md), [diseño](docs/2.0/diseno.md), [calidad](docs/2.0/calidad.md) y [decisiones entre áreas](docs/2.0/decisiones.md)
- Decisiones de arquitectura (ADR): [`docs/adr/`](docs/adr/)
- Maqueta: [`docs/2.0/maqueta/`](docs/2.0/maqueta/)

## Cómo se sigue el trabajo

- Cada fase es un **hito (milestone)** en GitHub. Cada tarea es un **issue** dentro de su hito, con criterio de aceptación.
- Las **etiquetas** dicen el área (`área: …`), el tipo (`tipo: …`) y la prioridad (`prioridad: …`). `necesita: Pablo` marca lo que espera una decisión o una prueba en el PC de Pablo.
- Cada PR enlaza sus issues (`Cierra #N`) y sigue la plantilla de PR. La compilación de Windows tiene que pasar las pruebas y pluginval.
- Las pruebas en FL de la fase 0 usan una **copia** de un proyecto, nunca el bueno.

## Fases

| Hito | Qué se hace | Duración | Hecho cuando |
| --- | --- | --- | --- |
| **Ya · v1 estable** | Arreglo del fallo F1 al guardar el estado y pluginval en la compilación de Windows | 1 día | pluginval en verde en Windows y M2 (guardar, cerrar y abrir FL) bien en el PC de Pablo |
| **Fase 0 · Pruebas en FL** | Plugin mínimo de prueba + bridge v2 en una copia de un proyecto: P-01, P-03, P-04, P-05, P-06, P-08 (y P-02, P-09, P-11 a P-13 si da tiempo) | 1 semana | Se sabe qué camino funciona en cada caso y la tabla de capacidades de `arquitectura.md` §3 queda confirmada (S → V) |
| **Fase 1 · Base y verdad** | Modelo con deshacer, MCP por tabla con varias conexiones, presets v2 que leen los v1, FL Link en solo lectura (pestaña Proyecto FL). Motor: estilo como datos, traza y semilla visibles, datos muertos arreglados, duplicados unidos. Pestaña Patrones por género | 2-3 semanas | Las pruebas de la v1 pasan en la 2.0, el plugin ve FL sin escribir y la tabla de patrones no tiene valores muertos |
| **Fase 2 · Envío y mejor música** | Envío con 4 modos, mapa pista → canal, copia del patrón. Motor: capas, motivos, crítico 32 → 8, emoción en la batería, modo Fácil. Interfaz nueva completa | 3-4 semanas | M4-M7 bien con 6 pistas y comparativa a ciegas v1 / 2.0 en 5 géneros |
| **Fase 3 · Vuelta y mixer** | Traer desde FL con comparación, picos en vivo, efecto "Rhythm AI Oído", curvas de energía, groove de los MIDIs de Pablo | 2 semanas | M8-M10 bien: ida y vuelta sin perder ajustes |
| **Fase 4 · Instalador y skill** | Inno Setup con bridge v2 (3 copias + .bak), scripts del piano roll, Oído, skill `fl-studio-claude` v2 y asistente "Conectar con FL" | 1 semana | Instalación limpia y las 15 pruebas M1-M15 bien |
| **Fase 5 · Opcional** | Escritura de `.flp` en copia (trozos en la playlist, automatizaciones) y modelos ONNX | A decidir | Abre en FL y suena igual; el modelo responde en menos de 10 s |

Total: unas 9-11 semanas sin contar la fase 5. Motor e integración avanzan en paralelo desde la fase 1.

## Requisitos

- FL Studio 26.1.7 o más nuevo (las anteriores se congelaban con SysEx).
- loopMIDI con los puertos `FLStudioMCP RX` y `FLStudioMCP TX` (el de salida de FL en el puerto 11).
- Windows 10/11, 16 GB de RAM. Uso personal, sin pagar por generación.

## Lo que no llega al 100 %

Ver la sección "Lo que no llega al 100 %" de [`docs/2.0/informe.md`](docs/2.0/informe.md): lanzar el script del piano roll (un clic por sesión), cargar plugins y presets, crear automatizaciones y colocar clips en la playlist no tienen API en FL.
