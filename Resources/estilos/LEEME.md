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
