# Memoria del proyecto Rhythm AI (para pasarla a otra IA)

Resumen detallado de todo lo decidido, hecho y aprendido desde el 6 dic 2026 hasta el 13 dic 2026 (madrugada). Pégalo o adjúntalo a la IA que continúe, junto con [`AGENTS.md`](../AGENTS.md). Marcas: **[OK]** confirmado por Pablo o probado en su PC · **[SIN PROBAR]** hecho pero no probado en su FL · **[?]** sin confirmar.
Esto es una copia condensada: si algo choca con `ROADMAP.md`, `docs/adr/` o los issues, manda el repositorio.

## 1. Quién es Pablo y cómo trabajar

- Productor, uso personal, Windows, PC de 16 GB, **FL Studio 26.1.3** (no hace falta actualizar) [OK]. Hace hardcore, gabber, hardstyle y techno; escucha **Newstyle de la Masía de Segorbe** ("pitos"). Usa samples y Serum, Serum 2, Sylenth1. Escribe en español, con mensajes muy cortos.
- Quiere: español claro sin jerga; mensajes de 1-2 frases en cada paso (qué empieza, qué encuentra, qué queda); que lo ya elegido no se reabra; que todo siga "como cuando terminamos".
- **Hook de contexto:** al empezar cualquier sesión, leer la memoria, el plan (ROADMAP.md, docs/2.0/) y comprobar que lo que se va a hacer no contradice el plan. Si algo se aparta, explicarlo en lenguaje claro (si se puede, qué falta, si es de otra fase, si se pierde algo). Toda tarjeta o pregunta que se aparte del plan lo dice en la propia tarjeta.
- Mantener al día GitHub (README, ROADMAP, issues, hitos) y los artefactos en cada avance (regla del 11 dic).
- Las pruebas en su PC las hacen los agentes solos, sin pedirle que descargue o copie nada; su sesión ya corre como administrador. Si a un proyecto le falta un plugin, hacer copia sin él y recargar sin preguntar.
- Compilaciones: las revisa él; no esperar ni sondear. Cuando una compilación está a punto de poder instalarse, avisar al coordinador para que la instale la sesión de instalaciones y luego avisar a Pablo.
- A `main` solo con su "súbelo" o "sí". PR en borrador.

## 2. Qué se construye y principios fijos

- **Rhythm AI**: VST3 (JUCE 8.0.4, MSVC) para FL Studio que genera MIDI: batería pieza a pieza (kick, snare, clap, hat, open hat, hit, shaker, tom, cymbal), bajo, acordes, pad, lead, pluck (techno corto), synth, riser (FX). Se elige variación, se escucha con **Escuchar** (el play de FL no suena) y se lleva a FL.
- **Sin pagar por generación:** IA = Ollama local (qwen2.5:3b; se compara qwen3:4b) + motor de reglas y teoría de respaldo. Los modelos "cloud" de Ollama se descartan (de pago y sin salidas estructuradas). Claude entra por MCP con el plan de Pablo, sin coste extra.
- El género guía todo ("Según género"); lo fijado a mano manda: usuario > descripción > emoción > variar estilo > género. La pista fijada manda en tono y armonía.
- Percusión: cada pieza es pista propia; sola en C5 (MIDI 60), nota editable; varias en un .mid con notas GM. El Riser en grupo FX, fuera del .mid del kit.

## 3. Cronología de decisiones de Pablo

**6 dic (arranque).** FL 2026, Windows, uso personal, sin pagar → Ollama + reglas. Varios instrumentos a la vez con su configuración. Envío a FL: un .mid por instrumento arrastrado al canal. Densidad (5 opciones) y swing (7) en vivo sin regenerar; salida MIDI elegible para preescuchar con Serum 2. Rejilla de 96 pasos/compás (tresillos, fusas); bloque común de opciones rítmicas (figura, puntillo, tresillos, agrupaciones 3+3+2, clave, dembow...) en cada instrumento, extras en "Más"; género Gabber 90s (180 BPM, el kick hace de bajo). Botón "Tu melodía" (cargar/grabar un .mid y obtener 8 variaciones; referencia su lead Medievalbueno).

**7 dic.** El servidor MCP va **dentro** del plugin (sin extensión aparte): HTTP `127.0.0.1:37645/mcp`, botón "Conectar con Claude Desktop". Instalador .exe Inno Setup que actualiza encima (AppId fijo), publicado en Releases en cada push a main. 93 MIDIs de su Drive como presets/referencia (solo uso personal; no son sus temas, los hardstyle son remakes). Samples propios por pista (arrastrar audio o botón "Sample"). Percusión separable por pieza (pestaña, Solo, arrastre, .mid por pieza). Edición a mano (mover, borde = duración, rueda = velocity, clic = borrar, Deshacer/Ctrl+Z). Interfaz ModernLook plana (lista de pistas, tarjetas de variación). El plugin solo suena con Escuchar. Botón Nuevo = todo en blanco. Ayuda en tres capas (consejos, barra de ayuda, guía "?") y Ajustes con Novedades y Acerca de.

**8 dic.** Familia Hardcore: Hardcore (170) > Gabber 90s (180) > Hardstyle (150, bajo reverse) y Uptempo (200); **Newstyle** (180, pito). Al elegir género solo se ven sus instrumentos. 22 géneros; subgéneros de techno: Hard techno 150 (rumble), Melodic techno 123 (arpegio), Progressive 127 (hipnótico), Acid techno 135 (303). Revisión instrumento a instrumento (solo el bajo hecho). Rejilla con zoom; sonido por pista (Interno/Sample/VST3/Canal de FL); hosting VST3; pestaña Claude en Ajustes. Cambios de ajuste al momento. Presets de toda la configuración. Lectura de notas de un .flp (un VST no puede crear canales, efectos ni automatizaciones en FL: aceptado). 20 emociones por género, "Variar estilo" (No/Un poco/Mucho), descripción de texto con palabras clave y, opcionalmente, Claude por MCP. Mute y Mono por pista (mono por defecto en bajo/lead/pluck/synth), sin notas colgadas. Pasos por compás elegibles (4-96). Guardar todo (separadas, multipista o ambas). Audio a MIDI: Basic Pitch propio + detector de batería (MuScriptor, licencia CC BY-NC, para después). **Repaso:** rechazó la interfaz de carriles por compleja; aprobó el rediseño "sin duplicados" por fases, solo visual y arreglos, sin quitar funciones (v1.0.47: sin ojo, "Ver de fondo", un solo swing, Más con pestañas). Roadmap: la interfaz actual será el modo avanzado; después un modo fácil que un niño pueda usar.

**9 dic.** "Desde audio": ventana con instrumento, alineación con otro audio, añadir o empezar de cero con aviso, mover ±1/16 ±1/8, unir notas largas troceadas (v1.0.49 y 1.0.51) [SIN PROBAR]. Pendientes: revisión de kick, acordes, lead, pluck, synth y pad; ideas hardcore sin confirmar; modo fácil.

**10 dic.** Pide rehacer Rhythm AI integrado en FL con su kit del bridge: editar parámetros del proyecto en vivo; enviar MIDI al patrón y al piano roll (sustituir, pegar delante o detrás, trocear en slices); guardar lo que cambie en el piano roll; recibir del mixer; patrones por género con el valor real de cada ajuste; interfaz nueva, sencilla y amplia. Informe con equipo de 4 agentes primero, código solo con su aprobación. Aprueba empezar por la fase "Ya" y pide planificación "como los profesionales" (hitos, 42 issues, ROADMAP, CONTRIBUTING, ADR). Fallo F1 hallado (estado guardado con variable temporal destruida) y arreglado.

**11 dic.** Fase 0 completa (ver §5). Da por bueno el issue #9: **v1.0.58 es la última v1**; desde la Fase 1 todo es 2.x "Rhythm AI 2". music-skills (8 útiles, MIT) como reglas del motor en la Fase 2. **"Ok a tus recomendaciones"** para las 5 decisiones de la Fase 2. Pide que el coordinador le cuente lo que dicen los hilos y proponga siempre el siguiente paso. A las 20:19 un hilo le ofreció que Rhythm AI 2 *conviviera* con la 1 y eligió en 22 s: **fue un desvío nuestro, no del plan**. Confirmó "sin cambiar el sonido" en #24 (recetas de variación a la Fase 2, #36).

**12 dic.** Newstyle y Hardstyle son distintos (#26): lead AAAB (el pito repite y cae al final), acordes completos sin power chord. Fase 1 probada en su FL y publicada (v2.0.21). Tras la auditoría del desvío, dice **"Sigue el plan inicial"** → un solo Rhythm AI (ADR 0009, PR 56). Prueba de 2.0.22: FL busca plugins por **nombre**, así que en FL se llama "Rhythm AI" y dentro "Rhythm AI 2". Súbelo → **v2.0.25** (21:45). Confirmado que funciona en su PC (13 dic 00:00).

**13 dic.** "Empieza la Fase 2", solo VST3 (Standalone aparcado, no quitado). Aprueba la auditoría de issues: reabiertos #20, #24, #25, #27 a Fase 2; nuevos #60-#65. Aprueba la **tabla de valores por género** (21 géneros) para #34. Descarta por ahora presets "con botón" (#64) y la propuesta de mezcla (#65). PR 57 (v2.0.26, acento de "Versión") y PR 58 (plan Fase 2) subidos.

## 4. Estado actual por fase e issue (13 dic)

- **Fase 1 (hecha):** modelo con deshacer y `setDirty` (FL pregunta guardar); estilo como datos (22 géneros JSON); motor como librería con **semilla** y "¿Por qué suena así?"; MCP 2.0 por tabla (22 herramientas, 8 conexiones, versiones de protocolo); botón **Proyecto FL** de solo lectura; ventana **Patrones por género**; presets v2 que leen los v1; pruebas golden (66) y HostQA; sanitizers nocturnos; pluginval nivel 10.
- **Fase 2 (en marcha, versión 2.1.0):** #31 compose y slice (sustituir, detrás, delante, trocear), #32 enviar a FL (pasos + script piano roll + mapa pista→canal + copia del patrón + aviso si falta el script), #33 editar en vivo (mixer, canales, parámetros, tempo), #34 valores por género y emoción en batería y swing, #35 capas, motivos y crítico 32→8, #36 variaciones por distancia (Otra parecida / distinta / Variar desde esta; y que Generar no marque siempre la variación 1), #37 interfaz completa (1440×900, 3 pestañas), #38 modo Fácil, #39 revisión por instrumento (y ride como pieza propia), #51 reglas music-skills, #52 pruebas M3-M7/M9 en su FL, #53 comparativa a ciegas, #20/#24/#25/#27 reabiertos. **PR 59 = semana 1 (borrador):** #34 con progresiones, densidad/octava y swing/open hat por emoción hechos; faltan voicing, voces del pad, registro del lead, figura/agrupación y ritmo distinto entre géneros; a la espera de que Pablo decida si seguir o cerrar. **PR 66** = docs al día (borrador, espera su "súbelo").
- **Fase 3:** #40 traer desde FL con comparación, #41 picos del mixer y efecto "Rhythm AI Oído", #42 curvas de energía y groove de sus MIDIs, #43 Ollama solo como intérprete (format JSON, think:false, seed, keep_alive), #61 Ollama no responde en su PC.
- **Fase 4:** #44 instalador con bridge v2 (3 copias + .bak), #45 skill `fl-studio-claude` v2 y music-skills como skills de Claude, #46 pruebas M1-M15, #60 pruebas en FL de lo que la v1 dejó sin probar.
- **Fase 5:** #47 escribir .flp en copia, #48 modelos ONNX y MuScriptor, #62 Standalone. #63 ideas hardcore sin confirmar (stabs a contratiempo, reverse bass en tresillo, arpegio en tresillos, kick que sigue la melodía, kick con tritono, riff 3+3+2, progresión i-bII).

## 5. Qué está probado en su FL y qué no

- **Probado [OK]:** v1.0.58 (guarda y restaura, 2 ciclos sin cuelgue, Guardar todo 13 .mid). Fase 0 en FL 26.1.3 con kit 0.1.12: P-01, 03, 04, 05, 06 (en serie), 08, 11, 12. Fase 1 en copia de proyecto (2.0.14 y 2.0.19). 2.0.23: abre proyecto de la 1.0.58 con su estado, Generar (FL pregunta guardar), guardar y reabrir, MCP con 22 herramientas, Proyecto FL. v2.0.25 instalada y confirmada.
- **[SIN PROBAR] en su FL:** Claude Desktop/Code con el MCP, salida MIDI, lectura de un .flp real, arrastre desde el Channel Rack, Desde audio, hosting VST3 interno, Newstyle nuevo (oírlo), todo lo de la Fase 2.
- **[?]** Si la configuración que se repite entre proyectos viene del Plugin database de FL; si FL solo deja abrir rutas en Documentos.

## 6. Lecciones técnicas

- **FL 26.1.3 y el bridge (ADR 0008):** los cuelgues venían de mandar muchas órdenes SysEx de golpe o con el proyecto cargando; con una orden a la vez y esperando ~80 s tras abrir el proyecto, la batería por pasos aguanta. `setStepParameterByIndex` no enciende el paso. Ctrl+Z de FL no quita `setGridBit`. El script de dispositivo no lee ni escribe archivos (los `.pyscript` del piano roll sí, y por eso la vuelta melódica); nunca archivos dentro de `OnSysEx`. winmm dentro de FL falla (error 4, mismo proceso): por eso `RAIPuenteMidi.exe`. El token se empareja con el comando `hola`, no con archivo. Un diálogo "sample perdido" bloquea el bridge. Instrumentos no reciben audio: el efecto "Oído" sí. FL reconoce plugins por **nombre**; si dice "problem opening the plugin", borrar la ficha vieja en Plugin database y reescanear.
- **MSVC:** sin literales compuestos; no capturar structured bindings en lambdas; no usar `this` en una init-capture de lambda anidada (v1.0.15 falló; arreglado en 1.0.16). Versión entre comillas en CMake (PowerShell la partía).
- **CI:** LTO solo en main; Ninja + sccache (rama de prueba ~3,6 min con caché); `[skip ci]` en el commit que fija el número de Novedades, pero el squash lo copia y main no compila (lanzar a mano con workflow_dispatch). Cada push a una rama gasta un número de run: la versión = número de run de main. `build-windows.yml` fija `VERSION 2.0.(run-58)`.
- **Contenido:** el motor no repetía entre géneros (medido: densidad, octava y voicing iguales en 22 géneros; mismos ritmos con igual semilla) → #34. La originalidad se vigila contra los MIDIs de su Drive (0 copias).
- **Audio a MIDI:** el kick hardcore es de banda ancha (clasificar por subida de graves); en audio solo melódico el tiempo 1 cae en contratiempo (de ahí "alinear con otro audio"); ONNX Runtime 1.22 se carga en ejecución (`RhythmAI-onnxruntime.dll`). MuScriptor: pesos CC BY-NC (ok uso personal), C++23 probado solo con Clang.
- **GitHub desde sesiones en la nube:** solo REST; GraphQL, Projects v2, releases, descripción y topics del repo bloqueados (los hace Pablo a mano). Los hilos fusionados no se pueden cerrar desde otro hilo.
- **music-skills (Vocaler-AI, MIT, 32 skills pensadas para canciones con voz):** útiles 8 (chord-progression-builder, melody-writer, hook-writer, instrument-selector, arrangement-advisor, song-structure, mood-to-music, genre-translator) más `melody_to_midi.py` y `tempo_math.py`.

## 7. Pendientes y próximos pasos

1. Pablo decide cómo seguir con el PR 59 (#34): terminar voicing, voces del pad, registro del lead y ritmo distinto por género, o cerrarlo.
2. Su "súbelo" para el PR 66 (docs) y, cuando toque, el PR 59 y el 2.1.0.
3. Fase 2: envío con 4 modos (#31, #32), modo Fácil (#38), interfaz completa (#37), comparativa a ciegas (#53).
4. A mano por Pablo: descripción y topics del repo, renombrar el release v1.0.58, tablero de GitHub Projects si lo quiere.
5. Probar en su FL lo que la v1 dejó sin probar (#60) y Ollama (#61).

## 8. Datos de referencia

- Repo: `github.com/mejoresiagratis-code/rhythm-ai-plugin`. Releases: `RhythmAI-Setup-2.0.N.exe` y `RhythmAI-2.0.N-VST3.zip`. Última publicada: **v2.0.26** (PR 57 sobre v2.0.25).
- MCP: `http://127.0.0.1:37645/mcp` (puertos 37645-37652 por instancia). Datos en `%APPDATA%\RhythmAI`; presets `.rhythmai` en `Documentos\Rhythm AI\Presets`.
- Artefactos: propuesta completa https://claude.ai/artifact/7DhKJhpKrDkfaRdM8MZyZd · plan Fase 2 https://claude.ai/artifact/WUbvvkFw2krUzK2TWbSnFo · informe de fases https://claude.ai/artifact/FvgASmy3f2jf97hD7SrUfL · auditoría https://claude.ai/artifact/FjvdULpLqyuuQ2Giv2ecbS · valores por género https://claude.ai/artifact/13Xn9H7JGiZMZAaTjPqUTh · cómo funciona la v1 https://claude.ai/artifact/82EX9eRCPxuGWsrPUeycLJ · auditoría del desvío https://claude.ai/artifact/9Sn1Gsn6vwPiyNYLwHg8ZX.
- Los MIDIs de referencia de Pablo (presets-drive: bajos, riffs 145 BPM, OPS screech loops, hi-hats ADAPTIVE, arreglos multipista, remakes hardstyle) y las pruebas de audio a MIDI viven en la carpeta de archivos del proyecto, no en el repo.
