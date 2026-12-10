// Codifica peticiones v2 con FlLink (lo mismo que envía el plugin) y las escribe en hexadecimal,
// una por línea, para que tests/protocolo.py se las pase al bridge en Python.
// Con "decode <hex>" decodifica el texto de una respuesta como lo haría el plugin.
#include "../Source/FlLink.h"
#include "../Source/Pyscripts.h"
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; // MidiInput/Output y MessageManager
    if (argc >= 3 && juce::String (argv[1]) == "decode")
    {
        juce::MemoryBlock mb;
        mb.loadFromHexString (argv[2]);
        juce::String raw (juce::CharPointer_ASCII ((const char*) mb.getData()), mb.getSize());
        std::cout << FlLink::unescape (raw).toStdString() << std::endl;
        return 0;
    }
    if (argc >= 4 && juce::String (argv[1]) == "fijar")
    {
        // Lo mismo que el botón "Fijar token": escribe TOKEN_FIJO dentro del bridge.
        auto err = FlLink::writeTokenIntoScript (juce::File (juce::String::fromUTF8 (argv[2])), juce::String (argv[3]));
        std::cout << (err.isEmpty() ? "ok" : err.toStdString()) << std::endl;
        return err.isEmpty() ? 0 : 1;
    }
    if (argc >= 3 && juce::String (argv[1]) == "pyscripts")
    {
        // Escribe los scripts de P-03 y P-04 para comprobar con Python que son válidos.
        juce::File dir (juce::String::fromUTF8 (argv[2]));
        dir.createDirectory();
        dir.getChildFile ("p03.py").replaceWithText (Pyscripts::p03Script (dir));
        for (int r = 1; r <= 9; ++r)
            dir.getChildFile ("p04_" + juce::String (r) + ".py").replaceWithText (Pyscripts::p04Script (r));
        return 0;
    }
    const juce::String token = argc >= 2 ? juce::String (argv[1]) : juce::String ("--------");
    const char* cmds[] = { "ping", "dump state", "call channels.setChannelName 2 \"Bajo ñoño á€\"",
                           "call channels.getChannelName 2", "eval 1" };
    int id = 120; // pasa por 127 → 0 para probar la vuelta del contador
    for (auto* c : cmds)
    {
        auto mb = FlLink::encodeRequest (42, id, 'Q', token, juce::String::fromUTF8 (c));
        std::cout << juce::String::toHexString (mb.getData(), (int) mb.getSize(), 0).toStdString() << std::endl;
        id = (id + 5) & 0x7F;
    }
    auto more = FlLink::encodeRequest (42, 7, 'M', token, {});
    std::cout << juce::String::toHexString (more.getData(), (int) more.getSize(), 0).toStdString() << std::endl;
    return 0;
}
