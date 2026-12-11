# ADR 0002: Batería por pasos y melódicas por script del piano roll

Estado: Aceptada · 10 dic 2026

## Contexto

Ningún script de dispositivo puede leer ni escribir notas del piano roll (manual de MIDI scripting). Sí existen `setGridBit`, `setStepParameterByIndex`, `clonePattern`, `clearPattern` y `jumpToPattern`. Los scripts del piano roll (`flpianoroll`) sí escriben y leen notas, pero ninguna API los lanza; Ctrl+Alt+Y repite el último.

## Decisión

Una pieza que cabe en 1/16 con una nota por paso (`isStepGrid`) va por **pasos**, todo por API, ida y vuelta. El resto va por un **`.pyscript` generado con las notas dentro**: el plugin abre el piano roll del canal con `ui.openEventEditor`, comprueba el canal, escribe el script y pulsa Ctrl+Alt+Y. Pegar detrás y delante los aplica el script, porque solo él ve las notas actuales; la regla es la misma que `compose` en C++ y se prueba que coinciden. Planes B-D: `.flp` en copia, arrastrar, grabación en vivo.

## Consecuencias

Hace falta un clic por sesión para armar el script. Si P-04 falla, un botón "Aplicar" de respaldo. La vuelta melódica depende de P-03 (escribir archivo desde el `.pyscript` en Windows); si falla, `.mid` (Shift+Ctrl+M) o releer el `.flp`.

## Referencias

`docs/2.0/arquitectura.md` §2.1-2.3; `docs/2.0/motor.md` §6
