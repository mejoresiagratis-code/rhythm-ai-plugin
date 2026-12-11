"""Prueba cruzada: peticiones codificadas por el cliente C++ (FlLink) contra el bridge v2 en Python.

Uso: python -I fase0/tests/protocolo.py <ruta a RAIFase0Protocolo>
"""
import importlib.util
import os
import subprocess
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.normpath(os.path.join(AQUI, "..", ".."))
sys.path.insert(0, os.path.join(RAIZ, "bridge", "tests"))
import fl_falso  # noqa: E402


def main(exe):
    tmp = tempfile.mkdtemp(prefix="rai-proto-")
    canales = fl_falso.instalar(tmp)
    # El cliente C++ fija el token dentro de una copia del bridge (botón "Fijar token").
    import shutil
    copia = os.path.join(tmp, "device_ClaudeBridge2.py")
    shutil.copy(os.path.join(RAIZ, "bridge", "device_ClaudeBridge2.py"), copia)
    token = "t0k3n123"
    subprocess.check_call([exe, "fijar", copia, token])
    spec = importlib.util.spec_from_file_location("bridge2", copia)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.OnInit()
    assert mod._ESTADO["token_archivo"] == "fijo" and mod._ESTADO["token"] == token, mod._ESTADO
    assert os.path.exists(copia[:-3] + ".py.bak")
    lines = subprocess.check_output([exe, token], text=True).split()
    fallos = []

    def run(hexline):
        before = len(fl_falso.ENVIADOS)
        mod.OnSysEx(fl_falso.Evento(b"\xF0" + bytes.fromhex(hexline) + b"\xF7"))
        out = fl_falso.ENVIADOS[before:]
        return out[0] if out else None

    def decode(raw):
        return subprocess.check_output([exe, "decode", raw[7:-1].hex()], text=True, encoding="utf-8").rstrip("\n")

    def check(nombre, cond, det=""):
        print(("OK    " if cond else "FALLA ") + nombre + ("" if cond else "  -> %r" % (det,)))
        if not cond:
            fallos.append(nombre)

    r = run(lines[0])
    check("ping desde C++", r is not None and r[4] == 42 and r[5] == 120 and chr(r[6]) == "O" and decode(r) == "pong", r)
    r = run(lines[1])
    check("dump state con token", r is not None and chr(r[6]) == "O" and "tempo=150.0" in decode(r), r)
    r = run(lines[2])
    check("tildes, ñ y € llegan al script", canales.estado.nombres[2] == "Bajo ñoño á€", canales.estado.nombres[2])
    r = run(lines[3])
    check("tildes, ñ y € vuelven al plugin", r is not None and decode(r) == repr("Bajo ñoño á€"), decode(r) if r else None)
    check("el id da la vuelta de 127 a 0", r is not None and r[5] == (120 + 15) & 0x7F, r[5] if r else None)
    r = run(lines[4])
    check("eval rechazado", r is not None and chr(r[6]) == "E", r)
    r = run(lines[5])
    check("'more' sin nada pendiente da error, no datos viejos", r is not None and chr(r[6]) == "E", r)
    # Los .pyscript generados son Python válido y hacen lo esperado con un flpianoroll falso.
    pdir = os.path.join(tmp, "pyscripts")
    subprocess.check_call([exe, "pyscripts", pdir])
    import types
    flp = types.ModuleType("flpianoroll")

    class Note:
        def __init__(self):
            self.number, self.time, self.length, self.velocity = 60, 0, 0, 0.8

    class Marker:
        def __init__(self):
            self.time, self.name = 0, ""

    class Score:
        PPQ = 96

        def __init__(self):
            self.notes, self.markers = [], []

        @property
        def noteCount(self):
            return len(self.notes)

        def getNote(self, i):
            return self.notes[i]

        def addNote(self, n):
            self.notes.append(n)

        def clearNotes(self, all=False):
            self.notes = []

        def clearMarkers(self, all=False):
            self.markers = []

        def addMarker(self, m):
            self.markers.append(m)

    class Utils:
        mensajes = []

        @staticmethod
        def ShowMessage(t):
            Utils.mensajes.append(t)

    flp.Note, flp.Marker, flp.score, flp.Utils = Note, Marker, Score(), Utils
    sys.modules["flpianoroll"] = flp
    for r in range(1, 10):
        g = {}
        exec(compile(open(os.path.join(pdir, "p04_%d.py" % r), encoding="utf-8").read(), "p04", "exec"), g)
        g["apply"](None)
        ok = flp.score.noteCount == (r % 8) + 1 and flp.score.markers[-1].name == "RAI vuelta %d" % r
        check("P-04 vuelta %d: %d notas y su marcador" % (r, (r % 8) + 1), ok, (flp.score.noteCount, [m.name for m in flp.score.markers]))
    with open(os.path.join(pdir, "rai_entrada.json"), "w") as f:
        f.write("{}")
    cwd = os.getcwd()
    os.chdir(pdir)
    try:
        g = {}
        exec(compile(open(os.path.join(pdir, "p03.py"), encoding="utf-8").read(), "p03", "exec"), g)
        g["apply"](None)
    finally:
        os.chdir(cwd)
    import json
    salida = json.load(open(os.path.join(pdir, "rai_salida.json"), encoding="utf-8"))
    check("P-03 escribe un JSON válido con las notas", len(salida["notas"]) == flp.score.noteCount and salida["ppq"] == 96, salida)
    check("P-03 prueba las rutas relativa y absoluta", os.path.exists(os.path.join(pdir, "rai_salida_abs.json")) and "leer absoluto: si" in Utils.mensajes[-1], Utils.mensajes[-1:])
    print("\n%d fallos" % len(fallos))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
