# Rhythm AI 2.0 integrado en FL Studio: informe del equipo (resumen)

10 dic 2026 · Aprobado por Pablo para empezar (fase "Ya"). Documento completo, con la maqueta: https://claude.ai/artifact/FvgASmy3f2jf97hD7SrUfL

## Resumen

Rhythm AI 2.0 se puede integrar en FL Studio casi entero. La batería va por pasos, directa por la API de FL. Las pistas melódicas van al piano roll con un script de FL que hay que activar con un clic por sesión. El trabajo se reparte en 6 fases (unas 9-11 semanas) y empieza con una semana de pruebas en el PC de Pablo. La hoja de ruta está en [`ROADMAP.md`](../../ROADMAP.md).

## Lo que pidió Pablo y cómo se resuelve

V = verificado (manual de FL o kit). S = supuesto que se comprueba en la fase 0.

| Petición | Cómo se hace | Estado |
| --- | --- | --- |
| Enviar los MIDIs al patrón y al piano roll de su canal | Batería en 1/16 por pasos (API). Melódicas: `.pyscript` generado + Ctrl+Alt+Y ([ADR 0002](../adr/0002-pasos-y-script-del-piano-roll.md)) | V; Ctrl+Alt+Y desde el plugin S (P-04) |
| Sustituir, pegar detrás, pegar delante, trocear en slices | `compose` y `slice` del motor; detrás y delante los aplica el script, con la misma regla. Copia del patrón y "Deshacer último envío" | V |
| Guardar lo editado en el piano roll | Pasos por API; melódicas con el script "Enviar a Rhythm AI" o `.mid`/`.flp` | S en Windows (P-03) |
| Editar en vivo el proyecto | Bridge: mixer, canales, parámetros, efectos, tempo, transporte | V (sin cargar plugins ni automatizaciones) |
| Recibir del mixer | Picos por bridge; audio con el efecto "Rhythm AI Oído" ([ADR 0006](../adr/0006-audio-del-mixer-con-oido.md)) | Picos V; sidechain S (P-08) |
| Lista de patrones por género con el valor real | Pestaña Patrones por género con origen de cada valor ([ADR 0004](../adr/0004-motor-libreria-y-estilo-como-datos.md)) | Medido sobre la v1: [`ajustes-por-genero-v1.0.51.csv`](ajustes-por-genero-v1.0.51.csv) |
| Conexión por skill o conector | El plugin es el único servidor MCP; la skill v2 es el manual ([ADR 0005](../adr/0005-un-solo-servidor-mcp.md)) | V (MCP) |
| Interfaz nueva, grande y sin amontonar | 1440 × 900, 3 pestañas, modo Fácil ([ADR 0007](../adr/0007-interfaz-facil-y-completo.md)) | Maqueta en [`maqueta/`](maqueta/) |
| Mantener todas las funciones | Inventario función v1 → 2.0 | `motor.md` §2 y `diseno.md` §3.8 |

## Lo que no llega al 100 %

| Qué | Cómo se cubre |
| --- | --- |
| Lanzar el script del piano roll | Un clic por sesión; luego Ctrl+Alt+Y o botón "Aplicar" |
| Traer melódicas si el `.pyscript` no puede escribir archivos | `.mid` (Shift+Ctrl+M) o releer el `.flp` |
| Audio del mixer en el plugin de canal | Efecto "Rhythm AI Oído" |
| Cargar plugins o presets, sidechain de terceros | Windows-MCP o a mano (sin botones falsos) |
| Automatizaciones y clips en la playlist | `.flp` en copia (fase 5) o arrastrar patrones |
| Render | Línea de comandos con FL cerrado (skill) |
| Diálogos de FL abiertos | `safeToEdit` → "FL ocupado"; FL no se cuelga |

## Hallazgos de Calidad sobre la v1.0.51

- **F1 (alta):** `getStateInformation` leía memoria liberada al guardar. Arreglado en la fase "Ya"; pluginval nivel 10 pasa entero.
- **F2-F8:** fallos menores del servidor MCP y del puente de Claude Desktop (se arreglan al rehacer el MCP, fase 1).
- **F9-F10:** Newstyle hereda extras de Hardstyle; la parte Groove anula los redobles del hardcore.
- Densidad, octava, voicing, voces del pad y registro del lead son iguales en los 22 géneros; hay ritmos iguales entre géneros con la misma semilla; la progresión automática es azar puro.

## Equipo

Cuatro agentes (arquitectura, motor, diseño y calidad), con find-skills para elegir skills de referencia. Informes completos en esta carpeta.
