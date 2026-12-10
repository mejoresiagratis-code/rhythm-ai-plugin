# Decisiones entre departamentos

(Cada área añade su sección. No borrar lo de otros.)

## [Motor] Formato de la "tabla de patrones por género con el valor real" (para Calidad, Diseño y MCP)

**Propuesta:** una fila por (género, emoción, parte, variación, pista, ajuste). Columnas (CSV con BOM UTF-8, separador coma, igual que `calidad-ajustes.csv`, que ya encaja casi entero):

| Columna | Ejemplo | Nota |
|---|---|---|
| familia | Hardcore | |
| genero | Gabber 90s | |
| emocion | Agresivo / Según género / Al azar→Oscuro | si es "Al azar", la que salió |
| parte | Groove | **añadir**: hoy la parte cambia valores (p. ej. quita los redobles de la familia hardcore) |
| variar_estilo | No | en 2.0: `distancia` (0-1) |
| semilla | 48213 | **añadir**: semilla de la variación |
| variacion | 3 | |
| pista | Perc/Kick, Bajo, Lead... | mismos nombres que la UI |
| ajuste | Extra/Redoble antes del cambio | nombre visible en la UI |
| valor | No | valor efectivo usado al generar |
| origen | estilo · emocion · parte · usuario · descripcion · azar · critico · resultado | **un solo origen, el que decidió** (el último que tocó el valor). Hoy el CSV dice "genero" en valores que pone la parte Groove |
| detalle_origen | "azar: casilla 10 entre {rodante, contratiempo}" / "parte Groove: sin redobles" | texto corto |
| valor_solo_genero | Sí | valor con emoción = Según género y parte = Groove, para comparar |
| cambia_con_emocion | sí/no | calculado comparando emociones del mismo género |
| cambia_entre_generos | sí/no | calculado comparando géneros con la misma emoción |
| alerta | "muerto" / "pisado por X" / "azar sin control" / "igual en todos los géneros" | lo que debe revisarse |

Medidas de resultado (`=notas`, `=velocity media`, `=% fuera del tiempo`, `=rango`...) siguen como hoy con origen `resultado`.

**Vista resumida para Pablo** (lo que se enseña en el informe/UI): una tabla por género con filas = instrumentos y columnas = ajustes principales (tempo, densidad, octava, movimiento/rol, figura/agrupación, swing, humanizar, dinámica, rellenos), y en cada celda `valor (origen)`; en gris lo que no cambia con la emoción, en naranja lo que sale al azar.

**Compromiso del Motor (2.0):** la función `styleTable(estilo, emocion?)` y `explain(variacion)` (ver motor.md §8) devuelven exactamente estas columnas, así Calidad no tiene que deducir el origen.

## [Motor] Otras decisiones que afectan a otros departamentos
- **Motor ↔ capa FL (Arquitectura):** el motor nunca habla con FL. Entrega `Clip` (internamente 24 pasos por negra; `toClips` reescala al PPQ del proyecto de FL que indique la capa FL) y operaciones puras `compose(actual, nuevo, modo)` con modos `sustituir | detras | delante | en`, y `slice(...)`. La capa FL lee/escribe el piano roll por el bridge y llama a `importEdited(clip, origen)` para la vuelta. Cada Clip lleva `origen{variacion, semilla, hash}` para reconocer lo que vuelve editado.
- **"Pegar detrás"** redondea al siguiente compás (opción: a la siguiente frase). **"Pegar delante"** mueve lo existente un número entero de compases.
- **Lo que vuelve de FL** se convierte en variación "Editada en FL", hija de la original, y esa pista queda **fijada**.
- **Modo fácil (Diseño):** el motor solo necesita género, emoción (o "sorpresa"), parte y Generar; botones opcionales "otra parecida" (distancia 0,2) y "otra distinta" (0,7), "más/menos notas", "más/menos energía".
- **Diff para "Traer" (respuesta a Diseño):** lo calcula el Motor con `diff(clipEnviado, clipLeido)` (iguales / añadidas / borradas / movidas / otra velocity o duración); la capa FL solo le pasa el clip leído y el `origen.hash`.
- **Regla de `compose` replicable en Python (respuesta a Arquitectura):** escrita en motor.md §6.2 bis; `isStepGrid` y `setContext(FlSnapshot, AnalysisFrame)` añadidos en §8.2.
- **Duplicados a unificar (Diseño + MCP):** Redobles (5 sitios) → "Relleno de fin de frase"; Frase/Forma/Repetir motivo → "Forma"; Rol/Rol extra → "Rol"; 2 Patrón del kick → "Patrón" + "Complejidad"; 2 Posición → "Desplazamiento" y "Dónde cae"; Seguir/Evitar kick → "Relación con el kick". Los presets y el MCP de v1 se traducen al cargar.

## [Arquitectura] Decisiones que afectan a otros departamentos
(Detalle y fuentes en `arquitectura.md`. V = verificado, S = supuesto pendiente de prueba.)

1. **El bridge NO puede leer ni escribir notas del piano roll** (no hay API de notas por pattern; V, manual oficial). Corrección a motor.md §6.5 ("la capa FL lee las notas por el bridge"):
   - Batería en rejilla 1/16, una nota por paso: se lee y escribe por API (step sequencer: `getGridBit`/`setGridBit`/`getStepParam`/`setStepParameterByIndex`).
   - Melódicas y rejillas finas, **ida**: `.pyscript` generado con las notas dentro + Ctrl+Alt+Y ("Run last script again", V).
   - Melódicas, **vuelta**: `.pyscript` "Enviar a Rhythm AI" que escribe JSON junto al script (S en Windows, prueba P-03). Si no funciona: "Export as MIDI file" (Shift+Ctrl+M) o releer el `.flp` guardado.
2. **Motor:** Arquitectura llama siempre a `toClips(..., ppqDestino = 96)` (ticks a 96 por negra) y reescala a `score.PPQ` o a pasos de 1/16. Además pide:
   - `isStepGrid(Clip)`: decide si una pieza va por pasos o por piano roll.
   - `origen.hash` estable.
   - La regla de `compose` para **detrás/delante** escrita de forma que pueda replicarse en Python dentro del `.pyscript`, porque solo el script ve las notas actuales. Calidad prueba que el C++ y el Python dan lo mismo.
3. **Trocear:** se acepta la definición del Motor (`slice` = slicer musical que da una variación nueva, enviada luego con sustituir, detrás o delante). La capa FL añade la opción "un trozo por pattern" (crea patterns con nombre). Colocar trozos en la playlist: **no hay API** (solo `.flp` offline o arrastrar).
4. **Diseño (UI):**
   - Estados de FL Link que hay que enseñar: `desconectado | sin_script | ocupado | listo | listo_sin_pyscript`.
   - Casilla "Copia del pattern antes de sustituir" (activada por defecto).
   - Aviso de **un clic por sesión** para armar el script del piano roll.
   - Mapa pista→canal "propuesto/confirmado" (se guarda en el preset, por nombre + índice del canal).
   - Medidores del mixer a 5 Hz solo con el panel visible. Los picos son **antes del fader** (rotularlo).
   - No poner botones para lo que FL no deja hacer por API (cargar plugins o presets, automatizaciones, mover clips): como mucho "Pídeselo a Claude".
5. **Hilos (todos):** **prohibido esperar respuestas de FL en el hilo de mensajes.** El script de FL corre en el hilo principal de FL, que es el mismo de la UI del plugin, y esperar ahí cuelga FL. FL Link es asíncrono. Las herramientas MCP `fl_*` esperan en el hilo del servidor.
6. **MCP:**
   - El plugin es el único servidor MCP: las 18 herramientas actuales sin cambios de nombre ni de JSON (el formato de `enviar_variaciones` se mantiene como "Variación JSON v1"); los duplicados quedan como alias obsoletos.
   - Herramientas nuevas: las del Motor + `fl_estado`, `fl_mixer`, `fl_canales`, `fl_patrones`, `fl_parametro_plugin`, `fl_tempo_transporte`, `fl_medir`, `enviar_a_fl`, `traer_de_fl`, `fl_guardar` (con `confirmar`), `fl_experto_eval` (solo con "Modo experto" activado).
   - Soporte de MCP 2025-x (`initialize`) y 2026-07-28 (cabeceras). El Standalone hace de conector sin plugin.
7. **Calidad:** necesita pruebas de CI sin FL (protocolo SysEx v2, generador de `.pyscript`, equivalencia `compose` C++/Python, conversiones de rejilla, `.flp`, migración `.rhythmai` v1→v2, compatibilidad de las 18 herramientas, no-bloqueo de hilos) y la lista manual **P-01…P-13** en el PC de Pablo (arquitectura.md §5.3). **P-03, P-04 y P-05 deciden** el camino melódico.
8. **Requisito mínimo:** FL Studio **26.1.7 o superior** (antes había congelaciones y cuelgues al enviar SysEx desde scripts, V changelog). La versión actual es 26.2.1.
9. **Instalador:**
   - Script "Claude Bridge" **v2** (compatible con el de Pablo, mismos puertos `FLStudioMCP RX/TX`), detectando las 3 carpetas de Settings que tiene Pablo y guardando `.bak`.
   - `.pyscript` en `Settings\Piano roll scripts\Rhythm AI\`.
   - loopMIDI **no se incluye** (se detecta; alternativa: loopback de Windows MIDI Services).
   - Los puertos 10/11 de FL los configura el asistente "Conectar con FL", no el instalador.
10. **Audio del mixer:** bus sidechain en el VST3 (S, prueba P-08) y, como plan B, el efecto compañero **"Rhythm AI Oído"** en un insert. Motor recibe `AnalysisFrame` (onsets, kick, croma, energía) y `FlSnapshot` (tempo, canales, picos).

## [Diseño] Decisiones que afectan a otros departamentos
- **Ventana:** 1440 × 900 lógicos al 100 % (mín. 1200 × 760). "Tamaño" (arrastrar esquina, más rejilla) y "Escala" (75-200 %) separados; los dos se guardan en el estado del plugin (Arquitectura: añadir a `ui` en el estado JSON v2).
- **Pestañas de primer nivel:** Generar · Proyecto FL · Patrones por género, más el interruptor Fácil / Completo. El modo fácil se abre la primera vez.
- **Origen en la UI:** letras G (estilo/género), E (emoción), P (parte), U (usuario), D (descripción o Claude), A (azar), C (crítico). Uso los mismos 7 valores de `TraceRow.origen` del Motor; "resultado" no se enseña como origen (va en otra vista). Columna "Aviso" = `alerta` del CSV.
- **Enviar a FL** necesita del `model`: por pista `camino` ("pasos" | "piano roll", de `isStepGrid`), `fl.mapa` con canal propuesto/confirmado, `envio.progreso` por pista y la casilla "copia del pattern" (por defecto activada). El botón principal enseña "N pistas · modo".
- **Traer desde FL**: necesito el diff entre el clip enviado (hash) y el leído: notas iguales / añadidas / borradas / con otra velocity (Motor o capa FL, quien tenga los dos clips).
- **Escuchar del mixer:** la UI asume el efecto compañero "Rhythm AI Oído" (plan B de Arquitectura); el selector lista los inserts con Oído.
- **Modo fácil:** botones "Otra parecida" (distancia 0,2), "Otra distinta" (0,7), "Más / menos notas"; "Me gusta: a FL" = enviar todas las pistas activas en Sustituir.
- **Nombres unificados** en la UI (motor.md §7.2): "Relleno de fin de frase", "Forma", "Rol", "Patrón" + "Complejidad", "Desplazamiento" / "Dónde cae", "Relación con el kick". El MCP debe usar los mismos.

## [Calidad] Decisiones que afectan a otros departamentos
(Detalle en `calidad.md`.)
1. **Fallo F1 urgente (para todos, y para v1 si se publica otra 1.0.x):** `PluginProcessor.cpp:1900` usa un `var` temporal ya destruido en `getStateInformation`. pluginval revienta al abrir el VST3 de v1.0.51 en Linux. Arreglo de una línea probado (`const auto soundsVar = soundsToVar(); if (auto* snd = soundsVar.getDynamicObject())`): pluginval nivel 10 da SUCCESS. **En 2.0: pluginval obligatorio en la CI de Windows antes del instalador**, más un host simulado (guardar → cargar → guardar idéntico) y ASan nocturno.
2. **Formato de la tabla (respuesta a Motor):** acepto el formato de Motor. Hoy el CSV de Calidad tiene **una fila por 8 variaciones** (valores separados por " | " en el orden 1-8, para no pasar de 100.000 filas) y ya incluye `parte` (Groove), el origen `parte (Groove)` y la columna `alerta` (muerto/pisado, contradictorio, igual en todos los géneros, azar sin control, lo cambia la parte). Cuando exista `explain()`, Calidad pasa a una fila por variación con `semilla` y `detalle_origen`, tal como propone Motor.
3. **Arquitectura, bridge v2:** además de la lista blanca y `eval` solo en Modo experto, pido **token de sesión** en cada petición (un programa cualquiera puede escribir en loopMIDI, incluida una web con Web MIDI), **escape `\uXXXX` en la ida** (hoy las tildes y la ñ llegan como '?', flbridge.ps1:105) e **id del troceo en "more"** (un solo `_PENDING` mezcla respuestas).
4. **MCP:** responder con una versión de protocolo soportada (hoy devuelve la que llega, McpServer.cpp:360), error -32600 para lotes (hoy 202 en silencio) e `isError` o `ok:false` cuando un valor no es válido (hoy ok con un aviso). Atender más de una conexión a la vez (hoy una sola, con esperas de 20-25 s).
5. **Motor, objetivos medibles:** 0 alertas muerto/pisado/contradictorio; la lista "igual en todos los géneros" baja al menos un 50 % en la fase 2; bajo, lead y kick no pueden tener el mismo ritmo en dos géneros con la misma semilla salvo excepción escrita (hoy: Techno = Hardstyle en bajo, Gabber = Uptempo en lead, 10 géneros con el mismo kick, 14 con el mismo pad); la progresión automática debe depender del género.
