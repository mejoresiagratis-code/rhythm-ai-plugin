#include "McpServer.h"
#include "Identity.h"
#include "Text.h"

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "dev"   // pruebas (sin el envoltorio del plugin)
#endif

namespace
{
    // Herramientas que ve Claude (mismo formato que tools/list de MCP).
    const char* const kToolsJsonA = R"json([{"name":"estado_rhythm_ai","description":"Lee el estado del plugin Rhythm AI abierto en FL Studio: ajustes (género, tempo, tonalidad, acordes, instrumentos activos), lista de variaciones, las notas de la variación elegida, la melodía cargada y el vocabulario válido. Úsalo antes de escribir variaciones para respetar tonalidad y tempo.","inputSchema":{"type":"object","properties":{"con_notas":{"type":"boolean","description":"Incluir las notas de la variación elegida (por defecto sí)."}}}},{"name":"cambiar_ajustes","description":"Cambia los ajustes de Rhythm AI (género, BPM, compases, tonalidad, acordes, instrumentos y piezas activas). La interfaz del plugin se actualiza al momento.","inputSchema":{"type":"object","properties":{"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8,16,32],"description":"Compases que genera el motor de reglas (con parte Tema entero, los de cada sección: 4, 8 o 16)."},"parte":{"type":"string","enum":["Intro","Build-up","Drop","Break","Groove","Outro","Tema entero"],"description":"Parte de la canción que se genera. Groove = el loop para repetir, sin redobles al final. Tema entero = intro, build-up, drop, break, build-up, drop y outro seguidos."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}}},"required":["ajustes"]}},{"name":"generar_en_plugin","description":"Hace que Rhythm AI genere variaciones con su propio motor (reglas, gratis y al instante; o la IA local Ollama si usar_ia es true). Opcionalmente cambia antes los ajustes.","inputSchema":{"type":"object","properties":{"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8,16,32],"description":"Compases que genera el motor de reglas (con parte Tema entero, los de cada sección: 4, 8 o 16)."},"parte":{"type":"string","enum":["Intro","Build-up","Drop","Break","Groove","Outro","Tema entero"],"description":"Parte de la canción que se genera. Groove = el loop para repetir, sin redobles al final. Tema entero = intro, build-up, drop, break, build-up, drop y outro seguidos."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}},"usar_ia":{"type":"boolean"},"semilla":{"type":"integer","minimum":1,"maximum":999999,"description":"Semilla del motor de reglas (1-999999). Con la misma semilla y los mismos ajustes salen las mismas variaciones; cambia solo la emoción para la misma idea con otro color. Sin ella, una nueva (la respuesta dice cuál)."}}}},{"name":"enviar_variaciones","description":"Carga en Rhythm AI variaciones MIDI escritas por ti (Claude): aparecen en la lista del plugin para escucharlas y arrastrar cada pista al piano roll de FL. Úsalo para builds, drops, fills, líneas de bajo, melodías o progresiones que pida el usuario.\n\nFormato de una variación:\n{\"nombre\": \"Build techno\", \"descripcion\": \"...\", \"compases\": 8, \"pasos_por_compas\": 16, \"swing\": 0,\n \"ajustar_a_escala\": true,\n \"pistas\": {\n   \"bateria\": {\"kick\": \"X...X...X...X...\", \"snare\": [[4, 1, 100], [12, 1, 100]]},\n   \"bajo\": [[0, 2, 45, 110], [2, 1, 45, 80]],\n   \"lead\": [[0, 4, \"A4\", 100]]\n }}\n- Pasos: desde 0 al principio del compás 1; con pasos_por_compas 16 cada paso es una semicorchea (usa 24 o 48 para tresillos, 32 para fusas, 96 para lo más fino).\n- Notas melódicas: [paso, duración en pasos, nota MIDI o nombre (C4 = 60; FL Studio llama C5 al 60), velocity 1-127].\n- Batería: por pieza (kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser), una cadena con un carácter por paso (X fuerte, x normal, o media, g fantasma, \".\" silencio, \"|\" separador opcional) o una lista [paso, velocity] o [paso, duración, velocity].\n- Pistas: bateria, bajo, acordes, pad, lead, pluck, synth (una de cada como mucho). Para acordes y pads, varias notas en el mismo paso.\n- ajustar_a_escala (por defecto true) lleva las notas a la tonalidad del plugin y a un rango razonable; ponlo a false para notas cromáticas a propósito.\n- Hasta 64 compases por variación.","inputSchema":{"type":"object","properties":{"variaciones":{"type":"array","minItems":1,"items":{"type":"object"},"description":"Una o varias variaciones en el formato descrito."},"reemplazar":{"type":"boolean","description":"true (por defecto): sustituye la lista; false: las añade al final."},"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8,16,32],"description":"Compases que genera el motor de reglas (con parte Tema entero, los de cada sección: 4, 8 o 16)."},"parte":{"type":"string","enum":["Intro","Build-up","Drop","Break","Groove","Outro","Tema entero"],"description":"Parte de la canción que se genera. Groove = el loop para repetir, sin redobles al final. Tema entero = intro, build-up, drop, break, build-up, drop y outro seguidos."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}}},"required":["variaciones"]}})json";
    const char* const kToolsJsonB = R"json(,{"name":"variaciones_de_melodia","description":"Usa \"Tu melodía\" de Rhythm AI: carga una melodía (un .mid del disco, o notas que escribas) y crea sus variaciones: original, humanizada, corregida, segunda voz, con pad, repetición con final, troceada y build de 8 o 16 compases + drop. Sin archivo ni notas, rehace las variaciones de la melodía ya cargada (útil para cambiar el build a 16).","inputSchema":{"type":"object","properties":{"archivo":{"type":"string","description":"Ruta completa de un .mid, o de un proyecto de FL (.flp) del que se toman las notas de un pattern y canal (ver leer_flp)."},"patron":{"type":"integer","description":"Con .flp: id del pattern (de leer_flp). Sin él, la parte con más notas."},"canal":{"type":"integer","description":"Con .flp: id del canal (de leer_flp)."},"notas":{"type":"array","items":{"type":"array"},"description":"[paso, duración, nota, velocity] como en enviar_variaciones."},"pasos_por_compas":{"type":"integer","description":"Para \"notas\"; por defecto 16."},"nombre":{"type":"string"},"opciones":{"type":"object","properties":{"es":{"type":"string","enum":["bajo","acordes","pad","lead","pluck","synth"],"description":"Qué instrumento es la melodía."},"build":{"type":"integer","enum":[8,16],"description":"Compases del build antes del drop."},"tonalidad_detectada":{"type":"boolean","description":"true: detecta la tonalidad; false: usa la del plugin."}}},"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8,16,32],"description":"Compases que genera el motor de reglas (con parte Tema entero, los de cada sección: 4, 8 o 16)."},"parte":{"type":"string","enum":["Intro","Build-up","Drop","Break","Groove","Outro","Tema entero"],"description":"Parte de la canción que se genera. Groove = el loop para repetir, sin redobles al final. Tema entero = intro, build-up, drop, break, build-up, drop y outro seguidos."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}}}}},{"name":"elegir_variacion","description":"Elige qué variación de la lista suena y se ve en Rhythm AI (empieza en 1).","inputSchema":{"type":"object","properties":{"indice":{"type":"integer","minimum":1}},"required":["indice"]}},{"name":"guardar_midis","description":"Guarda la variación elegida en una carpeta (por defecto Documentos\\Rhythm AI) y devuelve las rutas. formato: separadas (un .mid por pista y por pieza de percusión, por defecto), multipista (un solo .mid con una pista por instrumento y pieza) o ambas.","inputSchema":{"type":"object","properties":{"carpeta":{"type":"string"},"formato":{"type":"string","enum":["separadas","multipista","ambas"]}}}}])json";

    // Herramientas de la v1.0.23 (control completo del plugin).
    // FL Link en solo lectura (#28): se atienden en el hilo del servidor (setDirectHandler).
    const char* const kToolsJsonD = R"json([{"name":"fl_estado","description":"Lee el proyecto de FL Studio abierto, sin cambiar nada: tempo, si está sonando o grabando, modo canción o pattern, pattern actual y número de canales. Necesita el script \"Claude Bridge v2\" en la entrada FLStudioMCP RX de FL. Si FL no responde en unos segundos devuelve un error, nunca se queda esperando.","inputSchema":{"type":"object","properties":{}}},{"name":"fl_canales","description":"Lista los canales del Channel Rack del proyecto de FL abierto (solo lectura): índice, nombre, tipo (sampler, plugin...), volumen, paneo, mute y pista del mixer a la que van.","inputSchema":{"type":"object","properties":{}}},{"name":"fl_mixer","description":"Lista las pistas del mixer de FL en uso (solo lectura): Master y las que tienen nombre propio, con volumen, paneo y mute.","inputSchema":{"type":"object","properties":{}}},{"name":"fl_patrones","description":"Lista los patterns del proyecto de FL abierto (solo lectura): número, nombre y longitud.","inputSchema":{"type":"object","properties":{}}}])json";
    const char* const kToolsJsonC = R"json([{"name":"peticion_pendiente","description":"Lo que el usuario pidió en la Descripción del plugin al pulsar Generar y que te toca interpretar: texto, lo que ya entendió el plugin por palabras clave, cuántas variaciones e instrucciones. Al leerla queda atendida. Cúmplela con estado_rhythm_ai, enviar_variaciones (reemplazar false), ajustes_de_pista o cambiar_ajustes. Vacía si no hay ninguna.","inputSchema":{"type":"object","properties":{}}},{"name":"describir_opciones","description":"Lista todo lo que se puede ajustar en Rhythm AI para una pista (o para todas): opciones rítmicas comunes (figura, puntillo, tresillos, agrupación...), extras propios, desplegables A/B, interruptor, patrón y nota de salida de las piezas, densidad y swing en vivo, y fuentes de sonido. Devuelve los nombres exactos y los valores válidos que aceptan ajustes_de_pista y ajustes_en_vivo.","inputSchema":{"type":"object","properties":{"pista":{"type":"string","description":"bateria (todo el kit), bajo, acordes, pad, lead, pluck, synth, o una pieza: kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser."}}}},{"name":"ajustes_de_pista","description":"Cambia la configuración de una pista (instrumento o pieza de percusión) como en su panel del plugin: activa, bloqueada, densidad, octava, desplegables propios, interruptor, patrón y nota de salida (piezas) y las opciones rítmicas del botón \"Más\". Los valores pueden ser el texto exacto (ver describir_opciones) o su índice (0 = \"Según género\"). Con regenerar true vuelve a generar al momento. Devuelve la configuración resultante.","inputSchema":{"type":"object","properties":{"pista":{"type":"string","description":"bateria (todo el kit), bajo, acordes, pad, lead, pluck, synth, o una pieza: kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser."},"activa":{"type":"boolean"},"bloqueada":{"type":"boolean","description":"true: no cambia al regenerar."},"densidad":{"type":"number","minimum":0,"maximum":100,"description":"0-100 %."},"octava":{"type":"integer","minimum":-2,"maximum":2},"opcion_a":{"description":"Primer desplegable propio (texto o índice)."},"opcion_b":{"description":"Segundo desplegable propio (texto o índice)."},"interruptor":{"type":"boolean"},"patron":{"description":"Kick: estilo del patrón (Cuatro al suelo, Roto, Medio tiempo, Doble bombo, Galope). En las demás piezas, obsoleto: usa complejidad."},"nota_salida":{"description":"Piezas: nota de salida (60 o \"C5\" al estilo FL), o \"auto\"."},"ritmo":{"type":"object","description":"{\"Figura\": \"Corcheas\", \"Tresillos\": 2, ...} con los nombres de describir_opciones."},"extras":{"type":"object","description":"Extras propios de la pista, igual que ritmo."},"regenerar":{"type":"boolean","description":"Volver a generar ya (por defecto false)."},"relacion_kick":{"description":"Bajo: Según género, Sigue al kick, Evita el kick o Libre (sustituye a interruptor y a Evitar el kick)."},"rol":{"description":"Synth: Según género, Riff, Stab, Contramelodía, Pito, Hoover, Riff de una nota, Acid o Stab de rave (sustituye a opcion_a y Rol extra)."},"voicing":{"description":"Acordes: Según género, Tríada, Séptima, Novena, Quinta, Sus2... (sustituye a opcion_a y Voicing extra)."},"forma":{"description":"Lead, pluck o synth: la Frase (Pregunta y respuesta, AAAB, ABAB...). Sustituye a la Forma del lead."},"complejidad":{"description":"Piezas: Según género, Simple o Complejo (antes patron)."},"relleno":{"description":"Pista bateria: relleno de fin de frase para todo el kit (Según género, No, Fin de frase, Build-up)."}},"required":["pista"]}},{"name":"ajustes_en_vivo","description":"Ajustes en vivo sobre la variación elegida, sin regenerar ni perder notas: densidad por pista (-2 a +2, 0 = original) y swing de toda la variación (\"Original\" o un valor de describir_opciones).","inputSchema":{"type":"object","properties":{"pista":{"type":"string","description":"bateria (todo el kit), bajo, acordes, pad, lead, pluck, synth, o una pieza: kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser."},"densidad":{"type":"integer","minimum":-2,"maximum":2},"swing":{"description":"Texto de la lista o índice; \"Original\" quita el cambio."}}}},{"name":"editar_notas","description":"Edita a mano las notas de una pista de la variación elegida, como en la rejilla del plugin (todo el lote se deshace de una vez con deshacer_o_nuevo). Cada cambio: {\"accion\": \"poner\"|\"quitar\"|\"mover\"|\"velocity\"|\"duracion\"|\"vaciar\", \"paso\", \"nota\", \"duracion\", \"velocity\", \"nuevo_paso\", \"nueva_nota\"}. En percusión, con pista = pieza (kick...) no hace falta nota; con pista bateria la nota es el nombre de la pieza. Notas: número MIDI o nombre (C4 = 60; FL llama C5 al 60). \"vaciar\" borra toda la pista.","inputSchema":{"type":"object","properties":{"pista":{"type":"string","description":"bateria (todo el kit), bajo, acordes, pad, lead, pluck, synth, o una pieza: kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser."},"cambios":{"type":"array","items":{"type":"object"},"minItems":1},"pasos_por_compas":{"type":"integer","description":"Rejilla de paso y duracion: 16 por defecto (semicorcheas); 96 = la más fina."}},"required":["pista","cambios"]}},{"name":"deshacer_o_nuevo","description":"deshacer: deshace la última edición manual de la variación elegida. nuevo: deja todo como recién instalado (ajustes, variaciones, sonidos, melodía); solo con confirmar true y si el usuario lo ha pedido.","inputSchema":{"type":"object","properties":{"accion":{"type":"string","enum":["deshacer","nuevo"]},"confirmar":{"type":"boolean"}},"required":["accion"]}},{"name":"escuchar","description":"Controla la escucha y la vista del plugin: reproducir o parar, qué pista se ve en la rejilla (o \"todas\"), qué pista suena sola (\"ninguna\" para quitar el solo), qué pistas están en mute (varias a la vez; solo para escuchar) y si una pista melódica suena a una voz (como Mono en FL) o deja que sus notas se solapen (esto también vale para los .mid).","inputSchema":{"type":"object","properties":{"reproducir":{"type":"boolean"},"ver":{"type":"string","description":"Pista o \"todas\"."},"solo":{"type":"string","description":"Pista o \"ninguna\"."},"mute":{"type":"array","items":{"type":"string"},"description":"Pistas o piezas que se ponen en mute."},"quitar_mute":{"type":"array","items":{"type":"string"},"description":"Pistas o piezas que vuelven a sonar; [\"todas\"] quita todos los mute."},"una_voz":{"type":"object","description":"{\"lead\": true, \"pad\": false}: true = una voz (cada nota corta la anterior), false = las notas se solapan."}}}},{"name":"sonido_de_pista","description":"Elige con qué suena una pista al escuchar: interno, sample (archivo de audio), canal_fl (sale por MIDI al canal de FL conectado; solo una pista a la vez) o vst3 (un sinte cargado dentro del plugin: archivo .vst3, o vacío para usar el ya cargado). abrir_ventana muestra la ventana del VST3 para elegir preset; probar manda 4 notas al canal de FL. Sin fuente, solo informa del sonido de cada pista y los VST3 recientes.","inputSchema":{"type":"object","properties":{"pista":{"type":"string","description":"bateria (todo el kit), bajo, acordes, pad, lead, pluck, synth, o una pieza: kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser."},"fuente":{"type":"string","enum":["interno","sample","canal_fl","vst3"]},"archivo":{"type":"string","description":"Ruta completa del sample o del .vst3."},"nota_raiz":{"description":"Samples melódicos: nota en la que suena el sample tal cual (60 o \"C5\")."},"abrir_ventana":{"type":"boolean"},"probar":{"type":"boolean"}}}},{"name":"presets","description":"Presets de configuración de Rhythm AI (archivos .rhythmai en Documentos\\Rhythm AI\\Presets): guardan ajustes, pistas y sonidos (samples, VST3 con su preset) para usarlos en otro proyecto. lista, guardar (con nombre), cargar (por nombre o ruta) o borrar.","inputSchema":{"type":"object","properties":{"accion":{"type":"string","enum":["lista","guardar","cargar","borrar"]},"nombre":{"type":"string"},"regenerar":{"type":"boolean","description":"Al cargar, generar después (por defecto false)."}},"required":["accion"]}},{"name":"leer_flp","description":"Lee un proyecto de FL Studio (.flp) del PC: tempo, canales y qué patterns tienen notas en cada canal. Luego usa variaciones_de_melodia con archivo, patron y canal para convertir esas notas en variaciones. Un plugin no puede crear canales, efectos ni automatizaciones en FL.","inputSchema":{"type":"object","properties":{"archivo":{"type":"string","description":"Ruta completa del .flp."}},"required":["archivo"]}},{"name":"instancias","description":"Lista los Rhythm AI abiertos en este PC (uno por canal de FL) con su nombre. Para hablar con uno que no es el primero, pasa su nombre en el argumento \"instancia\" de cualquier herramienta.","inputSchema":{"type":"object","properties":{}}}])json";

    juce::var rpcResult (const juce::var& id, const juce::var& result)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("jsonrpc", "2.0");
        o->setProperty ("id", id);
        o->setProperty ("result", result);
        return juce::var (o);
    }

    juce::var rpcError (const juce::var& id, int code, const juce::String& message)
    {
        auto* e = new juce::DynamicObject();
        e->setProperty ("code", code);
        e->setProperty ("message", message);
        auto* o = new juce::DynamicObject();
        o->setProperty ("jsonrpc", "2.0");
        o->setProperty ("id", id);
        o->setProperty ("error", juce::var (e));
        return juce::var (o);
    }

    juce::var textResult (const juce::String& text, bool isError)
    {
        auto* item = new juce::DynamicObject();
        item->setProperty ("type", "text");
        item->setProperty ("text", text);
        auto* o = new juce::DynamicObject();
        o->setProperty ("content", juce::Array<juce::var> { juce::var (item) });
        o->setProperty ("isError", isError);
        return juce::var (o);
    }

    // De la llamada a una herramienta a la orden que entiende el plugin.
    juce::var commandFor (const juce::String& tool, const juce::var& a)
    {
        auto* c = new juce::DynamicObject();
        juce::var cmd (c);
        auto copy = [&] (const char* name) { if (a.hasProperty (name)) c->setProperty (name, a[name]); };
        if (tool == "estado_rhythm_ai")        { c->setProperty ("accion", "estado"); c->setProperty ("con_notas", ! a.hasProperty ("con_notas") || (bool) a["con_notas"]); }
        else if (tool == "cambiar_ajustes")    { c->setProperty ("accion", "ajustes"); copy ("ajustes"); }
        else if (tool == "generar_en_plugin")  { c->setProperty ("accion", "generar"); copy ("ajustes"); copy ("usar_ia"); copy ("semilla"); }
        else if (tool == "enviar_variaciones") { c->setProperty ("accion", "variaciones"); copy ("variaciones"); copy ("ajustes");
                                                 c->setProperty ("reemplazar", ! a.hasProperty ("reemplazar") || (bool) a["reemplazar"]); }
        else if (tool == "variaciones_de_melodia") { c->setProperty ("accion", "melodia"); for (auto* k : { "archivo", "notas", "pasos_por_compas", "nombre", "opciones", "ajustes", "patron", "canal" }) copy (k); }
        else if (tool == "elegir_variacion")   { c->setProperty ("accion", "elegir"); copy ("indice"); }
        else if (tool == "guardar_midis")      { c->setProperty ("accion", "guardar"); copy ("carpeta"); copy ("formato"); }
        else if (tool == "describir_opciones" || tool == "ajustes_de_pista" || tool == "ajustes_en_vivo" || tool == "editar_notas"
                 || tool == "deshacer_o_nuevo" || tool == "escuchar" || tool == "sonido_de_pista" || tool == "presets" || tool == "leer_flp"
                 || tool == "peticion_pendiente")
        {
            // Las herramientas nuevas pasan sus argumentos tal cual; "accion" de la orden = nombre de la herramienta.
            if (auto* src = a.getDynamicObject())
                for (auto& prop : src->getProperties()) c->setProperty (prop.name, prop.value);
            if (tool == "deshacer_o_nuevo") c->setProperty ("que", a["accion"]);
            if (tool == "presets") c->setProperty ("que", a["accion"]);
            c->setProperty ("accion", tool);
        }
        else return {};
        return cmd;
    }

    juce::String httpResponse (int code, const juce::String& reason, const juce::String& body, const juce::String& type = "application/json")
    {
        const auto bytes = body.toUTF8();
        juce::String r;
        r << "HTTP/1.1 " << code << " " << reason << "\r\n"
          << "Content-Type: " << type << "; charset=utf-8\r\n"
          << "Content-Length: " << (int) bytes.sizeInBytes() - 1 << "\r\n"
          << "Connection: close\r\n\r\n";
        return r + body;
    }
}

McpServer::McpServer (std::function<juce::var (const juce::var&)> h)
    : juce::Thread ("Rhythm AI MCP"), handler (std::move (h)), alive (std::make_shared<std::atomic<bool>> (true))
{
}

McpServer::~McpServer()
{
    alive->store (false);
    stop();
}

void McpServer::start()
{
    if (! isThreadRunning()) startThread();
}

void McpServer::stop()
{
    signalThreadShouldExit();
    {
        const juce::ScopedLock sl (pendingLock);
        if (pending != nullptr) pending->signal();
    }
    if (listener != nullptr) listener->close();
    stopThread (4000);
    listening = false;
}

juce::String McpServer::statusText() const
{
    if (! listening.load())
        return U ("Servidor para Claude apagado: los ") + juce::String (kLastPort - kFirstPort + 1)
             + U (" puertos están ocupados (¿demasiados Rhythm AI abiertos?). Se reintenta solo.");
    return U ("Servidor activo en 127.0.0.1:") + juce::String (port.load()) + U (" como \"") + getInstanceName() + "\""
         + (isPrimary() ? U (" (principal: Claude entra por aquí)") : U (" (Claude llega a través del principal)"));
}

void McpServer::setInstanceName (const juce::String& custom) { const juce::ScopedLock sl (infoLock); customName = custom.trim(); }
void McpServer::setHostName (const juce::String& channel)    { const juce::ScopedLock sl (infoLock); hostName = channel.trim(); }
juce::String McpServer::getCustomName() const                { const juce::ScopedLock sl (infoLock); return customName; }

juce::String McpServer::getInstanceName() const
{
    const juce::ScopedLock sl (infoLock);
    if (customName.isNotEmpty()) return customName;
    if (hostName.isNotEmpty()) return hostName;
    const int p = port.load();
    return "Rhythm AI " + juce::String (p >= kFirstPort ? p - kFirstPort + 1 : 1);
}

McpServer::Activity McpServer::getActivity() const
{
    const juce::ScopedLock sl (infoLock);
    return activity;
}

juce::var McpServer::activityToVar (const Activity& a)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("cliente", a.client);
    o->setProperty ("cliente_ms", a.clientTime.toMilliseconds());
    o->setProperty ("contacto_ms", a.lastContact.toMilliseconds());
    o->setProperty ("herramienta", a.tool);
    o->setProperty ("herramienta_ms", a.toolTime.toMilliseconds());
    o->setProperty ("llamadas", a.calls);
    return juce::var (o);
}

juce::var McpServer::infoVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", getInstanceName());
    o->setProperty ("puerto", port.load());
    o->setProperty ("principal", isPrimary());
    o->setProperty ("version", JucePlugin_VersionString);
    o->setProperty ("actividad", activityToVar (getActivity()));
    return juce::var (o);
}

juce::var McpServer::infoRequest()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("jsonrpc", "2.0");
    o->setProperty ("id", 1);
    o->setProperty ("method", "rhythm/info");
    return juce::var (o);
}

juce::var McpServer::postLocal (int toPort, const juce::var& message, int timeoutMs)
{
    juce::StreamingSocket s;
    if (! s.connect ("127.0.0.1", toPort, juce::jmin (timeoutMs, 1000))) return {};
    const auto body = juce::JSON::toString (message, true);
    const auto bodyUtf8 = body.toUTF8();
    const int bodyLen = (int) bodyUtf8.sizeInBytes() - 1;
    juce::String head;
    head << "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: " << bodyLen
         << "\r\nConnection: close\r\n\r\n";
    const auto headUtf8 = head.toUTF8();
    if (s.write (headUtf8.getAddress(), (int) headUtf8.sizeInBytes() - 1) < 0 || s.write (bodyUtf8.getAddress(), bodyLen) < 0) return {};

    juce::MemoryBlock data;
    char buf[4096];
    const auto deadline = juce::Time::currentTimeMillis() + timeoutMs;
    for (;;)
    {
        const auto left = deadline - juce::Time::currentTimeMillis();
        if (left <= 0) return {};
        const int ready = s.waitUntilReady (true, (int) left);
        if (ready == 0) return {};
        if (ready < 0) break;
        const int n = s.read (buf, (int) sizeof (buf), false);
        if (n <= 0) break;
        data.append (buf, (size_t) n);
    }
    const auto text = juce::String::fromUTF8 ((const char*) data.getData(), (int) data.getSize());
    const int split = text.indexOf ("\r\n\r\n");
    if (split < 0 || ! text.startsWith ("HTTP/1.1 200")) return {};
    return juce::JSON::parse (text.substring (split + 4));
}

juce::Array<juce::var> McpServer::findInstances (int timeoutMs, int skipPort)
{
    juce::Array<juce::var> found;
    for (int p = kFirstPort; p <= kLastPort; ++p)
    {
        if (p == skipPort) continue;
        const auto r = postLocal (p, infoRequest(), timeoutMs);
        if (r["result"].isObject()) found.add (r["result"]);
    }
    return found;
}

juce::var McpServer::forward (const juce::var& message, const juce::String& target)
{
    for (int p = kFirstPort; p <= kLastPort; ++p)
    {
        if (p == port.load()) continue;
        const auto info = postLocal (p, infoRequest(), 800);
        if (! info["result"].isObject() || ! info["result"]["nombre"].toString().equalsIgnoreCase (target)) continue;
        // Marca de reenviado: el destino no lo vuelve a reenviar aunque el nombre no le cuadre.
        auto copy = juce::JSON::parse (juce::JSON::toString (message, true));
        if (auto* params = copy["params"].getDynamicObject()) params->setProperty ("_reenviado", true);
        const auto reply = postLocal (p, copy, 25000);
        if (reply.isObject()) return reply;
        return rpcResult (message["id"], textResult (U ("El Rhythm AI \"") + target + U ("\" no respondió a tiempo."), true));
    }
    juce::StringArray names;
    names.add (getInstanceName());
    for (auto& i : findInstances (600, port.load())) names.add (i["nombre"].toString());
    return rpcResult (message["id"], textResult (U ("No hay ningún Rhythm AI abierto llamado \"") + target + U ("\". Abiertos: ")
                                                 + names.joinIntoString (", "), true));
}

void McpServer::run()
{
    refreshBridgeIfInstalled();
    // Cada Rhythm AI abierto toma el primer puerto libre del rango; si están todos, se reintenta.
    for (;;)
    {
        if (threadShouldExit()) return;
        bool bound = false;
        for (int p = kFirstPort; p <= kLastPort && ! bound; ++p)
        {
            listener = std::make_unique<juce::StreamingSocket>();
            if (listener->createListener (p, "127.0.0.1")) { port = p; bound = true; }
        }
        if (bound) break;
        listening = false;
        wait (3000);
    }
    listening = ! threadShouldExit();
    while (! threadShouldExit())
    {
        std::unique_ptr<juce::StreamingSocket> client (listener->waitForNextConnection());
        if (client == nullptr || threadShouldExit()) continue;
        serve (*client);
    }
    listening = false;
}

void McpServer::serve (juce::StreamingSocket& s)
{
    // Cabeceras.
    juce::MemoryBlock data;
    int headerEnd = -1;
    char buf[4096];
    while (headerEnd < 0 && data.getSize() < 65536)
    {
        if (s.waitUntilReady (true, 5000) != 1) return;
        const int n = s.read (buf, (int) sizeof (buf), false);
        if (n <= 0) return;
        data.append (buf, (size_t) n);
        const auto text = data.toString();
        headerEnd = text.indexOf ("\r\n\r\n");
    }
    if (headerEnd < 0) return;
    const auto head = juce::String::createStringFromData (data.getData(), headerEnd);
    auto lines = juce::StringArray::fromLines (head);
    const auto requestLine = lines[0];
    const auto method = requestLine.upToFirstOccurrenceOf (" ", false, false);
    const auto path = requestLine.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
    int contentLength = 0;
    juce::String origin;
    for (int i = 1; i < lines.size(); ++i)
    {
        const auto name = lines[i].upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
        const auto value = lines[i].fromFirstOccurrenceOf (":", false, false).trim();
        if (name == "content-length") contentLength = value.getIntValue();
        if (name == "origin") origin = value;
    }

    auto send = [&s] (const juce::String& response)
    {
        const auto utf8 = response.toUTF8();
        s.write (utf8.getAddress(), (int) utf8.sizeInBytes() - 1);
    };

    // Solo programas del propio PC; una página web (lleva Origin) no puede mandar órdenes.
    if (origin.isNotEmpty()) { send (httpResponse (403, "Forbidden", "{}")); return; }
    if (! path.startsWith ("/mcp")) { send (httpResponse (404, "Not Found", "{}")); return; }
    if (method != "POST") { send (httpResponse (405, "Method Not Allowed", "{}")); return; }
    if (contentLength <= 0 || contentLength > 8 * 1024 * 1024) { send (httpResponse (400, "Bad Request", "{}")); return; }

    // Cuerpo.
    const size_t bodyStart = (size_t) headerEnd + 4;
    juce::MemoryBlock body;
    if (data.getSize() > bodyStart) body.append ((const char*) data.getData() + bodyStart, data.getSize() - bodyStart);
    while ((int) body.getSize() < contentLength)
    {
        if (s.waitUntilReady (true, 5000) != 1) return;
        const int n = s.read (buf, (int) juce::jmin ((int) sizeof (buf), contentLength - (int) body.getSize()), false);
        if (n <= 0) return;
        body.append (buf, (size_t) n);
    }

    const auto message = juce::JSON::parse (juce::String::fromUTF8 ((const char*) body.getData(), (int) body.getSize()));
    if (! message.isObject())
    {
        send (httpResponse (400, "Bad Request", juce::JSON::toString (rpcError ({}, -32700, "JSON no válido"), true)));
        return;
    }
    const auto reply = dispatch (message);
    if (reply.isVoid()) send (httpResponse (202, "Accepted", ""));
    else send (httpResponse (200, "OK", juce::JSON::toString (reply, true)));
}

juce::var McpServer::dispatch (const juce::var& msg)
{
    const auto id = msg["id"];
    const auto method = msg["method"].toString();
    const bool isRequest = msg.hasProperty ("id") && ! id.isVoid();

    {
        const juce::ScopedLock sl (infoLock);
        if (method != "rhythm/info") activity.lastContact = juce::Time::getCurrentTime();
        if (method == "initialize")
        {
            const auto ci = msg["params"]["clientInfo"];
            activity.client = (ci["name"].toString() + " " + ci["version"].toString()).trim();
            if (activity.client.isEmpty()) activity.client = "cliente MCP";
            activity.clientTime = juce::Time::getCurrentTime();
        }
    }
    if (method.startsWith ("notifications/") || ! isRequest) return {};
    if (method == "rhythm/info") return rpcResult (id, infoVar());
    if (method == "initialize")
    {
        auto* r = new juce::DynamicObject();
        const auto asked = msg["params"]["protocolVersion"].toString();
        r->setProperty ("protocolVersion", asked.isNotEmpty() ? asked : juce::String ("2025-06-18"));
        auto* caps = new juce::DynamicObject();
        caps->setProperty ("tools", juce::var (new juce::DynamicObject()));
        r->setProperty ("capabilities", juce::var (caps));
        auto* info = new juce::DynamicObject();
        info->setProperty ("name", rai::kMcpName);
        info->setProperty ("version", "1.1.0");
        r->setProperty ("serverInfo", juce::var (info));
        r->setProperty ("instructions", serverInstructions());
        return rpcResult (id, juce::var (r));
    }
    if (method == "ping") return rpcResult (id, juce::var (new juce::DynamicObject()));
    if (method == "tools/list") return rpcResult (id, toolList());
    if (method != "tools/call") return rpcError (id, -32601, "Método no soportado: " + method);

    const auto tool = msg["params"]["name"].toString();
    const auto args = msg["params"]["arguments"];
    {
        const juce::ScopedLock sl (infoLock);
        activity.tool = tool;
        activity.toolTime = juce::Time::getCurrentTime();
        ++activity.calls;
    }
    if (tool == "instancias")
    {
        auto* r = new juce::DynamicObject();
        r->setProperty ("ok", true);
        r->setProperty ("esta", getInstanceName());
        auto list = findInstances (600, port.load());   // este hilo atiende la petición: no puede preguntarse a sí mismo
        list.insert (0, infoVar());
        r->setProperty ("instancias", list);
        return rpcResult (id, textResult (juce::JSON::toString (juce::var (r), true), false));
    }
    // ¿Es para otro Rhythm AI abierto? Se le reenvía (una sola vez).
    const auto target = args["instancia"].toString().trim();
    if (target.isNotEmpty() && ! target.equalsIgnoreCase (getInstanceName()) && ! (bool) msg["params"].getProperty ("_reenviado", false))
        return forward (msg, target);
    DirectHandler directCopy;
    {
        const juce::ScopedLock sl (infoLock);
        directCopy = direct;
    }
    if (directCopy)
    {
        const auto reply = directCopy (tool, args);
        if (reply.isObject())
            return rpcResult (id, textResult (juce::JSON::toString (reply, true), ! (bool) reply.getProperty ("ok", true)));
    }
    const auto cmd = commandFor (tool, args);
    if (cmd.isVoid()) return rpcResult (id, textResult (U ("Herramienta desconocida: ") + tool, true));

    // La orden se ejecuta en el hilo de mensajes del plugin (donde vive todo lo demás).
    auto done = std::make_shared<juce::WaitableEvent>();
    auto reply = std::make_shared<juce::var>();
    auto aliveFlag = alive;
    auto run = handler;
    {
        const juce::ScopedLock sl (pendingLock);
        pending = done;
    }
    juce::MessageManager::callAsync ([done, reply, aliveFlag, run, cmd]
    {
        if (aliveFlag->load() && run) *reply = run (cmd);
        done->signal();
    });
    const bool finished = done->wait (20000);
    {
        const juce::ScopedLock sl (pendingLock);
        pending = nullptr;
    }
    if (! finished || ! reply->isObject())
        return rpcResult (id, textResult (U ("Rhythm AI no respondió a tiempo. Vuelve a intentarlo."), true));
    const bool ok = (bool) reply->getProperty ("ok", true);
    return rpcResult (id, textResult (juce::JSON::toString (*reply, true), ! ok));
}

juce::var McpServer::toolList()
{
    auto* o = new juce::DynamicObject();
    auto tools = juce::JSON::parse (juce::String::fromUTF8 (kToolsJsonA) + juce::String::fromUTF8 (kToolsJsonB));
    if (auto* list = tools.getArray())
    {
        const auto more = juce::JSON::parse (juce::String::fromUTF8 (kToolsJsonC));
        jassert (more.isArray());
        if (auto* extra = more.getArray()) list->addArray (*extra);
        const auto fl = juce::JSON::parse (juce::String::fromUTF8 (kToolsJsonD));
        jassert (fl.isArray());
        if (auto* extra = fl.getArray()) list->addArray (*extra);
        // Todas aceptan "instancia" para elegir el Rhythm AI cuando hay varios abiertos.
        for (auto& t : *list)
        {
            if (t["name"].toString() == "instancias") continue;
            if (auto* props = t["inputSchema"]["properties"].getDynamicObject())
            {
                auto* inst = new juce::DynamicObject();
                inst->setProperty ("type", "string");
                inst->setProperty ("description", U ("Nombre del Rhythm AI (ver herramienta instancias). Vacío = el primero abierto."));
                props->setProperty ("instancia", juce::var (inst));
            }
        }
    }
    o->setProperty ("tools", tools);
    return juce::var (o);
}

juce::String McpServer::serverInstructions()
{
    return U ("Controla el plugin Rhythm AI abierto en FL Studio. Lee primero estado_rhythm_ai; luego genera o envía variaciones MIDI. "
              "El usuario las escucha en el plugin y arrastra cada pista a su canal de FL. Para cambiar opciones de una pista usa "
              "describir_opciones y ajustes_de_pista; para retocar notas, editar_notas. Si hay varios Rhythm AI abiertos (instancias), "
              "pasa \"instancia\" con su nombre. Si estado_rhythm_ai trae peticion_pendiente (lo que el usuario escribió en la Descripción), "
              "atiéndela primero con peticion_pendiente. Responde en español.");
}

juce::String McpServer::claudeCodeCommand()
{
    return "claude mcp add --transport http " + juce::String (rai::kMcpName) + " http://127.0.0.1:" + juce::String (kPort) + "/mcp";
}

juce::File McpServer::bridgeFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (rai::kDataFolder).getChildFile ("mcp");
}

namespace
{
    // Puente stdio → HTTP para Claude Desktop. Solo ASCII: PowerShell 5.1 lee los .ps1 sin BOM como ANSI.
    const char* const kBridgeScript = R"ps1(# Rhythm AI: puente entre Claude Desktop (stdio) y el plugin (HTTP en 127.0.0.1).
# Lo instala el boton "Conectar con Claude" del plugin. No hace falta tocarlo.
$utf8 = New-Object System.Text.UTF8Encoding $false
# puente v2: prueba los puertos de Rhythm AI en orden (varias instancias abiertas)
$ports = @(@@PORTS@@)
$last = $ports[0]
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$in = New-Object System.IO.StreamReader ([Console]::OpenStandardInput(), $utf8)
$out = New-Object System.IO.StreamWriter ([Console]::OpenStandardOutput(), $utf8)
$out.AutoFlush = $true
function Reply($idJson, $resultJson) { $out.WriteLine('{"jsonrpc":"2.0","id":' + $idJson + ',"result":' + $resultJson + '}') }
while ($true) {
  $line = $in.ReadLine()
  if ($null -eq $line) { break }
  if ($line.Trim().Length -eq 0) { continue }
  $sent = $false
  foreach ($p in (@($last) + $ports)) {
    try {
      $wc = New-Object System.Net.WebClient
      $wc.Proxy = $null
      $wc.Encoding = $utf8
      $wc.Headers['Content-Type'] = 'application/json'
      $wc.Headers['Accept'] = 'application/json, text/event-stream'
      $answer = $wc.UploadString("http://127.0.0.1:$p/mcp", 'POST', $line)
      $last = $p
      $sent = $true
      if ($answer -and $answer.Trim().Length -gt 0) { $out.WriteLine($answer.Trim()) }
      break
    } catch [System.Net.WebException] {
      # Solo se prueba otro puerto si en este no hay nadie; si hubo respuesta de error, no se repite la orden.
      if ($_.Exception.Status -ne [System.Net.WebExceptionStatus]::ConnectFailure) { break }
    } catch { break }
  }
  if ($sent) { continue }
  # Plugin cerrado: respuestas propias para que Claude no de el servidor por roto.
  try { $msg = $line | ConvertFrom-Json } catch { continue }
  if ($null -eq $msg.id) { continue }
  $idJson = ConvertTo-Json $msg.id -Compress
  switch ($msg.method) {
    'initialize' {
      $v = '2025-06-18'
      if ($msg.params -and $msg.params.protocolVersion) { $v = [string]$msg.params.protocolVersion }
      Reply $idJson ([IO.File]::ReadAllText((Join-Path $dir 'inicio.json'), $utf8).Replace('@@VERSION@@', $v))
    }
    'tools/list' { Reply $idJson ([IO.File]::ReadAllText((Join-Path $dir 'herramientas.json'), $utf8)) }
    'tools/call' { Reply $idJson '{"content":[{"type":"text","text":"Rhythm AI no esta abierto. Cargalo en un canal de FL Studio y vuelve a intentarlo."}],"isError":true}' }
    default { Reply $idJson '{}' }
  }
}
)ps1";

    bool addToClaudeConfig (const juce::File& config, const juce::var& entry, juce::String& report)
    {
        juce::var root;
        if (config.existsAsFile())
        {
            const auto text = config.loadFileAsString();
            root = text.trim().isEmpty() ? juce::var (new juce::DynamicObject()) : juce::JSON::parse (text);
            if (! root.isObject())
            {
                report << U ("No toco ") << config.getFullPathName() << U (": no es JSON válido. Revísalo y vuelve a pulsar.\n");
                return false;
            }
            config.copyFileTo (config.getSiblingFile (config.getFileName() + ".antes-de-rhythm-ai-2"));
        }
        else
        {
            config.getParentDirectory().createDirectory();
            root = juce::var (new juce::DynamicObject());
        }
        auto servers = root["mcpServers"];
        if (! servers.isObject())
        {
            servers = juce::var (new juce::DynamicObject());
            root.getDynamicObject()->setProperty ("mcpServers", servers);
        }
        servers.getDynamicObject()->setProperty (rai::kMcpName, entry);
        if (! config.replaceWithText (juce::JSON::toString (root, false)))
        {
            report << U ("No se pudo escribir ") << config.getFullPathName() << "\n";
            return false;
        }
        report << U ("Añadido a ") << config.getFullPathName() << "\n";
        return true;
    }
}

namespace
{
    // Instalación normal de Claude Desktop y la de la Microsoft Store (guarda la configuración en otra carpeta).
    juce::Array<juce::File> claudeConfigFiles()
    {
        juce::Array<juce::File> configs { juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                              .getChildFile ("Claude").getChildFile ("claude_desktop_config.json") };
        juce::File packages (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", "") + "\\Packages");
        if (packages.isDirectory())
            for (auto& p : packages.findChildFiles (juce::File::findDirectories, false, "Claude_*"))
                configs.add (p.getChildFile ("LocalCache").getChildFile ("Roaming").getChildFile ("Claude").getChildFile ("claude_desktop_config.json"));
        return configs;
    }

    juce::String portList()
    {
        juce::StringArray ports;
        for (int p = McpServer::kFirstPort; p <= McpServer::kLastPort; ++p) ports.add (juce::String (p));
        return ports.joinIntoString (",");
    }

    bool writeBridge (const juce::File& dir)
    {
        dir.createDirectory();
        return dir.getChildFile (rai::kMcpScript).replaceWithText (juce::String (kBridgeScript).replace ("@@PORTS@@", portList()))
            && dir.getChildFile ("herramientas.json").replaceWithText (juce::JSON::toString (McpServer::toolList(), true))
            && dir.getChildFile ("inicio.json").replaceWithText (
                   U ("{\"protocolVersion\":\"@@VERSION@@\",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"rhythm-ai-2\",\"version\":\"2.0.0\"},\"instructions\":")
                   + juce::JSON::toString (McpServer::serverInstructions()) + "}");
    }
}

void McpServer::refreshBridgeIfInstalled()
{
    // Si ya se instaló, el puente y la lista de herramientas se ponen al día con esta versión del plugin.
    const auto dir = bridgeFolder();
    const auto script = dir.getChildFile (rai::kMcpScript);
    if (! script.existsAsFile()) return;
    const auto tools = dir.getChildFile ("herramientas.json");
    if (script.loadFileAsString().contains ("puente v2") && tools.loadFileAsString().contains ("\"instancias\"")) return;
    writeBridge (dir);
}

McpServer::ConfigCheck McpServer::checkClaudeDesktop()
{
    ConfigCheck r;
   #if JUCE_WINDOWS
    const auto script = bridgeFolder().getChildFile (rai::kMcpScript);
    juce::StringArray found;
    bool anyConfig = false;
    for (auto& c : claudeConfigFiles())
    {
        if (! c.existsAsFile()) continue;
        anyConfig = true;
        const auto root = juce::JSON::parse (c.loadFileAsString());
        const auto entry = root["mcpServers"][rai::kMcpName];
        if (! entry.isObject()) continue;
        r.configured = true;
        found.add (c.getFullPathName());
        if (auto* args = entry["args"].getArray())
            for (auto& a : *args)
                if (juce::File::isAbsolutePath (a.toString()) && juce::File (a.toString()) == script) r.bridgeOk = script.existsAsFile();
    }
    if (! anyConfig)
        r.detail = U ("No encuentro Claude Desktop en este PC (ni su configuración). Instálalo y pulsa Conectar.");
    else if (! r.configured)
        r.detail = U ("Claude Desktop está instalado, pero Rhythm AI no está en su configuración. Pulsa Conectar.");
    else if (! r.bridgeOk)
        r.detail = U ("Rhythm AI está en la configuración, pero falta el puente o apunta a otra ruta. Pulsa Conectar otra vez.");
    else
        r.detail = U ("Configurado en ") + found.joinIntoString (", ");
   #else
    r.detail = U ("La comprobación automática es para Claude Desktop en Windows. Con Claude Code: ") + claudeCodeCommand();
   #endif
    return r;
}

bool McpServer::installForClaudeDesktop (juce::String& report)
{
   #if JUCE_WINDOWS
    auto dir = bridgeFolder();
    auto script = dir.getChildFile (rai::kMcpScript);
    if (! writeBridge (dir))
    {
        report << U ("No se pudo escribir el puente en ") << dir.getFullPathName() << "\n";
        return false;
    }

    auto* e = new juce::DynamicObject();
    juce::var entry (e);
    e->setProperty ("command", "powershell.exe");
    e->setProperty ("args", juce::StringArray { "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script.getFullPathName() });

    bool any = false;
    for (auto& c : claudeConfigFiles()) any |= addToClaudeConfig (c, entry, report);
    if (any) report << U ("Cierra Claude Desktop del todo (también desde la bandeja, junto al reloj) y vuelve a abrirlo. "
                          "En el chat, el botón de herramientas mostrará \"rhythm-ai-2\".");
    return any;
   #else
    report << U ("La instalación automática es para Claude Desktop en Windows. Con Claude Code usa: ") << claudeCodeCommand();
    return false;
   #endif
}
