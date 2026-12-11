# Diseño e interfaz — Rhythm AI 2.0

Autor: área **Diseño e Interfaz**. Fecha: 10 dic 2026. Fase: solo informe y maqueta. No se ha tocado el repo, no se ha hecho push y no se ha escrito en `/mnt/project-files`.

Leído antes de diseñar: `00-contexto.md`, `PluginEditor.h/.cpp` (paleta, `ModernLook`, tamaños), `README.md` (ayuda en 3 capas), las capturas aprobadas (`propuesta-sin-duplicados.png`, `fase3-panel-simplificado.png`, `ventana-desde-audio.png`) y, al final, `motor.md`, `arquitectura.md` y `decisiones.md` (la maqueta ya está ajustada a sus contratos; ver §6). `calidad.md` no existía cuando terminé; solo estaba `calidad-ajustes.csv`.

**Maqueta:** `docs/2.0/maqueta/index.html` (HTML autocontenido, sin dependencias, textos en español) y sus capturas `docs/2.0/maqueta/1-principal.png` … `6-facil.png` (Playwright, deviceScaleFactor 2). Cada captura lleva números amarillos y notas debajo, como la maqueta que Pablo aprobó.

---

## 0. Resumen

1. Se mantiene la línea aprobada (oscuro, naranja `#ff7a3d`, lista de pistas a la izquierda, una sola rejilla, notas de fondo, panel de 4 controles, "Más" plegado). Nada de carriles.
2. Ventana por defecto **1440 × 900 al 100 %** (hoy 1320 × 812). Mínimo 1200 × 760. Escala 75-200 %. Más grande y sin apretar nada.
3. **Una línea para generar**: Género → Emoción → Parte → **Generar**. Compases y tono al lado; la descripción y Claude pasan a un botón (lápiz).
4. **Las 8 variaciones siempre visibles** en una fila bajo la rejilla, con teclas 1-8 y semilla visible ("Semilla 48213 · fijar").
5. **Enviar a FL** es el botón principal de abajo; abre una ventana con canal por pista, 4 modos con dibujo (Sustituir, Pegar detrás, Pegar delante, Trocear), vista previa, copia de seguridad y "Deshacer último envío". Arrastrar sigue al lado.
6. **Traer desde el piano roll** compara lo enviado con lo editado en FL y lo guarda como variación nueva "Editada en FL".
7. **Pestaña Proyecto FL**: canales, mixer en vivo (fader, M/S, medidores), efectos del insert con interruptor, parámetros con su valor real, y "Escuchar del mixer" con el efecto compañero "Rhythm AI Oído".
8. **Pestaña Patrones por género**: el valor real de cada ajuste de cada instrumento, comparando dos géneros, con marca de origen (G, E, P, U, D, A, C) y avisos (al azar, pisado por la parte...).
9. **Modo fácil**: 3 pasos grandes (estilo, cómo suena, crear) y "Me gusta: a FL". Es lo que se ve la primera vez.
10. Design system con tokens, tamaños mínimos y contraste comprobado, y su traducción a JUCE (LookAndFeel_V4 propio, `setScaleFactor`, `juce::Grid`, accesibilidad de JUCE).

---

## 1. Skills buscadas con find-skills

Búsquedas con `npx skills find`: "juce", "audio plugin ui", "vst", "design system", "ui ux", "frontend design" (datos de skills.sh, 10 dic 2026). No se ha instalado nada; las dos skills específicas se leyeron en crudo desde GitHub.

| Skill | Descargas | Qué es | Veredicto |
|---|---|---|---|
| `hornfisk/plugindev-plugin@audio-plugin-ui-ux` | 14 | Guía de UI/UX para plugins de audio: Fitts, Hick, Gestalt, convenciones de knobs, medidores, DPI, lista de comprobación antes de dar por buena una UI | **Elegida (la más interesante y la única específica).** Pocas descargas, pero el contenido es sólido y aplicable. Se ignora su "estilo de la casa" (knobs fotorrealistas de otra marca) |
| `maru-audio/maru-skill@plugin-accessibility` | 17 | Accesibilidad de plugins: nombres y unidades de parámetros, teclado, foco, contraste, escala 100-200 % | **Usada como complemento** para el apartado de accesibilidad |
| `shortwavlabs/agent-skills@juce-plugin` | 163 | Creación de plugins JUCE | Más de código que de diseño; para la fase de implementación |
| `danielraffel/juce-agent-toolkit@juce-visage-ui` | 40 | UI con Visage (GPU) sobre JUCE | No encaja: cambiaría el motor gráfico |
| `nextlevelbuilder/ui-ux-pro-max-skill@ui-ux-pro-max` | 501 K | UI/UX general (ya disponible como `anthropic-skills:ui-ux-pro-max`) | Útil como reglas generales, pero es web/móvil |
| `anthropics/skills@frontend-design` | 1,2 M | Diseño frontend | La más robusta, pero para web responsiva, no para una ventana fija de plugin |
| `nextlevelbuilder/...@design-system`, `arvindrk/extract-design-system` | 69 K / 133 K | Design systems web (tokens, Tailwind) | Sirvió de patrón para estructurar los tokens de §5 |

**Elección:** `audio-plugin-ui-ux` (hornfisk) como guía principal, con su lista de comprobación aplicada en §5.8, y `plugin-accessibility` (maru) para §5.6.

---

## 2. Referencias (10) y tabla comparativa

Fuentes consultadas en la web (manuales, páginas oficiales y reseñas 2024-2026). Marco **[V]** lo que leí en la fuente y **[S]** lo que es mi lectura o supuesto. El manual de Scaler 3 devolvió 403 y el de Orb ya no existe (producto retirado), así que para esos dos me apoyo en notas de versión y reseñas.

| # | Referencia | Qué hace bien | Patrón que copiamos | Qué evitamos |
|---|---|---|---|---|
| 1 | **Scaler 3** (3.2 nov 2025, 3.3 jul 2026) | 3 páginas claras: Browse, Create, Arrange [V]. Una progresión maestra de la que cuelgan los demás carriles [V]. Busca por emoción y energía (Dark/Bright) [V] | Pocas pestañas de primer nivel (las nuestras: Generar, Proyecto FL, Patrones). La emoción como filtro principal | Su página Arrange con carriles por instrumento: es justo lo que Pablo rechazó. Los usuarios piden zoom y mute que no estaban [V: foro] |
| 2 | **Captain Plugins Epic** (Mixed In Key) | Módulos enlazados: el bajo y la melodía siguen a los acordes [V]. Presets por género. "Magic buttons", octava, ritmo ×2/÷2 [V] | Botones de un clic tipo "más/menos notas", "otra parecida". Cargar preset eligiendo qué aplicar (acordes, ritmo, sonido) | Cinco plugins separados: obliga a cargar y enrutar cinco instancias. Nosotros, todo en una |
| 3 | **Orb Producer Suite 3 → LANDR Composer** | Panel de ajustes contextual; acordes, melodía, bajo y arpegio en uno [V: LANDR] | Panel contextual de la pista seleccionada (a la derecha) | Producto retirado y sin actualizaciones [V]: aviso de no depender de servicios en la nube |
| 4 | **Cthulhu** (Xfer) | Pocos controles y muy directos; cada paso del arpegio se dibuja en una gráfica [V: manual 1.1, reseñas] | Rejilla de pasos dibujable y "candado" por elemento (nuestro "Fijar") | Interfaz pequeña y no escalable (2015) |
| 5 | **Phrasebox 2** (Venomode) | Generador por reglas con un clic, frases dibujadas en piano roll, polirritmos y euclídeos [V: KVR] | Reglas visibles: "por qué suena así" en vez de una caja negra | Curva de aprendizaje alta y problemas de enrutado MIDI en algunos DAW [V: reseñas]. Nuestro envío no depende de la salida MIDI |
| 6 | **XO** (XLN Audio) | Escuchar antes que buscar en carpetas; cambiar sonidos o patrones de uno en uno o todos; arrastrar MIDI o audio a la DAW [V] | Variaciones como tarjetas que se escuchan con un clic; arrastrar en un bloque visible | El mapa de samples por similitud: precioso pero no es lo que necesita Pablo |
| 7 | **FabFilter Pro-Q 4** | La pantalla interactiva ocupa la ventana; controles flotantes solo de lo seleccionado; barra inferior con lo global; **Tamaño y Escala separados**; pantalla completa; A/B, deshacer [V: ayuda online] | Separar "Tamaño" (más rejilla) de "Escala" (todo más grande). Deshacer siempre arriba. Lectura del valor al pasar el ratón | Su densidad de opciones en el panel experto |
| 8 | **Serum 2** (Xfer) | Redimensionar arrastrando la esquina o desde el menú del logo, y guardar el tamaño por defecto [V: manual] | Arrastrar esquina + menú de tamaños + "usar como predeterminado" | Escalas no enteras borrosas [V: foro] y elementos apretados [V: MusicRadar]: escalas recomendadas 100/150/200 y dibujo vectorial |
| 9 | **Arturia Pigments 6** | "Quick Edit" para lo esencial y vistas profundas aparte; tema claro nuevo; "nunca abruma" [V: CDM, MusicRadar] | Dos niveles: lo esencial a la vista, lo profundo plegado. Nuestro modo Fácil / Completo | La profundidad que "frena si solo quieres un bajo" [V: reseña]: el modo fácil lo evita |
| 10 | **Kits profesionales de UI de plugins 2025-2026**: Faceplate (diseñador visual para JUCE WebView2, feb 2026, v0.9.5, 60+ componentes con enlace a parámetros) [V: foro JUCE]; kits Figma de UI Mother (p. ej. FM X7) [V: KVR]; JUCE 8 con interfaces web [V: anuncio JUCE 8] | Biblioteca de componentes con estados, variables de color y "skins" | Pensar la UI como **componentes con estados y tokens** (§5), igual que un kit de Figma | Pasar a WebView ahora: Faceplate está "en evolución, con fallos" [V] y añadiría otra capa. Seguimos con componentes JUCE nativos |

Fuentes:
- Scaler 3: https://www.soundonsound.com/news/scaler-music-introduce-scaler-3 · https://www.kvraudio.com/news/scaler-music-updates-scaler-to-v3-2-65522 · https://forum.scalermusic.com/t/scaler-3-latest-version/20939/13 · https://forum.scalermusic.com/t/user-interface-suggestions/20030
- Captain Plugins Epic: https://mixedinkey.com/captain-plugins/
- Orb / LANDR Composer: https://landr.com/plugins/producer-suite-3
- Cthulhu: https://medias.audiofanzine.com/files/cthulhu-manual-475318.pdf · https://www.xferrecords.com/products/cthulhu
- Phrasebox 2: https://www.kvraudio.com/product/phrasebox-2-by-venomode · https://www.pluginboutique.com/products/6072
- XO: https://www.xlnaudio.com/products/xo · https://www.musicradar.com/reviews/xln-audio-xo
- FabFilter Pro-Q 4: https://www.fabfilter.com/help/pro-q/using/overview · https://www.soundonsound.com/reviews/fabfilter-pro-q-4
- Serum 2: https://xferrecords.com/web-manual/serum-2/resizing-the-ui · https://www.musicradar.com/music-tech/plugins/a-copy-of-serum-might-be-the-smartest-investment-any-budding-producer-makes-xfer-serum-2-review
- Pigments 6: https://cdm.link/tag/pigments-6 · https://musicradar.com/music-tech/soft-synths/unprecedented-sound-design-freedom-arturia-launches-the-new-feature-packed-pigments-6
- Kits: https://forum.juce.com/t/faceplate-a-visual-ui-designer-for-juce-webview2-plugins/68135 · https://www.kvraudio.com/product/fm-x7-by-ui-mother · https://www.kvraudio.com/news/juce-8-now-available-61009

**Lo que sale de las 10:** pocas pestañas; un solo botón principal por pantalla; las variaciones se escuchan con un clic; lo profundo plegado; tamaño y escala separados; deshacer siempre a mano; nada de carriles por instrumento; nada que dependa de la salida MIDI del plugin.

---

## 3. Propuesta de interfaz

### 3.1 Principios
1. **Un botón naranja grande por pantalla** (Generar arriba en la vista principal, Enviar a FL abajo; en el modo fácil, "Crear música" y "Me gusta: a FL").
2. **Más procesos dentro, menos controles fuera.** El motor decide tempo, densidad, figura, agrupación, swing y humanización a partir del género, la emoción y la parte (motor.md §5.8). En pantalla solo queda lo que Pablo toca a menudo.
3. **Nada se pierde**: todas las funciones de v1 siguen, en "Más ajustes" plegado, en la pestaña correspondiente o en Ajustes (tabla §3.8).
4. **Lo que no se puede hacer en FL no tiene botón** (cargar plugins o presets, crear clips en la playlist): como mucho, un texto "solo desde FL (o pídeselo a Claude)".
5. **Siempre se ve el estado**: FL (bridge), Claude, IA local y lo que se está enviando.

### 3.2 Estructura de la ventana (modo Completo, 1440 × 900)

| Zona | Alto / ancho | Contenido |
|---|---|---|
| Barra superior | 60 px | Logo · **Fácil / Completo** · pestañas **Generar · Proyecto FL · Patrones por género** · preset (punto naranja si está cambiado) · Deshacer · estado **FL (tempo) · Claude · IA local** · Ajustes · ? |
| Barra de generar | 72 px | Género · Emoción · Parte (7 botones) · Compases · Tono · lápiz (Describir / Claude) · **Generar** |
| Pistas (izquierda) | 250 px | Percusión y Melódicos; por pista: color, nombre, **canal de FL de destino** debajo, M, S, interruptor. "+ N pistas que no usa este género" |
| Centro | resto (≈ 780 px) | Barra de la rejilla (pista, "Detrás:" Kick/Acordes/+, **Semilla · fijar**, pasos, −/+/Ajustar) · **rejilla / piano roll** (≈ 780 × 400) · **8 variaciones** en una fila |
| Panel de la pista (derecha) | 330 px | Nombre, Mono, Fijar · Densidad · Octava · Duración de nota · Cómo toca · Swing · plegables "Más ajustes" (Ritmo · Expresión · Propio), "Sonido al escuchar", "Armonía" · "Por qué suena así" |
| Barra de acciones | 76 px | Escuchar · Guardar todo · Tu melodía / audio · ⇲ Arrastra (pista) · **Enviar a FL** (recuerda modo y n.º de pistas) |
| Barra de ayuda | 32 px | Explicación con ejemplo del control bajo el ratón · atajos de teclado |

### 3.3 Flujo principal
1. Elegir **género, emoción y parte** (los tres a la vista, en la misma línea).
2. **Generar** (tecla G). El motor genera 24-32 candidatas y enseña las 8 mejores y más distintas (motor.md §5.7).
3. **Elegir variación** con un clic o teclas 1-8; Espacio para escuchar.
4. Retocar si hace falta: densidad y swing en vivo, o la rejilla.
5. **Enviar a FL** (o arrastrar).

### 3.4 Envío a FL (pantalla 2)
- Ventana sobre la principal, con dos pestañas: **Enviar al piano roll** y **Traer desde el piano roll**.
- **Tabla de pistas**: casilla · pista · **canal de FL** (lista leída por el bridge; se propone el del mismo nombre y se guarda por nombre del canal) · **patrón** destino ("Drop A (nuevo)" o uno existente) · **camino** (`pasos` para batería en 1/16, `piano roll` para melódicas; arquitectura.md §2.3).
- **4 modos con dibujo**: Sustituir · Pegar detrás (en el compás siguiente) · Pegar delante (lo de antes se corre compases enteros) · Trocear en slices (tamaño 1/1-1/16 y operación: reordenar, stutter, gate, reverse, medio, doble, huecos; opción "un trozo por pattern").
- **Vista previa** del patrón resultante (una fila por pista).
- **Red de seguridad**: casilla "Copia del pattern antes de sustituir" (activada) y botón **Deshacer último envío**.
- **Aviso ámbar de un clic por sesión** para armar el script del piano roll ("Tools > Scripting > Rhythm AI - Aplicar"). La batería por pasos no lo necesita.
- **Progreso por pista** mientras envía (preparar · escribir · comprobar, con ✓ o ✗ y motivo) en la barra de ayuda (`envio.progreso` de arquitectura.md §5.2).
- **Sin bridge**: la ventana solo ofrece arrastrar y "Guardar .mid".

### 3.5 Traer desde el piano roll (pantalla 3)
- Canal + patrón de FL → pista del plugin.
- **Comparación** con lo enviado (igual / añadida en FL / borrada en FL / otra velocity), gracias al hash del clip enviado.
- **Cómo guardarlo**: como variación nueva "Editada en FL" (por defecto; hija de la original y con la pista **fijada**, motor.md), sobrescribir la variación, o usarlo como Tu melodía.
- Batería: se lee directa por pasos. Melódicas: script "Rhythm AI - Enviar al plugin" en el piano roll de FL. Alternativa siempre disponible: **Cargar .mid o .flp** (Exportar MIDI en FL: Mayús+Ctrl+M).

### 3.6 Proyecto FL (pantalla 4)
- Cabecera: archivo, "leído hace 2 s", Actualizar, Tempo editable, Play en FL, **Guardar proyecto…** (pide confirmación).
- **Canales** (Channel Rack): nombre, plugin, insert de salida. Doble clic = destino de la pista del mismo nombre.
- **Mixer en vivo**: fader, M/S, nombre, color, medidor (picos antes del fader, 5 Hz solo con la pestaña abierta).
- **Insert elegido**: efectos con interruptor (sí se puede por evento REC), parámetros con valor real (dB, Hz, %) y **lectura por tandas de 10** (los bucles largos de lectura cuelgan FL).
- **Canal elegido**: volumen, paneo, tono y los parámetros leídos de su plugin (Serum 2: macros, cutoff...).
- **Escuchar del mixer** (entrada desde el mixer): el efecto compañero **"Rhythm AI Oído"** en un insert manda su audio al plugin: "Pasar a MIDI" (Desde audio) o "Seguir ritmo" (kick y golpes reales). Si la prueba P-08 confirma el sidechain al VST de canal, el selector lista también inserts sin Oído.
- Lo que no se puede: cargar o quitar plugins y presets (texto, no botón).

### 3.7 Patrones por género (pantalla 5)
- Filtros: Género · Comparar con · Emoción · Parte · Variación (con su semilla) · Mostrar (todos / solo avisos / solo lo que cambia).
- Tabla por instrumento: ajuste · valor real en el género A + origen · valor en el género B + origen · **Aviso**.
- Origen (contrato de decisiones.md): **G** género/estilo · **E** emoción · **P** parte · **U** usuario · **D** descripción o Claude · **A** azar (con semilla) · **C** crítico interno. Letra + color, nunca solo color.
- Avisos resaltados: "¡al azar sin control!", "¡pisado por la parte!" (el caso real de hoy: Groove quita el relleno que pide el género), "igual en todos los géneros", "muerto".
- Resumen: ajustes mirados, cuántos de cada origen, avisos, cuántos iguales que el otro género.
- **Copiar para Claude** y **Exportar CSV** (mismas columnas que `styleTable`/`explain`).
- Se llega también desde "Por qué suena así" del panel de la pista (filtrado a esa pista y variación).

### 3.8 Dónde queda cada función de v1 (ninguna se pierde)

| Función v1 | Dónde está en 2.0 |
|---|---|
| Géneros, subgéneros, emociones (20), Al azar | Barra de generar (Fácil: 6 + "Otro…") |
| Variar estilo | Botones "Otra parecida / Otra distinta" (distancia 0,2 / 0,7) y en "Describir…" |
| Parte (Intro … Tema entero) | Barra de generar |
| 8 variaciones | Fila de tarjetas bajo la rejilla |
| Pistas melódicas y percusión por pieza, Mute/Solo/Mono | Lista de pistas + panel |
| Rejilla editable (4-96 pasos, zoom, mover, duración, velocity, deshacer) | Centro, igual que hoy |
| Densidad y swing en vivo | Panel de la pista |
| Opciones rítmicas (figura, puntillo, tresillos, ~25 agrupaciones) | Más ajustes > Ritmo |
| "Más" (Ritmo / Expresión / Propio) sin duplicados | Más ajustes (nombres unificados de motor.md §7.2: "Relleno de fin de frase", "Forma", "Rol", "Patrón"+"Complejidad", "Desplazamiento"/"Dónde cae", "Relación con el kick") |
| Tu melodía (.mid, .flp, grabar) y Desde audio | Botón "Tu melodía / audio" (ventana actual de Desde audio, aprobada) |
| Descripción por texto y petición a Claude | Lápiz "Describir…" |
| Armonía con pista fijada | Panel > Armonía · botón Fijar |
| IA local Ollama | Estado arriba + Ajustes |
| Sonido por pista (interno, sample, VST3, canal FL) | Panel > Sonido al escuchar |
| Guardar todo, arrastrar .mid | Barra de acciones |
| Presets .rhythmai | Píldora del preset arriba |
| Servidor MCP, Conectar con Claude Desktop | Estado "Claude" arriba (clic = detalle y asistente) + Ajustes |
| Ayuda en 3 capas, Ajustes con Novedades | Igual (§5.5) |

### 3.9 Modo fácil (pantalla 6)
- Es lo que se ve **la primera vez**; el interruptor Fácil / Completo se recuerda.
- 3 pasos grandes: **¿Qué música?** (6 tarjetas, "Otro…" abre la lista), **¿Cómo quieres que suene?** (6 emociones en lenguaje de calle + "Sorpréndeme"), **¡Crear música!**
- 8 resultados grandes con play. Abajo: Otra parecida · Otra distinta · Más / menos notas · ⇲ Arrástrala a FL · **Me gusta: a FL** (todas las pistas a sus canales en Sustituir).
- Sin rejilla, sin ajustes. Parte Drop y 8 compases por defecto; tempo y tono del proyecto de FL si está conectado.
- Criterio de éxito: un niño hace un MIDI en **3 clics** sin leer nada.

### 3.10 Tamaño de ventana y escalado
- **Por defecto 1440 × 900 px lógicos al 100 %** (hoy 1320 × 812). Cabe en una pantalla 1920 × 1080 con la barra de tareas y el marco de FL [S: resolución de Pablo no confirmada].
- **Mínimo 1200 × 760**, máximo el de la pantalla. Arrastrar la esquina cambia el **Tamaño** (más rejilla y más pasos visibles; los paneles laterales mantienen su ancho).
- **Escala** aparte (como Pro-Q 4): 75 · 100 · 125 · 150 · 175 · 200 %, en Ajustes y en el menú del logo, con "usar como predeterminado" (como Serum 2). Recomendadas 100/150/200 % para que todo salga nítido.
- En pantallas 4K: escala 150-200 % automática si el sistema lo pide (Windows escala por monitor).

---

## 4. Lista de pantallas de la maqueta

| # | Pantalla | Archivo | Qué enseña |
|---|---|---|---|
| 1 | Vista principal (modo Completo) | `docs/2.0/maqueta/1-principal.png` | Flujo género → emoción → parte → Generar; pistas con canal destino; rejilla con notas de fondo; 8 variaciones; panel de la pista; Enviar a FL y arrastrar; estado FL/Claude/IA; barra de ayuda |
| 2 | Enviar a FL Studio | `docs/2.0/maqueta/2-enviar.png` | Canal y patrón por pista, camino (pasos / piano roll), 4 modos con dibujo, trozos, vista previa, copia del pattern, aviso de un clic por sesión, deshacer |
| 3 | Traer desde el piano roll | `docs/2.0/maqueta/3-traer.png` | Comparación enviado ↔ editado en FL y 3 formas de guardarlo; plan B con .mid/.flp |
| 4 | Proyecto FL (mixer y canales) | `docs/2.0/maqueta/4-proyecto.png` | Canales, mixer en vivo, insert con efectos y parámetros, canal elegido, Escuchar del mixer (Oído), tempo/play/guardar |
| 5 | Patrones por género | `docs/2.0/maqueta/5-patrones.png` | Valor real por instrumento, comparación de géneros, origen G/E/P/U/D/A/C, avisos, resumen, CSV y copiar para Claude |
| 6 | Modo fácil | `docs/2.0/maqueta/6-facil.png` | 3 pasos, 8 resultados grandes, otra parecida/distinta, Me gusta: a FL |

Revisión hecha a mano sobre cada PNG (leídas una a una tras cada cambio): se corrigieron un choque de nombre de clase CSS que superponía textos, la barra superior que se salía por la derecha, la fila de "Parte" cortada, las tarjetas de modos que se salían de la ventana de envío, la vista previa que pisaba el pie, la fila "Escuchar del mixer" cortada y varios números de anotación que tapaban textos. Un detector automático de textos desbordados (en el script de capturas) quedó sin avisos.

Script de capturas (fuera de la maqueta): `/tmp/maqueta-tools/shot.js`.

---

## 5. Design system

### 5.1 Color (tokens)
| Token | Valor | Uso |
|---|---|---|
| `bg` | `#121417` | Fondo de la ventana |
| `bar` | `#15181c` | Barras superior, de generar y de ayuda |
| `panel` | `#1a1d22` | Paneles |
| `cell` | `#22262d` | Campos, botones, tarjetas |
| `cell2` / `line` | `#2a2f37` | Selección suave, líneas |
| `line2` | `#353b45` | Bordes de botones secundarios |
| `text` | `#e8eaed` | Texto principal |
| `dim` | `#9aa0aa` | Etiquetas y texto secundario (sube desde `#8b919b`) |
| `faint` | `#6b717b` | Solo deshabilitado y números de regla |
| `accent` | `#ff7a3d` | Acción principal, selección, pista activa en tarjetas |
| `ok` / `warn` / `err` / `info` | `#3cc98a` / `#f5c542` / `#ff5d5d` / `#4aa8ff` | Estados (conectado, aviso, error, información) |
| Instrumentos | kick `#ff7a3d`, bajo `#4aa8ff`, acordes `#b18cff`, pad `#3cc9a7`, lead `#ff6fa8`, pluck/synth `#9be15d`, hat `#f5c542`, FX `#5ad1e6` | Los de hoy (`Palette::forInstrument`) |
| Origen | G `#4aa8ff`, E `#b18cff`, P `#8b919b`, U `#3cc9a7`, D `#ff6fa8`, A `#f5c542`, C `#ff9f6b` | Marcas de la tabla de patrones (siempre con letra) |

Regla: un solo color de acento (naranja). Los colores saturados son estado o instrumento, nunca decoración.

**Contraste medido (WCAG 2.1):** text/bg 15,3:1 · text/cell 12,6:1 · dim/panel 6,4:1 · dim/cell 5,8:1 · texto oscuro sobre naranja 6,9:1 · naranja sobre panel 6,5:1 · letras de origen sobre sus colores ≥ 5,8:1 · aviso ámbar 9,3:1. **Falla:** `faint` sobre panel 3,4:1 (solo para deshabilitado o regla, nunca texto útil) y la pista del interruptor apagado `#3a404b` sobre panel 1,6:1 → añadir borde `#5b636f` (≥ 3:1) al interruptor apagado.

### 5.2 Tipografía
- Familia: **Inter** incrustada (licencia OFL, por `BinaryData`) para que se vea igual en todos los PC y tener **cifras tabulares**; respaldo Segoe UI (la de hoy en Windows).
- Escala (al 100 %): 12 etiquetas y ayuda · 13 secundaria · 14 cuerpo y botones · 15 campos · 17 títulos de panel · 21 título de ventana · 26 botón grande del modo fácil.
- Números (tempo, dB, %, semilla) siempre con cifras tabulares y **con unidad**.
- Nunca encoger texto para que quepa: se cambia el diseño.

### 5.3 Tamaños mínimos y rejilla
- Base 4 px; espacios 8 / 14 / 20 / 24.
- Alto de control: 30 (pequeño, barras de herramientas) · 38-40 (normal) · 52 (principal) · 60-84 (modo fácil).
- Zona de clic mínima 24 × 24 px al 100 % (M/S); botones de uso frecuente ≥ 38 px de alto.
- Texto mínimo 12 px al 100 %.
- Máximo 7 controles principales a la vista por zona (Hick); lo demás plegado.

### 5.4 Estados de los componentes
| Estado | Cómo se ve |
|---|---|
| Normal | `cell`, texto `text` |
| Encima (hover) | `cell` +8 % de luz, consejo a los 400 ms |
| Pulsado | `cell` −8 % de luz |
| Seleccionado | Borde 2 px `accent` + fondo `#2a221e` (tarjetas) o relleno `accent` (segmentados) |
| Foco de teclado | Anillo 2 px `accent` al 60 % fuera del control |
| Deshabilitado | Opacidad 45 % y texto `faint` (no solo gris) |
| Cargando / enviando | Barra de progreso fina en el botón + texto en la barra de ayuda ("Bajo: escribiendo…") |
| Error | Borde `err` + mensaje con qué hacer ("FL tiene un diálogo abierto: ciérralo") |
| Estado de FL | Gris = no conectado · Ámbar = sin script / ocupado / falta armar el piano roll · Verde = listo (mismos estados que `fl.estado`) |
| Cambiado (preset) | Punto naranja junto al nombre |

### 5.5 Ayuda en 3 capas (se mantiene)
1. **Consejo corto** al pasar el ratón (400 ms; en continuos, con el valor y la unidad).
2. **Barra de ayuda** abajo: qué hace + un ejemplo ("Densidad: 30 % = bajo con huecos; 80 % = bajo rodante continuo") + atajos.
3. **Guía "?"** de 4 pasos (sale sola la primera vez; en modo fácil, 3 pasos).
- Más: "Por qué suena así" (traza del motor) y mensajes de error con la acción que lo arregla.

### 5.6 Accesibilidad
- Teclado: Tab en orden de lectura; G generar; Espacio escuchar; 1-8 variación; Ctrl+Z / Ctrl+Y; Esc cierra ventanas. No capturar teclas de FL salvo con el foco dentro del plugin.
- Lectores de pantalla: JUCE tiene accesibilidad desde la 6.1 [V: JUCE]; cada control con `setTitle`/`setDescription` y valor con unidad; los componentes dibujados a mano (rejilla, tarjetas, tiras del mixer) necesitan su `AccessibilityHandler`.
- Nada solo por color: origen con letra, modos con dibujo y nombre, estado de FL con texto.
- Escala 75-200 % sin cortes; controles ≥ 24 px.
- Valores que se pueden teclear (doble clic en el valor), restablecer (doble clic o Ctrl+clic) y ajuste fino (Mayús+arrastrar).
- Movimiento: sin animaciones necesarias; respeta "reducir movimiento".

### 5.7 Cómo se traduce a JUCE
- **`Look2 : juce::LookAndFeel_V4`** con una estructura `Tokens` (los colores de §5.1, tamaños de §5.3, fuente). Sustituye a `ModernLook`/`Palette` de hoy. `setColour` para los ids estándar y `draw*` propios para botón, segmentado, interruptor (con borde), barra, popup y tooltip.
- **Componentes propios** (uno por archivo, con sus estados): `TopBar`, `StatusPill` (FL/Claude/IA), `GenerateBar`, `SegmentedControl` (Parte, Fácil/Completo), `TrackRow`, `PianoRollView` (la rejilla actual), `VariationCard`, `TrackPanel` (con `CollapsibleSection`), `ActionBar`, `HelpBar`, `SendDialog` (`ModeCard`, `PatternPreview`), `ImportDialog` (`DiffRoll`), `ProjectView` (`ChannelList`, `MixerStrip`, `ParamRow`, `Knob`), `PatternTable` (`OriginBadge`), `EasyView` (`BigTile`).
- **Maquetación** con `juce::Grid` y `juce::FlexBox` sobre un diseño lógico de 1440 × 900. **Escala** con `AudioProcessorEditor::setScaleFactor` (como hoy, ampliando a 75-200 %) y **Tamaño** con `setResizable` + `ComponentBoundsConstrainer` (mín. 1200 × 760); el exceso de ancho va a la rejilla. Tamaño y escala se guardan en el estado del plugin.
- **Datos**: la UI escucha el `ValueTree` del `model` (arquitectura.md §4.2) y llama comandos asíncronos (`enviar`, `traer`, `fl.set`). **Nunca espera a FL en el hilo de mensajes**: los botones muestran "enviando…" y se actualizan por callback.
- **Rendimiento**: medidores del mixer a 5 Hz solo con la pestaña visible; rejilla con `setBufferedToImage` en el fondo y redibujo solo de notas; sin imágenes rasterizadas (todo vectorial, nítido a cualquier escala).
- **Alternativa no elegida**: UI en WebView de JUCE 8 (la maqueta HTML se podría reutilizar). Se descarta por ahora: más peso, otra capa entre la UI y el modelo, y menos control del hilo de mensajes dentro de FL.

### 5.8 Lista de comprobación (skill audio-plugin-ui-ux) aplicada a la maqueta
- Cada control principal con etiqueta y valor con unidad: sí (densidad, swing, dB, Hz, %, semilla).
- Un solo acento, sin color decorativo: sí.
- Contraste ≥ 4,5:1 en texto y ≥ 3:1 en controles: sí salvo el interruptor apagado (corregido en tokens) y `faint` (solo deshabilitado).
- Agrupar por cercanía antes que por cajas: sí (paneles solo para las 3 columnas).
- Deshacer y A/B: deshacer siempre arriba; A/B se cubre comparando variaciones (teclas 1-8).
- Comprobado visualmente: sí en la maqueta (capturas revisadas). **No comprobado en el plugin real** (fase de solo informe).

---

## 6. Ajustes hechos por los contratos de los demás departamentos

| De | Contrato | Cambio en la maqueta |
|---|---|---|
| Motor (decisiones.md) | Origen único por valor: estilo, emoción, parte, usuario, descripción, azar, crítico; semilla visible; columna de alerta | Marcas G/E/P/U/D/A/C, columna **Aviso**, semilla en la rejilla y en el filtro de variación, ejemplo real "pisado por la parte" |
| Motor | Lo que vuelve de FL = variación "Editada en FL", hija, pista fijada | Texto de la opción por defecto en "Traer" |
| Motor | Pegar detrás redondea al compás; delante mueve compases enteros; Trocear = slicer musical (reordenar, stutter, gate, reverse, medio, doble, huecos) | Descripciones de los modos y campo "Trozos" |
| Motor | Modo fácil: género, emoción/sorpresa, parte, Generar; "otra parecida", "otra distinta", más/menos notas y energía | Botones del modo fácil |
| Motor | Duplicados unificados | Nombres de "Más ajustes" en §3.8 |
| Arquitectura | No hay API de notas: batería por pasos, melódicas por script del piano roll armado una vez por sesión | Columna **Camino** y aviso ámbar en Enviar; texto en Traer |
| Arquitectura | Copia del pattern antes de sustituir (activada por defecto) | Casilla en Enviar |
| Arquitectura | Vuelta melódica puede fallar en Windows (P-03) | Botón "Cargar .mid o .flp" en Traer |
| Arquitectura | Audio del mixer al VST de canal sin confirmar; efecto compañero "Rhythm AI Oído" seguro | "Escuchar del mixer con Rhythm AI Oído" |
| Arquitectura | Estados `desconectado / sin_script / ocupado / listo / listo_sin_pyscript`; no poner botones de lo imposible; guardar con confirmación | Estados de §5.4; "Guardar proyecto…"; "solo desde FL (o pídeselo a Claude)" |
| Arquitectura | Picos a 5 Hz solo con el panel visible | Nota en Proyecto FL |

---

## 7. Pendientes y riesgos de diseño
- Confirmar la resolución y la escala de Windows del PC de Pablo antes de fijar 1440 × 900 por defecto.
- Probar la maqueta con Pablo (5 minutos): ¿encuentra Enviar a FL, Traer y Patrones sin ayuda? ¿El modo fácil se entiende sin leer?
- La pestaña Patrones depende de `styleTable`/`explain` del motor; sin ellos solo se puede enseñar el CSV de Calidad.
- La rejilla es la pieza más cara de rehacer; conviene **conservar la de v1** (ya pulida) y cambiar solo su marco.
- Si P-08 sale bien, simplificar "Escuchar del mixer" (sin Oído).
