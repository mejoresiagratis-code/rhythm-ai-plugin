# ADR 0006: Audio del mixer con el efecto compañero "Rhythm AI Oído"

Estado: Propuesta · pendiente de P-08

## Contexto

El manual de FL se contradice sobre si un plugin de instrumento recibe entradas de audio, y FL 26.2 cambió el enrutado. Los picos del mixer por bridge son antes del fader.

## Decisión

Se instala un efecto pequeño, "Rhythm AI Oído", para un insert del mixer, que pasa el audio analizado (onsets, kick, croma, energía) al plugin. Si P-08 confirma que el sidechain al instrumento funciona, se ofrece también.

## Consecuencias

Un plugin más en el instalador. La interfaz lista los inserts con Oído. Los medidores por bridge se rotulan "antes del fader".

## Referencias

`docs/2.0/arquitectura.md` §2.4
