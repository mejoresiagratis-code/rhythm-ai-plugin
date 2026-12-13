# Archivos de estilo (Rhythm AI 2, #22)

Un archivo JSON por género, embebido en el plugin al compilar. Salieron de las tablas de la versión 1 y suenan igual (los golden files de `tests/golden` lo comprueban).

- `indice.json`: orden de la lista, alias del texto libre ("dnb" → Drum & Bass) y género por defecto.
- `<genero>.json`:
  - `tempo`, `menor`, `familia`, `descripcion_ia` (lo que se le cuenta a Ollama) y `pistas` (vacío = todas).
  - `segun_genero`: movimiento del bajo, ritmo de acordes, estilo del lead, patrón del pluck y rol del synth cuando están en "Según género".
  - `bateria`: swing y, por pieza, probabilidad de cada semicorchea (16 pasos) y velocity. "Libre" no tiene: sortea la de otro género.
  - `mas_ritmo` / `mas_extras`: lo que vale "Según género" en "Más". `pista` = pieza, instrumento, `kit`, `melodicas` o `*` (gana la más concreta). Sin regla: 1 (y 0 en figura, puntillo, tresillos, agrupación y posición).
  - `progresiones` (Fase 2, #34): `menor` y `mayor`, listas de progresiones por grados (0 = I o i, 3 = IV o iv, 4 = V o v, 5 = VI, 6 = VII). Con "Automático" y sin emoción elegida se sortea una de estas; con emoción manda la de la emoción. Un género sin lista usa las genéricas de `Theory::automatic`. Cada género tiene al menos 5 en menor: con menos, la prueba de originalidad entre proyectos y la de variedad se acercan al límite.
  - `valores` (Fase 2, #34): `{"bajo": {"densidad": 0.6, "octava": 0}, "hat": {...}}`. Densidad y octava propias de cada pista (id del instrumento o de la pieza de percusión). Solo se aplican donde nadie las cambió (densidad 50 %, octava 0) y la pista no está fijada; en la traza salen con origen "estilo". La octava -1 en el bajo se sale del rango del instrumento: no se usa.
  - `emociones`: las del género (vacío = todas) y `variar`: valores para "Variar estilo".
  - `reservado`: progresiones, registro y forma para la Fase 2 (`docs/2.0/music-skills.md`). Hoy no se usan.
- `emociones.json`: las 20 emociones.

Si cambias un valor que cambia el sonido, regenera los golden files en un commit aparte ("regenerar golden").

## Notas del #24 (11 dic 2026)

- Fuera las líneas `ride` (Techno, Progressive techno, Drum & Bass) y `crash` (Rock): el cymbal tiene su propio código y nunca sonaban. Una prueba impide volver a poner líneas de cymbal o riser.
- `segun_genero.synth_rol` es un número (0 Riff, 1 Stab, 2 Contramelodía, 3 Pito) o, cuando el género usa un rol del "Rol extra" (Hardcore, Gabber 90s y Uptempo hardcore usan el Hoover), `{"suena": "Hoover", "si_quitas_el_hoover": "Stab"}`. Así el rol del synth está en un solo sitio y no hay que repetirlo en `mas_extras`.
- La parte Groove quita los redobles de la familia hardcore a propósito (loop sin redobles); la traza lo marca con origen "parte".
- `decisiones` (opcional): deja escrito por qué un género suena como suena cuando Pablo lo decide. El plugin no lo lee. Newstyle (12 dic, #26): género propio, distinto de Hardstyle; lead con forma AAAB (el pito repite y cae al final) y acordes completos sin power chord.

## Emociones (Fase 2, #34)

`emociones.json` admite `swing` (se suma al swing del género cuando el swing está en "según género") y `open_hat` (valor del extra Posición del open hat: 2 a contratiempo, 3 al final del compás), además de lo de la Fase 1.

## Tipo de acorde, voces del pad y registro del lead (Fase 2, #34)

Tres extras nuevos con "Según género" (los menús de siempre no cambian, y lo que el usuario elige manda): acordes `extra` 2 = Tipo de acorde (2 Tríada, 3 Séptima, 4 Novena), pad `extra` 3 = Voces (2 = 3 voces, 3 = 4, 4 = 5), lead `extra` 4 = Registro (2 Medio, 3 Agudo). Las reglas de figura, puntillo, tresillos y agrupación del género solo valen con la rejilla de 16 pasos. Aplicado de la tabla aprobada por Pablo el 13 dic (https://claude.ai/artifact/13Xn9H7JGiZMZAaTjPqUTh); la figura (corcheas, semicorcheas) de lead y pluck y la agrupación del lead en la familia hardcore se dejaron fuera porque repiten frases entre proyectos (prueba de originalidad).
