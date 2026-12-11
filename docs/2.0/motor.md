# Motor musical — Rhythm AI 2.0 (informe del departamento de Motor)

Autor: área **Motor musical**. Fecha: 10 dic 2026. Fase: solo informe (no se ha tocado el repo).
Base analizada: el repositorio (v1.0.51), sobre todo `Source/Generator.cpp`, `Mood.cpp`, `Rhythm.cpp`, `Arrange.cpp`, `Theory.cpp`, `Melody.cpp`, `Tweaks.cpp`, `Description.*`, `OllamaGenerator.*`, `AudioToMidi.*`, `McpServer.cpp`.
Convención: **[código]** = comprobado leyendo el código, con fichero:línea aproximada · **[verificado (fuente)]** = comprobado en la web · **[supuesto]** = falta comprobarlo.

---

## 0. Resumen en 10 líneas

1. El motor de hoy es un **motor de reglas con azar**: plantillas de batería de 16 pasos con probabilidades, 7 generadores por instrumento, 20 emociones, 7 partes y 8 "recetas" de variación. Funciona y es rápido, pero cada pista se genera **casi sin escuchar a las demás**: el bajo mira el kick y el resto solo mira los acordes.
2. **Muchos valores no cambian entre géneros**: densidad (0,5 en todo), octava, voicing de acordes, voces del pad, registro del lead, figura y agrupación ("Según género" = no tocar). La emoción **no toca la batería, el tempo ni el swing**.
3. **Hay datos muertos o pisados**: las líneas `ride`/`crash` de las plantillas no suenan nunca; en Hardcore, Gabber 90s y Uptempo el "rol del synth" del género no se usa porque el extra "Hoover" lo sustituye siempre; en la parte por defecto (Groove) se quitan los redobles que la familia hardcore dice tener.
4. **El azar no se ve ni se repite**: la semilla de cada variación sale del reloj y no se enseña; la progresión, el ritmo del hoover, la figura del pluck, el motivo del lead... salen al azar sin que el usuario lo sepa.
5. Propuesta 2.0: **"Estilo como datos"** (un archivo por género con el valor de cada ajuste de cada instrumento), **generación por capas** (plan → groove → bajo → armonía → lead/respuesta), **motivos con desarrollo**, **crítico interno** que genera 24-32 candidatas y se queda con las 8 mejores y más distintas, y una **traza** que dice de dónde salió cada valor (género, emoción, azar con semilla, usuario, descripción). Esa traza es la "lista de patrones por género con el valor real" que pide Pablo.
6. Operaciones de envío definidas: **sustituir, pegar detrás, pegar delante, trocear** (slicer musical: N trozos por compás/tiempo, reordenar, stutter, gate, reverse) y **camino de vuelta** (lo editado en el piano roll vuelve como variación "Editada en FL", con sus ajustes y semilla).
7. IA: el motor de reglas sigue siendo la base (gratis, offline, instantáneo). Ollama solo para **entender texto → ajustes**; Claude para **dirigir** (pedir, comparar, ajustar). Modelos ONNX de notas (Anticipatory Music Transformer, MIDI-GPT, MusicLang) quedan como fase experimental.

---

## 1. Skills buscadas con find-skills

Búsquedas hechas con `npx skills find` (midi, music theory, midi generation, music21, magenta, audio to midi, melody, drum). Datos de skills.sh el 10 dic 2026 **[verificado (skills.sh)]**:

| Skill | Instalaciones | Estrellas repo | Qué es | Valoración |
|---|---|---|---|---|
| `sjy051/music-composition@music-composition` | 490 | 114 | Teoría, armonía, melodía, contrapunto, arreglos, análisis | **La más robusta y amplia**; útil como guía de teoría para revisar reglas (cadencias, conducción de voces). |
| `jtydhr88/music-composition-skills@mc-melody` | 96 | 264 | "Melody writing": qué expresa una línea y cómo hacerla cantable | **La más interesante para el lead** (contorno, notas de apoyo, frase). Pocas instalaciones pero repo con más estrellas; serie de skills (armonía, ritmo...). |
| `maystudios/claude-skills@audio-to-midi` | 183 | 34 | Audio→MIDI con dependencias Python | No aporta: ya tenemos Basic Pitch en C++/ONNX y Pablo no tiene Python. |
| `tubone24/midi-agent-skill@midi-generation` | 81 | 43 | Generar MIDI GM con teoría | Básica; útil solo como referencia de formato. |
| `ace-music/ace-step-daw@music-theory-engine` | 17 | 97 | Teoría "por procesos" para composición asistida en un DAW | Reciente y pequeña; idea parecida a la nuestra (procesos internos). Vale leerla. |
| `korben00/ableton-producer-skills@Ableton Drum Groove` | – | 25 | Grooves por estilo (boom-bap, house, breakbeat...) | Referencia de patrones de batería por estilo; no cubre hardcore. |
| `xjtulyc/awesome-rosetta-skills@music21-score` | 11 | – | music21 | Necesita Python: no encaja en el PC de Pablo. |
| magenta | – | – | Ninguna skill de música útil | — |

**Elección:** `music-composition` (la más robusta) como guía general de teoría y **`mc-melody`** (la más interesante) para el diseño del lead con motivos y contorno. Ninguna se instala en esta fase (solo evaluación); sirven para la fase de implementación como lista de comprobación de reglas melódicas. Ninguna cubre hardcore/gabber/newstyle: esa parte sale de los MIDIs de Pablo.

---

## 2. Inventario exhaustivo (garantía de "no se pierde ninguna función")

Leyenda de "en 2.0": **=** se conserva igual · **↑** se conserva y mejora · **⇢** se conserva pero se mueve (modo avanzado, menú, automático) · **⊕** se fusiona con otra (duplicado).

### 2.1 Ajustes globales

| Función | Dónde está hoy | En 2.0 |
|---|---|---|
| 22 géneros en 4 familias (Hip-hop y urbano: Boom Bap, Lo-fi, Trap, Drill, Reggaeton, Afrobeat · House y techno: House, Techno, Hard techno, Melodic techno, Progressive techno, Acid techno · Hardcore: Hardcore, Gabber 90s, Hardstyle, Uptempo hardcore, Newstyle · Otros: Drum & Bass, Funk, Pop, Rock, Libre) + género escrito a mano | `Generator.cpp` `genreFor()` ~l.980, `styleFamilies()`, plantillas `styleTemplates()` ~l.226 | ↑ un archivo de estilo por género (§5.1); género escrito a mano se mapea al más parecido + descripción |
| Tempo 50-300 BPM, propuesto por el género | `GenreProfile::bpm`, `SongSettings::bpm` | = (y rango de tempo por género, no solo un valor) |
| Compases 1, 2, 4, 8, 16, 32 | `SongSettings::bars` | = |
| Tónica + 9 escalas (Mayor, Menor, Dórica, Frigia, Lidia, Mixolidia, Menor armónica, Pentatónicas) | `Theory.cpp` `scales()` | = (+ escala propuesta por género/emoción) |
| Acordes a mano (`Am F C G` / `Lam Fa Do Sol`) o automáticos | `Theory::parse`, `Theory::automatic`, `Mood::progression` | ↑ progresiones por género+emoción con cadencias por parte |
| Nº de variaciones 1-8 | `SongSettings::variations` | ↑ siempre 8 visibles, elegidas entre 24-32 candidatas (crítico) |
| Rejilla 4/8/12/16/24/32/48/96 pasos por compás (interna 96) | `Song.h` `kGridChoices`, `finish()` | = |
| Swing: según género, recto, 8, 16, 25, 33, 50 % | `Tweaks.cpp` `swingValues()`, `genreSwing()` | ↑ swing por género **y** por emoción, groove templates |
| Parte: Intro, Build-up, Drop, Break, Groove, Outro, Tema entero (24/48/96 compases) | `Arrange.cpp` `partSettings`, `shapeTrack`, `songPlan`; `generateSong` | ↑ curva de energía y tensión por parte (§5.4) |
| Emoción (20, con 4-7 por género), "Al azar", "Según género" | `Mood.cpp` `all()`, `namesFor()`, `plan()` | ↑ la emoción también toca batería, swing, tempo dentro del rango, registro |
| Energía: según emoción, baja, media, alta, máxima | `Mood::resolve` paso 3 (densidad ±0,08 por paso) | ↑ energía = curva por compás, no solo densidad |
| Variar estilo: No / Un poco / Mucho | `Mood::resolve` (`choose`, `randomExtra`, frases, agrupación, extras de percusión) | ⊕ pasa a ser la **distancia** entre variaciones (§5.6) |
| Descripción por palabras clave (emociones, bajo rodante, 808, 3+3+2, 150 bpm, en fa menor, sin pad...) con etiquetas quitables, sugerencias e "Ideas" | `Description.cpp` (`parse`, `applyGlobals`, `applyToCopy`, `vocabulary`) | = (y Ollama la amplía, §5.9) |
| Petición a Claude (pendiente / Claude Code sin ventana) | `ClaudeBridge.*`, herramienta `peticion_pendiente` | = |
| IA local Ollama (qwen2.5:3b, una variación por llamada, esquema JSON, corrección de teoría) | `OllamaGenerator.*` | ⇢ cambia de rol: texto → ajustes y elección entre candidatas (§5.9) |
| Pista fijada manda (tonalidad y acordes de la fijada pasan a los ajustes; las demás evitan semitonos y bajan volumen donde suena) | `harmonyFromLocked`, `avoidClashes`, `prepareForGeneration` | ↑ la fijada pasa a ser "capa de referencia" del generador por capas |
| Pistas por género (solo se ven las que usa el género; "Mostrar las N que no usa") | `GenreProfile::uses`, `genreUses`, `applyGenreTracks` | = |
| Semilla por variación y por pista (rehacer una pista igual) | `buildVariation`, `trackSeed`, `Mood::slotRandom` | ↑ semilla visible, copiable y fijable |

### 2.2 Pistas e instrumentos

| Función | Dónde | En 2.0 |
|---|---|---|
| Percusión por pieza: kick, snare, clap, hat, open hat, hit/perc, shaker, tom, cymbal, riser (FX) | `DrumMap::all()` (Song.cpp), `drums()` | = (+ ride como pieza propia, hoy no existe: ver §3.4) |
| Por pieza: activa, fijar, densidad, patrón (según estilo/simple/complejo), nota de salida, Más | `PieceConfig` | = |
| Kit completo con densidad del kit | `liveDensity[Drums]` | = |
| Bajo: Notas (cortas/largas), Movimiento (10: raíces, raíz y octava, caminante, contratiempo, rodante 1/16, 808 largo, rumble, arpegio, hipnótico, reverse bass), Seguir kick | `Song.cpp` infos, `bass()` | ↑ (rumble que siga al acorde, rango más grave: pendiente) |
| Acordes: Voicing (tríada/séptima/novena), Ritmo (sostenido/staccato/arpegiado), Inversiones | `chords()` | ↑ voicing por género |
| Pad: Duración (por acorde/1/2 compases), Voces 3-5, Movimiento suave | `pad()` | ↑ |
| Lead: Registro (medio/agudo), Estilo (melódico/rítmico/espaciado), Repetir motivo | `lead()`, `motif()` | ↑↑ motor de motivos (§5.3) |
| Pluck: Patrón (arpegio/rítmico 3-3-2), Velocidad (corcheas/semicorcheas), 2 octavas | `pluck()` | ↑ |
| Synth: Rol (riff/stab/contramelodía/pito newstyle), Notas (cortas/largas), Sincopado | `synth()` | ↑ |
| Octava -2..+2 por pista | `InstrumentConfig::octave`, `rangeFor` | = (+ octava por género) |
| Densidad por pista (al momento) | `density`, `LiveTweaks::applyDensity` | = |
| Mute / Solo / Mono (una voz) | `Track::voices`, `playable()` | = |
| "Más" — Ritmo: figura, puntillo, tresillos, 27 agrupaciones (recto, cuatro al suelo, 3+3+2, 3+3+3+3+2+2, 3+3+3+3+4, 2+3+3, 3+2+3, galope, galope inverso, largo-corto, corto-largo, contratiempo, síncopa, anticipación, dembow, clave son 3-2 y 2-3, rumba, bossa, cinquillo, charleston, breakbeat, medio tiempo, doble tiempo, shuffle, hemiola, polirritmo 3:2), posición, redobles y su velocidad | `Rhythm.cpp` `common()`, `groupings()`, `buildOnsets` | ⇢ modo avanzado; el motor las elige solo en modo fácil |
| "Más" — Expresión: acentos, dinámica, notas fantasma, humanizar, frase | `applyCommon`, `applyAccents`... | ⇢ y ↑ humanización por estilo |
| "Más" — Propio: kick (patrón, afinado, redoble antes del cambio), snare/clap (posición, flam, build-up), hat (rolls de trap), open hat (posición), tom (fill), cymbal (crash cada N), riser (duración, final), bajo (glide, acid 303, evitar el kick, saltos de octava, pedal), acordes (voicing extra, notas por acorde), pad (entrada, pedal, capa de octava), lead (contorno, intervalos, forma, notas por compás), pluck (arpegio, gate), synth (rol extra: hoover, riff de una nota, acid, stab de rave) | `extrasForInstrument`, `extrasForPiece`, `apply*Extras` | ⊕ quitando duplicados (§7.2) |
| Cambios al momento: tocar una opción rehace solo esa pista (misma semilla) en todas las variaciones | `regenerateTrack` | = |

### 2.3 Variaciones, edición y salida

| Función | Dónde | En 2.0 |
|---|---|---|
| 8 recetas de variación por índice: base, relleno al final de frase, síncopas, corte al final, pregunta y respuesta, acentos y fantasmas, redoble, relleno y síncopas | `Generator.cpp` `Recipe`, `varyDrumLane`, `varyMelodic` | ↑ variaciones con distancia controlada + crítico (§5.6) |
| Rejilla editable (añadir, borrar, mover, duración, velocity con Alt+rueda, zoom, deshacer, ver de fondo, Todas) | `PluginEditor.cpp` | = (área de Diseño) |
| Ajustes en vivo: densidad -2..+2 por pista/pieza y swing sin regenerar | `Tweaks.cpp` `LiveTweaks::apply` | = |
| Guardar todo: .mid por pista, multipista, ambas; percusión por pieza | `MidiExport`, `percussionForExport` | = + envío directo a FL (§6) |
| Arrastrar .mid a FL | Editor | = |
| Presets `.rhythmai` | Processor/MCP `presets` | = + presets desde MIDIs de Pablo |
| Sonido por pista (interno, sample, VST3 alojado, canal de FL por MIDI) | `HostedPlugins`, `SamplePlayer`, `DrumSynth`, `ToneSynth` | fuera del motor (Arquitectura) |

### 2.4 Tu melodía, Desde audio y .flp

| Función | Dónde | En 2.0 |
|---|---|---|
| Cargar .mid (ignora canal 10, hasta 32 compases), arrastrar, grabar desde FL | `Melody::loadMidiFile`, `fromRecording` | = + importar desde el piano roll por el bridge (§6.5) |
| Análisis: tonalidad + un acorde por compás + notas que chocan | `Melody::analyse` | ↑ (acordes cada medio compás si hace falta) |
| 8 variaciones: Original, Humanizada, Corregida, Segunda voz, Con pad de acordes, Repetición con final, Troceada, Build 8/16 + drop (con intro de 8 si 16) | `Melody::variations` (~l.547-590) | = las 8 + nuevas de motivo (inversión, aumentación, respuesta, variación rítmica) |
| Leer .flp (tempo, canales, patterns con notas) | `FlpReader.*`, herramienta `leer_flp` | = (y por el bridge en vivo) |
| Desde audio: Basic Pitch ONNX (lead, bajo, pad, acordes, pluck, synth), batería (kick/snare/hat), tempo y tiempo 1, unir notas cortadas, alinear con otro audio (huella 24 bandas), añadir o empezar de cero, ajustes detectados, mover ±1/8 ±1/16 | `AudioToMidi.*` | = + MuScriptor como 2.ª opción (§5.10) |

### 2.5 Claude / MCP (18 herramientas)

`estado_rhythm_ai`, `cambiar_ajustes`, `generar_en_plugin`, `enviar_variaciones`, `variaciones_de_melodia`, `elegir_variacion`, `guardar_midis`, `peticion_pendiente`, `describir_opciones`, `ajustes_de_pista`, `ajustes_en_vivo`, `editar_notas`, `deshacer_o_nuevo`, `escuchar`, `sonido_de_pista`, `presets`, `leer_flp`, `instancias` **[código: McpServer.cpp l.11-15]**. En 2.0 se conservan y se añaden las del motor (§8.3): `explicar_variacion`, `tabla_de_estilo`, `enviar_a_fl`, `traer_de_fl`, `trocear`, `variar_desde`.

---

## 3. Mapa de ajustes por género y emoción (valores reales del código)

### 3.1 Perfil de cada género (`GenreProfile`, Generator.cpp ~l.985)

Lo que pone cada género cuando la opción está en "Según género". Swing = de la plantilla de batería (fracción de semicorchea).

| Género | BPM | Modo | Mov. bajo | Notas bajo | Ritmo acordes | Estilo lead | Patrón pluck | Rol synth | Swing |
|---|---|---|---|---|---|---|---|---|---|
| Boom Bap | 90 | menor | raíces | cortas | sostenido | melódico | arpegio | contramelodía | 0,12 |
| Lo-fi | 80 | menor | raíces | largas | sostenido | espaciado | arpegio | contramelodía | 0,20 |
| Trap | 140 | menor | 808 largo | largas | sostenido | melódico | arpegio | riff | 0 |
| Drill | 142 | menor | 808 largo | largas | sostenido | espaciado | arpegio | contramelodía | 0 |
| Reggaeton | 95 | menor | raíces | cortas | staccato | rítmico | rítmico | stab | 0 |
| Afrobeat | 105 | menor | caminante | cortas | staccato | melódico | rítmico | riff | 0,10 |
| House | 124 | menor | contratiempo | cortas | staccato | rítmico | rítmico | stab | 0,06 |
| Techno | 132 | menor | rodante 1/16 | cortas | staccato | rítmico | rítmico | riff | 0 |
| Hard techno | 150 | menor | rumble | cortas | staccato | rítmico | rítmico | stab | 0 |
| Melodic techno | 123 | menor | arpegio de acorde | cortas | sostenido | melódico | arpegio | contramelodía | 0,04 |
| Progressive techno | 127 | menor | hipnótico (pedal) | cortas | sostenido | espaciado | arpegio | riff | 0,03 |
| Acid techno | 135 | menor | rodante 1/16 (+303) | cortas | staccato | rítmico | rítmico | riff | 0,05 |
| Hardcore | 170 | menor | contratiempo* | cortas | staccato | melódico | rítmico | stab → **hoover** | 0 |
| Gabber 90s | 180 | menor | contratiempo* | cortas | staccato | rítmico | rítmico | stab → **hoover** | 0 |
| Hardstyle | 150 | menor | reverse bass | cortas | sostenido | melódico | arpegio | riff | 0 |
| Uptempo hardcore | 200 | menor | contratiempo | cortas | staccato | rítmico | rítmico | riff → **hoover** | 0 |
| Newstyle | 180 | menor | contratiempo* | cortas | staccato | rítmico | rítmico | pito | 0 |
| Drum & Bass | 174 | menor | raíz y octava | largas | sostenido | espaciado | arpegio | riff | 0 |
| Funk | 105 | **mayor** | caminante | cortas | staccato | rítmico | rítmico | stab | 0,10 |
| Pop | 120 | **mayor** | raíces | largas | sostenido | melódico | arpegio | contramelodía | 0 |
| Rock | 120 | **mayor** | raíz y octava | cortas | staccato | melódico | arpegio | riff | 0 |
| Libre | 110 | menor | raíces | cortas | sostenido | melódico | arpegio | riff | 0,12 (el de Boom Bap: `templateFor` no conoce "Libre", aunque la batería sí sale de una plantilla al azar) |

\* Hardcore, Gabber 90s y Newstyle no usan bajo (`uses` no lo incluye: el kick hace de bajo); el valor existe pero no suena salvo que el usuario encienda el bajo.
"→ hoover": ver §3.4, el extra "Rol extra = Hoover" de la familia gabber pisa el rol del género.

### 3.2 "Según género" en las opciones de "Más" (`genreRhythm` / `genreExtra`, Rhythm.cpp ~l.211-277)

| Familia (cómo la detecta el código) | Ajuste que pone |
|---|---|
| "gabber" o "hardcore" en el nombre (Hardcore, Gabber 90s, Uptempo hardcore) + Hardstyle + Newstyle | Dinámica **Fuerte (100-127)**; Acentos **sobre el tiempo** en kick y melódicos |
| Hardcore, Gabber 90s, Uptempo (isGabber) | bajo evitar el kick; acordes **quinta (power chord)**; lead forma **AAAB**; pluck gate **corto**; synth **Hoover** |
| Hardstyle, Newstyle | bajo evitar el kick; lead forma **pregunta y respuesta**; pad **capa de octava arriba** |
| Toda la familia hardcore (batería) | kick **afinado a la raíz**; kick **redoble antes del cambio**; snare/clap **build-up último compás**; open hat **a contratiempo**; crash **cada 4 compases** |
| "techno" o "house" en el nombre | bajo evitar el kick |
| Acid techno | bajo **acid 303** |
| Hard techno | bajo **sin saltos de octava** |
| Progressive | bajo **glide a veces** |
| Lo-fi, Boom Bap, Funk | Humanizar **poco** |
| Funk | snare con **notas fantasma: muchas** |
| Todos los demás casos | Figura, puntillo, tresillos, agrupación y posición = **0 (no tocar)**; resto = valor 1 ("No"/"Como se genera") |

### 3.3 Emociones (`Mood::all()`, Mood.cpp ~l.13-60)

Energía = cambio de densidad (×0,08) y, en ±2, dinámica. Dinámica: 2 plana, 3 suave, 4 media, 5 fuerte, 6 creciente, 7 decreciente, 8 ola. Contorno: 2 asc, 3 desc, 4 ola, 5 saltos. Intervalos: 2 grados, 3 3.ª/5.ª, 4 octavas. Humanizar: 1 nada, 2 poco, 3 mucho.

| Emoción | Energía | Dinámica | Contorno lead | Intervalos | Humanizar | Bajo preferido | Lead | Acordes | Progresiones menor (grados) |
|---|---|---|---|---|---|---|---|---|---|
| Agresivo | +2 | fuerte | saltos | — | nada | rodante, contratiempo, rumble, raíz-oct | rítmico | staccato | i-i-VII-VI, i-i-i-VII, i-VI-i-VII |
| Oscuro | 0 | — | desc | grados | — | hipnótico, rodante, rumble, raíces | espaciado/melódico | sostenido | i-i-VI-v, i-iv-i-v, i-i-i-VI, i-VI-iv-v |
| Eufórico | +1 | creciente | asc | 3.ª/5.ª | — | raíz-oct, contratiempo, arpegio | melódico | sost./arp. | i-VI-III-VII, VI-VII-i-i, i-VII-VI-VII |
| Épico | +1 | creciente | ola | 3.ª/5.ª | — | raíz-oct, raíces | melódico | sostenido | i-VI-VII-i, VI-VII-i-i, i-VI-III-VII |
| Melancólico | -1 | media | desc | grados | poco | raíces, arpegio, raíz-oct | melód./espac. | sost./arp. | i-iv-VI-v ... |
| Alegre | +1 | — | ola | 3.ª/5.ª | — | raíz-oct, contratiempo, caminante | melód./rítm. | stacc./arp. | III-VII-i-VI ... |
| Hipnótico | 0 | plana | libre | grados | nada | hipnótico, rodante, rumble | rítm./espac. | staccato | i-i-i-i, i-VII-i-VII, i-i-VII-VII |
| Industrial | +1 | fuerte | saltos | octavas | nada | rodante, rumble, raíz-oct | rítmico | staccato | i-i-i-ii°, i-i-i-i, i-ii°-i-ii° |
| Nostálgico | -1 | media | desc | grados | poco | raíces, caminante | melód./espac. | sost./arp. | i-iv-VII-III ... |
| Chill | -2 | suave | ola | grados | mucho | raíces, caminante | espaciado | sost./arp. | ... |
| Sensual | -1 | media | ola | grados | poco | contratiempo, caminante, raíces | espac./melód. | stacc./sost. | ... |
| Festivo | +2 | fuerte | asc | 3.ª/5.ª | — | raíz-oct, contratiempo | rítm./melód. | staccato | ... |
| Tenso | 0 | creciente | asc | grados | — | hipnótico, contratiempo | rítm./espac. | stacc./sost. | i-i-ii°-i ... |
| Soñador | -1 | suave | ola | 3.ª/5.ª | poco | arpegio, raíces | espac./melód. | arp./sost. | ... |
| Groovy | +1 | — | ola | grados | poco | caminante, contratiempo, rodante | rítmico | staccato | ... |
| Profundo | -1 | media | libre | grados | nada | contratiempo, hipnótico, rodante | espaciado | sostenido | ... |
| Romántico | -1 | media | ola | 3.ª/5.ª | poco | raíces, raíz-oct | melódico | sost./arp. | ... |
| Psicodélico | +1 | ola | saltos | libres | nada | rodante | rítmico | stacc./arp. | i-i-i-i, i-ii°-i-ii° |
| Crudo | +2 | fuerte | saltos | octavas | nada | reverse, rumble, contratiempo, rodante | rítmico | staccato | ... |
| Rave 90s | +2 | fuerte | ola | 3.ª/5.ª | nada | contratiempo, rodante, raíz-oct | rítm./melód. | staccato | i-VI-VII-i ... |

**Cómo se combina:** la emoción propone una lista; el motor se queda con lo que **también** está en la lista de "Variar estilo" del género (`varietyFor`) y **sortea uno con la semilla** (casilla 10 bajo, 11 lead, 12 acordes). Ejemplo: Gabber 90s + Agresivo → bajo ∈ {rodante, contratiempo} al azar; Hard techno + Oscuro → bajo ∈ {rodante, rumble}.

### 3.4 Problemas encontrados en el mapa (lo que hoy NO cambia, se pisa o sale al azar)

**A. No cambian entre géneros ni emociones (deberían):**
1. **Densidad inicial = 0,5 en todas las pistas y todos los géneros** (`InstrumentConfig::density`). El género no la toca; la emoción la mueve solo ±0,08-0,16.
2. **Octava = 0 en todos** (salvo el pito de Newstyle, +24/+14). Un bajo de hard techno y uno de lo-fi salen en el mismo registro (28-52).
3. **Voicing de acordes = tríada por defecto en todos**: no hay "Según género" en esa opción. Boom Bap y Lo-fi dicen en su descripción "acordes de séptima y novena", pero generan tríadas.
4. **Voces del pad = 3 en todos**, registro del lead = "Medio" en todos.
5. **Figura, puntillo, tresillos, agrupación y posición = "no tocar" en todos los géneros.** El galope de la makina, el 3+3+2 del hoover o el shuffle solo aparecen si el usuario los elige o con "Variar: Mucho" (1 de cada 3 veces).
6. **La emoción no toca la batería** (plantilla, patrón, rellenos), **ni el tempo, ni el swing, ni la octava, ni el voicing**. "Oscuro" y "Festivo" en Gabber tienen el mismo kick, clap y hats; solo cambia algo la densidad y la dinámica.
7. **Perfiles casi iguales:** Techno y Acid techno son idénticos salvo tempo, swing 0,05 y el 303; Hardcore y Gabber 90s solo difieren en el estilo del lead; Uptempo y Gabber solo en el rol del synth (que además se pisa, punto B2).

**B. Datos que se pisan o no suenan nunca:**
1. **Líneas `ride` (Techno, Progressive, DnB) y `crash` (Rock) de las plantillas: muertas.** `noteFor("ride")` se convierte en cymbal, y el cymbal tiene código propio que ignora la plantilla (`drums()` ~l.460). No existe pieza "ride".
2. **Rol del synth en Hardcore, Gabber 90s y Uptempo: muerto** (Calidad mide "A: Rol = Stab" y "Rol extra = Hoover" a la vez). `genreExtra` pone "Rol extra = Hoover" y `applySynthExtras` borra lo generado y escribe el hoover. El "stab" o "riff" del perfil no llega a sonar.
3. **Redobles de la familia hardcore se anulan en la parte por defecto.** `genreExtra` pone redoble del kick y build-up de snare, pero `Arrange::partSettings(Groove)` llama a `noFills()` y los pone en "No". Groove es la parte por defecto (`part = 0`), así que lo que el README promete para Gabber 90s ("redoble de kick y build-up de snare al final de frase") solo sale en Build-up. **Confirmado con los datos de Calidad** (`calidad-ajustes.csv`: Gabber 90s, Según género → Kick "Redoble antes del cambio" = No y Snare "Build-up" = No en las 8 variaciones; el CSV lo marca como origen "genero" cuando en realidad lo pone la parte Groove).
4. **Recetas de variación atadas al número:** la variación 1 es siempre la base, la 2 siempre "relleno", la 7 siempre "redoble"... Con 4 variaciones nunca salen "acentos y fantasmas", "redoble" ni "relleno y síncopas".
5. **Ritmo del hoover al azar:** sostenido / 3+3+2 / 3+3+3+3+2+2 se sortea con `rng.nextInt(3)` si la densidad está entre 0,3 y 0,7 (Rhythm.cpp ~l.1075). **Confirmado por Calidad**: en Gabber 90s el synth da 16 o 96 notas según la variación (16 16 96 16 96 16 16 96) con los mismos ajustes.
6. **"Contorno ascendente/descendente" ordena las notas de cada compás** (Rhythm.cpp ~l.968): crea escalas mecánicas y rompe el motivo; no es un contorno de frase.

**C. Lo que sale al azar (con qué semilla):**

| Qué | Cómo | Semilla | ¿Lo ve el usuario? |
|---|---|---|---|
| Semilla de cada variación | `rng.nextInt64()` del procesador (juce::Random sembrado con la hora) | reloj | **No** (se guarda en la variación, no se enseña) |
| Emoción con "Al azar" | `Mood::plan`, baraja las del género | rng del procesador | Sí (nombre de la tarjeta) |
| Movimiento del bajo, estilo del lead, ritmo de acordes (si la emoción deja varios) | `slotRandom(seed, 10/11/12)` | semilla variación | Sí, en la descripción de la tarjeta |
| Progresión automática | 1 de 6 progresiones (o 1 de 2-4 de la emoción) | semilla variación | Solo como texto "Am F C G" |
| Golpes de batería no ancla | probabilidad de la plantilla × densidad | `trackSeed(seed, Drums)` | No |
| Rolls de hat trap/drill | p = densidad × 0,3 por tiempo | idem | No |
| Figura del arpegio del bajo (3-6 notas) y % de quintas del rodante (10-35 %) | `bass()` | semilla pista | No |
| Motivo del lead (duraciones, saltos −3..+3, silencios) | `motif()` | semilla pista | No |
| Figura del pluck (4-8 notas, 15 % octava) y huecos del compás | `pluck()` | semilla pista | No |
| Riff del synth (offsets), contramelodía, motivo del pito | `synth()` | semilla pista | No |
| Ritmo del hoover | `rng.nextInt(3)` | semilla pista | No |
| "Libre": plantilla de batería | `styleTemplates()[rng]` | semilla pista | No |
| "Variar: Mucho" (contorno, intervalos, forma, frase, agrupación 1/3, extras de percusión) | `slotRandom(seed, 20-59)` | semilla variación | Sí (parte) |

Conclusión: **el azar está bien encapsulado por semilla (es reproducible dentro de una sesión) pero es invisible y no se puede fijar**. En 2.0 cada valor lleva su origen en la traza (§5.1).

### 3.5 Lo que dicen los MIDIs de Pablo (medido con un lector propio, `/tmp/motor-scripts/groove.py`, solo lectura)

| Archivo | Hallazgo útil para el motor |
|---|---|
| 190 - Clap / Hats / Snare Build, 162 Hardcore Fm (multipista), Kick Variaciones, Bajo techno | **Cuantizados y con velocity plana (105-110)**: sirven como **plantillas de posición** (qué semicorcheas se usan), **no** para groove de tiempo ni de velocity. Kick Variaciones: 17 % en cada tiempo y golpes extra en 9-11 y 13-15 → base para "kick roto/galope hardcore". Bajo del 162: 42 % en el 1 y 42 % en la última semicorchea (empuje antes del compás). |
| Riff 3-3-3-3-2-2 y Hoover Riff (190) | Células exactas 0-3-6-9-12-14 y 0-3-6-8-11-13/14: confirman las agrupaciones que ya existen; deberían ser **el valor por defecto** del synth/lead en gabber, no un azar. |
| Pack ADAPTIVE (40 hats, 110-175 BPM) | **Sí tienen curva de velocity** (p. ej. 79-37-65-6-97-96-99...) y rolls en tresillo/fusa: valen para **plantillas de humanización y rolls** de hats. |
| 165 - lead 1 humanizado | Curva de acento: 111 en el 1, 94-96 en los tiempos, 74-82 en contratiempos; microtiempo ±8 % de semicorchea → plantilla de humanización de lead. |
| Martillo Seco (FL Mobile) | Microtiempo real (desv. 0,22 semicorchea) y velocity 95-100: humanización "tocado a mano". |
| Melodías de hardstyle (remakes comerciales) | **Solo estadística** (contornos, longitudes de frase, intervalos); no copiar notas: el catálogo ya avisa de que son solo para uso personal o referencia. La prueba de originalidad de v1 debe mantenerse. |

---

## 4. Estado del arte 2025-2026 y qué es aplicable (offline, gratis, C++/ONNX, 16 GB)

| Referencia | Qué hace | Técnica aprovechable | ¿Aplicable? |
|---|---|---|---|
| **Scaler 3** (Plugin Boutique, 2025) | Páginas Browse/Create/Arrange; carriles de acordes, melodía, bajo y "Motions" (frases, bajos) atados a la progresión; standalone y aloja plugins **[verificado (MusicRadar NAMM 2025; foro Scaler)]** | Todo cuelga de **una progresión maestra**; "Motions" = biblioteca de figuras que se adaptan a cada acorde. Usuarios critican que el flujo de motions es menos intuitivo que el de Scaler 2. | Sí: es exactamente nuestro "plan → capas". Lección de UI: no multiplicar carriles (coincide con Pablo). |
| **Captain Plugins Epic** (Mixed In Key) | Chords, Melody, Deep (bajo), Beat; la "Idea Tool" separa una melodía en ritmo, pasos, saltos y uso de escala y regenera manteniendo las notas bloqueadas **[verificado (mixedinkey.com)]** | **Separar ritmo y alturas** y regenerar solo una de las dos; bloquear notas sueltas. | Sí, en C++ puro. |
| **Orb Producer 3 → LANDR Composer** | Acordes, melodía ("lyrical": anacrusas y conducción de voces), bajo que analiza la armonía, arpegios **[verificado (LANDR; KVR)]**; reseñas: bajo "demasiado aleatorio" | Anacrusas, conducción de voces; aviso: el azar sin crítico da grooves pobres. | Sí (las reglas); el aviso justifica el crítico interno. |
| **Cthulhu (Xfer) / Phrasebox (Audiomodern)** | Memoria de acordes + arpegiador; secuenciador de frases con aleatorización por capas **[supuesto: no verificado en esta búsqueda]** | Arpegiador por patrones editables; aleatorizar con límites por capa. | Sí. |
| **Magenta RealTime / RT 2** (Google) | Modelo en vivo de **audio**; RT 2 acepta MIDI como control, 2,4 B parámetros, motor C++, apps para macOS Apple Silicon **[verificado (huggingface.co/google/magenta-realtime-2; magenta.github.io)]** | Ninguna directa: genera audio, no MIDI, y no hay versión Windows. | **No** en 2.0. |
| **Magenta GrooVAE** | Humaniza baterías cuantizadas (aprendido de 15 h de batería real) **[verificado (magenta.tensorflow.org/groovae)]** | Idea: plantilla de microtiempo y velocity por estilo. Para hardcore basta con plantillas estadísticas propias. | Plantillas propias: sí. Modelo: opcional, export ONNX no oficial **[supuesto]**. |
| **Anticipatory Music Transformer** (Stanford) | Infilling: acompañamiento para una melodía, rellenar entre principio y final; 128 M / 360 M / 780 M parámetros, contexto 1024 tokens, entrenado en Lakh MIDI **[verificado (arXiv 2306.08620)]** | "Rellena este hueco" y "acompaña esta melodía": encaja con Tu melodía y con la pista fijada. 128 M cabe de sobra en 16 GB; exportarlo a ONNX y correrlo en CPU **[supuesto]** (solo hay port a WebGPU publicado). | Fase experimental. |
| **MIDI-GPT** (Metacreation) | Infilling por pista y compás con controles de densidad, polifonía y duración; plugin para REAPER open source; licencia del modelo CC BY-NC **[verificado (arXiv 2501.17011; HF Metacreation/MIDI-GPT)]** | Controles de atributos = nuestros controles; uso personal compatible con NC. | Experimental (como el anterior). |
| **MusicLang Predict** | LLaMA2 tipo llama2.c, pensado para CPU y plugins, control de acordes por compás; código GPL-3, modelos con licencia propia **[verificado (HF musiclang; PyPI)]** | Formato "acorde por compás" como condicionamiento. | Experimental; llama2.c es C puro (fácil de incrustar) **[supuesto]**. |
| **AIVA** | Composición completa en la nube por estilos **[conocido, no verificado ahora]** | Ninguna (nube, de pago). | No. |
| **Basic Pitch** (Spotify) | Ya integrado en v1 (ONNX, Apache 2.0) **[código]** | = | Sí, ya está. |
| **MuScriptor** (Kyutai/Mirelo, 2026) | Transcripción multiinstrumento a MIDI; small 100 M, medium 300 M, large 1,3 B; **CC BY-NC 4.0**; paquete Python **[verificado (HF MuScriptor; muscriptor.kyutai.org)]** | Separar instrumentos de un tema completo (Basic Pitch solo hace uno). | Uso personal sí (NC); requiere export ONNX propio o Python → fase 4, "2.ª opción" como pedía el roadmap. |

**Conclusión técnica:** lo que más mejora la calidad hoy no es un modelo grande sino **(1) coherencia entre capas, (2) motivos con desarrollo, (3) un crítico que descarta lo flojo y (4) plantillas sacadas de MIDIs reales**. Todo eso es C++ puro, determinista y en milisegundos. Los modelos de infilling quedan como un "botón extra" opcional en fase 4.

---

## 5. Mejoras del motor (más procesos internos, menos controles)

### 5.1 Estilo como datos + traza de cada valor (base de todo lo demás)

- Cada género pasa a ser un **archivo de estilo** (`Resources/estilos/gabber-90s.json`, embebido en el binario) con, por instrumento: rango de tempo, densidad, octava, registro, voicing, figura y agrupación por defecto, movimiento del bajo, patrón de batería por pieza (probabilidad + velocity por paso), rellenos, swing, humanización, y **variantes por emoción** (deltas: "Oscuro: −1 octava en lead, kick sin anticipaciones, menos open hat").
- Hoy esos valores están repartidos en 5 sitios (`styleTemplates`, `genreFor`, `varietyFor`, `genreRhythm/genreExtra`, `Mood::all`). Unificarlos elimina las contradicciones de §3.4 y hace que **la "lista de patrones por género con el valor real" salga directamente del archivo**.
- **Traza:** el motor devuelve, con cada variación, la tabla de valores efectivos con su **origen**: `estilo`, `emoción`, `parte`, `usuario`, `descripción`, `azar(semilla, casilla)`, `crítico`. La UI la enseña en "¿Por qué suena así?" y Calidad la usa para comprobar que cambia con género y emoción (formato en `decisiones.md`).
- Semilla visible: "Semilla 48213 · copiar · fijar". Fijar semilla + cambiar emoción = misma idea con otro color.

### 5.2 Generación por capas con coherencia

Orden fijo y cada capa **lee las anteriores**:
1. **Plan**: compases, parte, curva de energía y tensión por compás (§5.4), progresión con cadencia, frase (4/8/16).
2. **Groove** (batería): plantilla del estilo × energía del compás; rellenos solo donde el plan pone "fin de frase".
3. **Bajo**: sobre el kick (evitar/seguir/cola), raíz del acorde del plan, aproximaciones al cambio de acorde.
4. **Armonía** (acordes/pad): voicing con conducción de voces, **evitando el registro del bajo y del lead** (hoy cada uno elige su rango sin mirar a los demás).
5. **Lead/hook**: motivo (§5.3) que deja huecos donde el groove está más cargado.
6. **Respuesta** (pluck/synth): call & response con el lead (suena en los huecos del lead, o dobla el motivo a la octava/tercera).
7. **Mezcla de notas**: comprobación de choques (la `avoidClashes` de hoy, aplicada siempre y no solo con pistas fijadas) y reparto de velocities por rol.

### 5.3 Motivos y desarrollo (lead, synth, pluck)

- **Motivo** = ritmo (1-2 tiempos) + contorno (intervalos relativos) generados por separado (como Captain Melody).
- **Desarrollo** por plantillas de frase: AABA, AAAB, ABAB, pregunta-respuesta; transformaciones: transportar al acorde, inversión, retrogradación, aumentación/disminución, cambiar solo la cola, secuencia (repetir subiendo un grado).
- **Contorno de frase real**: arco (sube hasta el 60-70 % de la frase y baja), descendente por grados (melancólico), saltos al principio y grados al final; nota más alta una sola vez por frase.
- **Cadencias**: el último compás de cada frase acaba en nota del acorde (tónica/quinta en la frase final, tercera o quinta en la intermedia, "pregunta" acaba en grado inestable).
- **Reglas de "cantabilidad"** (de la skill mc-melody / teoría clásica): tras un salto > 4.ª, vuelta por grado en sentido contrario; notas fuertes = notas del acorde; notas de paso en partes débiles; límite de repeticiones seguidas por género (alto en hardcore/hipnótico, bajo en pop).
- Hardcore: las células 3+3+2 y 3+3+3+3+2+2 (confirmadas en los MIDIs de Pablo) pasan a ser **figuras rítmicas por defecto** del hoover/riff, con el contorno sobre ellas.

### 5.4 Energía y tensión por parte

Curva por compás (0-1) para energía (densidad, velocity, pistas activas) y tensión (disonancia permitida, notas fuera del acorde, registro). Ejemplos: Build = rampa 0,4→1 con redoble y riser y **tensión máxima en el último tiempo** (silencio o dominante); Drop = 1 constante, tensión media; Break = 0,3 con tensión alta en los acordes (sus, 7.ª). El "Tema entero" usa la curva completa de la canción, no secciones sueltas.

### 5.5 Humanización por estilo (groove templates)

- Plantillas de **posición** (de los MIDIs cuantizados de Pablo y las tablas actuales), de **velocity por paso** (pack ADAPTIVE, lead humanizado) y de **microtiempo** (Martillo Seco) por estilo.
- Hardcore/gabber/hardstyle: microtiempo **0** en kick (rejilla dura), velocity alta y plana en kick, curva en hats; lo-fi/boom bap: hats y snare retrasados 5-15 ms, swing 12-20 %.
- Comando interno "Extraer groove de un MIDI" (de Tu melodía o de FL): genera una plantilla nueva que se guarda como preset.

### 5.6 Variaciones con distancia controlada

- Sustituye "Variar estilo" y las recetas fijas por **distancia** 0-1 respecto a la variación base: 0,1 = solo adornos (relleno, fantasmas); 0,3 = cambia el ritmo de una capa; 0,6 = cambia motivo y movimiento del bajo; 1 = otra idea con el mismo plan armónico.
- Las recetas actuales (relleno, síncopas, corte, pregunta y respuesta, fantasmas, redoble) se conservan como **operaciones de variación** que el crítico combina, ya no atadas al número de tarjeta.
- "Variar desde esta": botón (y herramienta MCP) que genera 8 hijas de una variación elegida con la distancia pedida.

### 5.7 Crítico interno (puntuación y selección)

Genera 24-32 candidatas (milisegundos) y elige 8 con puntuación + diversidad. Medidas (todas calculables en C++):
- **Encaje armónico**: % de notas fuertes en el acorde; choques de semitono entre pistas.
- **Groove**: coincidencia con la plantilla del estilo (distancia de posiciones), kick-bajo sin solapes si el estilo lo pide.
- **Melodía**: entropía de clases de altura (ni monótona ni caótica, rango por género), saltos resueltos, repetición de motivo (autosimilitud 0,4-0,8), cadencia final correcta, rango usado.
- **Densidad** dentro del rango del estilo y de la energía del compás.
- **Originalidad**: distancia a los MIDIs de referencia (la prueba de v1, ahora en tiempo real) y entre las 8 elegidas (diversidad mínima).
- Puntuación visible como 1-5 estrellas en la tarjeta, con el motivo ("buen gancho", "bajo pisa el kick") — opcional.
- Las métricas (pitch-class entropy, groove similarity) se usan en la literatura para comparar generadores **[verificado (búsqueda: estudio Markov vs RNN; Herremans)]**.

### 5.8 Modo fácil: qué decide el motor solo

Entradas mínimas: **género**, **emoción** (o "sorpréndeme"), **parte**, botón **Generar**. Todo lo demás lo decide el estilo + emoción + crítico: tempo dentro del rango, tonalidad (la última usada o la típica), compases (4 en loops, 8 en build/drop), pistas del género, densidades, octavas, figuras, agrupaciones, swing, humanización, progresión. Controles de segundo nivel opcionales: "más/menos notas", "más/menos energía", "otra parecida" (distancia 0,2), "otra distinta" (0,7). La interfaz avanzada actual sigue existiendo como modo avanzado (todo lo de §2).

### 5.9 IA: dónde aporta y dónde no

| Herramienta | Uso en 2.0 | Por qué |
|---|---|---|
| Motor de reglas + crítico | Genera todas las notas por defecto | Gratis, offline, instantáneo, reproducible. |
| Ollama qwen2.5:3b | **Texto → ajustes** (JSON con esquema: género, emoción, energía, opciones de pista) y, opcional, elegir entre candidatas descritas en texto | Un 3B escribiendo notas da resultados flojos; entendiendo frases libres ("como un remember de 2002 pero más oscuro") es útil. |
| Claude (plan de Pablo, MCP) | Director: pedir partes, comparar variaciones con la traza, ajustar opciones, escribir variaciones especiales (`enviar_variaciones`), operar FL por el bridge | Sin coste por generación. |
| ONNX infill (AMT 128M / MIDI-GPT / MusicLang) | Experimental: "rellenar este compás", "acompaña mi melodía" | Mejora real en armonía/acompañamiento, pero pesa (descarga de cientos de MB) y hay que exportarlo. |

### 5.10 Desde audio
Se mantiene Basic Pitch. MuScriptor como 2.ª opción solo para uso personal (CC BY-NC) y cuando haya export ONNX o binario sin Python **[supuesto]**; si no, queda documentado como "usar fuera del plugin y arrastrar el .mid".

### 5.11 Mejoras priorizadas

| # | Mejora | Impacto | Esfuerzo | Fase |
|---|---|---|---|---|
| 1 | Estilo como datos + traza + semilla visible (§5.1) | **Muy alto** (pedido 6 de Pablo, base de todo) | Medio | 1 |
| 2 | Arreglar §3.4-B (ride/crash muertos, hoover que pisa el rol, redobles anulados en Groove, recetas por número) | Alto | Bajo | 1 |
| 3 | Valores por género que hoy son fijos: densidad, octava, voicing, figura/agrupación por defecto (§3.4-A) | Alto | Bajo-medio | 1 |
| 4 | Emoción que también toca batería, swing, registro y tempo dentro del rango | Alto | Medio | 2 |
| 5 | Crítico interno 32→8 con diversidad (§5.7) | **Muy alto** | Medio | 2 |
| 6 | Generación por capas con lectura cruzada (§5.2) | Muy alto | Medio-alto | 2 |
| 7 | Motor de motivos con desarrollo y cadencias (§5.3) | Muy alto (lead, synth, pluck) | Alto | 2 |
| 8 | Operaciones de envío y troceado (§6) | Alto (integración) | Medio | 2 (motor) / 3 (FL) |
| 9 | Camino de vuelta desde FL (§6.5) | Alto | Medio | 3 |
| 10 | Variaciones por distancia + "Variar desde esta" (§5.6) | Alto | Medio | 2 |
| 11 | Curvas de energía/tensión por parte (§5.4) | Medio-alto | Medio | 3 |
| 12 | Groove templates de los MIDIs de Pablo + "extraer groove" (§5.5) | Medio-alto | Medio | 3 |
| 13 | Modo fácil (§5.8) | Alto (pedido de Pablo) | Bajo en motor (todo lo decide el estilo) | 2 |
| 14 | Ollama como intérprete de texto (§5.9) | Medio | Bajo | 3 |
| 15 | Infill ONNX experimental; MuScriptor | Medio | Alto | 4 |

---

## 6. Operaciones de envío y camino de vuelta

El motor **no escribe en FL**: produce **clips** (lista de notas con tiempo en PPQ, duración, nota, velocity, canal destino) y la capa FL (Arquitectura) los aplica por el bridge. Así las operaciones se prueban sin FL.

### 6.1 Clip y unidades
`Clip { pista, notas[], compases, ppq, tempo, tonalidad, origen{variacion, semilla, hash} }`. Internamente el motor trabaja con 96 pasos por compás (24 por negra); `toClips` reescala a los ticks por negra (PPQ) que pida la capa FL (el PPQ del proyecto de FL lo lee Arquitectura por el bridge; no se supone ninguno).. Toda operación devuelve un Clip nuevo (no destruye).

### 6.2 Modos de envío (sobre el contenido actual del canal/pattern destino)
| Modo | Qué hace | Detalle musical |
|---|---|---|
| **Sustituir** | Borra las notas del canal en el pattern y pone el clip desde el compás 1 | Por defecto. La capa FL guarda antes una copia (deshacer). |
| **Pegar detrás** | Coloca el clip después de la última nota existente, **redondeado al siguiente compás** (o al siguiente múltiplo de la frase si se elige "a frase") | Si el pattern estaba vacío = sustituir. |
| **Pegar delante** | Desplaza lo existente a la derecha la longitud del clip (en compases enteros) y pone el clip al principio | Útil para meter un build delante de un drop. |
| **Pegar en la posición** (extra) | En el compás N, mezclando o reemplazando solo ese tramo | Para relleno de un compás. |

### 6.3 Trocear (slicer musical)
"Trocear" = cortar el clip en trozos iguales y recomponerlo, como un slicer de audio pero con notas:
- **Tamaño del trozo:** 1 compás, 1/2, 1 tiempo (negra), 1/8, 1/16 (o "N trozos por compás").
- **Notas que cruzan el corte:** se acortan al final del trozo; opción "re-atacar" (la nota sostenida vuelve a sonar al inicio del trozo siguiente si sigue sonando) — necesario para pads y bajos largos.
- **Operaciones sobre los trozos:**
  - *Reordenar* por patrón (1-2-1-3, 1-1-2-2, inverso 4-3-2-1, aleatorio con semilla).
  - *Stutter / beat repeat:* repetir el trozo k veces (2, 3, 4) dentro de su hueco, con caída de velocity y opción de acelerar (1/8 → 1/16 → 1/32) al final de frase.
  - *Gate:* trocear notas largas en semicorcheas que pierden fuerza (la variación "Troceada" de Tu melodía pasa a ser una operación general).
  - *Reverse:* invierte el orden de las notas dentro del trozo.
  - *Medio tiempo / doble tiempo* del trozo.
  - *Huecos:* silenciar trozos (corte antes del drop).
- **Alcance:** una pista o **todas a la vez con el mismo patrón** (para que batería y bajo sigan alineados).
- Resultado: una variación nueva "Troceada 1-2-1-3 · 1/8" con su traza, que se puede enviar con cualquier modo de 6.2. También devuelve los trozos por separado (`trozos[]`, un Clip por trozo) para la opción de Arquitectura "un trozo por pattern".

### 6.4 Envío múltiple
"Enviar todo": cada pista a su canal (mapa pista→canal guardado en el estado del plugin; lo propone la capa FL por nombre de canal) con el mismo modo; la percusión, por pieza a su canal o el kit a un canal FPC.

### 6.2 bis Regla exacta de `compose` (para replicarla en Python dentro del `.pyscript`)
Arquitectura confirma que **solo el script del piano roll ve las notas actuales** (arquitectura.md §2.3), así que la regla se escribe para poder copiarla en ~30 líneas de Python; Calidad comprueba que C++ y Python dan lo mismo. Ticks a 96 por negra; `B` = ticks de un compás (4/4: 384); `F` = compases de la frase (4 por defecto).
- `fin(actual)` = máximo de `t + dur` de las notas actuales (0 si no hay).
- **sustituir:** resultado = nuevo.
- **detrás:** `L = techo(fin / B) * B` (con redondeo "a frase": `techo(fin / (F*B)) * F*B`); resultado = actual + nuevo desplazado `L`.
- **delante:** `L = nuevo.compases * B`; resultado = actual desplazado `L` + nuevo.
- **en compás N:** `o = (N-1) * B`; si "reemplazar tramo": se quitan las notas actuales que empiezan en `[o, o + nuevo.compases*B)` y se acortan las que entran sonando; resultado = actual + nuevo desplazado `o`.
- Nunca se cuantiza ni se cambia velocity de lo que ya estaba; las notas iguales (mismo tick y altura) se quedan una sola vez (gana la nueva).

`isStepGrid(Clip)` = true si es percusión y todas las notas caen en múltiplos de 1/16 (24 ticks), sin microtiempo y como mucho una nota por pieza y paso (pedido de Arquitectura para elegir step sequencer o piano roll).

### 6.5 Camino de vuelta (piano roll → plugin)
1. La capa FL obtiene las notas del canal/pattern y las pasa al motor como Clip + qué pista era. Según Arquitectura (§2.1-2.2, **verificado**: la API de scripting no lee notas del piano roll): batería en 1/16 se lee del step sequencer; melódicas, con un `.pyscript` "Enviar a Rhythm AI" (pendiente de la prueba P-03) o, si falla, con "Export as MIDI file" o releyendo el `.flp` guardado. Para el motor da igual el camino: siempre recibe un Clip.
2. El motor las cuantiza a la rejilla fina **sin perder microtiempo** (guarda el desplazamiento) y calcula la diferencia con el Clip enviado (por el hash del `origen`): notas añadidas, quitadas, movidas.
3. Crea una variación **"Editada en FL"** hija de la original: conserva ajustes, semilla, emoción y parte; las pistas no tocadas quedan igual.
4. Esa pista queda **fijada** automáticamente (para que regenerar no la pise) y su armonía pasa a mandar (lógica de "pista fijada" de v1).
5. Si no hay `origen` (notas hechas a mano en FL), entra como "Tu melodía" con su análisis y sus 8 variaciones.

---

## 7. Pendientes del motor

### 7.1 Revisión por instrumento (lo pendiente de v1)

| Instrumento | Problemas vistos en el código | Propuesta |
|---|---|---|
| **Kick** | Plantilla igual para todas las emociones; "roto/galope" solo si se elige; afinado a raíz bien en hardcore. Variante de "Kick Variaciones" de Pablo (golpes en 9-11 y 13-15) no existe | Patrones por emoción (Agresivo: anticipación en el 4; Oscuro: sin extras); patrón "variaciones hardcore" de los MIDIs de Pablo; redoble al cambio que sí salga en drop/groove cuando el estilo lo pide (por frase de 8, no en cada loop) |
| **Acordes** | Tríada por defecto en todo; voicing sin mirar el registro del bajo/lead; staccato usa el mismo `rhythm()` que el synth | Voicing por género (7.ª/9.ª en lo-fi/boom bap/house, quinta en gabber, sus en hardstyle break); ritmo por estilo (stabs house en contratiempo, offbeat en hardcore) |
| **Lead** | `motif()` es paseo aleatorio por la escala; "contorno" ordena notas; tres controles solapados (Repetir motivo, Forma, Frase) | Motor de motivos (§5.3); un solo control "Forma" |
| **Pluck** | Figura 4-8 al azar, ritmo de compás al azar, sin relación con el lead | Capa de respuesta (§5.2): arpegio en los huecos del lead; patrón por estilo |
| **Synth** | Hoover pisa el rol en la familia gabber; ritmo del hoover al azar; riff con offsets al azar | Rol por género y por parte (hoover en drop, stab en build); ritmo del hoover del estilo (3+3+2 / 3+3+3+3+2+2 según el MIDI de Pablo) |
| **Pad** | 3 voces fijas; densidad decide reataques | Voces por género; pad que sube de registro en el break; pedal opcional por emoción |
| Bajo (hecho en v1) | Rumble siempre en la tónica (no sigue el acorde); rango 28-52 | Rumble que siga a la raíz del acorde (pendiente anotado); rango más grave por género (hard techno/hardstyle −12) |

### 7.2 Duplicados en datos/MCP (confirmados en el código)
| Duplicado | Dónde | Propuesta 2.0 |
|---|---|---|
| **5 formas de redoble**: interruptor "Redobles" del kit (`instruments[Drums].toggle`), opción común "Redobles" (+ velocidad), kick "Redoble antes del cambio", snare/clap "Build-up", tom "Fill al final de frase" (+ receta de variación "redoble") | Song.cpp, Rhythm.cpp | Un solo concepto **"Relleno de fin de frase"** a nivel de kit (cuándo: nunca/fin de frase/build) + por pieza solo "quién lo toca" y "velocidad" |
| **Frase vs Forma vs Repetir motivo** (lead) | `RPhrase`, lead extra 2, lead toggle | Un control **Forma** (AAAB, ABAB, pregunta-respuesta, libre) |
| **Rol (synth A) vs Rol extra** | Song.cpp synth optionA, Rhythm.cpp synth extra 0 | Una lista **Rol**: riff, stab, contramelodía, pito, hoover, riff de una nota, acid, stab de rave |
| **2 "Patrón" del kick** (pieza: según/simple/complejo; extra: cuatro al suelo/roto/medio tiempo/doble bombo/galope) | `PieceConfig::pattern`, kick extra 0 | **Patrón** (estilo de patrón) + **Complejidad** (simple/normal/complejo) |
| **2 "Posición"** (común: contratiempo, retrasado...; snare/open hat: 2 y 4, solo en el 3...) | `RPosition`, extras | "Desplazamiento" (común) y "Dónde cae" (pieza) |
| **Seguir kick vs Evitar el kick** (bajo) | bajo toggle, bajo extra 2 | Un control **Relación con el kick**: seguir / evitar / cola (rumble) / libre (el README ya dice que la UI las junta; en datos y MCP siguen separadas) |
| "Swing del kit" antiguo (bajo optionB de Drums) | Song.cpp `{"Recto","Ligero","Marcado"}` | Eliminar (ya migrado a swing global) |

### 7.3 Otros
- Ollama no admite pistas fijadas en "cambios al momento"; en 2.0 todas las variaciones (también las de IA) se guardan como notas + traza y se pueden variar.
- Escala pentatónica en `fromDegrees` usa la escala de 7 notas equivalente: correcto, pero el lead debe respetar la pentatónica (comprobar en Calidad).

---

## 8. API que ofrece el motor

El motor es una **librería C++ sin interfaz** (`rhythm::engine`), igual en VST3, standalone, pruebas y MCP. Nombres provisionales; los contratos de transporte los fija Arquitectura.

### 8.1 Tipos
```
Request        { estilo, emocion|"sorpresa", energia?, parte, compases?, tempo?, tonalidad?, acordes?,
                 pistas{id: {activa, fijada, overrides{...}}}, distancia?, semilla?, cantidad=8, modo:"facil"|"avanzado" }
Variation      { id, nombre, semilla, padre?, pistas[Clip], acordes, tonalidad, tempo, parte, emocion,
                 puntuacion{total, motivos[]}, traza[TraceRow] }
TraceRow       { pista, ajuste, valor, origen: "estilo"|"emocion"|"parte"|"usuario"|"descripcion"|"azar"|"critico",
                 detalle (p. ej. "semilla 48213 casilla 10, entre {rodante, contratiempo}") }
Clip           { pista, ppq, compases, notas[{t, dur, nota, vel, micro}], origen{variacion, semilla, hash} }
SendOp         { modo: "sustituir"|"detras"|"delante"|"en", compas?, redondeo:"compas"|"frase" }
SliceOp        { tamano: "1/1"|"1/2"|"1/4"|"1/8"|"1/16", operacion: "reordenar"|"stutter"|"gate"|"reverse"|"medio"|"doble"|"huecos",
                 patron?, repeticiones?, reatacar?, alcance:"pista"|"todas", semilla? }
```

### 8.2 Funciones (para la UI y la capa FL)
| Función | Qué devuelve | Quién la usa |
|---|---|---|
| `generate(Request)` | 8 `Variation` con traza y puntuación | UI, MCP |
| `regenerateTrack(Variation, pista, cambios)` | misma variación con esa pista rehecha (misma semilla) | UI (cambios al momento) |
| `vary(Variation, distancia, n=8)` | hijas | UI "Variar desde esta", MCP |
| `explain(Variation)` | tabla de traza | UI "¿Por qué suena así?", Calidad, MCP |
| `styleTable(estilo, emocion?)` | valores efectivos por instrumento sin generar | Calidad, documentación, MCP |
| `liveTweak(Variation, densidades, swing)` | variación tal como suena | UI |
| `toClips(Variation, pistas, ppqDestino)` | Clips listos para FL | capa FL |
| `compose(clipActual, clipNuevo, SendOp)` | Clip resultante | capa FL (sustituir/detrás/delante) |
| `slice(Variation|Clip, SliceOp)` | nueva variación/clip | UI, MCP |
| `importEdited(Clip, origen?)` | variación "Editada en FL" (o Tu melodía si no hay origen) | capa FL |
| `isStepGrid(Clip)` | si la pieza cabe en el step sequencer | capa FL |
| `diff(clipEnviado, clipLeido)` | notas iguales / añadidas / borradas / movidas / con otra velocity o duración (lo pide Diseño para la pantalla "Traer") | UI, capa FL |
| `setContext(FlSnapshot, AnalysisFrame)` | (entrada) tempo, compás, canales y análisis del audio del mixer (onsets, kick real, croma, energía) que ofrece Arquitectura: el motor puede seguir el kick real y proponer la tonalidad del proyecto | capa FL |
| `fromMelody(Source, opciones)` | 8 variaciones de Tu melodía | UI, MCP |
| `fromAudio(archivo, tipo)` | conversión (ya existe) | UI |
| `score(Variation)` | puntuación y motivos | crítico, pruebas |

### 8.3 Herramientas MCP nuevas (además de las 18)
`explicar_variacion`, `tabla_de_estilo`, `variar_desde`, `trocear`, `enviar_a_fl` (pista→canal, modo), `traer_de_fl` (canal/pattern → variación). Las dos últimas las implementa la capa FL llamando a `toClips/compose` e `importEdited`.

---

## 9. Plan por fases (motor)

| Fase | Contenido | Criterio de "hecho" |
|---|---|---|
| **1. Datos y verdad** (1-2 semanas) | Archivos de estilo con todos los valores actuales (sin cambiar el sonido); traza y semilla visible; `styleTable`; arreglar §3.4-B; quitar duplicados en datos (§7.2) manteniendo compatibilidad de presets | Calidad genera la tabla por género×emoción y ve el origen de cada valor; ningún valor "muerto"; pruebas de v1 en verde |
| **2. Calidad musical** (3-4 semanas) | Valores por género (densidad, octava, voicing, figuras); emoción en batería/swing/registro; generación por capas; motivos; crítico 32→8; distancia de variación; modo fácil; `compose` y `slice` | Comparativa a ciegas con Pablo (v1 vs 2.0) en 5 géneros; métricas del crítico mejores que v1 en las pruebas |
| **3. Integración FL y groove** (2-3 semanas, con Arquitectura) | `toClips/importEdited` probados con el bridge; groove templates de los MIDIs de Pablo; curvas de energía por parte; Ollama como intérprete de texto | Enviar/traer en FL real con los 4 modos; ida y vuelta sin perder ajustes |
| **4. Experimental** | Infill ONNX (AMT 128M o MIDI-GPT), MuScriptor | Solo si el tiempo de respuesta en el PC de Pablo es < 10 s y mejora en la escucha |

---

## 10. Encaje con los demás departamentos (leído al final: arquitectura.md, diseno.md, decisiones.md, calidad-ajustes.csv; `calidad.md` aún no existía al cerrar este informe)

| De quién | Qué dice | Cómo queda en Motor |
|---|---|---|
| Arquitectura | El bridge **no** lee ni escribe notas del piano roll; ida por `.pyscript` generado, vuelta por `.pyscript`/MIDI/`.flp`; batería 1/16 por step sequencer | §6.5 corregido; el motor solo trabaja con Clips y no depende del camino |
| Arquitectura | `toClips(..., 96)`; `compose` replicable en Python; `isStepGrid`; `origen.hash` estable | Añadidos en §6.2 bis y §8.2; el hash = hash de (variación, semilla, pista, notas enviadas) |
| Arquitectura | "Un trozo por pattern" al trocear; la playlist no se puede tocar por API | `slice` devuelve también la lista de trozos por separado (para crear un pattern por trozo) |
| Arquitectura | Ofrece `FlSnapshot` y `AnalysisFrame` | Entrada opcional `setContext`; uso en fase 3 ("seguir el kick real", tonalidad del proyecto) |
| Arquitectura | Las 18 herramientas MCP se mantienen; duplicados como alias obsoletos | Compatible con §7.2 (el motor traduce los valores viejos al cargar) |
| Arquitectura | Nada de esperar a FL en el hilo de mensajes | El motor es puro y sin estado global; se llama desde workers |
| Diseño | Modo Fácil/Completo, 8 variaciones con teclas 1-8, semilla visible y fijable, "Otra parecida/distinta" (0,2/0,7), pantalla "Patrones por género" con marcas G/E/P/U/D/A/C y "Por qué suena así" | Coincide con §5.1, §5.6, §5.8 y el formato de decisiones.md; la pantalla Patrones depende de `styleTable`/`explain` (fase 1 del motor) |
| Diseño | Pide el diff entre lo enviado y lo leído de FL | Añadido `diff()` en §8.2 (lo calcula el motor, que tiene los dos clips por `origen.hash`) |
| Diseño | Panel de pista: Densidad, Octava, Duración de nota, Cómo toca, Swing + "Más ajustes" con nombres unificados | El motor expone esos nombres en `styleTable`; "Cómo toca" = movimiento/rol/estilo según la pista |
| Calidad (CSV) | Medidas reales de 22 géneros × emociones × variar | Confirman §3.4: hoover 16/96 notas al azar, redobles anulados en Groove, densidad 50 y octava 0 en todo, voicing tríada en Gabber. El CSV marca "genero" donde el origen real es la parte: por eso decisiones.md pide la columna `parte` y un único origen |
