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

## 2. Conseguir el plugin

**Opción A, sin instalar nada (recomendada):** sube esta carpeta a un repositorio de GitHub. El archivo `.github/workflows/build-windows.yml` lo compila solo; en la pestaña **Actions** descargas `RhythmAI-Windows`.

**Opción B, compilarlo en tu PC:**
1. Instala gratis [Visual Studio 2022 Community](https://visualstudio.microsoft.com/es/vs/community/) con la carga de trabajo **Desarrollo para el escritorio con C++** (incluye CMake).
2. Abre *Developer Command Prompt for VS 2022* en esta carpeta y ejecuta:
   ```
   cmake -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release --target RhythmAI_VST3
   ```
   La primera vez descarga JUCE (hace falta internet y Git).

**Instalar:** copia la carpeta `Rhythm AI.vst3` (en `build/RhythmAI_artefacts/Release/VST3/`) a `C:\Program Files\Common Files\VST3\`. En FL Studio: *Options > Manage plugins > Find installed plugins* y aparece como **Rhythm AI** (instrumento).

## 3. Usarlo en FL Studio

1. Añade **Rhythm AI** al Channel Rack.
2. Arriba: **género** (o escribe el tuyo), compases, tónica, escala, acordes (vacío = automático, o escribe `Am F C G` / `Lam Fa Do Sol`) y número de variaciones. Al elegir un género se proponen su tempo y su escala típicos.
3. Izquierda, agrupados por tipo:
   - **Percusión:** cada elemento (kick, snare, clap, hat, open hat, hit/perc, shaker, tom, cymbal, riser) es un instrumento propio con su densidad, su patrón (del género, simple o complejo), su nota de salida y **Fijar**. Arriba del grupo eliges el swing y los redobles.
   - **Melódicos:** bajo, acordes, pad, lead, pluck y synth, cada uno con densidad, octava, dos opciones propias y un interruptor. Las opciones en **Según género** hacen lo típico del género elegido (por ejemplo, bajo a contratiempo en house, rodante en techno, 808 largo en trap).
   - **Fijar** conserva ese instrumento o elemento al regenerar el resto.
4. Escribe una descripción opcional y pulsa **Generar**. La primera variación con IA tarda más mientras se carga el modelo.
5. Elige una variación en la lista y pulsa **Escuchar** (o dale al play en FL; se sincroniza con el tempo).
6. Pestañas: ver cada instrumento. Clic en la rejilla añade o borra notas; clic derecho añade una nota suave.
7. **Arrastra** el bloque de abajo a la derecha sobre el canal de FL donde tengas tu sonido (Serum, Sylenth1, un sample...). Las notas quedan en su piano roll.

### Percusión con samples
- **Un solo elemento activado** (por ejemplo, solo el kick): sale en su propio .mid con todas las notas en **C5**, el tono original del sample en un canal de FL.
- **Varios elementos activados:** salen juntos en un .mid y **cada uno en una nota distinta** (mapa General MIDI: kick C3 en FL, snare D3...), listo para FPC o un kit.
- En cada elemento, **Auto** se puede cambiar por otra nota para afinar el sample o adaptarlo a tu kit.

### Guardar todo
**Guardar todo** escribe un .mid por instrumento (la percusión según las reglas de arriba) en la carpeta que elijas.

### Salida MIDI
Con **Salida MIDI** activada, el plugin envía las notas mientras suena: percusión por el canal 10, bajo 1, acordes 2, pad 3, lead 4, pluck 5 y synth 6. Sirve para tocar otros plugins de FL en directo o grabar las notas.

## Estructura del código

| Archivo | Qué hace |
|---|---|
| `Source/Song.*` | Instrumentos, notas, variaciones y exportación a MIDI |
| `Source/Theory.*` | Escalas, progresiones de acordes, voicings y corrección de notas |
| `Source/Generator.*` | Ajustes y motor de reglas (plantillas por estilo y generadores por instrumento) |
| `Source/OllamaGenerator.*` | IA local: petición a Ollama con esquema JSON y lectura de la respuesta |
| `Source/DrumSynth.*`, `Source/ToneSynth.*` | Sonidos simples para escuchar dentro del plugin |
| `Source/PluginProcessor.*`, `Source/PluginEditor.*` | El plugin y su interfaz |
| `tests/TestMain.cpp` | Pruebas (`-DRHYTHMAI_BUILD_TESTS=ON`) |
