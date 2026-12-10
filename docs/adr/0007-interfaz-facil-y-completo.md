# ADR 0007: Interfaz 1440 × 900 con modo Fácil y Completo

Estado: Aceptada · 10 dic 2026

## Contexto

Pablo pidió una interfaz más sencilla y grande, sin amontonar, y en diciembre rechazó una de carriles por compleja. En el roadmap quiere un modo fácil "para que un niño haga un MIDI nada más abrirlo".

## Decisión

Ventana de 1440 × 900 (mínimo 1200 × 760), con tamaño y escala separados. Tres pestañas: Generar, Proyecto FL y Patrones por género. Un solo botón naranja por pantalla. Modo Fácil de 3 pasos al abrir por primera vez y modo Completo con todo lo de la v1 plegado. Sin botones para lo que FL no permite.

## Consecuencias

LookAndFeel propio en JUCE, `juce::Grid`/`FlexBox` y `setScaleFactor`. Pendiente: resolución de la pantalla de Pablo y una prueba de 5 minutos con él.

## Referencias

`docs/2.0/diseno.md`; maqueta en `docs/2.0/maqueta/`
