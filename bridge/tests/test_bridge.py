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


def cargar():
    tmp = tempfile.mkdtemp(prefix="rai-bridge-")
    canales = fl_falso.instalar(tmp)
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
    check("token de 8 caracteres escrito en APPDATA", len(token) == 8, token)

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

    # FL 26.1.3 no deja crear carpetas: el token no se guarda al arrancar; cuando el plugin
    # crea la carpeta y pide "version", el bridge lo guarda.
    import shutil
    tmp2 = tempfile.mkdtemp(prefix="rai-bridge-nomkdir-")
    fl_falso.instalar(tmp2)
    real_makedirs = os.makedirs

    def sin_mkdir(*a, **k):
        raise PermissionError("mkdir bloqueado (como en FL 26.1.3)")
    os.makedirs = sin_mkdir
    try:
        spec = importlib.util.spec_from_file_location("bridge2b", SCRIPT)
        mod2 = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod2)
        mod2.OnInit()
        tokfile = os.path.join(tmp2, "RhythmAI", "fl", "token.txt")
        check("sin mkdir: el arranque no rompe y avisa", mod2._ESTADO["token_archivo"].startswith("no:") and not os.path.exists(tokfile), mod2._ESTADO)
        import pathlib
        pathlib.Path(os.path.dirname(tokfile)).mkdir(parents=True)  # lo que hace el plugin
        k, t, _ = pedir_todo(mod2, 5, 1, "????????", "version")
        check("sin mkdir: 'version' guarda el token cuando la carpeta ya existe",
              k == "O" and "token_archivo=si" in t and open(tokfile).read() == mod2._ESTADO["token"], (k, t))
        k, t, _ = pedir_todo(mod2, 5, 2, mod2._ESTADO["token"], "archivo")
        check("sin mkdir: P-02 escribe en la carpeta ya creada", k == "O" and "igual" in t, (k, t))
    finally:
        os.makedirs = real_makedirs
        shutil.rmtree(tmp2, ignore_errors=True)
    sys.modules["device"].midiOutSysex = lambda b: fl_falso.ENVIADOS.append(bytes(b))

    # Todos los bytes de datos que salen son de 7 bits
    malos = [b for b in fl_falso.ENVIADOS if any(x > 0x7F for x in b[1:-1])]
    check("todo SysEx enviado es de 7 bits", not malos, len(malos))

    print("\n%d fallos" % len(FALLOS))
    return 1 if FALLOS else 0


if __name__ == "__main__":
    sys.exit(main())
