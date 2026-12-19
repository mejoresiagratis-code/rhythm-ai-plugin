#pragma once
#include <map>
#include <set>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "Rhythm.h"

// Aspecto plano y ligero (botones sin bordes, interruptores, deslizadores finos).
class ModernLook : public juce::LookAndFeel_V4
{
public:
    ModernLook();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 8; }
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool over, bool down) override;
    void drawTabbedButtonBarBackground (juce::TabbedButtonBar&, juce::Graphics&) override {}
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int, int) override {}
    int getTabButtonBestWidth (juce::TabBarButton&, int) override { return 130; }
};

// "Más" de una pista, dentro de su panel: pestañas Ritmo, Expresión y Propio de la pista.
// Sin repetidos: lo que ya está arriba (voicing, rol, patrón del kick) o en otra opción (Forma del lead = Frase,
// Seguir kick + Evitar el kick = Relación con el kick) no sale dos veces. Los datos no cambian (MCP y presets igual).
class MoreOptionsPanel : public juce::Component
{
public:
    MoreOptionsPanel (RhythmAIProcessor&, Instrument, int pieceIndex, std::function<void()> onChange);
    void paint (juce::Graphics&) override;
    void resized() override;
    int idealHeight() const;
    void load();
    std::function<void()> onLayoutChange;

    static juce::String buttonText (const RhythmAIProcessor&, Instrument, int pieceIndex);
    static bool hasOptions (Instrument, int pieceIndex);   // el kit y el riser no tienen "Más"

private:
    struct Field
    {
        int tab;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ComboBox> box;
        std::function<int()> get;
        std::function<void (int)> set;
    };
    RhythmValues& rhythm();
    ExtraValues& extra();
    void addField (int tab, const juce::String& name, const juce::StringArray& values, const juce::String& help,
                   std::function<int()> get, std::function<void (int)> set);
    void setTab (int);
    int rowsOf (int tab) const;

    RhythmAIProcessor& proc;
    Instrument type;
    int piece;
    std::function<void()> changed;
    std::vector<Field> fields;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::TextButton reset;
    int tab = 0;
    static constexpr int columns = 4, tabsH = 30, rowH = 46;
};

// Ventana del botón "Tu melodía": cargar o grabar un MIDI propio y crear variaciones.
class MelodyPanel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    // audio: pasar un audio a MIDI (pregunta si es un instrumento o batería).
    struct Actions { std::function<void()> load, create, changed, chooseAudio; std::function<void (const juce::File&)> audio; };
    MelodyPanel (RhythmAIProcessor&, Actions);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh();
    RhythmAIProcessor& proc;
    Actions actions;
    std::vector<Instrument> asTypes;
    juce::Label title, summary, asL, buildL, keyL, help;
    juce::TextButton loadButton, recordButton, createButton, audioButton;
    juce::Label nudgeL;
    juce::TextButton nudgeButtons[4];   // −1/8, −1/16, +1/16, +1/8: mueve lo último pasado desde audio
    juce::ComboBox asBox, buildBox, keyBox;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
};

// Ventana "Pasar a MIDI": qué instrumento es, con qué alinearlo (tiempo 1), añadir o empezar de cero
// (avisando de lo que se pierde y ofreciendo guardar un preset antes).
class AudioImportPanel : public juce::Component
{
public:
    AudioImportPanel (RhythmAIProcessor&, const juce::File&, std::function<void (const RhythmAIProcessor::AudioImport&)> onConvert);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void update();
    void close();
    RhythmAIProcessor& proc;
    juce::File file;
    std::function<void (const RhythmAIProcessor::AudioImport&)> onConvert;
    std::vector<Instrument> types;
    juce::File reference;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label title, asL, alignL, modeL, alignInfo, warning, help;
    juce::ComboBox asBox, alignBox, modeBox;
    juce::ToggleButton saveToggle { U ("Guardar lo de ahora como preset antes") };
    juce::TextButton convertButton { U ("Pasar a MIDI") }, cancelButton { "Cancelar" };
};

// Pestaña "Claude" de Ajustes: conexión MCP integrada en el plugin, con tres comprobaciones reales
// (servidor activo, configurado en Claude Desktop y Claude conectado de verdad) y el nombre de la instancia.
class ClaudePanel : public juce::Component, private juce::Timer
{
public:
    explicit ClaudePanel (RhythmAIProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

    struct Result
    {
        bool ping = false;
        McpServer::ConfigCheck config;
        juce::Array<juce::var> instances;
    };

private:
    void timerCallback() override { runChecks(); }
    void runChecks();
    void apply (const Result&);
    RhythmAIProcessor& proc;
    struct Check { int state = 0; juce::String title; juce::Rectangle<int> dot; };   // 0 = comprobando, 1 = bien, 2 = falta
    std::array<Check, 3> checks;
    std::array<juce::Label, 3> details;
    juce::Label nameL, nameHint, instancesL, examples, codeL, report;
    juce::TextEditor nameEd, code;
    juce::TextButton recheck { "Comprobar ahora" }, install { "Conectar con Claude Desktop" }, copy { "Copiar" };
    std::shared_ptr<std::atomic<bool>> busy = std::make_shared<std::atomic<bool>> (false);
};

// Botón del sample de un instrumento o pieza: muestra el audio que se usa para escuchar.
// Botón "Sonido" de cada pista: con qué se escucha (interno, tu sample o un canal de FL por MIDI).
class SampleButton : public juce::TextButton
{
public:
    SampleButton (RhythmAIProcessor&, int slot, bool melodic, bool kit = false);
    void refresh();
    void loadFile (const juce::File&);
    void showMenu();

private:
    void chooseFile();
    void chooseVst();
    RhythmAIProcessor& proc;
    int slot;
    bool melodic, kit;
    std::unique_ptr<juce::FileChooser> chooser;
};

// Pasos para escuchar una pista con un canal de FL (p. ej. tu Serum en el canal "bass"), con nota de prueba.
class FlRoutePanel : public juce::Component
{
public:
    FlRoutePanel (RhythmAIProcessor&, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    static void launch (juce::Component& from, RhythmAIProcessor&, int slot);

private:
    RhythmAIProcessor& proc;
    int slot;
    juce::Label title, steps, result;
    juce::TextButton test { "Probar" }, heard { U ("Lo oigo") }, notHeard { U ("No suena") };
};

// Las filas aceptan audios arrastrados (browser de FL, Explorador) para escuchar con ellos.
struct SampleDropTarget : public juce::FileDragAndDropTarget
{
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    virtual SampleButton& sampleButton() = 0;
    virtual juce::Component& dropComponent() = 0;
    void paintDropHighlight (juce::Graphics&);
    bool dropHover = false;
};

// Opciones de un instrumento melódico (se ven en la barra de la pista elegida).
class InstrumentStrip : public juce::Component, public SampleDropTarget
{
public:
    InstrumentStrip (RhythmAIProcessor&, Instrument);
    void paintOverChildren (juce::Graphics& g) override { paintDropHighlight (g); }
    SampleButton& sampleButton() override { return sample; }
    juce::Component& dropComponent() override { return *this; }
    void resized() override;
    void refresh();
    void setMoreOpen (bool);
    std::function<void()> onChange, onMore;

private:
    void store();
    // Voicing (acordes) y Rol (synth) juntan la opción de arriba con su "extra" de Más: una sola lista.
    bool mergedA() const { return type == Instrument::Chords || type == Instrument::Synth; }
    int mergedAIndex() const;
    void setMergedA (int index);
    RhythmAIProcessor& proc;
    Instrument type;
    juce::ToggleButton toggle;   // su opción está ahora en Más > Propio
    juce::TextButton lock, more, mono { "Mono" };
    bool moreOpen = false;
    SampleButton sample;
    juce::Slider density;
    juce::ComboBox octave, optionA, optionB;
    juce::Label densityL, octaveL, optionAL, optionBL, sampleL, toggleL;
};

// Opciones de un elemento de percusión (kick, snare...): cada uno es un instrumento propio.
class PieceStrip : public juce::Component, public SampleDropTarget
{
public:
    PieceStrip (RhythmAIProcessor&, int pieceIndex);
    void paintOverChildren (juce::Graphics& g) override { paintDropHighlight (g); }
    SampleButton& sampleButton() override { return sample; }
    juce::Component& dropComponent() override { return *this; }
    void resized() override;
    void refresh();
    void setMoreOpen (bool);
    std::function<void()> onChange, onMore;

private:
    void store();
    bool isKick = false;     // Patrón del kick: une "Según género / Simple / Complejo" con el Patrón de Más
    bool moreOpen = false;
    RhythmAIProcessor& proc;
    int index;
    juce::TextButton lock, more;
    SampleButton sample;
    juce::Slider density;
    juce::ComboBox pattern, note;
    juce::Label densityL, patternL, noteL, sampleL;
    // Riser (grupo FX): en lugar de densidad, patrón y Más, sus dos opciones directamente.
    bool isRiser = false;
    juce::ComboBox lengthBox, endBox;
    juce::Label lengthL, endL;
};

// Opciones de todo el kit de percusión: densidad al momento y sonido.
class KitStrip : public juce::Component
{
public:
    explicit KitStrip (RhythmAIProcessor&);
    void resized() override;
    void refresh();

private:
    RhythmAIProcessor& proc;
    juce::Label densityL, hint;
    juce::Slider density;
    juce::Label soundL;
    SampleButton sound;
};

// Panel de opciones de una pista (como el panel de pista de Scaler o InstaComposer).
// Con el ojo se pueden apilar varios: cada uno con "× ocultar" y resaltado si es la pista activa.
class Inspector : public juce::Component
{
public:
    explicit Inspector (RhythmAIProcessor&);
    void show (Instrument, int piece);
    Instrument getType() const { return type; }
    int getPiece() const { return piece; }
    void refresh();
    void setFocused (bool);
    void setClosable (bool);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onChange, onClose, onFocus;
    std::function<void()> onLayoutChange;               // cambia su alto (Más abierto o cerrado, otra pestaña)
    int idealHeight() const;
    static constexpr int stripH = 62;

private:
    juce::Component* stripFor (Instrument, int piece);   // se crean al abrirlas por primera vez
    void toggleMore();
    void rebuildMore();
    void moreChanged();
    std::unique_ptr<MoreOptionsPanel> more;
    bool moreOpen = false;
    RhythmAIProcessor& proc;
    Instrument type = Instrument::Drums;
    int piece = -1;
    bool focused = false;
    KitStrip kit { proc };
    juce::OwnedArray<PieceStrip> pieces;
    juce::OwnedArray<InstrumentStrip> melodic;
    juce::Component* current = nullptr;
    juce::TextButton closeButton;
    static constexpr int titleW = 150;
};

// Lista de pistas (izquierda): interruptor por pista; al pulsar una se abre en la rejilla.
// Acepta audios arrastrados encima de una pista para escuchar con ellos.
class TrackList : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit TrackList (RhythmAIProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    void setSelected (Instrument, int piece);
    int idealHeight() const;
    std::function<void (Instrument, int)> onSelect;
    std::function<void()> onChange;
    std::function<void()> onLayoutChange;      // cambia la altura (pistas que se ocultan o se muestran)
    bool isTrackOn (Instrument, int piece) const;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragMove (const juce::StringArray&, int, int y) override { hoverRow = rowAt (y); repaint(); }
    void fileDragExit (const juce::StringArray&) override { hoverRow = -1; repaint(); }
    void filesDropped (const juce::StringArray&, int, int y) override;

private:
    struct Row { bool header = false; juce::String label; Instrument type = Instrument::Drums; int piece = -1; bool hasSwitch = true; };
    int rowAt (int y) const;
    int rowY (int index) const;
    juce::Rectangle<int> muteBounds (int index) const;   // "M": mute de la pista (solo para escuchar)
    int slotFor (const Row&) const;
    bool isEnabled (const Row&) const;
    bool usedByGenre (const Row&) const;
    void updateVisibility();
    RhythmAIProcessor& proc;
    std::vector<Row> rows;
    std::vector<bool> visible;                       // el género elegido solo enseña sus pistas
    bool showAll = false;
    int hiddenCount = 0;
    juce::TextButton showAllButton;
    juce::OwnedArray<juce::ToggleButton> switches;   // uno por fila (nullptr en cabeceras)
    Instrument selType = Instrument::Drums;
    int selPiece = -1, hoverRow = -1;
    static constexpr int rowH = 30, headerH = 28, buttonH = 30;
};

// Variaciones en tarjetas horizontales con una miniatura del ritmo.
class VariationCards : public juce::Component
{
public:
    explicit VariationCards (RhythmAIProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int idealWidth (int visibleWidth) const;
    std::function<void()> onPick;
    static constexpr int cardW = 168, gap = 8;

private:
    juce::Rectangle<int> cardBounds (int index) const;
    RhythmAIProcessor& proc;
};

// Variaciones debajo de la rejilla. Con la chincheta quedan fijas (siempre a la vista);
// sin fijar se pliegan en una barra fina que se abre con un clic y se cierra al elegir una.
class VariationsPanel : public juce::Component
{
public:
    explicit VariationsPanel (RhythmAIProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    int idealHeight() const;
    bool isPinned() const { return pinned; }
    std::function<void()> onLayoutChange;
    static constexpr int barH = 28, cardsH = 76;

private:
    void setOpen (bool);
    RhythmAIProcessor& proc;
    VariationCards cards { proc };
    juce::Viewport viewport;
    juce::TextButton pinButton;
    bool pinned = true, open = true;
};

// Vista de la pista elegida: rejilla de batería o mini piano roll, con zoom y desplazamiento como el piano roll de FL.
// "Todas" apila todas las pistas en el mismo tiempo para ver el arreglo (clic en una = abrirla).
class TrackView : public juce::Component, private juce::ScrollBar::Listener
{
public:
    explicit TrackView (RhythmAIProcessor& p);
    void setInstrument (Instrument t, int piece = -1);
    Instrument getInstrument() const { return type; }
    int getPiece() const { return pieceIndex; }      // pestaña de una pieza de percusión (-1 = todas)
    bool isAllMode() const { return allMode; }
    void setAllMode (bool);
    std::function<void (Instrument, int)> onOpenTrack;   // clic en una pista en la vista Todas
    std::function<void()> onFocus;                       // clic en esta rejilla: pasa a ser la pista activa
    std::function<void (bool)> onAllChanged;             // botón Todas
    std::function<void (double, double)> onHorizontal;   // zoom o desplazamiento en el tiempo (se copia a las demás)
    std::function<void()> onGridChanged;                 // pasos por compás cambiados (se copia a las demás)
    void syncGrid();                                     // pone el desplegable de pasos como en los ajustes
    void setHorizontal (double zoomX, double scrollX);
    void setToolsVisible (bool);                         // zoom y Todas solo en la primera rejilla
    void setFocused (bool);
    void notifyHorizontal();                             // avisa de su zoom en el tiempo
    // Ver de fondo: otras pistas en transparente detrás de la que se edita (solo para mirar).
    struct Ghost { Instrument type; int piece; };
    void setGhosts (std::vector<Ghost> g) { ghosts = std::move (g); repaint(); }

private:
    void ensureReadableRows (const std::vector<int>& rowList, const Track&);

public:

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;   // mover, alargar o estirar una nota
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;   // cursor según lo que hay debajo
    void mouseDoubleClick (const juce::MouseEvent&) override;   // en la regla: ver todo
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // Zoom (1 = todo el loop / todas las filas a la vista).
    void zoomBy (double factorX, double factorY, juce::Point<int> anchor);
    void fit();

private:
    enum class Drag { none, lengthen, resize, move };
    struct Hit { bool found = false; Note note; int row = -1; juce::Rectangle<float> rect; };
    struct Geo { juce::Rectangle<int> area; double colW = 1; float rowH = 1; float x0 = 0, y0 = 0; };
    struct Lane { Instrument type; int piece; juce::String label; float y = 0, h = 0; };
    struct Zoom { double x = 1, y = 1, scrollX = 0, scrollY = 0; bool autoY = false; };   // autoY: alto puesto solo para que se lea

    Geo geometry (int cols, int nrows) const;
    std::vector<Lane> lanes (const Variation&, const Geo&) const;
    void paintAll (juce::Graphics&, const Variation&);
    void paintRuler (juce::Graphics&, const Geo&, int cols);
    Hit noteAt (juce::Point<int>) const;
    double fineStepAt (int x) const;
    int rowAt (int y, int nrows) const;
    int currentCols() const;
    int currentRows() const;
    void clampScroll();
    void syncScrollBars();
    void scrollBarMoved (juce::ScrollBar*, double) override;
    Zoom& zoom();
    const Zoom& zoom() const;
    int zoomKey() const { return allMode ? 999 : (int) type * 100 + pieceIndex + 1; }
    bool focused = false, toolsVisible = true;

    Drag drag = Drag::none;
    bool moved = false;
    int newNoteStep = -1, newNotePitch = -1;   // nota que se está editando (posición actual)
    int origStep = 0, origRow = 0;
    juce::Point<int> downPos;
    double downFine = 0;
    int wheelStep = -1, wheelPitch = -1;
    juce::uint32 lastWheel = 0;
    std::vector<int> rows (const Variation&, const Track&) const;   // de arriba abajo
    juce::Rectangle<int> gridArea() const;
    static constexpr int labelWidth = 86, rulerH = 22, barSize = 10;
    RhythmAIProcessor& proc;
    Instrument type = Instrument::Drums;
    int pieceIndex = -1;
    bool allMode = false;
    std::map<int, Zoom> zooms;
    mutable int lastCols = -1;
    bool syncing = false;
    juce::ScrollBar hbar { false }, vbar { true };
    juce::TextButton allButton { "Todas" }, zoomOut { "-" }, zoomIn { "+" }, fitButton { "Ajustar" };
    juce::ComboBox gridBox;   // pasos por compás
    std::vector<Ghost> ghosts;
    void paintGhosts (juce::Graphics&, const Variation&, const Geo&, const std::vector<int>& rowList);
};

// "Ver de fondo": una etiqueta por pista activa; las encendidas se ven en transparente en la rejilla.
class GhostChips : public juce::Component
{
public:
    explicit GhostChips (RhythmAIProcessor& p) : proc (p) {}
    void setCurrent (Instrument, int piece);          // la pista que se edita no sale
    void refresh();                                   // pistas activas cambiadas
    std::vector<TrackView::Ghost> selected() const;
    std::function<void()> onChange;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Chip { Instrument type; int piece; juce::String label; juce::Rectangle<float> box; };
    void layout();
    static int key (Instrument t, int piece) { return (int) t * 100 + piece + 1; }
    RhythmAIProcessor& proc;
    Instrument curType = Instrument::Drums;
    int curPiece = -1;
    std::vector<Chip> chips;
    std::set<int> on;
};

// Zona desde la que se arrastra el .mid del instrumento visible al canal de FL.
class DragToDawArea : public juce::Component, public juce::SettableTooltipClient
{
public:
    using Current = std::function<std::pair<Instrument, int>()>;
    DragToDawArea (RhythmAIProcessor& p, Current c) : proc (p), current (std::move (c))
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setTooltip ("Arrastra este bloque a un canal del Channel Rack de FL Studio: las notas se abren en su piano roll.");
    }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }

private:
    RhythmAIProcessor& proc;
    Current current;
    bool dragging = false;
};

// Ventana de Ajustes: General, IA local, Novedades (changelog) y Acerca de.
class SettingsPanel : public juce::Component
{
public:
    struct Actions { std::function<void (float)> scale; std::function<void (bool)> tooltips; std::function<void()> guide, changed; };
    SettingsPanel (RhythmAIProcessor&, Actions);
    void paint (juce::Graphics&) override;
    void resized() override;
    static juce::String changelog();

private:
    void save();
    RhythmAIProcessor& proc;
    Actions actions;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    juce::Component general, ai, news, about;
    std::unique_ptr<ClaudePanel> claude;
    // General
    juce::Label followL, scaleL, tipsL, liveL;
    juce::ComboBox followBox, scaleBox;
    juce::ToggleButton tipsToggle { U ("Consejos al pasar el ratón") };
    juce::ToggleButton liveToggle { U ("Cambios en una pista al momento (sin pulsar Generar)") };
    juce::ToggleButton harmonyToggle { U ("Una pista fijada manda en la armonía (tonalidad, acordes y notas que no chocan)") };
    juce::TextButton guideButton { U ("Ver la guía otra vez") };
    // IA local
    juce::Label modelL, hostL, aiHelp;
    juce::TextEditor modelEd, hostEd;
    juce::TextButton saveAi { "Guardar" }, ollamaLink { "Descargar Ollama" };
    juce::Label descL, claudeCodeL;
    juce::ToggleButton claudeToggle { U ("Al generar con descripción, pedírsela también a Claude (si está conectado)") };
    juce::ToggleButton claudeCodeToggle { U ("Si Claude Code está instalado, que la atienda él solo (sin ventana)") };
    // Novedades
    juce::TextEditor newsText;
    // Acerca de
    juce::Label nameL, versionL, infoL;
    juce::TextButton releasesLink { "Ver versiones" }, manualLink { "Manual" }, copyInfo { U ("Copiar información") };
};

// Modo guía (botón "?"): oscurece el plugin y numera las zonas con el flujo en 4 pasos.
class GuideOverlay : public juce::Component
{
public:
    struct Step { juce::Rectangle<int> area; juce::String title, text; };
    GuideOverlay (std::vector<Step> s, std::function<void()> onClose);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> bubbleBounds() const;
    void go (int index);
    std::vector<Step> steps;
    std::function<void()> closed;
    int current = 0;
    juce::TextButton next { "Siguiente" }, skip { "Cerrar" };
};

// Lo que el plugin entiende de la descripción: etiquetas (clic en × para quitar una), sugerencias mientras
// escribes (clic para completar la palabra) y quién la interpreta (palabras clave, IA local, Claude).
// Parte de la canción: botones seguidos (Intro, Build-up, Drop, Break, Groove, Outro, Tema entero).
class PartSelector : public juce::Component, public juce::TooltipClient
{
public:
    PartSelector();
    int getPart() const { return part; }
    void setPart (int p);                          // sin avisar
    std::function<void (int part)> onChange;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    juce::String getTooltip() override;
    int idealWidth() const;

private:
    int segmentAt (juce::Point<int>) const;
    std::vector<juce::Rectangle<int>> segments() const;
    int part = 0, hover = -1;
};

class DescriptionChips : public juce::Component, public juce::TooltipClient
{
public:
    explicit DescriptionChips (RhythmAIProcessor& p) : proc (p) {}
    void update (const juce::String& text, bool ollama);
    void recheckClaude() { lastClaudeCheck = 0; }
    std::function<void (const juce::String& word)> onComplete;
    std::function<void()> onChanged;
    void paint (juce::Graphics&) override;
    void resized() override { layoutChips(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    juce::String getTooltip() override;

private:
    struct Chip { juce::String text, key, tip; bool active = true, suggestion = false; juce::Rectangle<float> box; };
    void layoutChips();
    int chipAt (juce::Point<float>) const;
    RhythmAIProcessor& proc;
    std::vector<Chip> chips;
    juce::String engines, currentText;
    int hover = -1, hidden = 0;
    bool ollamaOn = false, claudeOk = false;
    juce::uint32 lastClaudeCheck = 0;
};

// Estado de FL, Claude e IA local en la barra de arriba (Fase 2, #37): un punto de color y su nombre.
class StatusChips : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct Chip { juce::String name, detail; juce::Colour dot; };
    void setChips (std::vector<Chip> c);
    void paint (juce::Graphics&) override;
    static int idealWidth() { return 3 * 80; }
private:
    std::vector<Chip> chips;
};

class RhythmAIEditor : public juce::AudioProcessorEditor,
                       public juce::DragAndDropContainer,
                       public juce::FileDragAndDropTarget,
                       private juce::ChangeListener,
                       private juce::Timer
{
public:
    explicit RhythmAIEditor (RhythmAIProcessor&);
    ~RhythmAIEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { relayoutSoon(); }
    void parentHierarchyChanged() override { relayoutSoon(); }
    bool keyPressed (const juce::KeyPress&) override;   // Ctrl+Z deshace

    // Arrastrar un .mid propio a la ventana lo carga como "Tu melodía".
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { fileHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { fileHover = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void showMelodyPanel();
    void loadMelody();
    void chooseAudioForMidi();
    void askAudioKind (const juce::File&);   // ventana AudioImportPanel → proc.convertAudio
    bool fileHover = false;
    int seenSettingsVersion = 0;
    int seenViewRequest = 0;
    juce::String seenVariation;          // al cambiar de variación, si la pista a la vista no está, se abre una que sí
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void readGlobals();
    void loadGlobals();
    void refresh();
    void refreshLiveButtons();
    void showSettings();
    void showSeedMenu();       // semilla: copiar, fijar, repetir otra y "¿Por qué suena así?"
    void showExplain();
    void showFlProject();      // Proyecto FL (#28): lo que hay en FL, en solo lectura
    juce::Component::SafePointer<juce::DialogWindow> flWindow, sendWindow;
    void showSendToFl();       // Enviar a FL (#32): cada pista y pieza al canal del proyecto que elijas
    void showPatterns();       // Patrones por género (#29)
    juce::Component::SafePointer<juce::DialogWindow> patternsWindow;
    void showPresetMenu();
    void presetChosen (int result, const juce::Array<juce::File>& files);
    void loadPresetFile (const juce::File&);
    void loadFlp (const juce::File&);   // proyecto de FL: elegir pattern y canal → Tu melodía
    void saveAll();                     // menú: pistas separadas, multipista o las dos
    void saveAllAs (int choice);

    RhythmAIProcessor& proc;
    juce::SharedResourcePointer<ModernLook> look;

    // Pistas a la vista (ojo): un panel y una rejilla por cada una, en el orden de la lista.
    struct Shown { Instrument type; int piece; };
    std::vector<Shown> eyes;
    int focus = 0;                                   // la pista activa (barra de densidad, Solo y Arrastrar)
    juce::OwnedArray<Inspector> panels;
    juce::OwnedArray<TrackView> views;
    juce::Component panelHolder, viewHolder;
    juce::Viewport panelViewport, viewViewport;
    void selectTrack (Instrument, int piece);        // clic en el nombre: solo esa pista
    void toggleEye (Instrument, int piece);
    void rebuildStacks();
    void setFocus (int index);
    void pruneEyes();                                // las pistas apagadas pierden el ojo
    void refreshPanels();
    TrackView& view() { return *views[juce::jlimit (0, views.size() - 1, focus)]; }
    std::pair<Instrument, int> focusedTrack() const;
    int eyeIndex (Instrument, int piece) const;
    juce::Label status, versionLabel;
    StatusChips chips;
    void updateChips();
    int chipsTick = 0;
    double lastHostBpm = 0.0;
    void relayoutSoon();   // al volver a mostrar la ventana: recoloca y repinta (el primer dibujado salía estirado)
    juce::String fitKey;   // pantalla + escala para recordar el tamaño que cupo
    int fitTries = 0, fitTick = 0, relayoutTick = 0;
    bool fitting = false, grownBack = false;
    int fitSkip = 0;
    juce::Point<int> lastScreenPos;
    void fitToScreen();
    bool sizeReady = false;                 // hasta que la ventana está montada no se guarda su tamaño
    juce::Label styleL, bpmL, barsL, keyL, scaleL, chordsL, countL, descL;
    juce::ComboBox styleBox, barsBox, rootBox, scaleBox, countBox;
    juce::TextButton srcAiButton { "IA local" }, srcClaudeButton { "Claude" }, srcRulesButton { "Reglas" };   // fuentes de música (2.0.54)
    juce::Slider bpmSlider;
    juce::TextEditor chordsEditor, descriptionEditor;
    // Estilo: emoción (propias del género, "Al azar" o según género), variar estilo y energía.
    juce::Label moodL, varyL, energyL, partL;
    juce::ComboBox moodBox, varyBox, energyBox;
    PartSelector partSelector;
    juce::TextButton ideasButton { "Ideas" };
    DescriptionChips descChips { proc };
    void fillMoodBox (const juce::String& style, const juce::String& current);
    void showIdeasMenu();
    juce::TextButton generateButton { "Generar" }, settingsButton { "Ajustes" }, saveAllButton { "Guardar todo" },
                     playButton { "Escuchar" }, soloButton { "Solo" }, muteButton { "Mute" }, monoButton { "Mono" }, melodyButton, undoButton, seedButton, flButton { "Proyecto FL" }, sendFlButton { "Enviar a FL" }, patternsButton { "Patrones" }, newButton { "Nuevo" },
                     presetButton { "Presets" };

    juce::Label densityL, swingL;
    juce::OwnedArray<juce::TextButton> densityButtons;
    juce::ComboBox swingLiveBox;
    TrackList trackList { proc };
    GhostChips ghostChips { proc };
    void applyGhosts();
    juce::Viewport trackViewport;
    VariationsPanel variations { proc };
    DragToDawArea dragArea { proc, [this] { return focusedTrack(); } };
    std::unique_ptr<juce::TooltipWindow> tooltips;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> globalsArea, densityArea, sidebarArea;
    juce::Label helpBar;
    juce::TextButton helpButton { "?" };
    std::unique_ptr<GuideOverlay> guide;
    juce::Component* lastHelpComponent = nullptr;
    void showGuide();
    void updateHelpBar();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RhythmAIEditor)
};
