#include "Pyscripts.h"

juce::File Pyscripts::defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Image-Line").getChildFile ("FL Studio").getChildFile ("Settings")
        .getChildFile ("Piano roll scripts");
}

juce::String Pyscripts::p03Input()
{
    return "{\"prueba\": \"P-03\", \"texto\": \"Rhythm AI \\u00f1 \\u00e1\", \"notas\": [[0, 96, 60, 0.8], [96, 96, 64, 0.7]]}\n";
}

juce::String Pyscripts::p03Script (const juce::File& folder)
{
    auto abs = folder.getFullPathName().replace ("\\", "/");
    juce::String s;
    s << "\"\"\"RAI P-03: prueba de archivos desde un script del piano roll (Rhythm AI, fase 0).\n"
         "Abre el piano roll de un canal de la COPIA del proyecto y ejecuta este script.\n"
         "No cambia notas: solo lee y escribe archivos junto a este script.\"\"\"\n"
         "import flpianoroll as flp\n\n"
         "CARPETA = r\"" << abs << "\"\n\n"
         "def _q(t):\n"
         "    return '\"' + str(t).replace('\\\\', '/').replace('\"', \"'\") + '\"'\n\n"
         "def apply(form=None):\n"
         "    res = []\n"
         "    try:\n"
         "        import os\n"
         "        res.append('cwd=' + os.getcwd())\n"
         "    except Exception as e:\n"
         "        res.append('os: NO (%s: %s)' % (type(e).__name__, e))\n"
         "    try:\n"
         "        import json\n"
         "        res.append('json: si')\n"
         "    except Exception as e:\n"
         "        res.append('json: NO (%s)' % type(e).__name__)\n"
         "    for nombre, ruta in (('leer relativo', 'rai_entrada.json'), ('leer absoluto', CARPETA + '/rai_entrada.json')):\n"
         "        try:\n"
         "            with open(ruta, 'r') as f:\n"
         "                res.append('%s: si (%d bytes)' % (nombre, len(f.read())))\n"
         "        except Exception as e:\n"
         "            res.append('%s: NO (%s: %s)' % (nombre, type(e).__name__, e))\n"
         "    notas = []\n"
         "    for i in range(flp.score.noteCount):\n"
         "        n = flp.score.getNote(i)\n"
         "        notas.append('[%d, %d, %d, %.3f]' % (n.time, n.length, n.number, n.velocity))\n"
         "    cuerpo = '{\"ppq\": %d, \"notas\": [%s], \"resultados\": [%s]}' % (\n"
         "        flp.score.PPQ, ', '.join(notas), ', '.join(_q(r) for r in res))\n"
         "    for nombre, ruta in (('escribir relativo', 'rai_salida.json'), ('escribir absoluto', CARPETA + '/rai_salida_abs.json')):\n"
         "        try:\n"
         "            with open(ruta, 'w') as f:\n"
         "                f.write(cuerpo)\n"
         "            res.append('%s: si' % nombre)\n"
         "        except Exception as e:\n"
         "            res.append('%s: NO (%s: %s)' % (nombre, type(e).__name__, e))\n"
         "    res.append('notas en el piano roll: %d, PPQ %d' % (flp.score.noteCount, flp.score.PPQ))\n"
         "    try:\n"
         "        flp.Utils.ShowMessage('RAI P-03\\n' + '\\n'.join(res))\n"
         "    except Exception:\n"
         "        pass\n";
    return s;
}

juce::String Pyscripts::p04Script (int round)
{
    // Frase de una barra distinta en cada vuelta: (round % 8) + 1 notas subiendo desde C5 (60).
    const int count = (round % 8) + 1;
    juce::StringArray notes;
    for (int i = 0; i < count; ++i)
        notes.add ("(" + juce::String (i * 48) + ", 44, " + juce::String (60 + 2 * i) + ", 0.8)");

    juce::String s;
    s << "\"\"\"RAI P-04: vuelta " << round << " (Rhythm AI, fase 0). SOLO en la COPIA del proyecto.\n"
         "Borra las notas del piano roll abierto y escribe " << count << " notas (tiempos en 1/96 de negra).\"\"\"\n"
         "import flpianoroll as flp\n\n"
         "VUELTA = " << round << "\n"
         "NOTAS = [" << notes.joinIntoString (", ") << "]\n\n"
         "def apply(form=None):\n"
         "    escala = flp.score.PPQ / 96.0\n"
         "    flp.score.clearNotes(True)\n"
         "    for t, l, num, vel in NOTAS:\n"
         "        n = flp.Note()\n"
         "        n.time = int(t * escala)\n"
         "        n.length = int(l * escala)\n"
         "        n.number = num\n"
         "        n.velocity = vel\n"
         "        flp.score.addNote(n)\n"
         "    try:\n"
         "        flp.score.clearMarkers(True)\n"
         "        m = flp.Marker()\n"
         "        m.time = 0\n"
         "        m.name = 'RAI vuelta %d' % VUELTA\n"
         "        flp.score.addMarker(m)\n"
         "    except Exception:\n"
         "        pass\n";
    return s;
}
