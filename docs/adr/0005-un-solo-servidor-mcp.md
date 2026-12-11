# ADR 0005: El plugin es el único servidor MCP; la skill es el manual

Estado: Aceptada · 10 dic 2026

## Contexto

Hoy hay dos caminos para Claude: el servidor MCP del plugin (18 herramientas) y la skill `fl-studio-claude` con PowerShell. El roadmap del kit era skill → conector → plugin que lo lleve todo.

## Decisión

El plugin es el único servidor MCP: las 18 herramientas con los mismos nombres y JSON, las nuevas del motor y las de FL (`fl_estado`, `fl_mixer`, `fl_canales`, `fl_patrones`, `fl_parametro_plugin`, `fl_tempo_transporte`, `fl_medir`, `enviar_a_fl`, `traer_de_fl`, `fl_guardar` con confirmación, `fl_experto_eval` solo en Modo experto). Registro por tabla, varias conexiones, MCP 2025-x y 2026-07-28. El Standalone hace de conector sin plugin. La skill v2 queda como manual y respaldo (render, `.flp`, Windows-MCP).

## Consecuencias

Se arreglan F3-F8 al rehacer el servidor. Lo que FL no permite por API (cargar plugins o presets, automatizaciones) no tiene herramienta: queda en la skill.

## Referencias

`docs/2.0/arquitectura.md` §2.6; `docs/2.0/calidad.md` §3-4
