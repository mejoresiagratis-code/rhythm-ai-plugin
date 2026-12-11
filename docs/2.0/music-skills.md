# Skills de música (Vocaler-AI/music-skills) aplicables a Rhythm AI 2

11 dic 2026 · Repo: [Vocaler-AI/music-skills](https://github.com/Vocaler-AI/music-skills), licencia **MIT** (se pueden copiar y cambiar guardando el aviso de copyright y la licencia).

**Conclusión:** 8 de las 32 skills sirven para que cada instrumento suene más rico. Son instrucciones en texto para Claude, pensadas para canciones con voz, así que sus reglas se pasan a C++ y a los archivos de estilo, adaptadas a techno y hardcore. La Fase 1 solo reserva los campos (#22), sin cambiar el sonido; las reglas suenan desde la Fase 2, en el issue [#51](https://github.com/mejoresiagratis-code/rhythm-ai-plugin/issues/51).

| Skill | Qué aporta | Instrumentos | Issues |
| --- | --- | --- | --- |
| chord-progression-builder | Progresión por sección, acorde prestado (bVI, iv, bVII), 7.ª/sus/add9, inversiones y conducción de voces por notas comunes | Acordes, pad, bajo | #22 (campos), #34, #39 |
| melody-writer | Motivo de 2-4 compases que se repite y varía, nota del acorde en tiempo fuerte, frase que cierra (1, 3, 5) o queda abierta (2, 7), saltos grandes con vuelta por grado | Lead, synth, pluck | #35 |
| hook-writer | Gancho con una firma (célula sincopada, salto, figura) que sigue siendo distinto en la 4.ª repetición | Lead, hoover, riff | #35 (crítico) |
| instrument-selector | Papel y registro por pista; doblar a la octava refuerza, dos líneas en el mismo registro chocan | Todas | #35 (capas), #39 |
| arrangement-advisor | Quitar es la herramienta más fuerte, cada repetición cambia algo, intro y outro DJ de 16-32 compases, 1-2 adornos por minuto | Batería, riser, todas | #36, #42 |
| song-structure | Compases ↔ segundos, formas de club, secciones de 4/8/16 | Tema entero | #42 |
| mood-to-music | La emoción sale de varias pistas a la vez: tempo, densidad, modo, registro, dinámica | Batería, swing, todas | #34 |
| genre-translator | Texto libre → instrumentos, tempo y palabras de producción, sin nombres de artistas | Descripción | #43 |

## Ejemplos por instrumento (La menor; C4 = Do central = C5 en FL)

- **Bajo:** sigue la raíz del acorde (Am F C G → A1 F1 C2 G1) con nota de paso por grado antes del cambio. Hardstyle: cola del kick afinada a la raíz de cada compás.
- **Batería:** intro y outro DJ con kick y hats desde el compás 1; quitar el kick 4 compases antes del drop; relleno en el compás 8 de cada frase.
- **Acordes:** Am (A3 C4 E4) → F (A3 C4 F4) → C (G3 C4 E4) → G (G3 B3 D4); Mi mayor prestado como en Medievalbueno; m9 en house, quintas en gabber, sus en el break de hardstyle.
- **Pad:** registro C3-C5, sube una octava en el break, voces por género, pedal en la tónica si es Oscuro.
- **Lead:** motivo de 2 compases, AABA o pregunta-respuesta; pregunta acaba en B o G, respuesta en A, C o E; el pico una vez por frase.
- **Synth/hoover:** firma 3+3+2 o 3+3+3+3+2+2; en la 4.ª repetición cambia solo la cola.
- **Pluck:** suena en los huecos del lead, arpegio del acorde una octava por encima del pad.
- **Riser/FX:** riser 4-8 compases antes del drop, un compás de corte justo antes.

## Otras formas de usarlas

- **Fase 4 (#45):** instalar chord-progression-builder, melody-writer y arrangement-advisor como skills de Claude junto a fl-studio-claude v2.
- **Pruebas (#30):** `melody_to_midi.py` (sin dependencias) para comprobar compás y tiempo de cada nota en los golden files.

No se usan: las de letras, rimas, títulos, prosodia, prompts para Suno/Udio, vídeo, portada, metadatos y lanzamiento.
