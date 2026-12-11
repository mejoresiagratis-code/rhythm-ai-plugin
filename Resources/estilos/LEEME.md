# Archivos de estilo (Rhythm AI 2, #22)

Un archivo JSON por género, embebido en el plugin al compilar. Salieron de las tablas de la versión 1 y suenan igual (los golden files de `tests/golden` lo comprueban).

- `indice.json`: orden de la lista, alias del texto libre ("dnb" → Drum & Bass) y género por defecto.
- `<genero>.json`:
  - `tempo`, `menor`, `familia`, `descripcion_ia` (lo que se le cuenta a Ollama) y `pistas` (vacío = todas).
  - `segun_genero`: movimiento del bajo, ritmo de acordes, estilo del lead, patrón del pluck y rol del synth cuando están en "Según género".
  - `bateria`: swing y, por pieza, probabilidad de cada semicorchea (16 pasos) y velocity. "Libre" no tiene: sortea la de otro género.
  - `mas_ritmo` / `mas_extras`: lo que vale "Según género" en "Más". `pista` = pieza, instrumento, `kit`, `melodicas` o `*` (gana la más concreta). Sin regla: 1 (y 0 en figura, puntillo, tresillos, agrupación y posición).
  - `emociones`: las del género (vacío = todas) y `variar`: valores para "Variar estilo".
  - `reservado`: progresiones, registro y forma para la Fase 2 (`docs/2.0/music-skills.md`). Hoy no se usan.
- `emociones.json`: las 20 emociones.

Si cambias un valor que cambia el sonido, regenera los golden files en un commit aparte ("regenerar golden").

## Notas del #24 (11 dic 2026)

- Fuera las líneas `ride` (Techno, Progressive techno, Drum & Bass) y `crash` (Rock): el cymbal tiene su propio código y nunca sonaban. Una prueba impide volver a poner líneas de cymbal o riser.
- En Hardcore, Gabber 90s y Uptempo hardcore, `segun_genero.synth_rol` queda tapado por `mas_extras` (Rol extra = Hoover): lo que suena es el Hoover y así sale en la traza. Se limpia en la Fase 2, cuando Rol sea una sola lista también en los datos.
- La parte Groove quita los redobles de la familia hardcore a propósito (loop sin redobles); la traza lo marca con origen "parte".
