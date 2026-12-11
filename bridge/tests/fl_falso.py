"""FL Studio falso para probar device_ClaudeBridge2.py sin FL.

Crea módulos device, midi, channels, mixer, patterns, transport, general, playlist, ui
con lo justo, y guarda cada SysEx que el script envía.
"""
import sys
import types

ENVIADOS = []


class _Canales:
    def __init__(self):
        self.nombres = ["Kick", "Clap", "Hat", "Bajo"]
        self.grid = {}
        self.params = {}

    def channelCount(self, *a):
        return len(self.nombres)

    def getChannelName(self, i, *a):
        return self.nombres[i]

    def setChannelName(self, i, name, *a):
        self.nombres[i] = name

    def getChannelType(self, i, *a):
        return 0

    def getChannelVolume(self, i, *a):
        return 0.78

    def getChannelPan(self, i, *a):
        return 0.0

    def isChannelMuted(self, i, *a):
        return False

    def getTargetFxTrack(self, i, *a):
        return i + 1

    def getActivityLevel(self, i):
        return 0.0

    def setGridBit(self, ch, step, val, *a):
        self.grid[(ch, step)] = bool(val)

    def getGridBit(self, ch, step, *a):
        return int(self.grid.get((ch, step), False))

    def getRecEventId(self, ch, *a):
        return 0x10000 * (ch + 1)


def instalar(tmp_appdata=None):
    import os
    if tmp_appdata:
        os.environ["APPDATA"] = tmp_appdata
    del ENVIADOS[:]
    device = types.ModuleType("device")
    device.midiOutSysex = lambda b: ENVIADOS.append(bytes(b))
    device.isAssigned = lambda: True
    midi = types.ModuleType("midi")
    midi.REC_Chan_PianoRoll = 0x500
    midi.EE_PR = 0

    channels = types.ModuleType("channels")
    c = _Canales()
    for name in dir(c):
        if not name.startswith("_") and callable(getattr(c, name)):
            setattr(channels, name, getattr(c, name))
    channels.estado = c

    mixer = types.ModuleType("mixer")
    mixer.trackCount = lambda: 5
    mixer.getTrackName = lambda i: "Master" if i == 0 else "Insert %d" % i
    mixer.getTrackVolume = lambda i, *a: 0.8
    mixer.getTrackPan = lambda i, *a: 0.0
    mixer.isTrackMuted = lambda i: False
    mixer.getTrackPeaks = lambda i, m: 0.5
    mixer.getCurrentTempo = lambda *a: 150000

    patterns = types.ModuleType("patterns")
    patterns.patternCount = lambda: 2
    patterns.getPatternName = lambda i: "Pattern %d" % i
    patterns.getPatternLength = lambda i: 16
    patterns.patternNumber = lambda: 1
    patterns.jumpToPattern = lambda i: None

    transport = types.ModuleType("transport")
    transport.isPlaying = lambda: False
    transport.isRecording = lambda: False
    transport.getSongPos = lambda *a: 0.0
    transport.getLoopMode = lambda: 0
    transport.globalTransport = lambda *a: "GUARDADO"  # peligrosa: no está en la lista blanca

    general = types.ModuleType("general")
    general.getVersion = lambda: 41
    general.safeToEdit = lambda: True

    playlist = types.ModuleType("playlist")
    playlist.getTrackActivityLevel = lambda i: 0.0

    ui = types.ModuleType("ui")
    ui.getFocusedFormID = lambda: 3

    for m in (device, midi, channels, mixer, patterns, transport, general, playlist, ui):
        sys.modules[m.__name__] = m
    return channels


class Evento:
    def __init__(self, data):
        self.sysex = bytes(data)
        self.handled = False
