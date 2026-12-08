# Rhythm AI · plugin VST3 para FL Studio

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

**Con el instalador (recomendado):** en el repositorio, sección **Releases**, descarga el último `RhythmAI-Setup-1.0.N.exe` y ábrelo. Instala:
- el VST3 en `C:\Program Files\Common Files\VST3\Rhythm AI.vst3`
- la versión independiente (Standalone) en `C:\Program Files\Rhythm AI`, con acceso en el menú Inicio.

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
2. Barra de arriba: **género** (o escribe el tuyo), tempo (50 a 300 BPM), compases, tónica, escala, variaciones, acordes (vacío = automático, o `Am F C G` / `Lam Fa Do Sol`) y una descripción opcional. Al elegir un género se proponen su tempo y su escala típicos.
3. **Pistas** (columna izquierda): interruptor para activar o apagar cada una. Al pulsar una se abre en la rejilla y su barra de opciones aparece encima:
   - **Percusión:** cada elemento (kick, snare, clap, hat, open hat, hit/perc, shaker, tom, cymbal) es una pista propia con densidad, patrón (del género, simple o complejo), nota en FL, sample, **Más** y **Fijar**. **Kit completo** muestra todas juntas, con el swing y los redobles del kit.
   - **Melódicos:** bajo, acordes, pad, lead, pluck y synth, con densidad, octava, dos opciones propias, sample, un interruptor, **Más** y **Fijar**. Las opciones en **Según género** hacen lo típico del género (bajo a contratiempo en house, rodante en techno, 808 largo en trap...).
   - **Subgéneros de techno:** Hard techno (150 BPM, bajo rumble: tres golpes de la tónica tras cada kick), Melodic techno (123, bajo arpegiado sobre los acordes), Progressive techno (127, bajo hipnótico a contratiempo en pedal) y Acid techno (135, bajo 303). Cada uno trae su batería, su tempo y sus opciones por defecto; los movimientos de bajo también se pueden elegir a mano en cualquier género.
   - **Variaciones:** la 1 es el patrón base y cada una de las demás añade una idea (relleno al final de frase, síncopas, corte al final, pregunta y respuesta, acentos y fantasmas, redoble), así que nunca salen iguales aunque el estilo sea muy fijo. La tarjeta dice cuál lleva.
   - **FX:** el **Riser**, una nota larga que sube hacia el siguiente "1". Sale al final de frases de 4 u 8 compases (en loops de 1-2 compases solo si eliges su duración). Opciones: duración, dónde termina, nota en FL y sample. Va siempre en su propio .mid, fuera del kit.
   - **Fijar** conserva esa pista al regenerar el resto.
4. Pulsa **Generar**. La primera variación con IA tarda más mientras se carga el modelo.
5. Elige una **tarjeta de variación** (la miniatura enseña dónde caen las notas) y pulsa **Escuchar** (o la barra espaciadora). El play de FL **no** hace sonar el plugin, para que no se duplique con los .mid que ya arrastraste a sus canales. Si quieres que suene también con el play de FL: **Ajustes** > *Cuándo suena el plugin*.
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
**Guardar todo** escribe un .mid por instrumento en la carpeta que elijas. Con varias piezas de percusión, además del .mid de percusión completo escribe uno por pieza (kick, snare...) en su nota.

### Más opciones (botón "Más" de cada instrumento y elemento)
Todas empiezan en "Según género"; si cambias alguna, el botón pasa a "Más •". Se aplican al pulsar Generar, tanto con la IA como con reglas.

- **Ritmo (en todos):** figura (redonda a fusa), puntillo, tresillos (de blanca a fusa, o mezcla), agrupación (recto, cuatro al suelo, 3+3+2, 3+3+3+3+2+2, 3+3+3+3+4, 2+3+3, 3+2+3, galope, galope inverso, largo-corto, corto-largo, contratiempo, síncopa, anticipación, dembow/habanera, claves son y rumba, bossa nova, cinquillo, charleston, breakbeat, medio tiempo, doble tiempo, shuffle, hemiola 3 contra 4, polirritmo 3:2), posición, redobles y su velocidad, acentos, dinámica, notas fantasma, humanizar y frase (repetir, AAAB, ABAB, pregunta y respuesta...).
- **Propias:** kick (patrón, afinado a la raíz del acorde, redoble antes del cambio), snare y clap (posición, flam, build-up), hats (rolls de trap), open hat (posición), tom (fill), cymbal (crash cada N compases), riser (duración y final), bajo (glide, acid 303, evitar el kick, saltos de octava, nota pedal), acordes (power chord, sus2, sus4, clúster, sexta, notas por acorde), pad (entrada, nota pedal, capa de octava), lead (contorno, intervalos, forma, notas por compás), pluck (arpegio, gate) y synth (hoover, riff de una nota, acid, stab de rave).

La rejilla interna es de 96 pasos por compás, así que los tresillos y las fusas salen exactos en el .mid. La IA sigue escribiendo en semicorcheas y el plugin aplica después estas opciones.

### Gabber 90s
180 BPM, menor, sin swing: kick a negras afinado a la raíz que hace de bajo (por eso bajo y pad se apagan al elegirlo; puedes activarlos), clap en 2 y 4, open hat a contratiempo, redoble de kick y build-up de snare al final de frase, crash cada 4 compases, stabs con quinta, lead AAAB y synth hoover. El tempo llega hasta 300 BPM (hardcore, speedcore suave).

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

### Pedírselo a Claude (MCP, integrado en el plugin)
Rhythm AI lleva dentro un servidor MCP: mientras esté abierto en FL, Claude puede leer sus ajustes y cargarle variaciones. Escribe en el chat cosas como "hazme un build de 16 compases en Fa# menor a 132 BPM con redoble que acelere" o "pasa mi melodía a build de 16", y aparecen en la lista del plugin para escucharlas y arrastrarlas a FL. Usa tu plan de Claude: sin coste por generación ni clave de API.

Conectar (una vez): botón **Claude** (arriba) > **Conectar con Claude Desktop**. Después cierra Claude Desktop del todo (también desde la bandeja junto al reloj) y ábrelo otra vez. En el chat, el botón de herramientas mostrará "rhythm-ai".

Lo que hace el botón: guarda un puente mínimo en `%APPDATA%\RhythmAI\mcp\rhythm-ai-mcp.ps1` (PowerShell, incluido en Windows) y añade la entrada `rhythm-ai` a `claude_desktop_config.json` (guarda antes una copia `.antes-de-rhythm-ai`). Claude Desktop solo arranca servidores locales por stdio; el puente pasa cada mensaje al plugin, que escucha en `http://127.0.0.1:37645/mcp` (solo el propio PC; se rechazan peticiones de páginas web). Si el plugin está cerrado, Claude lo dice. Solo un Rhythm AI abierto atiende a Claude a la vez.

Con Claude Code: `claude mcp add --transport http rhythm-ai http://127.0.0.1:37645/mcp`

Herramientas:
- **estado_rhythm_ai:** ajustes, variaciones, notas de la elegida y melodía cargada.
- **cambiar_ajustes:** género (con su tempo y escala), BPM, compases, tonalidad, acordes, instrumentos y piezas.
- **generar_en_plugin:** generar con el motor de reglas (o con Ollama).
- **enviar_variaciones:** cargar variaciones escritas por Claude (hasta 64 compases; semicorcheas, tresillos o fusas).
- **variaciones_de_melodia:** un .mid del PC o notas dictadas → variaciones de "Tu melodía" (build 8 o 16).
- **elegir_variacion** y **guardar_midis**.

### Escuchar con tus samples
Arrastra un audio (WAV, AIFF, FLAC, OGG o MP3) desde el **browser de FL** o el **Explorador de Windows** sobre cualquier instrumento o pieza de percusión (o pulsa su botón **Sample** > *Cargar sample...*). Desde ese momento, **Escuchar** usa ese audio en vez del sonido interno:
- **Percusión:** cada golpe dispara el sample entero (con el afinado del kick si lo hay).
- **Melódicos:** el sample se afina a cada nota y suena mientras dura. La **nota raíz** (por defecto C5, la nota en la que suena tal cual) se cambia con clic en el botón del sample.

El botón muestra el nombre del audio; *Quitar* vuelve al sonido interno. Los samples se recuerdan con el proyecto de FL (se guarda la ruta: si mueves el archivo, el plugin avisa). Solo afecta a la escucha dentro del plugin; lo que arrastras a FL sigue siendo MIDI.

### Ajustes en vivo (densidad y swing)
Encima de la rejilla, sin volver a generar:
- **Densidad:** Muy ligera, Ligera, Original, Densa o Muy densa para el instrumento de la pista elegida; si es una pieza (Kick, Hat...) cambia solo esa pieza. Quita notas débiles o añade golpes (hats, notas fantasma, repeticiones), siempre en la escala.
- **Swing en vivo:** Original, Recto, 8 %, 16 %, 25 %, 33 % o 50 % para toda la variación.

Se oye al momento, y lo que arrastras a FL ya lleva el cambio. "Original" vuelve a lo generado. Cada variación recuerda sus ajustes.

### Escuchar con otro canal de FL (Serum 2, Sylenth1...)
El desplegable **MIDI** (abajo) elige qué sale por la salida MIDI del plugin:
- **pista elegida** (por defecto) o un instrumento concreto: sale por el canal MIDI 1 y deja de sonar con el sonido interno del plugin.
- **por instrumento:** cada instrumento sale por el canal MIDI que le asignes con el botón **Canales** (por defecto percusión 10, bajo 1, acordes 2, pad 3, lead 4, pluck 5, synth 6; "No sale" lo deja en el sonido interno). Así el bajo puede ir a Serum 2, el lead a Sylenth1, etc.

En FL Studio:
1. En Rhythm AI, pulsa el engranaje de la ventana del plugin y en **MIDI > Output port** pon un número, por ejemplo 1.
2. En el canal con Serum 2 (u otro plugin), engranaje > **MIDI > Input port** con el mismo número.
3. Pulsa **Escuchar** en Rhythm AI.

Para varios plugins a la vez (modo "por instrumento"), todos usan el mismo Input port, y cada plugin debe escuchar solo su canal MIDI. Si un plugin escucha todos los canales (omni) y no deja elegir, tocará todo: en ese caso usa "pista elegida" o un instrumento concreto.

Funciona con plugins (VST/VST3, y los de FL que tienen Input port). Un canal de sample de FL (Sampler/Audio clip) no tiene puerto MIDI: para eso carga el sample en un plugin como DirectWave o FPC, o mete los dos en Patcher y conecta la salida MIDI de Rhythm AI al otro plugin.

## Estructura del código

| Archivo | Qué hace |
|---|---|
| `Source/Song.*` | Instrumentos, notas, variaciones y exportación a MIDI |
| `Source/Theory.*` | Escalas, progresiones de acordes, voicings y corrección de notas |
| `Source/Generator.*` | Ajustes y motor de reglas (plantillas por estilo y generadores por instrumento) |
| `Source/Melody.*` | Tu melodía: carga de .mid, grabación, análisis de tonalidad y acordes, variaciones |
| `Source/McpFormat.*` | Formato JSON de las órdenes y variaciones de Claude |
| `Source/McpServer.*` | Servidor MCP del plugin (HTTP en 127.0.0.1), herramientas e instalación en Claude Desktop |
| `Source/OllamaGenerator.*` | IA local: petición a Ollama con esquema JSON y lectura de la respuesta |
| `Source/SamplePlayer.*` | Tus samples para escuchar: carga de audio y reproductor |
| `Source/DrumSynth.*`, `Source/ToneSynth.*` | Sonidos simples para escuchar dentro del plugin |
| `Source/PluginProcessor.*`, `Source/PluginEditor.*` | El plugin y su interfaz |
| `tests/TestMain.cpp` | Pruebas (`-DRHYTHMAI_BUILD_TESTS=ON`) |
