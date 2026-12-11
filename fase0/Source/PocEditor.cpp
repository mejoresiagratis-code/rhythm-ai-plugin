#include "PocEditor.h"
#include "Pyscripts.h"
#include "WinKeys.h"

namespace
{
    const juce::Colour bg (0xff16181d), panel (0xff20232a), accent (0xff4fc3f7), text (0xffe8eaed), dim (0xff9aa0a6);

    // repr() de Python de un número: "5" → 5. Devuelve -1 si no lo es.
    int reprInt (const juce::String& s)
    {
        auto t = s.trim();
        return t.containsOnly ("-0123456789") && t.isNotEmpty() ? t.getIntValue() : -1;
    }
}

PocEditor::PocEditor (PocProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
{

    title.setText (juce::String (JucePlugin_Name) + juce::String::fromUTF8 ("  ·  pruebas de la fase 0 (usar solo con una COPIA del proyecto)"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (title);

    status.setColour (juce::Label::textColourId, dim);
    status.setFont (juce::FontOptions (15.0f));
    addAndMakeVisible (status);

    for (auto* l : { &tokenLabel, &channelLabel, &patternLabel, &folderLabel, &meterLabel })
    {
        l->setColour (juce::Label::textColourId, text);
        l->setFont (juce::FontOptions (15.0f));
        addAndMakeVisible (*l);
    }
    tokenLabel.setText ("Token", juce::dontSendNotification);
    channelLabel.setText ("Canal (como en el Channel Rack, desde 0)", juce::dontSendNotification);
    patternLabel.setText ("Pattern", juce::dontSendNotification);
    meterLabel.setText ("P-08 audio que entra", juce::dontSendNotification);

    tokenEdit.setFont (juce::FontOptions (16.0f));
    tokenEdit.onTextChange = [this] { proc.link.setToken (tokenEdit.getText().trim()); };
    addAndMakeVisible (tokenEdit);

    for (auto* s : { &channelBox, &patternBox })
    {
        s->setSliderStyle (juce::Slider::IncDecButtons);
        s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 60, 28);
        addAndMakeVisible (*s);
    }
    channelBox.setRange (0, 499, 1);
    channelBox.setValue (0);
    patternBox.setRange (1, 999, 1);
    patternBox.setValue (2);

    logView.setMultiLine (true);
    logView.setReadOnly (true);
    logView.setScrollbarsShown (true);
    logView.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain));
    logView.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0f1115));
    logView.setColour (juce::TextEditor::textColourId, text);
    addAndMakeVisible (logView);

    addButton ("P-01", juce::String::fromUTF8 ("P-01  Abrir puertos, versión y ping"), [this] { openPorts(); });
    addButton ("token", juce::String::fromUTF8 ("Fijar token en el bridge (una vez)"), [this] { fixToken(); });
    addButton ("P-02", "P-02  El script de FL escribe en %APPDATA%", [this]
    {
        runSteps ("P-02", { [] (const juce::StringArray&) { return juce::String ("archivo"); } });
    });
    addButton ("P-03a", "P-03  1) Instalar script de prueba de archivos", [this] { p03Install(); });
    addButton ("P-03b", juce::String::fromUTF8 ("P-03  2) Leer lo que escribió el script"), [this] { p03Read(); });
    addButton ("P-04a", "P-04  1) Instalar script de notas (vuelta 1)", [this] { p04Install(); });
    addButton ("P-04b", "P-04  2) Nueva vuelta + Ctrl+Alt+Y", [this] { p04Fire (0); });
    addButton ("P-04c", "P-04  3) Igual con 5 s de espera (cambia de ventana)", [this] { p04Fire (5000); });
    addButton ("P-05", "P-05  Abrir piano roll del canal en el pattern", [this]
    {
        const int ch = channel(), pat = pattern();
        runSteps ("P-05", {
            [pat] (const juce::StringArray&) { return "call patterns.jumpToPattern " + juce::String (pat); },
            [ch] (const juce::StringArray&) { return "call channels.selectOneChannel " + juce::String (ch); },
            [ch] (const juce::StringArray&) { return "call channels.getRecEventId " + juce::String (ch); },
            [] (const juce::StringArray&) { return juce::String ("get midi.REC_Chan_PianoRoll"); },
            [] (const juce::StringArray&) { return juce::String ("get midi.EE_PR"); },
            [] (const juce::StringArray& r)
            {
                const int rec = reprInt (r[2]), pr = reprInt (r[3]), ee = reprInt (r[4]);
                if (rec < 0 || pr < 0 || ee < 0)
                    return juce::String();
                return "call ui.openEventEditor " + juce::String (rec + pr) + " " + juce::String (ee);
            },
            [] (const juce::StringArray&) { return juce::String ("call ui.getFocusedFormID"); },
            [] (const juce::StringArray&) { return juce::String ("call ui.getFocusedFormCaption"); },
            [] (const juce::StringArray&) { return juce::String ("call patterns.patternNumber"); },
            [] (const juce::StringArray&) { return juce::String ("call channels.selectedChannel"); }
        }, [this, ch, pat] (const juce::StringArray&)
        {
            proc.log (juce::String::fromUTF8 ("P-05: mira si se abrió el piano roll del canal ") + juce::String (ch) + " en el pattern " + juce::String (pat)
                      + juce::String::fromUTF8 (" y si el título de arriba lo dice. Apunta sí/no en la guía."));
        });
    });
    addButton ("P-06a", juce::String::fromUTF8 ("P-06  1) Pasos en el pattern SIN cambiar a él (velocity/pitch)"), [this]
    {
        const int ch = channel(), pat = pattern();
        runSteps ("P-06a", {
            [] (const juce::StringArray&) { return juce::String ("call patterns.patternNumber"); },
            [] (const juce::StringArray&) { return juce::String ("call general.saveUndo \"Rhythm AI P-06\" 0"); },
            [ch, pat] (const juce::StringArray&)
            {
                // Pasos 0, 4, 8, 12: velocity 25, 64, 100, 127 y pitch 48, 60, 72, 84 (pPitch = 0, pVelocity = 1).
                const int steps[] = { 0, 4, 8, 12 };
                const int vel[] = { 25, 64, 100, 127 };
                const int pitch[] = { 48, 60, 72, 84 };
                juce::StringArray parts;
                for (int i = 0; i < 4; ++i)
                {
                    parts.add ("call channels.setStepParameterByIndex " + juce::String (ch) + " " + juce::String (pat) + " " + juce::String (steps[i]) + " 1 " + juce::String (vel[i]));
                    parts.add ("call channels.setStepParameterByIndex " + juce::String (ch) + " " + juce::String (pat) + " " + juce::String (steps[i]) + " 0 " + juce::String (pitch[i]));
                }
                return "multi " + parts.joinIntoString ("|");
            },
            [] (const juce::StringArray&) { return juce::String ("call patterns.patternNumber"); }
        }, [this, pat] (const juce::StringArray&)
        {
            proc.log ("P-06a: ve al pattern " + juce::String (pat) + juce::String::fromUTF8 (" y mira si aparecen pasos en 1, 5, 9 y 13 (y sus velocity/pitch en el editor de gráficos). Luego pulsa P-06b."));
        });
    });
    addButton ("P-06b", "P-06  2) Ir al pattern, poner pasos con setGridBit y leer", [this]
    {
        const int ch = channel(), pat = pattern();
        runSteps ("P-06b", {
            [pat] (const juce::StringArray&) { return "call patterns.jumpToPattern " + juce::String (pat); },
            [ch] (const juce::StringArray&)
            {
                juce::StringArray parts;
                for (int s : { 2, 6, 10, 14 })
                    parts.add ("call channels.setGridBit " + juce::String (ch) + " " + juce::String (s) + " 1");
                return "multi " + parts.joinIntoString ("|");
            },
            [ch] (const juce::StringArray&)
            {
                juce::StringArray parts;
                for (int s = 0; s < 16; ++s)
                    parts.add ("call channels.getGridBit " + juce::String (ch) + " " + juce::String (s));
                return "multi " + parts.joinIntoString ("|");
            },
            [ch] (const juce::StringArray&)
            {
                juce::StringArray parts;
                for (int s : { 0, 2, 4, 8, 12 })
                {
                    parts.add ("call channels.getCurrentStepParam " + juce::String (ch) + " " + juce::String (s) + " 1");
                    parts.add ("call channels.getCurrentStepParam " + juce::String (ch) + " " + juce::String (s) + " 0");
                }
                return "multi " + parts.joinIntoString ("|");
            }
        }, [this] (const juce::StringArray&)
        {
            proc.log ("P-06b: ahora pulsa Ctrl+Z en FL y mira si se deshacen los pasos. Apunta el resultado.");
        });
    });
    addButton ("P-11", juce::String::fromUTF8 ("P-11  ¿FL ocupado? (8 s para abrir un diálogo de FL)"), [this]
    {
        // Con un diálogo modal de FL abierto no se puede pulsar el plugin: se pulsa antes y
        // la orden sale a los 8 s, con el diálogo ya abierto.
        proc.log (juce::String::fromUTF8 ("P-11: tienes 8 s para abrir un diálogo de FL (File > Save as...). No lo cierres hasta que el registro diga P-11 terminado."));
        juce::Component::SafePointer<PocEditor> safe (this);
        juce::Timer::callAfterDelay (8000, [safe]
        {
            if (safe == nullptr)
                return;
            safe->proc.log (juce::String::fromUTF8 ("P-11: mando las órdenes ahora (¿hay un diálogo abierto?)."));
            safe->runSteps ("P-11", { [] (const juce::StringArray&) { return juce::String ("call general.safeToEdit"); },
                                      [] (const juce::StringArray&) { return juce::String ("ping"); } },
                            [safe] (const juce::StringArray&)
                            {
                                if (safe != nullptr)
                                    safe->proc.log ("P-11 terminado: ya puedes cerrar el diálogo (Cancelar).");
                            });
        });
    });
    addButton ("P-12", "P-12  20 pings seguidos (tiempos)", [this] { p12Burst(); });
    addButton ("folder", "Carpeta de scripts del piano roll...", [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carpeta 'Piano roll scripts' de FL", proc.scriptsFolder);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
        {
            auto r = fc.getResult();
            if (r.isDirectory())
            {
                proc.scriptsFolder = r;
                proc.log ("Carpeta de scripts: " + r.getFullPathName());
                resized();
            }
        });
    });
    addButton ("log", "Abrir el registro", [] { PocProcessor::logFile().startAsProcess(); });

    logView.setText (proc.getLogText());
    proc.addChangeListener (this);
    if (proc.link.isOpen())
        status.setText (juce::String::fromUTF8 ("Puertos abiertos · cliente ") + juce::String (proc.link.getClient()), juce::dontSendNotification);
    else
        status.setText ("Puertos cerrados. Empieza por P-01.", juce::dontSendNotification);
    tokenEdit.setText (proc.link.getToken().trimCharactersAtEnd ("-"), juce::dontSendNotification);
    // Al final, con todos los botones ya creados: si no, el primer resized() los deja sin sitio.
    setResizable (true, true);
    setResizeLimits (900, 640, 2000, 1400);
    setSize (1100, 760);
    startTimerHz (20);
}

PocEditor::~PocEditor()
{
    proc.removeChangeListener (this);
}

void PocEditor::addButton (const juce::String& id, const juce::String& label, std::function<void()> fn)
{
    auto* b = buttons.add (new juce::TextButton (label));
    b->setColour (juce::TextButton::buttonColourId, panel);
    b->setColour (juce::TextButton::textColourOffId, text);
    b->onClick = std::move (fn);
    buttonIds.add (id);
    addAndMakeVisible (b);
}

void PocEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    logView.setText (proc.getLogText(), false);
    logView.moveCaretToEnd();
}

void PocEditor::timerCallback()
{
    repaint (meterArea);
}

void PocEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto m = meterArea;
    if (m.isEmpty())
        return;
    auto drawMeter = [&g] (juce::Rectangle<int> r, float v, const juce::String& name)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
        const float db = juce::Decibels::gainToDecibels (v, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (r.withWidth ((int) (r.getWidth() * frac)).toFloat(), 4.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (name + "  " + (v > 0.0f ? juce::String (db, 1) + " dB" : juce::String (juce::String::fromUTF8 ("sin señal"))), r.reduced (8, 0), juce::Justification::centredLeft);
    };
    auto top = m.removeFromTop (m.getHeight() / 2).reduced (0, 3);
    drawMeter (top, proc.peakMain.load(), "Entrada principal (" + juce::String (proc.mainChannels.load()) + " canales)");
    drawMeter (m.reduced (0, 3), proc.peakSide.load(), "Sidechain (" + juce::String (proc.sideChannels.load()) + " canales)");
}

void PocEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    title.setBounds (r.removeFromTop (32));
    status.setBounds (r.removeFromTop (26));
    r.removeFromTop (8);

    auto left = r.removeFromLeft (440);
    r.removeFromLeft (16);

    auto row = left.removeFromTop (32);
    tokenLabel.setBounds (row.removeFromLeft (70));
    tokenEdit.setBounds (row);
    left.removeFromTop (6);
    row = left.removeFromTop (32);
    channelLabel.setBounds (row.removeFromLeft (300));
    channelBox.setBounds (row);
    left.removeFromTop (6);
    row = left.removeFromTop (32);
    patternLabel.setBounds (row.removeFromLeft (300));
    patternBox.setBounds (row);
    left.removeFromTop (6);
    folderLabel.setText ("Scripts: " + proc.scriptsFolder.getFullPathName(), juce::dontSendNotification);
    folderLabel.setBounds (left.removeFromTop (26));
    left.removeFromTop (6);

    meterArea = left.removeFromBottom (64);
    meterLabel.setBounds (left.removeFromBottom (24));
    left.removeFromBottom (6);

    const int h = juce::jmax (26, juce::jmin (34, left.getHeight() / juce::jmax (1, buttons.size()) - 4));
    for (auto* b : buttons)
    {
        b->setBounds (left.removeFromTop (h));
        left.removeFromTop (4);
    }
    logView.setBounds (r);
}

void PocEditor::runSteps (const juce::String& name, std::vector<Step> steps, std::function<void (const juce::StringArray&)> done)
{
    if (! proc.link.isOpen())
    {
        proc.log (name + juce::String::fromUTF8 (": los puertos no están abiertos. Pulsa P-01 primero."));
        return;
    }
    proc.log (juce::String::fromUTF8 ("── ") + name + juce::String::fromUTF8 (" ──"));
    runNext (std::make_shared<std::vector<Step>> (std::move (steps)), 0, std::make_shared<juce::StringArray>(), name, std::move (done));
}

void PocEditor::runNext (std::shared_ptr<std::vector<Step>> steps, size_t index, std::shared_ptr<juce::StringArray> results,
                         juce::String name, std::function<void (const juce::StringArray&)> done)
{
    if (index >= steps->size())
    {
        if (done) done (*results);
        return;
    }
    auto cmd = (*steps)[index] (*results);
    if (cmd.isEmpty())
    {
        proc.log (name + ": paso " + juce::String ((int) index + 1) + " saltado (falta un dato anterior)");
        results->add ({});
        runNext (steps, index + 1, results, name, std::move (done));
        return;
    }
    juce::Component::SafePointer<PocEditor> safe (this);
    PocProcessor* procPtr = &proc;
    proc.link.send (cmd, [safe, procPtr, steps, index, results, name, done, cmd] (const FlLink::Reply& rep)
    {
        procPtr->log (name + "  > " + cmd);
        procPtr->log ((rep.ok ? "   OK " : (rep.timeout ? "   SIN RESPUESTA " : "   ERROR ")) + rep.text
                      + "   (" + juce::String (rep.ms, 0) + " ms" + (rep.chunks > 1 ? ", " + juce::String (rep.chunks) + " trozos" : juce::String()) + ")");
        results->add (rep.ok ? rep.text : juce::String());
        if (safe != nullptr)
            safe->runNext (steps, index + 1, results, name, done);
    });
}

void PocEditor::openPorts()
{
    proc.log (juce::String::fromUTF8 ("── P-01 ──"));
    // El token lo guarda el plugin en token.txt (para él) y, con "Fijar token", dentro del bridge:
    // el Python de FL 26.1.3 no puede leer ni escribir archivos.
    auto tok = FlLink::ensureTokenFile();
    if (tok.isNotEmpty())
    {
        proc.link.setToken (tok);
        tokenEdit.setText (tok, juce::dontSendNotification);
        proc.log ("Token " + FlLink::dataDir().getChildFile ("token.txt").getFullPathName() + " listo");
    }
    else
    {
        proc.log ("No se pudo escribir " + FlLink::dataDir().getChildFile ("token.txt").getFullPathName()
                  + ". Copia el token de View > Script output al campo Token.");
    }
    proc.log (proc.link.open());
    if (! proc.link.isOpen())
    {
        status.setText ("No se pudieron abrir los puertos (mira el registro)", juce::dontSendNotification);
        proc.log (juce::String::fromUTF8 ("Mira la guía, apartado 2 (puertos de FL)."));
        return;
    }
    status.setText (juce::String::fromUTF8 ("Puertos abiertos · cliente ") + juce::String (proc.link.getClient()), juce::dontSendNotification);
    runSteps ("P-01", {
        [] (const juce::StringArray&) { return juce::String ("version"); },
        // Emparejar el token del plugin (sin archivos en FL). Si el bridge tiene TOKEN_FIJO, da error y no pasa nada.
        [] (const juce::StringArray&) { return juce::String ("hola"); },
        [] (const juce::StringArray&) { return juce::String ("ping"); },
        [] (const juce::StringArray&) { return juce::String ("dump state"); },
        [] (const juce::StringArray&) { return juce::String ("call channels.getChannelName 0"); }
    }, [this] (const juce::StringArray& r)
    {
        if (r[0].isEmpty())
            proc.log (juce::String::fromUTF8 ("P-01: sin respuesta a 'version'. Revisa en Options > MIDI settings: 1) en Input, FLStudioMCP RX con 'Claude Bridge v2'; "
                                              "2) en Output, FLStudioMCP TX con el MISMO número de puerto que RX; 3) en Output, FLStudioMCP RX en OTRO número (p. ej. 11): "
                                              "si tiene el mismo, las respuestas vuelven a entrar en FL. Cámbialo con FL cerrado (guía, apartado 2)."));
        else if (r[3].isEmpty())
            proc.log ("P-01: FL responde, pero el token no vale. Si 'hola' dio error, mira el motivo; si no, copia el token de View > Script output al campo Token.");
        else
            proc.log ("P-01: BIEN. Ahora prueba lo mismo con flbridge.ps1 abierto a la vez ('.\\flbridge.ps1 ping').");
    });
}

void PocEditor::fixToken()
{
    proc.log (juce::String::fromUTF8 ("── Fijar token ──"));
    auto tok = FlLink::ensureTokenFile();
    if (tok.isEmpty())
    {
        proc.log ("No se pudo escribir " + FlLink::dataDir().getChildFile ("token.txt").getFullPathName());
        return;
    }
    auto apply = [this, tok] (const juce::File& script)
    {
        auto err = FlLink::writeTokenIntoScript (script, tok);
        if (err.isNotEmpty())
        {
            proc.log ("No se pudo fijar el token: " + err);
            return;
        }
        proc.link.setToken (tok);
        tokenEdit.setText (tok, juce::dontSendNotification);
        proc.log ("Token fijado en " + script.getFullPathName() + " (copia en .py.bak).");
        proc.log (juce::String::fromUTF8 ("Ahora FL tiene que recargar el script: cierra y abre FL (o en Options > MIDI settings elige otro tipo en "
                  "FLStudioMCP RX y vuelve a 'Claude Bridge v2'). Después, ANTES de pulsar nada, comprueba que FLStudioMCP RX "
                  "sigue desactivado en Output. Luego P-01: 'version' tiene que decir token=fijo."));
    };
    auto script = FlLink::defaultBridgeScript();
    if (script.existsAsFile())
    {
        apply (script);
        return;
    }
    proc.log ("No encuentro " + script.getFullPathName() + ". Elige el device_ClaudeBridge2.py que usa tu FL.");
    chooser = std::make_unique<juce::FileChooser> ("device_ClaudeBridge2.py", script.getParentDirectory(), "*.py");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [apply] (const juce::FileChooser& fc)
    {
        auto r = fc.getResult();
        if (r.existsAsFile())
            apply (r);
    });
}

void PocEditor::p03Install()
{
    auto folder = proc.scriptsFolder;
    if (! folder.isDirectory())
    {
        proc.log ("P-03: no existe la carpeta " + folder.getFullPathName() + juce::String::fromUTF8 (". Elígela con 'Carpeta de scripts del piano roll...'."));
        return;
    }
    folder.getChildFile ("rai_salida.json").deleteFile();
    folder.getChildFile ("rai_salida_abs.json").deleteFile();
    const bool a = folder.getChildFile ("RAI P03 archivos.pyscript").replaceWithText (Pyscripts::p03Script (folder));
    const bool b = folder.getChildFile ("rai_entrada.json").replaceWithText (Pyscripts::p03Input());
    proc.log ("P-03: script " + juce::String (a ? "instalado" : "NO instalado") + ", entrada " + (b ? "escrita" : "NO escrita") + " en " + folder.getFullPathName());
    proc.log (juce::String::fromUTF8 ("P-03: en FL abre el piano roll de un canal con algunas notas y elige en su menú Scripts > 'RAI P03 archivos'. Sale un mensaje con lo que pudo hacer. Luego pulsa P-03 2)."));
}

void PocEditor::p03Read()
{
    auto folder = proc.scriptsFolder;
    proc.log (juce::String::fromUTF8 ("── P-03 resultado ──"));
    for (auto name : { "rai_salida.json", "rai_salida_abs.json" })
    {
        auto f = folder.getChildFile (name);
        proc.log (juce::String (name) + ": " + (f.existsAsFile() ? f.loadFileAsString().substring (0, 1500) : juce::String (juce::String::fromUTF8 ("no está"))));
    }
    // Si la ruta relativa cayó en otra carpeta, se busca en las más probables.
    for (auto dir : { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory(),
                      juce::File::getCurrentWorkingDirectory(),
                      juce::File::getSpecialLocation (juce::File::userDocumentsDirectory) })
    {
        auto f = dir.getChildFile ("rai_salida.json");
        if (f.existsAsFile())
            proc.log (juce::String::fromUTF8 ("rai_salida.json encontrado también en ") + f.getFullPathName());
    }
}

void PocEditor::p04Install()
{
    auto folder = proc.scriptsFolder;
    if (! folder.isDirectory())
    {
        proc.log ("P-04: no existe la carpeta " + folder.getFullPathName());
        return;
    }
    proc.p04Round = 1;
    const bool ok = folder.getChildFile ("RAI P04 notas.pyscript").replaceWithText (Pyscripts::p04Script (proc.p04Round));
    proc.log ("P-04: script " + juce::String (ok ? "instalado" : "NO instalado") + " (vuelta 1: 2 notas).");
    proc.log (juce::String::fromUTF8 ("P-04: en la COPIA, abre el piano roll de un canal vacío y ejecuta una vez Scripts > 'RAI P04 notas' (eso lo 'arma'). Luego pulsa P-04 2)."));
}

void PocEditor::p04Fire (int delayMs)
{
    auto folder = proc.scriptsFolder;
    proc.p04Round++;
    const int round = proc.p04Round;
    const bool ok = folder.getChildFile ("RAI P04 notas.pyscript").replaceWithText (Pyscripts::p04Script (round));
    proc.log (juce::String::fromUTF8 ("── P-04 vuelta ") + juce::String (round) + juce::String::fromUTF8 (" ── script reescrito: ") + (ok ? juce::String::fromUTF8 ("sí") : "NO") + juce::String::fromUTF8 (". Deberían salir ")
              + juce::String ((round % 8) + 1) + " notas y el marcador 'RAI vuelta " + juce::String (round) + "'.");

    auto fire = [this, round]
    {
        // Antes de las teclas, el piano roll delante (ui.showWindow / setFocused con widPianoRoll = 3).
        runSteps ("P-04 foco", {
            [] (const juce::StringArray&) { return juce::String ("call ui.showWindow 3"); },
            [] (const juce::StringArray&) { return juce::String ("call ui.setFocused 3"); }
        }, [this, round] (const juce::StringArray&)
        {
            std::string info;
            const bool sent = raiSendCtrlAltY (true, info);
            proc.log ("P-04 vuelta " + juce::String (round) + ": Ctrl+Alt+Y " + (sent ? "enviado" : "NO enviado") + juce::String::fromUTF8 (" · ") + juce::String::fromUTF8 (info.c_str()));
            proc.log (juce::String::fromUTF8 ("P-04: ¿cambiaron las notas y el marcador? Apunta sí/no en la guía."));
        });
    };
    if (delayMs <= 0)
    {
        fire();
        return;
    }
    proc.log ("P-04: espero " + juce::String (delayMs / 1000) + " s. Cambia ahora a otra ventana (por ejemplo el Explorador).");
    juce::Component::SafePointer<PocEditor> safe (this);
    juce::Timer::callAfterDelay (delayMs, [safe, fire]
    {
        if (safe != nullptr)
            fire();
    });
}

void PocEditor::p12Burst()
{
    if (! proc.link.isOpen())
    {
        proc.log ("P-12: abre los puertos con P-01 primero.");
        return;
    }
    proc.log (juce::String::fromUTF8 ("── P-12: 20 pings seguidos ──"));
    auto stats = std::make_shared<juce::Array<double>>();
    auto fails = std::make_shared<int> (0);
    PocProcessor* procPtr = &proc;
    for (int i = 0; i < 20; ++i)
    {
        proc.link.send ("ping", [stats, fails, procPtr] (const FlLink::Reply& r)
        {
            if (r.ok && r.text == "pong") stats->add (r.ms);
            else ++*fails;
            if (stats->size() + *fails == 20)
            {
                double sum = 0, mx = 0;
                for (auto v : *stats) { sum += v; mx = juce::jmax (mx, v); }
                procPtr->log ("P-12: " + juce::String (stats->size()) + " bien, " + juce::String (*fails) + " mal. Media "
                              + juce::String (stats->isEmpty() ? 0.0 : sum / stats->size(), 1) + juce::String::fromUTF8 (" ms, máximo ") + juce::String (mx, 1) + " ms.");
            }
        });
    }
}
