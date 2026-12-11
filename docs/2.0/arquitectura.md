# Arquitectura e integración — Rhythm AI 2.0 en FL Studio 2026

Autor: área **Arquitectura e Integración**. Fecha: 10 dic 2026. Fase: solo informe. No se ha tocado el repo ni el PC de Pablo.
Base leída: el repositorio v1.0.51 (`McpServer.*`, `ProcessorMcp.cpp`, `ClaudeBridge.*`, `FlpReader.*`, `PluginProcessor.*`, `installer/RhythmAI.iss`), kit del bridge (`device_ClaudeBridge.py`, `flbridge.ps1`, skill `fl-studio-claude`, `fl-studio-bridge.md`, `CAPACIDADES_FL_CLAUDE.html`), `motor.md` y la maqueta de Diseño.

Cómo marco cada dato:
- **[V: fuente]**: verificado en la documentación oficial o en código publicado.
- **[V-kit]**: comprobado por Pablo en su PC (documentado en el kit).
- **[C: proyecto]**: lo afirma un proyecto de terceros que lo usa, pero no es documentación oficial.
- **[S]**: supuesto. Hay que probarlo, y la prueba está en la lista de Calidad (§8).

Versión actual de FL: **26.2.1 (4 dic 2026)** [V: What's New de Image-Line]. API de scripting MIDI más alta documentada: **45** (`patterns.duplicatePatternData`) [V: manual "MIDI Scripting"].

---

## 0. Resumen

1. **Ningún script de dispositivo puede leer ni escribir notas del piano roll.** La API MIDI no tiene funciones de notas por pattern [V: manual]. Lo que sí tiene la API 2025-2026 para patterns y pasos: `clonePattern(index, destIndex)`, `clearPattern`, `setPatternLength`, `movePattern`, `duplicatePatternData`, `jumpToPattern`, `selectPattern`, `setGridBit`/`getGridBit` y `setStepParameterByIndex`/`getStepParam` (tono y velocity por paso) [V: manual]. Por eso:
   - **Batería en rejilla de 1/16**: va por el **step sequencer**, 100 % por API, ida y vuelta.
   - **Melódicas y rejillas finas**: van por un **script del piano roll** (`.pyscript`).
2. **Los scripts del piano roll sí pueden añadir, borrar y leer notas y marcadores** [V: manual Piano roll scripting]. El atajo **Ctrl+Alt+Y, "Run last script again"** existe [V: manual "Piano roll menu"]. Ninguna API los lanza [C: flstudio-mcp], así que hace falta **"armarlo" una vez por sesión** desde Tools > Scripting. Después, el propio plugin (que vive dentro del proceso de FL) puede pulsar Ctrl+Alt+Y [S].
3. **Abrir el piano roll del canal correcto** tiene API oficial: `ui.openEventEditor(channels.getRecEventId(ch) + midi.REC_Chan_PianoRoll, midi.EE_PR)`, junto con `patterns.jumpToPattern(p)` [V: manual, ejemplo literal]. Esto corrige el "se escribe en el canal equivocado" de otros proyectos.
4. **Los 4 modos de envío** (sustituir, pegar detrás, pegar delante, trocear) se resuelven así: el motor calcula el resultado (`compose`/`slice`) y la capa FL lo aplica con un `.pyscript` generado con las notas dentro, o con los pasos del step sequencer.
   - Plan B: `.flp` offline (FL cerrado, archivo nuevo).
   - Plan C: arrastrar el .mid (lo de hoy).
   - Plan D: grabación en tiempo real por el puerto del bridge.
5. **Ida y vuelta (FL → plugin)**, cuatro caminos:
   - Batería por API (`getGridBit`/`getStepParam`).
   - Melódicas con un `.pyscript` "Enviar a Rhythm AI" que escribe un JSON **junto al script**. FL bloquea `open()` con rutas absolutas en los piano roll scripts; con ruta relativa funciona en macOS [C: flcli]. En Windows está sin confirmar [S, prueba P-03].
   - Plan B: "Export as MIDI file" (Shift+Ctrl+M) [V] a una carpeta que vigila el plugin.
   - Plan C: releer el `.flp` guardado con el `FlpReader` que ya existe.
6. **Mixer → plugin**:
   - Estado y picos por bridge (`snapshot`, `getTrackPeaks`, antes del fader) [V-kit].
   - Audio: FL asigna entradas a plugins **por desplazamiento de pista del mixer**, también en plugins de canal [V: manual Wrapper]. Pero el mismo manual dice que "los canales de instrumento no reciben audio" [V, contradictorio]. FL 26.2 añadió **"absolute routing"** y arregló entradas de sintes con inputs [V: What's New].
   - Propuesta: bus sidechain en el VST3, más un efecto compañero **"Rhythm AI Oído"** como plan B seguro.
7. **Hablar con FL desde el plugin**:
   - El VST abre los puertos loopMIDI con `juce::MidiOutput`/`MidiInput` en un hilo propio, con un protocolo SysEx v2 compatible con el kit.
   - Datos grandes: por **archivo + orden corta**, no en el SysEx.
   - **Nunca se espera respuesta en el hilo de mensajes**: el script de FL corre en el hilo principal de FL, que es el mismo de la UI del plugin, así que esperar ahí bloquea FL para siempre.
   - loopMIDI sigue haciendo falta en Windows. Alternativa: los endpoints *loopback* de Windows MIDI Services, en despliegue por fases en Windows 11 [V: blog de Windows].
8. **MCP**: el plugin es el **único servidor MCP**, con herramientas de generación + herramientas `fl_*` envueltas en la capa FL Link. El **Standalone** hace de conector cuando no hay plugin cargado. La skill `fl-studio-claude` se actualiza como manual de uso y respaldo con `flbridge.ps1`. El instalador Inno Setup pone el script de dispositivo, los `.pyscript` y comprueba loopMIDI.
9. **Lo que no llega al 100 %**:
   - Cargar plugins o presets, crear clips de automatización, colocar clips en la playlist, entrada sidechain de plugins de terceros y render: van por `.flp` offline, Windows-MCP o la GUI.
   - El "armado" del piano roll script: un clic por sesión.

---

## 1. Skills buscadas (find-skills)

Búsquedas con `npx skills find`: "fl studio", juce, "audio plugin", midi, "mcp server", vst, "windows automation". Datos de skills.sh, 10 dic 2026. **No se ha instalado nada**: solo se clonaron los repos en `/tmp/arq-src` para leerlos.

| Skill | Instal. | Qué aporta | Valoración |
|---|---|---|---|
| `delorenj/skills@flstudio-scripting` (y `delorenj/flstudio-scripting-skill`) | 22 / 11 | Referencia de la API (14 módulos, "427+ funciones"), piano roll, Edison, PyFLP | Útil como chuleta, pero se basa en los stubs antiguos (API ≤ 36, feb 2026). No conoce `clearPattern`, `setPatternLength`, `clonePattern(dest)`... |
| `s4k10503/flcli@flstudio-compose` (repo flcli, nov 2026, "unmaintained") | 12 | CLI LLM-friendly por SysEx v2 con JSON, `.pyscript` de importar y exportar, grabación en tiempo real, documentación de la "sandbox" del piano roll | **La más interesante**: es la única fuente que explica por qué falla `open()` en los `.pyscript` (rutas absolutas) y cómo evitarlo. También documenta la ruta de grabación (el diálogo "What would you like to record?"). |
| `rosasynthesiz/flstudio-mcp` (skill `flstudio-production`, en el repo; v2.0.0 del 27 nov 2026, 96 herramientas) | — | MCP completo para FL 2025-2026: verificación de escrituras, deshacer por proyecto, `FL_BUSY` con diálogos, note bridge con `MCP_Apply.pyscript` + Ctrl+Alt+Y, límites medidos en 26.1.7 | **La más robusta** como referencia de arquitectura. Usa los mismos nombres de puerto que el kit de Pablo (`FLStudioMCP RX/TX`): si Pablo lo instalara habría choque de puertos. |
| `eduardoghi/music-production-skills@fl-studio-scripting` | 6 | Chuleta de scripting | Poco contenido. |
| `shortwavlabs/agent-skills@juce-plugin` | 163 | Buenas prácticas de plugins JUCE | Útil en la fase de código (hilos, APVTS, buses). |
| `kunitoki/sonic-skills@vst3-review` | 39 | Revisión de VST3 (buses, threading) | Útil para Calidad en la revisión de código. |
| `github/awesome-copilot@*-mcp-server-generator` | 9-12 K | Generadores de servidores MCP en TS/Python/Go | No encajan: nuestro servidor es C++ dentro del plugin. |
| `anthropic-skills:mcp-builder` (ya disponible) | — | Guía oficial para diseñar herramientas MCP | **Elegida para la fase de código** del servidor MCP (nombres, descripciones, errores). |
| `martinholovsky/...@windows-ui-automation` | 1,4 K | Automatización de GUI en Windows | Solo para lo que no tiene API (cargar plugins). Pablo ya usa Windows-MCP. |

**Elección:**
- Referencia técnica de FL: **flcli** (la más interesante, aunque tenga pocas descargas) y **rosasynthesiz/flstudio-mcp** (la más robusta). Las dos se usan como fuente, no se instalan.
- Para escribir el servidor MCP: `anthropic-skills:mcp-builder`.
- Para el código JUCE: `shortwavlabs/juce-plugin`.

---

## 2. Respuestas a las 7 preguntas clave

### 2.1 API de scripting MIDI (FL 2024-2026)

**Notas de pattern o piano roll: no hay API.** El manual oficial no tiene ninguna función de lectura o escritura de notas por pattern. Solo hay [V: manual MIDI scripting]:
- `channels.midiNoteOn`: dispara una nota en vivo, no la escribe.
- `patterns.ensureValidNoteRecord`.
- Los parámetros por paso del step sequencer.

flstudio-mcp lo confirma en FL 26.1.7: "Read notes back: every write is blind" [C].

**Lo que sí hay** (versión de API entre paréntesis) [V: manual; changelog 25.2-26.2]:

| Módulo | Funciones útiles para Rhythm AI | API / FL |
|---|---|---|
| patterns | `patternNumber`, `patternCount`, `getPatternName`/`setPatternName`, `getPatternLength`, **`setPatternLength`/`incrementPatternLength`** (39, FL 26.1), **`jumpToPattern`** (1; crea el pattern si no existe), `selectPattern` (2), `findFirstNextEmptyPat`, **`clonePattern(index, destIndex)`** (25; destIndex 43, FL 26.1.1), **`clearPattern(index)`** (44, FL 26.1.3), `movePattern` (39, FL 25.2.2), `duplicatePatternData` (45), grupos de patterns (28) | 2025-2026 |
| channels | `channelCount`, `getChannelName`, `selectOneChannel`, `getTargetFxTrack`/`setTargetFxTrack` (28), **`getGridBit`/`setGridBit`** (`useGlobalIndex` 33), `isGridBitAssigned` (30), **`getStepParam`/`setStepParameterByIndex(index, patNum, step, param, value)`**, params `pPitch`=0, `pVelocity`=1, `pRelease`, `pFinePitch`, `pPan`, `pModX/Y`, `pShift`, `pRepeat`; `getShuffle`/`setShuffle` (42, swing); `quickQuantize`; `getRecEventId` | 1-42 |
| mixer | volumen/pan/mute/nombres, `getTrackPeaks`, rutas `setRouteTo`/`setRouteToLevel` (36), EQ del mixer (35), `get/setPluginMixLevel` (37), **`setCurrentTempo`** (38, FL 25.2.4, float), `getSlotCount` (FL 26.2), `armTrack` | — |
| general | `processRECEvent`, `saveUndo`/`undo`, **`safeToEdit`** (29), `setNumerator/Denominator`/`setRecPPQ` (38), `getProjectTitle` (38) | — |
| ui | **`openEventEditor(eventId, EE_PR)`** (abre el piano roll de un canal), `showWindow`, `getFocusedFormID`, `showPicker` (41) | — |
| transport | `start/stop/record`, `globalTransport` (p. ej. FPT_Save), `setSongPos` | — |
| playlist / arrangement | nombres, colores, mute y solo de pistas, marcadores, selección, nivel de actividad. **No se pueden crear ni mover clips** [C: flstudio-mcp "limits"] | — |

Lo importante para nosotros:
- **Batería sin piano roll.** `jumpToPattern(p)` + `setGridBit(ch, paso, 1, True)` + `setStepParameterByIndex(ch, p, paso, pVelocity|pPitch, v, True)` escribe un patrón de pasos de 1/16 en cualquier canal y pattern. `getGridBit`/`getStepParam` lo leen. Es ida y vuelta completa para kick, clap, hats... cuando la rejilla es de 1/16 y una nota por paso. [V para las funciones; S para la escala de valores de velocity y pitch, prueba P-06]
- **Duplicar antes de tocar.** `clonePattern(p, destino)` (FL ≥ 26.1.1) sirve de "copia de seguridad" del pattern antes de sustituir. `clearPattern` (FL ≥ 26.1.3) vacía un pattern entero (todos los canales).
- **Crear patterns nuevos para "trocear".** `findFirstNextEmptyPat` o `jumpToPattern(n)` crean el pattern, `setPatternName` y `setPatternLength` lo preparan.

**Grabar MIDI entrante como ruta alternativa:**
- Desde un **puerto MIDI externo** (loopMIDI) hacia el canal seleccionado: funciona igual que un teclado. `transport.record()` + `start()`, y FL graba en el pattern del canal seleccionado. flcli lo usa en "manos libres": la primera vez sale el diálogo "What would you like to record?" → "Notes and automation" + "Don't ask anymore"; 8 compases a 128 BPM tardan unos 15 s [C: flcli]. FL 2026 mejoró el tiempo de grabación MIDI (tempo map en tiempo real, timestamps de note on) [V: What's New 26.1].
- **Salida MIDI interna del VST** grabada en otro canal: **no es fiable en FL** [C: foros de Scaler e Image-Line]. No la proponemos.

**Bugs que obligan a pedir FL ≥ 26.1.7** [V: What's New]:
- 26.1.7: "freeze when a script sends a sysex message" y "freeze when calling GlobalTransport".
- 26.1.4: "crash when processing sysex messages from a script".
- 26.1.3: "Freezes when MIDI scripts call functions in FL Studio".

### 2.2 Scripts del piano roll (`.pyscript`, módulo `flpianoroll`)

| Pregunta | Respuesta | Estado |
|---|---|---|
| ¿Añadir, borrar y leer notas? | `score.addNote`, `getNote(i)`, `deleteNote(i)`, `noteCount`, `clearNotes(all)`. Note: `number, time, length, velocity, pan, release, color, fcut, fres, pitchofs, slide, porta, muted, selected, group, repeats` | [V: manual] |
| ¿Marcadores? | `addMarker`, `getMarker`, `deleteMarker`, `markerCount`, `clearMarkers` (con escala y compás) | [V: manual] |
| ¿Diálogos? | `ScriptDialog` (knob, combo, texto, checkbox, surface) y `Utils.ShowMessage`/`ProgressMsg`/`log` | [V: manual] |
| ¿PPQ y compás? | `score.PPQ` (pulsos por **negra**, 96 en 26.1.7), `tsnum`, `tsden`, `getTimelineSelection()` | [V: manual; C: flstudio-mcp para "por negra"] |
| ¿Leer un archivo (JSON del plugin)? | Con `open()` y **ruta absoluta falla** (`_io.FileIO returned NULL`). Con **ruta relativa** (archivo en la misma carpeta del script) funciona en macOS [C: flcli]. flstudio-mcp (Windows, FL 25.2.5) dice que hay "sandbox que bloquea la E/S" [C] | **[S] en Windows: prueba P-03** |
| ¿Atajo de teclado? | **"Run last script again" = Ctrl+Alt+Y** (Cmd+Opt+Y en Mac). Repite el último script ejecutado | [V: manual Piano roll menu] |
| ¿Lanzarlo desde un script de dispositivo? | **No hay función** en `ui` ni en otro módulo [V: manual; C: flstudio-mcp]. Salida: el atajo Ctrl+Alt+Y con FL en primer plano (con el script ya "armado" en esa sesión) | [V] el atajo, [S] enviarlo desde el plugin (prueba P-04) |
| ¿Sirve para la ida y vuelta? | Sí, con un script "Enviar a Rhythm AI" que lee `score` y escribe un JSON junto al script, si la E/S relativa funciona en Windows. Si no, "Export as MIDI file" (Shift+Ctrl+M) [V] | ver §2.3 |

**Consecuencia de diseño:** no dependemos de que el script lea archivos.
- **Ida (plugin → FL):** el plugin **genera** el `.pyscript` con las notas escritas dentro (como `MCP_Apply` de flstudio-mcp). Siempre funciona.
- **Vuelta (FL → plugin):** se intenta el JSON relativo; si falla, se usa `.mid` o `.flp`.

### 2.3 Envío al patrón del canal correcto: los 4 modos

**Secuencia común "preparar destino"** (capa FL Link, por bridge):
1. `general.safeToEdit()`. Si da 0, hay un diálogo abierto: error "FL ocupado", sin reintentar en bucle.
2. Resolver pista → canal con el **mapa guardado** (propuesto por nombre a partir de `dump channels`).
3. `patterns.jumpToPattern(p)` (pattern destino; por defecto el actual, o uno nuevo con nombre "RAI · Drop 2").
4. Copia de seguridad: `patterns.clonePattern(p, vacío)`, si el usuario lo deja activado (FL ≥ 26.1.1).
5. Para el piano roll: `channels.selectOneChannel(ch)` + `ui.openEventEditor(channels.getRecEventId(ch) + midi.REC_Chan_PianoRoll, midi.EE_PR)` [V: ejemplo del manual]. Después, comprobación: `ui.getFocusedFormID()` / título [S, prueba P-05].

**Qué hace cada modo.** El motor calcula `compose(actual, nuevo, SendOp)` y `slice()`; ver motor.md §6 y §8.

| Modo | Batería en 1/16 (step sequencer, todo por API) | Melódicas y rejillas finas (piano roll script) | Plan B | Plan C/D |
|---|---|---|---|---|
| **SUSTITUIR** | Poner a 0 los pasos del canal en el pattern y escribir los nuevos con `setGridBit` + velocity/pitch | `.pyscript` generado: `clearNotes(True)`, luego `addNote` por nota (tiempo × `score.PPQ`/96) | `.flp` offline: reescribir el evento 224 (notas) de ese pattern/canal en una **copia** | Arrastrar `.mid`, o grabación en vivo con "sustituir" |
| **PEGAR DETRÁS** | Leer pasos (`getGridBit`), calcular el final redondeado a compás y escribir a continuación; `setPatternLength` si hace falta | El script **lee** las notas actuales (`getNote`), calcula `fin = max(time+length)` redondeado a compás o frase y añade las nuevas desplazadas. Lo decide el script, porque el plugin no ve las notas | `.flp` offline | Grabación desde la posición final |
| **PEGAR DELANTE** | Leer, desplazar y reescribir pasos | El script desplaza todas las notas existentes `+L` (leer, `clearNotes`, volver a añadir) y añade las nuevas en 0 | `.flp` offline | — |
| **TROCEAR EN SLICES** | El motor hace `slice()` (reordenar, stutter, gate, reverse...; motor.md §6.3) y el resultado se envía con uno de los 3 modos. Opción de la capa FL **"un trozo por pattern"**: crea N patterns con nombre ("RAI · Drop · 1/4"...), cada uno con su trozo, listos para colocar | Igual, con un `.pyscript` por pattern o uno que recorra todos (el script solo ve el pattern abierto, así que cambiar de pattern se hace por bridge entre ejecuciones) | Colocar los trozos en la **playlist**: solo con `.flp` offline (la API no crea clips) | El usuario arrastra los patterns desde el picker |

**Varias pistas a la vez ("Enviar 6 pistas")**: la capa FL recorre el mapa pista→canal.
- Batería (pasos): todo en una sola orden por bridge (un `multi` o una macro).
- Cada melódica: preparar destino → escribir el `.pyscript` → Ctrl+Alt+Y → comprobar. Hay que serializar, porque el script siempre actúa sobre el piano roll abierto. Coste estimado: unos 0,5-1 s por pista [S].

**Deshacer.**
- Los pasos por API: `general.saveUndo("Rhythm AI: enviar", flags)` antes de escribir [V: existe `saveUndo`].
- Las escrituras del `.pyscript` entran en el deshacer de FL como una acción de script [S].
- Además, la capa FL guarda en el plugin el contenido anterior que ha podido leer, y la copia del pattern si está activada.

**Rejilla.** Clip del motor en **ticks a 96 por negra**. La capa FL escala con `score.PPQ` (pyscript) o divide en pasos de 1/16 (step sequencer). Si una nota no cae en 1/16, o hay dos notas en el mismo paso, la pieza va al piano roll aunque sea batería.

### 2.4 Recibir del mixer

| Qué | Cómo | Estado | Utilidad para el plugin |
|---|---|---|---|
| Estado del mixer (nombres, volúmenes, rutas, slots, plugins cargados) | Bridge: `dump mixer`, `snapshot`, `plugins.getPluginName`, `mixer.getSlotCount` (26.2) | [V-kit] / [V] | Panel "Proyecto FL", mapa pista→canal→insert, saber si hay sidechain al bus |
| Picos en vivo | `mixer.getTrackPeaks(t, 2)` cada 200 ms con FL reproduciendo. **Es antes del fader** | [V-kit] | Medidores en la UI, "¿suena el kick?" |
| Actividad de canales y playlist | `channels.getActivityLevel`, `playlist.getTrackActivityLevel` | [V-kit] | Saber qué suena en cada sección |
| **Audio del mixer dentro del plugin** | Opción A: bus de entrada sidechain en el VST3 de Rhythm AI (JUCE: `BusesProperties().withInput("Sidechain", stereo, false)`). En FL, en un canal, las entradas son **desplazamientos respecto a la pista del mixer del canal** (p. ej. −2 = dos pistas antes) [V: manual Wrapper]. El mismo manual dice "instrument channels can't receive audio input" para el automapeo [V, contradictorio]. FL 26.2 trae "absolute routing" y arregló "synth plugins with inputs" [V: What's New] | **[S], prueba P-08** | — |
| | Opción B (segura): **efecto compañero "Rhythm AI Oído"** (VST3 de efecto, mismo instalador) en un slot del insert que se quiera escuchar. Analiza y manda las características a la instancia principal por memoria compartida local o un socket de 127.0.0.1 (ya tenemos servidor HTTP local). Un plugin en un slot de efecto recibe audio por definición | [V: los efectos reciben el audio de su insert] | Detección de kick y onsets en vivo ("seguir el kick" real), tonalidad y acorde del mix, energía por sección, **audio→MIDI en vivo** de batería (onsets → pasos) y, en diferido, Basic Pitch sobre lo grabado (ya existe) |
| Entrada SIDECHAIN de plugins de terceros (p. ej. Limiter de Bus Música) | El envío sí (`setRouteTo`); el selector de entrada del plugin, no | [V-kit] | Windows-MCP o pedírselo al usuario |

Qué es útil de verdad, por orden:
1. Picos y actividad, ya disponibles por bridge.
2. "Oído" en el bus de batería y en el master para kick y tonalidad.
3. Audio→MIDI en vivo, solo batería por onsets; lo melódico se queda como función diferida.

### 2.5 Editar en vivo el proyecto desde el plugin

**Opciones para que el VST hable con el script de FL:**

| Opción | Cómo | Veredicto |
|---|---|---|
| **A. El propio VST abre los puertos loopMIDI** (`juce::MidiOutput::openDevice("FLStudioMCP RX")`, `juce::MidiInput::openDevice("FLStudioMCP TX", callback)`) y habla SysEx con el script | Es lo que hace `flbridge.ps1`, que funciona [V-kit], pero desde el plugin. Sin procesos extra | **Elegida** [S: funcionamiento dentro del proceso de FL, prueba P-01] |
| B. La salida MIDI del plugin (puerto de salida del wrapper) llega al script de dispositivo | La salida MIDI de un plugin va a canales o plugins con ese número de puerto, no a los scripts de dispositivo | [S negativo]; descartada |
| C. Proceso ayudante (helper .exe) que hace de cliente | Útil sin plugin cargado. Lo cubre el **Standalone** de Rhythm AI con la misma capa FL Link | Sí, como modo "conector sin plugin" |

**Puertos:**
- **loopMIDI** (el kit lo usa) [V-kit].
- Alternativa sin programas de terceros: **endpoints loopback de Windows MIDI Services**. Son multicliente y visibles para apps MIDI 1.0, pero el despliegue en Windows 11 va "por fases" y la app de ajustes se instala aparte [V: blog de Windows, 17 feb 2026].
- **FL en Windows no crea puertos virtuales propios.** No se encontró ninguna mención en el changelog 25-26 [V: What's New]. flstudio-mcp crea puertos virtuales solo en macOS/Linux [C].
- La capa FL Link debe buscar los puertos por nombre y aceptar cualquiera de las dos fuentes.

**Protocolo SysEx v2** (compatible con el kit: mismo encabezado `F0 7D 43 42`, mismos verbos):
- Petición: `F0 7D 43 42 <cliente> <id> <texto> F7`. El **byte de cliente** evita que dos clientes (plugin, ps1, otra instancia) confundan respuestas. Los ids ya no chocan entre clientes.
- Respuesta: `... <cliente> <id> 'O'|'E'|'P' <texto> F7`. Un script v1 (sin byte de cliente) se detecta con el verbo `version` y se habla v1.
- **Datos grandes, por archivo:**
  - Ida: el plugin escribe `%APPDATA%\RhythmAI\fl\req-<id>.json` y manda `run req-<id>`. El script lo lee con `open()` [V-kit: los scripts de dispositivo leen archivos con `exec(open(...))`].
  - Vuelta: el script escribe `resp-<id>.json` si la respuesta pasa de 8 KB [S: escritura desde el script de dispositivo, prueba P-02]. Si no puede, se sigue troceando a 60 000 caracteres [V-kit].
- **Lista blanca de verbos** (`fl.mixer.set`, `fl.steps.write`, `fl.pattern.prepare`...) implementados en el script. `eval` solo existe si Pablo lo activa en Ajustes ("Modo experto"), porque cualquier programa local que llegue al MCP podría ejecutar Python en FL.

**Riesgos y su solución:**

| Riesgo | Solución |
|---|---|
| **Bloqueo mortal de hilos**: el script de FL corre en el hilo principal de FL, que es el mismo hilo de mensajes de JUCE de la UI del plugin y del `McpServer` (hoy atiende "en el hilo de mensajes", `McpServer.h`) | FL Link **asíncrono**: cola en un hilo propio, respuestas por callback y `MessageManager::callAsync`. Las herramientas MCP `fl_*` se atienden en el hilo del servidor esperando un *future*, nunca en el de mensajes. **Prohibido esperar a FL en el hilo de mensajes** |
| Bucle de SysEx (la respuesta vuelve a entrar) | Script: ignorar 'O'/'E'/'P' (ya lo hace) [V-kit]. Instalador/asistente: comprobar que la salida `FLStudioMCP RX` de FL no está en el mismo puerto (10/11) [V-kit] |
| SysEx de más de ~64 KB atasca el puerto | Troceo a 60 000 caracteres [V-kit] + archivos para lo grande |
| `getParamValueString` en bucle cuelga FL | No se ofrecen lecturas masivas de nombres de parámetros. Caché por plugin (nombre → lista de parámetros) leída una vez, con pausas, y guardada en disco |
| Diálogos modales (sample perdido, bienvenida) | `safeToEdit()` antes de escribir; error "FL ocupado: cierra el diálogo". Nada de bucles de reintento |
| Escritura que FL ignora | Releer tras escribir ("verified writes", como flstudio-mcp) [C] |
| FL < 26.1.7 | Avisar con `general.getVersion()`: congelaciones con SysEx [V] |
| Varias instancias de Rhythm AI | Solo la **primaria** (puerto 37645) abre los puertos MIDI. Las demás le reenvían las órdenes por el MCP local (el reenvío entre instancias ya existe en `McpServer::forward`) |
| Puerto ocupado (otro programa con WinMM exclusivo) | Mensaje claro. Con Windows MIDI Services los puertos son multicliente [V] |

**Qué se puede editar en vivo** (todo por bridge, ya probado en el kit [V-kit]):
- Mixer: volumen, pan, mute, solo, nombres, colores, rutas y envíos, EQ del mixer (35), mezcla de slot (37), activar o desactivar slots por evento REC.
- Canales: volumen, pan, nombre, insert de salida, swing por canal (42).
- Parámetros de plugins ya cargados: `plugins.setParamValue`, con las tablas de mapeo dB del kit.
- Tempo `setCurrentTempo` (38), compás (38), transporte, guardar (`FPT_Save`, solo con OK de Pablo).

### 2.6 Skill, conector MCP o los dos

**Propuesta: los dos, con un solo servidor.**

- **El plugin es el único servidor MCP** (`http://127.0.0.1:37645/mcp`; ya existe, 18 herramientas). Lleva dos familias de herramientas:
  - Generación: las 18 actuales + las nuevas del Motor: `explicar_variacion`, `tabla_de_estilo`, `variar_desde`, `trocear`.
  - FL: `fl_estado`, `fl_mixer`, `fl_canales`, `fl_patrones`, `fl_parametro_plugin`, `fl_tempo_transporte`, `fl_medir` (picos), **`enviar_a_fl`** (pista→canal, modo), **`traer_de_fl`**, `fl_guardar` (requiere `confirmar`), `fl_experto_eval` (solo si está activado).
  - Todas pasan por FL Link. Ya no hay que llamar a `flbridge.ps1` desde Claude.
- **El Standalone** de Rhythm AI levanta el mismo servidor con FL Link cuando no hay ningún plugin en FL (modo "conector").
- **Protocolo MCP**:
  - Hoy responde `2025-06-18` en `initialize` (`McpServer.cpp`).
  - La especificación vigente es **2026-07-28**: sin sesiones ni `initialize`, con cabeceras `MCP-Protocol-Version`/`Mcp-Method`/`Mcp-Name` obligatorias [V: modelcontextprotocol.io].
  - Plan: soportar las dos eras, la de `initialize` y la de 2026-07-28 (detectando por cabecera), y mantener la validación de `Origin` (ya rechaza peticiones con Origin) y la escucha solo en 127.0.0.1 (ya lo hace).
- **Claude Desktop**: se mantiene el puente stdio→HTTP en PowerShell que instala "Conectar con Claude". **Claude Code**: `claude mcp add --transport http` (ya existe).
- **Skill `fl-studio-claude` v2** (texto):
  - Qué ruta usar para cada cosa: tabla del §3.
  - Reglas de seguridad: copia antes de editar, guardar solo con OK, no tocar "mezcla".
  - Que primero use las herramientas MCP de Rhythm AI y, si no hay plugin ni Standalone, `flbridge.ps1`.
  - Tablas de mapeo dB; el flujo render → medir → ajustar; Windows-MCP para lo que no tiene API.
  - Se distribuye con el instalador en `Documentos\Rhythm AI\skill\` para que Pablo la añada a Claude.

**Instalador (Inno Setup)**: lo que hay que añadir a `installer/RhythmAI.iss`:

| Qué | Dónde | Notas |
|---|---|---|
| Script de dispositivo "Claude Bridge" **v2** (superconjunto del de Pablo: mismos puertos y verbos) | `{userdocs}\Image-Line\FL Studio\Settings\Hardware\Claude Bridge\device_ClaudeBridge.py` | Pablo tiene **tres copias** (C:\…\Documents, D:\Documents, D:\OneDrive\Documentos) [V-kit]. Hay que detectar la carpeta que usa FL. Propuesta: el instalador pregunta y ofrece las que encuentra; [S] la ruta real puede estar en el registro de FL (prueba P-10). Guardar copia `.bak` de la versión anterior |
| `.pyscript`: "Rhythm AI - Aplicar" (lo reescribe el plugin), "Rhythm AI - Enviar al plugin" (exporta) | `…\Settings\Piano roll scripts\Rhythm AI\` | La subcarpeta crea una categoría en el menú [V: manual] |
| Efecto compañero "Rhythm AI Oído.vst3" | `{commoncf64}\VST3\` | Fase 3 |
| loopMIDI | **No se incluye** (licencia de terceros) | El instalador detecta si están los puertos `FLStudioMCP RX/TX` (o loopback de Windows MIDI Services) y si no, abre la guía en el asistente del plugin |
| Ajustes MIDI de FL (puerto 10/11) | **No se tocan** desde el instalador | Las claves están en `HKCU\Software\Image-Line\FL Studio 26\Devices\…` y solo pueden tocarse con FL cerrado [V-kit]. Las hace el asistente "Conectar con FL", paso a paso y con comprobación (`ping`) |
| Skill `fl-studio-claude` v2 | `{userdocs}\Rhythm AI\skill\` | — |

**Qué queda al 100 % y qué no:**

| Al 100 % (sin GUI) | Casi (un clic por sesión) | No hay API → `.flp` offline o Windows-MCP |
|---|---|---|
| Mixer, canales, rutas, slots on/off, parámetros de plugins cargados, tempo, compás, transporte, guardar, patterns (crear, nombrar, longitud, clonar, vaciar), pasos de batería en 1/16 en los dos sentidos, picos, estado | Notas en el piano roll (armar el script una vez; después, Ctrl+Alt+Y automático); exportar notas del piano roll | Cargar o quitar plugins y presets; crear clips de automatización (los puntos, por script después); colocar o mover clips en la playlist; entrada SIDECHAIN de plugins de terceros; cambiar el sample de un canal; render (CLI con FL cerrado); borrar patterns |

### 2.7 Arquitectura interna recomendada (resumen; detalle en §4)

Módulos:
- `engine` (Motor): librería sin UI.
- `model`: ValueTree + UndoManager.
- `fllink`: bridge, pyscript, step sequencer, `.flp`.
- `mcp`: servidor y herramientas.
- `audio`: preview, samples, VST3 alojado, análisis.
- `ui`.
- `io`: presets, .mid, migración.

**Modo degradado sin bridge.** Todo lo de generar, escuchar, guardar .mid, arrastrar, presets y MCP de generación funciona igual. La UI enseña "Enviar a FL" solo con arrastrar, como dice la maqueta: "Sin bridge, solo sale arrastrar".

---

## 3. Tabla de capacidades

| # | Capacidad | Cómo | Estado | Fuente |
|---|---|---|---|---|
| 1 | Leer o escribir notas de un pattern desde script de dispositivo | No existe | V (no se puede) | Manual MIDI scripting; flstudio-mcp limits.md |
| 2 | Escribir pasos de batería en cualquier pattern | `jumpToPattern` + `setGridBit` + `setStepParameterByIndex(…, patNum…)` | V (funciones); S (escalas) | Manual MIDI scripting |
| 3 | Leer pasos de batería | `getGridBit`, `getStepParam` | V; S (pattern no activo) | Manual |
| 4 | Clonar, vaciar y alargar patterns | `clonePattern(i,dest)` 26.1.1, `clearPattern` 26.1.3, `setPatternLength` 26.1 | V | What's New 26.1.x; manual |
| 5 | Abrir el piano roll de un canal concreto | `ui.openEventEditor(getRecEventId(ch)+REC_Chan_PianoRoll, EE_PR)` | V | Manual (ejemplo literal) |
| 6 | Escribir, leer y borrar notas en el piano roll abierto | `.pyscript` `flpianoroll.score` | V | Manual Piano roll scripting |
| 7 | Relanzar el último script | Ctrl+Alt+Y | V | Manual Piano roll menu |
| 8 | Lanzar un pyscript por API | No existe; un clic manual por sesión | V | Manual; flstudio-mcp NOTE_BRIDGE_SETUP |
| 9 | Pulsar Ctrl+Alt+Y desde el plugin (SendInput en el proceso de FL) | Win32 `SetForegroundWindow` + `SendInput` | S | Prueba P-04 |
| 10 | Pyscript lee o escribe JSON | Ruta relativa junto al script; la absoluta falla | C (macOS) / S (Windows) | flcli setup-macos §8; flstudio-mcp (contrario) |
| 11 | Exportar el piano roll a .mid | Shift+Ctrl+M | V | Manual Piano roll menu |
| 12 | Leer notas del .flp guardado | `FlpReader` (ya existe) | V (código y pruebas v1) | Repo `FlpReader.*` |
| 13 | Escribir notas o playlist en .flp offline | Copia nueva, FL cerrado | V-kit (arrangements); S (notas) | fl-studio-bridge.md |
| 14 | Grabar MIDI de loopMIDI en el pattern del canal | `record` + `start`; diálogo de grabación la primera vez | C | flcli setup-macos §7A |
| 15 | Grabar la salida MIDI interna de un VST | No fiable | C (negativo) | Foros de Scaler e Image-Line |
| 16 | Picos y actividad del mixer | `getTrackPeaks(t,2)` (antes del fader) | V-kit | fl-studio-bridge.md |
| 17 | Audio de una pista del mixer en el VST de canal | Entradas por desplazamiento de pista | S (manual contradictorio) | Manual Wrapper; What's New 26.2 |
| 18 | Audio en efecto compañero | Slot de efecto | V | Manual Wrapper (automapeo en slots) |
| 19 | Editar mixer, canales, parámetros, tempo, transporte | Bridge | V-kit / V | Kit; manual (setCurrentTempo 38) |
| 20 | Cargar plugins o presets, crear automatizaciones, mover clips | No hay API | V | Kit; flstudio-mcp limits |
| 21 | Puertos virtuales propios de FL en Windows | No | V (no aparece en 25-26) | What's New |
| 22 | Loopback sin loopMIDI | Windows MIDI Services (despliegue por fases) | V (anuncio) / S (en el PC de Pablo) | Blog de Windows, feb 2026 |
| 23 | El VST abre puertos MIDI del sistema | `juce::MidiOutput/MidiInput` | S (en FL) | Prueba P-01 |
| 24 | Script de dispositivo lee archivos | `open()` absoluto en `eval exec(open(...))` | V-kit | SKILL.md del kit |
| 25 | MCP 2026-07-28 sin sesiones | Cabeceras obligatorias, POST único | V | modelcontextprotocol.io |
| 26 | Congelaciones por SysEx en FL < 26.1.7 | Pedir ≥ 26.1.7 | V | What's New 26.1.4/26.1.7 |

---

## 4. Arquitectura del nuevo plugin

### 4.1 Diagrama

```
                         ┌──────────────── Claude Desktop / Claude Code ───────────────┐
                         │  (puente stdio→HTTP en PowerShell)   │   claude mcp add http │
                         └───────────────┬─────────────────────────────────────────────┘
                                         │ HTTP JSON-RPC 127.0.0.1:37645-37652/mcp
┌────────────────────────── Rhythm AI 2.0 (VST3 en FL, o Standalone) ──────────────────────────┐
│                                                                                               │
│  ┌──────────── UI (hilo de mensajes) ────────────┐      ┌──────── mcp (hilo servidor) ───────┐ │
│  │ Modo fácil / avanzado · Enviar a FL · Traer   │      │ tools/list, tools/call             │ │
│  │ Proyecto FL (mixer en vivo) · Ajustes         │      │ generación → model/engine          │ │
│  └──────┬───────────────────────▲────────────────┘      │ fl_* → FlLink (espera future)      │ │
│         │ acciones (Commands)   │ listeners ValueTree   └──────┬─────────────────▲───────────┘ │
│  ┌──────▼───────────────────────┴───────────────────────────────▼─────────────────┴────────┐  │
│  │ model: ValueTree "RhythmAI" + UndoManager (ajustes, variaciones, mapa pista→canal,      │  │
│  │        historial de envíos, estado FL en caché)  ── serializa a .rhythmai v2 / estado VST│  │
│  └──────┬──────────────────────────────▲─────────────────────────────────┬─────────────────┘  │
│         │ Request                      │ Variation/Clip                   │ Clip + SendOp      │
│  ┌──────▼───────────────┐   ┌──────────┴───────────┐        ┌────────────▼──────────────────┐ │
│  │ engine (Motor)       │   │ worker pool          │        │ fllink (hilo propio, cola)    │ │
│  │ generate/compose/    │◄──│ (generar 32→8,       │        │ ├ Transport: loopMIDI / WMS   │ │
│  │ slice/importEdited   │   │  Basic Pitch, Ollama)│        │ ├ Protocol SysEx v2 + archivos│ │
│  └──────────────────────┘   └──────────────────────┘        │ ├ Writers: Steps · PyScript   │ │
│                                                             │ │   · FlpOffline · Record      │ │
│  ┌──────── audio (hilo de audio, sin bloqueos) ─────────┐   │ ├ Readers: Steps · PyExport   │ │
│  │ preview interno/samples/VST3 alojado · MIDI out canal│   │ │   · MidWatch · FlpReader     │ │
│  │ entrada sidechain → analizador (FIFO lock-free)       │   │ └ Health: ping, versión, busy │ │
│  └───────────────────────────────────────────────────────┘   └───────┬──────────▲───────────┘ │
└──────────────────────────────────────────────────────────────────────┼──────────┼─────────────┘
          ▲ características (memoria compartida/127.0.0.1)              │ SysEx    │ SysEx / JSON
┌─────────┴──────────────┐                              "FLStudioMCP RX" │          │ "FLStudioMCP TX"
│ Rhythm AI Oído (VST3   │                                    ┌──────────▼──────────┴──────────┐
│ efecto en un insert)   │                                    │ FL Studio 2026 (≥ 26.1.7)      │
└────────────────────────┘                                    │ device_ClaudeBridge.py v2      │
                                                              │  (hilo principal de FL)        │
     Ctrl+Alt+Y (SendInput) ─────────────────────────────────►│ Piano roll: RhythmAI_Aplicar   │
     Settings\Piano roll scripts\Rhythm AI\*.pyscript ◄──────►│  .pyscript / _Enviar.pyscript  │
                                                              └────────────────────────────────┘
   Sin FL abierto: FlpOffline (copia .flp) · CLI render (skill) · Windows-MCP (GUI)
```

### 4.2 Módulos y responsabilidades

| Módulo | Qué es | Hilos | Depende de |
|---|---|---|---|
| `engine` | Librería del Motor (motor.md §8): `generate`, `compose`, `slice`, `importEdited`, `explain`, `styleTable` | Llamado desde workers; puro y sin estado global | nada |
| `model` | Un `juce::ValueTree` raíz + `juce::UndoManager`. Fuente única de verdad para la UI y el MCP. Las acciones son *transacciones* con nombre ("Enviar 6 pistas a FL") | Solo se modifica en el hilo de mensajes | engine (tipos) |
| `fllink` | Conexión con FL: transporte MIDI, protocolo v2, verbos tipados, escritores y lectores, salud | Hilo propio + callbacks MIDI de JUCE. Publica resultados con `callAsync`. **Nunca bloquea el hilo de mensajes** | model (lee el mapa), engine (Clip) |
| `mcp` | Servidor HTTP (ya existe) + registro de herramientas generado desde una tabla (no 3 cadenas JSON a mano como hoy en `McpServer.cpp`) | Hilo del servidor. Las herramientas de modelo saltan al hilo de mensajes con `callAsync` + espera con timeout. Las `fl_*` esperan el future de FL Link en el hilo del servidor | model, fllink |
| `audio` | Preview, samples, VST3 alojado, MIDI a canal FL, entrada sidechain + analizador | Hilo de audio sin locks (FIFO) | model (instantánea atómica de la variación) |
| `analysis` | Onsets, kick, croma y tonalidad, RMS por bandas (de sidechain o de Oído) | Hilo propio | audio (FIFO) |
| `io` | `.rhythmai` v1→v2, estado del VST, .mid, .flp (lector actual + escritor nuevo) | Workers | model |
| `ui` | Diseño 2.0 | Hilo de mensajes | model (listeners), comandos |

### 4.3 Formato de proyecto y compatibilidad

- **Estado del VST y presets** en JSON (como ahora: `getStateInformation` escribe JSON), con `"formato": 2` y secciones:
  - `ajustes`, `pistas`, `variaciones` (formato `Variation` del motor, con `semilla`, `traza` y `origen`), `seleccion`, `sonidos`.
  - `fl`: mapa pista→canal (por **nombre y GUID del canal**: índice + nombre, porque el índice cambia al mover canales), pattern destino, modo por defecto, opción de copia de seguridad.
  - `envios`: historial con el hash del clip enviado, para que "Traer" sepa qué cambió.
- **Lectura de v1**: `settings.fromVar` actual + `Variation::fromVar`. Se migra a v2 al guardar, y nunca se sobrescribe un `.rhythmai` v1 sin `.bak`.
- **JSON MCP actual** (`enviar_variaciones`: pasos, cadenas "X...x...", notas `[paso, dur, nota, vel]`): **se mantiene tal cual** como formato de entrada ("Variación JSON v1"). El servidor lo convierte al Clip del motor. Las 18 herramientas mantienen nombre y argumentos. Los duplicados (motor.md §7.2) se aceptan como alias que avisan "obsoleto" durante la 2.x.
- **Unidades**: Clip en ticks a **96 por negra**. La capa FL convierte a `score.PPQ` y a pasos de 1/16. Nota 60 = C5 al estilo FL (ya es la convención del MCP).

### 4.4 Modo degradado (sin bridge)

| Estado de FL Link | Qué ve el usuario |
|---|---|
| Sin puertos (no hay loopMIDI ni WMS) | Punto gris "FL: no conectado". Enviar = arrastrar y guardar .mid. Traer = cargar .mid o .flp. Asistente "Conectar con FL" |
| Puertos sí, sin respuesta del script | Punto ámbar: "Activa el script Claude Bridge en Opciones > MIDI (puerto 10)" |
| Script responde, `safeToEdit` = 0 | Ámbar: "FL tiene un diálogo abierto" |
| Todo bien, pyscript sin armar | Verde con aviso en "Enviar al piano roll": "Ejecuta una vez Tools > Scripting > Rhythm AI - Aplicar". La batería por pasos funciona sin esto |
| Standalone sin FL | Generación + MCP completos. `fl_*` responden "FL no abierto" |

---

## 5. Contratos con los demás departamentos

### 5.1 Con Motor (motor.md §8)
- Arquitectura **usa**: `toClips(Variation, pistas, 96)`, `compose(actual, nuevo, SendOp)`, `slice(...)`, `importEdited(Clip, origen?)`, `styleTable`, `explain`.
- Arquitectura **pide**:
  1. Internamente el motor usa 24 pasos por negra (decisiones.md, Motor). Arquitectura siempre llama a `toClips(..., ppqDestino = 96)`, que da **ticks a 96 por negra**, y después reescala a `score.PPQ` o a pasos de 1/16. Ver decisiones.md.
  2. `compose` debe poder ejecutarse **también dentro del `.pyscript`** en los modos detrás/delante, porque solo el script ve las notas actuales. Pido que la regla sea simple y esté escrita (redondeo a compás o frase, desplazamiento L): Arquitectura la replica en Python (≈ 30 líneas), y Calidad comprueba que el C++ y el Python dan lo mismo.
  3. `isStepGrid(Clip)`: dice si una pieza cabe en el step sequencer (1/16, una nota por paso, sin microtiempo), para elegir el camino.
  4. `origen.hash` estable del clip enviado.
- Arquitectura **ofrece** al Motor: `FlSnapshot` (tempo, compás, canales, patterns, picos) y `AnalysisFrame` (onsets, kick, croma, energía) para que el motor reaccione a la mezcla (p. ej. "seguir el kick real", tonalidad del proyecto).

### 5.2 Con Diseño (UI)
Datos que la UI recibe del `model` (ValueTree, con listeners):
- `fl.estado`: `desconectado | sin_script | ocupado | listo | listo_sin_pyscript`, más el texto de ayuda y la versión de FL.
- `fl.canales[]`: índice, nombre, tipo, insert, color, actividad. `fl.patterns[]`: id, nombre, longitud. `fl.mixer[]`: nombre, vol, pan, mute, picos (refresco 5 Hz solo con el panel visible).
- `fl.mapa`: pista → canal (+ "propuesto"/"confirmado"), pattern destino, modo por defecto.
- `envio.progreso`: pista actual, paso (preparar / escribir / comprobar), resultado por pista (✓, ✗ con motivo).

Acciones que la UI llama (comandos asíncronos con resultado):
- `enviar(pistas, modo, opciones)` y `traer(canal, pattern)`.
- `fl.set(param, valor)` (mixer, canal, tempo...), `fl.medir(on/off)`, `conectar_fl()` (asistente).

Requisitos de UX derivados de la técnica:
- Una **casilla "Copia del pattern antes de sustituir"** (activada por defecto).
- Un **aviso de un solo clic por sesión** para armar el pyscript.
- Que el **modo degradado sea visible** ("Sin bridge, solo sale arrastrar", ya en la maqueta).
- No poner controles de cosas que la API no hace (cargar plugins): como mucho, un enlace "Pídeselo a Claude (Windows-MCP)".

### 5.3 Con Calidad (pruebas que hacen falta)

**Pruebas automáticas** (CI, sin FL):
- Codificar y decodificar el protocolo SysEx v2 (troceo, ids, byte de cliente, rechazo de eco).
- Generador de `.pyscript`: sale Python válido (`python -I -m py_compile`) y el número de notas es exacto.
- Equivalencia `compose` C++ ↔ script Python en detrás y delante.
- Conversión Clip ↔ pasos 1/16 ↔ ticks `score.PPQ`.
- Lectura y escritura `.flp` (ida y vuelta en una copia).
- Migración `.rhythmai` v1→v2.
- Las 18 herramientas MCP siguen aceptando los JSON actuales.
- MCP: `initialize` (2025-x) y era 2026-07-28 (cabeceras), rechazo de `Origin`.
- **Prueba de no-bloqueo**: un falso FL que responde en el hilo de mensajes no debe colgar el plugin.

**Pruebas manuales en el PC de Pablo** (lista P, en orden):

| Id | Qué comprobar |
|---|---|
| P-01 | El VST abre `FLStudioMCP RX/TX` desde dentro de FL y `ping` responde (con y sin `flbridge.ps1` abierto a la vez) |
| P-02 | El script de dispositivo escribe un archivo en `%APPDATA%` |
| P-03 | **El `.pyscript` lee y escribe JSON con ruta relativa en Windows** (decide la vuelta melódica) |
| P-04 | Ctrl+Alt+Y enviado por el plugin relanza el script armado (FL en primer plano y en segundo plano) |
| P-05 | `openEventEditor(...REC_Chan_PianoRoll, EE_PR)` abre el piano roll del canal pedido en el pattern elegido |
| P-06 | Escalas de `setStepParameterByIndex` para velocity y pitch; escribir pasos en un pattern no activo |
| P-07 | Los 4 modos con 1 y con 6 pistas; deshacer de FL (Ctrl+Z) tras cada modo |
| P-08 | Sidechain al VST de canal (desplazamiento −N y absolute routing de 26.2) frente a "Oído" en un insert |
| P-09 | Grabación en tiempo real por loopMIDI (plan D): precisión de tiempo en 26.2 |
| P-10 | El instalador encuentra la carpeta de Settings correcta con las 3 copias de Pablo |
| P-11 | Diálogo modal abierto → la UI dice "FL ocupado" sin colgarse |
| P-12 | Dos instancias de Rhythm AI + `flbridge.ps1` a la vez, sin respuestas cruzadas |
| P-13 | Windows MIDI Services loopback en lugar de loopMIDI, si su Windows lo tiene |

---

## 6. Riesgos

| Riesgo | Prob. | Impacto | Mitigación |
|---|---|---|---|
| Deadlock por esperar a FL en el hilo de mensajes | Alta si no se diseña | FL colgado | FL Link asíncrono; prueba de no-bloqueo en CI |
| Pyscript sin E/S de archivos en Windows | Media | La vuelta melódica pierde la vía directa | `.pyscript` con datos dentro (ida); `.mid` Shift+Ctrl+M o `.flp` (vuelta) |
| Ctrl+Alt+Y no llega (foco, distribución de teclado) | Media | El envío melódico necesita un clic | `SendInput` con código de tecla virtual (no con carácter) [C: flstudio-mcp]; botón "Aplicar" de respaldo; aviso |
| El piano roll se queda en otro canal | Media | Se sustituyen las notas de otro canal | `openEventEditor` + comprobación del título antes de escribir; copia del pattern; nunca sustituir sin comprobar |
| Cambios de API entre versiones de FL | Media | Funciones que fallan | `general.getVersion()` + mapa de capacidades; pedir ≥ 26.1.7 |
| `eval` expuesto por MCP en localhost | Baja | Ejecutar código en FL | Lista blanca; `eval` solo en "Modo experto"; `Origin` + 127.0.0.1 |
| Choque con otros MCP de FL que usan `FLStudioMCP RX/TX` | Baja | Respuestas cruzadas | Byte de cliente en v2; documentarlo |
| Sidechain en instrumento no funciona en FL | Media | Sin audio en vivo | Efecto "Oído" (plan B) |
| loopMIDI no disponible o licencia | Baja | Sin bridge | WMS loopback; modo degradado |
| Tres copias del script en el PC de Pablo | Alta | FL carga una vieja | Instalador que detecta y actualiza todas, con `.bak` |

---

## 7. Plan por fases (Arquitectura)

| Fase | Contenido | Hecho cuando |
|---|---|---|
| **0. Pruebas de concepto** (1 semana, en el PC de Pablo, con permiso) | P-01, P-03, P-04, P-05, P-06 con un plugin de prueba mínimo y el script v2 | Se sabe qué caminos funcionan; se actualiza la tabla §3 (S → V) |
| **1. Base** (2 semanas) | `model` ValueTree/UndoManager; `mcp` con registro por tabla y soporte de las dos eras; migración `.rhythmai` v2; FL Link (transporte, protocolo v2, salud) en modo solo lectura (`fl_estado`, panel Proyecto) | Pruebas de CI en verde; el plugin ve FL sin escribir |
| **2. Envío** (2-3 semanas, con Motor fase 2-3) | Batería por pasos (4 modos); `.pyscript` generado + Ctrl+Alt+Y; mapa pista→canal; copia del pattern; herramientas `enviar_a_fl`, `fl_mixer`, `fl_parametro_plugin`, `fl_tempo_transporte` | P-07 en verde con 6 pistas |
| **3. Vuelta y mixer** (2 semanas) | `traer_de_fl` (pasos, pyscript de exportar o `.mid`/`.flp`); picos en vivo; "Oído" o sidechain; `AnalysisFrame` para el motor | Ida y vuelta sin perder ajustes (motor.md §6.5); P-08 |
| **4. Instalador y skill** (1 semana) | Inno Setup con script v2, pyscripts, Oído, skill v2, comprobación de puertos; asistente "Conectar con FL" | Instalación limpia en el PC de Pablo; P-10 |
| **5. Plan B offline** (opcional) | Escritor `.flp` para notas y playlist en copia; trozos colocados en la playlist | Abre en FL y suena igual |

---

## 8. Fuentes

- Manual oficial "MIDI Scripting" (funciones y versiones de API, ejemplo de `openEventEditor`): https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/midi_scripting.htm
- Manual "Piano roll scripting API": https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll_scripting_api.htm
- Manual "Piano roll menu" (Run last script again Ctrl+Alt+Y; Export as MIDI file Shift+Ctrl+M): https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll_menu.htm
- Manual "Wrapper" (entradas por desplazamiento de pista; automapeo solo en slots): https://www.image-line.com/support/flstudio_online_manual/html/plugins/wrapper.htm
- What's New / changelog FL 25.2-26.2.1 (API nueva, arreglos de SysEx, absolute routing): https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/WhatsNew.htm
- Stubs de la API (IL-Group, sin mantener desde mayo 2026): https://github.com/IL-Group/FL-Studio-API-Stubs
- flstudio-mcp (rosasynthesiz) v2.0.0, `note-bridge.md`, `limits.md`, `NOTE_BRIDGE_SETUP.md`: https://github.com/rosasynthesiz/flstudio-mcp
- flcli (s4k10503), `docs/setup-macos.md` §7-8, `flcli_export.pyscript`: https://github.com/s4k10503/flcli
- calvinw/fl-studio-mcp (JSON + Ctrl+Alt+Y): https://github.com/calvinw/fl-studio-mcp
- Windows MIDI Services (loopback, multicliente, despliegue por fases): https://blogs.windows.com/windowsexperience/2026/02/17/making-music-with-MIDI-just-got-a-real-boost-in-windows-11/
- MCP Streamable HTTP 2026-07-28: https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/streamable-http.md
- Foros sobre grabar la salida MIDI de un VST en FL: https://forum.scalermusic.com/t/melodies-made-with-scale-lock-not-compensating-for-the-correct-notes-in-piano-roll/1092/4 ; https://forum.image-line.com/viewtopic.php?p=2044319
- Kit de Pablo: `fl-studio-bridge.md`, `SKILL.md`, `device_ClaudeBridge.py`, `flbridge.ps1`, `CAPACIDADES_FL_CLAUDE.html`.
