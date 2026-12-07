#!/usr/bin/env node
// Servidor MCP de Rhythm AI (stdio, sin dependencias).
// Claude Desktop lo arranca; este servidor deja órdenes en una carpeta que el plugin
// (abierto en FL Studio) revisa varias veces por segundo, y espera su respuesta.
'use strict';

const fs = require('fs');
const os = require('os');
const path = require('path');

const VERSION = '1.0.0';

function mcpFolder() {
  if (process.env.RHYTHMAI_MCP_DIR) return process.env.RHYTHMAI_MCP_DIR;
  if (process.platform === 'win32') return path.join(process.env.APPDATA || path.join(os.homedir(), 'AppData', 'Roaming'), 'RhythmAI', 'mcp');
  if (process.platform === 'darwin') return path.join(os.homedir(), 'Library', 'RhythmAI', 'mcp');
  return path.join(os.homedir(), '.config', 'RhythmAI', 'mcp');
}

const TIMEOUT_MS = Number(process.env.RHYTHMAI_TIMEOUT_MS || 10000);

function sleep(ms) { return new Promise((r) => setTimeout(r, ms)); }

async function sendToPlugin(command) {
  const dir = mcpFolder();
  const inbox = path.join(dir, 'entrada');
  const outbox = path.join(dir, 'salida');
  fs.mkdirSync(inbox, { recursive: true });
  fs.mkdirSync(outbox, { recursive: true });
  const id = `${Date.now()}-${Math.floor(Math.random() * 1e9)}`;
  const tmp = path.join(inbox, `${id}.tmp`);
  fs.writeFileSync(tmp, JSON.stringify({ ...command, id }), 'utf8');
  fs.renameSync(tmp, path.join(inbox, `${id}.json`));

  const replyFile = path.join(outbox, `${id}.json`);
  const deadline = Date.now() + TIMEOUT_MS;
  while (Date.now() < deadline) {
    if (fs.existsSync(replyFile)) {
      const text = fs.readFileSync(replyFile, 'utf8');
      try { fs.unlinkSync(replyFile); } catch (_) { /* ya borrado */ }
      return JSON.parse(text);
    }
    await sleep(100);
  }
  // Nadie la recogió: se retira para que no se ejecute más tarde por sorpresa.
  try { fs.unlinkSync(path.join(inbox, `${id}.json`)); } catch (_) { /* ya la cogió */ }
  throw new Error('Rhythm AI no responde. Abre el plugin en FL Studio (basta con que esté cargado en un canal) y vuelve a intentarlo.');
}

// ------------------------------------------------------------------ herramientas

const AJUSTES = {
  type: 'object',
  description: 'Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el "vocabulario" de estado_rhythm_ai.',
  properties: {
    genero: { type: 'string', description: 'Género, p. ej. "Techno", "Gabber 90s", "Trap". Otro texto vale como género libre.' },
    bpm: { type: 'number' },
    compases: { type: 'integer', enum: [1, 2, 4, 8], description: 'Compases que genera el motor de reglas.' },
    tonica: { type: 'string', description: '"La", "A", "Do#", "Bb"...' },
    escala: { type: 'string', description: '"Menor", "Mayor", "Dórica", "Frigia", "Menor armónica"...' },
    acordes: { type: 'string', description: 'Progresión, p. ej. "Am F C G"; vacío = automática.' },
    descripcion: { type: 'string', description: 'Texto libre para la IA local.' },
    variaciones: { type: 'integer', minimum: 1, maximum: 8 },
    instrumentos: { type: 'object', description: 'Activar o apagar: {"bajo": true, "acordes": false, "pad": ..., "lead": ..., "pluck": ..., "synth": ...}', additionalProperties: { type: 'boolean' } },
    percusion: { type: 'object', description: 'Piezas: {"kick": true, "snare": ..., "clap": ..., "hat": ..., "open_hat": ..., "hit": ..., "shaker": ..., "tom": ..., "cymbal": ..., "riser": ...}', additionalProperties: { type: 'boolean' } },
  },
};

const FORMATO = `Formato de una variación:
{"nombre": "Build techno", "descripcion": "...", "compases": 8, "pasos_por_compas": 16, "swing": 0,
 "ajustar_a_escala": true,
 "pistas": {
   "bateria": {"kick": "X...X...X...X...", "snare": [[4, 1, 100], [12, 1, 100]]},
   "bajo": [[0, 2, 45, 110], [2, 1, 45, 80]],
   "lead": [[0, 4, "A4", 100]]
 }}
- Pasos: desde 0 al principio del compás 1; con pasos_por_compas 16 cada paso es una semicorchea (usa 24 o 48 para tresillos, 32 para fusas, 96 para lo más fino).
- Notas melódicas: [paso, duración en pasos, nota MIDI o nombre (C4 = 60; FL Studio llama C5 al 60), velocity 1-127].
- Batería: por pieza (kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser), una cadena con un carácter por paso (X fuerte, x normal, o media, g fantasma, "." silencio, "|" separador opcional) o una lista [paso, velocity] o [paso, duración, velocity].
- Pistas: bateria, bajo, acordes, pad, lead, pluck, synth (una de cada como mucho). Para acordes y pads, varias notas en el mismo paso.
- ajustar_a_escala (por defecto true) lleva las notas a la tonalidad del plugin y a un rango razonable; ponlo a false para notas cromáticas a propósito.
- Hasta 64 compases por variación.`;

const TOOLS = [
  {
    name: 'estado_rhythm_ai',
    description: 'Lee el estado del plugin Rhythm AI abierto en FL Studio: ajustes (género, tempo, tonalidad, acordes, instrumentos activos), lista de variaciones, las notas de la variación elegida, la melodía cargada y el vocabulario válido. Úsalo antes de escribir variaciones para respetar tonalidad y tempo.',
    inputSchema: { type: 'object', properties: { con_notas: { type: 'boolean', description: 'Incluir las notas de la variación elegida (por defecto sí).' } } },
  },
  {
    name: 'cambiar_ajustes',
    description: 'Cambia los ajustes de Rhythm AI (género, BPM, compases, tonalidad, acordes, instrumentos y piezas activas). La interfaz del plugin se actualiza al momento.',
    inputSchema: { type: 'object', properties: { ajustes: AJUSTES }, required: ['ajustes'] },
  },
  {
    name: 'generar_en_plugin',
    description: 'Hace que Rhythm AI genere variaciones con su propio motor (reglas, gratis y al instante; o la IA local Ollama si usar_ia es true). Opcionalmente cambia antes los ajustes.',
    inputSchema: { type: 'object', properties: { ajustes: AJUSTES, usar_ia: { type: 'boolean' } } },
  },
  {
    name: 'enviar_variaciones',
    description: 'Carga en Rhythm AI variaciones MIDI escritas por ti (Claude): aparecen en la lista del plugin para escucharlas y arrastrar cada pista al piano roll de FL. Úsalo para builds, drops, fills, líneas de bajo, melodías o progresiones que pida el usuario.\n\n' + FORMATO,
    inputSchema: {
      type: 'object',
      properties: {
        variaciones: { type: 'array', minItems: 1, items: { type: 'object' }, description: 'Una o varias variaciones en el formato descrito.' },
        reemplazar: { type: 'boolean', description: 'true (por defecto): sustituye la lista; false: las añade al final.' },
        ajustes: AJUSTES,
      },
      required: ['variaciones'],
    },
  },
  {
    name: 'variaciones_de_melodia',
    description: 'Usa "Tu melodía" de Rhythm AI: carga una melodía (un .mid del disco, o notas que escribas) y crea sus variaciones: original, humanizada, corregida, segunda voz, con pad, repetición con final, troceada y build de 8 o 16 compases + drop. Sin archivo ni notas, rehace las variaciones de la melodía ya cargada (útil para cambiar el build a 16).',
    inputSchema: {
      type: 'object',
      properties: {
        archivo: { type: 'string', description: 'Ruta completa de un .mid en el PC.' },
        notas: { type: 'array', items: { type: 'array' }, description: '[paso, duración, nota, velocity] como en enviar_variaciones.' },
        pasos_por_compas: { type: 'integer', description: 'Para "notas"; por defecto 16.' },
        nombre: { type: 'string' },
        opciones: {
          type: 'object',
          properties: {
            es: { type: 'string', enum: ['bajo', 'acordes', 'pad', 'lead', 'pluck', 'synth'], description: 'Qué instrumento es la melodía.' },
            build: { type: 'integer', enum: [8, 16], description: 'Compases del build antes del drop.' },
            tonalidad_detectada: { type: 'boolean', description: 'true: detecta la tonalidad; false: usa la del plugin.' },
          },
        },
        ajustes: AJUSTES,
      },
    },
  },
  {
    name: 'elegir_variacion',
    description: 'Elige qué variación de la lista suena y se ve en Rhythm AI (empieza en 1).',
    inputSchema: { type: 'object', properties: { indice: { type: 'integer', minimum: 1 } }, required: ['indice'] },
  },
  {
    name: 'guardar_midis',
    description: 'Guarda un .mid por instrumento de la variación elegida en una carpeta (por defecto Documentos\\Rhythm AI) y devuelve las rutas.',
    inputSchema: { type: 'object', properties: { carpeta: { type: 'string' } } },
  },
];

const ACTIONS = {
  estado_rhythm_ai: (a) => ({ accion: 'estado', con_notas: a.con_notas !== false }),
  cambiar_ajustes: (a) => ({ accion: 'ajustes', ajustes: a.ajustes }),
  generar_en_plugin: (a) => ({ accion: 'generar', ajustes: a.ajustes, usar_ia: !!a.usar_ia }),
  enviar_variaciones: (a) => ({ accion: 'variaciones', variaciones: a.variaciones, reemplazar: a.reemplazar !== false, ajustes: a.ajustes }),
  variaciones_de_melodia: (a) => ({ accion: 'melodia', archivo: a.archivo, notas: a.notas, pasos_por_compas: a.pasos_por_compas, nombre: a.nombre, opciones: a.opciones, ajustes: a.ajustes }),
  elegir_variacion: (a) => ({ accion: 'elegir', indice: a.indice }),
  guardar_midis: (a) => ({ accion: 'guardar', carpeta: a.carpeta }),
};

function clean(obj) {
  // Quita los campos vacíos para que el plugin no los tome como cambios.
  const out = {};
  for (const [k, v] of Object.entries(obj)) if (v !== undefined && v !== null) out[k] = v;
  return out;
}

async function callTool(name, args) {
  const build = ACTIONS[name];
  if (!build) return { content: [{ type: 'text', text: `Herramienta desconocida: ${name}` }], isError: true };
  try {
    const reply = await sendToPlugin(clean(build(args || {})));
    return { content: [{ type: 'text', text: JSON.stringify(reply, null, 1) }], isError: reply.ok === false };
  } catch (e) {
    return { content: [{ type: 'text', text: String(e.message || e) }], isError: true };
  }
}

// ------------------------------------------------------------------ JSON-RPC por stdio

function send(msg) { process.stdout.write(JSON.stringify(msg) + '\n'); }

async function handle(msg) {
  const { id, method, params } = msg;
  const isRequest = id !== undefined && id !== null;
  try {
    switch (method) {
      case 'initialize':
        return isRequest && send({ jsonrpc: '2.0', id, result: {
          protocolVersion: (params && params.protocolVersion) || '2025-06-18',
          capabilities: { tools: {} },
          serverInfo: { name: 'rhythm-ai', version: VERSION },
          instructions: 'Controla el plugin Rhythm AI abierto en FL Studio. Lee primero estado_rhythm_ai; luego genera o envía variaciones MIDI. El usuario las escucha en el plugin y arrastra cada pista a su canal de FL. Responde en español.',
        } });
      case 'ping':
        return isRequest && send({ jsonrpc: '2.0', id, result: {} });
      case 'tools/list':
        return isRequest && send({ jsonrpc: '2.0', id, result: { tools: TOOLS } });
      case 'tools/call': {
        const result = await callTool(params && params.name, params && params.arguments);
        return isRequest && send({ jsonrpc: '2.0', id, result });
      }
      default:
        if (method && method.startsWith('notifications/')) return undefined;
        return isRequest && send({ jsonrpc: '2.0', id, error: { code: -32601, message: `Método no soportado: ${method}` } });
    }
  } catch (e) {
    if (isRequest) send({ jsonrpc: '2.0', id, error: { code: -32603, message: String(e.message || e) } });
  }
  return undefined;
}

let buffer = '';
process.stdin.setEncoding('utf8');
process.stdin.on('data', (chunk) => {
  buffer += chunk;
  let nl;
  while ((nl = buffer.indexOf('\n')) >= 0) {
    const line = buffer.slice(0, nl).trim();
    buffer = buffer.slice(nl + 1);
    if (!line) continue;
    let msg;
    try { msg = JSON.parse(line); } catch (_) { send({ jsonrpc: '2.0', id: null, error: { code: -32700, message: 'JSON inválido' } }); continue; }
    if (Array.isArray(msg)) msg.forEach((m) => handle(m)); else handle(msg);
  }
});
process.stdin.on('end', () => process.exit(0));
