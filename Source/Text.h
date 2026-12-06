#pragma once
#include <juce_core/juce_core.h>

// Los textos del plugin están en español (con tildes y eñes) y el código fuente es UTF-8.
// JUCE necesita que se lo digamos explícitamente; U("Batería") crea el texto correcto.
inline juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }
