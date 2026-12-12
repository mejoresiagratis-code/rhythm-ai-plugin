# name=Claude Bridge v2
# url=https://github.com/mejoresiagratis-code/rhythm-ai-plugin
#
# Puente de control remoto para FL Studio (>= 26.1.7): recibe órdenes de texto por SysEx,
# llama a la API de scripting MIDI de FL y responde por SysEx.
#
# Habla dos protocolos a la vez:
#
#   v1 (el del kit, para flbridge.ps1 y la skill fl-studio-claude; sin cambios):
#     Petición : F0 7D 43 42 <id> <texto> F7
#     Respuesta: F0 7D 43 42 <id> <'O' | 'E' | 'P'> <texto> F7       ('P' = trozo, pedir "more")
#
#   v2 (Rhythm AI 2.0; ADR 0001):
#     Petición : F0 7D 43 32 <cliente> <id> 'Q' <token de 8> ' ' <texto> F7
#     Más      : F0 7D 43 32 <cliente> <id> 'M' <token de 8> F7       (sigue un troceo de ese id)
#     Respuesta: F0 7D 43 32 <cliente> <id> <'O' | 'E' | 'P'> <texto> F7
#     - El byte de cliente separa las respuestas de cada programa (plugin, otra instancia, ps1).
#     - Solo se aceptan órdenes de la lista blanca. "eval" solo con MODO_EXPERTO.
#     - Token: en FL 26.1.3 un script de dispositivo no puede leer ni escribir archivos
#       ("FileIO returned NULL"), así que el token no va por archivo. Tres formas, por orden:
#         1. "hola": el plugin genera el token y lo manda en una petición "hola" (el token va en
#            su sitio de la cabecera). El bridge lo guarda en memoria. Si FL reinicia el script,
#            el plugin recibe "token incorrecto" y repite "hola" solo. Solo se acepta si no hay
#            ya otro token emparejado (o si el "hola" lleva el token actual).
#         2. TOKEN_FIJO escrito en este archivo (botón "Fijar token" del plugin).
#         3. Token de sesión que sale en View > Script output, para pegarlo a mano.
#       Sin token correcto solo responden "ping", "version" y "hola".
#     - Texto: ASCII; lo demás va como \uXXXX en los dos sentidos y la barra como \\.
#     - Solo se procesan los tipos 'Q' y 'M': nuestras propias respuestas nunca se contestan.
#
# Se instala en una carpeta propia (Settings\Hardware\ClaudeBridge2) y se elige en el puerto
# "FLStudioMCP RX" en lugar de "Claude Bridge". Volver al de antes es elegir el otro en la lista.

import device
import midi

VERSION = "2.0-fase1.1"

# Lo escribe el plugin (8 letras o cifras). Vacío = token de sesión.
TOKEN_FIJO = ""

# P-02 (leer/escribir archivos desde el script). Apagado: en FL 26.1.3 falla y deja FL tocado.
PROBAR_ARCHIVOS = False

# El protocolo v1 deja ejecutar cualquier cosa (eval/call). Se mantiene porque la skill y
# flbridge.ps1 lo usan hoy; se apagará cuando usen v2 (fase 4). OJO: con v1 activo, un eval
# puede leer el token del v2 (_ESTADO o token.txt), así que el token solo protege de verdad
# cuando V1_ACTIVO = False.
V1_ACTIVO = True
# eval en v2: solo si Pablo lo activa a mano (cambiar a True).
MODO_EXPERTO = False

_MODULES = {}
for _name in ("transport", "mixer", "channels", "patterns", "playlist",
              "arrangement", "plugins", "general", "ui", "device", "midi",
              "launchMapPages", "screen"):
    try:
        _MODULES[_name] = __import__(_name)
    except Exception:
        pass

HDR1 = (0xF0, 0x7D, 0x43, 0x42)
HDR2 = (0xF0, 0x7D, 0x43, 0x32)
CHUNK = 60000
OK, ERR, PART, ASK, MORE = 0x4F, 0x45, 0x50, 0x51, 0x4D

# Funciones que v2 deja llamar con "call". Lo que no está aquí se rechaza.
PERMITIDAS = set("""
general.getVersion general.safeToEdit general.saveUndo general.getUndoHistoryCount
general.getUndoHistoryPos general.undoUp general.undoDown
transport.isPlaying transport.isRecording transport.getSongPos transport.getLoopMode
transport.start transport.stop
mixer.trackCount mixer.getTrackName mixer.getTrackVolume mixer.getTrackPan mixer.isTrackMuted
mixer.isTrackSolo mixer.getTrackPeaks mixer.getCurrentTempo mixer.getTrackColor
mixer.setTrackVolume mixer.setTrackPan mixer.setTrackName mixer.muteTrack mixer.soloTrack
mixer.getSlotCount
channels.channelCount channels.getChannelName channels.getChannelType channels.getChannelVolume
channels.getChannelPan channels.isChannelMuted channels.getTargetFxTrack channels.selectedChannel
channels.getChannelIndex channels.getGridBit channels.getStepParam channels.getRecEventId
channels.getActivityLevel channels.selectOneChannel channels.setGridBit
channels.setStepParameterByIndex channels.setChannelName channels.setChannelVolume
channels.setChannelPan channels.getCurrentStepParam channels.isGridBitAssigned
patterns.patternNumber patterns.patternCount patterns.getPatternName patterns.getPatternLength
patterns.jumpToPattern patterns.selectPattern patterns.clonePattern patterns.clearPattern
patterns.setPatternLength patterns.setPatternName patterns.findFirstNextEmptyPat
playlist.getTrackActivityLevel playlist.getTrackName
ui.openEventEditor ui.getFocusedFormID ui.getFocusedFormCaption ui.getFocused ui.showWindow
ui.setFocused ui.getVisible
plugins.isValid plugins.getPluginName plugins.getParamCount plugins.getParamValue
plugins.getParamName
""".split())

VERBOS_V2 = ("ping", "version", "modules", "dump", "snapshot", "get", "call", "multi",
             "archivo", "eval", "hola")
SIN_TOKEN = ("ping", "version", "hola")


# ---------------------------------------------------------------- texto

def _escape(s):
    out = []
    for c in str(s):
        o = ord(c)
        if c == "\\":
            out.append("\\\\")
        elif o < 0x80:
            out.append(c)
        elif o <= 0xFFFF:
            out.append("\\u%04x" % o)
        else:
            out.append("\\U%08x" % o)
    return "".join(out)


def _ascii_v1(s):
    # v1: igual que el kit (sin escapar la barra).
    out = []
    for c in str(s):
        o = ord(c)
        if o < 0x80:
            out.append(c)
        elif o <= 0xFFFF:
            out.append("\\u%04x" % o)
        else:
            out.append("\\U%08x" % o)
    return "".join(out)


def _unescape(s):
    # \uXXXX, \UXXXXXXXX y \\ a texto normal (tildes y ñ en la ida).
    out, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if c == "\\" and i + 1 < n:
            d = s[i + 1]
            if d == "\\":
                out.append("\\"); i += 2; continue
            if d == "u" and i + 6 <= n:
                try:
                    out.append(chr(int(s[i + 2:i + 6], 16))); i += 6; continue
                except ValueError:
                    pass
            if d == "U" and i + 10 <= n:
                try:
                    out.append(chr(int(s[i + 2:i + 10], 16))); i += 10; continue
                except ValueError:
                    pass
        out.append(c)
        i += 1
    return "".join(out)


def _tokenize(s):
    toks, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if c == '"':
            i += 1
            buf = []
            while i < n and s[i] != '"':
                if s[i] == "\\" and i + 1 < n:
                    i += 1
                    buf.append({"n": "\n", "t": "\t"}.get(s[i], s[i]))
                else:
                    buf.append(s[i])
                i += 1
            if i >= n:
                raise ValueError("comillas sin cerrar")
            toks.append(("s", "".join(buf)))
            i += 1
        elif c.isspace():
            i += 1
        else:
            j = i
            while j < n and not s[j].isspace():
                j += 1
            toks.append(("w", s[i:j]))
            i = j
    return toks


def _value(kind, tok):
    if kind == "s":
        return tok
    low = tok.lower()
    if low == "true":
        return True
    if low == "false":
        return False
    if low in ("none", "null"):
        return None
    try:
        return int(tok, 10) if not low.startswith(("0x", "-0x")) else int(tok, 16)
    except ValueError:
        pass
    try:
        return float(tok)
    except ValueError:
        return tok


# ---------------------------------------------------------------- token y archivos

def _carpeta_datos():
    try:
        import os
        base = os.environ.get("APPDATA")
        if not base:
            return None
        return base.replace("\\", "/") + "/RhythmAI/fl"
    except Exception:
        return None


def _nuevo_token():
    chars = "abcdefghijkmnpqrstuvwxyz23456789"
    try:
        import os
        raw = os.urandom(8)
        return "".join(chars[b % len(chars)] for b in bytearray(raw))
    except Exception:
        pass
    try:
        import random
        return "".join(random.choice(chars) for _ in range(8))
    except Exception:
        pass
    import time
    x = int(time.time() * 1000003) & 0xFFFFFFFFFF
    out = []
    for _ in range(8):
        out.append(chars[x % len(chars)])
        x //= len(chars)
    return "".join(out)


_ESTADO = {"token": None, "token_archivo": "sin probar", "emparejado": False}


def _escribir(path, texto):
    # Solo para la prueba P-02: en FL 26.1.3 open(..., "w") falla ("FileIO returned NULL").
    try:
        with open(path, "w", encoding="utf-8") as f:
            f.write(texto)
        return None
    except Exception as e:
        return "%s: %s" % (type(e).__name__, e)


def _preparar_token():
    tok = str(TOKEN_FIJO)
    if len(tok) == 8 and all(c.isalnum() and ord(c) < 128 for c in tok):
        _ESTADO["token"] = tok
        _ESTADO["token_archivo"] = "fijo"
    else:
        _ESTADO["token"] = _nuevo_token()
        _ESTADO["token_archivo"] = "sesion"
    _ESTADO["emparejado"] = False


def _prueba_archivo():
    # P-02: ¿puede el script de dispositivo escribir y leer en %APPDATA%?
    carpeta = _carpeta_datos()
    if carpeta is None:
        raise RuntimeError("sin os/APPDATA en el Python de FL")
    path = carpeta + "/prueba-p02.txt"
    texto = "Rhythm AI P-02 ñ á"
    err = _escribir(path, texto)
    if err is not None:
        raise IOError("no se puede escribir desde el script de FL: " + err)
    with open(path, "r", encoding="utf-8") as f:
        leido = f.read()
    return "ok %s (%s)" % (path, "igual" if leido == texto else "distinto: " + leido)


# ---------------------------------------------------------------- órdenes

def _dump(what):
    ch = _MODULES.get("channels")
    mx = _MODULES.get("mixer")
    pt = _MODULES.get("patterns")
    tr = _MODULES.get("transport")
    if what == "channels":
        rows = []
        kinds = {0: "sampler", 1: "hybrid", 2: "plugin", 3: "layer", 4: "audio", 5: "automation"}
        for i in range(ch.channelCount(True)):
            rows.append("%d|%s|%s|vol=%.3f|pan=%.3f|mute=%s|mixer=%d" % (
                i, ch.getChannelName(i, True), kinds.get(ch.getChannelType(i, True), "?"),
                ch.getChannelVolume(i, False, True), ch.getChannelPan(i, True),
                ch.isChannelMuted(i, True), ch.getTargetFxTrack(i, True)))
        return "\n".join(rows)
    if what == "mixer":
        # Master, las pistas con nombre propio y las que usa algún canal
        # (aunque se llamen "Insert N"): prueba de la Fase 1 en el FL de Pablo.
        usadas = {}
        if ch is not None:
            for c in range(ch.channelCount(True)):
                usadas.setdefault(ch.getTargetFxTrack(c, True), []).append(str(c))
        rows = []
        for i in range(mx.trackCount()):
            name = mx.getTrackName(i)
            if i == 0 or i in usadas or not name.startswith("Insert "):
                rows.append("%d|%s|vol=%.3f|pan=%.3f|mute=%s|canales=%s" % (
                    i, name, mx.getTrackVolume(i), mx.getTrackPan(i), mx.isTrackMuted(i),
                    ",".join(usadas.get(i, [])) or "-"))
        return "\n".join(rows)
    if what == "patterns":
        rows = []
        for i in range(1, pt.patternCount() + 1):
            rows.append("%d|%s|len=%d" % (i, pt.getPatternName(i), pt.getPatternLength(i)))
        return "\n".join(rows)
    if what == "state":
        return "playing=%s|recording=%s|tempo=%s|songpos=%s|mode=%s|pattern=%d|channels=%d" % (
            tr.isPlaying(), tr.isRecording(), mx.getCurrentTempo() / 1000.0,
            tr.getSongPos(), "song" if tr.getLoopMode() else "pattern",
            pt.patternNumber(), ch.channelCount(True))
    raise ValueError("dump what? channels|mixer|patterns|state")


def _snapshot(toks):
    n = int(toks[1][1]) if len(toks) > 1 else 60
    pl = _MODULES["playlist"]
    ch = _MODULES["channels"]
    mx = _MODULES["mixer"]
    p = ",".join("%.2f" % pl.getTrackActivityLevel(i) for i in range(1, n + 1))
    c = ",".join("%.2f" % ch.getActivityLevel(i) for i in range(ch.channelCount(True)))
    m = ",".join("%.3f" % mx.getTrackPeaks(i, 2) for i in range(mx.trackCount()))
    return "P=" + p + "\nC=" + c + "\nM=" + m


def _call(toks, permitir_todo):
    target = toks[1][1]
    modname, _, fname = target.partition(".")
    if modname not in _MODULES:
        raise ValueError("unknown module: " + modname)
    if not permitir_todo and target not in PERMITIDAS:
        raise PermissionError("no permitido en v2: " + target)
    fn = getattr(_MODULES[modname], fname)
    args = [_value(k, t) for k, t in toks[2:]]
    return repr(fn(*args))


def _run(cmd, v2):
    toks = _tokenize(cmd)
    if not toks:
        raise ValueError("empty command")
    verb = toks[0][1].lower()
    if v2 and verb not in VERBOS_V2:
        raise PermissionError("orden no permitida en v2: " + verb)
    if verb == "ping":
        return "pong"
    if verb == "version":
        gen = _MODULES.get("general")
        fl = gen.getVersion() if gen else "?"
        return "bridge=%s|api=%s|token=%s|v1=%s|experto=%s" % (
            VERSION, fl, _ESTADO["token_archivo"], V1_ACTIVO, MODO_EXPERTO)
    if verb == "modules":
        return " ".join(sorted(_MODULES))
    if verb == "list" and not v2:
        mod = _MODULES[toks[1][1]]
        return " ".join(n for n in dir(mod) if not n.startswith("_"))
    if verb == "multi":
        out = []
        for part in cmd.split(None, 1)[1].split("|"):
            try:
                out.append(str(_run(part.strip(), v2)))
            except Exception as e:
                out.append("!%s: %s" % (type(e).__name__, e))
        return "\n".join(out)
    if verb == "snapshot":
        return _snapshot(toks)
    if verb == "dump":
        return _dump(toks[1][1].lower())
    if verb == "get":
        modname, _, attr = toks[1][1].partition(".")
        if v2 and (attr.startswith("_") or callable(getattr(_MODULES[modname], attr))):
            raise PermissionError("get solo lee constantes")
        return repr(getattr(_MODULES[modname], attr))
    if verb == "archivo":
        # P-02 ya tiene respuesta (10 dic, FL 26.1.3): el script no puede leer ni escribir
        # archivos, y cada intento fallido ("FileIO returned NULL") parece dejar FL tocado: tras
        # él se colgó FL. Por eso el bridge ya no toca archivos en ningún sitio.
        if not PROBAR_ARCHIVOS:
            return "desactivada: en FL 26.1.3 el script no puede usar archivos (P-02 = NO, 10 dic)"
        raise _Diferida("archivo")
    if verb == "eval":
        if v2 and not MODO_EXPERTO:
            raise PermissionError("eval solo con MODO_EXPERTO = True")
        return repr(eval(cmd.split(None, 1)[1], dict(_MODULES)))
    if verb == "call":
        return _call(toks, permitir_todo=not v2)
    raise ValueError("unknown verb: " + verb)


# ---------------------------------------------------------------- SysEx

def _send(hdr, prefix, kind, text):
    data = bytes(b & 0x7F for b in text.encode("ascii", "replace"))
    device.midiOutSysex(bytes(hdr) + bytes(prefix) + bytes([kind]) + data + bytes([0xF7]))


# Trabajo con archivos: nunca dentro de OnSysEx; se hace en OnIdle (hilo principal, fuera del
# procesado de MIDI) y la respuesta sale desde ahí.
_IDLE = []


class _Diferida(Exception):
    pass


def OnIdle():
    while _IDLE:
        trabajo, dest = _IDLE.pop(0)
        if trabajo == "archivo":
            hdr, pre = dest
            try:
                _send(hdr, pre, OK, _escape(_prueba_archivo()))
            except Exception as e:
                _send(hdr, pre, ERR, _escape("%s: %s" % (type(e).__name__, e)))


# v1: un solo hueco de troceo (como el kit). v2: uno por cliente, con su id.
_PENDING_V1 = [""]
_PENDING_V2 = {}


def _on_v1(data):
    if not V1_ACTIVO:
        return
    # Nuestras respuestas ('O'/'E'/'P' tras el id) pueden volver por loopMIDI: no contestar.
    if data[5] in (OK, ERR, PART):
        return
    msg_id = data[4] & 0x7F
    body = bytes(data[5:-1]).decode("ascii", "replace")
    try:
        if body.strip().lower() == "more":
            text = _PENDING_V1[0]
        else:
            try:
                text = _ascii_v1(_run(body, v2=False))  # v1 sin cambios (rutas con \ siguen igual)
            except _Diferida as d:
                _IDLE.append((str(d), (HDR1, [msg_id])))
                return
        if len(text) > CHUNK:
            _PENDING_V1[0] = text[CHUNK:]
            _send(HDR1, [msg_id], PART, text[:CHUNK])
        else:
            _PENDING_V1[0] = ""
            _send(HDR1, [msg_id], OK, text)
    except Exception as e:
        _PENDING_V1[0] = ""
        _send(HDR1, [msg_id], ERR, _ascii_v1("%s: %s" % (type(e).__name__, e)))


def _on_v2(data):
    if len(data) < 8:
        return
    client, msg_id, kind = data[4] & 0x7F, data[5] & 0x7F, data[6]
    if kind not in (ASK, MORE):
        return  # respuestas (nuestras o de otro) y tipos desconocidos: nunca se contestan
    pre = [client, msg_id]
    body = bytes(data[7:-1]).decode("ascii", "replace")
    token, rest = body[:8], body[9:]
    try:
        if kind == MORE:
            if token != _ESTADO["token"]:
                raise PermissionError("token incorrecto")
            pend = _PENDING_V2.get(client)
            if not pend or pend[0] != msg_id:
                raise ValueError("nada pendiente para este id")
            text = pend[1]
        else:
            _PENDING_V2.pop(client, None)  # una orden nueva anula el troceo anterior del cliente
            cmd = _unescape(rest)
            verb = cmd.strip().split(None, 1)[0].lower() if cmd.strip() else ""
            if verb == "hola":
                _send(HDR2, pre, OK, _escape(_hola(token)))
                return
            if verb not in SIN_TOKEN and token != _ESTADO["token"]:
                raise PermissionError("token incorrecto (pulsa Fijar token en el plugin o copia el de View > Script output)")
            try:
                text = _escape(_run(cmd, v2=True))
            except _Diferida as d:
                _IDLE.append((str(d), (HDR2, pre)))  # responde OnIdle
                return
        if len(text) > CHUNK:
            _PENDING_V2[client] = (msg_id, text[CHUNK:])
            _send(HDR2, pre, PART, text[:CHUNK])
        else:
            _PENDING_V2.pop(client, None)
            _send(HDR2, pre, OK, text)
    except Exception as e:
        _PENDING_V2.pop(client, None)
        _send(HDR2, pre, ERR, _escape("%s: %s" % (type(e).__name__, e)))


def _hola(token):
    # Emparejar: el plugin propone su token (8 letras o cifras, en el sitio del token).
    if not (len(token) == 8 and all(c.isalnum() and ord(c) < 128 for c in token)):
        raise ValueError("token no valido: 8 letras o cifras")
    if _ESTADO["token_archivo"] == "fijo":
        if token != _ESTADO["token"]:
            raise PermissionError("este bridge tiene TOKEN_FIJO: usa ese token")
        return "hola: token fijo"
    if _ESTADO["emparejado"] and token != _ESTADO["token"]:
        raise PermissionError("ya hay otro programa emparejado; reinicia el script para cambiarlo")
    _ESTADO["token"] = token
    _ESTADO["token_archivo"] = "hola"
    _ESTADO["emparejado"] = True
    return "hola: emparejado"


def OnInit():
    _preparar_token()
    if _ESTADO["token_archivo"] == "fijo":
        print("Claude Bridge v2 %s listo (salida asignada: %s). Token fijo del plugin." % (VERSION, device.isAssigned()))
    else:
        print("Claude Bridge v2 %s listo (salida asignada: %s). Token de esta sesion: %s "
              "(pulsa 'Fijar token' en el plugin para no tener que copiarlo)" % (VERSION, device.isAssigned(), _ESTADO["token"]))


def OnSysEx(event):
    data = event.sysex
    if len(data) < 6:
        return
    head = tuple(data[0:4])
    if head == HDR1:
        event.handled = True
        _on_v1(data)
    elif head == HDR2:
        event.handled = True
        _on_v2(data)
