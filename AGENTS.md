# AGENTS.md: guía para cualquier IA que continúe este proyecto

Este archivo es para una IA (Claude, Grok, GPT, Gemini u otra) que va a seguir el trabajo de **Rhythm AI** como si estuviera en el proyecto desde el principio. Léelo entero antes de tocar nada. El historial detallado de decisiones está en [`docs/MEMORIA-PROYECTO.md`](docs/MEMORIA-PROYECTO.md): léelo también.

## 1. Qué es el proyecto

**Rhythm AI** es un plugin VST3 para **FL Studio 2026 (Windows)** que genera ideas MIDI con IA (batería pieza a pieza, bajo, acordes, pad, lead, pluck, synth, FX). El usuario elige una variación, la escucha y la lleva al piano roll de FL. Hecho con JUCE 8 (C++), compilado en GitHub Actions con MSVC.

- Dueño: **Pablo**, productor (hardcore, gabber, hardstyle, newstyle, techno). Uso personal. **Escribe en español**: responde siempre en español, claro, sin jerga, con mensajes cortos (1-2 frases por paso).
- Regla de oro: **sin pagar por generación**. La IA es un modelo local (Ollama, qwen2.5:3b en un PC de 16 GB) más un motor de reglas y teoría que siempre funciona. Nada de APIs de pago dentro del plugin. Claude entra solo por MCP con el plan de Pablo.
- Repo: `github.com/mejoresiagratis-code/rhythm-ai-plugin` (privado).

## 2. Plan vigente (manda sobre todo)

La fuente de verdad es [`ROADMAP.md`](ROADMAP.md), [`docs/2.0/`](docs/2.0/) y [`docs/adr/`](docs/adr/). Resumen al 13 dic 2026:

| Fase | Estado |
| --- | --- |
| Ya (v1 estable, v1.0.58) | Hecha. La última 1.x.x; no recibe funciones nuevas |
| Fase 0 · Pruebas en FL | Hecha (11 dic) |
| Fase 1 · Base y verdad | Hecha y publicada (v2.0.21; un solo Rhythm AI en v2.0.25) |
| **Fase 2 · Envío y mejor música** (versión 2.1.0, 4 semanas, solo VST3) | **En marcha desde el 13 dic**: semana 1 hecha y probada por Pablo (valores por género, compose y slice, base del aspecto, IA local y Claude validadas contra el género); siguiente, semana 2 (#32 enviar a FL, #35, #51). Se trabaja versión por versión: una sola compilación en pruebas |
| Fase 3 · Vuelta y mixer | Pendiente |
| Fase 4 · Instalador y skill | Pendiente |
| Fase 5 · Opcional (.flp, modelos ONNX) | A decidir |

Plan detallado de la Fase 2: [`docs/2.0/fase-2.md`](docs/2.0/fase-2.md). Los issues (#7-#66) están en hitos por fase.

## 3. Lo ya decidido por Pablo: NO se cambia ni se reabre

- Sin pagar por generación. Windows + FL Studio.
- **Un solo Rhythm AI** (ADR 0009): la 2 sustituye a la 1. En la lista de FL se llama "Rhythm AI"; dentro se ve "Rhythm AI 2". Un instalador (`installer/RhythmAI.iss`, AppId fijo, instala encima), un servidor MCP (`rhythm-ai`).
- Cada pieza de percusión es una pista propia; sola sale en **C5 (MIDI 60)** con la nota editable; varias juntas, notas GM. El Riser va en el grupo FX, fuera del kit.
- **El género guía todas las generaciones** ("Según género"); lo que Pablo fija a mano manda siempre. **Newstyle y Hardstyle son géneros distintos** (Newstyle = pitos de la Masía, 180 BPM, lead AAAB, acordes completos).
- **No quitar funciones.** Los rediseños son visuales y de arreglos. Nada de interfaces de carriles ni recargadas; Pablo quiere algo fácil de manejar (modo Fácil + modo Completo).
- El plugin solo suena con **Escuchar**, no con el play de FL.
- Fase 2: versión 2.1.0; comparativa a ciegas en Gabber 90s, Hardstyle, Hard techno, Melodic techno y House; percusión un canal por pieza (FPC opcional); estrellas del crítico ocultas; compilaciones semanales.
- Descartados por ahora: botón de presets "con botón" (#64) y propuesta de mezcla (#65). Standalone aparcado (#62), no se quita.
- Lo que cambie el sonido va a la Fase 2 y se escucha antes (la Fase 1 mantuvo el sonido con pruebas "golden").
- **Nada de código sin aprobación de Pablo; a `main` solo con su "súbelo" o "sí".** Los PR van en borrador.

## 4. Reglas para hablar con FL (ADR 0008)

Resumen de [`docs/adr/0008-reglas-fl-2613.md`](docs/adr/0008-reglas-fl-2613.md). Se probaron en el FL 26.1.3 de Pablo y romperlas **cuelga FL**:

1. **Una orden a la vez** al bridge; multis de 8 escrituras como máximo.
2. **Nada mientras el proyecto carga** (esperar a que responda `ping`).
3. Si el plugin no puede abrir los puertos MIDI, usa `RAIPuenteMidi.exe` (proceso aparte, junto al `.vst3`).
4. Batería: **encender el paso (`setGridBit`) antes** de darle velocity o tono.
5. **Deshacer propio** del plugin: Ctrl+Z de FL no deshace los pasos escritos por el bridge.
6. **Archivos solo desde scripts del piano roll** (`.pyscript`). El script de dispositivo (bridge) no puede leer ni escribir archivos; nunca tocar archivos dentro de `OnSysEx`.
7. Ctrl+Alt+Y solo con FL delante.
- Probar siempre en una **copia** de un proyecto, nunca en el bueno.

## 5. Compilar y probar

- **Producción:** GitHub Actions (`.github/workflows/build-windows.yml`) compila con MSVC, pasa pluginval nivel 10, crea el instalador con Inno Setup y, solo en `main`, lo publica en Releases como `2.0.N` (N = número de ejecución). Pablo revisa las compilaciones: no esperes ni sondees en bucle.
- **Pruebas en Linux** (`.github/workflows/pruebas-linux.yml`): `cmake -B build -G Ninja -DRHYTHMAI_BUILD_TESTS=ON`, luego `cmake --build build --target RhythmAITests RhythmAIHostQA`, y ejecutar `RhythmAITests` y `RhythmAITests --golden tests/golden`. Hacen falta paquetes -dev de libx11, xrandr, xinerama, xcursor, freetype, fontconfig, curl y alsa.
- **Golden** (`tests/golden`, 66 archivos): fijan el sonido del motor. Regenerarlos solo con un commit "regenerar golden" y cuando el cambio de sonido esté aprobado.
- **Compilar en el PC de Pablo:** Visual Studio 2022 + `cmake -B build -A x64` y `cmake --build build --config Release --target RhythmAI_VST3` (ver README).
- **Trampas de MSVC:** no usar literales compuestos; no capturar structured bindings en lambdas; no usar `this` en una init-capture de una lambda anidada (crear el `SafePointer` fuera). Cada versión nueva lleva su entrada en Novedades (`SettingsPanel::changelog()` en `Source/PluginEditor.cpp`).
- Los PR de solo documentos no compilan (`paths-ignore`).

## 6. Dónde está cada cosa

- Código: `Source/` (motor: `Engine.*`, `Style.*`; estilos como datos en `Resources/estilos/*.json`, 22 géneros), `Resources/mcp/herramientas.json` (tabla de herramientas MCP), `bridge/device_ClaudeBridge2.py` (script de dispositivo de FL, v2), `fase0/` (kit de pruebas), `installer/`, `tools/planificacion` y `tools/qa`.
- Documentos: `ROADMAP.md`, `README.md` (describe la v1 y su uso), `CONTRIBUTING.md`, `docs/2.0/` (informe, arquitectura, motor, diseño, calidad, decisiones, fase-2, music-skills, ollama, maqueta, propuesta completa), `docs/adr/0001-0009`, `docs/MEMORIA-PROYECTO.md`.
- Seguimiento: issues y PR en GitHub (milestones Ya, Fase 0-5). Etiquetas `área:`, `tipo:`, `prioridad:` y `necesita: Pablo`. Regla de Pablo: **en cada avance, actualiza README, ROADMAP, issues, hitos y los artefactos**.
- Artefactos de claude.ai (se abren con la cuenta de Pablo): propuesta completa https://claude.ai/artifact/7DhKJhpKrDkfaRdM8MZyZd · plan Fase 2 https://claude.ai/artifact/WUbvvkFw2krUzK2TWbSnFo · informe de fases https://claude.ai/artifact/FvgASmy3f2jf97hD7SrUfL · auditoría del 13 dic https://claude.ai/artifact/FjvdULpLqyuuQ2Giv2ecbS · tabla de valores por género https://claude.ai/artifact/13Xn9H7JGiZMZAaTjPqUTh · cómo funciona la v1 https://claude.ai/artifact/82EX9eRCPxuGWsrPUeycLJ. Copias locales de la propuesta en `docs/2.0/propuesta-completa.html`.
- Desde una sesión de Claude Code en la nube, GitHub solo responde por REST (`gh api`); GraphQL, editar releases, descripción y topics del repo están bloqueados: pídeselo a Pablo.

## 7. Conectar con el plugin (servidor MCP)

El plugin lleva **su propio servidor MCP** (único servidor `rhythm-ai`). Solo escucha en el propio PC.

- **Dirección:** `http://127.0.0.1:37645/mcp` (HTTP). Si hay varias instancias del plugin abiertas, usan puertos `37645-37652`; la herramienta `instancias` las lista y las demás aceptan el argumento `instancia`.
- **Seguridad:** se rechazan peticiones con cabecera `Origin` (páginas web). No hay claves ni cuentas.
- **Protocolo:** JSON-RPC 2024-11-05 hasta 2026-07-28, con lotes y varias conexiones.
- **Claude Code:** `claude mcp add --transport http rhythm-ai http://127.0.0.1:37645/mcp`.
- **Claude Desktop:** en el plugin, Ajustes > Claude > Conectar con Claude Desktop (escribe el puente `%APPDATA%\RhythmAI\mcp\rhythm-ai-mcp.ps1` y la entrada en `claude_desktop_config.json`). Después, cerrar Claude Desktop del todo y abrirlo.
- **Otra IA (Grok, etc.):** cualquier cliente que hable MCP por HTTP puede apuntar a la URL de arriba, **desde el mismo PC**. Si el cliente no soporta MCP o es web, no podrá alcanzarlo: en ese caso trabaja solo sobre el repo (código y documentos) y deja las pruebas en FL a Pablo.
- **Herramientas (22):** `estado_rhythm_ai`, `cambiar_ajustes`, `generar_en_plugin` (admite `semilla`), `enviar_variaciones`, `variaciones_de_melodia`, `elegir_variacion`, `guardar_midis`, `peticion_pendiente`, `describir_opciones`, `ajustes_de_pista`, `ajustes_en_vivo`, `editar_notas`, `deshacer_o_nuevo`, `escuchar`, `sonido_de_pista`, `presets`, `leer_flp`, `instancias`, `fl_estado`, `fl_canales`, `fl_mixer`, `fl_patrones`. Empieza siempre por `estado_rhythm_ai` (devuelve el vocabulario de ajustes válidos). La definición completa está en `Resources/mcp/herramientas.json`.

## 8. Conectar con FL (bridge)

- Camino: plugin (FL Link) → MIDI SysEx por **loopMIDI** (puertos `FLStudioMCP RX` y `FLStudioMCP TX`; la salida RX de FL en el puerto 11) → script de dispositivo `bridge/device_ClaudeBridge2.py` ("Claude Bridge v2" en la entrada RX). Cabecera SysEx `F0 7D 43 32`; el plugin se empareja con un token por el comando `hola` (se guarda en memoria, no en archivos).
- Hoy la pestaña/botón **Proyecto FL** es de **solo lectura** (canales, mixer, patrones). El **envío al piano roll** es la Fase 2 (#31, #32): batería por step sequencer vía bridge; melódicas por `.pyscript` del piano roll (un clic por sesión). La **vuelta** (traer desde FL) es la Fase 3.
- Límites de FL (ADR 0001-0003, 0006, 0008): ninguna API crea canales, efectos ni automatizaciones; el audio del mixer se capta con un efecto compañero "Rhythm AI Oído" (instrumentos no reciben audio).

## 9. Cómo trabajar con Pablo

- Español sencillo; mensajes de 1-2 frases por paso: qué empiezas, qué encuentras (fallos, decisiones, resultados de compilaciones y pruebas), qué queda.
- **Antes de decidir o preguntar, comprueba que no contradice el plan.** Si algo se aparta, dilo en lenguaje claro: si lo pedido se puede, qué más hace falta para seguir el plan, y si tu recomendación es porque está pensada para otra fase o si se pierde algo.
- Lo que Pablo eligió o aprobó **no se reabre**.
- Las pruebas en su PC las hacen los agentes por su cuenta (sesión con acceso a su PC, carpeta `Escritorio\claude`), siempre en copia de proyecto y sin pedirle que copie nada. Instalar compilaciones lo hace el hilo/sesión de instalaciones.
- Apunta cada decisión nueva en la memoria del proyecto y en `docs/MEMORIA-PROYECTO.md`. **En cada subida a `main` actualiza `AGENTS.md` y `docs/MEMORIA-PROYECTO.md`** (regla de Pablo, 13 dic; casilla en la plantilla de PR y aviso en CI `contexto-al-dia.yml`).
- No guardes contraseñas, tokens ni datos personales en el repo.
