# Fase 2 · Envío y mejor música: plan detallado

11 dic 2026 · Documento para leer y comentar: [Rhythm AI 2: plan detallado de la Fase 2](https://claude.ai/artifact/WUbvvkFw2krUzK2TWbSnFo). Las casillas de cada tarea están en su issue.

**Resumen:** 4 semanas después de la Fase 1, en tres frentes en paralelo (motor, envío a FL, interfaz). Hecha cuando M4-M7 salen bien con 6 pistas en 6 s o menos, la 2.0 gana la comparativa a ciegas en al menos 4 de 5 géneros (#53), A4 pasa y el modo Fácil lleva un MIDI a FL en 3 clics. Versión propuesta al cerrar: **2.1.0**.

## Calendario

| Semana | Motor musical | Envío a FL | Interfaz | Pruebas en el FL de Pablo (#52) |
| --- | --- | --- | --- | --- |
| 1 | #34 valores por género y emoción | #31 compose y slice | #37 base (LookAndFeel, tamaño y escala, barra, pestañas) | Elegir los 5 géneros de #53 |
| 2 | #35 capas; #51 bajo, batería, acordes, pad | #32 envío (pasos, .pyscript, mapa, copia, deshacer) | #37 pantalla principal y Enviar | M4, M5 |
| 3 | #35 motivos y crítico; #51 lead, synth, pluck, FX, emoción; #36 distancia | #33 editar en vivo | #37 Proyecto FL y Patrones | M6, M7, M9 |
| 4 | #39 revisión por instrumento | Arreglos de M4-M9 | #38 modo Fácil | M3, #53, versión final |

## Dependencias

- #31 y #37 (semana 1) no dependen del FL Link: se pueden adelantar si la Fase 1 se alarga.
- #34 → #35 → #51 → #39; #35 → #36; #28 + #31 → #32; #28 → #33; #35 + #36 + #32 → #38.

## Decisiones pendientes de Pablo (con la recomendación que se sigue si no dice nada)

| Decisión | Recomendación |
| --- | --- |
| Versión al cerrar | 2.1.0 |
| 5 géneros de la comparativa | Gabber 90s, Hardstyle, Hard techno, Melodic techno, House |
| Percusión al enviar | Un canal por pieza, FPC como opción |
| Estrellas del crítico | Ocultas por defecto |
| Compilaciones semanales | Las instala Claude con el hilo de instalaciones, con permiso |

## Riesgos

FL que se cuelga con 6 pistas (cola más lenta, multis de 4), Ctrl+Alt+Y sin FL delante (botón Aplicar o arrastrar), crítico lento (24 candidatas en otro hilo), 2.0 que no gana (una semana más de #51 y #39). Corrección a `calidad.md` §7.2: en M4 el envío se deshace con el Deshacer del plugin, no con Ctrl+Z de FL (Fase 0).
