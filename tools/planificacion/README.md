# Planificación como datos

`plan.py` tiene las etiquetas, los hitos (una fase de `ROADMAP.md` cada uno) y los issues con su criterio de aceptación. `crear.py` los sube a GitHub sin duplicar: solo crea lo que falta, buscando por nombre o título.

```
python -I tools/planificacion/crear.py mejoresiagratis-code/rhythm-ai-plugin --asignar mejoresiagratis-code
```

Para cambiar el plan: se edita `plan.py` en un PR y se vuelve a ejecutar. Los issues ya creados se editan en GitHub (el script no los toca).
