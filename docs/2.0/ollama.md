# Ollama en Rhythm AI 2: qué vale la pena

11 dic 2026 · Revisado en [docs.ollama.com](https://docs.ollama.com/) y [ollama.com/pricing](https://ollama.com/pricing).

**Conclusión:** Ollama sigue solo en local y solo para entender palabras, nunca para escribir notas. La cuenta de Ollama es gratis, pero lo que añade (modelos en la nube) se paga por token y no sirve para el plugin. Tres funciones locales sí aportan: JSON con esquema, "Decision" y embeddings.

## Cuenta de Ollama: qué da y qué cuesta

| Qué | Cómo funciona | ¿Para Rhythm AI 2? |
| --- | --- | --- |
| Modelos locales | Gratis, sin cuenta, en `http://localhost:11434` | **Sí**, como hasta ahora |
| Modelos en la nube (`:cloud`) | Hace falta cuenta. Plan "Pay as you go" de 0 $ al mes, pero se paga cada token; Pro 20 $/mes con 60 $ de crédito; Max 100 $/mes | **No**: es pagar por generación. Además la nube no admite salida con esquema JSON ([Structured outputs](https://docs.ollama.com/capabilities/structured-outputs)) |
| Búsqueda web (`/api/web_search`, `/api/web_fetch`) | Hace falta una clave de API de la cuenta. La documentación no publica cuota ni precio | No: Claude ya busca en la web cuando hace falta |
| Integración con Claude Desktop | Hace que Claude Desktop use modelos de Ollama. Solo macOS por ahora | No: queremos lo contrario (Claude dirige el plugin por MCP) |
| Privacidad en la nube | Sin retención de datos ni entrenamiento ([Cloud FAQ](https://docs.ollama.com/cloud/faq)) | No aplica si no usamos la nube |

## Funciones locales que sí aportan

| Función | Qué haría en el plugin | Peso | Fase |
| --- | --- | --- | --- |
| **JSON con esquema** (`format` en `/api/chat`) | La descripción ("rodante y oscuro, para el drop") pasa a ajustes válidos: género, emoción, parte, energía y opciones por pista. Ya se usa en la v1; en la 2.0 el esquema sale de los archivos de estilo | Modelo de 3-4B (`qwen2.5:3b` hoy, probar `qwen3:4b`, 2,5 GB) | 3 (#43) |
| **Decision** (`/v1/systemone`, modelo `nimble`) | Clasifica la descripción con probabilidades: "Hardstyle 82 %, Oscuro 64 %, Drop". Responde con 1 token, así que es rápido, y el plugin puede enseñar lo que entendió y lo seguro que está | `nimble` 9B, unos 9,4 GB: justo con 16 GB y FL abierto. Probar antes en el PC de Pablo | 3 (#43), opcional |
| **Embeddings** (`/api/embed`) | Buscar presets, patrones de la pestaña Patrones y MIDIs propios por descripción ("algo como mi Martillo Seco pero más lento") | Modelo de embeddings pequeño | 4-5 (idea nueva) |
| **`keep_alive`** | Cargar el modelo al abrir el plugin y soltarlo a los pocos minutos para dejar RAM a FL | Ninguno | 3 (#43) |
| **`think: false`** y `seed` | Respuesta directa y repetible: misma frase, mismos ajustes | Ninguno | 3 (#43) |

## Lo que no vale la pena

- **Que el modelo escriba las notas.** Un modelo de 3-9B da resultados flojos; el motor de reglas con el crítico es gratis, instantáneo y repetible (motor.md §5.9).
- **Herramientas (tool calling) con un modelo local** para manejar el plugin: Claude ya lo hace por MCP con el plan de Pablo y lo hace mejor. Se podría probar en la Fase 5 como asistente sin conexión.
- **Visión** (mandar una captura del piano roll) y **voz** (texto a voz en inglés): no aportan al flujo.
- **Modelos en la nube**: de pago y sin salida JSON con esquema.

## Cómo se prueba (Fase 3, #43)

1. Lista de 30 frases de Pablo con los ajustes esperados (CSV en `tests/`).
2. Comparar `qwen2.5:3b`, `qwen3:4b` con `think: false` y, si cabe en RAM, `nimble` con Decision. Medir aciertos, tiempo y RAM con FL abierto.
3. Quedarse con el más pequeño que acierte al menos 27 de 30 en menos de 3 s.
