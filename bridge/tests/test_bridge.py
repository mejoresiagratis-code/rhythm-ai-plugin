"""Pruebas A8 del bridge v2 con un FL falso (sin FL ni loopMIDI).

Uso: python -I bridge/tests/test_bridge.py   (sale con 0 si todo va bien)
"""
import importlib.util
import os
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
import fl_falso  # noqa: E402

SCRIPT = os.path.join(AQUI, "..", "device_ClaudeBridge2.py")
HDR1 = bytes([0xF0, 0x7D, 0x43, 0x42])
HDR2 = bytes([0xF0, 0x7D, 0x43, 0x32])
FALLOS = []


TOKEN_PLUGIN = "k3vq8m2z"


def escribir_token_plugin(appdata, tok=TOKEN_PLUGIN):
    # Lo que hace el plugin: crear la carpeta y token.txt (el script de FL no puede escribir).
    d = os.path.join(appdata, "RhythmAI", "fl")
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "token.txt"), "w") as f:
        f.write(tok)


def cargar():
    tmp = tempfile.mkdtemp(prefix="rai-bridge-")
    canales = fl_falso.instalar(tmp)
    escribir_token_plugin(tmp)
    spec = importlib.util.spec_from_file_location("bridge2", SCRIPT)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.OnInit()
    with open(os.path.join(tmp, "RhythmAI", "fl", "token.txt")) as f:
        token = f.read()
    return mod, token, canales, tmp


def esc(s):
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ord(ch) < 0x80:
            out.append(ch)
        else:
            out.append("\\u%04x" % ord(ch))
    return "".join(out)


def unesc(s):
    import re
    s = re.sub(r"\\u([0-9a-fA-F]{4})", lambda m: chr(int(m.group(1), 16)), s)
    return s.replace("\\\\", "\\")


def v2(mod, client, msg_id, token, text, kind=0x51):
    before = len(fl_falso.ENVIADOS)
    payload = (token + " " + esc(text)) if kind == 0x51 else token
    ev = fl_falso.Evento(HDR2 + bytes([client, msg_id, kind]) + payload.encode("ascii") + b"\xF7")
    mod.OnSysEx(ev)
    if len(fl_falso.ENVIADOS) == before:
        # Respuesta diferida (archivos): sale en el siguiente OnIdle, como en FL.
        mod.OnIdle()
    else:
        mod.OnIdle()  # trabajos de fondo pendientes (releer token)
    return fl_falso.ENVIADOS[before:], ev


def respuesta(raw):
    assert raw[:4] == HDR2, raw[:8]
    return raw[4], raw[5], chr(raw[6]), raw[7:-1].decode("ascii")


def pedir_todo(mod, client, msg_id, token, text):
    out, _ = v2(mod, client, msg_id, token, text)
    c, i, k, t = respuesta(out[0])
    partes = [t]
    vueltas = 0
    while k == "P":
        vueltas += 1
        out, _ = v2(mod, client, msg_id, token, "", kind=0x4D)
        c, i, k, t = respuesta(out[0])
        partes.append(t)
    return k, unesc("".join(partes)), vueltas


def check(nombre, cond, detalle=""):
    print(("OK    " if cond else "FALLA ") + nombre + ("" if cond else "  -> " + str(detalle)))
    if not cond:
        FALLOS.append(nombre)


def main():
    mod, token, canales, tmp = cargar()
    check("el bridge usa el token que escribió el plugin", len(token) == 8 and mod._ESTADO["token"] == token and mod._ESTADO["token_archivo"] == "leido", mod._ESTADO)

    k, t, _ = pedir_todo(mod, 1, 5, "????????", "ping")
    check("ping sin token", k == "O" and t == "pong", (k, t))

    k, t, _ = pedir_todo(mod, 1, 6, "xxxxxxxx", "dump state")
    check("sin token correcto se rechaza", k == "E" and "token" in t, (k, t))

    k, t, _ = pedir_todo(mod, 1, 7, token, "dump state")
    check("dump state con token", k == "O" and "tempo=150.0" in t, (k, t))

    k, t, _ = pedir_todo(mod, 1, 8, token, "eval 1+1")
    check("eval rechazado sin modo experto", k == "E" and "eval" in t, (k, t))

    k, t, _ = pedir_todo(mod, 1, 9, token, "call transport.globalTransport 92 1")
    check("call fuera de la lista blanca rechazado", k == "E" and "no permitido" in t, (k, t))

    k, t, _ = pedir_todo(mod, 1, 10, token, "list general")
    check("list no existe en v2", k == "E", (k, t))

    k, t, _ = pedir_todo(mod, 1, 11, token, 'call channels.setChannelName 3 "Bajo ñoño \\\\ á"')
    check("tildes y ñ llegan bien (ida)", canales.estado.nombres[3] == "Bajo ñoño \\ á", canales.estado.nombres[3])
    k, t, _ = pedir_todo(mod, 1, 12, token, "call channels.getChannelName 3")
    check("tildes y ñ vuelven bien", k == "O" and t == repr("Bajo ñoño \\ á"), (k, t))

    k, t, _ = pedir_todo(mod, 1, 13, token, "call channels.setGridBit 0 4 1")
    check("setGridBit permitido", k == "O" and canales.estado.grid.get((0, 4)) is True, (k, t))

    k, t, _ = pedir_todo(mod, 1, 14, token, "archivo")
    check("prueba de archivo (P-02) en el FL falso", k == "O" and "igual" in t, (k, t))

    k, t, _ = pedir_todo(mod, 1, 15, token, "multi ping|eval 2|dump state")
    lineas = t.split("\n")
    check("multi aplica la lista blanca a cada parte", k == "O" and lineas[0] == "pong" and lineas[1].startswith("!PermissionError"), lineas)

    # Troceo de 0 a 4 MB
    for size in (0, 1, 59999, 60000, 60001, 250000, 4 * 1024 * 1024):
        mod._run_original = getattr(mod, "_run_original", mod._run)
        mod._run = (lambda n: (lambda cmd, v2: "x" * n if cmd.startswith("grande") else mod._run_original(cmd, v2)))(size)
        mod.VERBOS_V2 = mod.VERBOS_V2 + ("grande",) if "grande" not in mod.VERBOS_V2 else mod.VERBOS_V2
        k, t, vueltas = pedir_todo(mod, 2, 20, token, "grande")
        check("troceo de %d caracteres" % size, k == "O" and len(t) == size and vueltas == max(0, (size - 1) // 60000), (k, len(t), vueltas))
    mod._run = mod._run_original

    # Dos clientes con troceo intercalado no se mezclan
    mod._run = lambda cmd, v2: ("A" * 130000) if cmd == "a" else ("B" * 70000)
    mod.VERBOS_V2 = mod.VERBOS_V2 + ("a", "b")
    out_a, _ = v2(mod, 3, 30, token, "a")
    out_b, _ = v2(mod, 4, 31, token, "b")
    partes_a = [respuesta(out_a[0])[3]]
    partes_b = [respuesta(out_b[0])[3]]
    more_b, _ = v2(mod, 4, 31, token, "", kind=0x4D)
    partes_b.append(respuesta(more_b[0])[3])
    while True:
        more_a, _ = v2(mod, 3, 30, token, "", kind=0x4D)
        c, i, k, t = respuesta(more_a[0])
        partes_a.append(t)
        if k != "P":
            break
    check("dos clientes no mezclan troceos", "".join(partes_a) == "A" * 130000 and "".join(partes_b) == "B" * 70000,
          (len("".join(partes_a)), len("".join(partes_b))))
    more_bad, _ = v2(mod, 3, 99, token, "", kind=0x4D)
    check("'more' con id equivocado da error", respuesta(more_bad[0])[2] == "E", respuesta(more_bad[0]))
    mod._run = mod._run_original

    # Eco: nuestras respuestas (y cualquier tipo que no sea Q/M) nunca se contestan
    for kind in (0x4F, 0x45, 0x50, 0x00, 0x7F):
        before = len(fl_falso.ENVIADOS)
        ev = fl_falso.Evento(HDR2 + bytes([1, 40, kind]) + b"pong\xF7")
        mod.OnSysEx(ev)
        check("eco v2 tipo %02X ignorado" % kind, len(fl_falso.ENVIADOS) == before)

    # v1 (flbridge.ps1 y la skill) sigue igual, incluidas mayúsculas y troceo
    before = len(fl_falso.ENVIADOS)
    mod.OnSysEx(fl_falso.Evento(HDR1 + bytes([7]) + b"ping\xF7"))
    r = fl_falso.ENVIADOS[before:]
    check("v1 ping", len(r) == 1 and r[0] == HDR1 + bytes([7, 0x4F]) + b"pong\xF7", r)
    before = len(fl_falso.ENVIADOS)
    mod.OnSysEx(fl_falso.Evento(HDR1 + bytes([8]) + b"eval 6*7\xF7"))
    r = fl_falso.ENVIADOS[before:]
    check("v1 eval sigue (lo usa la skill)", r and r[0][5] == 0x4F and r[0][6:-1] == b"42", r)
    before = len(fl_falso.ENVIADOS)
    mod.OnSysEx(fl_falso.Evento(HDR1 + bytes([9, 0x4F]) + b"pong\xF7"))
    check("v1 eco ignorado", len(fl_falso.ENVIADOS) == before)
    before = len(fl_falso.ENVIADOS)
    mod.OnSysEx(fl_falso.Evento(HDR1 + bytes([10]) + b"dump state\xF7"))
    r = fl_falso.ENVIADOS[before:]
    check("v1 dump state", r and r[0][5] == 0x4F and b"tempo=150.0" in r[0], r)

    # Ningún archivo se toca dentro de OnSysEx (en FL 26.1.3 colgó FL): se comprueba con un open
    # que falla si se llama durante OnSysEx.
    import builtins
    dentro = [False]
    real_open0 = builtins.open

    def open_vigilado(*a, **k):
        if dentro[0]:
            raise AssertionError("open() dentro de OnSysEx")
        return real_open0(*a, **k)
    mod.open = open_vigilado
    real_onsysex = mod.OnSysEx

    def onsysex_vigilado(ev):
        dentro[0] = True
        try:
            real_onsysex(ev)
        finally:
            dentro[0] = False
    mod.OnSysEx = onsysex_vigilado
    for i, cmd in enumerate(("version", "archivo", "ping", "dump state")):
        k, t, _ = pedir_todo(mod, 6, 50 + i, token, cmd)
        check("sin archivos dentro de OnSysEx: " + cmd, k == "O" and "AssertionError" not in t, (k, t))
    mod.OnSysEx = real_onsysex
    mod.open = real_open0

    # FL 26.1.3: un script no puede escribir archivos ("FileIO returned NULL"). Sin token.txt el
    # bridge usa un token de sesión; cuando el plugin escribe token.txt, "version" lo lee.
    import builtins
    import shutil
    tmp2 = tempfile.mkdtemp(prefix="rai-bridge-sinescribir-")
    fl_falso.instalar(tmp2)
    real_open = builtins.open

    def open_sin_escribir(path, mode="r", *a, **k):
        if any(c in mode for c in "wax+"):
            raise SystemError("<class '_io.FileIO'> returned NULL without setting an exception")
        return real_open(path, mode, *a, **k)
    try:
        spec = importlib.util.spec_from_file_location("bridge2b", SCRIPT)
        mod2 = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod2)
        mod2.open = open_sin_escribir  # el open del Python de FL
        mod2.OnInit()
        propio = mod2._ESTADO["token"]
        check("sin token.txt: arranca con token de sesión", mod2._ESTADO["token_archivo"].startswith("no:") and len(propio) == 8, mod2._ESTADO)
        k, t, _ = pedir_todo(mod2, 5, 1, propio, "dump state")
        check("sin token.txt: el token de sesión (pegado a mano) vale", k == "O", (k, t))
        escribir_token_plugin(tmp2, "pl4g1n00")
        k, t, _ = pedir_todo(mod2, 5, 2, "????????", "version")
        check("tras 'version', OnIdle lee el token.txt que acaba de crear el plugin", k == "O" and mod2._ESTADO["token_archivo"] == "leido" and mod2._ESTADO["token"] == "pl4g1n00", (k, t, mod2._ESTADO))
        k, t, _ = pedir_todo(mod2, 5, 3, "pl4g1n00", "archivo")
        check("P-02 sin escritura: error claro, sin colgarse", k == "E" and "no se puede escribir" in t, (k, t))
        mod2.OnInit()  # reiniciar el script (tocar MIDI settings)
        check("al reiniciar el script el token no cambia", mod2._ESTADO["token"] == "pl4g1n00", mod2._ESTADO)
    finally:
        shutil.rmtree(tmp2, ignore_errors=True)

    # Todos los bytes de datos que salen son de 7 bits
    malos = [b for b in fl_falso.ENVIADOS if any(x > 0x7F for x in b[1:-1])]
    check("todo SysEx enviado es de 7 bits", not malos, len(malos))

    print("\n%d fallos" % len(FALLOS))
    return 1 if FALLOS else 0


if __name__ == "__main__":
    sys.exit(main())
