# Fase 2 · Envío y mejor música: plan detallado

12 dic 2026 (actualizado tras la v2.0.25) · Documento para leer y comentar: [Rhythm AI 2: plan detallado de la Fase 2](https://claude.ai/artifact/WUbvvkFw2krUzK2TWbSnFo). Las casillas de cada tarea están en su issue.

**Resumen:** 4 semanas después de la Fase 1, en tres frentes en paralelo (motor, envío a FL, interfaz). Hecha cuando M4-M7 salen bien con 6 pistas en 6 s o menos, la 2.0 gana la comparativa a ciegas en al menos 4 de 5 géneros (#53), A4 pasa y el modo Fácil lleva un MIDI a FL en 3 clics. Versión al cerrar: **2.1.0** (aprobado).

## Calendario

| Semana | Motor musical | Envío a FL | Interfaz | Pruebas en el FL de Pablo (#52) |
| --- | --- | --- | --- | --- |
| 1 | #34 valores por género y emoción | #31 compose y slice | #37 base (LookAndFeel, tamaño y escala, barra, pestañas) | — |
| 2 | #35 capas; #51 bajo, batería, acordes, pad | #32 envío (pasos, .pyscript, mapa, copia, deshacer) | #37 pantalla principal y Enviar | M4, M5 |
| 3 | #35 motivos y crítico; #51 lead, synth, pluck, FX, emoción; #36 distancia | #33 editar en vivo | #37 Proyecto FL y Patrones | M6, M7, M9 |
| 4 | #39 revisión por instrumento | Arreglos de M4-M9 | #38 modo Fácil | M3, #53, versión final |

## Dependencias

- #31 y #37 (semana 1) no dependen del FL Link: se pueden adelantar si la Fase 1 se alarga.
- #34 → #35 → #51 → #39; #35 → #36; #28 + #31 → #32; #28 → #33; #35 + #36 + #32 → #38.

## Decisiones de Pablo (aprobadas el 11 dic 2026)

| Decisión | Aprobado |
| --- | --- |
| Versión al cerrar | 2.1.0 |
| 5 géneros de la comparativa | Gabber 90s, Hardstyle, Hard techno, Melodic techno, House |
| Percusión al enviar | Un canal por pieza, FPC como opción |
| Estrellas del crítico | Ocultas por defecto |
| Compilaciones semanales | Las instala Claude con el hilo de instalaciones, con permiso |

## Riesgos

FL que se cuelga con 6 pistas (cola más lenta, multis de 4), Ctrl+Alt+Y sin FL delante (botón Aplicar o arrastrar), crítico lento (24 candidatas en otro hilo), 2.0 que no gana (una semana más de #51 y #39). Corrección a `calidad.md` §7.2: en M4 el envío se deshace con el Deshacer del plugin, no con Ctrl+Z de FL (Fase 0).

## Dónde estamos (12 dic 2026)

Hechas la fase Ya, la Fase 0 y la Fase 1. Desde la v2.0.25 (PR 56) hay un solo Rhythm AI: en la lista de FL se llama "Rhythm AI", dentro "Rhythm AI 2", abre los proyectos de la v1.0.58, un instalador y un solo servidor MCP. La Fase 2 empieza cuando Pablo diga "empieza la Fase 2".

## Pendientes conocidos que entran en la Fase 2

| Pendiente | Dónde |
| --- | --- |
| Al Generar se marca la variación 1 | Semana 2 (#37, pantalla principal) y semana 3 (#36) |
| Proyecto FL avisa de que falta el script del piano roll | Semana 2 (#32: el plugin lo prepara la primera vez que envía); instalación automática en la Fase 4 (#44) |
| PR 57: "Versión" con letras raras en Ajustes | Sale con el "súbelo" de Pablo, sin esperar a la Fase 2 |

## Qué verá y oirá Pablo cada semana

Cada semana sale una compilación 2.0.N que instala Claude en su PC con permiso; al cerrar la fase sale la 2.1.0.

| Semana | Verá | Oirá | Prueba en su FL (#52) |
| --- | --- | --- | --- |
| 1 | Ventana con el aspecto nuevo: barra superior, Fácil/Completo, tamaño y escala separados | Los 5 géneros de la comparativa con bajo, kick, lead y acordes propios; la emoción cambia batería y swing | Ninguna |
| 2 | Ventana Enviar a FL con mapa pista → canal, 8 tarjetas, Deshacer último envío | Batería por pasos en el Channel Rack; bajo que sigue la raíz del acorde; relleno cada 8 compases | M4, M5 |
| 3 | Otra parecida / Otra distinta; Proyecto FL con mixer y tempo; Patrones por género | Leads con motivo y gancho, pluck en los huecos, riser y platillo en su sitio | M6, M7, M9 |
| 4 | Modo Fácil y la página de revisión de cada instrumento | La comparativa a ciegas v1 / 2.0 en 5 géneros | M3, 6 pistas en 6 s, #53 |

## Qué no cambia

Todas las funciones de la v1; los proyectos de la v1.0.58 siguen abriendo; cada pieza de percusión es su pista (sola en C5; riser en FX); Newstyle distinto de Hardstyle; los 22 géneros; sin pagar por generación (Ollama solo en local); reglas de FL de la ADR 0008 (una orden a la vez, nada durante la carga); Ctrl+Z de FL no deshace envíos (usa el Deshacer del plugin); un solo Rhythm AI y un solo servidor MCP; pruebas siempre sobre una copia del proyecto.
