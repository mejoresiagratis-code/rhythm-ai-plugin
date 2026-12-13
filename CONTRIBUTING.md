# Cómo se trabaja en Rhythm AI

## Ramas y PR

- `main` es lo publicado: cada push a `main` compila en GitHub Actions y publica el instalador en Releases como `v1.0.<número de run>`.
- El trabajo va en una rama y entra por un **PR en borrador**, con la plantilla de PR rellena y los issues que cierra (`Cierra #N`).
- Un PR se fusiona con **squash** cuando la compilación de Windows está en verde y Pablo lo aprueba.
- Las ramas que no son `main` crean el artefacto `RhythmAI-1.0.N-Windows-prueba` para probar sin publicar.

## Versiones y Novedades

- Cada versión nueva añade su entrada arriba en `SettingsPanel::changelog()` (`Source/PluginEditor.cpp`).
- Mientras el PR está abierto, la entrada lleva `v1.0.??`. Al fusionar se pone el número del run de `main`. Ojo: si el commit que lo fija lleva `[skip ci]`, el squash copia esa marca y `main` no compila; en ese caso se lanza a mano con `workflow_dispatch`.
- Los zips y artefactos llevan la versión en el nombre.

## Compilación y pruebas

- La CI de Windows (`.github/workflows/build-windows.yml`) compila el VST3 y el Standalone, ejecuta `RhythmAITests` y valida el VST3 con **pluginval** (nivel 10, sin interfaz). Si falla algo, no se crea el instalador.
- En Linux se compila igual con CMake (dependencias: libx11, xrandr, xinerama, xcursor, freetype, fontconfig, curl y alsa, en versión `-dev`) y se pueden pasar pluginval y las herramientas de `tools/qa/`.
- Nada de esto sustituye la prueba en FL: cada fase tiene sus pruebas manuales (lista M1-M15 en `docs/2.0/calidad.md` §7.2 y P-01 a P-13 en `docs/2.0/arquitectura.md` §5.3), siempre en una **copia** de un proyecto.

## Reglas del código (MSVC)

- Sin literales compuestos.
- No capturar structured bindings en lambdas.
- No usar `this` en una init-capture de una lambda anidada: crear el `SafePointer` fuera.
- No guardar punteros a objetos de un `juce::var` temporal (fallo F1): guardar antes el `var` en una variable.
- 2.0: **nunca esperar a FL en el hilo de mensajes** (ver `docs/adr/0003-fl-link-asincrono.md`).

## Contexto siempre al día (AGENTS.md y MEMORIA-PROYECTO.md)

Pablo pidió (13 dic 2026) que cualquier IA pueda continuar el proyecto con el contexto actual. **En cada subida a `main`** hay que revisar y actualizar [`AGENTS.md`](AGENTS.md) y [`docs/MEMORIA-PROYECTO.md`](docs/MEMORIA-PROYECTO.md): estado de las fases, decisiones nuevas con su fecha, qué está probado en FL y qué no, pendientes y lecciones técnicas. La plantilla de PR tiene una casilla para ello y la compilación avisa (sin bloquear) si un PR a `main` no toca ninguno de los dos.

## Planificación

- Hoja de ruta y fases: [`ROADMAP.md`](ROADMAP.md).
- Cada fase es un hito de GitHub. Las tareas son issues con criterio de aceptación y etiquetas de área, tipo y prioridad.
- Las decisiones de arquitectura se escriben como ADR en `docs/adr/` (una por decisión, numeradas, con contexto, decisión y consecuencias).
- Los textos para Pablo, en español.
