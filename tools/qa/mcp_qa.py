# Prueba de QA del servidor MCP de Rhythm AI: tools/list y las 18 herramientas por HTTP JSON-RPC.
import json, sys, time, urllib.request, urllib.error
URL = sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:37645/mcp"
_id = [0]
def rpc(method, params=None, headers=None, raw=None, http_method="POST"):
    _id[0] += 1
    body = raw if raw is not None else json.dumps({"jsonrpc": "2.0", "id": _id[0], "method": method, "params": params or {}}).encode()
    req = urllib.request.Request(URL, data=body if http_method == "POST" else None, method=http_method,
                                 headers={"Content-Type": "application/json", **(headers or {})})
    t = time.time()
    try:
        with urllib.request.urlopen(req, timeout=40) as r:
            code, txt = r.status, r.read().decode()
    except urllib.error.HTTPError as e:
        code, txt = e.code, e.read().decode()
    return code, (json.loads(txt) if txt.strip() else None), time.time() - t

def call(name, args):
    code, j, dt = rpc("tools/call", {"name": name, "arguments": args})
    res = j.get("result", {}) if j else {}
    text = res.get("content", [{}])[0].get("text", "")
    try: payload = json.loads(text)
    except Exception: payload = text
    return code, res.get("isError"), payload, dt

results = []
def check(name, ok, detail=""):
    results.append((name, ok, detail)); print(("OK   " if ok else "FALLO"), name, "-", str(detail)[:300])

code, j, _ = rpc("tools/list")
tools = j["result"]["tools"]
names = [t["name"] for t in tools]
check("tools/list", code == 200 and len(tools) == 18, f"{len(tools)} herramientas: {names}")
for t in tools:
    s = t.get("inputSchema", {})
    for req in s.get("required", []):
        if req not in s.get("properties", {}): check("esquema " + t["name"], False, f"required {req} sin propiedad")

FLP = "/tmp/qa-build/out/prueba.flp"; MID = "/tmp/qa-build/out/Ejemplo_reglas_lead.mid"
plan = [
 ("estado_rhythm_ai", {"con_notas": False}, lambda p: isinstance(p, dict) and "ajustes" in json.dumps(p)),
 ("cambiar_ajustes", {"ajustes": {"genero": "Gabber 90s", "bpm": 180, "compases": 4, "variaciones": 8}}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("generar_en_plugin", {"ajustes": {"genero": "Hardstyle"}}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("estado_rhythm_ai", {}, lambda p: isinstance(p, dict)),
 ("enviar_variaciones", {"reemplazar": False, "variaciones": [{"nombre": "QA build", "compases": 1, "pasos_por_compas": 16,
     "pistas": {"bateria": {"kick": "X...X...X...X..."}, "bajo": [[2, 1, 45, 110], [6, 1, 45, 100]], "lead": [[0, 4, "A4", 100]]}}]}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("variaciones_de_melodia", {"archivo": MID, "opciones": {"es": "lead", "build": 8}}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("elegir_variacion", {"indice": 1}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("guardar_midis", {"carpeta": "/tmp/qa-build/mcp-midis", "formato": "ambas"}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("peticion_pendiente", {}, lambda p: p is not None),
 ("describir_opciones", {"pista": "bajo"}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("ajustes_de_pista", {"pista": "bajo", "activa": True, "densidad": 80, "opcion_b": "Rodante 1/16", "ritmo": {"Figura": "Corcheas"}, "regenerar": True}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("ajustes_en_vivo", {"pista": "bajo", "densidad": -1, "swing": 2}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("editar_notas", {"pista": "kick", "cambios": [{"accion": "poner", "paso": 2}, {"accion": "quitar", "paso": 2}]}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("deshacer_o_nuevo", {"accion": "deshacer"}, lambda p: isinstance(p, dict)),
 ("escuchar", {"reproducir": False, "ver": "todas", "solo": "ninguna", "mute": ["hat"], "quitar_mute": ["todas"], "una_voz": {"lead": True}}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("sonido_de_pista", {}, lambda p: isinstance(p, dict)),
 ("presets", {"accion": "guardar", "nombre": "qa-preset"}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("presets", {"accion": "lista"}, lambda p: "qa-preset" in json.dumps(p, ensure_ascii=False)),
 ("presets", {"accion": "cargar", "nombre": "qa-preset"}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("presets", {"accion": "borrar", "nombre": "qa-preset"}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("leer_flp", {"archivo": FLP}, lambda p: isinstance(p, dict) and "140" in json.dumps(p)),
 ("variaciones_de_melodia", {"archivo": FLP}, lambda p: isinstance(p, dict) and p.get("ok", True)),
 ("instancias", {}, lambda p: isinstance(p, dict) and p.get("ok")),
 ("deshacer_o_nuevo", {"accion": "nuevo"}, lambda p: isinstance(p, dict)),   # sin confirmar: debe negarse
]
called = set()
for name, args, ok in plan:
    code, isErr, payload, dt = call(name, args)
    called.add(name)
    good = code == 200 and ok(payload) and (not isErr or name == "deshacer_o_nuevo")
    check(f"{name} {json.dumps(args, ensure_ascii=False)[:60]}", good, f"{dt:.2f}s isError={isErr} {json.dumps(payload, ensure_ascii=False)[:250]}")
check("las 18 llamadas", called >= set(names), sorted(set(names) - called))

# Robustez / protocolo
c, j, _ = rpc("tools/call", {"name": "no_existe", "arguments": {}}); check("herramienta desconocida -> isError", c == 200 and j["result"]["isError"])
c, j, _ = rpc("metodo/raro"); check("método no soportado -> -32601", j and j.get("error", {}).get("code") == -32601)
c, j, _ = rpc("x", raw=b"{no json"); check("JSON roto -> 400 -32700", c == 400)
c, j, _ = rpc("tools/list", headers={"Origin": "https://evil.example"}); check("Origin web -> 403", c == 403)
c, j, _ = rpc("tools/list", http_method="GET"); check("GET -> 405", c == 405, c)
c, j, _ = rpc("x", raw=json.dumps({"jsonrpc": "2.0", "method": "notifications/initialized"}).encode()); check("notificación -> 202", c == 202, c)
c, j, _ = rpc("x", raw=json.dumps([{"jsonrpc": "2.0", "id": 99, "method": "ping"}]).encode()); check("lote JSON-RPC (array)", c == 200, f"código {c}")
c, j, _ = rpc("initialize", {"protocolVersion": "1999-01-01"}); check("versión de protocolo desconocida -> el servidor ofrece una suya", j["result"]["protocolVersion"] != "1999-01-01", j["result"]["protocolVersion"])
c, err, p, _ = call("estado_rhythm_ai", {"instancia": "No existe"}); check("instancia inexistente -> error claro", err, str(p)[:150])
c, err, p, _ = call("leer_flp", {"archivo": "/tmp/no-existe.flp"}); check("leer_flp archivo inexistente -> error", err, str(p)[:150])
c, err, p, _ = call("ajustes_de_pista", {"pista": "bajo", "opcion_b": "Valor inventado"}); check("valor inválido -> error", err, str(p)[:200])
c, err, p, _ = call("elegir_variacion", {"indice": 999}); check("índice fuera de rango -> error", err, str(p)[:150])
print("\nRESUMEN:", sum(1 for r in results if r[1]), "OK /", len(results))
