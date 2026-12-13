# Rhythm AI · plugin VST3 para FL Studio

## Estado (13 dic 2026)

| Línea | Estado | Dónde |
| --- | --- | --- |
| **Rhythm AI 1** (v1.0.x) | **Cerrada y funcionando.** La última versión es la [v1.0.58](https://github.com/mejoresiagratis-code/rhythm-ai-plugin/releases/tag/v1.0.58). Ya no recibe funciones nuevas; solo se tocaría por un fallo grave. Este README describe esta versión. | Código actual de `main`, [Releases](https://github.com/mejoresiagratis-code/rhythm-ai-plugin/releases) |
| **Rhythm AI 2** (v2.0.x) | **En desarrollo.** Se rehace desde cero integrado en FL Studio (bridge SysEx, envío al piano roll, mixer). La fase Ya, la Fase 0 y la **Fase 1 · Base y verdad** están hechas (v2.0.21, PR #54). **v2.0.25** (PR #56, 12 dic): un solo Rhythm AI; se instala encima de la 1 y abre sus proyectos (probado en el FL de Pablo). **Siguiente: Fase 2 · Envío y mejor música** (4 semanas, versión 2.1.0): plan detallado semana a semana en [docs/2.0/fase-2.md](docs/2.0/fase-2.md); **en marcha desde el 13 dic, solo en VST3** (Standalone aparcado, #62); semana 1 en el PR #59 (borrador). Tras la auditoría del 13 dic, #20, #24, #25 y #27 se reabrieron (tienen partes pendientes) y hay issues nuevos #60 a #65. | [ROADMAP.md](ROADMAP.md), [propuesta completa](docs/2.0/propuesta-completa.html), [hitos](https://github.com/mejoresiagratis-code/rhythm-ai-plugin/milestones) |

Rhythm AI 2 es la evolución de la 1, no un plugin aparte ([ADR 0009](docs/adr/0009-un-solo-rhythm-ai.md), 12 dic): el mismo plugin para FL, el mismo instalador (se instala encima de la 1 y abre sus proyectos), la misma carpeta de datos y un solo servidor para Claude (`rhythm-ai`).

Genera ideas MIDI con IA para varios instrumentos a la vez (batería, bajo, acordes, pad, lead, pluck y synth), cada uno con su propia configuración. Eliges una variación, la escuchas dentro del plugin y **arrastras cada instrumento a su canal de FL Studio**: las notas aparecen en su piano roll.

- **Gratis y en tu PC:** la IA es un modelo local con [Ollama](https://ollama.com). Sin claves ni pagos.
- **Siempre funciona:** si Ollama no está abierto, un motor de reglas genera las variaciones al instante.
- **Musical:** un motor de teoría ajusta todo a la tonalidad, la escala, el rango de cada instrumento y la progresión de acordes.

## 1. Instalar la IA local (una sola vez)

1. Descarga e instala Ollama para Windows desde https://ollama.com/download.
2. Abre una terminal (tecla Windows, escribe `cmd`) y descarga el modelo (unos 2 GB):
   ```
   ollama pull qwen2.5:3b
   ```
3. Ollama se queda abierto en segundo plano. Con 16 GB de RAM puedes probar también `qwen2.5:7b` (más lento, a veces más musical); cámbialo en **Ajustes** dentro del plugin.

## 2. Instalar y actualizar

**Con el instalador (recomendado):** en el repositorio, sección **Releases**, descarga el último `RhythmAI2-Setup-2.0.N.exe` y ábrelo. Instala:
- el VST3 en `C:\Program Files\Common Files\VST3\Rhythm AI.vst3` (el mismo nombre que la 1, para que FL encuentre el plugin en tus proyectos viejos; dentro se ve "Rhythm AI 2")
- la versión independiente (Standalone, opcional) en `C:\Program Files\Rhythm AI`, con acceso en el menú Inicio.

Cada versión nueva se instala **encima** de la anterior: no hay que borrar ni descomprimir nada. Si FL Studio tiene el plugin abierto, el instalador ofrece cerrarlo. La versión instalada se ve arriba a la izquierda del plugin ("Rhythm AI v1.0.N"). Se desinstala desde *Configuración > Aplicaciones*.

La primera vez, en FL Studio: *Options > Manage plugins > Find installed plugins* y aparece como **Rhythm AI** (instrumento). En las actualizaciones basta con volver a abrir FL.

Cada push a `main` compila en GitHub Actions (`.github/workflows/build-windows.yml`), crea el instalador con Inno Setup (`installer/RhythmAI.iss`) y lo publica en Releases.

**Compilarlo en tu PC (opcional):**
1. Instala gratis [Visual Studio 2022 Community](https://visualstudio.microsoft.com/es/vs/community/) con la carga de trabajo **Desarrollo para el escritorio con C++** (incluye CMake).
2. Abre *Developer Command Prompt for VS 2022* en esta carpeta y ejecuta:
   ```
   cmake -B build -A x64
   cmake --build build --config Release --target RhythmAI_VST3
   ```
   La primera vez descarga JUCE (hace falta internet y Git). Para el instalador, instala [Inno Setup 6](https://jrsoftware.org/isinfo.php) y compila `installer\RhythmAI.iss`.

## 3. Usarlo en FL Studio

1. Añade **Rhythm AI** al Channel Rack como instrumento.
2. Barra de arriba: **género** (o escribe el tuyo), tempo (50 a 300 BPM), compases (1, 2, 4, 8, 16 o 32), tónica, escala, variaciones, acordes (vacío = automático, o `Am F C G` / `Lam Fa Do Sol`) y una descripción opcional. Al elegir un género se proponen su tempo y su escala típicos.
   Segunda fila: **Parte** (Intro, Build-up, Drop, Break, Groove, Outro o Tema entero; ver "Partes de la canción"), **Emoción** (las del género, "Al azar" o "Según género"), **Variar estilo** (No / Un poco / Mucho), **Ideas** y lo que el plugin entendió de la descripción (ver "Emoción, variar estilo y descripción").
3. **Pistas** (columna izquierda): interruptor para activar o apagar cada una. Al pulsar una se abre en la rejilla y su barra de opciones aparece encima:
   - **Percusión:** cada elemento (kick, snare, clap, hat, open hat, hit/perc, shaker, tom, cymbal) es una pista propia con densidad, patrón (del género, simple o complejo; en el kick también cuatro al suelo, roto, medio tiempo, doble bombo o galope), nota en FL, sample, **Más** y **Fijar**. **Kit completo** muestra todas juntas, con la densidad del kit al momento y su sonido.
   - **Melódicos:** bajo, acordes, pad, lead, pluck y synth, con densidad (se aplica al momento), octava, dos opciones propias (en acordes el Voicing incluye power chord, sus2, sus4...; en synth el Rol incluye hoover, acid...), sonido, **Más**, **Mono** y **Fijar**. Las opciones en **Según género** hacen lo típico del género (bajo a contratiempo en house, rodante en techno, 808 largo en trap...).
   - **Subgéneros de techno:** Hard techno (150 BPM, bajo rumble: tres golpes de la tónica tras cada kick), Melodic techno (123, bajo arpegiado sobre los acordes), Progressive techno (127, bajo hipnótico a contratiempo en pedal) y Acid techno (135, bajo 303). Cada uno trae su batería, su tempo y sus opciones por defecto; los movimientos de bajo también se pueden elegir a mano en cualquier género.
   - **Variaciones:** la 1 es el patrón base y cada una de las demás añade una idea (relleno al final de frase, síncopas, corte al final, pregunta y respuesta, acentos y fantasmas, redoble), así que nunca salen iguales aunque el estilo sea muy fijo. La tarjeta dice cuál lleva.
   - **FX:** el **Riser**, una nota larga que sube hacia el siguiente "1". Sale al final de frases de 4 u 8 compases (en loops de 1-2 compases solo si eliges su duración). Opciones: duración, dónde termina, nota en FL y sample. Va siempre en su propio .mid, fuera del kit.
   - **Fijar** conserva esa pista al regenerar el resto.
   - **Ver de fondo:** encima de la rejilla, una etiqueta por cada otra pista activa (Kick, Acordes...). Al pulsarla, sus notas se ven en transparente detrás de la pista que editas, solo para mirar (no se editan). Pulsa el **nombre** de una pista en la lista para editarla; la **M** la silencia al escuchar.
4. Pulsa **Generar**. La primera variación con IA tarda más mientras se carga el modelo.
5. Elige una **tarjeta de variación** (están debajo de la rejilla; la miniatura enseña dónde caen las notas. Con **Fijada abajo** se ven siempre; sin fijar se pliegan en una barra que se abre con un clic y se cierra al elegir una) y pulsa **Escuchar** (o la barra espaciadora). El play de FL **no** hace sonar el plugin, para que no se duplique con los .mid que ya arrastraste a sus canales. Si quieres que suene también con el play de FL: **Ajustes** > *Cuándo suena el plugin*.
6. Arrastra el bloque **Arrastra ... a FL** al canal que quieras.
7. **Nuevo** deja el plugin en blanco (ajustes, variaciones, samples y melodía). Si FL lo abre siempre con una configuración vieja, es que se guardó con ella en el *Plugin database*: pulsa Nuevo y vuelve a añadirlo (menú del plugin > *Add to plugin database*).

### Ayuda y Ajustes
- Deja el ratón sobre cualquier control: sale un consejo corto, y en la **barra de ayuda** de abajo la explicación con un ejemplo.
- El botón **?** abre una guía en 4 pasos (sale sola la primera vez).
- **Ajustes:** cuándo suena el plugin, tamaño de la interfaz (80 a 150 %), consejos sí/no, la IA local (modelo y dirección de Ollama), **Novedades** (qué trae cada versión) y **Acerca de** (versión, enlaces a versiones y manual, copiar información para contar un fallo).

### Editar a mano
- **Casilla vacía:** clic añade una nota (clic derecho = nota suave); en los melódicos y el riser, arrastra a la derecha al crearla para alargarla.
- **Zoom y desplazamiento:** Ctrl + rueda acerca o aleja en el tiempo (centrado en el ratón), Ctrl + Mayús + rueda cambia el alto de las filas, la rueda desplaza (Mayús + rueda en horizontal) y salen barras de desplazamiento. Botones − / + / **Ajustar** arriba a la derecha; doble clic en la regla de compases = ver todo.
- **Todas:** el botón Todas de la rejilla apila todas las pistas (percusión, bajo, acordes, lead...) en el mismo tiempo. Clic en una pista para abrirla.
- **Nota ya puesta:** clic sin mover la borra; **arrástrala** para moverla (por semicorcheas, conserva tresillos; arriba/abajo cambia de nota, o de pieza en Kit completo); **arrastra su borde derecho** para cambiar la duración; **Alt + rueda** encima = más o menos fuerte (velocity), como en FL. Con Alt pulsado se mueve o estira a paso fino.
- **Deshacer** (o Ctrl+Z) quita la última edición. Las notas se nombran como en FL (C5 = 60). Editar a mano fija la densidad en vivo que tuvieras puesta.

### Guardar todo
**Guardar todo** pregunta cómo guardar la variación elegida y recuerda lo último que elegiste:
- **Pistas separadas:** un .mid por instrumento. Con varias piezas de percusión, además del .mid de percusión completo escribe uno por pieza (kick, snare...) en su nota.
- **Un .mid multipista:** un solo archivo `..._multipista.mid` con una pista por instrumento y por pieza de percusión, cada una con su nombre. Al arrastrarlo a FL se abre una pista por canal.
- **Las dos cosas.**

### Más opciones (botón "Más" de cada instrumento y elemento)
Todas empiezan en "Según género"; si cambias alguna, el botón pasa a "Más •". Se aplican al pulsar Generar, tanto con la IA como con reglas.

- **Ritmo (en todos):** figura (redonda a fusa), puntillo, tresillos (de blanca a fusa, o mezcla), agrupación (recto, cuatro al suelo, 3+3+2, 3+3+3+3+2+2, 3+3+3+3+4, 2+3+3, 3+2+3, galope, galope inverso, largo-corto, corto-largo, contratiempo, síncopa, anticipación, dembow/habanera, claves son y rumba, bossa nova, cinquillo, charleston, breakbeat, medio tiempo, doble tiempo, shuffle, hemiola 3 contra 4, polirritmo 3:2), posición, redobles y su velocidad, acentos, dinámica, notas fantasma, humanizar y frase (repetir, AAAB, ABAB, pregunta y respuesta...).
- **Propias:** kick (patrón, afinado a la raíz del acorde, redoble antes del cambio), snare y clap (posición, flam, build-up), hats (rolls de trap), open hat (posición), tom (fill), cymbal (crash cada N compases), riser (duración y final), bajo (glide, acid 303, evitar el kick, saltos de octava, nota pedal), acordes (power chord, sus2, sus4, clúster, sexta, notas por acorde), pad (entrada, nota pedal, capa de octava), lead (contorno, intervalos, forma, notas por compás), pluck (arpegio, gate) y synth (hoover, riff de una nota, acid, stab de rave).

La rejilla interna es de 96 pasos por compás, así que los tresillos y las fusas salen exactos en el .mid. La IA sigue escribiendo en semicorcheas y el plugin aplica después estas opciones.

### Pistas por género
Al elegir un género solo se ven y se encienden sus pistas (por ejemplo, en Gabber no salen bajo ni pad porque el kick hace de bajo). Las que no usa quedan ocultas en **Mostrar las N que no usa**, al final de la lista. Una pista encendida nunca se oculta, y con un género escrito a mano o **Libre** se ven todas.

### Familia Hardcore
El desplegable de género va por familias. En **Hardcore** están:
- **Hardcore** (170 BPM, el padre): kick distorsionado a negras, afinado, que hace de bajo; clap en 2 y 4, open hat a contratiempo, stabs, lead melódico y pad.
- **Gabber 90s** (180): kick a negras afinado a la raíz, clap en 2 y 4, open hat a contratiempo, redoble de kick y build-up de snare al final de frase, crash cada 4 compases, stabs con quinta, lead AAAB y synth hoover (sostenido o con el ritmo 3+3+2 / 3+3+3+3+2+2).
- **Hardstyle** (150, subgénero de Gabber): kick afinado y bajo **Reverse bass** (corchea y semicorchea entre kicks, en la raíz de cada acorde), lead en pregunta y respuesta, acordes sostenidos y pad.
- **Uptempo hardcore** (200, subgénero de Gabber): kick con golpes extra a contratiempo y al final del compás, bajo a contratiempo corto, hats a contratiempo, lead rítmico y riff.
- **Newstyle** (180, el de la Masía de Segorbe): bombo de hardcore y el synth en **Pito**: muy agudo, cromático, con el galope de la makina (golpe, hueco, golpe, golpe) y una caída al final de cada compás.

El tempo llega hasta 300 BPM (speedcore suave).

### Tu melodía: variaciones de un MIDI propio
Botón **Tu melodía** (arriba a la derecha). Dos formas de meter tu melodía (hasta 32 compases):
- **Arrastra un .mid** a cualquier parte de la ventana, o usa **Cargar .mid...**. Se ignora el canal 10 (percusión) y se cuantiza a la rejilla fina.
- **Grabar desde FL:** pulsa Grabar y dale al play en FL. Toca con el teclado con el canal de Rhythm AI seleccionado, o pon las notas en el piano roll del canal de Rhythm AI. Mientras grabas, lo que tocas suena con el sonido del instrumento elegido en "Es un". Al parar FL (o al pulsar **Parar**) se crean las variaciones.

El plugin detecta la tonalidad y un acorde por compás (o usa la tónica y escala de arriba si eliges "La de arriba"), y crea:
1. **Original** (con el análisis: tonalidad, acordes y notas que chocan).
2. **Humanizada:** acentos en los tiempos fuertes, contratiempos más suaves y el tiempo algo suelto.
3. **Corregida:** cambia las notas que chocan con el acorde (por ejemplo Sol natural sobre Mi mayor en La menor → Sol#) o que se salen de la tonalidad.
4. **Segunda voz:** una tercera o sexta por debajo con notas del acorde.
5. **Con pad de acordes:** tu melodía y un pad (o acordes, si tu melodía es un pad) en otra pestaña.
6. **Repetición con final:** suena dos veces; la segunda con notas de paso, un mordente y final en la tónica.
7. **Troceada:** las notas largas pasan a semicorcheas que pierden fuerza, como un gate.
8. **Build 8 o 16 + drop:** adelanto suave, semicorcheas que suben, escala rápida, redoble de snare que acelera hasta fusas, kick que se corta y silencio antes del drop. El drop lleva tu melodía, acordes, kick, clap en 2 y 4 y crash. Con 16 compases añade antes una intro suave de 8.

Cada variación se escucha, se edita, admite los ajustes en vivo y se arrastra a FL pista a pista como las demás. Tu melodía se guarda con el proyecto.

### Audio a MIDI (botón "Desde audio..." en Tu melodía)
Pasa a MIDI el audio de **un instrumento** o de **una batería**, sin internet y gratis. Pulsa "Desde audio..." en Tu melodía o arrastra el audio (wav, aiff, flac, ogg, mp3 y, en Windows, también m4a, aac y wma) a la ventana, fuera de una pista (soltarlo en una pista lo usa como su sample). Se abre una ventana con tres preguntas: qué es (lead, bajo, acordes, pad, pluck, synth o batería), con qué alinear el tiempo 1 y si se añade a lo que tienes o se empieza de cero.
- **Instrumento** (lead, screech, bajo, pad, acordes): usa [Basic Pitch](https://github.com/spotify/basic-pitch) de Spotify (Apache 2.0) con ONNX Runtime (MIT), que el instalador pone junto al plugin. Las notas entran en Tu melodía y salen sus variaciones. Si una nota larga sigue sonando pero se cuela un golpe de batería (o el ataque se detecta dos veces), Basic Pitch la corta en trozos: el plugin los vuelve a unir siempre que la nota no baje del umbral antes del corte. Una nota repetida de verdad se apaga un momento entre las dos y se queda como dos notas.
- **Batería**: detecta cada golpe y lo clasifica (kick si los graves suben con fuerza justo después del golpe, como el barrido de un kick hardcore; hats si mandan los agudos; snare/clap el resto). Crea la variación con la parte más llena y los bucles de 1, 2 y 4 compases que más se repiten.

Saca el tempo y el primer tiempo solo. Si duda entre doble y mitad, mira si hay golpes fuertes también entre tiempo y tiempo (un kick a negras de hardcore a 163 no se queda en 81,6); si no, prefiere el tempo más cercano al del plugin. Dentro del plugin caben 32 compases (los que más notas tienen); los .mid completos quedan en `Documentos/Rhythm AI/Audio a MIDI/<nombre>/`.

- **Alinear (tiempo 1)**: un audio solo de melodía no dice dónde cae el tiempo 1. Elige "Igual que" el último audio con golpes (la batería que pasaste antes) o "Con otro archivo" (el tema completo o su batería). El plugin busca dónde empieza este audio dentro del otro aunque no duren lo mismo (correlación de la subida de energía en 24 bandas, medio blanqueada) y usa su tempo y su tiempo 1: el MIDI cae en su sitio del tema. Si no se parecen lo bastante, lo dice y busca el tiempo 1 solo.
- **Añadir o empezar de cero**: empezar de cero deja el plugin como nuevo (avisa de que se pierden ajustes, variaciones, samples y sonidos) y puede guardar antes un preset con lo de ahora ("Antes de <audio> <hora>").
- **Ajustes detectados**: tempo, tonalidad, acordes (los 4 primeros compases), compases y, en la pista elegida, octava, densidad, una voz o varias (Mono), tresillos, contratiempo y figura. De cero, también el género con el tempo más cercano (±10 BPM). La batería enciende kick, snare y hat con su densidad. Todo se puede cambiar después en el panel de la pista.
- **Mover audio** (en Tu melodía): -1/8, -1/16, +1/16 y +1/8 mueven lo último que pasaste, por si el tiempo 1 cae corrido. Rehacen las variaciones y los .mid guardados.

### Emoción, variar estilo y descripción

- **Emoción**: cada género tiene las suyas (p. ej. Gabber 90s: Agresivo, Oscuro, Rave 90s, Eufórico, Industrial, Festivo, Épico; Techno: Hipnótico, Oscuro, Industrial, Eufórico, Melancólico, Psicodélico). Cambia la progresión automática, el movimiento del bajo, el estilo y el contorno del lead, la dinámica, el humanizado y la densidad, solo en las opciones que siguen en "Según género". **Al azar** pone una emoción distinta en cada variación (sale en el nombre de la tarjeta).
- **Variar estilo**: *Un poco* sortea, entre los valores que encajan en el género, el movimiento del bajo, el estilo del lead, el ritmo de los acordes, el patrón del pluck y el rol del synth. *Mucho* sortea además contorno, intervalos y forma del lead, frase, a veces una agrupación (galope, 3+3+2...) y extras de **Más** que el género deja libres. Lo elegido a mano en una pista queda fijo. La tarjeta dice qué salió.
- **Energía**: la ponen la Parte y la emoción (y la descripción si la pide, p. ej. "a tope"); las pistas fijadas no cambian.
- **Pista fijada manda**: al generar con una pista melódica fijada (p. ej. tu lead de Tu melodía), su tonalidad y sus acordes pasan a Tónica, Escala, Acordes y Compases, y las demás pistas no ponen ninguna nota a semitono de la suya mientras suena; las melodías bajan un poco donde suena la frase fijada. Si todas sus notas caben en tu escala (p. ej. frigia), se respeta tu escala. Se apaga en Ajustes > General.
- **Descripción**: funciona siempre, sin IA. Entiende palabras clave en español (y algunas en inglés): emociones, *bajo rodante*, *rumble*, *808*, *glide*, *acid*, *lead en galope*, *descendente*, *pregunta y respuesta*, *3+3+2*, *tresillos*, *dembow*, *cuatro al suelo*, *build-up*, *fantasmas*, *denso/minimal*, *swing*, *150 bpm*, *en fa menor*, *frigia*, *8 compases*, *sin pad*, *con hoovers*... Debajo enseña lo que entendió; clic en una etiqueta para quitarla (gris = no cambia nada porque ya lo elegiste a mano). Mientras escribes salen sugerencias (clic para completar) y **Ideas** trae ejemplos y todas las palabras por grupos. Tempo, tonalidad, compases y pistas encendidas o apagadas pasan a los ajustes al pulsar Generar; lo demás solo se aplica donde la opción está en "Según género".
- Con **IA local** activa, Ollama lee además el texto entero (y la emoción). Si Ollama no responde, el plugin lo dice y aplica la descripción con palabras clave.
- **Claude**: si hay descripción y Claude está disponible, el plugin deja una *petición pendiente*. Con **Claude Code** instalado la atiende él solo, sin ventana (`claude -p` conectado al servidor MCP de esa instancia) y añade sus variaciones al final. Si no, en Claude Desktop di **"atiende Rhythm AI"** (el plugin lo copia al portapapeles). Se configura en Ajustes > IA local.

### Pedírselo a Claude (MCP, integrado en el plugin)
Rhythm AI lleva dentro un servidor MCP: mientras esté abierto en FL, Claude puede leer sus ajustes y cargarle variaciones. Escribe en el chat cosas como "hazme un build de 16 compases en Fa# menor a 132 BPM con redoble que acelere" o "pasa mi melodía a build de 16", y aparecen en la lista del plugin para escucharlas y arrastrarlas a FL. Usa tu plan de Claude: sin coste por generación ni clave de API.

Conectar (una vez): **Ajustes > Claude > Conectar con Claude Desktop**. Después cierra Claude Desktop del todo (también desde la bandeja junto al reloj) y ábrelo otra vez. En el chat, el botón de herramientas mostrará "rhythm-ai".

La pestaña **Claude** comprueba de verdad la conexión, con un punto verde o rojo en cada paso:
1. **Servidor del plugin:** el plugin escucha y responde a una petición de prueba.
2. **Configurado en Claude Desktop:** la entrada `rhythm-ai` está en su configuración y el puente existe.
3. **Claude conectado de verdad:** se pone en verde cuando llega algo de Claude, con la hora y la última herramienta usada. Si está en rojo con 1 y 2 en verde, escribe en Claude "lee el estado de Rhythm AI".

Lo que hace el botón: guarda un puente mínimo en `%APPDATA%\RhythmAI\mcp\rhythm-ai-mcp.ps1` (PowerShell, incluido en Windows) y añade la entrada `rhythm-ai` a `claude_desktop_config.json` (guarda antes una copia `.antes-de-rhythm-ai`). Claude Desktop solo arranca servidores locales por stdio; el puente pasa cada mensaje al plugin, que escucha en `http://127.0.0.1:37645/mcp` (solo el propio PC; se rechazan peticiones de páginas web). Si el plugin está cerrado, Claude lo dice. Al actualizar el plugin, el puente se pone al día solo.

**Varios Rhythm AI abiertos** (uno por canal): cada uno usa el primer puerto libre entre 37645 y 37652 y tiene un nombre (Ajustes > Claude; vacío = el nombre del canal de FL si FL lo da, o "Rhythm AI 2"...). Claude entra por el primero y este reenvía la orden al que se nombre en el argumento `instancia` ("en el Rhythm AI del bajo, ..."). La herramienta `instancias` los lista.

Con Claude Code: `claude mcp add --transport http rhythm-ai http://127.0.0.1:37645/mcp`

Herramientas:
- **estado_rhythm_ai:** ajustes, variaciones, notas de la elegida y melodía cargada.
- **cambiar_ajustes:** género (con su tempo y escala), BPM, compases, tonalidad, acordes, instrumentos y piezas.
- **generar_en_plugin:** generar con el motor de reglas (o con Ollama).
- **enviar_variaciones:** cargar variaciones escritas por Claude (hasta 64 compases; semicorcheas, tresillos o fusas).
- **variaciones_de_melodia:** un .mid del PC o notas dictadas → variaciones de "Tu melodía" (build 8 o 16).
- **elegir_variacion** y **guardar_midis** (formato: `separadas`, `multipista` o `ambas`).
- **describir_opciones:** todo lo que se puede ajustar en una pista, con los valores válidos.
- **ajustes_de_pista:** lo mismo que el panel de la pista: activa, fijada, densidad, octava, desplegables, interruptor, patrón y nota de salida de las piezas y las opciones de "Más". Con `regenerar` genera al momento.
- **ajustes_en_vivo:** densidad (-2 a +2) por pista y swing, sin regenerar.
- **editar_notas:** poner, quitar, mover, cambiar fuerza o duración y vaciar; todo el lote se deshace de una vez.
- **deshacer_o_nuevo:** Deshacer, o Nuevo (todo en blanco; pide confirmación).
- **escuchar:** Escuchar/Parar, qué pista se ve (o Todas), Solo, Mute (`mute`, `quitar_mute`) y Mono por pista (`una_voz`).
- **sonido_de_pista:** Interno, sample, Canal de FL (con Probar) o VST3 (cargar, abrir su ventana); lista los VST3 recientes.
- **presets:** guardar, cargar, listar o borrar presets de configuración (`Documentos\Rhythm AI\Presets\*.rhythmai`: ajustes, pistas y sonidos, con el preset de cada VST3).
- **leer_flp:** tempo, canales y partes (pattern + canal) con notas de un proyecto .flp.
- **instancias:** los Rhythm AI abiertos y su nombre.

### Proyectos de FL (.flp) en Tu melodía
Arrastra un `.flp` al plugin (o **Tu melodía > Cargar .mid o .flp...**). Si tiene varios patterns o canales con notas, eliges cuál ("Drop · Bass (48 notas)"); sus notas entran como tu melodía, con el tempo del proyecto, y salen sus 8 variaciones. Solo se leen el tempo, los nombres de los canales y las notas de los patterns: un plugin no puede crear canales, efectos ni automatizaciones dentro de FL, ni leer los audios o las automatizaciones del proyecto. Claude también puede hacerlo (`leer_flp` y `variaciones_de_melodia` con `archivo`, `patron` y `canal`).

### Presets de configuración (botón Presets)
**Presets > Guardar la configuración como preset...** guarda género, tempo, tonalidad, acordes, pistas activas, todas sus opciones y el sonido de cada pista (samples y VST3 con su preset) en `Documentos\Rhythm AI\Presets\<nombre>.rhythmai`. En otro proyecto, elige el preset en el mismo menú (o arrastra el `.rhythmai` al plugin) y pulsa **Generar**. No guarda las variaciones (esas van con el proyecto de FL). Claude también puede guardarlos y cargarlos (herramienta `presets`).

### Cambios al momento
Con variaciones ya generadas, al cambiar una opción de una pista (densidad, octava, desplegables, "Más"...) o al activar o apagar una pista, se rehace **solo esa pista** en todas las variaciones, con la misma semilla: lo demás no cambia y **Deshacer** lo devuelve. En percusión, tocar una pieza rehace solo esa pieza. Las pistas **Fijadas** no cambian. Para cambios globales (género, tonalidad, compases) pulsa **Generar**. Se desactiva en Ajustes > General. Solo funciona con variaciones del motor de reglas (no con las de Ollama, Claude o Tu melodía).

### Sonido de cada pista (botón Sonido)
Cada pista tiene un botón **Sonido** en su barra (y el kit, **Sonido del kit**). Elige con qué suena al pulsar **Escuchar**:
- **Interno:** los sintes y la batería del plugin (por defecto).
- **Sample:** arrastra un audio (WAV, AIFF, FLAC, OGG o MP3) desde el **browser de FL** o el **Explorador** sobre la pista o pieza, o *Cargar sample...* en el menú. En percusión cada golpe dispara el sample entero; en melódicos se afina a cada nota (la **nota raíz**, C5 por defecto, se cambia en el menú). Se guarda la ruta con el proyecto.
- **VST3 dentro del plugin:** *Sonido > VST3 dentro del plugin* > un VST3 reciente o *Buscar un .vst3...* (en C:\Program Files\Common Files\VST3). Se abre la ventana del sinte para elegir el preset (*Abrir ventana* la vuelve a abrir). Cada pista puede tener el suyo y suenan todas a la vez; el kit puede llevar un sampler o batería VST3 con notas GM. El sinte y su preset se guardan con el proyecto. Solo VST3: los VST2 (.dll) no se pueden cargar.
- **Canal de FL:** la pista sale por MIDI (canal 1) a un canal de FL, por ejemplo tu Serum en el canal "bass", y deja de sonar dentro. El menú abre los pasos y un botón **Probar** que envía 4 notas para comprobarlo:
  1. En la ventana de Rhythm AI en FL: engranaje de arriba a la izquierda, sección **MIDI**, **Output port** = un número libre (p. ej. 6).
  2. En el canal que debe sonar: su ventana, mismo engranaje, **MIDI > Input port** = el mismo número.
  3. **Probar** y, si lo oyes, **Lo oigo**.

Solo **una pista** puede ir a un canal de FL a la vez: FL da un único puerto de salida MIDI por plugin, y un sinte como Serum toca todo lo que le llega por su puerto. Para oír varias pistas con tus sintes a la vez, usa **VST3 dentro del plugin**. El kit completo sale con las notas de cada pieza (sin el riser); una pieza sola, en su nota (C5 por defecto). Un canal de sample de FL (Sampler) no tiene puerto MIDI: usa FPC o DirectWave. Lo que arrastras a FL sigue siendo el mismo .mid.

### Escuchar: qué suena y cuánto dura
- Solo suenan las pistas y piezas **activadas**. Al apagar una con su interruptor deja de sonar al momento.
- Si editas notas o deshaces mientras suena, la escucha **se para** (y se cortan las notas) para que nada se solape. La densidad y el swing en vivo no la paran.
- Cada sonido dura **exactamente lo que su nota**. Nada pasa del final del loop. Los .mid que guardas o arrastras van igual de limpios.
- **Mono** (junto a Solo, en las pistas melódicas): como la opción Mono del canal de FL. Encendido, cada nota termina donde empieza la siguiente (una voz); apagado, las notas pintadas largas se solapan con las siguientes. Por defecto: bajo, lead, pluck y synth en Mono; acordes y pad sin él. Cambia lo que suena y los .mid.
- **Mute** por pista y por pieza, varias a la vez: botón Mute o la **M** de cada pista en la lista. Solo cambia lo que oyes. **Solo** sigue sirviendo para oír una sola.
- Ninguna nota se queda colgada: al apagar una pista, ponerla en mute, hacer solo de otra o cambiar sus notas mientras suena, lo que sonaba se corta al momento. Encender o apagar una pista no para la escucha.

### Originalidad
Los tests generan miles de frases (todos los géneros, 3 proyectos distintos y todos los melódicos) y las comparan, sin importar el tono, con tus MIDIs de referencia (`RHYTHMAI_PRESETS=carpeta`) y entre proyectos. No se cuentan como copia la misma nota repetida, las octavas ni los cambios a ritmo de acorde.

### Ajustes al momento (densidad y swing)
Sin volver a generar:
- **Densidad** (panel de la pista): rehace la pista con más o menos notas. En variaciones de la IA, Claude o Tu melodía quita notas débiles o añade golpes sin tocar el resto. **Kit completo** tiene su densidad del kit (Muy ligera a Muy densa).
- **Swing** (encima de la rejilla): Según género (el del género: hip hop y lo-fi con swing, techno, house y hardcore rectos), Recto, 8 %, 16 %, 25 %, 33 % o 50 % para todas las pistas. Se usa también al generar.

Se oye al momento, y lo que arrastras a FL ya lleva el cambio.

### Partes de la canción
**Parte** decide para qué es lo que generas. Solo apaga pistas (nunca enciende las que no elegiste), cambia la energía y pone los redobles; lo que eliges a mano y las pistas fijadas se respetan.
- **Intro:** energía baja, sin lead, pluck ni synth; bajo, acordes y percusión de adorno entran a mitad.
- **Build-up:** energía que sube, redoble de caja en los 2 últimos compases, riser hasta el final y el último tiempo casi en silencio.
- **Drop:** energía máxima, sin redobles; el pad y el riser se guardan para el break y el build-up.
- **Break:** sin batería (queda el crash) ni bajo, energía baja.
- **Groove:** el loop para repetir, sin redobles al final.
- **Outro:** las melodías salen a mitad, el bajo y la percusión de adorno a 3/4.
- **Tema entero:** intro, build-up, drop, break, build-up, drop y outro seguidos, con la misma tonalidad, acordes y emoción, en un solo .mid por pista. Cada sección dura los compases elegidos (de 4 a 16): 24, 48 o 96 compases en total.

### Más (Ritmo, Expresión, Propio)
**Más** abre debajo del panel tres pestañas: **Ritmo** (figura, puntillo, tresillos, agrupación, posición, redobles), **Expresión** (acentos, dinámica, notas fantasma, humanizar, frase) y **Propio** de la pista. Nada sale dos veces: la Forma del lead es la Frase de Expresión, en el bajo "Relación con el kick" junta Seguir kick y Evitar el kick, y el voicing de los acordes, el rol del synth y el patrón del kick están arriba. Se aplica al momento.

## Estructura del código

- `Source/AudioToMidi.*`: audio a MIDI (lectura de audio, remuestreo, ataques por bandas, tempo, batería, Basic Pitch con ONNX Runtime cargado al usarlo). `Source/AudioDecodeWin.*`: lector de Media Foundation (m4a, aac, wma) en Windows. El modelo está en `Resources/basic_pitch_nmp.onnx`.

| Archivo | Qué hace |
|---|---|
| `Source/Song.*` | Instrumentos, notas, variaciones y exportación a MIDI |
| `Source/Theory.*` | Escalas, progresiones de acordes, voicings y corrección de notas |
| `Source/Generator.*` | Ajustes y motor de reglas (plantillas por estilo y generadores por instrumento) |
| `Source/Melody.*` | Tu melodía: carga de .mid, grabación, análisis de tonalidad y acordes, variaciones |
| `Source/Mood.*` | Emociones por género, energía y "Variar estilo" (Mood::resolve, con la semilla de cada variación) |
| `Source/Arrange.*` | Partes de la canción (intro, build-up, drop, break, groove, outro) y plan del tema entero, fuera de la interfaz |
| `Source/Description.*` | Descripción con palabras clave: lo que entiende, etiquetas, sugerencias e ideas |
| `Source/ClaudeBridge.*` | Petición pendiente para Claude y Claude Code sin ventana |
| `Source/McpFormat.*` | Formato JSON de las órdenes y variaciones de Claude |
| `Source/McpServer.*` | Servidor MCP del plugin (HTTP en 127.0.0.1), herramientas e instalación en Claude Desktop |
| `Source/OllamaGenerator.*` | IA local: petición a Ollama con esquema JSON y lectura de la respuesta |
| `Source/SamplePlayer.*` | Tus samples para escuchar: carga de audio y reproductor |
| `Source/DrumSynth.*`, `Source/ToneSynth.*` | Sonidos simples para escuchar dentro del plugin |
| `Source/PluginProcessor.*`, `Source/PluginEditor.*` | El plugin y su interfaz |
| `tests/TestMain.cpp` | Pruebas (`-DRHYTHMAI_BUILD_TESTS=ON`) |
