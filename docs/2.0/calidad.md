# Calidad (QA): Rhythm AI 2.0, informe del departamento de Calidad

Fecha: 10 dic 2026 · Código revisado: v1.0.51 (el repositorio, commit 673b524) · Todo se compiló y ejecutó en `/tmp/qa-build` (copia). **No se ha tocado el repositorio ni el PC de Pablo.**

---

## 0. Resumen en 12 puntos

1. **Las pruebas actuales pasan.** `RhythmAITests` compila en Linux (GCC 13, JUCE 8.0.4) y da **TODO OK en 2,3 s**: 594 variaciones, 564 combinaciones de opciones, **1.355 ajustes comprobados y 0 sin efecto**, y 18 herramientas MCP en la lista.
2. **Fallo grave encontrado, no lo cubre ninguna prueba.** En `getStateInformation` hay un puntero que apunta a memoria ya liberada (`PluginProcessor.cpp:1900`). Con el código de v1.0.51, **pluginval revienta al abrir el VST3** (fallo de segmentación en "Open plugin (cold)", porque el host pide el estado). Con el arreglo de una línea, **pluginval nivel 10 pasa entero** (SUCCESS). En Windows puede ir bien "por suerte", pero es comportamiento indefinido justo en la función que FL llama al guardar el proyecto.
3. **Servidor MCP: 34 de 38 comprobaciones OK.** Las 18 herramientas responden bien por HTTP JSON-RPC (todas en menos de 0,03 s). Fallos menores: borrar preset da un mensaje engañoso, la versión de protocolo se devuelve tal cual llega, los lotes JSON-RPC se pierden en silencio y los valores no válidos se aceptan con un simple aviso.
4. **Puente de Claude (petición pendiente): funciona.** Se crea al generar con descripción, aparece en el estado, se entrega una vez y luego queda vacía.
5. **Salida MIDI a canal de FL: funciona** en un host simulado. Bajo, kick y kit completo salen solo por el canal 1, sin notas colgadas, y al parar se mandan los cortes de nota.
6. **Presets `.rhythmai` y lectura `.flp` sintética: funcionan** (guardar, listar, cargar; tempo 140, 2 canales, partes y variaciones de melodía desde el `.flp`).
7. **Las 8 variaciones difieren siempre:** 360 tandas de 8 (22 géneros × emociones × Variar), ninguna con dos variaciones iguales. Sí se repiten mucho por pista: platillo, riser y open hat (casi fijos), pad (5,2 de 8 distintas) y synth (6,0).
8. **CSV de ajustes generado:** `calidad-ajustes.csv` (96.258 filas) y la vista corta `calidad-ajustes-resumen.csv` (238 filas: género × pista).
9. **La mayor parte del "valor real" no es un valor.** Figura, puntillo, tresillos, agrupación y posición valen "Según género" en los 22 géneros: el carácter rítmico está escrito en el código de los generadores, no en una tabla. Densidad (50 %), octava (0), voicing (tríada), voces del pad (3) y registro del lead (Medio) son iguales en todos los géneros.
10. **El género pesa menos de lo que parece.** Con la misma semilla:
    - el bajo de Techno, Melodic, Acid y Hardstyle tiene exactamente el mismo ritmo;
    - el lead "Melódico" es idéntico en 7 géneros;
    - el pad es idéntico en 14;
    - el kick es idéntico en 10;
    - la progresión automática es idéntica en todos (no depende del género, es puro azar).
11. **La emoción cambia** movimiento y estilo, dinámica, humanizar, densidad y acordes. **No cambia** tempo, escala, swing, octava, voicing ni figura o agrupación.
12. **Puente del kit (FL):** el protocolo está bien pensado (troceo, guarda contra eco), pero tiene 4 riesgos:
    - `eval` da Python completo (con `open`) a cualquier programa que escriba en el puerto loopMIDI;
    - las tildes y la ñ no se pueden enviar;
    - hay un solo hueco de "pendiente" para todas las respuestas troceadas;
    - las respuestas tardías se mezclan con las siguientes.

---

## 1. Skills buscadas con find-skills

Búsquedas con `npx skills find`: pluginval, juce, vst plugin testing, midi, mcp inspector, mcp testing, audio plugin, qa automation.

| Skill | Descargas | Para qué |
|---|---|---|
| `iplug3/audio-plugin-dev-skills@validate-pluginval` | 17 | Validar plugins con pluginval (reciente, poco usada) |
| `6sryusk/tatsunari-sounds@pluginval-debug` | 1 | Depurar fallos de pluginval |
| `danielraffel/juce-agent-toolkit@juce-build-release` | 43 | Compilar y publicar JUCE |
| `shortwavlabs/agent-skills@juce-plugin` | 163 | Desarrollo de plugins JUCE en general |
| `rolandzwaga/krate-audio@testing-guide` | 1 | Guía de pruebas de plugins |
| `mcpjam/inspector@mcp-inspector` | 130 | Inspector de servidores MCP |
| `posthog/ai-plugin@testing-mcp-tools-locally` | 61 | Probar herramientas MCP en local |
| `omer-metin/skills-for-antigravity@mcp-testing` | 18 | Pruebas MCP |
| `tubone24/midi-agent-skill@midi-generation` | 81 | Generar MIDI |
| `fikyanggra/skills@qa-automation` / `testomatio/skills@qa-automation-test-consolidation` | 110 / 127 | QA genérico |

**Elegidas:**
- **`validate-pluginval`** (iplug3): la más interesante aunque tenga pocas descargas, porque es justo lo que faltaba en la CI. Apliqué su método a mano: `pluginval --strictness-level 10 --skip-gui-tests --validate-in-process`. Con él salió el fallo grave del punto 0.2.
- **`mcp-inspector`** (mcpjam): la más robusta para MCP. Repliqué sus comprobaciones (initialize, tools/list, tools/call, errores) con un cliente propio de Python, `scripts/mcp_qa.py`, para no instalar nada.

No instalé ninguna skill (fase de solo informe).

---

## 2. Pruebas existentes (tarea 1)

**Compilación:**
- Dependencias instaladas con apt: libxrandr, libxinerama, libxcursor, libfontconfig1, libcurl4-openssl, libasound2, libxcomposite, libxext y libgl1-mesa (versiones -dev).
- `cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DRHYTHMAI_BUILD_TESTS=ON`: configura en 56 s (descarga JUCE 8.0.4 y ONNX Runtime 1.22).
- `RhythmAITests`: 26 objetos, **compila sin errores**, con 4 avisos (`-Wnonnull` en stl_algobase y `-Wunused-result` en `AudioToMidi.cpp:673-674`).
- Standalone y VST3 también compilan.

**Ejecución:** `RhythmAITests /tmp/qa-build/out` termina con código 0 y **TODO OK** en 2,3 s.

| Bloque de la prueba | Resultado |
|---|---|
| Variaciones por reglas (todos los estilos × escalas × 3 opciones, más densidad y swing en vivo) | 594 OK |
| Opciones rítmicas y extras (cada valor) | 564 combinaciones OK |
| Originalidad | 1.584 pistas, 18.598 frases. **3 frases de pluck repetidas entre "proyectos"** (Boom Bap ↔ Lo-fi, Progressive ↔ Lo-fi): solo se informa, no falla |
| Sondeo "cada ajuste hace algo" (§19) | **1.355 comprobados, 0 sin efecto** (8 excepciones documentadas en `tests/TestMain.cpp`) |
| MCP: 18 herramientas, esquema y "instancia" | OK |
| `.flp` sintético (tempo, ppq, canales, notas) | OK |

**Lo que las pruebas NO cubren** (por eso no vieron el fallo grave):
- El objetivo `RhythmAITests` no incluye `PluginProcessor.cpp`, `ProcessorMcp.cpp`, `ClaudeBridge.cpp` ni `HostedPlugins.cpp`. Es decir, nada del plugin "de verdad": estado, salida MIDI, herramientas MCP con el procesador, presets.
- La CI de Windows (`.github/workflows/build-windows.yml`) ejecuta `RhythmAITests`, pero **no pluginval**.

---

## 3. Fallos encontrados (con archivo:línea)

| # | Gravedad | Dónde | Qué pasa | Prueba |
|---|---|---|---|---|
| F1 | **Alta** | `Source/PluginProcessor.cpp:1900` | `if (auto* snd = soundsToVar().getDynamicObject())`: el `var` temporal se destruye antes del cuerpo del `if`, así que `snd` apunta a memoria liberada y se recorre igualmente. `getStateInformation` es lo que FL llama al guardar el proyecto, al hacer autoguardado y al abrir el plugin | pluginval en v1.0.51: segfault (traza: `NamedValueSet::set` ← `getStateInformation` ← `JuceVST3Component::getState` ← `VST3PluginInstance::initialise`). Con `const auto soundsVar = soundsToVar(); if (auto* snd = soundsVar.getDynamicObject())`, pluginval nivel 10 da **SUCCESS** en los 21 grupos y el estado se guarda y recarga idéntico (17.695 bytes) |
| F2 | Media | `Source/ProcessorMcp.cpp:693-695` | `presets borrar` usa `moveToTrash()`. Si falla, dice "no encuentro el preset" aunque el archivo exista | Visto en Linux (sin papelera). En Windows debería ir, pero el mensaje engaña |
| F3 | Baja | `Source/McpServer.cpp:360` | `initialize` devuelve cualquier `protocolVersion` que le pidan (p. ej. "1999-01-01"). Según la especificación, el servidor debe contestar con una versión que soporte | verificado (especificación MCP, ciclo de vida) |
| F4 | Baja | `Source/McpServer.cpp:341,354` | Un lote JSON-RPC (array) se trata como notificación: responde 202 y no contesta nada. MCP 2025-06-18 quitó los lotes, así que debería responder error -32600 | verificado (changelog MCP 2025-06-18) |
| F5 | Baja | `Source/ProcessorMcp.cpp:408,432` | `ajustes_de_pista densidad 500` aplica el 100 %, pero el texto dice "densidad 500 %". Lo mismo con `octava 9` (aplica 2). `cambiar_ajustes bpm -5` pone 50 BPM con ok=true | Prueba MCP |
| F6 | Baja | `ajustes_de_pista` | Un valor no válido (`opcion_b "Valor inventado"`) devuelve ok=true e isError=false, con solo un aviso "valor no válido". Claude puede creer que se aplicó | Prueba MCP |
| F7 | Diseño | `Source/McpServer.cpp:266, 414, 233` | El servidor atiende **una conexión cada vez**. Una orden espera hasta 20 s al hilo de mensajes, y un reenvío a otra instancia hasta 25 s, con todo lo demás en cola. En 2.0, con FL Link, esto se agrava (ver arquitectura.md §2.5, "prohibido esperar en el hilo de mensajes") | Lectura de código |
| F8 | Diseño | Puente PowerShell para Claude Desktop (`McpServer.cpp:~495-505`) | Si el plugin responde 4xx (JSON roto, etc.), el puente hace `break` y no escribe ninguna respuesta. Claude Desktop se queda esperando ese id | Lectura de código |
| F9 | Datos | `Rhythm.cpp:261-266` + `isGabber` (`Rhythm.cpp:73`) | Newstyle no cuenta como "gabber" (no contiene "hardcore"), así que se queda con los extras de Hardstyle: lead "Pregunta y respuesta" y no recibe la quinta de los acordes que sí tienen Hardcore y Gabber. Puede ser intencionado, pero no está escrito en ningún sitio | CSV |
| F10 | Datos | `Arrange.cpp:150` (`noFills` en Groove) | En la parte por defecto (Groove) se anulan el "Redoble antes del cambio" del kick y el "Build-up" de snare y clap que el género hardcore pide (`Rhythm.cpp:245-247`) | CSV: origen "parte (Groove)" en 288 filas (lo confirma también Motor §3.4-B3) |

---

## 4. Estado de cada conector (tarea 2)

| Conector | Estado | Cómo se probó | Notas |
|---|---|---|---|
| **Servidor MCP** (HTTP 127.0.0.1:37645/mcp) | ✅ Funciona (34/38 comprobaciones) | Standalone en Xvfb, `scripts/mcp_qa.py` | initialize OK. `tools/list` = 18. Las 18 herramientas llamadas y validadas (24 llamadas en total). Rechaza Origin web (403), GET (405) y JSON roto (400/-32700); notificación = 202. Instancia inexistente, `.flp` inexistente e índice 999 dan error claro. Falla en F2, F3, F4 y F6 |
| **Puente de Claude** (petición pendiente) | ✅ Funciona | Standalone **sin `claude` en el PATH** (para no lanzar Claude Code de verdad) | `generar_en_plugin` con descripción crea la petición y `estado_rhythm_ai` la trae. `peticion_pendiente` la entrega una vez y la segunda llamada dice "No hay ninguna". Riesgos: la petición se pierde si Claude falla después de leerla, y hay un solo hueco (una generación nueva pisa la anterior). "hats rápidos" no se entendió por palabras clave. **Sin probar:** lanzar `claude -p` de verdad (ClaudeBridge.cpp) y Claude Desktop |
| **Salida MIDI a canal de FL** | ✅ Funciona en un host simulado | `probe/HostQA.cpp`: carga el procesador sin interfaz, genera Techno, pone "canal_fl" y procesa 4 compases | Bajo: 32 note-on y 31 note-off antes de parar, 1 canal (el 1), 8 notas distintas, como mucho 1 abierta. Kick: 16/16 en una sola nota. Kit: 78/78, 6 notas, sin riser. Al parar llegan 16 "all notes off". **Sin probar en FL** (puerto de salida del wrapper) |
| **Presets `.rhythmai`** | ✅ Guardar, listar y cargar · ⚠️ borrar (F2) | MCP `presets` | Se guardan en `Documentos/Rhythm AI/Presets` |
| **Lectura `.flp`** (sintético de las pruebas) | ✅ | MCP `leer_flp` y `variaciones_de_melodia` con `archivo` .flp | Tempo 140, versión 21.0.3, canales Bass y Lead, "Drop · Bass (3 notas)". **Sin probar con un .flp real de FL 2026** |
| **Guardar MIDIs** | ✅ | `guardar_midis formato ambas` | 2 archivos (separado + multipista) |
| **Estado del plugin** (lo que guarda FL) | ❌ en v1.0.51 (F1) · ✅ con el arreglo | pluginval y HostQA | — |
| **Bridge del kit** (FL ↔ PC por SysEx) | 🔎 Solo revisión estática (las reglas prohíben ejecutar el kit) | Ver §5 | — |

---

## 5. Revisión estática del bridge del kit

Archivos: `kit-bridge/1_bridge_FL/device_ClaudeBridge.py` (224 líneas) y `2_cliente_PC/flbridge.ps1` (173 líneas).

**Protocolo:**
- Petición: `F0 7D 43 42 <id 7 bits> <texto ASCII> F7`.
- Respuesta: `... <id> 'O'|'E'|'P' <texto> F7`. 'P' significa trozo parcial: el cliente pide "more" hasta que llega 'O'. Cada trozo tiene 60.000 caracteres (`CHUNK`, línea 218).
- Lo bueno:
  - ids de 7 bits;
  - la guarda contra eco ignora 'O', 'E' y 'P' (líneas 193-197);
  - texto no ASCII escapado como `\uXXXX` en la respuesta;
  - búfer de entrada de 4 MB en el cliente;
  - `multi`, `snapshot` y `dump` reducen viajes.

| # | Riesgo | Dónde | Efecto | Propuesta para 2.0 |
|---|---|---|---|---|
| B1 | **`eval` ejecuta Python arbitrario.** `eval(expr, dict(_MODULES))` mete `__builtins__` (`open`, `exec`, `__import__`) | .py:170-172 | Cualquier programa que escriba en el puerto "FLStudioMCP RX" ejecuta código dentro de FL: otra app MIDI, un script, o una web con Web MIDI y permiso de SysEx. La propia skill usa `eval "exec(open(...).read())"`, así que se puede leer y ejecutar cualquier archivo | Lista blanca de verbos tipados. `eval` solo con "Modo experto" (ya propuesto por Arquitectura, punto 6). Además: **token de sesión** en cada petición (aleatorio, escrito en un archivo de `%APPDATA%` que lee el script al iniciar) y `{"__builtins__": {}}` si se mantiene `eval` |
| B2 | `call` llama a **cualquier** función de cualquier módulo (`general`, `ui`, `transport`...), incluidas las destructivas | .py:173-180 | Sin confirmación: guardar encima, cerrar... | Lista de funciones permitidas y "peligrosas con confirmar" |
| B3 | Un solo hueco `_PENDING` para todas las respuestas troceadas. "more" no comprueba id ni cliente | .py:201-212, 219 | Dos clientes (plugin + ps1), o una orden nueva en mitad de un troceo, mezclan o pierden datos. "more" sin nada pendiente devuelve 'O' vacío sin avisar | Protocolo v2 con byte de cliente e id del troceo; "more <id>"; caducidad de lo pendiente |
| B4 | Respuestas tardías | ps1:126-141 (espera 3 s) | Si FL tarda más (un dump grande, un diálogo modal), el cliente se rinde, pero FL responde después y deja `_PENDING` lleno. El siguiente "more" de otra orden recibe datos viejos | Ids únicos por cliente; el cliente descarta ids que no esperaba; vaciar lo pendiente si el id cambia |
| B5 | **Tildes y ñ imposibles en la ida.** El cliente cambia todo carácter >0x7F por '?' (ps1:105) y el tokenizador del script solo entiende `\n` y `\t` (.py:59-61) | ps1:105, .py:51-75 | `setChannelName 0 "Bajo ñoño"` llega como "Bajo ?o?o". Afecta a Pablo (nombres en español) | Escapar `\uXXXX` en la ida y decodificarlo en el tokenizador (o usar el archivo JSON de ida de Arquitectura) |
| B6 | Decodificación ambigua en la vuelta: la regex del cliente cambia cualquier `\uXXXX` literal (p. ej. una ruta con `«`) y no entiende `\UXXXXXXXX` (emojis) | ps1:172, .py:38-41 | Raro, pero corrompe texto | Escapar también la barra invertida (`\\`) o mandar JSON |
| B7 | La guarda contra eco ignora toda petición cuyo primer byte sea 'O', 'E' o 'P' (p. ej. "PING" en mayúsculas o "Eval") | .py:196 | El cliente se queda sin respuesta (timeout) | En v2, el tipo de mensaje en su propio byte |
| B8 | El cliente abre y cierra los puertos MIDI en cada orden y en cada "more"; tiene un solo búfer de entrada y lo vuelve a añadir tras cada SysEx ajeno | ps1:109-145 | Lento con respuestas troceadas. Puede perder un SysEx que llegue entre "unprepare" y "add". Si `midiOutLongMsg` no termina en 1 s, se libera un búfer en uso | Abrir una vez por sesión (en el VST, FL Link) y usar 2-4 búferes en rotación |
| B9 | Sin límite de tiempo dentro de FL: `eval` o bucles largos (getParamValueString) bloquean el hilo principal de FL | .py:133-181 | Cuelgues conocidos (contexto: "bucles largos ... cuelgan FL") | Trabajo por tandas con un tope de elementos por orden |
| B10 | `_tokenize` acepta comillas sin cerrar; `int(tok,0)` rechaza "08" y lo convierte en 8.0 (float) | .py:51-95 | Argumentos sutiles mal tipados | Pruebas unitarias del tokenizador (en el plan) |
| B11 | Errores del cliente: si la excepción no tiene `InnerException`, imprime "ERROR: " vacío (ps1:171). El bucle 'P' no tiene tope | ps1:165-171 | Diagnóstico pobre | Mensaje completo y tope de trozos |

Supuestos sin verificar en FL (marcados por el kit como verificados en el PC de Pablo): la firma `getChannelVolume(i, False, True)` y `getTrackPeaks(i, 2)` = máximo L/R.

---

## 6. Variaciones y ajustes (tarea 3): CSV y resumen

### 6.1 Cómo se generó
- Programa de sondeo `qa-build/probe/Probe.cpp`, enlazado con el motor real (Song, Theory, Generator, Arrange, Tweaks, Rhythm, Melody, Mood, Description).
- Recorre los **22 géneros** (familias del desplegable, incluido "Libre"), y por cada uno: **"Según género" + todas sus emociones + "Al azar"**, con **Variar estilo No y Mucho** y parte Groove.
- En cada caso genera **las 8 variaciones como el plugin** (índice 0-7, misma secuencia de semillas, `Mood::plan` para "Al azar") y vuelca:
  - **ajustes efectivos** tras `Arrange::partSettings` + `Mood::resolve`: tempo, swing, emoción usada, acordes, escala; por pista melódica: densidad, octava, opción A/B, interruptor, las 12 de "Más" y los extras propios; por pieza de percusión: densidad, patrón, "Más" y extras;
  - **resultado medido**: notas o golpes, nota media, rango, velocity media, duración media, % fuera del tiempo, huella del ritmo y número de afinaciones del kick.
- `scripts/alertas.py` añade la columna `alerta`.

**Archivos:**
- `calidad-ajustes.csv (completo, 96.258 filas; en los archivos del proyecto)`: 96.258 filas, UTF-8 con BOM. Columnas: `familia, genero, emocion, parte, variar_estilo, pista, ajuste, valor_mas_comun, valores_en_las_8_variaciones, valores_distintos, cambia_entre_variaciones, origen, valor_solo_genero, alerta`.
- `docs/2.0/ajustes-por-genero-v1.0.51.csv`: 238 filas (género × pista con los ajustes principales). Es la vista para Pablo.

**Origen** (el último que cambió el valor):
- `genero`, `parte (Groove)`, `emocion`, `emocion (al azar)`, `variar estilo`;
- `usuario (por defecto)` en la densidad del 50 %;
- `+ azar (semilla)` si cambia entre las 8 variaciones;
- `resultado del motor` en las medidas;
- `numero de variacion` en la receta.

Límite: en la fila base ("Según género", Variar No) todo lo que no toca la parte sale como "genero", aunque el código lo decida en sus plantillas. Motor 2.0 lo dará exacto con `explain()` (ver decisiones.md).

### 6.2 Lo que **no varía entre géneros** cuando debería (fila base)
- **Igual en los 22 géneros**:
  - densidad 50 %, octava 0;
  - Figura, Puntillo, Tresillos, Agrupación y Posición = "Según género" (`Rhythm.cpp:217` devuelve 0: el valor real no existe como dato);
  - Redobles = No, Frase = "Como se genera", Notas fantasma = No (salvo snare en Funk), Velocidad del redoble = semicorcheas;
  - kick y hat: patrón "Según estilo".
- **Iguales en todos los géneros donde existe la pista**:
  - Acordes: Voicing = Tríada (aunque Boom Bap y Lo-fi digan "séptimas y novenas"), Inversiones = no;
  - Pad: Duración = Por acorde, Voces = 3, Movimiento suave = sí, Entrada = Con el acorde;
  - Lead: Registro = Medio, Repetir motivo = sí, Intervalos = Libres, Notas por compás = Libre;
  - Pluck: Velocidad = Semicorcheas, 2 octavas = no;
  - Synth: Notas = Cortas, Sincopado = no;
  - Bajo: Seguir kick = sí, Nota pedal = No.
- **Mismo ritmo exacto con la misma semilla** (huella de pasos idéntica en las 8 variaciones):
  - Bajo: Techno = Melodic techno = Acid techno = **Hardstyle** (el "reverse bass" cae en los mismos pasos que el "rodante"; solo cambian la octava y la velocity: nota media 34 frente a 38, velocity 120 frente a 93); House = Progressive; Pop = Rock;
  - Lead: Boom Bap = Trap = Afrobeat = Melodic techno = Pop = Rock = Libre; Lo-fi = Drill = Progressive = DnB; Reggaeton = House = Funk; **Gabber 90s = Uptempo**;
  - Pad: 14 géneros idénticos;
  - Kick: Reggaeton = House = Techno = Hard techno = Melodic = Progressive = Acid = **Hardcore = Gabber 90s = Hardstyle**;
  - Synth: Hardcore = Gabber 90s; Techno = Acid = Hardstyle = Libre;
  - Clap: 8 géneros; Open hat: Hardcore = Gabber = Hardstyle = Newstyle.
- **Progresión automática** sin emoción: con la misma semilla, la misma en los 19 géneros en menor ("Am Dm Em Am"...) y en los 3 en mayor. `Generator.cpp:1137` y `Mood.cpp:365-367` usan `Theory::automatic(key, bars, rng)`, que no recibe el género.

### 6.3 Lo que la emoción cambia y lo que no
- **Sí cambia** (número de géneros donde cambia el valor más común):
  - acordes (22) y movimiento del bajo (15);
  - estilo del lead (17), contorno e intervalos del lead (19);
  - ritmo de acordes (12);
  - dinámica y humanizar (todas las pistas);
  - densidad (±8 o ±16 puntos).
- **Cambia el ritmo resultante:**

| Pista | Emociones que cambian el ritmo |
|---|---|
| Lead | 130 de 138 |
| Bajo | 106 de 135 |
| Hat | 117 de 158 |
| Kick | 65 de 158 |
| Snare | 48 de 118 |
| Pad | 30 de 113 |
| Riser | 1 de 123 |

- **No cambia nunca:** tempo, escala/tonalidad, swing, octava o registro, voicing, voces del pad, figura, puntillo, tresillos, agrupación, posición, redobles, patrón de las piezas y extras de percusión.
- **Sospechoso:** "Alegre", "Festivo" o "Eufórico" siguen en La menor en 19 géneros (solo cambian los grados de la progresión), y "Oscuro" no baja el registro.

### 6.4 Lo que es azar puro (cambia entre las 8 variaciones sin emoción ni Variar)
- **Progresión de acordes** (22 de 22 géneros): sale de la semilla y no depende del género.
- **Ritmo del hoover**: en Gabber y Hardcore el synth da 16 o 96 notas (16 16 96 16 96 16 16 96) con los mismos ajustes (Motor §3.4-B5).
- **Receta de variación**: está atada al número (la 1 siempre es la base). Con 4 variaciones nunca salen las recetas 5-8.
- Con Variar = Mucho entran además: Glide del bajo (18 géneros), Contorno del lead, Entrada del pad, Arpegio y Frase del pluck, Rol del synth (7), Crash del platillo (13) y Posición del open hat (9). La agrupación de la melodía solo entra 1 de cada 3 veces.

### 6.5 Valores sospechosos o contradictorios
1. **Synth "A: Rol = Stab" con "Rol extra = Hoover"** en Hardcore, Gabber y Uptempo: el rol del perfil no suena (alerta `pisado`, 202 filas).
2. **Bajo "Seguir kick = sí" y "Evitar el kick = Sí" a la vez** en Techno, Hard techno, Melodic, Progressive, Acid, House, Hardstyle y Uptempo (alerta `contradictorio`, 248 filas). Es el duplicado conocido.
3. **Redobles de la familia hardcore anulados por la parte Groove** (alerta `lo cambia la parte`, 288 filas). Ver F10.
4. **Newstyle** hereda de Hardstyle la forma "Pregunta y respuesta" del lead y no tiene la quinta de los acordes (F9).
5. **Reverse bass de Hardstyle = rodante de Techno** en ritmo (6.2).
6. **Swing**: Libre 0,12 (igual que Boom Bap); Acid techno 0,05; House 0,06; Melodic 0,04; Progressive 0,03. Todos los hardcore, Techno, Trap, Drill, DnB, Reggaeton, Pop y Rock = 0.
7. **Repetición dentro de las 8 variaciones** (ritmo de pista idéntico):

| Pista | Media de variaciones distintas (de 8) | Tandas con 4 o menos distintas |
|---|---|---|
| Riser | 1,0 | — |
| Platillo | 2,5 | — |
| Open hat | 4,5 | 149 de 230 |
| Pad | 5,2 | 100 de 256 |
| Synth | 6,0 | — |
| Acordes | 6,6 | — |
| Bajo | 7,4 | 22 tandas con 3-4 (Reggaeton y Afrobeat "Festivo" / "Alegre") |

   Lead, kick, pluck, shaker y tom tienen casi siempre 8 de 8.

### 6.6 Tabla por género (extracto, sin emoción ni Variar; completa en `calidad-ajustes-resumen.csv`)

| Género | BPM | Swing | Bajo (movimiento / notas) | Lead estilo | Acordes ritmo | Pluck | Synth rol | Kick: dinámica · acentos · afinado |
|---|---|---|---|---|---|---|---|---|
| Techno | 132 | 0 | Rodante 1/16 / cortas, evita kick | — | — | Rítmico | Riff | normal · sin · no |
| Hard techno | 150 | 0 | Rumble / cortas, sin saltos | — | — | Rítmico | Stab | normal · sin · no |
| Acid techno | 135 | 0,05 | Rodante 1/16 / Acid 303 | — | — | Rítmico | Riff | normal · sin · no |
| Hardcore | 170 | 0 | (sin bajo) | Melódico, AAAB | Staccato, quinta | — | Stab (pisado por Hoover) | Fuerte · sobre el tiempo · sigue la raíz |
| Gabber 90s | 180 | 0 | (sin bajo) | Rítmico, AAAB | Staccato, quinta | — | Stab (pisado por Hoover) | Fuerte · sobre el tiempo · sigue la raíz |
| Hardstyle | 150 | 0 | Reverse bass / evita kick | Melódico, pregunta-respuesta | Sostenido | — | Riff | Fuerte · sobre el tiempo · sigue la raíz |
| Uptempo | 200 | 0 | Contratiempo / evita kick | Rítmico, AAAB | — | — | Riff (pisado por Hoover) | Fuerte · sobre el tiempo · sigue la raíz |
| Newstyle | 180 | 0 | (sin bajo) | Rítmico, pregunta-respuesta | Staccato | — | Pito | Fuerte · sobre el tiempo · sigue la raíz |

---

## 7. Plan de pruebas para la 2.0 (tarea 4)

### 7.1 Pruebas automáticas (CI, sin FL)

| Bloque | Qué | Dónde y cuándo | Criterio |
|---|---|---|---|
| **A1. Unitarias del motor** | Lo actual de `TestMain.cpp` (se mantiene entero), más `compose` (4 modos), `slice`, `isStepGrid`, `diff`, `toClips` (96 ↔ score.PPQ ↔ 1/16), `importEdited`, `explain`/`styleTable` | Linux y Windows, cada push | 0 fallos; nada de la v1 se pierde |
| **A2. Sondeo de ajustes** | La v1 ya comprueba los 1.355. En 2.0, `styleTable` × 22 géneros × emociones y el CSV con origen exacto | Cada push | **0 "muertos", 0 "pisados", 0 "contradictorios"**. Toda fila con "azar sin control" justificada en una lista de excepciones (como la del §19). La lista de "igual en todos los géneros" solo baja de una versión a otra |
| **A3. Golden files MIDI** | 22 géneros × 3 emociones × semilla fija → `.mid` guardado en `tests/golden/`. Se compara por notas (no por bytes) | Cada push | Cambia solo si el commit lo dice ("regenerar golden"); el diff se enseña en la CI |
| **A4. Variaciones distintas** | En cada tanda de 8: ninguna variación igual. Por pista, al menos 6 de 8 ritmos distintos (excepciones: riser y crash) | Cada push | Hoy falla en pad (5,2) y open hat (4,5). Es un objetivo, no un bloqueo, hasta la fase 2 del Motor |
| **A5. Host simulado** (como `probe/HostQA.cpp`) | Cargar el procesador, generar, salida MIDI por canal FL (sin notas colgadas, un solo canal), **estado guardar → cargar → guardar idéntico**, presets v1 → v2 | Linux y Windows | Habría pillado F1 |
| **A6. pluginval** | `pluginval --strictness-level 10 --skip-gui-tests --validate-in-process` en **Windows (CI)** y Linux. Opcional: `--vst3validator` del SDK | Cada push a main y antes de publicar | **SUCCESS obligatorio** para crear el instalador |
| **A7. MCP** | Cliente como `mcp_qa.py`: initialize (2025-06-18 y la del momento), cabecera `MCP-Protocol-Version`, tools/list (18 + nuevas, con los nombres de siempre), 1 llamada válida y 1 no válida por herramienta, Origin → 403, lote → error, versión desconocida → versión propia, concurrencia (2 clientes a la vez) | Standalone headless en CI | Todas OK. Ninguna respuesta tarda más de 1 s salvo `fl_*` |
| **A8. Protocolo del bridge con FL simulado** | Un "FL falso" en Python (`-I`) que carga **una copia del script v2** con módulos `device`, `channels`, `mixer`... falsos, y un transporte en memoria (sin loopMIDI). Prueba: tokenizador (comillas, escapes, `\u`), troceo de 0, 59.999, 60.000, 60.001 y 4 MB, "more" con id, eco ignorado, dos clientes intercalados, respuesta tardía descartada, verbo no permitido rechazado, `eval` desactivado por defecto, token de sesión obligatorio | Cada push | 100 % de casos. La misma batería corre contra el cliente C++ de FL Link |
| **A9. Generador de `.pyscript`** | Para cada modo y pista: `python -I -m py_compile`; ejecutarlo contra un `flpianoroll` falso (score/notes) y comprobar el número y la posición de las notas | Cada push | Notas exactas. **C++ `compose` == Python** en detrás y delante (pedido de Arquitectura y Motor, §6.2 bis) con 1.000 casos aleatorios con semilla |
| **A10. `.flp`** | Leer los `.flp` reales de Pablo (copias anónimas, solo lectura) y el sintético; ida y vuelta del escritor offline sobre una copia | Cada push | Mismo tempo, canales y notas; FL abre la copia (manual P) |
| **A11. No bloqueo** | FL falso que tarda 30 s o no contesta: la UI y el MCP siguen respondiendo (`estado_rhythm_ai` < 1 s) | Cada push | Sin esperas en el hilo de mensajes |
| **A12. Sanitizadores** | Compilar las pruebas y HostQA con `-fsanitize=address,undefined` en Linux | Nocturno | 0 informes (habría pillado F1 al momento) |

### 7.2 Pruebas manuales en el FL de Pablo (checklist corta)

Antes de empezar: FL 2026 (26.1.7 o más nuevo), loopMIDI con "FLStudioMCP RX/TX", Rhythm AI 2.0 instalado y un proyecto de prueba (**copia**, no el bueno).

| # | Qué hacer | Qué debe pasar |
|---|---|---|
| M1 | Abrir Rhythm AI en un canal | Abre en menos de 3 s, del tamaño grande. Arriba se ve "FL: conectado" en verde (o ámbar con instrucción clara) |
| M2 | Guardar el proyecto (Ctrl+S), cerrar FL, volver a abrir | El plugin conserva género, variaciones, la elegida y los sonidos. Nada se pierde ni se cuelga (comprueba F1) |
| M3 | Modo fácil: género "Gabber 90s" → "Sorpréndeme" → Crear | 8 resultados en menos de 2 s, todos distintos al oído |
| M4 | Elegir una, **Enviar → Sustituir** (bajo, lead y kick) | Cada pista aparece en el piano roll o en los pasos **de su canal**, en el pattern elegido. "Deshacer último envío" del plugin lo deshace (Ctrl+Z de FL no, según la Fase 0). Existe la copia del pattern |
| M5 | Enviar otra variación en **Pegar detrás** | Las notas nuevas empiezan en el compás siguiente al final de las que había. Las antiguas no se mueven |
| M6 | Enviar en **Pegar delante** | Lo de antes se corre N compases enteros y lo nuevo queda al principio |
| M7 | **Trocear** (1/8, reordenar 1-2-1-3) y enviar | Se oye troceado y alineado con el kick. Con "un trozo por pattern" se crean patterns con nombre |
| M8 | En el piano roll de FL, mover 2 notas y borrar 1 → en el plugin, **Traer** | La comparación dice "2 movidas, 1 borrada". Se crea "Editada en FL", con la pista fijada |
| M9 | Desde la pestaña Proyecto FL: cambiar el volumen de un insert, el tempo y mutear un canal | FL cambia al momento. Si tocas FL a mano, el plugin lo refleja en 1 s o menos |
| M10 | Poner "Rhythm AI Oído" en el insert del bus de batería y darle a Play | Los medidores se mueven. "Seguir ritmo" marca los golpes del kick |
| M11 | Abrir un diálogo de FL (p. ej. "sample perdido") y pulsar Enviar | El plugin dice "FL ocupado: cierra el diálogo". **FL no se cuelga** |
| M12 | Patrones por género: Gabber 90s frente a Hardstyle, emoción Oscuro | Cada ajuste con su valor y su letra de origen. Los avisos resaltados. Exportar CSV funciona |
| M13 | En Claude (Desktop o Code): "lee el estado de Rhythm AI y manda una variación al canal Bass en pegar detrás" | Claude lo hace con las herramientas, sin errores |
| M14 | Dos Rhythm AI abiertos y `flbridge.ps1 dump state` a la vez | Cada uno recibe sus respuestas; ninguna se cruza |
| M15 | Escribir un nombre con tilde ("Bajo ñ") desde el plugin en un canal | FL lo muestra igual (comprueba B5) |

### 7.3 Criterios de aceptación por función pedida

| Función | Acepto si… |
|---|---|
| **Enviar a patrón, 4 modos** | (a) Los 4 modos dan en FL las mismas notas que `compose`/`slice` en la prueba A9 (0 diferencias en tick, nota y duración, con ±1 tick por cambio de PPQ). (b) Cada pista va a su canal según el mapa confirmado. (c) Con 6 pistas tarda 6 s o menos. (d) Un Ctrl+Z en FL o "Deshacer último envío" deja el pattern como estaba. (e) Sin bridge, el botón dice qué falta y ofrece arrastrar o guardar .mid. (f) "Detrás" redondea al compás (o a la frase si se elige) y "delante" desplaza compases enteros |
| **Traer del piano roll** | (a) Batería 1/16 y melódicas vuelven con el 100 % de las notas (tick, nota, velocity, duración). (b) El diff (iguales, añadidas, borradas, movidas, velocity) coincide con lo editado. (c) Crea una variación hija "Editada en FL" con la pista fijada y sin perder ajustes ni semilla. (d) Sin origen, entra como Tu melodía. (e) Si P-03 falla, el camino alternativo (.mid o .flp) está a un clic |
| **Editar parámetros en vivo** | (a) Mixer (volumen, pan, mute, solo, nombre, rutas), canales y tempo se cambian desde el plugin y se releen ("escritura verificada"). (b) Ningún bucle de lectura de más de 10 parámetros por tanda. (c) Las acciones peligrosas (guardar encima, `eval`) piden confirmar o "Modo experto". (d) El hilo de mensajes nunca espera a FL (A11) |
| **Recibir del mixer** | (a) Picos de todos los inserts a 5 Hz con el panel abierto y 0 llamadas con el panel cerrado. (b) Con Oído (o sidechain si P-08 pasa): kick detectado con ±10 ms de error en 120-200 BPM y menos del 5 % de golpes perdidos con el bombo de Pablo. (c) Sin Oído, la UI lo explica, no falla |
| **Lista de patrones por género** | (a) `styleTable`/`explain` cubren los 22 géneros, todas las emociones, las 7 partes y Variar, con **origen exacto** (G, E, P, U, D, A, C) y semilla. (b) Coincide con lo que suena: el sondeo A2 regenera con esos valores y las huellas de ritmo son iguales. (c) Exporta el CSV con las columnas de decisiones.md. (d) 0 alertas "muerto", "pisado" o "contradictorio". (e) Ningún par de géneros de la misma familia con el mismo ritmo de bajo, lead y kick con la misma semilla, salvo los que Motor declare a propósito (lista escrita) |

### 7.4 Criterios de aceptación para lo que proponen los demás departamentos

**Arquitectura** (arquitectura.md):
- **FL Link y protocolo SysEx v2:** compatible con el script v1 de Pablo (lo detecta con `version`); byte de cliente; ids sin choques en P-12. Respuestas de más de 8 KB por archivo **o** troceadas, probadas de 0 a 4 MB. Eco ignorado. `eval` desactivado salvo "Modo experto". **Añadido por Calidad:** token de sesión y tildes y ñ (B1, B5).
- **Estados de FL Link** (`desconectado | sin_script | ocupado | listo | listo_sin_pyscript`): cada uno se puede provocar en la prueba manual y la UI muestra el texto previsto. Pasar de uno a otro tarda 2 s o menos.
- **`.pyscript` de ida y vuelta:** P-03, P-04 y P-05 en verde antes de dar por buena la vuelta melódica. Si fallan, el plan B (.mid o .flp) cumple los criterios de "Traer".
- **Copia del pattern antes de sustituir** activada por defecto: tras M4 existe el pattern copia con el contenido anterior.
- **Requisito FL ≥ 26.1.7:** con una versión anterior, aviso claro y nada de SysEx.
- **Solo la instancia primaria abre los puertos MIDI:** con 3 instancias, un solo dueño de los puertos y las demás reenvían (P-12 y A7).
- **Instalador:** script v2 con `.bak` del v1 en las 3 carpetas de Settings (P-10). Desinstalar deja el v1.
- **Formato de estado v2 y migración:** cargar 10 presets y estados v1 reales da los mismos ajustes (A5); nunca se sobrescribe un v1 sin `.bak`.

**Motor** (motor.md):
- **`compose`, `slice`, `isStepGrid`, `diff`, `importEdited`:** pruebas A1 y A9 (C++ == Python).
- **Traza y semilla visible:** cada valor de A2 tiene un solo origen y la semilla reproduce la variación exacta.
- **Crítico 32 → 8 y "distancia":** "Otra parecida" (0,2) comparte más del 60 % de las notas con la original y "Otra distinta" (0,7) menos del 30 % (medido por huella).
- **Valores por género** (fase 2): la lista "igual en todos los géneros" de §6.2 baja al menos un 50 %. La emoción mueve al menos 3 de {registro, swing, figura o agrupación, batería} en cada género.
- **Unificar duplicados:** los presets y llamadas MCP con nombres viejos siguen funcionando (alias con aviso "obsoleto").
- **Herramientas MCP nuevas** (`explicar_variacion`, `tabla_de_estilo`, `variar_desde`, `trocear`, `enviar_a_fl`, `traer_de_fl`): las mismas pruebas A7 que las 18.

**Diseño** (diseno.md):
- **Ventana 1440 × 900** (mínimo 1200 × 760) y escala 75-200 %: se guardan en el estado. No se corta nada en 1920 × 1080 con FL. Texto de 12 px o más a escala 100 %.
- **Modo fácil:** de abrir a un MIDI en FL en **3 clics** (prueba con alguien que no conozca el plugin). Abre por defecto la primera vez.
- **Envío (pantalla 2):** progreso por pista (preparar, escribir, comprobar) con ✓ o ✗ y motivo; "N pistas · modo" en el botón; vista previa igual a lo que llega a FL.
- **Patrones por género (pantalla 5):** filtros que funcionan, letras de origen con color y letra (nunca solo color); "Copiar para Claude" y "Exportar CSV" con las columnas del contrato.
- **Sin perder funciones:** la tabla 3.8 de diseno.md se recorre punto por punto en la prueba manual (lista de 21 funciones de v1, todas encontradas en 2.0).
- **Accesibilidad:** todo lo principal se usa con teclado (G = generar, 1-8, Espacio) y el contraste es AA.

---

## 8. Archivos de Calidad

Todo en `/tmp/qa-build` salvo los dos CSV:
- `calidad-ajustes.csv (completo, 96.258 filas; en los archivos del proyecto)` y `docs/2.0/ajustes-por-genero-v1.0.51.csv`.
- `probe/Probe.cpp`: sondeo de ajustes (objetivo `RhythmAIProbe`, añadido solo en la copia de CMakeLists).
- `probe/HostQA.cpp`: host simulado (salida MIDI y estado; objetivo `RhythmAIHostQA`).
- `scripts/mcp_qa.py`: cliente MCP (resultado en `/tmp/qa-mcp.log`).
- `scripts/alertas.py`: columna de alertas.
- `probe-resumen.txt`: resumen del sondeo.
- Registros: `/tmp/qa-tests.log` (pruebas v1), `/tmp/pv-orig.log` (pluginval v1.0.51: segfault) y `/tmp/pv-patched.log` (pluginval con el arreglo de F1: SUCCESS).
- El arreglo de F1 se probó en la copia y **se deshizo** (la copia vuelve a coincidir con el repo).
