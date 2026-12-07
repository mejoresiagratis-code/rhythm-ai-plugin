#include "PluginEditor.h"

namespace Palette
{
    const juce::Colour bg     { 0xff15161b };
    const juce::Colour panel  { 0xff1f2128 };
    const juce::Colour cell   { 0xff2b2e37 };
    const juce::Colour accent { 0xffff7a3d };
    const juce::Colour text   { 0xffe8e8ec };
    const juce::Colour dim    { 0xff8a8d99 };

    juce::Colour forInstrument (Instrument t)
    {
        static const juce::uint32 c[] = { 0xffff7a3d, 0xff4fb3ff, 0xffb48cff, 0xff6fdcc0, 0xffffd166, 0xffff5fa2, 0xff9be15d };
        return juce::Colour (c[(int) t]);
    }
}

static void styleLabel (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setColour (juce::Label::textColourId, Palette::dim);
    l.setFont (juce::FontOptions (12.0f));
}

// ============================================================================= Botón "Más"

MoreOptionsPanel::MoreOptionsPanel (RhythmAIProcessor& p, Instrument t, int pieceIndex, std::function<void()> onChange)
    : proc (p), type (t), piece (pieceIndex), changed (std::move (onChange))
{
    const juce::String name = piece >= 0 ? DrumMap::all()[(size_t) piece].label : infoFor (t).label;
    title.setText (name + U (": más opciones"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Palette::text);
    for (auto* l : { &rhythmHeader, &extraHeader })
    {
        l->setFont (juce::FontOptions (13.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, Palette::forInstrument (t));
        addAndMakeVisible (l);
    }
    rhythmHeader.setText (U ("RITMO"), juce::dontSendNotification);
    extraHeader.setText (U ("PROPIAS DE ") + name.toUpperCase(), juce::dontSendNotification);
    addAndMakeVisible (title);

    auto addRow = [this] (const RhythmOptions::Option& o, juce::OwnedArray<juce::Label>& labels, juce::OwnedArray<juce::ComboBox>& boxes,
                          std::function<void (int)> store)
    {
        auto* l = labels.add (new juce::Label());
        styleLabel (*l, o.name);
        l->setColour (juce::Label::textColourId, Palette::text);
        l->setTooltip (o.help);
        addAndMakeVisible (l);
        auto* b = boxes.add (new juce::ComboBox());
        b->addItemList (o.values, 1);
        b->setTooltip (o.help);
        b->onChange = [this, b, store] { store (juce::jmax (0, b->getSelectedItemIndex())); if (changed) changed(); };
        addAndMakeVisible (b);
    };

    auto& common = RhythmOptions::common();
    for (size_t i = 0; i < common.size(); ++i)
        addRow (common[i], rhythmLabels, rhythmBoxes, [this, i] (int v) { rhythm()[i] = v; });
    auto& extras = piece >= 0 ? RhythmOptions::extrasForPiece (piece) : RhythmOptions::extrasForInstrument (t);
    for (size_t i = 0; i < extras.size(); ++i)
        addRow (extras[i], extraLabels, extraBoxes, [this, i] (int v) { extra()[i] = v; });
    if (extras.empty())
    {
        extraHeader.setText (U ("Sin opciones propias: usa las de ritmo."), juce::dontSendNotification);
        extraHeader.setColour (juce::Label::textColourId, Palette::dim);
    }

    reset.setButtonText (U ("Todo a \"Según género\""));
    reset.onClick = [this]
    {
        rhythm().fill (0);
        extra().fill (0);
        load();
        if (changed) changed();
    };
    addAndMakeVisible (reset);
    load();

    const int rows = juce::jmax ((int) common.size(), (int) extras.size() + 2);
    setSize (2 * (labelW + boxW) + 40, 40 + rows * rowH + 40);
}

RhythmValues& MoreOptionsPanel::rhythm()
{
    return piece >= 0 ? proc.settings.pieces[(size_t) piece].rhythm : proc.settings.instruments[(size_t) type].rhythm;
}

ExtraValues& MoreOptionsPanel::extra()
{
    return piece >= 0 ? proc.settings.pieces[(size_t) piece].extra : proc.settings.instruments[(size_t) type].extra;
}

void MoreOptionsPanel::load()
{
    for (int i = 0; i < rhythmBoxes.size(); ++i) rhythmBoxes[i]->setSelectedItemIndex (rhythm()[(size_t) i], juce::dontSendNotification);
    for (int i = 0; i < extraBoxes.size(); ++i) extraBoxes[i]->setSelectedItemIndex (extra()[(size_t) i], juce::dontSendNotification);
}

void MoreOptionsPanel::paint (juce::Graphics& g) { g.fillAll (Palette::bg); }

void MoreOptionsPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto head = r.removeFromTop (26);
    reset.setBounds (head.removeFromRight (190).reduced (0, 1));
    title.setBounds (head);
    r.removeFromTop (6);
    auto left = r.removeFromLeft (labelW + boxW);
    r.removeFromLeft (16);
    auto right = r;

    rhythmHeader.setBounds (left.removeFromTop (rowH));
    for (int i = 0; i < rhythmBoxes.size(); ++i)
    {
        auto row = left.removeFromTop (rowH).reduced (0, 2);
        rhythmLabels[i]->setBounds (row.removeFromLeft (labelW));
        rhythmBoxes[i]->setBounds (row);
    }
    extraHeader.setBounds (right.removeFromTop (rowH));
    for (int i = 0; i < extraBoxes.size(); ++i)
    {
        auto row = right.removeFromTop (rowH).reduced (0, 2);
        extraLabels[i]->setBounds (row.removeFromLeft (labelW));
        extraBoxes[i]->setBounds (row);
    }
}

void MoreOptionsPanel::launch (juce::Component& button, RhythmAIProcessor& proc, Instrument t, int pieceIndex, std::function<void()> onChange)
{
    auto* editor = button.findParentComponentOfClass<juce::AudioProcessorEditor>();
    auto content = std::make_unique<MoreOptionsPanel> (proc, t, pieceIndex, std::move (onChange));
    if (editor != nullptr)
        juce::CallOutBox::launchAsynchronously (std::move (content), editor->getLocalArea (&button, button.getLocalBounds()), editor);
    else
        juce::CallOutBox::launchAsynchronously (std::move (content), button.getScreenBounds(), nullptr);
}

juce::String MoreOptionsPanel::buttonText (const RhythmAIProcessor& proc, Instrument t, int pieceIndex)
{
    const bool custom = pieceIndex >= 0 ? RhythmOptions::isCustomised (proc.settings.pieces[(size_t) pieceIndex].rhythm, proc.settings.pieces[(size_t) pieceIndex].extra)
                                        : RhythmOptions::isCustomised (proc.settings.instruments[(size_t) t].rhythm, proc.settings.instruments[(size_t) t].extra);
    return custom ? U ("Más •") : U ("Más");
}

// ============================================================================= Samples

SampleButton::SampleButton (RhythmAIProcessor& p, int s, bool m) : proc (p), slot (s), melodic (m)
{
    onClick = [this] { showMenu(); };
    refresh();
}

void SampleButton::refresh()
{
    auto sm = proc.sampleIn (slot);
    setButtonText (sm != nullptr ? sm->name : juce::String ("Sample"));
    setColour (juce::TextButton::buttonColourId, sm != nullptr ? Palette::accent.withAlpha (0.45f) : Palette::cell);
    setColour (juce::TextButton::textColourOffId, sm != nullptr ? Palette::text : Palette::dim);
    setTooltip (sm != nullptr ? U ("Se escucha con ") + sm->path + (melodic ? U ("\nNota raíz: ") + juce::MidiMessage::getMidiNoteName (proc.getSampleRoot (slot), true, true, 5) : juce::String())
                              : U ("Arrastra aquí un audio (del browser de FL o del Explorador) para escuchar con tu sonido, o haz clic para buscarlo."));
}

void SampleButton::loadFile (const juce::File& f)
{
    proc.loadSample (slot, f);
    refresh();
}

void SampleButton::showMenu()
{
    juce::PopupMenu m;
    m.addItem (1, U ("Cargar sample..."));
    const bool has = proc.sampleIn (slot) != nullptr;
    m.addItem (2, U ("Quitar (vuelve el sonido interno)"), has);
    if (melodic)
    {
        juce::PopupMenu roots;
        for (int n = 24; n <= 96; ++n)
            roots.addItem (1000 + n, juce::MidiMessage::getMidiNoteName (n, true, true, 5) + (n == 60 ? U (" (por defecto)") : juce::String()),
                           true, proc.getSampleRoot (slot) == n);
        m.addSubMenu (U ("Nota raíz (la nota en la que suena tal cual)"), roots);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<SampleButton> (this)] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto* b = safe.getComponent();
        if (r == 1)
        {
            b->chooser = std::make_unique<juce::FileChooser> (U ("Elige un audio"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            b->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe] (const juce::FileChooser& fc)
                {
                    if (safe != nullptr && fc.getResult().existsAsFile()) safe->loadFile (fc.getResult());
                });
        }
        else if (r == 2) { b->proc.clearSample (b->slot); b->refresh(); }
        else if (r >= 1000) { b->proc.setSampleRoot (b->slot, r - 1000); b->refresh(); }
    });
}

bool SampleDropTarget::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (Samples::isAudioFile (f)) return true;
    return false;
}

void SampleDropTarget::fileDragEnter (const juce::StringArray&, int, int) { dropHover = true; dropComponent().repaint(); }
void SampleDropTarget::fileDragExit (const juce::StringArray&) { dropHover = false; dropComponent().repaint(); }

void SampleDropTarget::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    dropComponent().repaint();
    for (auto& f : files)
        if (Samples::isAudioFile (f)) { sampleButton().loadFile (juce::File (f)); return; }
}

void SampleDropTarget::paintDropHighlight (juce::Graphics& g)
{
    if (! dropHover) return;
    auto r = dropComponent().getLocalBounds().toFloat();
    g.setColour (Palette::accent.withAlpha (0.25f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Palette::accent);
    g.drawRoundedRectangle (r.reduced (1.0f), 5.0f, 2.0f);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (U ("Suelta para escuchar con este audio"), r.toNearestInt(), juce::Justification::centred);
}

// ============================================================================= InstrumentStrip

InstrumentStrip::InstrumentStrip (RhythmAIProcessor& p, Instrument t) : proc (p), type (t), sample (p, Samples::slotForInstrument (t), true)
{
    auto& info = infoFor (t);
    enable.setButtonText (info.label);
    enable.setColour (juce::ToggleButton::textColourId, Palette::text);
    enable.setColour (juce::ToggleButton::tickColourId, Palette::forInstrument (t));
    toggle.setButtonText (info.toggleName);
    toggle.setColour (juce::ToggleButton::textColourId, Palette::dim);

    lock.setButtonText ("Fijar");
    lock.setClickingTogglesState (true);
    lock.setTooltip (U ("Fijado: al regenerar se conserva este instrumento de la variación elegida."));
    lock.setColour (juce::TextButton::buttonOnColourId, Palette::accent);

    density.setSliderStyle (juce::Slider::LinearHorizontal);
    density.setRange (0.0, 100.0, 1.0);
    density.setTextValueSuffix ("%");
    density.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
    density.setTooltip ("Densidad de notas");
    density.setColour (juce::Slider::thumbColourId, Palette::forInstrument (t));

    for (int o = -2; o <= 2; ++o) octave.addItem ("Oct " + juce::String (o > 0 ? "+" : "") + juce::String (o), o + 3);
    octave.setTooltip ("Octava");
    optionA.addItemList (info.optionA, 1);
    optionA.setTooltip (info.optionAName);
    optionB.addItemList (info.optionB, 1);
    optionB.setTooltip (info.optionBName);
    if (t == Instrument::Drums) octave.setEnabled (false);

    more.setTooltip (U ("Figuras, tresillos, agrupaciones (galope, 3+3+2, clave...), redobles, acentos y opciones propias."));
    more.onClick = [this] { MoreOptionsPanel::launch (more, proc, type, -1, [this] { refresh(); }); };

    for (auto* c : std::initializer_list<juce::Component*> { &enable, &toggle, &lock, &more, &sample, &density, &octave, &optionA, &optionB })
        addAndMakeVisible (c);

    enable.onClick = toggle.onClick = lock.onClick = [this] { store(); };
    density.onValueChange = [this] { store(); };
    octave.onChange = optionA.onChange = optionB.onChange = [this] { store(); };
    refresh();
}

void InstrumentStrip::refresh()
{
    sample.refresh();
    auto& c = proc.settings.instruments[(size_t) type];
    enable.setToggleState (c.enabled, juce::dontSendNotification);
    toggle.setToggleState (c.toggle, juce::dontSendNotification);
    lock.setToggleState (c.locked, juce::dontSendNotification);
    density.setValue (c.density * 100.0, juce::dontSendNotification);
    octave.setSelectedId (c.octave + 3, juce::dontSendNotification);
    optionA.setSelectedItemIndex (c.optionA, juce::dontSendNotification);
    optionB.setSelectedItemIndex (c.optionB, juce::dontSendNotification);
    more.setButtonText (MoreOptionsPanel::buttonText (proc, type, -1));
    for (auto* comp : std::initializer_list<juce::Component*> { &toggle, &lock, &more, &density, &optionA, &optionB })
        comp->setAlpha (c.enabled ? 1.0f : 0.4f);
    repaint();
}

void InstrumentStrip::store()
{
    auto& c = proc.settings.instruments[(size_t) type];
    c.enabled = enable.getToggleState();
    c.toggle = toggle.getToggleState();
    c.locked = lock.getToggleState();
    c.density = (float) density.getValue() / 100.0f;
    c.octave = octave.getSelectedId() - 3;
    c.optionA = juce::jmax (0, optionA.getSelectedItemIndex());
    c.optionB = juce::jmax (0, optionB.getSelectedItemIndex());
    refresh();
}

void InstrumentStrip::paint (juce::Graphics& g)
{
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    g.setColour (Palette::forInstrument (type).withAlpha (proc.settings.instruments[(size_t) type].enabled ? 1.0f : 0.25f));
    g.fillRoundedRectangle (getLocalBounds().removeFromLeft (4).toFloat(), 2.0f);
}

void InstrumentStrip::resized()
{
    auto r = getLocalBounds().reduced (8, 4).withTrimmedLeft (2);
    auto top = r.removeFromTop (24);
    enable.setBounds (top.removeFromLeft (100));
    lock.setBounds (top.removeFromRight (52).reduced (0, 2));
    top.removeFromRight (4);
    more.setBounds (top.removeFromRight (52).reduced (0, 2));
    top.removeFromRight (4);
    sample.setBounds (top.removeFromRight (86).reduced (0, 2));
    top.removeFromRight (6);
    density.setBounds (top);
    r.removeFromTop (2);
    auto bottom = r.removeFromTop (22);
    octave.setBounds (bottom.removeFromLeft (70));
    bottom.removeFromLeft (4);
    const int w = (bottom.getWidth() - 130) / 2;
    optionA.setBounds (bottom.removeFromLeft (w));
    bottom.removeFromLeft (4);
    optionB.setBounds (bottom.removeFromLeft (w));
    bottom.removeFromLeft (6);
    toggle.setBounds (bottom);
}

// ============================================================================= PieceStrip

PieceStrip::PieceStrip (RhythmAIProcessor& p, int i) : proc (p), index (i), sample (p, Samples::slotForPiece (i), false)
{
    auto& piece = DrumMap::all()[(size_t) i];
    enable.setButtonText (piece.label);
    enable.setColour (juce::ToggleButton::textColourId, Palette::text);
    enable.setColour (juce::ToggleButton::tickColourId, Palette::forInstrument (Instrument::Drums));

    lock.setButtonText ("Fijar");
    lock.setClickingTogglesState (true);
    lock.setTooltip (U ("Fijado: al regenerar se conserva este elemento."));
    lock.setColour (juce::TextButton::buttonOnColourId, Palette::accent);

    density.setSliderStyle (juce::Slider::LinearHorizontal);
    density.setRange (0.0, 100.0, 1.0);
    density.setTextValueSuffix ("%");
    density.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    density.setPopupDisplayEnabled (true, true, nullptr);
    density.setTooltip ("Densidad");
    density.setColour (juce::Slider::thumbColourId, Palette::forInstrument (Instrument::Drums));

    pattern.addItemList ({ U ("Género"), "Simple", "Complejo" }, 1);
    pattern.setTooltip (U ("Patrón"));

    // Nota de salida. Auto: C5 si este elemento va solo; si van varios, cada uno en su nota (mapa GM).
    note.addItem ("Auto", 1);
    for (int n = 24; n <= 96; ++n) note.addItem (juce::MidiMessage::getMidiNoteName (n, true, true, 5), n + 2);
    note.setTooltip (U ("Nota en la que se escribe. Auto: C5 (tono original del sample en FL) si va solo; "
                        "si eliges varios elementos, salen juntos en un .mid y cada uno en una nota distinta."));

    more.setTooltip (U ("Figuras, tresillos, agrupaciones (galope, 3+3+2, clave...), redobles, acentos y opciones propias."));
    more.onClick = [this] { MoreOptionsPanel::launch (more, proc, Instrument::Drums, index, [this] { refresh(); }); };

    for (auto* c : std::initializer_list<juce::Component*> { &enable, &lock, &more, &sample, &density, &pattern, &note })
        addAndMakeVisible (c);

    enable.onClick = lock.onClick = [this] { store(); };
    density.onValueChange = [this] { store(); };
    pattern.onChange = note.onChange = [this] { store(); };
    refresh();
}

void PieceStrip::refresh()
{
    sample.refresh();
    auto& c = proc.settings.pieces[(size_t) index];
    enable.setToggleState (c.enabled, juce::dontSendNotification);
    lock.setToggleState (c.locked, juce::dontSendNotification);
    density.setValue (c.density * 100.0, juce::dontSendNotification);
    pattern.setSelectedItemIndex (c.pattern, juce::dontSendNotification);
    note.setSelectedId (c.note < 0 ? 1 : c.note + 2, juce::dontSendNotification);
    more.setButtonText (MoreOptionsPanel::buttonText (proc, Instrument::Drums, index));
    for (auto* comp : std::initializer_list<juce::Component*> { &lock, &more, &density, &pattern, &note })
        comp->setAlpha (c.enabled ? 1.0f : 0.4f);
    repaint();
}

void PieceStrip::store()
{
    auto& c = proc.settings.pieces[(size_t) index];
    c.enabled = enable.getToggleState();
    c.locked = lock.getToggleState();
    c.density = (float) density.getValue() / 100.0f;
    c.pattern = juce::jmax (0, pattern.getSelectedItemIndex());
    c.note = note.getSelectedId() <= 1 ? -1 : note.getSelectedId() - 2;
    proc.settingsChanged();
    refresh();
}

void PieceStrip::paint (juce::Graphics& g)
{
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
}

void PieceStrip::resized()
{
    auto r = getLocalBounds().reduced (6, 3);
    enable.setBounds (r.removeFromLeft (84));
    lock.setBounds (r.removeFromRight (44).reduced (0, 1));
    r.removeFromRight (3);
    more.setBounds (r.removeFromRight (44).reduced (0, 1));
    r.removeFromRight (4);
    note.setBounds (r.removeFromRight (70));
    r.removeFromRight (4);
    pattern.setBounds (r.removeFromRight (84));
    r.removeFromRight (4);
    sample.setBounds (r.removeFromRight (60).reduced (0, 1));
    r.removeFromRight (4);
    density.setBounds (r);
}

// ============================================================================= InstrumentPanel

InstrumentPanel::InstrumentPanel (RhythmAIProcessor& p) : proc (p)
{
    for (auto* l : { &percHeader, &melodicHeader })
    {
        l->setFont (juce::FontOptions (13.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, Palette::text);
        addAndMakeVisible (l);
    }
    percHeader.setText (U ("PERCUSIÓN"), juce::dontSendNotification);
    melodicHeader.setText (U ("MELÓDICOS"), juce::dontSendNotification);

    styleLabel (swingLabel, "Swing");
    addAndMakeVisible (swingLabel);
    swingBox.addItemList (infoFor (Instrument::Drums).optionB, 1);
    swingBox.onChange = [this] { proc.settings.instruments[(size_t) Instrument::Drums].optionB = juce::jmax (0, swingBox.getSelectedItemIndex()); };
    addAndMakeVisible (swingBox);
    fillsToggle.setButtonText ("Redobles");
    fillsToggle.setColour (juce::ToggleButton::textColourId, Palette::dim);
    fillsToggle.onClick = [this] { proc.settings.instruments[(size_t) Instrument::Drums].toggle = fillsToggle.getToggleState(); };
    addAndMakeVisible (fillsToggle);

    for (int i = 0; i < DrumMap::kNumPieces; ++i) addAndMakeVisible (pieces.add (new PieceStrip (proc, i)));
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums)
            addAndMakeVisible (melodic.add (new InstrumentStrip (proc, info.type)));
    refresh();
}

void InstrumentPanel::refresh()
{
    auto& d = proc.settings.instruments[(size_t) Instrument::Drums];
    swingBox.setSelectedItemIndex (d.optionB, juce::dontSendNotification);
    fillsToggle.setToggleState (d.toggle, juce::dontSendNotification);
    for (auto* p : pieces) p->refresh();
    for (auto* m : melodic) m->refresh();
}

int InstrumentPanel::idealHeight() const
{
    return 2 * headerH + DrumMap::kNumPieces * pieceH + (kNumInstruments - 1) * stripH + 12;
}

void InstrumentPanel::paint (juce::Graphics& g)
{
    g.setColour (Palette::forInstrument (Instrument::Drums));
    g.fillRect (0, 6, 3, headerH - 12);
}

void InstrumentPanel::resized()
{
    auto r = getLocalBounds();
    auto h = r.removeFromTop (headerH).reduced (0, 4);
    percHeader.setBounds (h.removeFromLeft (110).withTrimmedLeft (8));
    fillsToggle.setBounds (h.removeFromRight (100));
    swingBox.setBounds (h.removeFromRight (100));
    swingLabel.setBounds (h.removeFromRight (48));
    for (auto* p : pieces) { p->setBounds (r.removeFromTop (pieceH).withTrimmedBottom (3)); }

    r.removeFromTop (6);
    melodicHeader.setBounds (r.removeFromTop (headerH).reduced (0, 4).withTrimmedLeft (8));
    for (auto* m : melodic) { m->setBounds (r.removeFromTop (stripH).withTrimmedBottom (4)); }
}

// ============================================================================= TrackView

std::vector<int> TrackView::rows (const Variation&, const Track& t) const
{
    std::vector<int> r;
    if (t.type == Instrument::Drums && pieceIndex >= 0)
    {
        r.push_back (DrumMap::all()[(size_t) pieceIndex].note);
        return r;
    }
    if (t.type == Instrument::Drums)
    {
        for (size_t i = 0; i < DrumMap::all().size(); ++i)
        {
            auto& p = DrumMap::all()[i];
            if (proc.settings.pieces[i].enabled
                || std::any_of (t.notes.begin(), t.notes.end(), [&] (const Note& n) { return n.pitch == p.note; }))
                r.push_back (p.note);
        }
        if (r.empty()) r.push_back (36);
        return r;
    }
    // Rango fijo (el del instrumento más las notas que haya) para que las filas no se muevan al editar.
    const auto range = proc.settings.rangeFor (t.type);
    int lo = range.first, hi = range.second;
    for (auto& n : t.notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    lo = juce::jmax (0, lo - 1); hi = juce::jmin (127, hi + 1);
    for (int p = hi; p >= lo; --p) r.push_back (p);
    return r;
}

void TrackView::paint (juce::Graphics& g)
{
    g.fillAll (Palette::panel);
    auto* v = proc.getSelected();
    const Track* t = v != nullptr ? v->find (type) : nullptr;
    if (t == nullptr)
    {
        g.setColour (Palette::dim);
        g.drawText ("Sin pista para este instrumento", getLocalBounds(), juce::Justification::centred);
        return;
    }

    auto area = gridArea();
    auto rowList = rows (*v, *t);
    const int cols = v->totalSteps();
    const float rowH = area.getHeight() / (float) rowList.size();
    const float colW = area.getWidth() / (float) cols;
    const auto colour = Palette::forInstrument (type);
    const double playhead = proc.playheadStep.load();
    const bool drums = type == Instrument::Drums;

    for (size_t r = 0; r < rowList.size(); ++r)
    {
        const int pitch = rowList[r];
        const float y = area.getY() + r * rowH;
        const bool black = juce::MidiMessage::isMidiNoteBlack (pitch);

        g.setColour (drums || ! black ? Palette::cell : Palette::cell.darker (0.25f));
        g.fillRect (juce::Rectangle<float> ((float) area.getX(), y, (float) area.getWidth(), rowH - 1));


        if (drums || rowH >= 9 || pitch % 12 == 0)
        {
            g.setColour (Palette::text);
            g.setFont (juce::FontOptions (juce::jlimit (9.0f, 12.0f, rowH - 2)));
            auto label = drums ? DrumMap::labelForNote (pitch) : juce::MidiMessage::getMidiNoteName (pitch, true, true, 5);   // como FL: C5 = 60
            g.drawText (label, 4, (int) y, labelWidth - 8, (int) rowH, juce::Justification::centredLeft);
        }
    }

    // Líneas de tiempo y compás.
    for (int c = 0; c <= cols; c += kSixteenth)
    {
        const bool bar = c % kStepsPerBar == 0, beat = c % kStepsPerBeat == 0;
        g.setColour (bar ? Palette::dim : beat ? Palette::bg.withAlpha (0.7f) : Palette::bg.withAlpha (0.25f));
        const float x = area.getX() + c * colW;
        g.drawLine (x, (float) area.getY(), x, (float) area.getBottom(), bar ? 1.5f : 1.0f);
    }

    if (playhead >= 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (juce::Rectangle<float> (area.getX() + (float) (std::floor (playhead / kSixteenth) * kSixteenth) * colW, (float) area.getY(), colW * kSixteenth, (float) area.getHeight()));
    }

    const auto shown = t->withoutOverlaps();
    for (auto& n : shown.notes)
    {
        auto it = std::find (rowList.begin(), rowList.end(), n.pitch);
        if (it == rowList.end()) continue;
        const float y = area.getY() + (float) std::distance (rowList.begin(), it) * rowH;
        juce::Rectangle<float> rect (area.getX() + n.step * colW + 1, y + 1, juce::jmax (3.0f, n.length * colW - 2), rowH - 3);
        g.setColour (colour.withAlpha (0.35f + 0.65f * n.velocity / 127.0f));
        g.fillRoundedRectangle (rect, 2.0f);
    }
}

double TrackView::fineStepAt (int x) const
{
    auto* v = proc.getSelected();
    if (v == nullptr) return 0;
    auto area = gridArea();
    return (x - area.getX()) / (area.getWidth() / (double) v->totalSteps());
}

TrackView::Hit TrackView::hitTest (juce::Point<int> pos) const
{
    Hit h;
    auto* v = proc.getSelected();
    const Track* t = v != nullptr ? v->find (type) : nullptr;
    auto area = gridArea();
    if (t == nullptr || ! area.contains (pos)) return h;
    auto rowList = rows (*v, *t);
    const float rowH = area.getHeight() / (float) rowList.size();
    const float colW = area.getWidth() / (float) v->totalSteps();
    const int row = (int) ((pos.y - area.getY()) / rowH);
    if (! juce::isPositiveAndBelow (row, (int) rowList.size())) return h;
    h.row = row;
    const auto shown = t->withoutOverlaps();
    for (auto& n : shown.notes)
    {
        if (n.pitch != rowList[(size_t) row]) continue;
        juce::Rectangle<float> rect (area.getX() + n.step * colW + 1, area.getY() + row * rowH + 1, juce::jmax (3.0f, n.length * colW - 2), rowH - 3);
        if (rect.expanded (2.0f, 0.0f).contains (pos.toFloat()))
        {
            h.found = true;
            h.note = n;
            h.rect = rect;
        }
    }
    return h;
}

void TrackView::mouseMove (const juce::MouseEvent& e)
{
    auto h = hitTest (e.getPosition());
    const bool stretchable = type != Instrument::Drums || h.note.pitch == DrumMap::kRiserNote;
    if (! h.found) setMouseCursor (juce::MouseCursor::NormalCursor);
    else if (stretchable && e.x >= h.rect.getRight() - 6) setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void TrackView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    moved = false;
    newNoteStep = -1;
    auto* v = proc.getSelected();
    const Track* t = v != nullptr ? v->find (type) : nullptr;
    if (t == nullptr) return;

    auto area = gridArea();
    if (! area.contains (e.getPosition())) return;
    auto rowList = rows (*v, *t);
    downPos = e.getPosition();
    downFine = fineStepAt (e.x);

    // Sobre una nota ya puesta: borde derecho = cambiar duración; resto = mover (o borrar si se suelta sin mover).
    auto h = hitTest (e.getPosition());
    if (h.found)
    {
        newNoteStep = h.note.step;
        newNotePitch = h.note.pitch;
        origStep = h.note.step;
        origRow = h.row;
        const bool stretchable = type != Instrument::Drums || h.note.pitch == DrumMap::kRiserNote;
        if (stretchable && e.x >= h.rect.getRight() - 6)
        {
            proc.beginEdit();
            drag = Drag::resize;
        }
        else
        {
            drag = Drag::move;
        }
        return;
    }

    const int row = (int) ((e.y - area.getY()) / (area.getHeight() / (float) rowList.size()));
    const int col = (int) downFine / kSixteenth * kSixteenth;   // a semicorcheas
    if (! juce::isPositiveAndBelow (row, (int) rowList.size())) return;

    // Casilla vacía: añade una nota (clic derecho = suave). Arrastrando hacia la derecha se alarga.
    const int pitch = rowList[(size_t) row];
    if (proc.toggleNote (type, col, kSixteenth, pitch, e.mods.isPopupMenu() ? 50 : 100)
        && (type != Instrument::Drums || pitch == DrumMap::kRiserNote))
    {
        newNoteStep = col;
        newNotePitch = pitch;
        drag = Drag::lengthen;
    }
    repaint();
}

void TrackView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || newNoteStep < 0) return;
    auto* v = proc.getSelected();
    const Track* t = v != nullptr ? v->find (type) : nullptr;
    if (t == nullptr) return;
    auto area = gridArea();
    const double fine = fineStepAt (e.x);

    if (drag == Drag::lengthen)
    {
        const int col = (int) fine / kSixteenth * kSixteenth;
        proc.setNoteLength (type, newNoteStep, newNotePitch, juce::jmax (kSixteenth, col - newNoteStep + kSixteenth));
    }
    else if (drag == Drag::resize)
    {
        // El final se ajusta a semicorcheas (Alt: paso fino) y nunca baja de una fusa.
        int end = e.mods.isAltDown() ? (int) std::round (fine) : (int) std::round (fine / kSixteenth) * kSixteenth;
        proc.setNoteLength (type, newNoteStep, newNotePitch, juce::jmax (kSixteenth / 2, end - newNoteStep));
    }
    else if (drag == Drag::move)
    {
        if (! moved && e.getPosition().getDistanceFrom (downPos) < 4) return;
        if (! moved)
        {
            proc.beginEdit();
            moved = true;
        }
        // Se mueve por semicorcheas desde su sitio (conserva tresillos); Alt = paso fino.
        const double delta = fine - downFine;
        const int shift = e.mods.isAltDown() ? (int) std::round (delta) : (int) std::round (delta / kSixteenth) * kSixteenth;
        auto rowList = rows (*v, *t);
        const float rowH = area.getHeight() / (float) rowList.size();
        const int row = juce::jlimit (0, (int) rowList.size() - 1, (int) ((e.y - area.getY()) / rowH));
        const int targetStep = juce::jlimit (0, v->totalSteps() - 1, origStep + shift);
        const int targetPitch = rowList[(size_t) row];
        if ((targetStep != newNoteStep || targetPitch != newNotePitch)
            && proc.moveNote (type, newNoteStep, newNotePitch, targetStep, targetPitch))
        {
            newNoteStep = targetStep;
            newNotePitch = targetPitch;
        }
    }
    repaint();
}

void TrackView::mouseUp (const juce::MouseEvent&)
{
    // Clic sobre una nota sin moverla: se borra.
    if (drag == Drag::move && ! moved && newNoteStep >= 0)
    {
        proc.beginEdit();
        proc.deleteNote (type, newNoteStep, newNotePitch);
        repaint();
    }
    drag = Drag::none;
    moved = false;
    newNoteStep = -1;
}

void TrackView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    auto h = hitTest (e.getPosition());
    if (! h.found || w.deltaY == 0.0f)
    {
        Component::mouseWheelMove (e, w);
        return;
    }
    // Rueda sobre una nota: más o menos fuerte. Varios giros seguidos cuentan como una sola edición para Deshacer.
    const auto now = juce::Time::getMillisecondCounter();
    if (h.note.step != wheelStep || h.note.pitch != wheelPitch || now - lastWheel > 1000)
        proc.beginEdit();
    lastWheel = now;
    wheelStep = h.note.step;
    wheelPitch = h.note.pitch;
    proc.setNoteVelocity (type, h.note.step, h.note.pitch, h.note.velocity + (w.deltaY > 0 ? 8 : -8));
    repaint();
}

// ============================================================================= DragToDawArea

void DragToDawArea::paint (juce::Graphics& g)
{
    auto colour = Palette::forInstrument (view.getInstrument());
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool empty = proc.getSelected() == nullptr;
    if (empty) colour = Palette::dim;
    g.setColour (colour.withAlpha (dragging ? 0.4f : 0.18f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colour);
    g.drawRoundedRectangle (r, 6.0f, 1.5f);
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    const juce::String what = proc.dragLabel (view.getInstrument(), view.getPiece());
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x87\xa9  Arrastra ")) + what + " a FL",
                getLocalBounds(), juce::Justification::centred);
}

void DragToDawArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    auto file = proc.exportTrackToTemp (view.getInstrument(), view.getPiece());
    if (! file.existsAsFile()) return;

    dragging = true;
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
        [safe = juce::Component::SafePointer<DragToDawArea> (this)]
        {
            if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
        });
}

// ============================================================================= Editor

RhythmAIEditor::RhythmAIEditor (RhythmAIProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    title.setText ("RHYTHM AI", juce::dontSendNotification);
    versionLabel.setText (juce::String ("v") + JucePlugin_VersionString, juce::dontSendNotification);
    versionLabel.setColour (juce::Label::textColourId, Palette::dim);
    versionLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (versionLabel);
    title.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Palette::accent);

    styleLabel (styleL, U ("Género"));
    styleLabel (bpmL, "Tempo");
    styleLabel (barsL, "Compases");
    styleLabel (keyL, U ("Tónica"));
    styleLabel (scaleL, "Escala");
    styleLabel (chordsL, U ("Acordes (vacío = automático)"));
    styleLabel (countL, "Variaciones");
    styleLabel (status, {});

    styleBox.addItemList (availableStyles(), 1);
    styleBox.setEditableText (true);
    styleBox.setTooltip (U ("Elige el género o escribe el tuyo. Guía a todos los instrumentos (los que estén en \"Según género\") y a la IA."));
    barsBox.addItemList ({ "1", "2", "4", "8" }, 1);
    rootBox.addItemList (Theory::rootNames(), 1);
    scaleBox.addItemList (Theory::scaleNames(), 1);
    countBox.addItemList ({ "1", "2", "3", "4", "5", "6", "8" }, 1);
    engineBox.addItem ("IA local (Ollama)", 1);
    engineBox.addItem (U ("Reglas (instantáneo)"), 2);
    engineBox.setSelectedId (1, juce::dontSendNotification);
    engineBox.setTooltip (U ("IA local: gratis, en tu PC, necesita Ollama. Reglas: instantáneo y sin instalar nada."));

    bpmSlider.setSliderStyle (juce::Slider::IncDecButtons);
    bpmSlider.setRange (50.0, 300.0, 1.0);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 22);
    chordsEditor.setTextToShowWhenEmpty ("Am F C G", Palette::dim);
    descriptionEditor.setTextToShowWhenEmpty (U ("Describe lo que buscas (opcional): \"oscuro, bajo con mucho groove, lead nostálgico\""), Palette::dim);
    for (auto* ed : { &chordsEditor, &descriptionEditor }) ed->setColour (juce::TextEditor::backgroundColourId, Palette::panel);

    panelViewport.setViewedComponent (&panel, false);
    panelViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (panelViewport);

    // Al elegir un género se proponen su tempo y su escala típicos (se pueden cambiar).
    styleBox.onChange = [this]
    {
        if (styleBox.getSelectedItemIndex() < 0) return;     // texto libre: no toca nada
        auto& g = genreFor (styleBox.getText());
        bpmSlider.setValue (g.bpm, juce::dontSendNotification);
        scaleBox.setSelectedItemIndex (g.minor ? 1 : 0, juce::dontSendNotification);
        if (RhythmOptions::isGabber (styleBox.getText()))
        {
            // En gabber el kick hace de bajo: bajo y pad empiezan apagados (se pueden volver a activar).
            proc.settings.instruments[(size_t) Instrument::Bass].enabled = false;
            proc.settings.instruments[(size_t) Instrument::Pad].enabled = false;
            panel.refresh();
            proc.statusText = U ("Gabber 90s: bajo y pad apagados porque el kick hace de bajo. Puedes activarlos.");
            status.setText (proc.statusText, juce::dontSendNotification);
        }
    };

    for (auto* c : std::initializer_list<juce::Component*> {
             &title, &status, &styleL, &bpmL, &barsL, &keyL, &scaleL, &chordsL, &countL, &styleBox, &barsBox, &rootBox,
             &scaleBox, &countBox, &engineBox, &bpmSlider, &chordsEditor, &descriptionEditor, &generateButton,
             &settingsButton, &saveAllButton, &playButton, &soloButton, &soundToggle, &midiBox, &channelsButton, &densityL, &swingL, &list, &view, &dragArea })
        addAndMakeVisible (c);

    generateButton.setColour (juce::TextButton::buttonColourId, Palette::accent);
    generateButton.onClick = [this]
    {
        if (proc.isGenerating()) { proc.cancelGeneration(); return; }
        readGlobals();
        proc.generate (engineBox.getSelectedId() == 1);
        refresh();
    };
    settingsButton.onClick = [this] { showSettings(); };
    melodyButton.setButtonText (U ("Tu melodía"));
    melodyButton.setTooltip (U ("Carga o graba tu propia melodía MIDI y crea variaciones: humanizada, corregida, segunda voz, pad, final, troceada, build + drop."));
    melodyButton.setColour (juce::TextButton::buttonColourId, Palette::forInstrument (Instrument::Lead).withAlpha (0.55f));
    melodyButton.onClick = [this] { showMelodyPanel(); };
    addAndMakeVisible (melodyButton);
    claudeButton.setTooltip (U ("Conecta Rhythm AI con Claude para pedirle ritmos, builds y variaciones desde el chat."));
    claudeButton.onClick = [this]
    {
        juce::CallOutBox::launchAsynchronously (std::make_unique<ClaudePanel> (proc), claudeButton.getBounds(), this);
    };
    addAndMakeVisible (claudeButton);
    saveAllButton.onClick = [this] { saveAll(); };
    saveAllButton.setTooltip (U ("Guarda un .mid por instrumento de la variación elegida en una carpeta."));

    playButton.setClickingTogglesState (true);
    playButton.setTooltip (U ("Reproduce aunque FL esté parado. Con FL en marcha se sincroniza solo."));
    playButton.onClick = [this] { proc.internalPlay = playButton.getToggleState(); };
    undoButton.setButtonText ("Deshacer");
    undoButton.setTooltip (U ("Deshace la última nota que añadiste o borraste a mano (Ctrl+Z)."));
    undoButton.onClick = [this] { proc.undo(); };
    addAndMakeVisible (undoButton);
    soloButton.setClickingTogglesState (true);
    soloButton.setTooltip ("Escuchar solo el instrumento visible.");
    soloButton.onClick = [this]
    {
        proc.soloInstrument = soloButton.getToggleState() ? (int) view.getInstrument() : -1;
        proc.soloPiece = view.getPiece();
    };

    soundToggle.setToggleState (proc.previewSound, juce::dontSendNotification);
    soundToggle.onClick = [this] { proc.previewSound = soundToggle.getToggleState(); };

    midiBox.addItemList (RhythmAIProcessor::midiOutModeNames(), 1);
    midiBox.setSelectedItemIndex (proc.midiOutMode.load(), juce::dontSendNotification);
    midiBox.onChange = [this] { proc.midiOutMode = juce::jmax (0, midiBox.getSelectedItemIndex()); };
    channelsButton.setTooltip (U ("Elige por qué canal MIDI sale cada instrumento en el modo \"por instrumento\"."));
    channelsButton.onClick = [this] { showMidiChannels(); };
    midiBox.setTooltip (U ("Para escuchar con otro canal de FL (Serum 2, Sylenth1...): elige aquí el instrumento; sale por el canal MIDI 1 "
                           "y deja de sonar dentro. En FL: engranaje de Rhythm AI > Output port = 1; en el otro canal, Input port = 1. "
                           "\"Por instrumento\" envía cada uno por su canal MIDI (botón Canales)."));

    // Ajustes en vivo: cambian la variación elegida al momento, sin regenerar.
    styleLabel (densityL, U ("Densidad (pestaña)"));
    styleLabel (swingL, "Swing en vivo");
    const auto& dl = LiveTweaks::densityLabels();
    for (int i = 0; i < dl.size(); ++i)
    {
        auto* b = densityButtons.add (new juce::TextButton (dl[i]));
        b->setRadioGroupId (2001);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, Palette::accent.withAlpha (0.6f));
        b->setTooltip (U ("Quita o añade notas al instrumento de la pestaña, al momento. \"Original\" lo deja como se generó."));
        b->onClick = [this, i]
        {
            if (! densityButtons[i]->getToggleState()) return;
            if (view.getPiece() >= 0) proc.setLivePieceDensity (view.getPiece(), i - 2);
            else proc.setLiveDensity (view.getInstrument(), i - 2);
        };
        addAndMakeVisible (b);
    }
    swingLiveBox.addItemList (LiveTweaks::swingLabels(), 1);
    swingLiveBox.setTooltip (U ("Swing de toda la variación, al momento. \"Original\" usa el que se generó."));
    swingLiveBox.onChange = [this] { proc.setLiveSwing (juce::jmax (0, swingLiveBox.getSelectedItemIndex()) - 1); };
    addAndMakeVisible (swingLiveBox);

    list.setRowHeight (40);
    list.setColour (juce::ListBox::backgroundColourId, Palette::panel);

    loadGlobals();
    proc.addChangeListener (this);
    refresh();

    setResizable (true, true);
    setResizeLimits (1140, 640, 1900, 1200);
    setSize (1320, 720);
    startTimerHz (30);
}

RhythmAIEditor::~RhythmAIEditor() { proc.removeChangeListener (this); }

void RhythmAIEditor::readGlobals()
{
    auto& s = proc.settings;
    s.style = styleBox.getText().isNotEmpty() ? styleBox.getText() : "Libre";
    s.description = descriptionEditor.getText().trim();
    s.bpm = bpmSlider.getValue();
    s.bars = barsBox.getText().getIntValue();
    s.key.root = juce::jmax (0, rootBox.getSelectedItemIndex());
    s.key.scale = juce::jmax (0, scaleBox.getSelectedItemIndex());
    s.chordsText = chordsEditor.getText().trim();
    s.variations = countBox.getText().getIntValue();

    if (s.chordsText.isNotEmpty() && Theory::parse (s.chordsText, s.bars).empty())
    {
        proc.statusText = "No entiendo los acordes \"" + s.chordsText + U ("\". Se usará una progresión automática.");
        s.chordsText = {};
    }
}

void RhythmAIEditor::loadGlobals()
{
    auto& s = proc.settings;
    styleBox.setText (s.style, juce::dontSendNotification);
    descriptionEditor.setText (s.description, false);
    bpmSlider.setValue (s.bpm, juce::dontSendNotification);
    barsBox.setText (juce::String (s.bars), juce::dontSendNotification);
    rootBox.setSelectedItemIndex (s.key.root, juce::dontSendNotification);
    scaleBox.setSelectedItemIndex (s.key.scale, juce::dontSendNotification);
    chordsEditor.setText (s.chordsText, false);
    countBox.setText (juce::String (s.variations), juce::dontSendNotification);
    panel.refresh();
}

void RhythmAIEditor::rebuildTabs()
{
    tabs.clear();
    auto* v = proc.getSelected();
    if (v == nullptr) return;

    bool currentPresent = v->find (view.getInstrument()) != nullptr;
    if (! currentPresent && ! v->tracks.empty()) view.setInstrument (v->tracks.front().type);

    auto addTab = [this] (const juce::String& label, Instrument type, int piece, bool fromAI, bool small)
    {
        auto* b = tabs.add (new juce::TextButton (label));
        b->setRadioGroupId (1001);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, Palette::forInstrument (type).withAlpha (small ? 0.5f : 0.7f));
        if (small) b->setColour (juce::TextButton::buttonColourId, Palette::cell.darker (0.2f));
        b->setToggleState (type == view.getInstrument() && piece == view.getPiece(), juce::dontSendNotification);
        b->setTooltip (piece >= 0 ? U ("Solo esta pieza: se ve, se escucha con Solo y se arrastra a FL sola, en su nota (C5 por defecto).")
                                  : fromAI ? U ("Escrito por la IA y corregido por el motor de teoría") : juce::String ("Generado con reglas"));
        b->getProperties().set ("small", small);
        b->onClick = [this, type, piece]
        {
            view.setInstrument (type, piece);
            proc.viewedInstrument = (int) type;
            proc.viewedPiece = piece;
            refreshLiveButtons();
            if (soloButton.getToggleState()) { proc.soloInstrument = (int) type; proc.soloPiece = piece; }
            dragArea.repaint();
        };
        addAndMakeVisible (b);
    };

    for (auto& t : v->tracks)
    {
        addTab (infoFor (t.type).label, t.type, -1, t.fromAI, false);
        if (t.type != Instrument::Drums) continue;
        // Una pestaña por pieza que suena (Kick, Snare, Clap...), para aislarla.
        int present = 0;
        for (int p = 0; p < DrumMap::kNumPieces; ++p) present += RhythmAIProcessor::pieceOnly (t, p).notes.empty() ? 0 : 1;
        if (present < 2) continue;
        for (int p = 0; p < DrumMap::kNumPieces; ++p)
            if (! RhythmAIProcessor::pieceOnly (t, p).notes.empty())
                addTab (DrumMap::all()[(size_t) p].label, Instrument::Drums, p, t.fromAI, true);
    }
    // Si la pieza vista ya no está, se vuelve a la percusión completa.
    bool found = false;
    for (auto* b : tabs) found |= b->getToggleState();
    if (! found && ! tabs.isEmpty())
    {
        view.setInstrument (view.getInstrument(), -1);
        proc.viewedPiece = -1;
        for (auto* b : tabs) if (b->getButtonText() == infoFor (view.getInstrument()).label) b->setToggleState (true, juce::dontSendNotification);
    }
    resized();
}

void RhythmAIEditor::refresh()
{
    list.updateContent();
    list.selectRow (proc.getSelectedIndex(), true, true);
    status.setText (proc.statusText, juce::dontSendNotification);
    generateButton.setButtonText (proc.isGenerating() ? "Cancelar" : "Generar");
    rebuildTabs();
    proc.viewedInstrument = (int) view.getInstrument();
    proc.viewedPiece = view.getPiece();
    refreshLiveButtons();
    view.repaint();
    list.repaint();
    dragArea.repaint();
}

void RhythmAIEditor::refreshLiveButtons()
{
    densityL.setText (view.getPiece() >= 0 ? U ("Densidad (") + DrumMap::all()[(size_t) view.getPiece()].label + ")" : U ("Densidad (pestaña)"), juce::dontSendNotification);
    undoButton.setEnabled (proc.canUndo());
    const bool has = proc.getSelected() != nullptr;
    const int d = (view.getPiece() >= 0 ? proc.getLivePieceDensity (view.getPiece()) : proc.getLiveDensity (view.getInstrument())) + 2;
    for (int i = 0; i < densityButtons.size(); ++i)
    {
        densityButtons[i]->setToggleState (i == d, juce::dontSendNotification);
        densityButtons[i]->setEnabled (has);
    }
    swingLiveBox.setSelectedItemIndex (proc.getLiveSwing() + 1, juce::dontSendNotification);
    swingLiveBox.setEnabled (has);
}

void RhythmAIEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (const int v = proc.settingsVersion.load(); v != seenSettingsVersion)
    {
        seenSettingsVersion = v;   // Claude cambió los ajustes: se muestran
        loadGlobals();
    }
    refresh();
}

void RhythmAIEditor::timerCallback()
{
    if (auto b = proc.hostBpm.load(); b > 0.0 && std::abs (b - bpmSlider.getValue()) > 0.5)
        bpmSlider.setValue (juce::jlimit (50.0, 300.0, b), juce::dontSendNotification);
    generateButton.setButtonText (proc.isGenerating() ? "Cancelar" : "Generar");
    melodyButton.setButtonText (proc.isRecording() ? U ("● Grabando (") + juce::String (proc.recordedNoteCount()) + ")" : U ("Tu melodía"));
    undoButton.setEnabled (proc.canUndo());
    view.repaint();
}

int RhythmAIEditor::getNumRows() { return (int) proc.getVariations().size(); }

void RhythmAIEditor::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    auto& vars = proc.getVariations();
    if (! juce::isPositiveAndBelow (row, (int) vars.size())) return;
    auto& v = vars[(size_t) row];

    g.fillAll (selected ? Palette::accent.withAlpha (0.25f) : Palette::panel);
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String (row + 1) + ". " + v.name, 8, 3, width - 16, 17, juce::Justification::centredLeft, true);
    g.setColour (Palette::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (v.description, 8, 20, width - 16, height - 21, juce::Justification::topLeft, true);
}

void RhythmAIEditor::selectedRowsChanged (int lastRowSelected)
{
    if (lastRowSelected >= 0 && lastRowSelected != proc.getSelectedIndex())
        proc.select (lastRowSelected);
}

void RhythmAIEditor::showSettings()
{
    auto* w = new juce::AlertWindow ("Ajustes de la IA local",
        "1. Instala Ollama desde ollama.com (gratis).\n"
        "2. En una terminal: ollama pull " + OllamaGenerator::defaultModel() + U ("\n"
        "Con 16 GB de RAM va bien un modelo de 3-4 mil millones de parámetros."),
        juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("model", proc.getOllamaModel(), "Modelo:");
    w->addTextEditor ("host", proc.getOllamaHost(), U ("Dirección de Ollama:"));
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result != 1) return;
        proc.setOllamaModel (w->getTextEditorContents ("model"));
        proc.setOllamaHost (w->getTextEditorContents ("host"));
        proc.statusText = "Ajustes guardados. Modelo: " + proc.getOllamaModel();
        refresh();
    }), true);
}

void RhythmAIEditor::showMidiChannels()
{
    auto* w = new juce::AlertWindow (U ("Canal MIDI de cada instrumento"),
        U ("En FL, pon el mismo Output port en Rhythm AI y el mismo Input port en cada plugin que deba sonar.\n"
           "Después, en cada plugin, elige que escuche solo su canal MIDI (si el plugin lo permite)."),
        juce::MessageBoxIconType::NoIcon, this);
    juce::StringArray options { "No sale" };
    for (int ch = 1; ch <= 16; ++ch) options.add ("Canal " + juce::String (ch));
    for (auto& info : allInstruments())
    {
        w->addComboBox (info.id, options, info.label);
        if (auto* box = w->getComboBoxComponent (info.id))
            box->setSelectedItemIndex (proc.midiChannelFor[(size_t) info.type].load(), juce::dontSendNotification);
    }
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result != 1) return;
        for (auto& info : allInstruments())
            if (auto* box = w->getComboBoxComponent (info.id))
                proc.midiChannelFor[(size_t) info.type] = juce::jmax (0, box->getSelectedItemIndex());
        proc.midiOutMode = RhythmAIProcessor::MidiAll;
        midiBox.setSelectedItemIndex (RhythmAIProcessor::MidiAll, juce::dontSendNotification);
    }), true);
}

void RhythmAIEditor::saveAll()
{
    if (proc.getSelected() == nullptr) return;
    chooser = std::make_unique<juce::FileChooser> ("Carpeta donde guardar los .mid",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [this] (const juce::FileChooser& fc)
        {
            auto folder = fc.getResult();
            if (folder == juce::File()) return;
            auto dir = proc.exportAll (folder);
            proc.statusText = dir.isDirectory() ? "Guardado en " + dir.getFullPathName() : "No se pudo guardar.";
            if (dir.isDirectory()) dir.revealToUser();
            refresh();
        });
}

void RhythmAIEditor::paint (juce::Graphics& g) { g.fillAll (Palette::bg); }

bool RhythmAIEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.undo(); return true; }
    return false;
}

void RhythmAIEditor::resized()
{
    auto r = getLocalBounds().reduced (12);

    auto top = r.removeFromTop (28);
    title.setBounds (top.removeFromLeft (130));
    versionLabel.setBounds (top.removeFromLeft (80));
    settingsButton.setBounds (top.removeFromRight (80));
    top.removeFromRight (8);
    engineBox.setBounds (top.removeFromRight (180));
    top.removeFromRight (8);
    melodyButton.setBounds (top.removeFromRight (120));
    top.removeFromRight (8);
    claudeButton.setBounds (top.removeFromRight (80));
    r.removeFromTop (6);

    auto controls = r.removeFromTop (42);
    auto column = [&] (juce::Label& l, juce::Component& c, int w)
    {
        auto col = controls.removeFromLeft (w);
        l.setBounds (col.removeFromTop (16));
        c.setBounds (col.removeFromTop (24));
        controls.removeFromLeft (8);
    };
    column (styleL, styleBox, 150);
    column (bpmL, bpmSlider, 100);
    column (barsL, barsBox, 70);
    column (keyL, rootBox, 75);
    column (scaleL, scaleBox, 140);
    column (countL, countBox, 80);
    column (chordsL, chordsEditor, juce::jmax (120, controls.getWidth()));
    r.removeFromTop (6);

    auto descRow = r.removeFromTop (28);
    generateButton.setBounds (descRow.removeFromRight (130));
    descRow.removeFromRight (8);
    descriptionEditor.setBounds (descRow);
    r.removeFromTop (8);

    status.setBounds (r.removeFromBottom (20));
    r.removeFromBottom (4);

    // Columna izquierda: instrumentos.
    auto left = r.removeFromLeft (490);
    panelViewport.setBounds (left);
    panel.setSize (left.getWidth() - (panel.idealHeight() > left.getHeight() ? panelViewport.getScrollBarThickness() : 0), panel.idealHeight());
    r.removeFromLeft (10);

    // Derecha: variaciones, pestañas, vista y arrastre.
    list.setBounds (r.removeFromTop (juce::jmin (170, r.getHeight() / 4)));
    r.removeFromTop (8);

    auto bottom = r.removeFromBottom (46);
    dragArea.setBounds (bottom.removeFromRight (210));
    bottom.removeFromRight (8);
    playButton.setBounds (bottom.removeFromLeft (85).reduced (0, 8));
    bottom.removeFromLeft (6);
    saveAllButton.setBounds (bottom.removeFromLeft (100).reduced (0, 8));
    bottom.removeFromLeft (6);
    soundToggle.setBounds (bottom.removeFromLeft (118));
    midiBox.setBounds (bottom.removeFromLeft (juce::jmin (180, bottom.getWidth())).reduced (0, 10));
    bottom.removeFromLeft (4);
    channelsButton.setBounds (bottom.removeFromLeft (juce::jmin (70, bottom.getWidth())).reduced (0, 10));
    r.removeFromBottom (8);

    auto tabRow = r.removeFromTop (26);
    soloButton.setBounds (tabRow.removeFromRight (56));
    tabRow.removeFromRight (4);
    undoButton.setBounds (tabRow.removeFromRight (80));
    tabRow.removeFromRight (8);
    {
        // Pestañas: las de pieza son más estrechas; si no caben, se encogen todas.
        int wanted = 0;
        for (auto* b : tabs) wanted += ((bool) b->getProperties()["small"] ? 62 : 80) + 3;
        const float scale = wanted > tabRow.getWidth() ? tabRow.getWidth() / (float) wanted : 1.0f;
        for (auto* b : tabs)
        {
            b->setBounds (tabRow.removeFromLeft ((int) (((bool) b->getProperties()["small"] ? 62 : 80) * scale)));
            tabRow.removeFromLeft (juce::jmax (1, (int) (3 * scale)));
        }
    }
    r.removeFromTop (4);

    auto liveRow = r.removeFromTop (24);
    densityL.setBounds (liveRow.removeFromLeft (104));
    for (auto* b : densityButtons) { b->setBounds (liveRow.removeFromLeft (70)); liveRow.removeFromLeft (2); }
    liveRow.removeFromLeft (12);
    swingL.setBounds (liveRow.removeFromLeft (84));
    swingLiveBox.setBounds (liveRow.removeFromLeft (juce::jmin (110, liveRow.getWidth())));
    r.removeFromTop (4);
    view.setBounds (r);
}

// ----------------------------------------------------------------------------- Tu melodía

MelodyPanel::MelodyPanel (RhythmAIProcessor& p, Actions a) : proc (p), actions (std::move (a))
{
    title.setText (U ("Tu melodía"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Palette::text);
    summary.setColour (juce::Label::textColourId, Palette::text);
    summary.setJustificationType (juce::Justification::topLeft);
    summary.setFont (juce::FontOptions (13.0f));
    styleLabel (asL, "Es un");
    styleLabel (buildL, "Build");
    styleLabel (keyL, "Tonalidad");
    help.setText (U ("También puedes arrastrar un .mid a cualquier parte de la ventana. Para grabar: en FL manda el MIDI a "
                     "Rhythm AI (o toca con su canal seleccionado), pulsa Grabar y dale al play; al parar FL se crean las variaciones."),
                  juce::dontSendNotification);
    help.setColour (juce::Label::textColourId, Palette::dim);
    help.setFont (juce::FontOptions (12.0f));
    help.setJustificationType (juce::Justification::topLeft);

    loadButton.setButtonText (U ("Cargar .mid..."));
    loadButton.onClick = [this] { if (actions.load) actions.load(); };
    recordButton.onClick = [this]
    {
        if (proc.isRecording()) proc.stopRecording(); else proc.startRecording();
        refresh();
    };
    createButton.setButtonText ("Crear variaciones");
    createButton.setColour (juce::TextButton::buttonColourId, Palette::accent);
    createButton.onClick = [this] { if (actions.create) actions.create(); refresh(); };

    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums) { asTypes.push_back (info.type); asBox.addItem (info.label, (int) asTypes.size()); }
    asBox.setTooltip (U ("En qué pista va tu melodía. Si es un pad, el acompañamiento se hace con acordes."));
    asBox.onChange = [this]
    {
        const int i = asBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow (i, (int) asTypes.size())) proc.melodyOptions.as = asTypes[(size_t) i];
        if (actions.changed) actions.changed();
    };
    buildBox.addItemList ({ U ("8 compases + drop"), U ("16 compases + drop") }, 1);
    buildBox.onChange = [this] { proc.melodyOptions.buildBars = buildBox.getSelectedItemIndex() == 1 ? 16 : 8; };
    keyBox.addItemList ({ "La que detecte", U ("La de arriba (Tono/Escala)") }, 1);
    keyBox.onChange = [this] { proc.melodyOptions.useDetectedKey = keyBox.getSelectedItemIndex() != 1; refresh(); };

    for (auto* c : std::initializer_list<juce::Component*> { &title, &summary, &asL, &buildL, &keyL, &help, &loadButton, &recordButton,
                                                             &createButton, &asBox, &buildBox, &keyBox })
        addAndMakeVisible (c);
    refresh();
    setSize (560, 300);
    startTimerHz (5);
}

void MelodyPanel::refresh()
{
    summary.setText (proc.melodySummary(), juce::dontSendNotification);
    const auto it = std::find (asTypes.begin(), asTypes.end(), proc.melodyOptions.as);
    asBox.setSelectedItemIndex (it == asTypes.end() ? 0 : (int) (it - asTypes.begin()), juce::dontSendNotification);
    buildBox.setSelectedItemIndex (proc.melodyOptions.buildBars == 16 ? 1 : 0, juce::dontSendNotification);
    keyBox.setSelectedItemIndex (proc.melodyOptions.useDetectedKey ? 0 : 1, juce::dontSendNotification);
    recordButton.setButtonText (proc.isRecording() ? U ("Parar (") + juce::String (proc.recordedNoteCount()) + U (" notas)") : U ("Grabar desde FL"));
    recordButton.setColour (juce::TextButton::buttonColourId, proc.isRecording() ? juce::Colour (0xffd03030) : Palette::cell);
    createButton.setEnabled (! proc.melody.empty());
}

void MelodyPanel::timerCallback() { refresh(); }

void MelodyPanel::paint (juce::Graphics& g) { g.fillAll (Palette::bg); }

void MelodyPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    title.setBounds (r.removeFromTop (24));
    summary.setBounds (r.removeFromTop (44));
    r.removeFromTop (6);
    auto buttons = r.removeFromTop (28);
    loadButton.setBounds (buttons.removeFromLeft (150));
    buttons.removeFromLeft (8);
    recordButton.setBounds (buttons.removeFromLeft (170));
    r.removeFromTop (10);
    auto row = [&] (juce::Label& l, juce::ComboBox& b)
    {
        auto line = r.removeFromTop (26);
        l.setBounds (line.removeFromLeft (90));
        b.setBounds (line.removeFromLeft (260).reduced (0, 1));
        r.removeFromTop (4);
    };
    row (asL, asBox);
    row (buildL, buildBox);
    row (keyL, keyBox);
    r.removeFromTop (4);
    createButton.setBounds (r.removeFromTop (30).removeFromLeft (200));
    r.removeFromTop (8);
    help.setBounds (r);
}

// ----------------------------------------------------------------------------- Claude (MCP)

ClaudePanel::ClaudePanel (RhythmAIProcessor& p) : proc (p)
{
    title.setText (U ("Pídeselo a Claude"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Palette::text);
    status.setColour (juce::Label::textColourId, Palette::text);
    for (auto* l : { &report, &examples, &codeL })
    {
        l->setColour (juce::Label::textColourId, Palette::dim);
        l->setFont (juce::FontOptions (12.5f));
        l->setJustificationType (juce::Justification::topLeft);
    }
    report.setColour (juce::Label::textColourId, Palette::text);
    examples.setText (U ("La conexión va dentro del plugin: mientras Rhythm AI esté abierto en FL, Claude puede leer sus ajustes y "
                         "cargar variaciones. Ejemplos: \"hazme un build de 16 compases con redoble que acelere\", "
                         "\"pasa mi melodía a build de 16\", \"cambia a gabber y genera\". Usa tu plan de Claude: sin coste por generación."),
                      juce::dontSendNotification);
    install.setButtonText ("Conectar con Claude Desktop");
    install.setColour (juce::TextButton::buttonColourId, Palette::accent);
    install.onClick = [this]
    {
        juce::String r;
        McpServer::installForClaudeDesktop (r);
        report.setText (r, juce::dontSendNotification);
    };
    codeL.setText (U ("Con Claude Code (u otro cliente MCP por HTTP):"), juce::dontSendNotification);
    code.setReadOnly (true);
    code.setText (McpServer::claudeCodeCommand(), false);
    copy.setButtonText ("Copiar");
    copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (code.getText()); };
    for (auto* c : std::initializer_list<juce::Component*> { &title, &status, &report, &codeL, &examples, &install, &copy, &code })
        addAndMakeVisible (c);
    timerCallback();
    setSize (600, 330);
    startTimerHz (2);
}

void ClaudePanel::paint (juce::Graphics& g) { g.fillAll (Palette::bg); }

void ClaudePanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    title.setBounds (r.removeFromTop (24));
    status.setBounds (r.removeFromTop (22));
    examples.setBounds (r.removeFromTop (64));
    r.removeFromTop (6);
    install.setBounds (r.removeFromTop (30).removeFromLeft (240));
    r.removeFromTop (6);
    report.setBounds (r.removeFromTop (92));
    codeL.setBounds (r.removeFromTop (20));
    auto row = r.removeFromTop (26);
    copy.setBounds (row.removeFromRight (80));
    row.removeFromRight (6);
    code.setBounds (row);
}

void RhythmAIEditor::showMelodyPanel()
{
    MelodyPanel::Actions a;
    a.load = [this] { loadMelody(); };
    a.create = [this] { readGlobals(); proc.createMelodyVariations(); refresh(); };
    a.changed = [] {};
    auto content = std::make_unique<MelodyPanel> (proc, std::move (a));
    juce::CallOutBox::launchAsynchronously (std::move (content), melodyButton.getBounds(), this);
}

void RhythmAIEditor::loadMelody()
{
    chooser = std::make_unique<juce::FileChooser> (U ("Elige tu melodía (.mid)"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file.existsAsFile()) { proc.loadMelodyFile (file); refresh(); }
        });
}

bool RhythmAIEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) return true;
    return false;
}

void RhythmAIEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileHover = false;
    repaint();
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi"))
        {
            readGlobals();
            proc.loadMelodyFile (juce::File (f));
            refresh();
            return;
        }
}

void RhythmAIEditor::paintOverChildren (juce::Graphics& g)
{
    if (! fileHover) return;
    g.setColour (Palette::accent.withAlpha (0.18f));
    g.fillRect (getLocalBounds());
    g.setColour (Palette::accent);
    g.drawRect (getLocalBounds(), 3);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (U ("Suelta tu melodía para crear variaciones"), getLocalBounds(), juce::Justification::centred);
}

juce::AudioProcessorEditor* RhythmAIProcessor::createEditor() { return new RhythmAIEditor (*this); }
