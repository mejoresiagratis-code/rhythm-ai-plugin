#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "Rhythm.h"

// Ventana del botón "Más": opciones rítmicas comunes + las propias del instrumento o elemento.
class MoreOptionsPanel : public juce::Component
{
public:
    MoreOptionsPanel (RhythmAIProcessor&, Instrument, int pieceIndex, std::function<void()> onChange);
    void paint (juce::Graphics&) override;
    void resized() override;

    // Abre la ventana apuntando al botón.
    static void launch (juce::Component& button, RhythmAIProcessor&, Instrument, int pieceIndex, std::function<void()> onChange);
    static juce::String buttonText (const RhythmAIProcessor&, Instrument, int pieceIndex);

private:
    RhythmValues& rhythm();
    ExtraValues& extra();
    void load();

    RhythmAIProcessor& proc;
    Instrument type;
    int piece;
    std::function<void()> changed;
    juce::Label title, rhythmHeader, extraHeader;
    juce::OwnedArray<juce::Label> rhythmLabels, extraLabels;
    juce::OwnedArray<juce::ComboBox> rhythmBoxes, extraBoxes;
    juce::TextButton reset;
    static constexpr int rowH = 26, labelW = 132, boxW = 190;
};

// Ventana del botón "Tu melodía": cargar o grabar un MIDI propio y crear variaciones.
class MelodyPanel : public juce::Component, private juce::Timer
{
public:
    struct Actions { std::function<void()> load, create, changed; };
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
    juce::TextButton loadButton, recordButton, createButton;
    juce::ComboBox asBox, buildBox, keyBox;
};

// Ventana del botón "Claude": conexión MCP integrada en el plugin.
class ClaudePanel : public juce::Component, private juce::Timer
{
public:
    explicit ClaudePanel (RhythmAIProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { status.setText (proc.mcpStatus(), juce::dontSendNotification); }
    RhythmAIProcessor& proc;
    juce::Label title, status, report, codeL, examples;
    juce::TextButton install, copy;
    juce::TextEditor code;
};

// Botón del sample de un instrumento o pieza: muestra el audio que se usa para escuchar.
class SampleButton : public juce::TextButton
{
public:
    SampleButton (RhythmAIProcessor&, int slot, bool melodic);
    void refresh();
    void loadFile (const juce::File&);
    void showMenu();

private:
    RhythmAIProcessor& proc;
    int slot;
    bool melodic;
    std::unique_ptr<juce::FileChooser> chooser;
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

// Fila de configuración de un instrumento.
class InstrumentStrip : public juce::Component, public SampleDropTarget
{
public:
    InstrumentStrip (RhythmAIProcessor&, Instrument);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics& g) override { paintDropHighlight (g); }
    SampleButton& sampleButton() override { return sample; }
    juce::Component& dropComponent() override { return *this; }
    void resized() override;
    void refresh();

private:
    void store();
    RhythmAIProcessor& proc;
    Instrument type;
    juce::ToggleButton enable, toggle;
    juce::TextButton lock, more;
    SampleButton sample;
    juce::Slider density;
    juce::ComboBox octave, optionA, optionB;
};

// Fila de un elemento de percusión (kick, snare...): cada uno es un instrumento propio.
class PieceStrip : public juce::Component, public SampleDropTarget
{
public:
    PieceStrip (RhythmAIProcessor&, int pieceIndex);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics& g) override { paintDropHighlight (g); }
    SampleButton& sampleButton() override { return sample; }
    juce::Component& dropComponent() override { return *this; }
    void resized() override;
    void refresh();

private:
    void store();
    RhythmAIProcessor& proc;
    int index;
    juce::ToggleButton enable;
    juce::TextButton lock, more;
    SampleButton sample;
    juce::Slider density;
    juce::ComboBox pattern, note;
};

// Panel izquierdo: instrumentos agrupados por tipo (Percusión y Melódicos).
class InstrumentPanel : public juce::Component
{
public:
    explicit InstrumentPanel (RhythmAIProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    int idealHeight() const;

private:
    RhythmAIProcessor& proc;
    juce::Label percHeader, melodicHeader, swingLabel;
    juce::ComboBox swingBox;
    juce::ToggleButton fillsToggle;
    juce::OwnedArray<PieceStrip> pieces;
    juce::OwnedArray<InstrumentStrip> melodic;
    static constexpr int headerH = 30, pieceH = 30, stripH = 58;
};

// Vista de la pista elegida: rejilla de batería o mini piano roll.
class TrackView : public juce::Component
{
public:
    explicit TrackView (RhythmAIProcessor& p) : proc (p) {}
    void setInstrument (Instrument t, int piece = -1) { type = t; pieceIndex = t == Instrument::Drums ? piece : -1; repaint(); }
    Instrument getInstrument() const { return type; }
    int getPiece() const { return pieceIndex; }      // pestaña de una pieza de percusión (-1 = todas)

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;   // mover, alargar o estirar una nota
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;   // cursor según lo que hay debajo
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;   // velocity

private:
    enum class Drag { none, lengthen, resize, move };
    struct Hit { bool found = false; Note note; int row = -1; juce::Rectangle<float> rect; };
    Hit hitTest (juce::Point<int>) const;
    double fineStepAt (int x) const;
    Drag drag = Drag::none;
    bool moved = false;
    int newNoteStep = -1, newNotePitch = -1;   // nota que se está editando (posición actual)
    int origStep = 0, origRow = 0;
    juce::Point<int> downPos;
    double downFine = 0;
    int wheelStep = -1, wheelPitch = -1;
    juce::uint32 lastWheel = 0;
    std::vector<int> rows (const Variation&, const Track&) const;   // de arriba abajo
    juce::Rectangle<int> gridArea() const { return getLocalBounds().withTrimmedLeft (labelWidth).reduced (2); }
    static constexpr int labelWidth = 86;
    RhythmAIProcessor& proc;
    Instrument type = Instrument::Drums;
    int pieceIndex = -1;
};

// Zona desde la que se arrastra el .mid del instrumento visible al canal de FL.
class DragToDawArea : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragToDawArea (RhythmAIProcessor& p, TrackView& v) : proc (p), view (v)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setTooltip ("Arrastra este bloque a un canal del Channel Rack de FL Studio: las notas se abren en su piano roll.");
    }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }

private:
    RhythmAIProcessor& proc;
    TrackView& view;
    bool dragging = false;
};

class RhythmAIEditor : public juce::AudioProcessorEditor,
                       public juce::DragAndDropContainer,
                       public juce::FileDragAndDropTarget,
                       private juce::ChangeListener,
                       private juce::ListBoxModel,
                       private juce::Timer
{
public:
    explicit RhythmAIEditor (RhythmAIProcessor&);
    ~RhythmAIEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;   // Ctrl+Z deshace

    // Arrastrar un .mid propio a la ventana lo carga como "Tu melodía".
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { fileHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { fileHover = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void showMelodyPanel();
    juce::TextButton claudeButton { "Claude" };
    void loadMelody();
    bool fileHover = false;
    int seenSettingsVersion = 0;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void readGlobals();
    void loadGlobals();
    void refresh();
    void rebuildTabs();
    void refreshLiveButtons();
    void showSettings();
    void saveAll();
    void showMidiChannels();

    RhythmAIProcessor& proc;

    juce::Label title, status, versionLabel;
    juce::Label styleL, bpmL, barsL, keyL, scaleL, chordsL, countL;
    juce::ComboBox styleBox, barsBox, rootBox, scaleBox, countBox, engineBox;
    juce::Slider bpmSlider;
    juce::TextEditor chordsEditor, descriptionEditor;
    juce::TextButton generateButton { "Generar" }, settingsButton { "Ajustes" }, saveAllButton { "Guardar todo" },
                     playButton { "Escuchar" }, soloButton { "Solo" }, melodyButton, undoButton;

    juce::ToggleButton soundToggle { "Sonido interno" };
    juce::ComboBox midiBox;
    juce::TextButton channelsButton { "Canales" };
    juce::Label densityL, swingL;
    juce::OwnedArray<juce::TextButton> densityButtons;
    juce::ComboBox swingLiveBox;
    InstrumentPanel panel { proc };
    juce::Viewport panelViewport;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::ListBox list { "Variaciones", this };
    TrackView view { proc };
    DragToDawArea dragArea { proc, view };
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RhythmAIEditor)
};
