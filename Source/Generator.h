#pragma once
#include "Song.h"
#include "Theory.h"
#include <map>

// Lo que el usuario pide: parte común + configuración por instrumento.
struct SongSettings
{
    juce::String style = "Boom Bap";
    juce::String description;               // texto libre: lo leen las palabras clave, la IA local y Claude
    juce::StringArray descriptionOff;       // cosas entendidas de la descripción que el usuario quitó (claves)
    juce::String mood;                      // emoción: vacío = según género, "Al azar" o una de Mood::all()
    int vary = 0;                           // Variar estilo: 0 no, 1 un poco, 2 mucho
    int energy = 0;                         // 0 según la emoción, 1 baja, 2 media, 3 alta, 4 máxima
    // Swing de toda la variación: -1 = según el género; si no, índice en LiveTweaks::swingValues()
    // (0 = recto, 8 %, 16 %...). Sustituye al antiguo "Swing del kit" (percusión, opción B), que se migra al cargar.
    int swing = -1;
    int stepsPerBar = kCoarseStepsPerBar;   // rejilla elegida: la de edición y la del patrón base (kGridChoices)
    int gridCell() const { return kStepsPerBar / validStepsPerBar (stepsPerBar); }   // en pasos finos
    double bpm = 90.0;
    int bars = 2;
    // Parte de la canción (Arrange::Part): 0 = Groove (el loop de siempre), Intro, Build-up, Drop, Break, Outro, Tema entero.
    int part = 0;
    Theory::Key key;                        // La menor por defecto
    juce::String chordsText;                // vacío = automático
    int variations = 4;
    std::array<InstrumentConfig, kNumInstruments> instruments;
    std::array<PieceConfig, DrumMap::kNumPieces> pieces;   // percusión: un elemento = un instrumento

    bool percussionEnabled() const;
    int enabledPieceCount() const;
    // Nota con la que sale un elemento: la elegida, o C5 si va solo, o su nota GM si van varios.
    int outputNoteFor (int pieceIndex, bool alone) const;
    // Percusión lista para exportar. Un elemento: su .mid en C5. Varios: un .mid, cada uno en su nota.
    Track percussionForExport (const Track& drums, juce::String& fileSuffix, juce::String& label) const;

    SongSettings();
    juce::var toVar() const;
    void fromVar (const juce::var&);
    // Rango efectivo (con octava y registro) de un instrumento.
    std::pair<int, int> rangeFor (Instrument) const;
    // El synth hace de "pito" (newstyle): muy agudo y cromático a propósito, sin ajustar a la escala.
    bool synthIsPito() const;
};

juce::StringArray availableStyles();

// Swing: el propio del género (fracción de semicorchea) y las opciones fijas (las de LiveTweaks::swingValues()).
float genreSwing (const juce::String& style);
int swingChoices();
int nearestSwing (float amount);   // la opción fija más cercana

// Cómo suena cada género: guía a todos los instrumentos cuando su opción está en "Según género"
// y se le describe a la IA en la petición.
struct GenreProfile
{
    juce::String name;
    double bpm;
    bool minor;
    int bassMove;      // 0 raíces, 1 raíz y octava, 2 caminante, 3 contratiempo, 4 rodante 1/16, 5 808 largo,
                       // 6 rumble, 7 arpegio de acorde, 8 hipnótico, 9 reverse bass
    int bassLong;      // 0 cortas, 1 largas
    int chordRhythm;   // 0 sostenido, 1 staccato, 2 arpegiado
    int leadStyle;     // 0 melódico, 1 rítmico, 2 espaciado
    int pluckPattern;  // 0 arpegio, 1 rítmico
    int synthRole;     // 0 riff, 1 stab, 2 contramelodía
    juce::String hint; // descripción para la IA
    juce::String family;   // familia del desplegable ("Hardcore", "Techno"...)
    juce::String uses;     // pistas del género (ids de instrumento y de pieza); vacío = todas
};
const GenreProfile& genreFor (const juce::String& style);

// Géneros agrupados por familia, en el orden del desplegable.
std::vector<std::pair<juce::String, juce::StringArray>> styleFamilies();
// ¿Usa este género la pista? Libre o un género escrito a mano: todas.
bool genreUses (const juce::String& style, Instrument, int piece = -1);
// Enciende las pistas del género y apaga las que no usa. Devuelve cuántas quedan encendidas.
int applyGenreTracks (SongSettings&);

// Generador por reglas y azar (instantáneo, sin internet) y corrector de teoría.
namespace RuleGenerator
{
    Theory::Progression progressionFor (const SongSettings&, juce::Random&);
    float swingFor (const SongSettings&);

    // Pista lista en rejilla fina (con las opciones rítmicas aplicadas). drums, si se pasa, en rejilla fina.
    Track generateTrack (Instrument, const SongSettings&, const Theory::Progression&, const Track* drums, juce::Random&, int variation = 0);

    // Rejilla de semicorcheas (generadores e IA) <-> rejilla fina.
    Track toFine (const Track& coarse);
    Track toCoarse (const Track& fine);
    // Pasa una pista escrita con gridSteps pasos por compás a la rejilla fina, la ajusta a los pasos por compás
    // elegidos (SongSettings::stepsPerBar), la corrige y aplica las opciones rítmicas.
    void finish (Track& coarse, const SongSettings&, const Theory::Progression&, const Track* fineDrums, juce::Random&,
                 int gridSteps = kCoarseStepsPerBar);
    // Pone un golpe por compás en cada pieza de percusión elegida que haya quedado vacía.
    void fillEmptyPieces (Track&, const SongSettings&);
    // Lleva cada nota al paso más cercano de la rejilla (cell en pasos finos); quita las que se repiten.
    void snapToGrid (Track&, int cell);

    // Crea una variación completa. Los instrumentos bloqueados se copian de 'locked'.
    // Se aplican la descripción, la emoción y "Variar estilo" (Mood::resolve). moodOverride: con "Al azar",
    // la emoción que le toca a esta variación (vacío = la sortea su semilla).
    // character >= 0: carácter elegido para la tanda (Llena, Sobria, Síncopas...); -1 = el de su número, como antes.
    Variation generateVariation (const SongSettings&, int index, juce::Random&, const Variation* locked, const juce::String& moodOverride = {}, int character = -1);
    // Rehace solo una pista (o una pieza de percusión) de una variación del motor de reglas, con la misma
    // semilla: el resto queda igual. Si la pista está apagada, la quita. false si la variación no es de reglas.
    bool regenerateTrack (Variation&, const SongSettings&, Instrument, int piece = -1);
    // Tema entero: intro, build-up, drop, break, build-up, drop y outro con la misma semilla (misma tonalidad,
    // acordes y emoción), una detrás de otra. seed = 0: la sortea rng.
    Variation generateSong (const SongSettings&, int index, juce::Random&, const Variation* locked,
                            const juce::String& moodOverride = {}, juce::int64 seed = 0);

    bool isEnabled (const SongSettings&, Instrument);
    // Los elementos de percusión fijados conservan sus notas de la variación anterior.
    void applyLockedPieces (Track& drums, const SongSettings&, const Variation* locked);

    // Armonía de las pistas melódicas fijadas (que mandan siempre): tonalidad y un acorde por compás.
    struct LockedHarmony
    {
        bool found = false;
        Theory::Key key;
        juce::String chords;        // "Am C G E"
        int bars = 0;
        juce::StringArray from;     // pistas que la dan ("Lead")
        bool keptKey = false;       // la tonalidad elegida ya encajaba con sus notas
    };
    LockedHarmony harmonyFromLocked (const SongSettings&, const Variation& locked);
    // Las pistas fijadas de una variación (melódicas, con notas).
    std::vector<const Track*> lockedMelodic (const SongSettings&, const Variation&);
    // Que una pista no choque con las fijadas: las notas a semitono (o séptima mayor) de una nota fijada que suena
    // a la vez pasan a la nota del acorde más cercana que no choca; las melodías bajan algo de volumen donde suena
    // la frase fijada (le dejan hueco). Devuelve cuántas notas cambió.
    int avoidClashes (Track& fine, const std::vector<const Track*>& fixed, const Theory::Progression&, const SongSettings&);

    // Ajusta notas (de la IA o editadas) a la escala, al rango y a la rejilla.
    void correct (Track&, const SongSettings&, int totalSteps);
}
