#include "PluginEditor.h"
#include "ScreenFit.h"
#include "Identity.h"
#include "Style.h"

namespace Palette
{
    const juce::Colour bg     { 0xff121417 };
    const juce::Colour panel  { 0xff1a1d22 };
    const juce::Colour cell   { 0xff22262d };
    const juce::Colour line   { 0xff2a2f37 };
    const juce::Colour accent { 0xffff7a3d };
    const juce::Colour text   { 0xffe8eaed };
    const juce::Colour dim    { 0xff8b919b };
    const juce::Colour faint  { 0xff6b717b };

    juce::Colour forInstrument (Instrument t)
    {
        static const juce::uint32 c[] = { 0xffff7a3d, 0xff4aa8ff, 0xffb18cff, 0xff3cc9a7, 0xfff5c542, 0xffff6fa8, 0xff9be15d };
        return juce::Colour (c[(int) t]);
    }

    const juce::Colour fx { 0xff5ad1e6 };   // grupo FX (riser)

    bool isRiserPiece (int piece) { return juce::isPositiveAndBelow (piece, DrumMap::kNumPieces) && DrumMap::all()[(size_t) piece].note == DrumMap::kRiserNote; }

    juce::Colour colourFor (Instrument t, int piece) { return t == Instrument::Drums && isRiserPiece (piece) ? fx : forInstrument (t); }
}

static void styleLabel (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setColour (juce::Label::textColourId, Palette::faint);
    l.setFont (juce::FontOptions (11.0f));
    l.setBorderSize ({ 0, 2, 0, 0 });
}

// Campo con su rótulo encima (rótulo 14 px, control debajo).
static void placeField (juce::Rectangle<int>& row, juce::Label& label, juce::Component& c, int width, int gap = 10)
{
    auto col = row.removeFromLeft (juce::jmin (width, row.getWidth()));
    label.setBounds (col.removeFromTop (14));
    col.removeFromTop (2);
    c.setBounds (col.removeFromTop (juce::jmin (28, col.getHeight())));
    row.removeFromLeft (gap);
}

// Ayuda en 2 niveles: tooltip corto al dejar el ratón encima y explicación con ejemplo en la barra de ayuda del pie.
template <typename C>
static void setHelp (C& c, const juce::String& tip, const juce::String& more = {})
{
    c.setTooltip (tip);
    if (more.isNotEmpty()) c.getProperties().set ("ayuda", more);
}

static void setHelpOnly (juce::Component& c, const juce::String& more) { c.getProperties().set ("ayuda", more); }

// ============================================================================= Aspecto

ModernLook::ModernLook()
{
    using namespace Palette;
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::TextButton::buttonColourId, cell);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::ComboBox::backgroundColourId, cell);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::ComboBox::focusedOutlineColourId, accent.withAlpha (0.5f));
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cell.brighter (0.15f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::TextEditor::backgroundColourId, cell);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.6f));
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, line);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, cell);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, line.brighter (0.3f));
    setColour (juce::ListBox::backgroundColourId, panel);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, line);
    setColour (juce::TooltipWindow::backgroundColourId, cell.brighter (0.1f));
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
    setColour (juce::BubbleComponent::backgroundColourId, cell);
    setColour (juce::BubbleComponent::outlineColourId, line);
}

juce::Typeface::Ptr ModernLook::getTypefaceForFont (const juce::Font& f)
{
   #if JUCE_WINDOWS
    // Segoe UI en lugar de Verdana (la fuente por defecto de JUCE, más pesada).
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
    {
        juce::Font copy (f);
        copy.setTypefaceName ("Segoe UI");
        return juce::Typeface::createSystemTypefaceFor (copy);
    }
   #endif
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void ModernLook::drawTabButton (juce::TabBarButton& b, juce::Graphics& g, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (3.0f, 4.0f);
    const bool front = b.isFrontTab();
    if (front || over)
    {
        g.setColour (front ? Palette::cell : Palette::cell.withAlpha (0.5f));
        g.fillRoundedRectangle (r, 8.0f);
    }
    g.setColour (front ? Palette::text : Palette::dim);
    g.setFont (juce::FontOptions (14.0f, front ? juce::Font::bold : juce::Font::plain));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void ModernLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& background, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = background;
    if (! b.isEnabled()) c = c.withMultipliedAlpha (0.5f);
    else if (down) c = c.darker (0.15f);
    else if (highlighted) c = c.brighter (0.12f);
    g.setColour (c);
    g.fillRoundedRectangle (r, juce::jmin (8.0f, r.getHeight() / 2.0f));
}

juce::Font ModernLook::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::FontOptions (juce::jmin (13.5f, h * 0.55f));
}

void ModernLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    // Interruptor: píldora con bola; el texto (si lo hay) a la derecha.
    const float h = 16.0f, w = 28.0f;
    auto bounds = b.getLocalBounds().toFloat();
    juce::Rectangle<float> pill (2.0f, bounds.getCentreY() - h / 2, w, h);
    const bool on = b.getToggleState();
    auto onColour = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (on ? onColour : Palette::line.brighter (highlighted ? 0.25f : 0.1f));
    g.fillRoundedRectangle (pill, h / 2);
    const float d = h - 6.0f;
    g.setColour (juce::Colours::white.withAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.fillEllipse (on ? pill.getRight() - d - 3.0f : pill.getX() + 3.0f, pill.getY() + 3.0f, d, d);
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (b.getButtonText(), bounds.withTrimmedLeft (w + 10.0f), juce::Justification::centredLeft, true);
    }
}

void ModernLook::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    juce::Rectangle<float> r (0.5f, 0.5f, width - 1.0f, height - 1.0f);
    auto c = box.findColour (juce::ComboBox::backgroundColourId);
    if (box.isMouseOver (true) && box.isEnabled()) c = c.brighter (0.1f);
    g.setColour (c.withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.5f));
    g.fillRoundedRectangle (r, 7.0f);
    if (box.hasKeyboardFocus (true))
    {
        g.setColour (box.findColour (juce::ComboBox::focusedOutlineColourId));
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }
    juce::Path p;
    const float cx = width - 13.0f, cy = height * 0.5f;
    p.startNewSubPath (cx - 4.0f, cy - 2.0f);
    p.lineTo (cx, cy + 2.0f);
    p.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.5f));
    g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font ModernLook::getComboBoxFont (juce::ComboBox& b) { return juce::FontOptions (juce::jmin (13.5f, b.getHeight() * 0.55f)); }
juce::Font ModernLook::getPopupMenuFont() { return juce::FontOptions (14.0f); }

void ModernLook::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void ModernLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                   juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
        return;
    }
    const float cy = y + h * 0.5f;
    auto colour = s.findColour (juce::Slider::thumbColourId);
    g.setColour (Palette::line);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
    g.setColour (colour.withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.5f));
    g.fillRoundedRectangle ((float) x, cy - 2.0f, pos - x, 4.0f, 2.0f);
    g.fillEllipse (pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

void ModernLook::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& ed)
{
    g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, 7.0f);
}

void ModernLook::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& ed)
{
    if (! ed.hasKeyboardFocus (true) || ed.isReadOnly()) return;
    g.setColour (ed.findColour (juce::TextEditor::focusedOutlineColourId));
    g.drawRoundedRectangle (0.5f, 0.5f, width - 1.0f, height - 1.0f, 7.0f, 1.0f);
}

void ModernLook::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                int thumbStart, int thumbSize, bool over, bool down)
{
    juce::Rectangle<int> thumb = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize) : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
    g.setColour (Palette::line.brighter (over || down ? 0.5f : 0.25f));
    g.fillRoundedRectangle (thumb.toFloat().reduced (2.0f), 3.0f);
}

void ModernLook::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Palette::panel);
    g.setColour (Palette::line);
    g.drawRect (0, 0, width, height);
}

void ModernLook::drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&)
{
    g.setColour (Palette::bg);
    g.fillPath (path);
    g.setColour (Palette::line);
    g.strokePath (path, juce::PathStrokeType (1.0f));
}

// ============================================================================= Botón "Más"

namespace
{
    juce::String pieceId (int piece) { return juce::isPositiveAndBelow (piece, DrumMap::kNumPieces) ? juce::String (DrumMap::all()[(size_t) piece].id) : juce::String(); }
}

bool MoreOptionsPanel::hasOptions (Instrument t, int piece)
{
    if (t != Instrument::Drums) return true;
    return piece >= 0 && ! Palette::isRiserPiece (piece);
}

MoreOptionsPanel::MoreOptionsPanel (RhythmAIProcessor& p, Instrument t, int pieceIndex, std::function<void()> onChange)
    : proc (p), type (t), piece (pieceIndex), changed (std::move (onChange))
{
    const juce::String name = piece >= 0 ? DrumMap::all()[(size_t) piece].label : infoFor (t).label;
    const juce::StringArray tabNames { "Ritmo", U ("Expresión"), U ("Propio de ") + name.toLowerCase() };
    for (int i = 0; i < tabNames.size(); ++i)
    {
        auto* b = tabs.add (new juce::TextButton (tabNames[i]));
        b->setRadioGroupId (3101);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::buttonOnColourId, Palette::cell.brighter (0.15f));
        b->setColour (juce::TextButton::textColourOnId, Palette::text);
        b->setColour (juce::TextButton::textColourOffId, Palette::dim);
        b->onClick = [this, i] { if (tabs[i]->getToggleState()) setTab (i); };
        addAndMakeVisible (b);
    }
    tabs[0]->setTooltip (U ("Figura, tresillos, agrupaciones (galope, 3+3+2, clave...), posición y redobles."));
    tabs[1]->setTooltip (U ("Acentos, dinámica, notas fantasma, humanizar y cómo se repiten los compases."));
    tabs[2]->setTooltip (U ("Opciones que solo tiene esta pista."));

    // Ritmo y expresión: las opciones comunes.
    const auto& common = RhythmOptions::common();
    for (size_t i = 0; i < common.size(); ++i)
    {
        const int tabOf = (int) i < RAccent ? 0 : 1;
        std::function<void (int)> setter = [this, i] (int v) { rhythm()[i] = v; };
        if ((int) i == RPhrase && type == Instrument::Lead)
            // La "Forma" del lead (AAAB, ABAB...) es lo mismo que Frase: elegir Frase deja la Forma en libre.
            setter = [this, i] (int v) { rhythm()[i] = v; extra()[2] = v > 0 ? 1 : 0; };
        addField (tabOf, common[i].name, common[i].values, common[i].help, [this, i] { return rhythm()[i]; }, setter);
    }

    // Propio de la pista, sin lo que ya está en otro sitio.
    const auto& extras = piece >= 0 ? RhythmOptions::extrasForPiece (piece) : RhythmOptions::extrasForInstrument (t);
    const auto id = pieceId (piece);
    for (size_t i = 0; i < extras.size(); ++i)
    {
        if (t == Instrument::Bass && i == 2) continue;            // Evitar el kick: en "Relación con el kick"
        if (t == Instrument::Chords && i == 0) continue;          // Voicing extra: en Voicing (arriba)
        if (t == Instrument::Synth && i == 0) continue;           // Rol extra: en Rol (arriba)
        if (t == Instrument::Lead && i == 2) continue;            // Forma: es la Frase de Expresión
        if (id == "kick" && i == 0) continue;                     // Patrón del kick: en Patrón (arriba)
        auto label = extras[i].name;
        if (label == U ("Posición")) label = "Tiempos";            // no confundir con la Posición de Ritmo
        addField (2, label, extras[i].values, extras[i].help, [this, i] { return extra()[i]; }, [this, i] (int v) { extra()[i] = v; });
    }
    if (t == Instrument::Bass)
    {
        // Seguir kick (interruptor) y Evitar el kick (extra) en una sola lista.
        addField (2, U ("Relación con el kick"), { U ("Según género"), U ("Sigue al kick"), U ("Evita el kick"), U ("Libre") },
                  U ("Sigue al kick: usa sus golpes como ritmo. Evita el kick: suena en los huecos. Libre: ni una cosa ni otra."),
                  [this]
                  {
                      auto& c = proc.settings.instruments[(size_t) Instrument::Bass];
                      if (c.extra[2] == 0) return 0;
                      if (c.extra[2] == 2) return 2;
                      return c.toggle ? 1 : 3;
                  },
                  [this] (int v)
                  {
                      auto& c = proc.settings.instruments[(size_t) Instrument::Bass];
                      static const int ex[] = { 0, 1, 2, 1 };
                      static const bool tg[] = { true, true, false, false };
                      c.extra[2] = ex[juce::jlimit (0, 3, v)];
                      c.toggle = tg[juce::jlimit (0, 3, v)];
                  });
    }
    else if (t != Instrument::Drums && infoFor (t).toggleName.isNotEmpty())
        addField (2, infoFor (t).toggleName, { "No", U ("Sí") }, {},
                  [this] { return proc.settings.instruments[(size_t) type].toggle ? 1 : 0; },
                  [this] (int v) { proc.settings.instruments[(size_t) type].toggle = v == 1; });

    reset.setButtonText (U ("Todo a \"Según género\""));
    reset.setTooltip (U ("Vuelve todas las opciones de Más a \"Según género\"."));
    reset.onClick = [this]
    {
        rhythm().fill (0);
        extra().fill (0);
        load();
        if (changed) changed();
    };
    addAndMakeVisible (reset);
    // Se abre en la última pestaña usada.
    const int last = juce::jlimit (0, tabs.size() - 1, (int) proc.getUserNumber ("masPestana", 0));
    tabs[last]->setToggleState (true, juce::dontSendNotification);
    setTab (last);
    load();
}

void MoreOptionsPanel::addField (int tabIndex, const juce::String& name, const juce::StringArray& values, const juce::String& help,
                                 std::function<int()> get, std::function<void (int)> set)
{
    Field f;
    f.tab = tabIndex;
    f.label = std::make_unique<juce::Label>();
    styleLabel (*f.label, name);
    f.label->setTooltip (help);
    f.box = std::make_unique<juce::ComboBox>();
    f.box->addItemList (values, 1);
    f.box->setTooltip (help);
    f.get = std::move (get);
    f.set = std::move (set);
    auto* box = f.box.get();
    auto setFn = f.set;
    box->onChange = [this, box, setFn] { setFn (juce::jmax (0, box->getSelectedItemIndex())); if (changed) changed(); };
    addChildComponent (*f.label);
    addChildComponent (*f.box);
    fields.push_back (std::move (f));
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
    for (auto& f : fields) f.box->setSelectedItemIndex (f.get(), juce::dontSendNotification);
}

int MoreOptionsPanel::rowsOf (int t) const
{
    int n = 0;
    for (auto& f : fields) n += f.tab == t ? 1 : 0;
    return juce::jmax (1, (n + columns - 1) / columns);
}

int MoreOptionsPanel::idealHeight() const { return tabsH + 4 + rowsOf (tab) * rowH; }

void MoreOptionsPanel::setTab (int t)
{
    const int before = idealHeight();
    tab = t;
    if (proc.getUserNumber ("masPestana", 0) != t) proc.setUserNumber ("masPestana", t);
    for (auto& f : fields) { f.label->setVisible (f.tab == tab); f.box->setVisible (f.tab == tab); }
    resized();
    repaint();
    if (idealHeight() != before && onLayoutChange) onLayoutChange();
}

void MoreOptionsPanel::paint (juce::Graphics& g)
{
    g.setColour (Palette::line.withAlpha (0.6f));
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    bool any = false;
    for (auto& f : fields) any |= f.tab == tab;
    if (! any)
    {
        g.setColour (Palette::faint);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (U ("Sin opciones propias: usa las de Ritmo y Expresión."), getLocalBounds().withTrimmedTop (tabsH + 4).withTrimmedLeft (4),
                    juce::Justification::centredLeft);
    }
}

void MoreOptionsPanel::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (tabsH).reduced (0, 3);
    head.removeFromTop (2);
    reset.setBounds (head.removeFromRight (170));
    for (auto* b : tabs)
    {
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (13.0f)), b->getButtonText())) + 28;
        b->setBounds (head.removeFromLeft (w));
        head.removeFromLeft (4);
    }
    r.removeFromTop (4);
    const int colW = r.getWidth() / columns;
    int i = 0;
    for (auto& f : fields)
    {
        if (f.tab != tab) continue;
        auto cell = juce::Rectangle<int> (r.getX() + (i % columns) * colW, r.getY() + (i / columns) * rowH, colW - 14, rowH - 6);
        f.label->setBounds (cell.removeFromTop (14));
        cell.removeFromTop (2);
        f.box->setBounds (cell.removeFromTop (26));
        ++i;
    }
}

juce::String MoreOptionsPanel::buttonText (const RhythmAIProcessor& proc, Instrument t, int pieceIndex)
{
    const bool custom = pieceIndex >= 0 ? RhythmOptions::isCustomised (proc.settings.pieces[(size_t) pieceIndex].rhythm, proc.settings.pieces[(size_t) pieceIndex].extra)
                                        : RhythmOptions::isCustomised (proc.settings.instruments[(size_t) t].rhythm, proc.settings.instruments[(size_t) t].extra);
    return custom ? U ("Más •") : U ("Más");
}

// ============================================================================= Samples

SampleButton::SampleButton (RhythmAIProcessor& p, int s, bool m, bool k) : proc (p), slot (s), melodic (m), kit (k)
{
    onClick = [this] { showMenu(); };
    refresh();
}

void SampleButton::refresh()
{
    const int src = proc.getSoundSource (slot);
    auto sm = proc.sampleIn (slot);
    const bool custom = src != RhythmAIProcessor::SoundInternal;
    setButtonText (src == RhythmAIProcessor::SoundFl ? U ("Canal de FL")
                 : src == RhythmAIProcessor::SoundVst ? proc.vstName (slot)
                 : src == RhythmAIProcessor::SoundSample && sm != nullptr ? sm->name
                 : juce::String ("Interno"));
    setColour (juce::TextButton::buttonColourId, custom ? Palette::accent.withAlpha (0.45f) : Palette::cell);
    setColour (juce::TextButton::textColourOffId, custom ? Palette::text : Palette::dim);
    juce::String tip = U ("Con qué suena al pulsar Escuchar");
    if (src == RhythmAIProcessor::SoundSample && sm != nullptr)
        tip = U ("Se escucha con ") + sm->path + (melodic ? U ("\nNota raíz: ") + juce::MidiMessage::getMidiNoteName (proc.getSampleRoot (slot), true, true, 5) : juce::String());
    else if (src == RhythmAIProcessor::SoundVst)
        tip = U ("Suena con tu VST3 ") + proc.vstName (slot) + U (" cargado dentro del plugin. Clic > Abrir ventana para cambiar el preset.");
    else if (src == RhythmAIProcessor::SoundFl)
        tip = U ("Sale por MIDI a un canal de FL (canal MIDI 1) y no suena dentro. Clic > Canal de FL para ver los pasos o probar.");
    setTooltip (tip);
}

void SampleButton::loadFile (const juce::File& f)
{
    proc.loadSample (slot, f);
    refresh();
}

void SampleButton::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> (U ("Elige un audio"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<SampleButton> (this)] (const juce::FileChooser& fc)
        {
            if (safe != nullptr && fc.getResult().existsAsFile()) safe->loadFile (fc.getResult());
        });
}

void SampleButton::chooseVst()
{
    auto start = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files").getChildFile ("VST3");
    chooser = std::make_unique<juce::FileChooser> (U ("Elige un VST3 (Serum 2, Sylenth1...)"), start.isDirectory() ? start : juce::File(), "*.vst3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories,
        [safe = juce::Component::SafePointer<SampleButton> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f.getFileExtension().equalsIgnoreCase (".vst3") && safe->proc.loadVst (safe->slot, f))
                safe->proc.showVstWindow (safe->slot);
            safe->refresh();
        });
}

void SampleButton::showMenu()
{
    juce::PopupMenu m;
    const int src = proc.getSoundSource (slot);
    auto sm = proc.sampleIn (slot);
    m.addSectionHeader (U ("Sonido de ") + proc.slotLabel (slot));
    m.addItem (10, kit ? U ("Dentro del plugin (cada pieza con su sonido o sample)") : U ("Interno (sonido del plugin)"), true, src == RhythmAIProcessor::SoundInternal);
    if (! kit)
    {
        if (sm != nullptr) m.addItem (11, U ("Sample: ") + sm->name, true, src == RhythmAIProcessor::SoundSample);
        m.addItem (1, sm != nullptr ? U ("Cambiar sample...") : U ("Cargar sample... (o arrastra un audio aquí)"));
        if (sm != nullptr) m.addItem (2, U ("Quitar sample"));
        if (melodic && sm != nullptr)
        {
            juce::PopupMenu roots;
            for (int n = 24; n <= 96; ++n)
                roots.addItem (1000 + n, juce::MidiMessage::getMidiNoteName (n, true, true, 5) + (n == 60 ? U (" (por defecto)") : juce::String()),
                               true, proc.getSampleRoot (slot) == n);
            m.addSubMenu (U ("Nota raíz del sample (la nota en la que suena tal cual)"), roots);
        }
    }
    m.addSeparator();
    // Tus VST3 dentro del plugin.
    const auto loadedVst = proc.vstName (slot);
    if (loadedVst.isNotEmpty())
    {
        m.addItem (13, U ("VST3: ") + loadedVst, true, src == RhythmAIProcessor::SoundVst);
        m.addItem (14, U ("Abrir ventana de ") + loadedVst + U (" (preset)"));
        m.addItem (15, U ("Quitar ") + loadedVst);
    }
    juce::PopupMenu vsts;
    const auto recent = proc.recentVsts();
    for (int i = 0; i < recent.size(); ++i)
        vsts.addItem (2000 + i, juce::File (recent[i]).getFileNameWithoutExtension());
    if (! recent.isEmpty()) vsts.addSeparator();
    vsts.addItem (16, U ("Buscar un .vst3..."));
    m.addSubMenu (loadedVst.isNotEmpty() ? U ("Cambiar VST3") : U ("VST3 dentro del plugin (Serum 2, Sylenth1...)"), vsts);
    m.addItem (12, U ("Canal de FL por MIDI..."), true, src == RhythmAIProcessor::SoundFl);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<SampleButton> (this)] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto* b = safe.getComponent();
        if (r == 1) b->chooseFile();
        else if (r == 2) b->proc.clearSample (b->slot);
        else if (r == 10) b->proc.setSoundSource (b->slot, RhythmAIProcessor::SoundInternal);
        else if (r == 11) b->proc.setSoundSource (b->slot, RhythmAIProcessor::SoundSample);
        else if (r == 12)
        {
            b->proc.setSoundSource (b->slot, RhythmAIProcessor::SoundFl);
            FlRoutePanel::launch (*b, b->proc, b->slot);
        }
        else if (r == 13) b->proc.setSoundSource (b->slot, RhythmAIProcessor::SoundVst);
        else if (r == 14) b->proc.showVstWindow (b->slot);
        else if (r == 15) b->proc.unloadVst (b->slot);
        else if (r == 16) b->chooseVst();
        else if (r >= 2000)
        {
            const auto recentList = b->proc.recentVsts();
            if (juce::isPositiveAndBelow (r - 2000, recentList.size()) && b->proc.loadVst (b->slot, juce::File (recentList[r - 2000])))
                b->proc.showVstWindow (b->slot);
        }
        else if (r >= 1000) b->proc.setSampleRoot (b->slot, r - 1000);
        b->refresh();
    });
}

// ----------------------------------------------------------------------------- Canal de FL

FlRoutePanel::FlRoutePanel (RhythmAIProcessor& p, int s) : proc (p), slot (s)
{
    title.setText (proc.slotLabel (slot) + U (" suena en un canal de FL"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Palette::text);
    const bool drums = slot == Samples::slotForInstrument (Instrument::Drums);
    const bool piece = slot >= kNumInstruments;
    steps.setText (U ("Se hace una vez por proyecto:\n\n"
                      "1. En la ventana de Rhythm AI dentro de FL: icono del engranaje de arriba a la izquierda (ajustes del plugin). "
                      "En la sección MIDI, pon Output port en un número libre, por ejemplo 6.\n\n"
                      "2. En el canal que debe sonar (p. ej. \"bass\" con Serum): abre su ventana, el mismo engranaje, sección MIDI, "
                      "e Input port en el mismo número.\n\n"
                      "3. Pulsa Probar: suenan cuatro notas")
                   + (drums ? U (" (kick, snare, hat y open hat en notas GM)") : piece ? U (" en C5") : U (" (C5, E5, G5, C6)"))
                   + U (" en ese canal.\n\n"
                        "Solo una pista puede ir a FL a la vez: FL da un único puerto de salida MIDI por plugin. "
                        "Para oír varias pistas con tus sintes a la vez, usa el sonido VST3 dentro del plugin."),
                   juce::dontSendNotification);
    steps.setColour (juce::Label::textColourId, Palette::dim);
    steps.setFont (juce::FontOptions (13.0f));
    steps.setJustificationType (juce::Justification::topLeft);
    result.setColour (juce::Label::textColourId, Palette::accent);
    result.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    if (proc.getUserFlag ("flProbado")) result.setText (U ("Ya lo probaste antes en este PC. Si cambiaste de proyecto, revisa los puertos."), juce::dontSendNotification);
    test.onClick = [this]
    {
        proc.sendTestNotes (slot);
        result.setText (U ("Enviadas 4 notas. ¿Las has oído en tu canal?"), juce::dontSendNotification);
        heard.setVisible (true);
        notHeard.setVisible (true);
    };
    heard.onClick = [this]
    {
        proc.setUserFlag ("flProbado", true);
        result.setText (U ("Conectado. Pulsa Escuchar y esta pista sonará en tu canal de FL."), juce::dontSendNotification);
        heard.setVisible (false);
        notHeard.setVisible (false);
    };
    notHeard.onClick = [this]
    {
        result.setText (U ("Revisa que los dos números de puerto coincidan y que el canal no esté silenciado. "
                           "En la app independiente (fuera de FL) no hay puertos: no sonará."), juce::dontSendNotification);
        heard.setVisible (false);
        notHeard.setVisible (false);
    };
    for (auto* c : std::initializer_list<juce::Component*> { &title, &steps, &result, &test }) addAndMakeVisible (c);
    addChildComponent (heard);
    addChildComponent (notHeard);
    setSize (460, 350);
}

void FlRoutePanel::paint (juce::Graphics& g) { g.fillAll (Palette::panel); }

void FlRoutePanel::resized()
{
    auto r = getLocalBounds().reduced (14);
    title.setBounds (r.removeFromTop (26));
    r.removeFromTop (6);
    auto buttons = r.removeFromBottom (32);
    test.setBounds (buttons.removeFromLeft (100));
    buttons.removeFromLeft (8);
    heard.setBounds (buttons.removeFromLeft (100));
    buttons.removeFromLeft (8);
    notHeard.setBounds (buttons.removeFromLeft (100));
    r.removeFromBottom (6);
    result.setBounds (r.removeFromBottom (40));
    steps.setBounds (r);
}

void FlRoutePanel::launch (juce::Component& from, RhythmAIProcessor& proc, int slot)
{
    auto content = std::make_unique<FlRoutePanel> (proc, slot);
    if (auto* editor = from.findParentComponentOfClass<juce::AudioProcessorEditor>())
        juce::CallOutBox::launchAsynchronously (std::move (content), editor->getLocalArea (&from, from.getLocalBounds()), editor);
    else
        juce::CallOutBox::launchAsynchronously (std::move (content), from.getScreenBounds(), nullptr);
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

static void styleLock (juce::TextButton& lock, const juce::String& tip)
{
    lock.setButtonText ("Fijar");
    lock.setClickingTogglesState (true);
    lock.setTooltip (tip);
}

static void styleDensity (juce::Slider& density, Instrument t)
{
    density.setSliderStyle (juce::Slider::LinearHorizontal);
    density.setRange (0.0, 100.0, 1.0);
    density.setTextValueSuffix ("%");
    density.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    density.setPopupDisplayEnabled (true, true, nullptr);
    density.setTooltip ("Densidad de notas");
    density.setColour (juce::Slider::thumbColourId, Palette::forInstrument (t));
}

InstrumentStrip::InstrumentStrip (RhythmAIProcessor& p, Instrument t) : proc (p), type (t), sample (p, Samples::slotForInstrument (t), true)
{
    auto& info = infoFor (t);
    styleLabel (toggleL, info.toggleName);
    toggle.setColour (juce::ToggleButton::tickColourId, Palette::forInstrument (t));
    styleLock (lock, U ("Fijado: al regenerar se conserva este instrumento de la variación elegida."));
    styleDensity (density, t);

    for (int o = -2; o <= 2; ++o) octave.addItem (juce::String (o > 0 ? "+" : "") + juce::String (o), o + 3);
    if (mergedA())
    {
        // Voicing / Rol: la lista de arriba + las de su extra (sin "Según género" ni "Como se elige arriba").
        juce::StringArray items;
        if (type == Instrument::Chords) items.add (U ("Según género"));
        items.addArray (info.optionA);
        const auto& extraValues = RhythmOptions::extrasForInstrument (type)[0].values;
        for (int i = 2; i < extraValues.size(); ++i) items.add (extraValues[i]);
        optionA.addItemList (items, 1);
    }
    else
        optionA.addItemList (info.optionA, 1);
    optionB.addItemList (info.optionB, 1);

    styleLabel (densityL, "Densidad");
    styleLabel (octaveL, "Octava");
    styleLabel (optionAL, info.optionAName);
    styleLabel (optionBL, info.optionBName);
    styleLabel (sampleL, "Sonido");

    more.setTooltip (U ("Ritmo (figuras, tresillos, galope, 3+3+2, clave, redobles), expresión (acentos, dinámica, frase) y opciones propias."));
    more.onClick = [this] { if (onMore) onMore(); };
    mono.setClickingTogglesState (true);
    mono.onClick = [this] { proc.setMono (type, mono.getToggleState()); };
    setHelp (mono, U ("Una voz, como Mono en el canal de FL"),
             U ("Mono (una voz): cada nota corta la anterior. Apagado: las notas largas se solapan con las siguientes. Cambia lo que suena y los .mid."));
    setHelp (density, U ("Cuántas notas toca"),
             U ("Más densidad = más notas. Ej.: un bajo al 30 % deja aire al kick; al 80 % es un bajo rodante."));
    setHelp (octave, U ("Sube o baja una octava"), U ("Ej.: +1 en el lead si queda tapado por los acordes."));
    setHelp (optionA, info.optionAName, info.optionAName + U (": \"Según género\" hace lo típico del género elegido."));
    if (type == Instrument::Bass)
    {
        setHelp (optionB, U ("Ritmo y notas del bajo"),
                 U ("Rodante: semicorcheas entre kicks (techno). Rumble: 3 golpes de la tónica tras cada kick (hard techno). "
                    "Arpegio: raíz, octava y quinta del acorde (melodic). Hipnótico: contratiempo en pedal con octava al final (progressive). "
                    "Reverse bass: corchea y semicorchea entre kicks en la raíz (hardstyle)."));
        setHelp (toggle, info.toggleName, U ("Usa los golpes del kick como ritmo. Solo en Raíces, Raíz y octava y Caminante."));
    }
    else
    {
        setHelp (optionB, info.optionBName, info.optionBName + U (": \"Según género\" hace lo típico del género elegido."));
        setHelp (toggle, info.toggleName);
    }
    setHelp (sample, U ("Con qué suena esta pista"),
             U ("Interno, tu sample (arrastra aquí un audio del browser de FL) o un canal de FL por MIDI, p. ej. tu Serum en el canal \"bass\". El .mid es el mismo."));
    setHelp (lock, U ("Conservar al regenerar"), U ("Ej.: te gusta este bajo: pulsa Fijar y Generar; cambia todo menos el bajo."));
    setHelpOnly (more, U ("Abre debajo tres pestañas: Ritmo, Expresión y Propio del instrumento. Se aplican al momento."));
    if (type == Instrument::Chords) setHelp (optionA, "Voicing", U ("Tríada, séptima, novena o un color: quinta (power chord), sus2, sus4, clúster, con sexta. Según género: gabber con quintas."));
    if (type == Instrument::Synth) setHelp (optionA, "Rol", U ("Riff, stab, contramelodía, pito (newstyle) o hoover, riff de una nota, acid, stab de rave. Según género: gabber con hoovers."));

    // El interruptor (Seguir kick, Repetir motivo...) está en Más > Propio.
    for (auto* c : std::initializer_list<juce::Component*> { &lock, &more, &mono, &sample, &density, &octave, &optionA, &optionB,
                                                             &densityL, &octaveL, &optionAL, &optionBL, &sampleL })
        addAndMakeVisible (c);

    toggle.onClick = lock.onClick = [this] { store(); };
    density.onValueChange = [this] { store(); };
    octave.onChange = optionA.onChange = optionB.onChange = [this] { store(); };
    refresh();
}

void InstrumentStrip::refresh()
{
    sample.refresh();
    auto& c = proc.settings.instruments[(size_t) type];
    toggle.setToggleState (c.toggle, juce::dontSendNotification);
    lock.setToggleState (c.locked, juce::dontSendNotification);
    density.setValue (c.density * 100.0, juce::dontSendNotification);
    densityL.setText ("Densidad " + juce::String (juce::roundToInt (c.density * 100.0f)) + " %", juce::dontSendNotification);
    octave.setSelectedId (c.octave + 3, juce::dontSendNotification);
    optionA.setSelectedItemIndex (mergedA() ? mergedAIndex() : c.optionA, juce::dontSendNotification);
    optionB.setSelectedItemIndex (c.optionB, juce::dontSendNotification);
    mono.setToggleState (proc.isMono (type), juce::dontSendNotification);
    more.setButtonText (MoreOptionsPanel::buttonText (proc, type, -1) + (moreOpen ? U (" ▴") : U (" ▾")));
    setAlpha (c.enabled ? 1.0f : 0.45f);
    repaint();
}

void InstrumentStrip::store()
{
    auto& c = proc.settings.instruments[(size_t) type];
    const auto before = c;
    c.locked = lock.getToggleState();
    c.density = (float) density.getValue() / 100.0f;
    c.octave = octave.getSelectedId() - 3;
    if (mergedA()) setMergedA (juce::jmax (0, optionA.getSelectedItemIndex()));
    else c.optionA = juce::jmax (0, optionA.getSelectedItemIndex());
    c.optionB = juce::jmax (0, optionB.getSelectedItemIndex());
    // Fijar no cambia notas; lo demás rehace esta pista al momento.
    if (before.toggle != c.toggle || before.density != c.density || before.octave != c.octave
        || before.optionA != c.optionA || before.optionB != c.optionB || before.extra != c.extra)
        proc.trackSettingsChanged (type);
    refresh();
    if (onChange) onChange();
}

int InstrumentStrip::mergedAIndex() const
{
    auto& c = proc.settings.instruments[(size_t) type];
    const int base = type == Instrument::Chords ? 1 : 0;                 // acordes: "Según género" delante
    const int countA = infoFor (type).optionA.size();
    if (c.extra[0] >= 2) return base + countA + c.extra[0] - 2;           // un color/rol del extra
    if (type == Instrument::Chords && c.extra[0] == 0 && c.optionA == 0) return 0;
    return base + c.optionA;
}

void InstrumentStrip::setMergedA (int index)
{
    auto& c = proc.settings.instruments[(size_t) type];
    const int base = type == Instrument::Chords ? 1 : 0;
    const int countA = infoFor (type).optionA.size();
    if (type == Instrument::Chords && index == 0) { c.optionA = 0; c.extra[0] = 0; return; }
    if (index - base < countA)
    {
        c.optionA = index - base;
        // Acordes: elegir tríada/séptima/novena manda sobre el color del género. Synth: "Según género" deja el del género.
        c.extra[0] = (type == Instrument::Synth && c.optionA == 0) ? 0 : 1;
        return;
    }
    c.optionA = 0;
    c.extra[0] = index - base - countA + 2;
}

void InstrumentStrip::setMoreOpen (bool open)
{
    moreOpen = open;
    refresh();
}

void InstrumentStrip::resized()
{
    auto r = getLocalBounds();
    lock.setBounds (r.removeFromRight (64).withSizeKeepingCentre (64, 28).withY (r.getY() + 16));
    r.removeFromRight (8);
    mono.setBounds (r.removeFromRight (64).withSizeKeepingCentre (64, 28).withY (r.getY() + 16));
    r.removeFromRight (8);
    more.setBounds (r.removeFromRight (juce::jmin (110, r.getWidth() / 7)).withSizeKeepingCentre (juce::jmin (110, r.getWidth() / 7), 28).withY (r.getY() + 16));
    r.removeFromRight (12);
    const int w = r.getWidth() - 64 - 30;   // octava y huecos
    // "Cómo toca" primero: en bajo, acordes y lead es la segunda opción (movimiento, ritmo, estilo).
    const bool bFirst = type == Instrument::Bass || type == Instrument::Chords || type == Instrument::Lead;
    placeField (r, densityL, density, juce::jmax (100, w * 22 / 100));
    placeField (r, octaveL, octave, 64);
    if (bFirst)
    {
        placeField (r, optionBL, optionB, juce::jmax (100, w * 27 / 100));
        placeField (r, optionAL, optionA, juce::jmax (100, w * 24 / 100));
    }
    else
    {
        placeField (r, optionAL, optionA, juce::jmax (100, w * 27 / 100));
        placeField (r, optionBL, optionB, juce::jmax (100, w * 24 / 100));
    }
    placeField (r, sampleL, sample, juce::jmax (90, r.getWidth()));
}

// ============================================================================= PieceStrip

PieceStrip::PieceStrip (RhythmAIProcessor& p, int i) : proc (p), index (i), sample (p, Samples::slotForPiece (i), false)
{
    styleLock (lock, U ("Fijado: al regenerar se conserva este elemento."));
    styleDensity (density, Instrument::Drums);

    isKick = juce::String (DrumMap::all()[(size_t) i].id) == "kick";
    pattern.addItemList ({ U ("Según género"), "Simple", "Complejo" }, 1);
    if (isKick)
    {
        // El Patrón de Más (cuatro al suelo, roto...) en la misma lista.
        const auto& v = RhythmOptions::extrasForPiece (i)[0].values;
        for (int k = 2; k < v.size(); ++k) pattern.addItem (v[k], pattern.getNumItems() + 1);
    }

    // Nota de salida. Auto: C5 si este elemento va solo; si van varios, cada uno en su nota (mapa GM).
    note.addItem ("Auto", 1);
    for (int n = 24; n <= 96; ++n) note.addItem (juce::MidiMessage::getMidiNoteName (n, true, true, 5), n + 2);
    note.setTooltip (U ("Nota en la que se escribe. Auto: C5 (tono original del sample en FL) si va solo; "
                        "si eliges varios elementos, salen juntos en un .mid y cada uno en una nota distinta."));

    styleLabel (densityL, "Densidad");
    styleLabel (patternL, U ("Patrón"));
    styleLabel (noteL, "Nota en FL");
    styleLabel (sampleL, "Sonido");

    more.setTooltip (U ("Figuras, tresillos, agrupaciones (galope, 3+3+2, clave...), redobles, acentos y opciones propias."));
    more.onClick = [this] { if (onMore) onMore(); };
    setHelp (density, U ("Cuántos golpes da"), U ("Ej.: hats al 80 % para semicorcheas seguidas; kick al 30 % para un patrón roto."));
    setHelp (pattern, U ("Estilo del patrón"), isKick ? U ("Según género = lo típico del género; Simple o Complejo; o una figura fija: cuatro al suelo, roto (break), medio tiempo, doble bombo o galope.")
                                                       : U ("Según género = lo típico del género; Simple = lo básico; Complejo = más síncopas y variaciones."));
    setHelpOnly (note, U ("Nota del .mid. Auto: C5 si arrastras esta pieza sola (suena el sample tal cual en FL)."));
    setHelp (sample, U ("Con qué suena esta pieza"),
             U ("Interno, tu sample (arrastra aquí un WAV del browser de FL) o un canal de FL por MIDI en C5. El .mid es el mismo."));
    setHelp (lock, U ("Conservar al regenerar"), U ("Ej.: te gusta este kick: pulsa Fijar y Generar; cambia el resto."));
    setHelpOnly (more, U ("Ritmo fino (tresillos, galope, redobles, acentos) y opciones propias de esta pieza. Se aplican al Generar."));

    isRiser = Palette::isRiserPiece (i);
    if (isRiser)
    {
        auto& opts = RhythmOptions::extrasForPiece (i);
        styleLabel (lengthL, opts.size() > 0 ? opts[0].name : juce::String (U ("Duración")));
        styleLabel (endL, opts.size() > 1 ? opts[1].name : juce::String ("Termina"));
        if (opts.size() > 0) lengthBox.addItemList (opts[0].values, 1);
        if (opts.size() > 1) endBox.addItemList (opts[1].values, 1);
        setHelp (lengthBox, U ("Cuánto dura la subida"),
                 U ("\"Según género\": 1 o 2 compases al final de frases de 4 u 8 compases (en loops de 1-2 compases no sale). Elige 1, 2 o 4 compases para forzarlo."));
        setHelp (endBox, U ("Dónde termina"), U ("Justo antes del 1 (lo normal, llega al drop) o en el último tiempo, para dejar un hueco antes del drop."));
        lengthBox.onChange = endBox.onChange = [this] { store(); };
        density.setColour (juce::Slider::thumbColourId, Palette::fx);
        for (auto* c : std::initializer_list<juce::Component*> { &lengthBox, &endBox, &lengthL, &endL }) addAndMakeVisible (c);
        for (auto* c : std::initializer_list<juce::Component*> { &lock, &sample, &note, &noteL, &sampleL }) addAndMakeVisible (c);
    }
    else
        for (auto* c : std::initializer_list<juce::Component*> { &lock, &more, &sample, &density, &pattern, &note, &densityL, &patternL, &noteL, &sampleL })
            addAndMakeVisible (c);

    lock.onClick = [this] { store(); };
    density.onValueChange = [this] { store(); };
    pattern.onChange = note.onChange = [this] { store(); };
    refresh();
}

void PieceStrip::refresh()
{
    sample.refresh();
    auto& c = proc.settings.pieces[(size_t) index];
    lock.setToggleState (c.locked, juce::dontSendNotification);
    density.setValue (c.density * 100.0, juce::dontSendNotification);
    densityL.setText ("Densidad " + juce::String (juce::roundToInt (c.density * 100.0f)) + " %", juce::dontSendNotification);
    pattern.setSelectedItemIndex (isKick && c.extra[0] >= 2 ? 3 + c.extra[0] - 2 : c.pattern, juce::dontSendNotification);
    note.setSelectedId (c.note < 0 ? 1 : c.note + 2, juce::dontSendNotification);
    lengthBox.setSelectedItemIndex (c.extra[0], juce::dontSendNotification);
    endBox.setSelectedItemIndex (c.extra[1], juce::dontSendNotification);
    more.setButtonText (MoreOptionsPanel::buttonText (proc, Instrument::Drums, index) + (moreOpen ? U (" ▴") : U (" ▾")));
    setAlpha (c.enabled ? 1.0f : 0.45f);
    repaint();
}

void PieceStrip::store()
{
    auto& c = proc.settings.pieces[(size_t) index];
    const auto before = c;
    c.locked = lock.getToggleState();
    c.density = (float) density.getValue() / 100.0f;
    const int pick = juce::jmax (0, pattern.getSelectedItemIndex());
    if (isKick && pick >= 3) { c.pattern = 0; c.extra[0] = pick - 3 + 2; }
    else
    {
        c.pattern = pick;
        if (isKick) c.extra[0] = 0;
    }
    c.note = note.getSelectedId() <= 1 ? -1 : note.getSelectedId() - 2;
    if (isRiser)
    {
        c.extra[0] = juce::jmax (0, lengthBox.getSelectedItemIndex());
        c.extra[1] = juce::jmax (0, endBox.getSelectedItemIndex());
    }
    if (before.density != c.density || before.pattern != c.pattern || before.extra != c.extra)
        proc.trackSettingsChanged (Instrument::Drums, index);
    proc.settingsChanged();
    refresh();
    if (onChange) onChange();
}

void PieceStrip::setMoreOpen (bool open)
{
    moreOpen = open;
    refresh();
}

void PieceStrip::resized()
{
    auto r = getLocalBounds();
    lock.setBounds (r.removeFromRight (64).withSizeKeepingCentre (64, 28).withY (r.getY() + 16));
    r.removeFromRight (8);
    more.setBounds (r.removeFromRight (juce::jmin (170, r.getWidth() / 4)).withSizeKeepingCentre (juce::jmin (170, r.getWidth() / 4), 28).withY (r.getY() + 16));
    r.removeFromRight (12);
    const int w = r.getWidth();
    if (isRiser)
    {
        placeField (r, lengthL, lengthBox, juce::jmax (140, w * 26 / 100));
        placeField (r, endL, endBox, juce::jmax (140, w * 26 / 100));
        placeField (r, noteL, note, 90);
        placeField (r, sampleL, sample, juce::jmax (110, r.getWidth()));
        return;
    }
    placeField (r, densityL, density, juce::jmax (140, w * 26 / 100));
    placeField (r, patternL, pattern, juce::jmax (120, w * 22 / 100));
    placeField (r, noteL, note, 90);
    placeField (r, sampleL, sample, juce::jmax (110, r.getWidth()));
}

// ============================================================================= KitStrip

KitStrip::KitStrip (RhythmAIProcessor& p) : proc (p), sound (p, Samples::slotForInstrument (Instrument::Drums), false, true)
{
    // El swing está en la barra (uno solo para todo) y los redobles los pone la Parte (Build-up) o cada pieza en Más.
    styleLabel (soundL, "Sonido del kit");
    setHelp (sound, U ("Con qué suena el kit"), U ("Dentro del plugin (cada pieza con su sonido o sample) o en un canal de FL, p. ej. tu FPC, por MIDI."));
    addAndMakeVisible (soundL);
    addAndMakeVisible (sound);
    styleLabel (densityL, "Densidad del kit (al momento)");
    density.setSliderStyle (juce::Slider::LinearHorizontal);
    density.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    density.setRange (-2.0, 2.0, 1.0);
    density.onValueChange = [this]
    {
        proc.setLiveDensity (Instrument::Drums, (int) density.getValue());
        densityL.setText (U ("Densidad del kit: ") + LiveTweaks::densityLabels()[(int) density.getValue() + 2], juce::dontSendNotification);
    };
    setHelp (density, U ("Más o menos golpes en todo el kit, al momento"),
             U ("Quita o añade golpes a todas las piezas de la variación elegida sin regenerar. En el centro, como se generó. La densidad de cada pieza está en su panel."));
    addAndMakeVisible (densityL);
    addAndMakeVisible (density);
    hint.setText (U ("Elige una pieza a la izquierda para ver sus opciones. Aquí ves y arrastras el kit entero."), juce::dontSendNotification);
    hint.setColour (juce::Label::textColourId, Palette::faint);
    hint.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (hint);
    refresh();
}

void KitStrip::refresh()
{
    const int d = proc.getLiveDensity (Instrument::Drums);
    density.setValue (d, juce::dontSendNotification);
    densityL.setText (U ("Densidad del kit: ") + LiveTweaks::densityLabels()[d + 2], juce::dontSendNotification);
    sound.refresh();
}

void KitStrip::resized()
{
    auto r = getLocalBounds();
    placeField (r, densityL, density, 220, 16);
    placeField (r, soundL, sound, 170, 16);
    hint.setBounds (r.withTrimmedTop (16).withHeight (28));
}

// ============================================================================= Inspector

Inspector::Inspector (RhythmAIProcessor& p) : proc (p)
{
    addChildComponent (kit);
    for (int i = 0; i < DrumMap::kNumPieces; ++i) pieces.add (nullptr);
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums) melodic.add (nullptr);
    closeButton.setButtonText (U ("× ocultar"));
    closeButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    closeButton.setColour (juce::TextButton::textColourOffId, Palette::dim);
    setHelp (closeButton, U ("Quitar esta pista de la vista"), U ("Apaga su ojo: el panel y su rejilla dejan de verse. La pista sigue sonando y generándose."));
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addChildComponent (closeButton);
    addMouseListener (this, true);   // un clic en cualquier control del panel la hace la pista activa
    moreOpen = proc.getUserFlag ("masAbierto");
    show (Instrument::Drums, -1);
}

juce::Component* Inspector::stripFor (Instrument t, int p)
{
    if (t == Instrument::Drums && ! juce::isPositiveAndBelow (p, pieces.size())) return &kit;
    if (t == Instrument::Drums)
    {
        if (pieces[p] == nullptr)
        {
            auto* s = new PieceStrip (proc, p);
            s->onChange = [this] { if (more != nullptr) more->load(); if (onChange) onChange(); };
            s->onMore = [this] { toggleMore(); };
            pieces.set (p, s);
            addChildComponent (s);
        }
        return pieces[p];
    }
    const int m = (int) t - 1;   // mismo orden que allInstruments(), sin la percusión
    if (! juce::isPositiveAndBelow (m, melodic.size())) return &kit;
    if (melodic[m] == nullptr)
    {
        auto* s = new InstrumentStrip (proc, t);
        s->onChange = [this] { if (more != nullptr) more->load(); if (onChange) onChange(); };
        s->onMore = [this] { toggleMore(); };
        melodic.set (m, s);
        addChildComponent (s);
    }
    return melodic[m];
}

void Inspector::show (Instrument t, int p)
{
    type = t;
    piece = t == Instrument::Drums ? p : -1;
    auto* next = stripFor (type, piece);
    for (auto* c : getChildren())
        if (c != &closeButton && c != more.get()) c->setVisible (c == next);
    current = next;
    rebuildMore();
    if (auto* ps = dynamic_cast<PieceStrip*> (next)) ps->refresh();
    else if (auto* is = dynamic_cast<InstrumentStrip*> (next)) is->refresh();
    else kit.refresh();
    resized();
    repaint();
}

int Inspector::idealHeight() const
{
    return stripH + (more != nullptr ? more->idealHeight() + 8 : 0);
}

void Inspector::toggleMore()
{
    moreOpen = ! moreOpen;
    proc.setUserFlag ("masAbierto", moreOpen);
    rebuildMore();
}

void Inspector::moreChanged()
{
    // Lo de Más se aplica al momento, como el resto del panel.
    if (type == Instrument::Drums && piece >= 0) proc.trackSettingsChanged (Instrument::Drums, piece);
    else proc.trackSettingsChanged (type);
    proc.settingsChanged();
    if (auto* ps = dynamic_cast<PieceStrip*> (current)) ps->refresh();
    else if (auto* is = dynamic_cast<InstrumentStrip*> (current)) is->refresh();
    if (onChange) onChange();
}

void Inspector::rebuildMore()
{
    const int before = idealHeight();
    more.reset();
    const bool can = MoreOptionsPanel::hasOptions (type, piece);
    if (moreOpen && can)
    {
        more = std::make_unique<MoreOptionsPanel> (proc, type, piece, [this] { moreChanged(); });
        more->onLayoutChange = [this] { resized(); if (onLayoutChange) onLayoutChange(); };
        addAndMakeVisible (*more);
    }
    if (auto* ps = dynamic_cast<PieceStrip*> (current)) ps->setMoreOpen (more != nullptr);
    else if (auto* is = dynamic_cast<InstrumentStrip*> (current)) is->setMoreOpen (more != nullptr);
    resized();
    if (idealHeight() != before && onLayoutChange) onLayoutChange();
}

void Inspector::setFocused (bool f) { if (f != focused) { focused = f; repaint(); } }
void Inspector::setClosable (bool c) { if (c != closeButton.isVisible()) { closeButton.setVisible (c); resized(); } }

void Inspector::mouseDown (const juce::MouseEvent& e)
{
    if (e.originalComponent != &closeButton && onFocus) onFocus();
}

void Inspector::refresh()
{
    kit.refresh();
    for (auto* s : pieces) if (s != nullptr) s->refresh();
    for (auto* m : melodic) if (m != nullptr) m->refresh();
    if (more != nullptr) more->load();
    repaint();
}

void Inspector::paint (juce::Graphics& g)
{
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    const auto colour = Palette::colourFor (type, piece);
    if (focused && closeButton.isVisible())
    {
        g.setColour (colour.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 10.0f, 1.5f);
    }
    auto t = getLocalBounds().withHeight (stripH).reduced (14, 0).removeFromLeft (titleW - 14);
    g.setColour (colour);
    g.fillEllipse ((float) t.getX(), t.getCentreY() - 5.0f, 10.0f, 10.0f);
    const bool enabled = type == Instrument::Drums ? (piece < 0 || proc.settings.pieces[(size_t) piece].enabled)
                                                   : proc.settings.instruments[(size_t) type].enabled;
    const juce::String name = type == Instrument::Drums ? (piece >= 0 ? DrumMap::all()[(size_t) piece].label : U ("Percusión")) : infoFor (type).label;
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (name, t.withTrimmedLeft (18).withTrimmedBottom (enabled ? 0 : 14), juce::Justification::centredLeft, true);
    if (! enabled)
    {
        g.setColour (Palette::faint);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Apagada", t.withTrimmedLeft (18).withTrimmedTop (22), juce::Justification::centredLeft, true);
    }
}

void Inspector::resized()
{
    auto all = getLocalBounds();
    auto top = all.removeFromTop (stripH);
    auto r = top.reduced (14, 8).withTrimmedLeft (titleW - 14);
    if (closeButton.isVisible())
    {
        closeButton.setBounds (getWidth() - 88, 2, 84, 20);
        r.removeFromRight (78);
    }
    if (current != nullptr) current->setBounds (r);
    if (more != nullptr) more->setBounds (all.reduced (14, 0).withTrimmedBottom (8));
}

// ============================================================================= TrackList

TrackList::TrackList (RhythmAIProcessor& p) : proc (p)
{
    auto addRow = [this] (Row r)
    {
        rows.push_back (r);
        if (r.header || ! r.hasSwitch) { switches.add (nullptr); return; }
        auto* sw = switches.add (new juce::ToggleButton());
        sw->setColour (juce::ToggleButton::tickColourId, Palette::colourFor (r.type, r.piece));
        sw->setTooltip (U ("Activa o apaga esta pista: entra o sale al momento en las variaciones."));
        const auto type = r.type;
        const int piece = r.piece;
        sw->onClick = [this, sw, type, piece]
        {
            if (type == Instrument::Drums) proc.settings.pieces[(size_t) piece].enabled = sw->getToggleState();
            else proc.settings.instruments[(size_t) type].enabled = sw->getToggleState();
            proc.trackSettingsChanged (type, piece, true);
            repaint();
            if (onChange) onChange();
        };
        addAndMakeVisible (sw);
    };

    setHelpOnly (*this, U ("Pulsa el nombre de una pista para verla y editarla. Para ver otras detrás, usa \"Ver de fondo\" encima de la rejilla. El interruptor la activa o apaga al momento. Suelta un audio encima para escucharla con él."));
    Row h; h.header = true; h.label = U ("PERCUSIÓN"); addRow (h);
    Row kitRow; kitRow.label = "Kit completo"; kitRow.hasSwitch = false; addRow (kitRow);
    for (int i = 0; i < DrumMap::kNumPieces; ++i)
        if (! Palette::isRiserPiece (i))
        {
            Row r; r.label = DrumMap::all()[(size_t) i].label; r.piece = i; addRow (r);
        }
    Row m; m.header = true; m.label = U ("MELÓDICOS"); addRow (m);
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums)
        {
            Row r; r.label = info.label; r.type = info.type; addRow (r);
        }
    Row fx; fx.header = true; fx.label = "FX"; addRow (fx);
    for (int i = 0; i < DrumMap::kNumPieces; ++i)
        if (Palette::isRiserPiece (i))
        {
            Row r; r.label = DrumMap::all()[(size_t) i].label; r.piece = i; addRow (r);
        }

    showAllButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    showAllButton.setColour (juce::TextButton::textColourOffId, Palette::dim);
    showAllButton.setTooltip (U ("Cada género enseña solo sus pistas. Aquí ves también las que no suele usar."));
    showAllButton.onClick = [this] { showAll = ! showAll; refresh(); };
    addChildComponent (showAllButton);
    refresh();
}

bool TrackList::usedByGenre (const Row& r) const
{
    if (r.type == Instrument::Drums && r.piece < 0) return true;
    return genreUses (proc.settings.style, r.type, r.piece);
}

void TrackList::updateVisibility()
{
    visible.assign (rows.size(), true);
    hiddenCount = 0;
    auto isKit = [] (const Row& r) { return ! r.header && r.type == Instrument::Drums && r.piece < 0; };
    // Una pista se ve si el género la usa, si está encendida (nunca se genera nada oculto) o con "Mostrar".
    for (size_t i = 0; i < rows.size(); ++i)
        if (! rows[i].header && ! isKit (rows[i]))
        {
            const bool used = usedByGenre (rows[i]), on = isEnabled (rows[i]);
            visible[i] = showAll || used || on;
            if (! used && ! on) ++hiddenCount;
        }
    // Cabeceras y "Kit completo": solo si se ve alguna pista de su grupo.
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].header || isKit (rows[i]))
        {
            bool any = false;
            for (size_t j = i + 1; j < rows.size() && ! rows[j].header; ++j)
                if (! isKit (rows[j]) && visible[j]) any = true;
            visible[i] = any;
        }
}

int TrackList::rowY (int index) const
{
    int y = 4;
    for (int i = 0; i < index; ++i)
        if (visible.empty() || visible[(size_t) i]) y += rows[(size_t) i].header ? headerH : rowH;
    return y;
}

int TrackList::rowAt (int y) const
{
    for (int i = 0; i < (int) rows.size(); ++i)
    {
        if (! visible.empty() && ! visible[(size_t) i]) continue;
        const int top = rowY (i), h = rows[(size_t) i].header ? headerH : rowH;
        if (y >= top && y < top + h) return rows[(size_t) i].header ? -1 : i;
    }
    return -1;
}

int TrackList::idealHeight() const { return rowY ((int) rows.size()) + 8 + (showAllButton.isVisible() ? buttonH + 4 : 0); }

int TrackList::slotFor (const Row& r) const
{
    if (r.type == Instrument::Drums) return r.piece >= 0 ? Samples::slotForPiece (r.piece) : -1;
    return Samples::slotForInstrument (r.type);
}

bool TrackList::isTrackOn (Instrument t, int piece) const
{
    Row r;
    r.type = t;
    r.piece = t == Instrument::Drums ? piece : -1;
    return isEnabled (r);
}

juce::Rectangle<int> TrackList::muteBounds (int index) const
{
    return { getWidth() - 70, rowY (index) + (rowH - 18) / 2, 20, 18 };
}

bool TrackList::isEnabled (const Row& r) const
{
    if (r.type == Instrument::Drums)
    {
        if (r.piece >= 0) return proc.settings.pieces[(size_t) r.piece].enabled;
        for (int i = 0; i < DrumMap::kNumPieces; ++i)
            if (proc.settings.pieces[(size_t) i].enabled && ! Palette::isRiserPiece (i)) return true;
        return false;
    }
    return proc.settings.instruments[(size_t) r.type].enabled;
}

void TrackList::refresh()
{
    const int oldHeight = idealHeight();
    const auto oldVisible = visible;
    updateVisibility();
    for (int i = 0; i < (int) rows.size(); ++i)
        if (auto* sw = switches[i]) sw->setToggleState (isEnabled (rows[(size_t) i]), juce::dontSendNotification);

    const auto genre = genreFor (proc.settings.style).name;
    showAllButton.setVisible (showAll || hiddenCount > 0);
    showAllButton.setButtonText (showAll ? U ("Ocultar las que no usa ") + genre
                                         : U ("Mostrar las ") + juce::String (hiddenCount) + U (" que no usa ") + genre);

    if (visible != oldVisible)
    {
        resized();
        // Si la pista abierta se ha ocultado, se abre la primera que se vea.
        for (size_t i = 0; i < rows.size(); ++i)
            if (! rows[i].header && rows[i].type == selType && rows[i].piece == selPiece && ! visible[i])
            {
                for (size_t j = 0; j < rows.size(); ++j)
                    if (visible[j] && ! rows[j].header)
                    {
                        setSelected (rows[j].type, rows[j].piece);
                        if (onSelect) onSelect (rows[j].type, rows[j].piece);
                        break;
                    }
                break;
            }
    }
    if (idealHeight() != oldHeight && onLayoutChange) onLayoutChange();
    repaint();
}

void TrackList::setSelected (Instrument t, int piece)
{
    selType = t;
    selPiece = t == Instrument::Drums ? piece : -1;
    repaint();
}

void TrackList::paint (juce::Graphics& g)
{
    for (int i = 0; i < (int) rows.size(); ++i)
    {
        if (! visible.empty() && ! visible[(size_t) i]) continue;
        auto& r = rows[(size_t) i];
        juce::Rectangle<int> b (0, rowY (i), getWidth(), r.header ? headerH : rowH);
        if (r.header)
        {
            g.setColour (Palette::faint);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (r.label, b.withTrimmedLeft (12).withTrimmedTop (8), juce::Justification::centredLeft);
            continue;
        }
        const bool selected = r.type == selType && r.piece == selPiece;
        auto rr = b.reduced (0, 1).toFloat();
        if (selected || i == hoverRow)
        {
            g.setColour (i == hoverRow ? Palette::accent.withAlpha (0.18f) : Palette::cell);
            g.fillRoundedRectangle (rr, 8.0f);
        }
        const bool on = isEnabled (r);
        const auto colour = Palette::colourFor (r.type, r.piece);
        g.setColour (colour.withAlpha (on ? 1.0f : 0.35f));
        g.fillRoundedRectangle (10.0f, rr.getCentreY() - 8.0f, 3.0f, 16.0f, 1.5f);
        g.setColour (on ? Palette::text : Palette::dim);
        g.setFont (juce::FontOptions (13.5f, selected ? juce::Font::bold : juce::Font::plain));
        auto textArea = b.withTrimmedLeft (22).withTrimmedRight (74);
        // Mute: solo en las pistas activas.
        if (on)
        {
            const bool muted = proc.isMuted (r.type, r.piece);
            const auto mb = muteBounds (i).toFloat();
            if (muted)
            {
                g.setColour (juce::Colour (0xffe0a040));
                g.fillRoundedRectangle (mb, 4.0f);
            }
            else
            {
                g.setColour (Palette::line);
                g.drawRoundedRectangle (mb.reduced (0.5f), 4.0f, 1.0f);
            }
            g.setColour (muted ? juce::Colours::black : Palette::dim);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText ("M", mb, juce::Justification::centred);
            g.setColour (Palette::text);
            g.setFont (juce::FontOptions (13.5f, selected ? juce::Font::bold : juce::Font::plain));
            if (muted) g.setColour (Palette::dim);
        }
        // Audio propio cargado: etiqueta pequeña con su nombre.
        if (const int slot = r.type == Instrument::Drums && r.piece < 0 ? Samples::slotForInstrument (Instrument::Drums) : slotFor (r); slot >= 0)
            if (proc.getSoundSource (slot) != RhythmAIProcessor::SoundInternal)
            {
                auto tag = textArea.removeFromRight (juce::jmin (70, textArea.getWidth() / 2)).reduced (2, 7);
                g.setColour (Palette::line);
                g.drawRoundedRectangle (tag.toFloat(), 4.0f, 1.0f);
                g.setColour (Palette::dim);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (proc.getSoundSource (slot) == RhythmAIProcessor::SoundFl ? U ("FL") : juce::File (proc.soundLabel (slot)).getFileNameWithoutExtension(),
                            tag.reduced (4, 0), juce::Justification::centred, true);
                g.setColour (on ? Palette::text : Palette::dim);
                g.setFont (juce::FontOptions (13.5f, selected ? juce::Font::bold : juce::Font::plain));
            }
        g.drawText (r.label, textArea, juce::Justification::centredLeft, true);
    }
}

void TrackList::resized()
{
    for (int i = 0; i < (int) rows.size(); ++i)
        if (auto* sw = switches[i])
        {
            sw->setVisible (visible.empty() || visible[(size_t) i]);
            sw->setBounds (getWidth() - 42, rowY (i) + (rowH - 22) / 2, 36, 22);
        }
    showAllButton.setBounds (6, rowY ((int) rows.size()) + 4, juce::jmax (0, getWidth() - 12), buttonH);
}

void TrackList::mouseDown (const juce::MouseEvent& e)
{
    const int i = rowAt (e.y);
    if (i < 0) return;
    auto& r = rows[(size_t) i];
    if (isEnabled (r) && muteBounds (i).expanded (2).contains (e.getPosition()))
    {
        proc.setMuted (r.type, r.piece, ! proc.isMuted (r.type, r.piece));
        repaint();
        return;
    }
    setSelected (r.type, r.piece);
    if (onSelect) onSelect (r.type, r.piece);
}

bool TrackList::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (Samples::isAudioFile (f)) return true;
    return false;
}

void TrackList::filesDropped (const juce::StringArray& files, int, int y)
{
    const int i = rowAt (y);
    hoverRow = -1;
    if (i >= 0)
        if (const int slot = slotFor (rows[(size_t) i]); slot >= 0)
            for (auto& f : files)
                if (Samples::isAudioFile (f))
                {
                    proc.loadSample (slot, juce::File (f));
                    break;
                }
    repaint();
    if (onChange) onChange();
}

// ============================================================================= VariationCards

juce::Rectangle<int> VariationCards::cardBounds (int index) const
{
    const int n = (int) proc.getVariations().size();
    const int w = n > 0 ? juce::jmax (cardW, (getWidth() - gap * (n - 1)) / n) : cardW;
    return { index * (w + gap), 0, w, getHeight() };
}

int VariationCards::idealWidth (int visibleWidth) const
{
    const int n = (int) proc.getVariations().size();
    return juce::jmax (visibleWidth, n * cardW + juce::jmax (0, n - 1) * gap);
}

void VariationCards::paint (juce::Graphics& g)
{
    auto& vars = proc.getVariations();
    for (int i = 0; i < (int) vars.size(); ++i)
    {
        auto& v = vars[(size_t) i];
        const bool sel = i == proc.getSelectedIndex();
        auto b = cardBounds (i).toFloat().reduced (0.5f);
        g.setColour (sel ? Palette::cell : Palette::panel);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (sel ? Palette::accent : Palette::line);
        g.drawRoundedRectangle (b, 10.0f, sel ? 1.5f : 1.0f);

        auto inner = cardBounds (i).reduced (12, 8);
        g.setColour (Palette::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1) + ". " + v.name, inner.removeFromTop (17), juce::Justification::centredLeft, true);
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (v.description, inner.removeFromTop (15), juce::Justification::centredLeft, true);

        // Miniatura: cuántas notas empiezan en cada semicorchea (todas las pistas).
        auto mini = inner.withTrimmedTop (4).toFloat();
        const int cells = juce::jmax (1, v.totalSteps() / kSixteenth);
        std::vector<int> count ((size_t) cells, 0);
        int most = 1;
        for (auto& t : v.tracks)
            for (auto& n : t.notes)
            {
                const int c = juce::jlimit (0, cells - 1, n.step / kSixteenth);
                most = juce::jmax (most, ++count[(size_t) c]);
            }
        const float bw = mini.getWidth() / (float) cells;
        g.setColour (sel ? Palette::accent : Palette::faint.withAlpha (0.7f));
        for (int c = 0; c < cells; ++c)
            if (count[(size_t) c] > 0)
            {
                const float h = juce::jmax (2.0f, mini.getHeight() * count[(size_t) c] / (float) most);
                g.fillRoundedRectangle (mini.getX() + c * bw, mini.getBottom() - h, juce::jmax (1.0f, bw - 1.0f), h, 1.0f);
            }
    }
}

void VariationCards::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) proc.getVariations().size(); ++i)
        if (cardBounds (i).contains (e.getPosition()))
        {
            proc.select (i);
            repaint();
            if (onPick) onPick();
            return;
        }
}

// ----------------------------------------------------------------------------- Panel de variaciones

VariationsPanel::VariationsPanel (RhythmAIProcessor& p) : proc (p)
{
    viewport.setViewedComponent (&cards, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
    pinned = ! proc.getUserFlag ("variacionesSinFijar");
    open = pinned;
    pinButton.setClickingTogglesState (true);
    pinButton.setToggleState (pinned, juce::dontSendNotification);
    pinButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    pinButton.setColour (juce::TextButton::buttonOnColourId, Palette::accent.withAlpha (0.18f));
    pinButton.setColour (juce::TextButton::textColourOnId, Palette::accent);
    pinButton.setColour (juce::TextButton::textColourOffId, Palette::dim);
    setHelp (pinButton, U ("Fijar las variaciones abajo"),
             U ("Fijadas: siempre a la vista. Sin fijar: se pliegan en esta barra y dejan más sitio a la rejilla; un clic en la barra las abre y se cierran al elegir una."));
    pinButton.onClick = [this]
    {
        pinned = pinButton.getToggleState();
        proc.setUserFlag ("variacionesSinFijar", ! pinned);
        setOpen (pinned);
    };
    addAndMakeVisible (pinButton);
    cards.onPick = [this] { if (! pinned) setOpen (false); };
    setHelpOnly (cards, U ("Pulsa una tarjeta para escuchar y editar esa variación. Las barras enseñan dónde caen las notas."));
    setHelpOnly (*this, U ("Variaciones: pulsa la barra para abrirlas o plegarlas. Con la chincheta quedan fijas."));
    refresh();
}

int VariationsPanel::idealHeight() const { return open ? barH + cardsH + 8 : barH; }

void VariationsPanel::setOpen (bool o)
{
    if (o == open) { refresh(); return; }
    open = o;
    viewport.setVisible (open);
    refresh();
    if (onLayoutChange) onLayoutChange();
}

void VariationsPanel::refresh()
{
    pinButton.setButtonText (pinned ? U ("Fijada abajo") : U ("Fijar"));
    viewport.setVisible (open);
    const int w = viewport.getMaximumVisibleWidth();
    const int ideal = cards.idealWidth (w);
    cards.setSize (ideal, cardsH - (ideal > w ? 8 : 0));
    cards.repaint();
    repaint();
}

void VariationsPanel::paint (juce::Graphics& g)
{
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    auto bar = getLocalBounds().removeFromTop (barH).reduced (12, 0).withTrimmedRight (pinButton.getWidth() + 8);
    // Triángulo: abierto o plegado.
    juce::Path tri;
    const float cx = (float) bar.getX() + 5.0f, cy = (float) bar.getCentreY();
    if (open) tri.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.5f);
    else tri.addTriangle (cx - 2.5f, cy - 4.5f, cx - 2.5f, cy + 4.5f, cx + 3.5f, cy);
    g.setColour (Palette::dim);
    g.fillPath (tri);
    bar.removeFromLeft (16);
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawText (U ("Variaciones"), bar.removeFromLeft (92), juce::Justification::centredLeft);
    g.setColour (Palette::dim);
    g.setFont (juce::FontOptions (12.0f));
    juce::String hint;
    auto& vars = proc.getVariations();
    const int sel = proc.getSelectedIndex();
    if (vars.empty()) hint = U ("todavía no hay: pulsa Generar");
    else if (! open && juce::isPositiveAndBelow (sel, (int) vars.size()))
        hint = juce::String (sel + 1) + ". " + vars[(size_t) sel].name + U ("  ·  clic para ver las ") + juce::String ((int) vars.size());
    else hint = U ("clic en una tarjeta para elegirla");
    g.drawText (hint, bar, juce::Justification::centredLeft, true);

    // Chincheta junto al botón.
    auto pin = juce::Rectangle<float> ((float) pinButton.getX() - 16.0f, (float) pinButton.getY() + 3.0f, 12.0f, 14.0f);
    g.setColour (pinned ? Palette::accent : Palette::dim);
    g.fillEllipse (pin.getX() + 2.0f, pin.getY(), 8.0f, 8.0f);
    g.drawLine (pin.getCentreX(), pin.getY() + 7.0f, pin.getCentreX(), pin.getBottom(), 1.5f);
}

void VariationsPanel::resized()
{
    pinButton.setBounds (getWidth() - 112, 4, 104, barH - 8);
    viewport.setBounds (getLocalBounds().withTrimmedTop (barH).reduced (10, 0).withTrimmedBottom (8));
    refresh();
}

void VariationsPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.y < barH && ! pinned) setOpen (! open);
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
            if (p.note == DrumMap::kRiserNote) continue;   // el riser va aparte (grupo FX)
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

TrackView::TrackView (RhythmAIProcessor& p) : proc (p)
{
    for (auto* sb : { &hbar, &vbar })
    {
        sb->setAutoHide (false);
        sb->addListener (this);
        addChildComponent (sb);
    }
    allButton.setClickingTogglesState (true);
    allButton.onClick = [this]
    {
        if (onAllChanged) onAllChanged (allButton.getToggleState());
        else setAllMode (allButton.getToggleState());
    };
    zoomOut.onClick = [this] { zoomBy (0.8, 1.0, gridArea().getCentre()); };
    zoomIn.onClick = [this] { zoomBy (1.25, 1.0, gridArea().getCentre()); };
    fitButton.onClick = [this] { fit(); };
    setHelp (allButton, U ("Ver todas las pistas a la vez"), U ("Apila percusión, bajo, acordes, lead... en el mismo tiempo. Clic en una pista para abrirla y editarla."));
    setHelp (zoomOut, U ("Alejar (Ctrl + rueda)"), U ("Ctrl + rueda acerca o aleja en el tiempo; Ctrl + Mayús + rueda cambia el alto de las filas."));
    setHelp (zoomIn, U ("Acercar (Ctrl + rueda)"), U ("Ctrl + rueda acerca o aleja en el tiempo; Ctrl + Mayús + rueda cambia el alto de las filas."));
    setHelp (fitButton, U ("Ver todo el loop"), U ("Quita el zoom. También con doble clic en la regla de compases."));
    for (auto* b : { &allButton, &zoomOut, &zoomIn, &fitButton }) addAndMakeVisible (b);

    for (int n : kGridChoices) gridBox.addItem (juce::String (n) + U (" pasos"), n);
    gridBox.setSelectedId (validStepsPerBar (proc.settings.stepsPerBar), juce::dontSendNotification);
    gridBox.onChange = [this]
    {
        const int n = validStepsPerBar (gridBox.getSelectedId());
        if (n == proc.settings.stepsPerBar) return;
        proc.settings.stepsPerBar = n;
        juce::Component::SafePointer<TrackView> safe (this);
        if (onGridChanged) onGridChanged();
        if (safe != nullptr) safe->repaint();
    };
    setHelp (gridBox, U ("Pasos por compás"),
             U ("La rejilla para poner, mover y alargar notas, y la del patrón al generar: 4 negras, 8 corcheas, 12 tresillos de corchea, "
                "16 semicorcheas, 24 tresillos de semicorchea, 32 fusas, 48 tresillos de fusa, 96 libre. Las notas que ya hay no se mueven; "
                "pulsa Generar para que el patrón siga la rejilla nueva. Alt al arrastrar = paso fino."));
    addAndMakeVisible (gridBox);
}

void TrackView::syncGrid()
{
    const int n = validStepsPerBar (proc.settings.stepsPerBar);
    if (gridBox.getSelectedId() != n) gridBox.setSelectedId (n, juce::dontSendNotification);
    repaint();
}

void TrackView::setInstrument (Instrument t, int piece)
{
    type = t;
    pieceIndex = t == Instrument::Drums ? piece : -1;
    allMode = false;
    allButton.setToggleState (false, juce::dontSendNotification);
    resized();
    repaint();
}

void TrackView::setToolsVisible (bool v)
{
    toolsVisible = v;
    for (auto* b : { &allButton, &zoomOut, &zoomIn, &fitButton }) b->setVisible (v);
    gridBox.setVisible (v);
    repaint();
}

void TrackView::setFocused (bool f) { if (f != focused) { focused = f; repaint(); } }

void TrackView::setHorizontal (double zx, double sx)
{
    auto& z = zoom();
    if (std::abs (z.x - zx) < 1.0e-9 && std::abs (z.scrollX - sx) < 0.5) return;
    z.x = zx;
    z.scrollX = sx;
    resized();
    clampScroll();
    syncScrollBars();
    repaint();
}

void TrackView::notifyHorizontal()
{
    if (onHorizontal) onHorizontal (zoom().x, zoom().scrollX);
}

void TrackView::setAllMode (bool on)
{
    allMode = on;
    allButton.setToggleState (on, juce::dontSendNotification);
    resized();
    repaint();
}

TrackView::Zoom& TrackView::zoom() { return zooms[zoomKey()]; }
const TrackView::Zoom& TrackView::zoom() const
{
    static const Zoom none;
    auto it = zooms.find (zoomKey());
    return it != zooms.end() ? it->second : none;
}

juce::Rectangle<int> TrackView::gridArea() const
{
    auto r = getLocalBounds().withTrimmedLeft (labelWidth).withTrimmedTop (rulerH);
    if (zoom().x > 1.001) r.removeFromBottom (barSize + 2);
    if (zoom().y > 1.001) r.removeFromRight (barSize + 2);
    return r.reduced (2);
}

void TrackView::resized()
{
    auto top = getLocalBounds().removeFromTop (rulerH).reduced (2, 2);
    fitButton.setBounds (top.removeFromRight (58));
    top.removeFromRight (3);
    zoomIn.setBounds (top.removeFromRight (24));
    top.removeFromRight (2);
    zoomOut.setBounds (top.removeFromRight (24));
    top.removeFromRight (3);
    allButton.setBounds (top.removeFromRight (56));
    top.removeFromRight (3);
    gridBox.setBounds (top.removeFromRight (92));
    const bool h = zoom().x > 1.001, v = zoom().y > 1.001;
    auto area = gridArea();
    hbar.setVisible (h);
    vbar.setVisible (v);
    if (h) hbar.setBounds (area.getX(), getHeight() - barSize - 2, area.getWidth(), barSize);
    if (v) vbar.setBounds (getWidth() - barSize - 2, area.getY(), barSize, area.getHeight());
    syncScrollBars();
}

int TrackView::currentCols() const
{
    auto* v = proc.getSelected();
    return v != nullptr ? juce::jmax (1, v->totalSteps()) : kStepsPerBar;
}

int TrackView::currentRows() const
{
    auto* v = proc.getSelected();
    if (v == nullptr) return 1;
    if (allMode) return 1;
    const Track* t = v->find (type);
    return t != nullptr ? juce::jmax (1, (int) rows (*v, *t).size()) : 1;
}

TrackView::Geo TrackView::geometry (int cols, int nrows) const
{
    Geo g;
    g.area = gridArea();
    const auto& z = zoom();
    g.colW = g.area.getWidth() * z.x / juce::jmax (1, cols);
    g.rowH = (float) (g.area.getHeight() * z.y / juce::jmax (1, nrows));
    g.x0 = (float) (g.area.getX() - z.scrollX);
    g.y0 = (float) (g.area.getY() - z.scrollY);
    return g;
}

void TrackView::clampScroll()
{
    auto& z = zoom();
    auto area = gridArea();
    z.scrollX = juce::jlimit (0.0, juce::jmax (0.0, area.getWidth() * (z.x - 1.0)), z.scrollX);
    z.scrollY = juce::jlimit (0.0, juce::jmax (0.0, area.getHeight() * (z.y - 1.0)), z.scrollY);
}

void TrackView::syncScrollBars()
{
    const juce::ScopedValueSetter<bool> guard (syncing, true);
    auto area = gridArea();
    const auto& z = zoom();
    hbar.setRangeLimits (0.0, area.getWidth() * z.x, juce::dontSendNotification);
    hbar.setCurrentRange (z.scrollX, area.getWidth(), juce::dontSendNotification);
    vbar.setRangeLimits (0.0, area.getHeight() * z.y, juce::dontSendNotification);
    vbar.setCurrentRange (z.scrollY, area.getHeight(), juce::dontSendNotification);
}

void TrackView::scrollBarMoved (juce::ScrollBar* sb, double start)
{
    if (syncing) return;
    if (sb == &hbar) zoom().scrollX = start; else zoom().scrollY = start;
    clampScroll();
    repaint();
    if (sb == &hbar) notifyHorizontal();
}

void TrackView::zoomBy (double fx, double fy, juce::Point<int> anchor)
{
    auto& z = zoom();
    auto before = gridArea();
    const double ax = anchor.x - before.getX(), ay = anchor.y - before.getY();
    const double contentX = (z.scrollX + ax) / juce::jmax (1.0, before.getWidth() * z.x);    // 0..1 en el contenido
    const double contentY = (z.scrollY + ay) / juce::jmax (1.0, before.getHeight() * z.y);
    z.x = juce::jlimit (1.0, 32.0, z.x * fx);
    z.y = juce::jlimit (1.0, 8.0, z.y * fy);
    if (std::abs (fy - 1.0) > 1.0e-9) z.autoY = false;   // el alto lo elige el usuario
    resized();                                       // las barras aparecen o desaparecen y cambian el área
    auto after = gridArea();
    z.scrollX = contentX * after.getWidth() * z.x - ax;
    z.scrollY = contentY * after.getHeight() * z.y - ay;
    clampScroll();
    syncScrollBars();
    repaint();
    if (std::abs (fx - 1.0) > 1.0e-9) notifyHorizontal();
}

void TrackView::fit()
{
    zoom() = Zoom();
    resized();
    repaint();
    notifyHorizontal();
}

int TrackView::rowAt (int y, int nrows) const
{
    auto g = geometry (currentCols(), nrows);
    return (int) std::floor ((y - g.y0) / g.rowH);
}

void TrackView::paintRuler (juce::Graphics& g, const Geo& geo, int cols)
{
    auto ruler = juce::Rectangle<int> (geo.area.getX(), 0, geo.area.getWidth(), rulerH);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (toolsVisible ? ruler.withRight (gridBox.getX() - 4) : ruler);
    g.setFont (juce::FontOptions (11.0f));
    const double barW = geo.colW * kStepsPerBar;
    for (int c = 0; c < cols; c += kStepsPerBeat)
    {
        const float x = (float) (geo.x0 + c * geo.colW);
        const bool bar = c % kStepsPerBar == 0;
        if (! bar && geo.colW * kStepsPerBeat < 26) continue;
        g.setColour (bar ? Palette::text : Palette::faint);
        g.drawLine (x, (float) rulerH - (bar ? 8 : 5), x, (float) rulerH - 1, 1.0f);
        if (bar || barW > 160)
        {
            const auto txt = bar ? juce::String (c / kStepsPerBar + 1) : juce::String (c / kStepsPerBar + 1) + "." + juce::String ((c % kStepsPerBar) / kStepsPerBeat + 1);
            g.drawText (txt, (int) x + 3, 2, 40, rulerH - 6, juce::Justification::centredLeft);
        }
    }
}

std::vector<TrackView::Lane> TrackView::lanes (const Variation& v, const Geo& geo) const
{
    std::vector<Lane> out;
    if (auto* d = v.find (Instrument::Drums))
    {
        const bool kit = std::any_of (d->notes.begin(), d->notes.end(), [] (const Note& n) { return n.pitch != DrumMap::kRiserNote; });
        if (kit) out.push_back ({ Instrument::Drums, -1, U ("Percusión") });
    }
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums)
            if (auto* t = v.find (info.type); t != nullptr && ! t->notes.empty())
                out.push_back ({ info.type, -1, info.label });
    if (auto* d = v.find (Instrument::Drums))
        if (std::any_of (d->notes.begin(), d->notes.end(), [] (const Note& n) { return n.pitch == DrumMap::kRiserNote; }))
            out.push_back ({ Instrument::Drums, DrumMap::indexForNote (DrumMap::kRiserNote), "Riser" });

    // La percusión ocupa el doble que el resto.
    float weights = 0;
    for (auto& l : out) weights += (l.type == Instrument::Drums && l.piece < 0) ? 2.0f : 1.0f;
    const float total = geo.rowH;   // en la vista Todas, rowH es el alto de todo el contenido
    float y = geo.y0;
    for (auto& l : out)
    {
        l.h = total * ((l.type == Instrument::Drums && l.piece < 0) ? 2.0f : 1.0f) / juce::jmax (1.0f, weights);
        l.y = y;
        y += l.h;
    }
    return out;
}

void TrackView::paintAll (juce::Graphics& g, const Variation& v)
{
    const int cols = v.totalSteps();
    auto geo = geometry (cols, 1);
    auto list = lanes (v, geo);
    if (list.empty())
    {
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (U ("No hay pistas en esta variación. Activa alguna a la izquierda y pulsa Generar."), getLocalBounds(), juce::Justification::centred);
        return;
    }
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (geo.area);
        for (size_t i = 0; i < list.size(); ++i)
        {
            auto& l = list[i];
            g.setColour (i % 2 == 0 ? Palette::cell : Palette::cell.darker (0.15f));
            g.fillRect (juce::Rectangle<float> ((float) geo.area.getX(), l.y, (float) geo.area.getWidth(), l.h - 1));
        }
        for (int c = 0; c <= cols; c += kStepsPerBeat)
        {
            const bool bar = c % kStepsPerBar == 0;
            const float x = (float) (geo.x0 + c * geo.colW);
            g.setColour (bar ? Palette::dim : Palette::bg.withAlpha (0.6f));
            g.drawLine (x, (float) geo.area.getY(), x, (float) geo.area.getBottom(), bar ? 1.5f : 1.0f);
        }
        for (auto& l : list)
        {
            auto* t = v.find (l.type);
            if (t == nullptr) continue;
            const auto colour = Palette::colourFor (l.type, l.piece);
            std::vector<int> pitches;
            for (auto& n : t->notes)
            {
                const bool riser = n.pitch == DrumMap::kRiserNote && l.type == Instrument::Drums;
                if (l.type == Instrument::Drums && (l.piece >= 0) != riser) continue;
                if (std::find (pitches.begin(), pitches.end(), n.pitch) == pitches.end()) pitches.push_back (n.pitch);
            }
            if (pitches.empty()) continue;
            std::sort (pitches.begin(), pitches.end());
            const int lo = pitches.front(), hi = pitches.back();
            const float inner = l.h - 6;
            for (auto& n : t->notes)
            {
                const bool riser = n.pitch == DrumMap::kRiserNote && l.type == Instrument::Drums;
                if (l.type == Instrument::Drums && (l.piece >= 0) != riser) continue;
                float y, h;
                if (l.type == Instrument::Drums)
                {
                    // Percusión: una franja por pieza, en el orden de la nota.
                    const int idx = (int) std::distance (pitches.begin(), std::find (pitches.begin(), pitches.end(), n.pitch));
                    h = inner / (float) pitches.size();
                    y = l.y + 3 + (float) ((int) pitches.size() - 1 - idx) * h;
                }
                else
                {
                    const float span = (float) juce::jmax (1, hi - lo);
                    h = juce::jlimit (2.0f, 6.0f, inner / (span + 1));
                    y = l.y + 3 + (hi - n.pitch) / span * (inner - h);
                }
                g.setColour (colour.withAlpha (0.4f + 0.6f * n.velocity / 127.0f));
                g.fillRect (juce::Rectangle<float> ((float) (geo.x0 + n.step * geo.colW), y, juce::jmax (2.0f, (float) (n.length * geo.colW) - 1), juce::jmax (1.5f, h - 1)));
            }
        }
        const double playhead = proc.playheadStep.load();
        if (playhead >= 0)
        {
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            const float x = (float) (geo.x0 + playhead * geo.colW);
            g.drawLine (x, (float) geo.area.getY(), x, (float) geo.area.getBottom(), 1.0f);
        }
    }
    // Nombres a la izquierda (siguen al desplazamiento vertical).
    paintRuler (g, geo, cols);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (juce::Rectangle<int> (0, geo.area.getY(), labelWidth, geo.area.getHeight()));
    for (auto& l : list)
    {
        const auto colour = Palette::colourFor (l.type, l.piece);
        g.setColour (colour);
        g.fillRoundedRectangle (6.0f, l.y + l.h / 2 - 7, 3.0f, 14.0f, 1.5f);
        g.setColour (Palette::text);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (l.label, 14, (int) l.y, labelWidth - 16, (int) l.h, juce::Justification::centredLeft, true);
    }
}

void TrackView::paintOverChildren (juce::Graphics& g)
{
    // Nombre de la pista arriba a la izquierda (encima de los nombres de fila) y borde si es la activa.
    if (allMode) return;
    const auto colour = Palette::colourFor (type, pieceIndex);
    const juce::String name = type == Instrument::Drums ? (pieceIndex >= 0 ? DrumMap::all()[(size_t) pieceIndex].label : U ("Percusión"))
                                                        : infoFor (type).label;
    auto t = juce::Rectangle<int> (6, 0, labelWidth - 6, rulerH);
    g.setColour (colour);
    g.fillEllipse (8.0f, (float) t.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (name, t.withTrimmedLeft (14), juce::Justification::centredLeft, true);
    if (focused)
    {
        g.setColour (colour.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 10.0f, 1.5f);
    }
}

void TrackView::paint (juce::Graphics& g)
{
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    auto* v = proc.getSelected();
    if (v != nullptr && v->totalSteps() != lastCols)
    {
        // Cambió la duración del loop: se quita el zoom.
        if (lastCols >= 0) { zooms.clear(); resized(); }
        lastCols = v->totalSteps();
    }
    if (v != nullptr && allMode) { syncScrollBars(); paintAll (g, *v); return; }

    const Track* t = v != nullptr ? v->find (type) : nullptr;
    if (t == nullptr)
    {
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (U ("Esta pista no está en la variación. Actívala a la izquierda y pulsa Generar."), getLocalBounds(), juce::Justification::centred);
        return;
    }
    auto rowList = rows (*v, *t);
    ensureReadableRows (rowList, *t);
    syncScrollBars();

    const int cols = v->totalSteps();
    const auto geo = geometry (cols, (int) rowList.size());
    const auto& area = geo.area;
    const float rowH = geo.rowH;
    const double colW = geo.colW;
    const auto colour = Palette::colourFor (type, pieceIndex);
    const double playhead = proc.playheadStep.load();
    const bool drums = type == Instrument::Drums;

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (area);
        for (size_t r = 0; r < rowList.size(); ++r)
        {
            const int pitch = rowList[r];
            const float y = geo.y0 + r * rowH;
            if (y > area.getBottom() || y + rowH < area.getY()) continue;
            const bool black = juce::MidiMessage::isMidiNoteBlack (pitch);
            g.setColour (drums || ! black ? Palette::cell : Palette::cell.darker (0.25f));
            g.fillRect (juce::Rectangle<float> ((float) area.getX(), y, (float) area.getWidth(), rowH - 1));
        }

        // Líneas de tiempo y compás en los pasos elegidos; al acercar aparece la mitad del paso.
        const int cell = proc.settings.gridCell();
        const int step = colW * cell > 36 && cell % 2 == 0 ? cell / 2 : cell;
        const int first = juce::jmax (0, (int) ((area.getX() - geo.x0) / colW) / step * step);
        for (int c = first; c <= cols; c += step)
        {
            const float x = (float) (geo.x0 + c * colW);
            if (x > area.getRight() + 1) break;
            const bool bar = c % kStepsPerBar == 0, beat = c % kStepsPerBeat == 0, six = c % cell == 0;
            g.setColour (bar ? Palette::dim : beat ? Palette::bg.withAlpha (0.7f) : six ? Palette::bg.withAlpha (0.25f) : Palette::bg.withAlpha (0.12f));
            g.drawLine (x, (float) area.getY(), x, (float) area.getBottom(), bar ? 1.5f : 1.0f);
        }

        if (playhead >= 0)
        {
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float> ((float) (geo.x0 + std::floor (playhead / cell) * cell * colW), (float) area.getY(), (float) (colW * cell), (float) area.getHeight()));
        }

        paintGhosts (g, *v, geo, rowList);

        const auto shown = t->withoutOverlaps();
        for (auto& n : shown.notes)
        {
            auto it = std::find (rowList.begin(), rowList.end(), n.pitch);
            if (it == rowList.end()) continue;
            const float y = geo.y0 + (float) std::distance (rowList.begin(), it) * rowH;
            juce::Rectangle<float> rect ((float) (geo.x0 + n.step * colW + 1), y + 1, juce::jmax (3.0f, (float) (n.length * colW - 2)), rowH - 3);
            if (! rect.intersects (area.toFloat())) continue;
            g.setColour (colour.withAlpha (0.35f + 0.65f * n.velocity / 127.0f));
            g.fillRoundedRectangle (rect, 2.0f);
        }
    }

    // Nombres de las filas (siguen al desplazamiento vertical).
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (juce::Rectangle<int> (0, area.getY(), labelWidth, area.getHeight()));
        for (size_t r = 0; r < rowList.size(); ++r)
        {
            const int pitch = rowList[r];
            const float y = geo.y0 + r * rowH;
            if (y > area.getBottom() || y + rowH < area.getY()) continue;
            if (drums || rowH >= 9 || pitch % 12 == 0)
            {
                g.setColour (Palette::text);
                g.setFont (juce::FontOptions (juce::jlimit (9.0f, 12.0f, rowH - 2)));
                auto label = drums ? DrumMap::labelForNote (pitch) : juce::MidiMessage::getMidiNoteName (pitch, true, true, 5);   // como FL: C5 = 60
                // Si la fila solo se ve en parte, el nombre se centra en la parte visible.
                auto visible = juce::Rectangle<float> (4.0f, y, (float) labelWidth - 8, rowH).getIntersection (area.toFloat().withX (4.0f).withWidth ((float) labelWidth - 8));
                g.drawText (label, visible.toNearestInt(), juce::Justification::centredLeft);
            }
        }
    }
    paintRuler (g, geo, cols);
}

void TrackView::ensureReadableRows (const std::vector<int>& rowList, const Track& t)
{
    // Con varias rejillas apiladas cada una es baja: las filas del piano roll no bajan de 7 px
    // y, al agrandarlas, la vista se centra en las notas.
    if (type == Instrument::Drums || rowList.empty()) return;
    const auto area = gridArea();
    if (area.getHeight() <= 0) return;
    constexpr double minRow = 7.0;
    auto& z = zoom();
    const double needed = minRow * (double) rowList.size() / area.getHeight();
    if (z.autoY && needed <= 1.0)
    {
        // Vuelve a haber sitio (p. ej. se quitó otra rejilla): se quita el acercamiento automático.
        z.y = 1.0;
        z.scrollY = 0.0;
        z.autoY = false;
        resized();
        return;
    }
    if (z.y + 1.0e-6 >= needed) return;
    z.y = juce::jmin (8.0, needed);
    z.autoY = true;
    resized();
    const auto after = gridArea();
    const double rowH = after.getHeight() * z.y / (double) rowList.size();
    int lo = (int) rowList.size(), hi = -1;
    for (auto& n : t.notes)
    {
        const auto it = std::find (rowList.begin(), rowList.end(), n.pitch);
        if (it == rowList.end()) continue;
        const int r = (int) std::distance (rowList.begin(), it);
        lo = juce::jmin (lo, r);
        hi = juce::jmax (hi, r);
    }
    const double centre = hi >= 0 ? (lo + hi + 1) / 2.0 : rowList.size() / 2.0;
    z.scrollY = centre * rowH - after.getHeight() / 2.0;
    clampScroll();
}

double TrackView::fineStepAt (int x) const
{
    auto g = geometry (currentCols(), currentRows());
    return (x - g.x0) / g.colW;
}

TrackView::Hit TrackView::noteAt (juce::Point<int> pos) const
{
    Hit h;
    if (allMode) return h;
    auto* v = proc.getSelected();
    const Track* t = v != nullptr ? v->find (type) : nullptr;
    if (t == nullptr) return h;
    auto rowList = rows (*v, *t);
    const auto geo = geometry (v->totalSteps(), (int) rowList.size());
    if (! geo.area.contains (pos)) return h;
    const int row = (int) std::floor ((pos.y - geo.y0) / geo.rowH);
    if (! juce::isPositiveAndBelow (row, (int) rowList.size())) return h;
    h.row = row;
    const auto shown = t->withoutOverlaps();
    for (auto& n : shown.notes)
    {
        if (n.pitch != rowList[(size_t) row]) continue;
        juce::Rectangle<float> rect ((float) (geo.x0 + n.step * geo.colW + 1), geo.y0 + row * geo.rowH + 1, juce::jmax (3.0f, (float) (n.length * geo.colW - 2)), geo.rowH - 3);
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
    if (allMode)
    {
        setMouseCursor (gridArea().contains (e.getPosition()) || e.x < labelWidth ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        return;
    }
    auto h = noteAt (e.getPosition());
    const bool stretchable = type != Instrument::Drums || h.note.pitch == DrumMap::kRiserNote;
    if (! h.found) setMouseCursor (juce::MouseCursor::NormalCursor);
    else if (stretchable && e.x >= h.rect.getRight() - 6) setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void TrackView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y < rulerH) fit();
}

void TrackView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    moved = false;
    newNoteStep = -1;
    if (onFocus) onFocus();
    auto* v = proc.getSelected();
    if (v == nullptr) return;

    if (allMode)
    {
        // Clic en una pista: se abre para editarla.
        auto geo = geometry (v->totalSteps(), 1);
        if (e.y < geo.area.getY() || e.y > geo.area.getBottom()) return;
        for (auto& l : lanes (*v, geo))
            if (e.y >= l.y && e.y < l.y + l.h)
            {
                if (onOpenTrack) onOpenTrack (l.type, l.piece);
                return;
            }
        return;
    }

    const Track* t = v->find (type);
    if (t == nullptr) return;
    auto rowList = rows (*v, *t);
    const auto geo = geometry (v->totalSteps(), (int) rowList.size());
    if (! geo.area.contains (e.getPosition())) return;
    downPos = e.getPosition();
    downFine = fineStepAt (e.x);

    // Sobre una nota ya puesta: borde derecho = cambiar duración; resto = mover (o borrar si se suelta sin mover).
    auto h = noteAt (e.getPosition());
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

    const int row = (int) std::floor ((e.y - geo.y0) / geo.rowH);
    const int cell = proc.settings.gridCell();
    const int col = juce::jmax (0, (int) downFine / cell * cell);   // al paso de la rejilla elegida
    if (! juce::isPositiveAndBelow (row, (int) rowList.size()) || col >= v->totalSteps()) return;

    // Casilla vacía: añade una nota (clic derecho = suave). Arrastrando hacia la derecha se alarga.
    const int pitch = rowList[(size_t) row];
    if (proc.toggleNote (type, col, cell, pitch, e.mods.isPopupMenu() ? 50 : 100)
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
    if (allMode || drag == Drag::none || newNoteStep < 0) return;
    auto* v = proc.getSelected();
    const Track* t = v != nullptr ? v->find (type) : nullptr;
    if (t == nullptr) return;
    const double fine = fineStepAt (e.x);
    const int cell = proc.settings.gridCell();

    if (drag == Drag::lengthen)
    {
        const int col = (int) fine / cell * cell;
        proc.setNoteLength (type, newNoteStep, newNotePitch, juce::jmax (cell, col - newNoteStep + cell));
    }
    else if (drag == Drag::resize)
    {
        // El final se ajusta a la rejilla elegida (Alt: paso fino) y nunca baja de un paso.
        int end = e.mods.isAltDown() ? (int) std::round (fine) : (int) std::round (fine / cell) * cell;
        proc.setNoteLength (type, newNoteStep, newNotePitch, juce::jmax (juce::jmin (cell, kSixteenth / 2), end - newNoteStep));
    }
    else if (drag == Drag::move)
    {
        if (! moved && e.getPosition().getDistanceFrom (downPos) < 4) return;
        if (! moved)
        {
            proc.beginEdit();
            moved = true;
        }
        // Se mueve por pasos de la rejilla desde su sitio (conserva tresillos); Alt = paso fino.
        const double delta = fine - downFine;
        const int shift = e.mods.isAltDown() ? (int) std::round (delta) : (int) std::round (delta / cell) * cell;
        auto rowList = rows (*v, *t);
        const int row = juce::jlimit (0, (int) rowList.size() - 1, rowAt (e.y, (int) rowList.size()));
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
    const float dy = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : 0.0f;
    const float dx = w.deltaX;
    if (std::abs (dy) < 1.0e-6f && std::abs (dx) < 1.0e-6f) return;

    // Ctrl + rueda: zoom en el tiempo, centrado en el ratón (Ctrl + Mayús: alto de las filas).
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        const double f = dy > 0 ? 1.25 : 0.8;
        if (e.mods.isShiftDown()) zoomBy (1.0, f, e.getPosition());
        else zoomBy (f, 1.0, e.getPosition());
        return;
    }

    // Alt + rueda sobre una nota: más o menos fuerte (como en FL). Giros seguidos cuentan como una sola edición.
    if (e.mods.isAltDown() && ! allMode)
    {
        auto h = noteAt (e.getPosition());
        if (! h.found || std::abs (dy) < 1.0e-6f) return;
        const auto now = juce::Time::getMillisecondCounter();
        if (h.note.step != wheelStep || h.note.pitch != wheelPitch || now - lastWheel > 1000)
            proc.beginEdit();
        lastWheel = now;
        wheelStep = h.note.step;
        wheelPitch = h.note.pitch;
        proc.setNoteVelocity (type, h.note.step, h.note.pitch, h.note.velocity + (dy > 0 ? 8 : -8));
        repaint();
        return;
    }

    // Rueda: desplazar (Mayús o rueda lateral = en horizontal). Sin zoom no hay nada que desplazar.
    auto& z = zoom();
    const bool horizontal = e.mods.isShiftDown() || (std::abs (dx) > 1.0e-6f && std::abs (dy) < 1.0e-6f);
    const double amount = (horizontal ? (std::abs (dx) > 1.0e-6f ? dx : dy) : dy) * 240.0;
    if (horizontal && z.x > 1.001) z.scrollX -= amount;
    else if (! horizontal && z.y > 1.001) z.scrollY -= amount;
    else if (! horizontal && z.x > 1.001) z.scrollX -= amount;   // solo zoom horizontal: la rueda avanza en el tiempo
    else { Component::mouseWheelMove (e, w); return; }
    clampScroll();
    syncScrollBars();
    repaint();
    notifyHorizontal();
}

// ============================================================================= DragToDawArea

void DragToDawArea::paint (juce::Graphics& g)
{
    const auto [cType, cPiece] = current();
    auto colour = Palette::colourFor (cType, cPiece);
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool empty = proc.getSelected() == nullptr;
    if (empty) colour = Palette::dim;
    g.setColour (colour.withAlpha (dragging ? 0.3f : 0.1f));
    g.fillRoundedRectangle (r, 10.0f);
    juce::Path border;
    border.addRoundedRectangle (r, 10.0f);
    juce::Path dashed;
    const float dashes[] = { 6.0f, 4.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (colour);
    g.fillPath (dashed);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    const juce::String what = proc.dragLabel (cType, cPiece);
    g.drawText ("Arrastra " + what + " a FL", getLocalBounds(), juce::Justification::centred);
}

void DragToDawArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    const auto track = current();
    auto file = proc.exportTrackToTemp (track.first, track.second);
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
    setLookAndFeel (&look.get());
    juce::LookAndFeel::setDefaultLookAndFeel (&look.get());   // también ventanas y menús emergentes

    versionLabel.setText (juce::String ("v") + JucePlugin_VersionString, juce::dontSendNotification);
    versionLabel.setColour (juce::Label::textColourId, Palette::faint);
    versionLabel.setFont (juce::FontOptions (11.0f));
    addAndMakeVisible (versionLabel);
    addAndMakeVisible (chips);

    styleLabel (styleL, U ("Género"));
    styleLabel (bpmL, "Tempo");
    styleLabel (barsL, "Compases");
    styleLabel (keyL, U ("Tónica"));
    styleLabel (scaleL, "Escala");
    styleLabel (chordsL, "Acordes");
    styleLabel (countL, "Variaciones");
    styleLabel (descL, U ("Descripción (opcional)"));
    styleLabel (moodL, U ("Emoción"));
    styleLabel (varyL, U ("Variar estilo"));
    styleLabel (energyL, U ("Energía"));
    styleLabel (partL, "Parte");
    for (auto* l : { &moodL, &varyL, &energyL, &partL })
    {
        l->setFont (juce::FontOptions (12.0f));
        l->setJustificationType (juce::Justification::centredRight);
        l->setBorderSize ({ 0, 0, 0, 6 });
    }
    status.setColour (juce::Label::textColourId, Palette::dim);
    status.setFont (juce::FontOptions (12.0f));
    status.setJustificationType (juce::Justification::centred);

    {
        // Géneros por familias (Hardcore: Gabber 90s, Hardstyle, Uptempo, Newstyle...).
        int id = 1;
        for (auto& family : styleFamilies())
        {
            styleBox.addSectionHeading (family.first);
            for (auto& name : family.second) styleBox.addItem (name, id++);
        }
    }
    styleBox.setEditableText (true);
    styleBox.setTooltip (U ("Elige el género o escribe el tuyo. Guía a todos los instrumentos (los que estén en \"Según género\") y a la IA."));
    barsBox.addItemList ({ "1", "2", "4", "8", "16", "32" }, 1);
    rootBox.addItemList (Theory::rootNames(), 1);
    scaleBox.addItemList (Theory::scaleNames(), 1);
    countBox.addItemList ({ "1", "2", "3", "4", "5", "6", "8" }, 1);
    {
        struct Src { juce::TextButton* b; int which; const char* tip; };
        for (auto& sr : { Src { &srcAiButton, 0, "IA local (Ollama): gratis, en tu PC. Apagada, no se usa." },
                          Src { &srcClaudeButton, 1, "Claude: recibe tu descripción y sus variaciones se aceptan. Apagado, ni una cosa ni la otra." },
                          Src { &srcRulesButton, 2, "Reglas del género: instantáneo, y completan lo que falte. Apagadas, nada se rellena ni se descarta: se ve lo que escribió cada fuente." } })
        {
            sr.b->setClickingTogglesState (true);
            sr.b->setToggleState (sr.which == 0 ? proc.sourceLocalAI() : sr.which == 1 ? proc.sourceClaude() : proc.sourceRules(), juce::dontSendNotification);
            sr.b->setColour (juce::TextButton::buttonColourId, Palette::panel);
            sr.b->setColour (juce::TextButton::buttonOnColourId, Palette::accent);
            sr.b->setColour (juce::TextButton::textColourOnId, Palette::bg);
            sr.b->setTooltip (U (sr.tip));
            const int which = sr.which;
            auto* btn = sr.b;
            sr.b->onClick = [this, which, btn]
            {
                proc.setSource (which, btn->getToggleState());
                descChips.recheckClaude();
                descChips.update (descriptionEditor.getText(), proc.sourceLocalAI());
                if (proc.sourcesText() == "ninguna") proc.statusText = U ("Ninguna fuente encendida: no se puede generar. Enciende IA local, Claude o Reglas.");
                status.setText (proc.statusText, juce::dontSendNotification);
            };
        }
    }

    bpmSlider.setSliderStyle (juce::Slider::IncDecButtons);
    bpmSlider.setRange (50.0, 300.0, 1.0);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 28);
    bpmSlider.setTooltip ("Tempo (50 a 300 BPM)");
    chordsEditor.setTextToShowWhenEmpty (U ("Auto (p. ej. Am F C G)"), Palette::faint);
    descriptionEditor.setTextToShowWhenEmpty (U ("oscuro, bajo rodante, lead en galope... (pulsa Ideas)"), Palette::faint);
    descriptionEditor.onTextChange = [this]
    {
        // Lo quitado que ya no está en el texto se olvida.
        auto& off = proc.settings.descriptionOff;
        const auto now = Description::parse (descriptionEditor.getText());
        for (int i = off.size(); --i >= 0;)
        {
            bool present = false;
            for (auto& in : now) present |= in.key == off[i];
            if (! present) off.remove (i);
        }
        descChips.update (descriptionEditor.getText(), proc.sourceLocalAI());
    };
    descChips.onComplete = [this] (const juce::String& word)
    {
        // Sustituye lo que se estaba escribiendo (tras la última coma) por la sugerencia: la frase entera
        // si la sugerencia la completa ("bajo ro" -> "bajo rodante"), si no la última palabra.
        const auto text = descriptionEditor.getText();
        const int comma = text.lastIndexOfChar (',');
        const auto head = comma >= 0 ? text.substring (0, comma + 1) + " " : juce::String();
        auto tail = comma >= 0 ? text.substring (comma + 1).trimStart() : text;
        const int lastSpace = tail.lastIndexOfChar (' ');
        if (lastSpace > 0 && ! Description::plain (word).startsWith (Description::plain (tail)))
            tail = tail.substring (0, lastSpace + 1) + word;
        else
            tail = word;
        descriptionEditor.setText (head + tail + ", ", true);
        descriptionEditor.moveCaretToEnd();
        descriptionEditor.grabKeyboardFocus();
    };
    descChips.onChanged = [this] { descChips.update (descriptionEditor.getText(), proc.sourceLocalAI()); };
    varyBox.addItemList (Mood::varyNames(), 1);
    energyBox.addItemList (Mood::energyNames(), 1);
    for (auto* cb : { &moodBox, &varyBox, &energyBox })
    {
        cb->setColour (juce::ComboBox::backgroundColourId, Palette::cell);
        addAndMakeVisible (cb);
    }
    for (auto* l : { &moodL, &varyL, &partL }) addAndMakeVisible (l);
    // Energía: la deciden la parte y la emoción (y la descripción o Claude, si la piden). Ya no hay selector.
    energyBox.setVisible (false);
    energyL.setVisible (false);
    addAndMakeVisible (partSelector);
    partSelector.onChange = [this] (int part)
    {
        proc.settings.part = part;
        proc.statusText = Arrange::help (part) + U (" Pulsa Generar.");
        status.setText (proc.statusText, juce::dontSendNotification);
    };
    addAndMakeVisible (descChips);
    ideasButton.setColour (juce::TextButton::buttonColourId, Palette::cell);
    ideasButton.onClick = [this] { showIdeasMenu(); };
    addAndMakeVisible (ideasButton);
        for (auto* ed : { &chordsEditor, &descriptionEditor })
    {
        ed->setFont (juce::FontOptions (13.5f));
        ed->setIndents (8, 6);
    }

    trackViewport.setViewedComponent (&trackList, false);
    trackViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (trackViewport);
    trackList.onSelect = [this] (Instrument t, int piece) { selectTrack (t, piece); };
    trackList.onChange = [this] { pruneEyes(); refreshPanels(); dragArea.repaint(); ghostChips.refresh(); applyGhosts(); };
    addAndMakeVisible (ghostChips);
    ghostChips.onChange = [this] { applyGhosts(); };
    setHelpOnly (ghostChips, U ("Ver de fondo: pulsa otras pistas (p. ej. Kick o Acordes) para verlas en transparente detrás de la que editas. Solo para mirar: no se editan ni cambian nada."));
    trackList.onLayoutChange = [this] { if (getWidth() > 0) resized(); };
    for (auto* vp : { &panelViewport, &viewViewport })
    {
        vp->setScrollBarsShown (true, false);
        vp->setScrollBarThickness (8);
        addAndMakeVisible (vp);
    }
    panelViewport.setViewedComponent (&panelHolder, false);
    viewViewport.setViewedComponent (&viewHolder, false);
    variations.onLayoutChange = [this] { if (getWidth() > 0) resized(); };
    addAndMakeVisible (variations);
    eyes.push_back ({ Instrument::Drums, -1 });
    rebuildStacks();

    // Al elegir un género se proponen su tempo y su escala típicos (se pueden cambiar).
    styleBox.onChange = [this]
    {
        // Escrito a mano (2.0.64): si el texto nombra un género, se aplica igual que al elegirlo de la lista.
        if (styleBox.getSelectedItemIndex() < 0 && ! Style::known (styleBox.getText())) return;   // texto libre sin género
        auto& g = genreFor (styleBox.getText());
        bpmSlider.setValue (g.bpm, juce::dontSendNotification);
        scaleBox.setSelectedItemIndex (g.minor ? 1 : 0, juce::dontSendNotification);
        // Solo se ven y se encienden las pistas que usa el género; las demás quedan en "Mostrar las que no usa".
        proc.settings.style = styleBox.getText();
        fillMoodBox (proc.settings.style, moodBox.getSelectedId() == 2 ? Mood::randomName() : juce::String());
        const int on = applyGenreTracks (proc.settings);
        trackList.refresh();
        pruneEyes();
        refreshPanels();
        proc.statusText = g.name + ": " + juce::String (on) + U (" pistas del género activas; las que no usa se ocultan.");
        if (RhythmOptions::isGabber (g.name)) proc.statusText << U (" El kick hace de bajo.");
        status.setText (proc.statusText, juce::dontSendNotification);
    };

    for (auto* c : std::initializer_list<juce::Component*> {
             &status, &styleL, &bpmL, &barsL, &keyL, &scaleL, &chordsL, &countL, &descL, &styleBox, &barsBox, &rootBox,
             &scaleBox, &countBox, &srcAiButton, &srcClaudeButton, &srcRulesButton, &bpmSlider, &chordsEditor, &descriptionEditor, &generateButton,
             &settingsButton, &saveAllButton, &playButton, &soloButton, &muteButton, &monoButton, &densityL, &swingL,
             &dragArea, &newButton })
        addAndMakeVisible (c);

    generateButton.setColour (juce::TextButton::buttonColourId, Palette::accent);
    generateButton.setColour (juce::TextButton::textColourOffId, Palette::bg);
    generateButton.onClick = [this]
    {
        if (proc.isGenerating()) { proc.cancelGeneration(); return; }
        readGlobals();
        proc.generate (true);
        refresh();
    };
    for (auto* b : { &settingsButton, &newButton, &melodyButton, &presetButton })
        b->setColour (juce::TextButton::buttonColourId, Palette::panel);
    settingsButton.onClick = [this] { showSettings(); };
    presetButton.setTooltip (U ("Guarda o carga tu configuración (género, pistas, opciones y sonidos, con el preset de cada VST3) para usarla en otro proyecto."));
    presetButton.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (presetButton);
    newButton.setTooltip (U ("Empieza de cero: ajustes, variaciones, samples y melodía como recién instalado."));
    newButton.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, U ("¿Empezar de cero?"),
            U ("Se borran las variaciones, los ajustes, los samples y tu melodía de esta instancia de Rhythm AI."),
            "Empezar de cero", "Cancelar", this,
            juce::ModalCallbackFunction::create ([this] (int r)
            {
                if (r == 0) return;
                proc.resetAll();
                loadGlobals();
                selectTrack (Instrument::Drums, -1);
                playButton.setToggleState (false, juce::dontSendNotification);
                refresh();
            }));
    };
    melodyButton.setButtonText (U ("Tu melodía"));
    melodyButton.setTooltip (U ("Carga o graba tu propia melodía MIDI y crea variaciones: humanizada, corregida, segunda voz, pad, final, troceada, build + drop."));
    melodyButton.onClick = [this] { showMelodyPanel(); };
    addAndMakeVisible (melodyButton);
    saveAllButton.onClick = [this] { saveAll(); };
    saveAllButton.setTooltip (U ("Guarda la variación elegida: pistas separadas, un .mid multipista o las dos cosas."));

    playButton.setClickingTogglesState (true);
    playButton.setColour (juce::TextButton::buttonColourId, Palette::text);
    playButton.setColour (juce::TextButton::textColourOffId, Palette::bg);
    playButton.setTooltip (U ("Escucha la variación dentro del plugin. El play de FL no la hace sonar, para que no se duplique con los .mid que ya arrastraste."));
    playButton.onClick = [this]
    {
        proc.internalPlay = playButton.getToggleState();
        playButton.setButtonText (playButton.getToggleState() ? "Parar" : "Escuchar");
    };
    undoButton.setButtonText ("Deshacer");
    undoButton.setTooltip (U ("Deshace el último paso: generar, editar notas, cambiar pistas... (Ctrl+Z)."));
    undoButton.onClick = [this] { proc.undo(); };
    addAndMakeVisible (undoButton);
    seedButton.onClick = [this] { showSeedMenu(); };
    addAndMakeVisible (seedButton);
    flButton.onClick = [this] { showFlProject(); };
    flButton.setTooltip (U ("Ver lo que hay en tu proyecto de FL (canales, mixer, patterns), sin cambiar nada."));
    addAndMakeVisible (flButton);
    sendFlButton.onClick = [this] { showSendToFl(); };
    sendFlButton.setTooltip (U ("Manda cada pista y cada pieza de la variación elegida al canal de tu proyecto de FL que elijas (kick al canal 1, clap al 2...). Se puede deshacer."));
    sendFlButton.setColour (juce::TextButton::buttonColourId, Palette::accent.withAlpha (0.35f));
    addAndMakeVisible (sendFlButton);
    patternsButton.onClick = [this] { showPatterns(); };
    patternsButton.setTooltip (U ("Lista de patrones por género: el valor real de cada ajuste, de dónde sale y comparado con otro género."));
    addAndMakeVisible (patternsButton);
    soloButton.setClickingTogglesState (true);
    soloButton.setTooltip ("Escuchar solo la pista elegida.");
    soloButton.onClick = [this]
    {
        proc.soloInstrument = soloButton.getToggleState() ? (int) focusedTrack().first : -1;
        proc.soloPiece = focusedTrack().second;
    };
    muteButton.setClickingTogglesState (true);
    muteButton.setTooltip (U ("Silencia la pista elegida al escuchar. Puedes tener varias en mute (también con la M de la lista)."));
    muteButton.onClick = [this]
    {
        const auto f = focusedTrack();
        proc.setMuted (f.first, f.second, muteButton.getToggleState());
        trackList.repaint();
    };
    monoButton.setClickingTogglesState (true);
    monoButton.setTooltip (U ("Una voz, como Mono en el canal de FL: cada nota corta la anterior. Apagado, las notas se solapan si están pintadas así. Vale para escuchar y para los .mid."));
    monoButton.onClick = [this]
    {
        proc.setMono (focusedTrack().first, monoButton.getToggleState());
        dragArea.repaint();
    };

    // Ajustes en vivo: cambian la variación elegida al momento, sin regenerar.
    styleLabel (densityL, "Densidad");
    styleLabel (swingL, "Swing");
    densityL.setJustificationType (juce::Justification::centredRight);
    swingL.setJustificationType (juce::Justification::centredRight);
    const auto& dl = LiveTweaks::densityLabels();
    for (int i = 0; i < dl.size(); ++i)
    {
        auto* b = densityButtons.add (new juce::TextButton (dl[i]));
        b->setRadioGroupId (2001);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setTooltip (U ("Quita o añade notas a la pista elegida, al momento. \"Original\" la deja como se generó."));
        b->onClick = [this, i]
        {
            if (! densityButtons[i]->getToggleState()) return;
            const auto ftr = focusedTrack();
            if (ftr.second >= 0) proc.setLivePieceDensity (ftr.second, i - 2);
            else proc.setLiveDensity (ftr.first, i - 2);
        };
        // Ya no se ven: la densidad del panel de la pista se aplica al momento (ver regenerateTracksNow).
    }
    densityL.setVisible (false);
    muteButton.setVisible (false);   // el mute está en la M de cada pista de la lista
    // Un solo swing: el de los ajustes ("Según género" por defecto), aplicado al momento a todas las variaciones.
    swingLiveBox.addItem (U ("Según género"), 1);
    for (int i = 1; i < LiveTweaks::swingLabels().size(); ++i) swingLiveBox.addItem (LiveTweaks::swingLabels()[i], i + 1);
    swingLiveBox.setTooltip (U ("Swing de todas las pistas, al momento. Según género: el propio del género (techno, house y hardcore rectos)."));
    swingLiveBox.onChange = [this] { proc.setSongSwing (juce::jmax (0, swingLiveBox.getSelectedItemIndex()) - 1); };
    addAndMakeVisible (swingLiveBox);

    // --- Ayuda: tooltips cortos + explicación con ejemplo en la barra del pie ---
    setHelp (styleBox, U ("Género de la canción"), U ("Guía a todas las pistas que estén en \"Según género\" y propone tempo y escala. Puedes escribir el tuyo, p. ej. \"hardgroove\"."));
    setHelp (bpmSlider, U ("Tempo (50 a 300 BPM)"), U ("Si FL está sonando se toma su tempo. Ej.: 128 house, 140 techno, 180 gabber."));
    setHelp (barsBox, U ("Largo de cada variación"), U ("Compases que genera el motor de reglas: de 1 a 32. Ej.: 1 para un loop, 8 o 16 para una frase como en un tema. Con Tema entero, lo que dura cada sección (de 4 a 16)."));
    setHelp (rootBox, U ("Nota principal"), U ("Tónica de la tonalidad. Ej.: La + Menor = La menor."));
    setHelp (scaleBox, U ("Escala"), U ("Las notas melódicas se ajustan a esta escala. Ej.: Frigia para un sonido oscuro y oriental."));
    setHelp (countBox, U ("Cuántas variaciones crear"), U ("Cada una sale con un ritmo distinto; elige la que más te guste en las tarjetas."));
    setHelp (chordsEditor, U ("Progresión de acordes"), U ("Vacío = automática. Ej.: Am F C G o Lam Fa Do Sol, un acorde por compás."));
    setHelp (descriptionEditor, U ("Qué buscas, con tus palabras"),
             U ("Funciona siempre: las palabras clave cambian emoción, bajo, ritmo, tempo, tonalidad y pistas (lo ves debajo). Con la IA local o Claude se interpreta además el texto entero. Ej.: \"oscuro, bajo rodante, lead en galope, 150 bpm\"."));
    setHelp (moodBox, U ("Emoción de la canción"),
             U ("Cada género tiene las suyas (Gabber: Agresivo, Oscuro, Rave 90s...). Cambia los acordes automáticos, el movimiento del bajo, el contorno del lead, la fuerza y la densidad. \"Al azar\" pone una distinta en cada variación."));
    setHelp (varyBox, U ("Sortear el estilo entre lo que encaja en el género"),
             U ("Un poco: movimiento del bajo, estilo del lead, ritmo de acordes, patrón del pluck y rol del synth. Mucho: también contorno, frase, agrupaciones y extras de Más. Lo que eliges a mano en una pista no se toca."));
    setHelpOnly (partSelector, U ("Parte de la canción: Intro, Build-up, Drop, Break, Groove (el loop para repetir), Outro o Tema entero (todas seguidas). "
                                  "Decide qué pistas suenan, la energía y los redobles; nunca enciende pistas que no elegiste. Lo que fijas o eliges a mano se respeta."));
    setHelp (ideasButton, U ("Ideas para la descripción"), U ("Ejemplos y todas las palabras que entiende el plugin, por grupos. Al elegir una se añade a la descripción."));
    setHelpOnly (descChips, U ("Lo que he entendido de la descripción. Clic en una etiqueta para quitarla; las grises no se aplican porque ya lo elegiste a mano en la pista. Mientras escribes, clic en una sugerencia la completa."));
    setHelp (generateButton, U ("Crear las variaciones"), U ("Usa los ajustes de arriba y las pistas activas. Las pistas con Fijar se conservan."));
    setHelp (srcAiButton, U ("IA local"), U ("Enciende o apaga la IA local (Ollama). Con ella apagada solo escriben las otras fuentes."));
    setHelp (srcClaudeButton, U ("Claude"), U ("Enciende o apaga Claude: si está apagado no se le envía la descripción ni se aceptan sus variaciones."));
    setHelp (srcRulesButton, U ("Reglas del género"), U ("Encendidas completan siempre lo que falte. Apagadas, nada se rellena ni se descarta: ves lo que escribió cada fuente."));
    setHelp (settingsButton, U ("Ajustes"), U ("Modelo de Ollama y cuándo suena el plugin (solo con Escuchar o también con el play de FL)."));
    setHelpOnly (presetButton, presetButton.getTooltip() + U (" También puedes arrastrar un .rhythmai al plugin."));
    setHelpOnly (newButton, U ("Empieza de cero. Útil si FL abre el plugin con la configuración de otro proyecto."));
    setHelpOnly (melodyButton, U ("Carga un .mid tuyo (o arrástralo a la ventana) o grábalo con el teclado, y saca 8 variaciones de él."));
    setHelpOnly (playButton, U ("Escucha dentro del plugin (también con la barra espaciadora). El play de FL no lo hace sonar."));
    setHelpOnly (saveAllButton, U ("Guarda la variación elegida: pistas separadas, un .mid multipista o las dos cosas. El multipista lleva una pista por instrumento y por pieza, y FL la abre en un canal por pista."));
    setHelpOnly (undoButton, U ("Deshace el último paso: una generación, una nota que pusiste, moviste o borraste, o un cambio de pistas (Ctrl+Z)."));
    setHelpOnly (seedButton, U ("Semilla del último Generar: con la misma semilla y los mismos ajustes salen las mismas variaciones. "
                                "Fíjala y cambia la emoción para la misma idea con otro color. Aquí también: ¿Por qué suena así?"));
    setHelpOnly (soloButton, U ("Escucha solo la pista elegida."));
    setHelpOnly (muteButton, U ("Mute de la pista elegida: deja de sonar al escuchar, sin tocar sus notas. Varias a la vez con la M de cada pista en la lista."));
    setHelpOnly (monoButton, U ("Mono (una voz): cada nota corta la anterior, como Mono en FL. Apagado: las notas largas se solapan con las siguientes. Cambia lo que suena y los .mid."));
    setHelpOnly (swingLiveBox, U ("Swing de toda la canción, al momento y sin regenerar. Según género = el del género (hip hop y lo-fi con swing; techno, house y hardcore rectos). Ej.: 16 % para un shuffle suave. Se usa también al generar."));
    for (auto* b : densityButtons)
        setHelpOnly (*b, U ("Quita o añade notas a la pista elegida al momento, sin regenerar. Original = como se generó."));
    setHelpOnly (dragArea, U ("Arrástralo a un canal del Channel Rack de FL: las notas se abren en su piano roll."));

    helpBar.setColour (juce::Label::textColourId, Palette::dim);
    helpBar.setFont (juce::FontOptions (12.0f));
    helpBar.setText (U ("Pasa el ratón por cualquier control para ver qué hace."), juce::dontSendNotification);
    addAndMakeVisible (helpBar);
    helpButton.setTooltip (U ("Guía rápida en 4 pasos"));
    helpButton.setColour (juce::TextButton::buttonColourId, Palette::panel);
    helpButton.onClick = [this] { showGuide(); };
    addAndMakeVisible (helpButton);

    loadGlobals();
    proc.addChangeListener (this);
    selectTrack (static_cast<Instrument> (juce::jlimit (0, kNumInstruments - 1, proc.viewedInstrument.load())), proc.viewedPiece.load());
    refresh();

    if (! proc.getUserFlag ("sinConsejos")) tooltips.reset (new juce::TooltipWindow (this, 900));
    // Escala (todo más grande o pequeño: 75-200 %) y Tamaño (la ventana, que da más rejilla) son cosas distintas y se guardan aparte.
    float scaleNow = 1.0f;
    if (proc.getUserFlag ("escalaGuardada"))
    {
        int best = 100;                                     // una escala guardada de antes (80, 110...) pasa a la más cercana de la lista
        for (int c : { 75, 90, 100, 125, 150, 175, 200 })
            if (std::abs (c - (int) proc.getUserNumber ("escala", 100)) < std::abs (best - (int) proc.getUserNumber ("escala", 100))) best = c;
        scaleNow = (float) best / 100.0f;
        setScaleFactor (scaleNow);
    }

    setResizable (true, true);
    {
        // Diseño de 1440 x 900; como mínimo 1200 x 760. Con pantallas pequeñas o escala alta se reduce para que quepa entera.
        const float scale = scaleNow;
        const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                              ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea : juce::Rectangle<int> (0, 0, 1920, 1080);
        // Margen para el marco y la barra de título de FL (y su barra de tareas): la ventana nunca debe salirse de la pantalla.
        const int maxW = juce::jmax (800, (int) ((float) (area.getWidth() - 80) / scale)), maxH = juce::jmax (520, (int) ((float) (area.getHeight() - 160) / scale));
        const int minW = juce::jmin (1200, maxW), minH = juce::jmin (760, maxH);
        setResizeLimits (juce::jmin (minW, 700), juce::jmin (minH, 480), maxW, maxH);
        int w = (int) proc.getUserNumber ("ventanaAncho", 1440), h = (int) proc.getUserNumber ("ventanaAlto", 900);
        if (w < 1200 || h < 760) { w = 1440; h = 900; }   // un tamaño guardado por una versión anterior que lo encogió
        // Si en esta pantalla y escala ya hizo falta encoger la ventana para que cupiera, se abre directamente a ese tamaño.
        fitKey = "ajusteCabe_" + juce::String (area.getWidth()) + "x" + juce::String (area.getHeight()) + "_" + juce::String ((int) (scale * 100.0f));
        if (const int fw = (int) proc.getUserNumber (fitKey + "_w", 0), fh = (int) proc.getUserNumber (fitKey + "_h", 0); fw >= 1100 && fh >= 600)
        { w = juce::jmin (w, fw); h = juce::jmin (h, fh); }
        // Al abrir nunca por debajo del mínimo de diseño (el ajuste a la pantalla, si hace falta, lo encoge después y no se guarda).
        setSize (juce::jlimit (juce::jmin (1200, maxW), maxW, w), juce::jlimit (juce::jmin (760, maxH), maxH, h));
    }
    sizeReady = true;
    startTimerHz (30);

    // La primera vez en este PC se enseña la guía.
    if (! proc.getUserFlag ("guiaVista"))
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<RhythmAIEditor> (this)]
        {
            if (safe != nullptr) safe->showGuide();
        });
}

void RhythmAIEditor::updateHelpBar()
{
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (c == lastHelpComponent) return;
    lastHelpComponent = c;
    if (c == nullptr || ! isParentOf (c)) return;
    // El consejo corto del control más cercano y la explicación más cercana (p. ej. el combo, no su texto interno).
    juce::String tip, more;
    int depth = 0;
    for (auto* p = c; p != nullptr && p != this && depth < 3; p = p->getParentComponent())
    {
        if (tip.isEmpty())
            if (auto* t = dynamic_cast<juce::TooltipClient*> (p)) tip = t->getTooltip();
        more = p->getProperties()["ayuda"].toString();
        if (more.isNotEmpty()) break;
        if (tip.isNotEmpty()) ++depth;
    }
    if (tip.isEmpty() && more.isEmpty()) return;
    // Si el consejo ya es una frase completa, la explicación lo cubre: no se repite. Solo se antepone si es una etiqueta corta.
    const bool label = tip.isNotEmpty() && tip.length() < 48 && ! tip.trimEnd().endsWithChar ('.') && ! more.startsWith (tip);
    helpBar.setText (more.isEmpty() ? tip : (label ? tip + ". " + more : more), juce::dontSendNotification);
}

void RhythmAIEditor::showGuide()
{
    proc.setUserFlag ("guiaVista", true);
    std::vector<GuideOverlay::Step> steps;
    auto cardsArea = variations.getBounds().getUnion (panelViewport.getBounds());
    steps.push_back ({ globalsArea, U ("Elige y genera"), U ("Elige género, tempo, tono y acordes (o descríbelo con tus palabras) y pulsa Generar.") });
    steps.push_back ({ sidebarArea.withTrimmedLeft (10).withTrimmedRight (10), U ("Tus pistas"), U ("Activa con el interruptor las pistas que quieras. Pulsa una para verla y editarla; con \"Ver de fondo\" ves otras detrás, en transparente.") });
    steps.push_back ({ cardsArea.getUnion (viewViewport.getBounds()), U ("Escoge y edita"), U ("Elige la variación que más te guste y retoca notas: clic, arrastrar o Alt + rueda. Ctrl + rueda hace zoom.") });
    steps.push_back ({ playButton.getBounds().getUnion (dragArea.getBounds()).expanded (0, 4), U ("Escucha y arrastra"), U ("Pulsa Escuchar (o espacio) y arrastra el bloque de la derecha a un canal de FL.") });
    // MSVC: el SafePointer se crea fuera de las lambdas (dentro, "this" sería la lambda).
    juce::Component::SafePointer<RhythmAIEditor> safe (this);
    guide = std::make_unique<GuideOverlay> (std::move (steps), [safe]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->guide.reset(); });
    });
    addAndMakeVisible (*guide);
    guide->setBounds (getLocalBounds());
}

// ----------------------------------------------------------------------------- Guía

GuideOverlay::GuideOverlay (std::vector<Step> s, std::function<void()> onClose) : steps (std::move (s)), closed (std::move (onClose))
{
    next.setColour (juce::TextButton::buttonColourId, Palette::accent);
    next.setColour (juce::TextButton::textColourOffId, Palette::bg);
    next.onClick = [this] { go (current + 1); };
    skip.setColour (juce::TextButton::buttonColourId, Palette::cell);
    skip.onClick = [this] { if (closed) closed(); };
    addAndMakeVisible (next);
    addAndMakeVisible (skip);
}

void GuideOverlay::go (int index)
{
    if (index >= (int) steps.size()) { if (closed) closed(); return; }
    current = index;
    next.setButtonText (current == (int) steps.size() - 1 ? "Empezar" : "Siguiente");
    resized();
    repaint();
}

juce::Rectangle<float> GuideOverlay::bubbleBounds() const
{
    const float bw = 340.0f, bh = 112.0f;
    auto area = steps[(size_t) current].area.toFloat().expanded (6.0f);
    auto full = getLocalBounds().toFloat().reduced (10.0f);
    juce::Rectangle<float> b;
    if (full.getBottom() - area.getBottom() > bh + 12.0f)       b = { area.getX() + 12.0f, area.getBottom() + 12.0f, bw, bh };
    else if (area.getY() - full.getY() > bh + 12.0f)            b = { area.getX() + 12.0f, area.getY() - bh - 12.0f, bw, bh };
    else if (full.getRight() - area.getRight() > bw + 12.0f)    b = { area.getRight() + 12.0f, area.getY() + 12.0f, bw, bh };
    else                                                         b = { area.getCentreX() - bw / 2, area.getCentreY() - bh / 2, bw, bh };
    return b.constrainedWithin (full);
}

void GuideOverlay::resized()
{
    if (steps.empty()) return;
    auto b = bubbleBounds().toNearestInt().reduced (14, 12);
    auto buttons = b.removeFromBottom (30);
    next.setBounds (buttons.removeFromRight (100));
    buttons.removeFromRight (8);
    skip.setBounds (buttons.removeFromRight (80));
}

void GuideOverlay::mouseDown (const juce::MouseEvent&) { go (current + 1); }

void GuideOverlay::paint (juce::Graphics& g)
{
    if (steps.empty()) return;
    auto& st = steps[(size_t) current];
    auto area = st.area.toFloat().expanded (6.0f);
    juce::Path shade;
    shade.addRectangle (getLocalBounds().toFloat());
    shade.addRoundedRectangle (area, 12.0f);
    shade.setUsingNonZeroWinding (false);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillPath (shade);
    g.setColour (Palette::accent);
    g.drawRoundedRectangle (area, 12.0f, 2.0f);

    auto bubble = bubbleBounds();
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (bubble, 12.0f);
    g.setColour (Palette::accent);
    g.drawRoundedRectangle (bubble, 12.0f, 1.5f);
    auto inner = bubble.reduced (14.0f, 12.0f);
    auto head = inner.removeFromTop (26.0f);
    auto num = head.removeFromLeft (26.0f);
    g.fillEllipse (num);
    g.setColour (Palette::bg);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (juce::String (current + 1), num, juce::Justification::centred);
    head.removeFromLeft (10.0f);
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (st.title, head, juce::Justification::centredLeft, true);
    g.setColour (Palette::faint);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String (current + 1) + " de " + juce::String ((int) steps.size()), head, juce::Justification::centredRight);
    g.setColour (Palette::dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawFittedText (st.text, inner.removeFromTop (36.0f).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
}

RhythmAIEditor::~RhythmAIEditor()
{
    proc.removeChangeListener (this);
    if (flWindow != nullptr) delete flWindow.getComponent();   // usa el FlProject del procesador
    if (sendWindow != nullptr) delete sendWindow.getComponent();
    if (patternsWindow != nullptr) delete patternsWindow.getComponent();
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &look.get()) juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    tooltips.reset();
    setLookAndFeel (nullptr);
}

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
    s.mood = moodBox.getSelectedId() <= 1 ? juce::String() : moodBox.getSelectedId() == 2 ? Mood::randomName() : moodBox.getText();
    s.vary = juce::jmax (0, varyBox.getSelectedItemIndex());
    s.part = partSelector.getPart();
    s.energy = 0;   // sin selector: la energía la ponen la parte y la emoción (la descripción la puede pedir)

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
    fillMoodBox (s.style, s.mood);
    varyBox.setSelectedItemIndex (juce::jlimit (0, 2, s.vary), juce::dontSendNotification);
    energyBox.setSelectedItemIndex (juce::jlimit (0, 4, s.energy), juce::dontSendNotification);
    partSelector.setPart (s.part);
    descChips.update (s.description, proc.sourceLocalAI());
    trackList.refresh();
    pruneEyes();
    refreshPanels();
}

static int trackOrder (Instrument t, int piece)
{
    // El mismo orden que la lista de la izquierda: percusión, melódicos y FX.
    if (t == Instrument::Drums && piece >= 0 && Palette::isRiserPiece (piece)) return 1000 + piece;
    if (t == Instrument::Drums) return piece + 1;
    return 100 + (int) t;
}

int RhythmAIEditor::eyeIndex (Instrument t, int piece) const
{
    if (t != Instrument::Drums) piece = -1;
    for (int i = 0; i < (int) eyes.size(); ++i)
        if (eyes[(size_t) i].type == t && eyes[(size_t) i].piece == piece) return i;
    return -1;
}

std::pair<Instrument, int> RhythmAIEditor::focusedTrack() const
{
    if (eyes.empty()) return { Instrument::Drums, -1 };
    auto& e = eyes[(size_t) juce::jlimit (0, (int) eyes.size() - 1, focus)];
    return { e.type, e.piece };
}

void RhythmAIEditor::rebuildStacks()
{
    while (views.size() > (int) eyes.size()) views.removeLast();
    while (panels.size() > (int) eyes.size()) panels.removeLast();
    while (views.size() < (int) eyes.size())
    {
        auto* v = views.add (new TrackView (proc));
        v->onOpenTrack = [this] (Instrument t, int piece) { selectTrack (t, piece); };
        v->onFocus = [this, v] { setFocus (views.indexOf (v)); };
        v->onAllChanged = [this, v] (bool on)
        {
            if (on)
            {
                // Todas: una sola rejilla con todo el arreglo.
                const auto f = focusedTrack();
                eyes.assign (1, Shown { f.first, f.second });
                rebuildStacks();
                views[0]->setAllMode (true);
                setFocus (0);
            }
            else v->setAllMode (false);
        };
        v->onGridChanged = [this]
        {
            for (auto* other : views) other->syncGrid();
            proc.setUserNumber ("pasosPorCompas", proc.settings.stepsPerBar);
        };
        v->onHorizontal = [this, v] (double zx, double sx)
        {
            for (auto* other : views)
                if (other != v) other->setHorizontal (zx, sx);
        };
        setHelpOnly (*v, U ("Clic = poner o quitar nota. Arrastra una nota para moverla o su borde para alargarla. Alt + rueda = más o menos fuerte. Ctrl + rueda = zoom; rueda = desplazar. Clic en una rejilla = pista activa."));
        viewHolder.addAndMakeVisible (v);

        auto* p = panels.add (new Inspector (proc));
        p->onChange = [this] { trackList.repaint(); };
        p->onLayoutChange = [this] { if (getWidth() > 0) resized(); };
        p->onFocus = [this, p] { setFocus (panels.indexOf (p)); };
        p->onClose = [this, p]
        {
            const int i = panels.indexOf (p);
            if (i >= 0 && i < (int) eyes.size())
            {
                const auto e = eyes[(size_t) i];
                // Se cierra después: el botón que llama pertenece a este panel.
                juce::Component::SafePointer<RhythmAIEditor> safe (this);
                juce::MessageManager::callAsync ([safe, e] { if (safe != nullptr) safe->toggleEye (e.type, e.piece); });
            }
        };
        panelHolder.addAndMakeVisible (p);
    }
    for (int i = 0; i < (int) eyes.size(); ++i)
    {
        auto& e = eyes[(size_t) i];
        auto* v = views[i];
        if (v->isAllMode() || v->getInstrument() != e.type || v->getPiece() != e.piece) v->setInstrument (e.type, e.piece);
        v->setToolsVisible (true);   // zoom y Todas en cada rejilla: la primera puede quedar fuera de la vista
        auto* p = panels[i];
        if (p->getType() != e.type || p->getPiece() != e.piece) p->show (e.type, e.piece);
        p->setClosable (eyes.size() > 1);
    }
    focus = juce::jlimit (0, juce::jmax (0, (int) eyes.size() - 1), focus);
    if (getWidth() > 0) resized();
    trackList.repaint();
}

void RhythmAIEditor::setFocus (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) eyes.size())) return;
    focus = index;
    const bool several = eyes.size() > 1;
    for (int i = 0; i < views.size(); ++i)
    {
        views[i]->setFocused (several && i == focus);
        panels[i]->setFocused (i == focus);
    }
    // Que se vean su panel y su rejilla si hay que desplazar.
    auto reveal = [] (juce::Viewport& vp, juce::Rectangle<int> b)
    {
        int y = vp.getViewPositionY();
        const int h = vp.getViewHeight();
        if (b.getY() < y) y = b.getY();
        else if (b.getBottom() > y + h) y = b.getBottom() - h;
        vp.setViewPosition (0, juce::jmax (0, y));
    };
    reveal (panelViewport, panels[focus]->getBounds());
    reveal (viewViewport, views[focus]->getBounds());
    const auto f = focusedTrack();
    trackList.setSelected (f.first, f.second);
    ghostChips.setCurrent (f.first, f.second);
    applyGhosts();
    proc.viewedInstrument = (int) f.first;
    proc.viewedPiece = f.second;
    if (soloButton.getToggleState()) { proc.soloInstrument = (int) f.first; proc.soloPiece = f.second; }
    refreshLiveButtons();
    dragArea.repaint();
}

void RhythmAIEditor::selectTrack (Instrument t, int piece)
{
    if (t != Instrument::Drums) piece = -1;
    eyes.assign (1, Shown { t, piece });
    rebuildStacks();
    views[0]->setAllMode (false);
    setFocus (0);
}

void RhythmAIEditor::toggleEye (Instrument t, int piece)
{
    if (t != Instrument::Drums) piece = -1;
    if (const int i = eyeIndex (t, piece); i >= 0)
    {
        if (eyes.size() <= 1) return;        // siempre queda una a la vista
        const auto f = focusedTrack();
        eyes.erase (eyes.begin() + i);
        rebuildStacks();
        const int keep = eyeIndex (f.first, f.second);
        setFocus (keep >= 0 ? keep : juce::jmin (i, (int) eyes.size() - 1));
        return;
    }
    if (! views.isEmpty() && views[0]->isAllMode()) views[0]->setAllMode (false);
    const int order = trackOrder (t, piece);
    auto at = eyes.begin();
    while (at != eyes.end() && trackOrder (at->type, at->piece) < order) ++at;
    const int index = (int) std::distance (eyes.begin(), at);
    eyes.insert (at, Shown { t, piece });
    rebuildStacks();
    // Mismo zoom en el tiempo que las demás para que todo cuadre.
    if (views.size() > 1) views[index == 0 ? 1 : 0]->notifyHorizontal();
    setFocus (index);
}

void RhythmAIEditor::pruneEyes()
{
    if (eyes.size() <= 1) return;
    const auto f = focusedTrack();
    std::vector<Shown> kept;
    for (auto& e : eyes)
        if (trackList.isTrackOn (e.type, e.piece)) kept.push_back (e);
    if (kept.empty()) kept.push_back (eyes[(size_t) juce::jlimit (0, (int) eyes.size() - 1, focus)]);
    if (kept.size() == eyes.size()) return;
    eyes = kept;
    rebuildStacks();
    const int keep = eyeIndex (f.first, f.second);
    setFocus (keep >= 0 ? keep : 0);
}

void RhythmAIEditor::applyGhosts()
{
    const auto g = ghostChips.selected();
    for (auto* v : views) v->setGhosts (v->isAllMode() ? std::vector<TrackView::Ghost>() : g);
}

void RhythmAIEditor::refreshPanels()
{
    for (auto* p : panels) p->refresh();
}

void RhythmAIEditor::refresh()
{
    if (auto* v = proc.getSelected())
    {
        const auto key = v->name + "|" + juce::String ((int) proc.getVariations().size());
        if (key != seenVariation)
        {
            seenVariation = key;
            const auto f = focusedTrack();
            const bool allMode = ! views.isEmpty() && views[0]->isAllMode();
            if (eyes.size() == 1 && ! allMode && v->find (f.first) == nullptr && ! v->tracks.empty())
                selectTrack (v->tracks.front().type, -1);   // p. ej. Tu melodía solo trae el lead
        }
    }
    status.setText (proc.statusText, juce::dontSendNotification);
    generateButton.setButtonText (proc.isGenerating() ? "Cancelar" : "Generar");
    variations.refresh();
    trackList.refresh();
    proc.viewedInstrument = (int) focusedTrack().first;
    proc.viewedPiece = focusedTrack().second;
    refreshLiveButtons();
    for (auto* v : views) v->repaint();
    dragArea.repaint();
}

void RhythmAIEditor::refreshLiveButtons()
{
    const auto ftr = focusedTrack();
    const Instrument ft = ftr.first;
    const int fp = ftr.second;
    const juce::String trackName = ft == Instrument::Drums ? (fp >= 0 ? DrumMap::all()[(size_t) fp].label : U ("kit")) : infoFor (ft).label;
    densityL.setText (eyes.size() > 1 || fp >= 0 ? U ("Densidad ") + trackName : juce::String ("Densidad"), juce::dontSendNotification);
    if (chipsTick++ % 15 == 0) updateChips();      // dos veces por segundo
    undoButton.setEnabled (proc.canUndo());
    undoButton.setTooltip (proc.canUndo() ? U ("Deshacer: ") + proc.undoName() + " (Ctrl+Z)" : U ("No hay nada que deshacer."));
    {
        const auto* sel = proc.getSelected();
        const bool fromEngine = sel != nullptr && sel->seed != 0 && proc.getLastSeed() > 0;
        juce::String t = fromEngine ? U ("Semilla ") + juce::String (proc.getLastSeed()) : U ("Semilla —");
        if (proc.getFixedSeed() > 0) t = U ("Semilla ") + juce::String (proc.getFixedSeed()) + U (" · fija");
        seedButton.setButtonText (t);
        seedButton.setTooltip (fromEngine ? U ("Copiar, fijar o repetir la semilla. ¿Por qué suena así?")
                                          : U ("Esta variación no viene del motor de reglas (IA, Claude, Tu melodía o Desde audio)."));
    }
    const bool has = proc.getSelected() != nullptr;
    const int d = (fp >= 0 ? proc.getLivePieceDensity (fp) : proc.getLiveDensity (ft)) + 2;
    for (int i = 0; i < densityButtons.size(); ++i)
    {
        densityButtons[i]->setToggleState (i == d, juce::dontSendNotification);
        densityButtons[i]->setEnabled (has && ! Palette::isRiserPiece (fp));
    }
    swingLiveBox.changeItemText (1, U ("Según género (") + juce::String (juce::roundToInt (genreSwing (proc.settings.style) * 100.0f)) + " %)");
    swingLiveBox.setSelectedItemIndex (juce::jlimit (-1, swingChoices() - 1, proc.settings.swing) + 1, juce::dontSendNotification);
    muteButton.setToggleState (proc.isMuted (ft, fp), juce::dontSendNotification);
    muteButton.setTooltip (U ("Mute de ") + trackName + U (" al escuchar. Varias a la vez con la M de la lista."));
    monoButton.setVisible (false);   // Mono está en el panel de cada pista
    if (ft == Instrument::Drums && fp < 0) refreshPanels();   // densidad del kit de la variación elegida
    monoButton.setToggleState (ft != Instrument::Drums && proc.isMono (ft), juce::dontSendNotification);
}

void RhythmAIEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (const int v = proc.settingsVersion.load(); v != seenSettingsVersion)
    {
        seenSettingsVersion = v;   // Claude (o Nuevo) cambió los ajustes: se muestran
        loadGlobals();
        pruneEyes();
        refreshPanels();
        for (auto* tv : views) tv->syncGrid();
        ghostChips.refresh();
        applyGhosts();
    }
    soloButton.setToggleState (proc.soloInstrument.load() >= 0, juce::dontSendNotification);
    refreshLiveButtons();
    trackList.repaint();
    if (const int v = proc.viewRequestVersion.load(); v != seenViewRequest)
    {
        seenViewRequest = v;       // Claude pidió ver una pista o todas
        const auto r = proc.viewRequest;
        if (r.all)
        {
            const auto f = focusedTrack();
            eyes.assign (1, Shown { f.first, f.second });
            rebuildStacks();
            views[0]->setAllMode (true);
            setFocus (0);
        }
        else if (r.instrument >= 0)
        {
            selectTrack (static_cast<Instrument> (r.instrument), r.piece);
        }
    }
    refresh();
}

void StatusChips::setChips (std::vector<Chip> c)
{
    if (c.size() == chips.size())
    {
        bool same = true;
        for (size_t i = 0; i < c.size(); ++i) same = same && c[i].name == chips[i].name && c[i].dot == chips[i].dot && c[i].detail == chips[i].detail;
        if (same) return;
    }
    chips = std::move (c);
    juce::StringArray tips;
    for (auto& k : chips) tips.add (k.name + ": " + k.detail);
    setTooltip (tips.joinIntoString ("\n"));
    repaint();
}

void StatusChips::paint (juce::Graphics& g)
{
    if (chips.empty()) return;
    const int w = getWidth() / (int) chips.size();
    auto r = getLocalBounds();
    g.setFont (juce::FontOptions (12.5f));
    for (auto& k : chips)
    {
        auto cell = r.removeFromLeft (w);
        g.setColour (k.dot);
        g.fillEllipse ((float) cell.getX() + 4.0f, (float) cell.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (Palette::dim);
        g.drawText (k.name, cell.withTrimmedLeft (18), juce::Justification::centredLeft, true);
    }
}

void RhythmAIEditor::updateChips()
{
    const juce::Colour on (0xff3cc9a7), warn (0xfff5c542), off (0xff6b717b);
    std::vector<StatusChips::Chip> c;
    switch (proc.getFl().getState())
    {
        case FlProject::State::Ready:           c.push_back ({ "FL", U ("conectado"), on }); break;
        case FlProject::State::ReadyNoPyscript: c.push_back ({ "FL", U ("conectado; falta el script del piano roll"), warn }); break;
        case FlProject::State::Busy:            c.push_back ({ "FL", U ("ocupado"), warn }); break;
        case FlProject::State::NoScript:        c.push_back ({ "FL", U ("sin el script del bridge en FL"), warn }); break;
        default:                                c.push_back ({ "FL", U ("sin conexión (se prueba al abrir Proyecto FL)"), off }); break;
    }
    const bool mcp = proc.getMcp().getPort() > 0;
    c.push_back ({ "Claude", mcp ? U ("listo en el puerto ") + juce::String (proc.getMcp().getPort()) : U ("el servidor MCP no está en marcha"), mcp ? on : off });
    const bool ia = proc.sourceLocalAI();
    c.push_back ({ "IA local", ia ? U ("encendida (Ollama)") : U ("apagada"), ia ? on : off });
    chips.setChips (std::move (c));
}

// La ventana real de FL (con su marco y barra de título) debe caber en el monitor: si se sale, se encoge el plugin.
void RhythmAIEditor::fitToScreen()
{
    auto* peer = getPeer();
    if (peer == nullptr || ! isShowing()) return;
    if (fitSkip > 0) { --fitSkip; return; }   // FL aún está moviendo su ventana tras el último ajuste
    // Primero se intenta subir/mover la ventana del plugin dentro del área útil (si es una ventana propia).
    if (ScreenFit::moveIntoWorkArea (peer->getNativeHandle())) { fitSkip = 1; return; }

    // Medida con JUCE: dónde está de verdad el plugin en la pantalla y cuánto sitio útil (sin la barra de Windows) le queda desde ahí.
    const auto sb = getScreenBounds();
    const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (sb);
    if (d == nullptr || getWidth() <= 0 || getHeight() <= 0) return;
    const double sy = (double) sb.getHeight() / (double) getHeight(), sx = (double) sb.getWidth() / (double) getWidth();
    // 2.0.59: 130 px de margen al abrir (el primer dibujado puede salir ~80 px más alto); 2.0.60: pasado 1,5 s, ya repintada,
    // la ventana recupera altura hasta dejar 40 px (marco de FL y aire), sin pasar del tamaño de diseño.
    const bool settled = relayoutTick >= 45;
    const int margin = settled ? 40 : 130;
    const int overY = sb.getBottom() - (d->userArea.getBottom() - margin);
    const int overX = sb.getRight() - (d->userArea.getRight() - 12);
    if (overY <= 0 && overX <= 0)
    {
        // Cabe: si ya se había encogido, se recuerda este tamaño (el de la apertura) para la próxima vez que se abra.
        if (! settled && fitKey.isNotEmpty() && fitTries > 3 && (getWidth() < 1440 || getHeight() < 900))
        { proc.setUserNumber (fitKey + "_w", getWidth()); proc.setUserNumber (fitKey + "_h", getHeight()); }
        // Ya repintada: si sobra sitio abajo, crece una vez (sin guardarlo).
        if (settled && ! grownBack && overY < -20 && getHeight() < 900)
        {
            grownBack = true;
            const int h = juce::jmin (900, getHeight() + (int) std::floor ((double) -overY / juce::jmax (0.1, sy)));
            if (h > getHeight()) { fitting = true; setSize (getWidth(), h); fitting = false; fitSkip = 1; repaint(); }
        }
        return;
    }
    const int w = juce::jmax (1100, getWidth() - (overX > 0 ? (int) std::ceil ((double) overX / juce::jmax (0.1, sx)) : 0));
    const int h = juce::jmax (600, getHeight() - (overY > 0 ? (int) std::ceil ((double) overY / juce::jmax (0.1, sy)) : 0));
    if (w != getWidth() || h != getHeight()) { fitting = true; setSize (w, h); fitting = false; fitSkip = 1; }
}

void RhythmAIEditor::relayoutSoon()
{
    if (! sizeReady) return;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<RhythmAIEditor> (this)]
    {
        if (safe == nullptr || ! safe->isShowing()) return;
        safe->resized();     // el diseño se calcula con el tamaño de ahora, no con el de la ventana anterior
        safe->repaint();
    });
}

void RhythmAIEditor::timerCallback()
{
    // Tras abrir o reabrir, el primer dibujado podía quedar con el diseño del tamaño anterior: se recoloca a los ~0,1, 0,3 y 1 s.
    if (++relayoutTick == 3 || relayoutTick == 10 || relayoutTick == 30) { resized(); repaint(); }
    if (relayoutTick == 6 && isShowing() && getWidth() > 200)
    {
        // Un cambio de tamaño real (+1 px y vuelta) obliga a Windows y a JUCE a rehacer el dibujo desde cero, como hacía el clic.
        const int w = getWidth(), h = getHeight();
        fitting = true; setSize (w + 1, h); setSize (w, h); fitting = false; fitSkip = 1;
        repaint();
    }
    if (++fitTick % 10 == 0)
    {
        // Durante los primeros 12 s y después cada vez que FL cambia el sitio de la ventana.
        const auto where = getScreenPosition();
        if (fitTries < 40 || where != lastScreenPos) { ++fitTries; lastScreenPos = where; fitToScreen(); }
    }   // cada 0,3 s durante los primeros 12 s: FL tarda en colocar su ventana
    // El tempo de FL se sigue solo cuando FL lo cambia; si no, el que pone el género (o tú) no se pisa cada medio segundo.
    if (auto b = proc.hostBpm.load(); b > 0.0 && lastHostBpm <= 0.0)
        lastHostBpm = b;   // la primera lectura (al abrir o reabrir la ventana) solo se anota: no pisa el tempo del género ni el guardado
    else if (auto b2 = proc.hostBpm.load(); b2 > 0.0 && std::abs (b2 - lastHostBpm) > 0.01)
    {
        const double b = b2;
        lastHostBpm = b;
        if (std::abs (b - bpmSlider.getValue()) > 0.5) bpmSlider.setValue (juce::jlimit (50.0, 300.0, b), juce::dontSendNotification);
    }
    generateButton.setButtonText (proc.isGenerating() ? "Cancelar" : "Generar");
    melodyButton.setButtonText (proc.isRecording() ? U ("● Grabando (") + juce::String (proc.recordedNoteCount()) + ")" : U ("Tu melodía"));
    undoButton.setEnabled (proc.canUndo());
    undoButton.setTooltip (proc.canUndo() ? U ("Deshacer: ") + proc.undoName() + " (Ctrl+Z)" : U ("No hay nada que deshacer."));
    updateHelpBar();
    if (playButton.getToggleState() != proc.internalPlay.load())
    {
        playButton.setToggleState (proc.internalPlay.load(), juce::dontSendNotification);
        playButton.setButtonText (proc.internalPlay.load() ? "Parar" : "Escuchar");
    }
    for (auto* v : views) v->repaint();
}

void RhythmAIEditor::showSettings()
{
    SettingsPanel::Actions act;
    act.scale = [this] (float f) { setScaleFactor (f); };
    act.tooltips = [this] (bool on) { tooltips.reset (on ? new juce::TooltipWindow (this, 900) : nullptr); };
    act.guide = [this] { showGuide(); };
    act.changed = [this] { status.setText (proc.statusText, juce::dontSendNotification); };
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new SettingsPanel (proc, std::move (act)));
    o.content->setSize (680, 540);
    o.dialogTitle = "Ajustes de Rhythm AI";
    o.dialogBackgroundColour = Palette::bg;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = false;
    o.resizable = false;
    o.escapeKeyTriggersCloseButton = true;
    o.launchAsync();
}

// ----------------------------------------------------------------------------- Semilla y traza

namespace
{
    // "¿Por qué suena así?": cada valor de la variación elegida y quién lo decidió.
    class ExplainPanel : public juce::Component
    {
    public:
        ExplainPanel (const std::vector<Engine::TraceRow>& rows, juce::String csvText)
            : csv (std::move (csvText))
        {
            static const std::map<juce::String, juce::String> names {
                { "estilo", U ("estilo") }, { "emocion", U ("emoción") }, { "parte", "parte" }, { "usuario", U ("tú") },
                { "descripcion", U ("descripción") }, { "azar", "azar" }, { "fabrica", U ("de fábrica") } };
            juce::String text, last;
            int hidden = 0;
            for (auto& r : rows)
            {
                if ((r.origin == "estilo" && r.detail == U ("valor neutro")) || r.origin == "fabrica") { ++hidden; continue; }
                if (r.track != last) { text << (last.isEmpty() ? "" : "\n") << r.track.toUpperCase() << "\n"; last = r.track; }
                const auto it = names.find (r.origin);
                text << "  " << r.setting << ": " << r.value << "   (" << (it != names.end() ? it->second : r.origin);
                if (r.detail.isNotEmpty()) text << ", " << r.detail;
                text << ")\n";
            }
            text << "\n" << juce::String (hidden) << U (" valores neutros o de fábrica no se muestran; el CSV los lleva todos.");
            editor.setMultiLine (true);
            editor.setReadOnly (true);
            editor.setScrollbarsShown (true);
            editor.setFont (juce::FontOptions (14.0f));
            editor.setColour (juce::TextEditor::backgroundColourId, Palette::panel);
            editor.setColour (juce::TextEditor::textColourId, Palette::text);
            editor.setText (text, false);
            addAndMakeVisible (editor);
            copy.setButtonText ("Copiar como CSV");
            copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (csv); copy.setButtonText ("Copiado"); };
            addAndMakeVisible (copy);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (10);
            copy.setBounds (r.removeFromBottom (30).removeFromRight (160));
            r.removeFromBottom (8);
            editor.setBounds (r);
        }
    private:
        juce::String csv;
        juce::TextEditor editor;
        juce::TextButton copy;
    };
}

// ----------------------------------------------------------------------------- Proyecto FL (#28)

namespace
{
    // Lo que hay en el proyecto de FL abierto, en solo lectura. Nunca espera a FL: cada lectura
    // avisa al terminar (ADR 0003), y una orden a la vez (ADR 0008).
    class FlProjectPanel : public juce::Component
    {
    public:
        explicit FlProjectPanel (FlProject& f) : fl (f)
        {
            state.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            state.setColour (juce::Label::textColourId, Palette::text);
            addAndMakeVisible (state);
            note.setText (U ("Solo lectura: Rhythm AI 2 mira tu proyecto y no cambia nada en FL. Necesita el script "
                             "\"Claude Bridge v2\" en la entrada FLStudioMCP RX. No conecta solo al abrir el proyecto: "
                             "pulsa Conectar cuando FL haya terminado de cargarlo."), juce::dontSendNotification);
            note.setColour (juce::Label::textColourId, Palette::text.withAlpha (0.7f));
            note.setFont (juce::FontOptions (13.0f));
            addAndMakeVisible (note);
            connect.onClick = [this] { fl.connect(); refreshState(); };
            update.onClick = [this] { readAll(); };
            addAndMakeVisible (connect);
            addAndMakeVisible (update);
            list.setMultiLine (true);
            list.setReadOnly (true);
            list.setScrollbarsShown (true);
            list.setFont (juce::FontOptions (14.0f));
            list.setColour (juce::TextEditor::backgroundColourId, Palette::panel);
            list.setColour (juce::TextEditor::textColourId, Palette::text);
            addAndMakeVisible (list);
            fl.onChange = [safe = juce::Component::SafePointer<FlProjectPanel> (this)] { if (safe != nullptr) safe->refreshState(); };
            fl.setWatching (true);
            refreshState();
            showCached();
        }
        ~FlProjectPanel() override
        {
            fl.setWatching (false);
            fl.onChange = nullptr;
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            auto top = r.removeFromTop (30);
            update.setBounds (top.removeFromRight (110).reduced (0, 2));
            top.removeFromRight (6);
            connect.setBounds (top.removeFromRight (110).reduced (0, 2));
            state.setBounds (top);
            note.setBounds (r.removeFromTop (48));
            r.removeFromTop (6);
            list.setBounds (r);
        }
    private:
        void refreshState()
        {
            const auto s = fl.getState();
            auto text = FlProject::stateText (s);
            if (s == FlProject::State::NoScript || s == FlProject::State::Disconnected)
                if (const auto d = fl.getDetail(); d.isNotEmpty()) text << " (" << d.substring (0, 90) << ")";
            state.setText (text, juce::dontSendNotification);
            const bool linked = s == FlProject::State::Ready || s == FlProject::State::ReadyNoPyscript || s == FlProject::State::Busy;
            connect.setButtonText (linked ? U ("Reconectar") : U ("Conectar"));
            update.setEnabled (s != FlProject::State::Disconnected);
        }
        void readAll()
        {
            // En serie: la siguiente lectura sale cuando llega la anterior (o vence su plazo).
            auto safe = juce::Component::SafePointer<FlProjectPanel> (this);
            static const juce::StringArray order { "estado", "canales", "mixer", "patrones" };
            auto stepPtr = std::make_shared<std::function<void (int)>>();
            *stepPtr = [safe, stepPtr] (int k)
            {
                if (safe == nullptr || k >= order.size()) { if (safe != nullptr) safe->showCached(); return; }
                safe->fl.read (order[k], [safe, stepPtr, k] (bool ok, const juce::var&, const juce::String& error)
                {
                    if (safe == nullptr) return;
                    if (! ok) { safe->list.setText (U ("FL no ha respondido: ") + error, false); safe->refreshState(); return; }
                    (*stepPtr) (k + 1);
                });
            };
            list.setText (U ("Leyendo de FL..."), false);
            (*stepPtr) (0);
        }
        void showCached()
        {
            juce::String t;
            const auto st = fl.lastRead ("estado");
            if (st.isObject())
                t << "PROYECTO\n  Tempo " << st["tempo"].toString() << " BPM · " << ((bool) st["playing"] ? "sonando" : "parado")
                  << U (" · modo ") << (st["mode"].toString() == "song" ? U ("canción") : U ("pattern"))
                  << U (" · pattern ") << st["pattern"].toString() << "\n\n";
            auto section = [&t] (const juce::String& title, const juce::var& rows, std::function<juce::String (const juce::var&)> line)
            {
                if (auto* a = rows.getArray())
                {
                    t << title << " (" << a->size() << ")\n";
                    for (auto& r : *a) t << "  " << line (r) << "\n";
                    t << "\n";
                }
            };
            auto pct = [] (const juce::var& v) { return juce::String (juce::roundToInt ((double) v * 100.0)) + " %"; };
            section ("CANALES", fl.lastRead ("canales"), [pct] (const juce::var& r)
            {
                return juce::String ((int) r["indice"] + 1) + ". " + r["nombre"].toString() + "  (" + r["tipo"].toString() + U (") · vol ")
                     + pct (r["vol"]) + U (" · mixer ") + r["mixer"].toString() + ((bool) r["mute"] ? U (" · mute") : juce::String());
            });
            section ("MIXER", fl.lastRead ("mixer"), [pct] (const juce::var& r)
            {
                return juce::String ((int) r["indice"] == 0 ? "Master" : r["indice"].toString() + ". " + r["nombre"].toString())
                     + U (" · vol ") + pct (r["vol"]) + ((bool) r["mute"] ? U (" · mute") : juce::String());
            });
            section ("PATTERNS", fl.lastRead ("patrones"), [] (const juce::var& r)
            {
                return r["indice"].toString() + ". " + r["nombre"].toString() + U (" · ") + r["len"].toString() + U (" pasos");
            });
            list.setText (t.isEmpty() ? U ("Pulsa Conectar y luego Actualizar para ver canales, mixer y patterns.") : t, false);
        }

        FlProject& fl;
        juce::Label state, note;
        juce::TextButton connect { "Conectar" }, update { "Actualizar" };
        juce::TextEditor list;
    };
}

void RhythmAIEditor::showFlProject()
{
    if (flWindow != nullptr) { flWindow->toFront (true); return; }
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new FlProjectPanel (proc.getFl()));
    o.content->setSize (620, 560);
    o.dialogTitle = U ("Proyecto FL");
    o.dialogBackgroundColour = Palette::bg;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = false;
    o.resizable = true;
    o.escapeKeyTriggersCloseButton = true;
    flWindow = o.launchAsync();
}

// ----------------------------------------------------------------------------- Enviar a FL (#32)

namespace
{
    // Cada pista y pieza de la variación elegida -> el canal real del proyecto que elige Pablo (pedido del 19 dic:
    // "kick a channel 1, clap a channel 2"). Se propone por el nombre del canal y se guarda con el proyecto.
    class SendToFlPanel : public juce::Component
    {
    public:
        explicit SendToFlPanel (RhythmAIProcessor& p) : proc (p), fl (p.getFl()), sender (p.getFlSender())
        {
            title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            title.setColour (juce::Label::textColourId, Palette::text);
            addAndMakeVisible (title);
            note.setText (U ("Elige a qué canal de tu proyecto va cada pista. La batería en semicorcheas va a los pasos del "
                             "Channel Rack; lo demás, al piano roll del canal. Se escribe en el pattern que tengas abierto en FL. "
                             "Deshacer último envío vuelve a dejar lo que había."), juce::dontSendNotification);
            note.setColour (juce::Label::textColourId, Palette::text.withAlpha (0.7f));
            note.setFont (juce::FontOptions (13.0f));
            addAndMakeVisible (note);
            readButton.onClick = [this] { readChannels(); };
            addAndMakeVisible (readButton);
            copyToggle.setToggleState (proc.flCopyPattern, juce::dontSendNotification);
            copyToggle.onClick = [this] { proc.flCopyPattern = copyToggle.getToggleState(); };
            copyToggle.setTooltip (U ("Antes de escribir, FL hace una copia del pattern (como red de seguridad)."));
            addAndMakeVisible (copyToggle);
            sendButton.setColour (juce::TextButton::buttonColourId, Palette::accent);
            sendButton.setColour (juce::TextButton::textColourOffId, Palette::bg);
            sendButton.onClick = [this] { doSend(); };
            undoButton.onClick = [this] { doUndo(); };
            addAndMakeVisible (sendButton);
            addAndMakeVisible (undoButton);
            progress.setColour (juce::Label::textColourId, Palette::text);
            progress.setFont (juce::FontOptions (13.0f));
            progress.setJustificationType (juce::Justification::topLeft);
            addAndMakeVisible (progress);
            viewport.setViewedComponent (&rows, false);
            viewport.setScrollBarsShown (true, false);
            addAndMakeVisible (viewport);
            sender.onProgress = [safe = juce::Component::SafePointer<SendToFlPanel> (this)] (const juce::String& t)
            {
                if (safe != nullptr) safe->progress.setText (t, juce::dontSendNotification);
            };
            buildRows();
            if (FlSend::channelsFrom (fl.lastRead ("canales")).empty()) readChannels();
            refreshButtons();
        }
        ~SendToFlPanel() override { sender.onProgress = nullptr; }

        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            auto top = r.removeFromTop (30);
            readButton.setBounds (top.removeFromRight (130).reduced (0, 2));
            title.setBounds (top);
            note.setBounds (r.removeFromTop (52));
            r.removeFromTop (4);
            auto bottom = r.removeFromBottom (34);
            sendButton.setBounds (bottom.removeFromRight (120).reduced (0, 2));
            bottom.removeFromRight (6);
            undoButton.setBounds (bottom.removeFromRight (170).reduced (0, 2));
            copyToggle.setBounds (bottom);
            progress.setBounds (r.removeFromBottom (54));
            r.removeFromBottom (4);
            viewport.setBounds (r);
            layoutRows();
        }

    private:
        struct Row { juce::String track; std::unique_ptr<juce::Label> label; std::unique_ptr<juce::ComboBox> box; };

        void buildRows()
        {
            clips = proc.clipsToSend();
            const auto chans = FlSend::channelsFrom (fl.lastRead ("canales"));
            items.clear();
            std::vector<int> used;
            for (auto& c : clips)
            {
                Row row;
                row.track = c.track;
                row.label = std::make_unique<juce::Label> (juce::String(), FlSend::labelFor (c.track) + U (" · ") + juce::String (c.notes.size()) + " notas");
                row.label->setColour (juce::Label::textColourId, Palette::text);
                row.box = std::make_unique<juce::ComboBox>();
                row.box->addItem (U ("No enviar"), 1);
                for (auto& ch : chans) row.box->addItem (juce::String (ch.index + 1) + ". " + ch.name, ch.index + 2);
                // Lo guardado manda (por nombre, por si los canales se movieron); si no, se propone por nombre.
                int pick = -1;
                const auto savedName = proc.flMapName (c.track);
                if (savedName.isNotEmpty())
                {
                    for (auto& ch : chans) if (ch.name == savedName && ch.index == proc.flMapIndex (c.track)) pick = ch.index;
                    if (pick < 0) for (auto& ch : chans) if (ch.name == savedName) { pick = ch.index; break; }
                }
                if (pick < 0 && savedName.isEmpty()) pick = FlSend::propose (c.track, chans, used);
                if (pick >= 0) used.push_back (pick);
                row.box->setSelectedId (pick >= 0 ? pick + 2 : 1, juce::dontSendNotification);
                const auto track = c.track;
                auto* box = row.box.get();
                row.box->onChange = [this, track, box, chans]
                {
                    const int idx = box->getSelectedId() - 2;
                    juce::String name;
                    for (auto& ch : chans) if (ch.index == idx) name = ch.name;
                    proc.setFlMap (track, idx, name.isNotEmpty() ? name : juce::String ("?"));
                };
                if (pick >= 0) for (auto& ch : chans) if (ch.index == pick) proc.setFlMap (c.track, pick, ch.name);
                rows.addAndMakeVisible (*row.label);
                rows.addAndMakeVisible (*row.box);
                items.push_back (std::move (row));
            }
            const auto state = fl.getState();
            title.setText (clips.empty() ? U ("No hay nada que enviar: pulsa Generar y elige una variación.")
                           : chans.empty() ? U ("Lee los canales de FL para elegir a dónde va cada pista.")
                           : U ("Variación elegida → canales de tu proyecto (") + FlProject::stateText (state) + ")", juce::dontSendNotification);
            layoutRows();
            refreshButtons();
        }

        void layoutRows()
        {
            const int w = juce::jmax (200, viewport.getWidth() - viewport.getScrollBarThickness());
            int y = 0;
            for (auto& row : items)
            {
                row.label->setBounds (0, y, w / 3, 28);
                row.box->setBounds (w / 3 + 6, y + 2, w - w / 3 - 6, 24);
                y += 32;
            }
            rows.setSize (w, juce::jmax (y, 10));
        }

        void refreshButtons()
        {
            const bool busy = sender.isRunning();
            sendButton.setEnabled (! busy && ! clips.empty());
            undoButton.setEnabled (! busy && sender.canUndo());
            readButton.setEnabled (! busy);
        }

        void readChannels()
        {
            progress.setText (U ("Leyendo los canales de FL..."), juce::dontSendNotification);
            auto safe = juce::Component::SafePointer<SendToFlPanel> (this);
            fl.read ("canales", [safe] (bool ok, const juce::var&, const juce::String& error)
            {
                if (safe == nullptr) return;
                safe->progress.setText (ok ? U ("Canales leídos.") : U ("FL no ha respondido: ") + error
                                             + U (". Abre FL con el script \"Claude Bridge v2\" y vuelve a pulsar Leer canales."), juce::dontSendNotification);
                safe->buildRows();
            });
        }

        void doSend()
        {
            clips = proc.clipsToSend();   // la variación elegida ahora mismo
            std::vector<FlSender::Job> jobs;
            const auto chans = FlSend::channelsFrom (fl.lastRead ("canales"));
            for (auto& c : clips)
            {
                FlSender::Job j;
                j.clip = c;
                for (auto& row : items)
                    if (row.track == c.track) j.channel = row.box->getSelectedId() - 2;
                for (auto& ch : chans) if (ch.index == j.channel) j.channelName = ch.name;
                if (j.channel >= 0) jobs.push_back (std::move (j));
            }
            auto safe = juce::Component::SafePointer<SendToFlPanel> (this);
            sender.send (std::move (jobs), proc.flCopyPattern, [safe] (bool, const juce::String& text)
            {
                if (safe == nullptr) return;
                safe->progress.setText (text, juce::dontSendNotification);
                safe->refreshButtons();
            });
            refreshButtons();
        }

        void doUndo()
        {
            auto safe = juce::Component::SafePointer<SendToFlPanel> (this);
            sender.undo ([safe] (bool, const juce::String& text)
            {
                if (safe == nullptr) return;
                safe->progress.setText (text, juce::dontSendNotification);
                safe->refreshButtons();
            });
            refreshButtons();
        }

        RhythmAIProcessor& proc;
        FlProject& fl;
        FlSender& sender;
        std::vector<Engine::Clip> clips;
        std::vector<Row> items;
        juce::Label title, note, progress;
        juce::TextButton readButton { U ("Leer canales") }, sendButton { "Enviar" }, undoButton { U ("Deshacer último envío") };
        juce::ToggleButton copyToggle { U ("Copia del pattern antes de enviar") };
        juce::Viewport viewport;
        juce::Component rows;
    };
}

void RhythmAIEditor::showSendToFl()
{
    if (proc.getSelected() == nullptr)
    {
        proc.statusText = U ("No hay ninguna variación que enviar: pulsa Generar primero.");
        refresh();
        return;
    }
    if (sendWindow != nullptr) delete sendWindow.getComponent();   // se abre de nuevo con la variación elegida ahora
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new SendToFlPanel (proc));
    o.content->setSize (640, 560);
    o.dialogTitle = U ("Enviar a FL");
    o.dialogBackgroundColour = Palette::bg;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = false;
    o.resizable = true;
    o.escapeKeyTriggersCloseButton = true;
    sendWindow = o.launchAsync();
}

// ----------------------------------------------------------------------------- Patrones por género (#29)

namespace
{
    juce::Colour originColour (const juce::String& letter)
    {
        if (letter == "G") return juce::Colour (0xff4aa8ff);
        if (letter == "E") return juce::Colour (0xffb18cff);
        if (letter == "P") return juce::Colour (0xff8b919b);
        if (letter == "U") return juce::Colour (0xff3cc9a7);
        if (letter == "D") return juce::Colour (0xffff6fa8);
        if (letter == "A") return juce::Colour (0xfff5c542);
        if (letter == "C") return juce::Colour (0xffff9a5c);
        return juce::Colour (0xff4a4f57);
    }

    void drawBadge (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& letter)
    {
        g.setColour (originColour (letter));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (letter == "A" ? juce::Colours::black : juce::Colours::white);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (letter, r, juce::Justification::centred);
    }

    // Lista de patrones por género: valor real de cada ajuste en el género A y en el B, de dónde sale y aviso.
    // Ventana aparte en la Fase 1; en la interfaz 2.0 (#37) pasa a ser la pestaña "Patrones por género".
    class PatternsPanel : public juce::Component, private juce::ListBoxModel
    {
    public:
        explicit PatternsPanel (RhythmAIProcessor& p) : proc (p)
        {
            for (auto& g : Style::genres()) { genreA.addItem (g.profile.name, genreA.getNumItems() + 1); genreB.addItem (g.profile.name, genreB.getNumItems() + 1); }
            const auto current = Style::find (proc.settings.style).profile.name;
            genreA.setText (current, juce::dontSendNotification);
            genreB.setText (current == "Hardstyle" ? "Gabber 90s" : "Hardstyle", juce::dontSendNotification);
            mood.addItem (U ("Según género"), 1);
            for (auto& m : Mood::all()) mood.addItem (m.name, mood.getNumItems() + 1);
            mood.addItem (Mood::randomName(), mood.getNumItems() + 1);
            mood.setText (proc.settings.mood.isEmpty() ? U ("Según género") : proc.settings.mood, juce::dontSendNotification);
            for (int k : Arrange::menuOrder()) part.addItem (Arrange::name (k), k + 1);
            part.setSelectedId (proc.settings.part + 1, juce::dontSendNotification);
            vary.addItemList ({ "No", "Un poco", "Mucho" }, 1);
            vary.setSelectedId (proc.settings.vary + 1, juce::dontSendNotification);
            show.addItemList ({ "Todos", "Solo avisos", "Solo lo que cambia" }, 1);
            show.setSelectedId (1, juce::dontSendNotification);
            fillVariations();
            for (auto* c : { &genreA, &genreB, &mood, &part, &vary, &variation, &show })
            {
                c->onChange = [this] { rebuild(); };
                addAndMakeVisible (*c);
            }
            genreA.onChange = [this] { fillVariations(); rebuild(); };
            const juce::String names[] = { U ("Género"), "Comparar con", U ("Emoción"), "Parte", "Variar estilo", U ("Variación"), "Mostrar" };
            for (int i = 0; i < 7; ++i)
            {
                captions[i].setText (names[i], juce::dontSendNotification);
                captions[i].setColour (juce::Label::textColourId, Palette::dim);
                captions[i].setFont (juce::FontOptions (12.0f));
                addAndMakeVisible (captions[i]);
            }
            copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (Engine::patternText (rows, query())); copy.setButtonText ("Copiado"); };
            exportCsv.onClick = [this] { saveCsv(); };
            addAndMakeVisible (copy);
            addAndMakeVisible (exportCsv);
            list.setModel (this);
            list.setRowHeight (26);
            list.setColour (juce::ListBox::backgroundColourId, Palette::panel);
            addAndMakeVisible (list);
            footer.setText (U ("El valor que usó de verdad el motor, no el nombre del menú. Si dos géneros salen iguales en todo, algo no se aplica."),
                            juce::dontSendNotification);
            footer.setColour (juce::Label::textColourId, Palette::dim);
            footer.setFont (juce::FontOptions (12.5f));
            addAndMakeVisible (footer);
            rebuild();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Palette::bg);
            auto side = sideArea;
            g.setColour (Palette::panel);
            g.fillRoundedRectangle (side.toFloat(), 6.0f);
            side = side.reduced (14);
            g.setColour (Palette::dim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (U ("DE DÓNDE SALE CADA VALOR"), side.removeFromTop (22), juce::Justification::centredLeft);
            static const char* const legend[][2] = { { "G", "del género (estilo)" }, { "E", "de la emoción" }, { "P", "de la parte (Drop, Groove...)" },
                                                     { "U", "lo cambiaste tú" }, { "D", "de la descripción o Claude" }, { "A", "salió al azar (con semilla)" },
                                                     { "C", "lo eligió el crítico interno (Fase 2)" }, { "\xc2\xb7", "de fábrica: nadie lo cambia" } };
            g.setFont (juce::FontOptions (13.0f));
            for (auto& l : legend)
            {
                auto r = side.removeFromTop (24);
                drawBadge (g, r.removeFromLeft (20).withSizeKeepingCentre (20, 18).toFloat(), juce::String::fromUTF8 (l[0]));
                g.setColour (Palette::text);
                g.drawText (juce::String::fromUTF8 (l[1]), r.withTrimmedLeft (8), juce::Justification::centredLeft);
            }
            side.removeFromTop (14);
            g.setColour (Palette::dim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (U ("RESUMEN"), side.removeFromTop (22), juce::Justification::centredLeft);
            std::map<juce::String, int> count;
            int warnings = 0, same = 0;
            for (auto& r : rows) { ++count[Engine::originLetter (r.a.origin)]; warnings += r.level == 2; same += r.level == 0; }
            const std::vector<std::pair<juce::String, int>> summary {
                { U ("Ajustes mirados"), (int) rows.size() }, { U ("Del género"), count["G"] }, { U ("De la emoción"), count["E"] },
                { U ("De la parte"), count["P"] }, { U ("Tuyos"), count["U"] }, { U ("De la descripción"), count["D"] },
                { U ("Al azar"), count["A"] }, { U ("De fábrica"), count[Engine::originLetter ("fabrica")] },
                { U ("Avisos"), warnings }, { U ("Iguales que ") + Style::find (genreB.getText()).profile.name, same } };
            g.setFont (juce::FontOptions (13.5f));
            for (auto& [label, n] : summary)
            {
                auto r = side.removeFromTop (22);
                const bool hot = (label == U ("Al azar") || label == U ("Avisos")) && n > 0;
                g.setColour (hot ? juce::Colour (0xfff5c542) : Palette::text);
                g.drawText (label, r, juce::Justification::centredLeft);
                g.drawText (juce::String (n), r, juce::Justification::centredRight);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            auto filters = r.removeFromTop (50);
            exportCsv.setBounds (filters.removeFromRight (120).removeFromBottom (30));
            filters.removeFromRight (8);
            copy.setBounds (filters.removeFromRight (150).removeFromBottom (30));
            filters.removeFromRight (12);
            juce::ComboBox* boxes[] = { &genreA, &genreB, &mood, &part, &vary, &variation, &show };
            const int w = filters.getWidth() / 7;
            for (int i = 0; i < 7; ++i)
            {
                auto col = filters.removeFromLeft (w).reduced (3, 0);
                captions[i].setBounds (col.removeFromTop (18));
                boxes[i]->setBounds (col.removeFromTop (30));
            }
            footer.setBounds (r.removeFromBottom (24));
            r.removeFromTop (10);
            sideArea = r.removeFromRight (280);
            r.removeFromRight (10);
            header = r.removeFromTop (26);
            list.setBounds (r);
        }

        void paintOverChildren (juce::Graphics& g) override
        {
            g.setColour (Palette::dim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            auto h = header;
            const auto cols = columns (h.getWidth());
            const auto a = Style::find (genreA.getText()).profile.name, b = Style::find (genreB.getText()).profile.name;
            g.drawText ("Ajuste", h.withX (h.getX() + cols[0]).withWidth (cols[1] - cols[0]), juce::Justification::centredLeft);
            g.drawText (a, h.withX (h.getX() + cols[1]).withWidth (cols[2] - cols[1]), juce::Justification::centredLeft);
            g.drawText (b, h.withX (h.getX() + cols[2]).withWidth (cols[3] - cols[2]), juce::Justification::centredLeft);
            g.drawText ("Aviso", h.withX (h.getX() + cols[3]).withWidth (h.getWidth() - cols[3]), juce::Justification::centredLeft);
        }

    private:
        struct Line { bool isHeader = false; juce::String track; const Engine::PatternRow* row = nullptr; };

        static std::array<int, 4> columns (int width)
        {
            return { 12, juce::roundToInt (width * 0.27), juce::roundToInt (width * 0.52), juce::roundToInt (width * 0.77) };
        }

        Engine::PatternQuery query() const
        {
            Engine::PatternQuery q;
            q.styleA = genreA.getText();
            q.styleB = genreB.getText();
            q.mood = mood.getSelectedId() <= 1 ? juce::String() : mood.getText();
            q.part = juce::jmax (0, part.getSelectedId() - 1);
            q.vary = juce::jmax (0, vary.getSelectedId() - 1);
            q.seed = proc.getLastSeed() > 0 ? proc.getLastSeed() : 1;
            const int v = variation.getSelectedId() - 2;   // 1 = sin generar; 2.. = variación 1..
            const auto& vars = proc.getVariations();
            if (v >= 0 && v < (int) vars.size() && vars[(size_t) v].seed != 0)
            {
                q.variation = &vars[(size_t) v];
                q.generatedWith = proc.getGeneratedWith();
                q.mood = q.generatedWith.mood;
                q.part = vars[(size_t) v].part;
                q.vary = q.generatedWith.vary;
            }
            return q;
        }

        void fillVariations()
        {
            variation.clear (juce::dontSendNotification);
            variation.addItem (U ("Sin generar · semilla ") + juce::String (proc.getLastSeed() > 0 ? proc.getLastSeed() : 1), 1);
            const bool sameGenre = Style::find (proc.getGeneratedWith().style).profile.name == Style::find (genreA.getText()).profile.name;
            const auto& vars = proc.getVariations();
            for (size_t i = 0; i < vars.size(); ++i)
                if (sameGenre && vars[i].seed != 0)
                    variation.addItem (juce::String ((int) i + 1) + U (" · semilla ") + juce::String (vars[i].seed), (int) i + 2);
            variation.setSelectedId (1, juce::dontSendNotification);
        }

        void rebuild()
        {
            const bool fromVariation = variation.getSelectedId() > 1;
            mood.setEnabled (! fromVariation);
            part.setEnabled (! fromVariation);
            vary.setEnabled (! fromVariation);
            rows = Engine::patternTable (query());
            lines.clear();
            juce::String last;
            const int mode = show.getSelectedId();
            for (auto& r : rows)
            {
                if (mode == 2 && r.level < 2) continue;
                if (mode == 3 && r.level == 0) continue;
                if (r.track != last) { lines.push_back ({ true, r.track, nullptr }); last = r.track; }
                lines.push_back ({ false, r.track, &r });
            }
            copy.setButtonText ("Copiar para Claude");
            list.updateContent();
            list.repaint();
            repaint();
        }

        void saveCsv()
        {
            const auto q = query();
            const auto a = Style::find (q.styleA).profile, b = Style::find (q.styleB).profile;
            const auto seed = q.variation != nullptr ? q.variation->seed : q.seed;
            std::vector<Engine::TraceRow> ra, rb;
            for (auto& r : rows) { ra.push_back (r.a); if (r.b.value.isNotEmpty()) rb.push_back (r.b); }
            const int v = variation.getSelectedId() - 1;
            auto csv = Engine::toCsv (ra, { a.family, a.name, q.mood, Arrange::name (q.part), seed, juce::jmax (0, v) });
            csv << Engine::toCsv (rb, { b.family, b.name, q.mood, Arrange::name (q.part), seed, 0 }).fromFirstOccurrenceOf ("\n", false, false);
            const auto name = "patrones-" + a.name + "-vs-" + b.name + ".csv";
            chooser = std::make_unique<juce::FileChooser> (U ("Exportar CSV"),
                juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name), "*.csv");
            auto safe = juce::Component::SafePointer<PatternsPanel> (this);
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                [safe, csv] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (safe == nullptr || f == juce::File()) return;
                    const bool ok = f.withFileExtension ("csv").replaceWithText (csv, false, false, "\r\n");
                    safe->exportCsv.setButtonText (ok ? U ("Guardado") : U ("No se pudo"));
                });
        }

        int getNumRows() override { return (int) lines.size(); }

        void paintListBoxItem (int index, juce::Graphics& g, int width, int height, bool) override
        {
            if (! juce::isPositiveAndBelow (index, (int) lines.size())) return;
            const auto& l = lines[(size_t) index];
            const auto cols = columns (width);
            if (l.isHeader)
            {
                g.setColour (Palette::text);
                g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                g.drawText (l.track, cols[0], 0, width, height, juce::Justification::centredLeft);
                return;
            }
            const auto& r = *l.row;
            if (r.level == 2) { g.setColour (juce::Colour (0x33f5c542)); g.fillRect (0, 0, width, height); }
            g.setColour (Palette::line);
            g.drawHorizontalLine (height - 1, 0.0f, (float) width);
            g.setFont (juce::FontOptions (13.5f));
            g.setColour (Palette::text);
            g.drawText (r.setting.replace ("/", U (" › ")), cols[0] + 14, 0, cols[1] - cols[0] - 18, height, juce::Justification::centredLeft, true);
            auto cell = [&] (const Engine::TraceRow& t, int x0, int x1)
            {
                if (t.value.isEmpty()) { g.setColour (Palette::faint); g.drawText (U ("—"), x0, 0, x1 - x0, height, juce::Justification::centredLeft); return; }
                drawBadge (g, juce::Rectangle<float> ((float) x0, (height - 18) * 0.5f, 20.0f, 18.0f), Engine::originLetter (t.origin));
                g.setFont (juce::FontOptions (13.5f));
                g.setColour (Palette::text);
                g.drawText (t.value, x0 + 28, 0, x1 - x0 - 36, height, juce::Justification::centredLeft, true);
            };
            cell (r.a, cols[1], cols[2]);
            cell (r.b, cols[2], cols[3]);
            g.setFont (juce::FontOptions (13.5f));
            g.setColour (r.level == 2 ? juce::Colour (0xfff5c542) : r.level == 1 ? juce::Colour (0xff3cc9a7) : Palette::faint);
            g.drawText (r.warning, cols[3], 0, width - cols[3] - 6, height, juce::Justification::centredLeft, true);
        }

        juce::String getTooltipForRow (int index) override
        {
            if (! juce::isPositiveAndBelow (index, (int) lines.size()) || lines[(size_t) index].isHeader) return {};
            const auto& r = *lines[(size_t) index].row;
            return r.a.value + U (": ") + r.a.origin + (r.a.detail.isNotEmpty() ? " (" + r.a.detail + ")" : juce::String());
        }

        RhythmAIProcessor& proc;
        juce::ComboBox genreA, genreB, mood, part, vary, variation, show;
        juce::Label captions[7], footer;
        juce::TextButton copy { "Copiar para Claude" }, exportCsv { "Exportar CSV" };
        juce::ListBox list;
        juce::Rectangle<int> sideArea, header;
        std::vector<Engine::PatternRow> rows;
        std::vector<Line> lines;
        std::unique_ptr<juce::FileChooser> chooser;
    };
}

void RhythmAIEditor::showPatterns()
{
    if (patternsWindow != nullptr) { patternsWindow->toFront (true); return; }
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new PatternsPanel (proc));
    o.content->setSize (1280, 760);
    o.dialogTitle = U ("Patrones por género");
    o.dialogBackgroundColour = Palette::bg;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = false;
    o.resizable = true;
    o.escapeKeyTriggersCloseButton = true;
    patternsWindow = o.launchAsync();
}

void RhythmAIEditor::showSeedMenu()
{
    const auto seed = proc.getLastSeed();
    const auto* sel = proc.getSelected();
    const bool fromEngine = sel != nullptr && sel->seed != 0 && seed > 0;
    juce::PopupMenu m;
    m.addItem (1, U ("Copiar la semilla ") + juce::String (seed), fromEngine);
    if (proc.getFixedSeed() > 0)
        m.addItem (2, U ("Soltar la semilla ") + juce::String (proc.getFixedSeed()) + U (" (una nueva en cada Generar)"));
    else
        m.addItem (3, U ("Fijar la semilla ") + juce::String (seed) + U (" (Generar repite la idea)"), fromEngine);
    m.addItem (4, U ("Generar con la semilla..."));
    m.addSeparator();
    m.addItem (5, U ("¿Por qué suena así?"), fromEngine);
    auto safe = juce::Component::SafePointer<RhythmAIEditor> (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&seedButton), [safe, seed] (int r)
    {
        if (safe == nullptr) return;
        auto& p = safe->proc;
        if (r == 1) { juce::SystemClipboard::copyTextToClipboard (juce::String (seed)); p.statusText = U ("Semilla ") + juce::String (seed) + U (" copiada."); }
        if (r == 2) { p.setFixedSeed (0); p.statusText = U ("Semilla suelta: cada Generar sortea una nueva."); }
        if (r == 3) { p.setFixedSeed (seed); p.statusText = U ("Semilla ") + juce::String (seed) + U (" fija: cambia la emoción o la parte y Generar repite la idea con otro color."); }
        if (r == 5) { safe->showExplain(); return; }
        if (r == 4)
        {
            auto* w = new juce::AlertWindow (U ("Generar con una semilla"), U ("Número de 1 a 999999 (por ejemplo, uno que copiaste antes)."),
                                             juce::MessageBoxIconType::NoIcon, safe.getComponent());
            w->addTextEditor ("semilla", juce::String (seed > 0 ? seed : 1));
            w->addButton ("Generar", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int res)
            {
                if (res != 1 || safe == nullptr) return;
                const auto value = w->getTextEditorContents ("semilla").trim().getLargeIntValue();
                if (value < 1 || value > Engine::kMaxSeed) { safe->proc.statusText = U ("La semilla va de 1 a 999999."); safe->refresh(); return; }
                safe->readGlobals();
                safe->proc.generateWithSeed (value);
                safe->refresh();
            }), true);
            return;
        }
        safe->refresh();
    });
}

void RhythmAIEditor::showExplain()
{
    const auto rows = proc.explainSelected();
    if (rows.empty()) return;
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new ExplainPanel (rows, proc.explainSelectedCsv()));
    o.content->setSize (640, 560);
    auto* v = proc.getSelected();
    o.dialogTitle = U ("¿Por qué suena así? · ") + (v != nullptr ? v->name : juce::String());
    o.dialogBackgroundColour = Palette::bg;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = false;
    o.resizable = true;
    o.escapeKeyTriggersCloseButton = true;
    o.launchAsync();
}

// ----------------------------------------------------------------------------- Presets

void RhythmAIEditor::showPresetMenu()
{
    const auto files = proc.listPresets();
    juce::PopupMenu m;
    m.addSectionHeader (U ("Presets de configuración"));
    m.addItem (1, U ("Guardar la configuración como preset..."));
    if (! files.isEmpty())
    {
        m.addSeparator();
        for (int i = 0; i < files.size(); ++i) m.addItem (100 + i, files[i].getFileNameWithoutExtension());
    }
    m.addSeparator();
    m.addItem (2, U ("Cargar desde un archivo..."));
    m.addItem (3, U ("Abrir la carpeta de presets"));
    if (! files.isEmpty())
    {
        juce::PopupMenu del;
        for (int i = 0; i < files.size(); ++i) del.addItem (500 + i, files[i].getFileNameWithoutExtension());
        m.addSubMenu (U ("Borrar (a la papelera)"), del);
    }
    auto safe = juce::Component::SafePointer<RhythmAIEditor> (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
                     [safe, files] (int r) { if (safe != nullptr && r > 0) safe->presetChosen (r, files); });
}

void RhythmAIEditor::loadFlp (const juce::File& file)
{
    Flp::Project project;
    juce::String err;
    if (! Flp::read (file, project, err))
    {
        proc.statusText = U ("No se pudo leer ") + file.getFileName() + ": " + err;
        refresh();
        return;
    }
    const auto parts = project.parts();
    if (parts.size() == 1)
    {
        readGlobals();
        proc.loadMelodyFromFlp (file, parts[0].pattern, parts[0].channel);
        refresh();
        return;
    }
    // Varios patterns o canales con notas: se elige cuál usar como melodía.
    juce::PopupMenu m;
    m.addSectionHeader (file.getFileNameWithoutExtension() + (project.bpm > 0 ? U (" · ") + juce::String (project.bpm, 0) + " BPM" : juce::String())
                        + U (" · elige qué notas usar"));
    for (int i = 0; i < (int) parts.size() && i < 60; ++i) m.addItem (i + 1, parts[(size_t) i].label);
    auto safe = juce::Component::SafePointer<RhythmAIEditor> (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&melodyButton),
                     [safe, file, parts] (int r)
                     {
                         if (safe == nullptr || r <= 0 || r > (int) parts.size()) return;
                         safe->readGlobals();
                         safe->proc.loadMelodyFromFlp (file, parts[(size_t) r - 1].pattern, parts[(size_t) r - 1].channel);
                         safe->refresh();
                     });
}

void RhythmAIEditor::loadPresetFile (const juce::File& f)
{
    juce::String err;
    if (! proc.loadPreset (f, err)) proc.statusText = U ("No se pudo cargar el preset: ") + err;
    else proc.statusText += U (". Pulsa Generar para crear variaciones con él.");
    refresh();
}

void RhythmAIEditor::presetChosen (int r, const juce::Array<juce::File>& files)
{
    if (r == 1)
    {
        readGlobals();
        auto* w = new juce::AlertWindow (U ("Guardar preset"),
                                         U ("Nombre del preset. Guarda género, tempo, tonalidad, pistas, opciones y sonidos (samples y VST3 con su preset)."),
                                         juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("nombre", proc.settings.style + " " + juce::String (juce::roundToInt (proc.settings.bpm)));
        w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        auto safe = juce::Component::SafePointer<RhythmAIEditor> (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int res)
        {
            if (res != 1 || safe == nullptr) return;
            const auto name = w->getTextEditorContents ("nombre");
            juce::File written;
            juce::String err;
            const bool existed = RhythmAIProcessor::presetFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".rhythmai").existsAsFile();
            if (! safe->proc.savePreset (name, written, err)) safe->proc.statusText = U ("No se pudo guardar el preset: ") + err;
            else if (existed) safe->proc.statusText += U (" (sustituye al anterior)");
            safe->refresh();
        }), true);
        return;
    }
    if (r == 2)
    {
        chooser = std::make_unique<juce::FileChooser> (U ("Cargar preset de Rhythm AI"), RhythmAIProcessor::presetFolder(), "*.rhythmai");
        auto safe = juce::Component::SafePointer<RhythmAIEditor> (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult().existsAsFile()) safe->loadPresetFile (fc.getResult());
                              });
        return;
    }
    if (r == 3)
    {
        RhythmAIProcessor::presetFolder().createDirectory();
        RhythmAIProcessor::presetFolder().startAsProcess();
        return;
    }
    if (r >= 500 && r - 500 < files.size())
    {
        const auto f = files[r - 500];
        proc.statusText = f.moveToTrash() ? U ("Preset a la papelera: ") + f.getFileNameWithoutExtension()
                                          : U ("No se pudo borrar ") + f.getFileName();
        refresh();
        return;
    }
    if (r >= 100 && r - 100 < files.size()) loadPresetFile (files[r - 100]);
}

// ----------------------------------------------------------------------------- Ajustes

juce::String SettingsPanel::changelog()
{
    return U ("v2.0.65 · 19 dic 2026 · Fase 2, semana 2 (#32)\n"
              "• Nuevo botón Enviar a FL: cada pista y cada pieza de la variación elegida va al canal de tu proyecto que elijas (por ejemplo, el kick al canal 1 y el clap al 2). Propone el canal por su nombre y recuerda tu elección con el proyecto.\n"
              "• La batería en semicorcheas se escribe en los pasos del Channel Rack; lo demás (bajo, acordes, lead, redobles, riser...), en el piano roll del canal, en el pattern que tengas abierto.\n"
              "• Piano roll: la primera vez en cada sesión de FL hay que lanzar una vez, en el piano roll, Scripts > Rhythm AI > Rhythm AI enviar; después va solo.\n"
              "• Deshacer último envío deja los canales como estaban, y antes de enviar se hace una copia del pattern (se puede quitar).\n"
              "\n"
              "v2.0.64 · 19 dic 2026 · Fase 2, semanas 2-3 (#51)\n"
              "• Las tarjetas de variación salen siempre en el mismo orden: Recta, Llena, Sobria y Síncopas.\n"
              "• Si escribes el género a mano (por ejemplo \"house\"), el tempo, la escala y las pistas se ajustan igual que al elegirlo de la lista.\n"
              "• Synth: un compás con un solo golpe corto también se vuelve a sortear (House Sobria).\n"
              "\n"
              "v2.0.63 · 19 dic 2026 · Fase 2, semanas 2-3 (#51)\n"
              "• Bombo a negras: el remate de la frase sale de verdad siempre (en Techno, la Recta quedaba a veces con 4 negras iguales): el golpe extra busca un hueco libre y el corte vale también al final del loop. En la familia Hardcore, donde el bombo hace de bajo, no se corta: golpe extra o doble.\n"
              "• Synth: si un compás (antes del último) se queda sin ningún golpe, se vuelve a sortear (en House Sobria salía un solo acorde en los compases 1 y 4).\n"
              "\n"
              "v2.0.62 · 14 dic 2026 · Fase 2, semanas 2-3 (#51)\n"
              "• Lead, pluck y synth: tampoco vale un compás casi vacío (menos de 2 notas) antes del último; se vuelve a sortear (en House, la Sobria dejaba el compás 2 casi vacío).\n"
              "• Bombo a negras: el remate al final de cada frase sale siempre, también en la Recta.\n"
              "• Acordes: como mucho 2 variaciones de una tanda acaban en el mismo acorde (en Techno salían las 4 en Mi).\n"
              "\n"
              "v2.0.61 · 13 dic 2026 · Fase 2, semanas 2-3 (#51)\n"
              "• Lead, pluck y synth: si una línea sale pobre (menos de 2 notas por compás o empieza pasado el primer compás) se vuelve a sortear; la Sobria ya no baja la densidad por debajo de 0,3.\n"
              "• Acordes: el plugin recuerda las 3 últimas tandas y evita repetir sus progresiones (antes solo la última).\n"
              "• Bajo: antes de cada cambio de acorde, a veces nota de paso hacia el siguiente o salto de octava (no en el reverse bass de hardstyle ni en el rumble).\n"
              "• Bombo a negras: al final de cada frase de 4 compases, un remate distinto en cada variación (golpe extra, corte antes de volver o doble golpe).\n"
              "\n"
              "v2.0.60 · 13 dic 2026 · Fase 2, semanas 2-3 (#34, #36, #51)\n"
              "• Más variedad con las reglas: cada Generar trae 4 variaciones con carácter distinto y su nombre (Recta, Llena, Sobria y Síncopas, en orden al azar; con más de 4, también Pregunta y respuesta, Fantasmas, Redoble y Relleno y síncopas).\n"
              "• Acordes: las progresiones del género salen a veces empezando por otro acorde, con los dos del medio cambiados o cerrando en la dominante (en menor, mayor: como el Mi mayor de Medievalbueno). No se repiten dentro de la tanda y, si se puede, tampoco las de la tanda anterior (con semilla fija todo sigue saliendo igual).\n"
              "• Charles: la mitad de las veces, otro dibujo en lugar del de la plantilla (contratiempo, semicorcheas con acento o galope).\n"
              "• Lead: el motivo que se repite cambia la cola en cada repetición, y en el compás 4 de cada frase va al contrario (pregunta y respuesta).\n"
              "• Ventana: tras 1,5 s, ya bien dibujada, recupera altura si sobra sitio abajo (sin pasar de 900).\n"
              "\n"
              "v2.0.59 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Ventana al reabrir, otro enfoque: se deja ~100 px más de holgura abajo (la ventana se encoge un poco más) para que la fila de abajo se vea aunque el primer dibujado salga más alto, y a los 0,2 s se hace un cambio de tamaño de +1 px y vuelta que obliga a repintar todo desde cero.\n"
              "\n"
              "v2.0.58 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Ventana al reabrir: el contenido se recoloca y se repinta al volver a mostrarla (antes el primer dibujado salía unos 80 px más alto, con Escuchar y Arrastra a FL bajo la barra de tareas, hasta hacer clic).\n"
              "\n"
              "v2.0.57 · 13 dic 2026 · Fase 2, semana 1\n"
              "• El aviso del arranque ya no dice «Pulsa Generar para usar la IA local»: ahora dice que se crea con las reglas.\n"
              "• Tempo: al reabrir la ventana ya no se copia el de FL encima del del género (Hardstyle 150, Techno 132...); solo se sigue a FL cuando FL cambia su tempo después.\n"
              "• Ventana: si en tu pantalla hizo falta encogerla para que cupiera, al reabrir se abre ya a ese tamaño (se ve la fila de abajo con Escuchar y Arrastra a FL).\n"
              "\n"
              "v2.0.56 · 13 dic 2026 · Fase 2, semana 1\n"
              "• El plugin abre de fábrica solo con las Reglas encendidas; IA local y Claude se activan con sus interruptores de arriba (se recuerda lo que elijas). Si ya habías tocado los interruptores, se respeta tu elección.\n"
              "\n"
              "v2.0.55 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Los modelos qwen3 y qwen3.5 ya no «piensan» antes de contestar (se envía think=false a Ollama): antes dejaban la respuesta vacía y no llegaban a tiempo. El modelo se elige en Ajustes > IA local.\n"
              "• Tres interruptores arriba: IA local, Claude y Reglas. Se puede usar solo una fuente, dos o las tres, y se recuerda entre sesiones.\n"
              "• Con las Reglas encendidas completan siempre lo que falte (como en la 2.0.52). Apagadas, nada se rellena ni se descarta: se ve lo que escribió cada fuente; si una variación sale vacía, no se ofrece.\n"
              "• Claude apagado: no se le envía la descripción ni se aceptan sus variaciones. Sin ninguna fuente encendida, Generar avisa y no hace nada.\n"
              "\n"
              "v2.0.52 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Si la IA local falla o tarda, las reglas del género completan siempre las variaciones pedidas (nunca falta ninguna).\n"
              "• Tiempo máximo de espera a la IA: 150 s la primera variación, 75 s las siguientes y 5 min en total; después, reglas.\n"
              "• El aviso de descartes es más corto (las 3 causas más frecuentes); el detalle completo queda en ia-descartes.log.\n"
              "\n"
              "v2.0.51 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Ventana: otro método. Se mide dónde está la ventana en la pantalla y cuánto sitio útil le queda desde ahí (sin la barra de Windows), y se encoge justo lo necesario (mínimo 1100 × 600); se recalcula cada vez que FL la mueve. La rejilla puede ser más baja.\n"
              "• El aviso de la IA local cuenta por qué se descarta lo que escribe (sin notas, pocas notas, mismo ritmo, lejos del género...) y lo guarda en %APPDATA%\\RhythmAI\\ia-descartes.log para afinar los filtros con datos reales.\n"
              "\n"
              "v2.0.50 · 13 dic 2026 · Fase 2, semana 1\n"
              "• La fila de abajo (Escuchar, Guardar todo, Arrastra a FL) ya no queda tapada por la barra de Windows: se deja más aire abajo.\n"
              "• El aviso de la IA es más corto: «IA: 1 de 20 pistas; el resto, reglas del género».\n"
              "\n"
              "v2.0.49 · 13 dic 2026 · Fase 2, semana 1\n"
              "• La ventana abre al tamaño bueno (1440 × 900) y, si se sale de la pantalla, primero se sube o se mueve dentro del área útil (sin la barra de Windows); solo se encoge si no cabe, y nunca por debajo de 1200 × 760, donde se ve todo.\n"
              "• El aviso de la IA local dice cuántas pistas escribió la IA y cuántas completaron las reglas del género.\n"
              "\n"
              "v2.0.47 · 13 dic 2026 · Fase 2, semana 1 (sube la semana 1 entera: 2.0.33 a 2.0.46)\n"
              "• La ventana deja más aire respecto a la barra de Windows (la fila de Escuchar, Guardar todo y Arrastra a FL ya no queda tapada) y se ajusta durante 12 s.\n"
              "• El aviso de la IA local cuenta las variaciones que salen de verdad (antes decía una menos si las reglas completaban alguna) y dice cuántas escribió la IA.\n"
              "\n"
              "v2.0.45 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Al elegir un género, el tempo del género se queda (antes el tempo de FL lo volvía a poner a los pocos segundos); el plugin solo sigue a FL cuando FL cambia su tempo.\n"
              "\n"
              "v2.0.44 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Regla del género para la IA local: cada instrumento que escribe se compara con lo que harían las reglas de ese género (notas por compás y duración de cada nota). Si queda muy lejos (menos de 0,4 o más de 2,5 veces), se rehace con reglas. Una melodía, pad o synth de 1 a 3 notas se descarta siempre.\n"
              "\n"
              "v2.0.43 · 13 dic 2026 · Fase 2, semana 1\n"
              "• Claude, la IA local y las reglas se complementan: si Claude no manda un instrumento elegido (o lo manda vacío), lo rellenan las reglas del género; con la IA local pasa igual.\n"
              "• Cada género usa solo sus instrumentos (los demás quedan apagados y vacíos); hay una prueba que lo vigila en los 21 géneros.\n"
              "• La IA local: un pad escrito con notas cortas se rehace con reglas (un pad son notas largas).\n"
              "\n"
              "v2.0.42 · 13 dic 2026 · Fase 2, semana 1\n"
              "• La ventana abre a tamaño completo y se encoge sola hasta caber en tu pantalla (se mide durante los primeros 6 segundos); ese tamaño reducido no se guarda.\n"
              "\n"
              "v2.0.41 · 13 dic 2026 · Fase 2, semana 1\n"
              "• La ventana se abre siempre al tamaño bueno (1440 × 900); el ajuste a la pantalla ya no guarda un tamaño pequeño y se comprueba tres veces, sin encoger de más.\n"
              "• IA local más exigente: un pluck, lead o synth de menos de 3 notas distintas, un pad que no cambia, o dos instrumentos con casi el mismo ritmo o las mismas notas, se rehacen con reglas.\n"
              "• Cada género tiene sus propios acordes: progresiones, tipo de acorde (quintas en hardcore, séptimas en boom bap, novenas en lo-fi), voces del pad y registro del lead. Lo que eliges tú a mano manda.\n"
              "• Densidad propia por pista y género (y el lead una octava arriba en Newstyle, Trap y Drill).\n"
              "• La emoción mueve el swing y el open hat (Groovy más swing, Eufórico con open hat a contratiempo).\n"
              "• Ritmos propios del lead y el pluck en reggaeton, afrobeat, house, trap, drill, lo-fi y el hardcore (solo con 16 pasos por compás).\n"
              "• Ventana de 1440 × 900 por defecto; se guarda el tamaño que le des. La escala (75-200 %) es aparte, en Ajustes.\n"
              "• En la barra de arriba, tres puntos de estado: FL, Claude e IA local.\n"
              "• La ventana siempre cabe en tu pantalla: se mide la ventana real de FL (con su marco) y, si se sale por abajo o por la derecha, el plugin se encoge solo.\n"
              "• Ninguna pieza de percusión elegida se queda vacía (open hat, tom, hit...); el riser sale también en loops cortos, de un compás.\n"
              "• La IA local: si escribe un pluck/lead/synth de una sola nota, acordes como notas sueltas o dos instrumentos con el mismo ritmo, ese instrumento se rehace con reglas.\n"
              "• Los puntos de estado (FL, Claude, IA local) vuelven a verse arriba, más compactos.\n"
              "• Ningún instrumento del género se queda sin generar: si la IA deja uno vacío, se rehace con reglas.\n"
              "• Si la IA local escribe una batería pobre (bombo y caja en los mismos golpes, una pieza en casi todos los pasos o un compás casi vacío), se descarta y esa batería se hace con reglas.\n"
              "\n"
              "v2.0.25 · 12 dic 2026 · Un solo Rhythm AI (plan original)\n"
              "• Rhythm AI 2 vuelve a ser la evolución de Rhythm AI, no un plugin aparte: misma identidad en FL, mismo instalador (actualiza encima de la 1), misma carpeta de datos (RhythmAI) y un solo servidor para Claude (rhythm-ai). Tus proyectos de la 1 abren con la 2.\n"
              "• En la lista de plugins de FL se llama \"Rhythm AI\", como la 1, para que tus proyectos viejos lo encuentren; dentro se ve Rhythm AI 2.\n"
              "\n"
              "v2.0.21 · 12 dic 2026 · Rhythm AI 2 (Fase 1)\n"
              "• Rhythm AI 2 es un plugin aparte: convive con Rhythm AI 1, que sigue abriendo tus proyectos viejos. Tiene su propia carpeta de datos (RhythmAI2) y su propio servidor para Claude (rhythm-ai-2).\n"
              "• Al generar o elegir otra variación, FL marca el proyecto con cambios sin guardar y pregunta al cerrar (antes se podía perder lo generado).\n"
              "• Generar mantiene la variación elegida en la misma posición (antes volvía a la 1).\n"
              "• Deshacer (Ctrl+Z) ahora deshace también una generación, un cambio de pistas o lo que llegue de Tu melodía, Desde audio o Claude, no solo las notas editadas. El botón dice qué va a deshacer.\n"
              "• Los 22 géneros y las 20 emociones están ahora en archivos de estilo dentro del plugin, con los mismos valores: suenan igual que en la 1.\n"
              "• Semilla visible junto a Deshacer: cópiala, fíjala (cambia la emoción y Generar repite la idea con otro color) o genera con una que guardaste. Con la misma semilla y los mismos ajustes salen las mismas variaciones.\n"
              "• ¿Por qué suena así? (en el menú de la semilla): cada valor de la variación con quién lo decidió (estilo, emoción, parte, tú, descripción o azar) y botón para copiarlo como CSV.\n"
              "• Para Claude: un nombre por idea en ajustes_de_pista (relacion_kick, rol, voicing, forma, complejidad y relleno para todo el kit). Los nombres viejos siguen valiendo y avisan de que están obsoletos.\n"
              "• Botón Proyecto FL: ve los canales, el mixer, los patterns y el tempo de tu proyecto de FL, sin cambiar nada (necesita el script Claude Bridge v2). Conecta solo cuando lo pulsas, nunca mientras FL abre el proyecto. Claude puede leer lo mismo con fl_estado, fl_canales, fl_mixer y fl_patrones.\n"
              "• Para Claude: el servidor atiende varias conexiones a la vez (Claude Desktop y Claude Code juntos sin esperas), habla las versiones de MCP de 2024 a 2026-07-28 y avisa con error de los valores no válidos o fuera de rango en vez de aplicarlos a medias. Borrar un preset funciona también sin papelera.\n"
              "• Botón Patrones: la lista de patrones por género. El valor real de cada ajuste de cada instrumento, de dónde sale (G género, E emoción, P parte, U tú, D descripción, A azar) y comparado con otro género, con la emoción, la parte, Variar estilo y la variación que elijas. Avisos resaltados (al azar, pisado por la parte, igual en todos los géneros), Copiar para Claude y Exportar CSV.\n"
              "• Newstyle con reglas propias, distinto de Hardstyle: el pito (lead) repite su frase y cae en el último compás (forma AAAB), con acordes completos sin power chord.\n\n"
              "v1.0.58 · 11 dic 2026 · Guardar sin fallos (última versión 1)\n"
              "• Arreglado un fallo al guardar el estado del plugin (lo que hace FL al guardar el proyecto, en el autoguardado y al abrir el plugin): podía leer memoria ya liberada y cerrar FL.\n"
              "• Cada versión pasa ahora pluginval, el validador de plugins que abre el VST3 como un DAW, antes de crear el instalador.\n\n"
              "v1.0.51 · 9 dic 2026 · Notas mantenidas\n"
              "• Desde audio: las notas largas ya no salen troceadas cuando se cuela un golpe de batería en el audio. Si la nota sigue sonando, los trozos se unen en una sola; si se apaga un momento entre dos, quedan como dos notas.\n\n"
              "v1.0.49 · 9 dic 2026 · Desde audio\n"
              "• Al pasar un audio a MIDI se abre una ventana: qué instrumento es (lead, bajo, acordes, pad, pluck, synth o batería), con qué se alinea el tiempo 1 y si se añade a lo que tienes o se empieza de cero.\n"
              "• Alinear: con el último audio con golpes o con otro archivo (el tema completo o su batería). Busca dónde empieza este audio dentro del otro aunque no duren lo mismo, y usa su tempo y su tiempo 1: el MIDI cae en su sitio del tema.\n"
              "• Empezar de cero avisa de lo que se pierde y puede guardar antes un preset con lo de ahora.\n"
              "• Ajustes sacados del audio: tempo, tono, acordes, compases y, en su pista, octava, densidad, una voz o varias, tresillos, contratiempo y figura. De cero, también el género más cercano por el tempo. La batería enciende kick, snare y hat con su densidad.\n"
              "• Tu melodía: botones Mover audio -1/8, -1/16, +1/16 y +1/8 por si el tiempo 1 cae corrido. Rehacen las variaciones y los .mid guardados.\n\n"
              "v1.0.47 · 8 dic 2026 · Rediseño\n"
              "• Parte de la canción (al lado de Emoción): Intro, Build-up, Drop, Break, Groove, Outro o Tema entero. Decide qué pistas suenan, la energía y los redobles; nunca enciende pistas que no elegiste y respeta lo fijado y lo que eliges a mano. Sustituye al selector de Energía.\n"
              "• Tema entero: intro, build-up, drop, break, build-up, drop y outro seguidos, con la misma tonalidad, acordes y emoción, en un solo .mid por pista (24, 48 o 96 compases según Compases).\n"
              "• Compases: ahora también 16 y 32. Los acordes automáticos mantienen el mismo ritmo que en 8.\n"
              "• Groove (el loop para repetir) ya no acaba siempre en redoble: los redobles los pone el Build-up.\n"
              "• Sin ojo: una sola rejilla. \"Ver de fondo\" (encima de la rejilla) enseña otras pistas en transparente detrás de la que editas, solo para mirar.\n"
              "• La densidad del panel se aplica al momento (también en variaciones de la IA, Claude o Tu melodía). Fuera los botones de densidad y el Mute de la barra (queda la M de cada pista). Kit completo tiene su densidad del kit.\n"
              "• Un solo Swing, encima de la rejilla: Según género por defecto, al momento en todas las variaciones.\n"
              "• Panel de pista: densidad, octava, sus dos opciones, sonido, Más, Mono y Fijar. Más se abre debajo con tres pestañas: Ritmo, Expresión y Propio. Sin repetidos: Voicing de acordes y Rol del synth juntan sus listas, el Patrón del kick incluye cuatro al suelo, roto, galope..., el bajo tiene \"Relación con el kick\" y la Forma del lead es la Frase.\n"
              "• Swing: el de la barra del kit pasa a \"Según género\" por defecto (techno, house y hardcore rectos; antes sumaba un 8 %).\n"
              "• Pad: la nota pedal suena (una octava por debajo de los acordes).\n"
              "• Densidad: se nota en todas las pistas (kick y caja a negras, pad, bajo que sigue al kick, crash, open hat y synth gabber).\n\n"
              "v1.0.42 · 8 dic 2026\n"
              "• Audio a MIDI: botón \"Desde audio...\" en Tu melodía, o arrastra un audio (wav, mp3, flac, ogg, m4a...) a la ventana fuera de una pista. Te pregunta si es un instrumento o batería.\n"
              "• Instrumento (lead, screech, bajo, pad, acordes): Basic Pitch de Spotify, dentro del plugin y sin internet. Las notas entran en Tu melodía con sus variaciones.\n"
              "• Batería: detecta cada golpe y lo separa en kick, snare/clap y hats. Crea la variación con la parte que más golpes tiene y los bucles de 1, 2 y 4 compases que más se repiten.\n"
              "• Saca el tempo y el primer tiempo solo y pone el BPM del plugin. Si pasas varios stems de la misma canción (misma duración), comparten la rejilla.\n"
              "• Los .mid completos se guardan en Documentos > Rhythm AI > Audio a MIDI (batería: un .mid por pieza en C5 y otro con el kit). Dentro del plugin caben 32 compases.\n\n"
              "v1.0.37 · 8 dic 2026\n"
              "• Pasos por compás: desplegable encima de la rejilla (4, 8, 12, 16, 24, 32, 48 o 96). Cambia las líneas y el paso al poner, mover y alargar notas, y el patrón base al generar (12 y 24 = tresillos; 32 o más añaden algún golpe doble de charles). La IA local también escribe en esa rejilla. Se recuerda la última.\n\n"
              "v1.0.35 · 8 dic 2026\n"
              "• Emoción: cada género tiene las suyas (Gabber: Agresivo, Oscuro, Rave 90s, Eufórico, Industrial, Festivo, Épico; 20 en total). Cambia los acordes automáticos, el movimiento del bajo, el contorno del lead, la fuerza y la densidad. \"Al azar\" pone una distinta en cada variación y la tarjeta dice cuál.\n"
              "• Variar estilo (Un poco / Mucho): sortea el movimiento del bajo, el estilo del lead, el ritmo de los acordes, el pluck y el synth entre lo que encaja en el género; con Mucho también contorno, frase, agrupaciones y extras de Más. Lo que eliges a mano no se toca. Energía: más o menos notas y fuerza.\n"
              "• Una pista fijada manda: al generar, su tonalidad y sus acordes pasan a los ajustes y el resto de pistas no choca con sus notas (ninguna a semitono mientras suena); las melodías bajan un poco donde suena la frase fijada. Se puede apagar en Ajustes > General.\n"
              "• Descripción sin IA: entiende palabras clave (emociones, bajo rodante, galope, 3+3+2, tresillos, 150 bpm, en fa menor, sin pad, 8 compases...) y te enseña debajo lo que entendió; clic en una etiqueta para quitarla. Sugerencias mientras escribes y botón Ideas con ejemplos y todas las palabras.\n"
              "• Si Ollama no responde, lo dice y aplica la descripción con palabras clave.\n"
              "• La descripción también se le pide a Claude: con Claude Code instalado la atiende él solo; con Claude Desktop, dile \"atiende Rhythm AI\" (se copia al portapapeles). Herramienta MCP nueva: peticion_pendiente. Claude puede cambiar emocion, variar_estilo y energia.\n\n"
              "v1.0.33 · 8 dic 2026\n"
              "• Ninguna nota se queda colgada: si apagas una pista, la pones en mute, haces solo de otra o cambian sus notas mientras suena, lo que estaba sonando se corta al momento (sonido interno, samples, VST3 y canal de FL).\n"
              "• Encender o apagar una pista ya no para la escucha: el resto sigue sonando.\n"
              "• Mute por pista y por pieza, varias a la vez: botón Mute junto a Solo o la M de cada pista en la lista. Solo afecta a lo que oyes, no a las notas ni a los .mid.\n"
              "• Botón Mono en las pistas melódicas, como Mono en el canal de FL: encendido, cada nota corta la anterior; apagado, las notas pintadas largas se solapan con las siguientes. Por defecto: bajo, lead, pluck y synth en Mono; acordes y pad sin él. Vale para escuchar y para los .mid. Claude también puede (escuchar: mute, quitar_mute, una_voz).\n\n"
              "v1.0.32 · 8 dic 2026\n"
              "• Escuchar solo hace sonar las pistas y piezas activadas (también en Tu melodía y en lo que manda Claude, que encienden sus pistas al cargarse).\n"
              "• Al editar notas (poner, mover, alargar, borrar, velocity) o deshacer, la escucha se para y se cortan las notas que sonaban. La densidad y el swing en vivo siguen sonando.\n"
              "• Cada sonido dura exactamente lo que su nota: release de 5 ms, las pistas de una voz (bajo, lead, pluck, synth) cortan la nota anterior al empezar la siguiente, nada pasa del final del loop y el swing ya no alarga notas. Igual en los .mid que guardas o arrastras.\n"
              "• Melodías más originales: el pito del newstyle, el arpegio del pluck y del bajo, el bajo rodante y la contramelodía del synth se inventan en cada variación. Probado contra 110 MIDIs de referencia: ninguna frase copiada.\n\n"
              "v1.0.31 · 8 dic 2026\n"
              "• Guardar todo pregunta cómo guardar: pistas separadas (un .mid por pista y por pieza), un solo .mid multipista (una pista con nombre por instrumento y pieza) o las dos cosas. Recuerda lo último que elegiste. Claude también puede (guardar_midis, formato).\n"
              "• Zoom y Todas en cada rejilla apilada (antes solo en la primera, que podía quedar fuera de la vista).\n"
              "• Si una rejilla se acercó sola para que se lean las notas y vuelve a haber sitio, recupera su tamaño.\n"
              "• Al cargar Tu melodía (o elegir una variación sin la pista que estabas viendo) se abre una pista que sí tiene notas.\n"
              "• La barra de ayuda ya no repite el consejo dos veces. En Ajustes, \"Cambios al momento\" tiene su propio apartado (Edición).\n\n"
              "v1.0.30 · 8 dic 2026\n"
              "• Ojo junto a cada pista activa: enciéndelo para ver varias pistas a la vez. Cada una añade su panel de opciones (apilados) y su rejilla (una debajo de otra, con el mismo zoom en el tiempo).\n"
              "• Pulsar el nombre de una pista la deja sola, como antes. \"× ocultar\" en un panel apaga su ojo.\n"
              "• La pista activa (resaltada) es la que usan la densidad y el swing en vivo, Solo y Arrastrar a FL. Un clic en su panel o en su rejilla la cambia.\n"
              "• Las variaciones pasan debajo de la rejilla. Con la chincheta quedan fijas; sin fijar se pliegan en una barra fina que se abre con un clic y se cierra al elegir una.\n\n"
              "v1.0.27 · 8 dic 2026\n"
              "• Familia Hardcore en el desplegable de género (ahora agrupado por familias): Hardcore (170), Gabber 90s (180), Hardstyle (150), Uptempo hardcore (200) y Newstyle de la Masía (180).\n"
              "• Hardstyle: bajo Reverse bass (corchea y semicorchea entre kicks, en la raíz de cada acorde) y kick afinado. Uptempo: kicks extra a contratiempo y bajo a contratiempo.\n"
              "• Newstyle: el synth hace de Pito (muy agudo, cromático, con el galope de la makina y una caída al final de cada compás). También como Rol \"Pito (newstyle)\" en cualquier género.\n"
              "• El hoover del gabber ya no es solo un acorde largo: a veces lleva el ritmo 3+3+2 o 3+3+3+3+2+2.\n"
              "• Al elegir un género solo se ven y se encienden sus pistas; las demás, en \"Mostrar las N que no usa\" al final de la lista.\n\n"
              "v1.0.26 · 8 dic 2026\n"
              "• Tu melodía acepta proyectos de FL (.flp): arrastra el .flp o elígelo en Cargar, escoge el pattern y el canal, y salen sus 8 variaciones con el tempo del proyecto.\n"
              "• Solo se leen el tempo, los canales y las notas: un plugin no puede crear canales, efectos ni automatizaciones en FL.\n"
              "• Claude también puede leerlo (leer_flp) y usarlo en Tu melodía.\n\n"
              "v1.0.25 · 8 dic 2026\n"
              "• Botón Presets: guarda tu configuración (género, tempo, tonalidad, pistas, opciones y sonidos, con el preset de cada VST3) y cárgala en otro proyecto.\n"
              "• Los presets son archivos .rhythmai en Documentos\\Rhythm AI\\Presets: puedes arrastrar uno al plugin, copiarlo a otro PC o borrarlo desde el menú.\n\n"
              "v1.0.24 · 8 dic 2026\n"
              "• Cambios al momento: al tocar una opción de una pista (densidad, octava, movimiento, \"Más\"...) o al activarla, se rehace solo esa pista en todas las variaciones, con la misma semilla. Lo demás no cambia y Deshacer lo devuelve.\n"
              "• En percusión, tocar una pieza (p. ej. el kick) rehace solo esa pieza.\n"
              "• Se puede desactivar en Ajustes > General. Con variaciones de la IA, de Claude o de tu melodía hay que pulsar Generar.\n\n"
              "v1.0.23 · 8 dic 2026\n"
              "• La conexión con Claude pasa a Ajustes > Claude, con 3 comprobaciones en verde o rojo: servidor activo, configurado en Claude Desktop y Claude conectado de verdad (hora y última orden).\n"
              "• Claude maneja ya todo el plugin: opciones de cada pista (también las de \"Más\"), densidad y swing en vivo, editar notas, Deshacer, Escuchar, Solo, vista Todas, sonido de cada pista (sample, Canal de FL, VST3) y presets de configuración.\n"
              "• Varios Rhythm AI abiertos: cada uno con su nombre; dile a Claude con cuál hablar.\n"
              "• El botón Claude de arriba desaparece (está en Ajustes).\n\n"
              "v1.0.22 · 8 dic 2026\n"
              "• Sonido > VST3 dentro del plugin: carga Serum 2, Sylenth1 o cualquier VST3 en cada pista (o en el kit) y elige el preset en su ventana. Varias pistas a la vez, cada una con su sinte.\n"
              "• El sinte y su preset se guardan con el proyecto de FL. Los últimos VST3 usados salen en el menú.\n\n"
              "v1.0.21 · 8 dic 2026\n"
              "• Botón Sonido en cada pista y en el kit: Interno, tu sample o Canal de FL. Sustituye a \"Sonido interno\", al desplegable MIDI y a Canales.\n"
              "• Canal de FL: pasos con los números de puerto y botón Probar (4 notas) para comprobar que tu Serum, Sylenth1 o FPC lo recibe. Solo una pista a la vez (límite de FL).\n"
              "• Por defecto todo suena dentro: ya nada sale por MIDI sin que lo elijas.\n\n"
              "v1.0.20 · 8 dic 2026\n"
              "• Rejilla con zoom como el piano roll de FL: Ctrl + rueda acerca o aleja en el tiempo, Ctrl + Mayús + rueda cambia el alto de las filas, y aparecen barras de desplazamiento.\n"
              "• Rueda = desplazar (Mayús + rueda en horizontal). La fuerza de una nota pasa a Alt + rueda, como en FL.\n"
              "• Regla de compases arriba; doble clic en ella o botón Ajustar = ver todo. Al acercar se ven las fusas.\n"
              "• Botón Todas: todas las pistas a la vez (percusión, bajo, acordes, lead...). Clic en una para abrirla.\n\n"
              "v1.0.19 · 8 dic 2026\n"
              "• Las variaciones ya no salen iguales: cada tarjeta aplica una idea distinta (relleno al final de frase, síncopas, corte, pregunta y respuesta, fantasmas, redoble). La 1 es el patrón base.\n"
              "• La tarjeta dice qué idea lleva. Sirve también con una sola pieza (p. ej. solo el kick en gabber).\n\n"
              "v1.0.18 · 8 dic 2026\n"
              "• Subgéneros de techno: Hard techno (150), Melodic techno (123), Progressive techno (127) y Acid techno (135), con su batería, tempo y opciones.\n"
              "• Bajo: movimientos nuevos Rumble (hard), Arpegio de acorde (melodic) e Hipnótico en pedal (progressive).\n"
              "• Bajo rodante: la densidad elige 1, 2 o 3 semicorcheas por tiempo y el acento va a contratiempo. \"Largas\" ya liga también en Contratiempo y Rodante.\n\n"
              "v1.0.17 · 8 dic 2026\n"
              "• Riser en su propio grupo FX, con solo sus opciones (duración y dónde termina), nota en FL, sample y Fijar.\n"
              "• El riser ya no va dentro del .mid del kit (sonaba como plato chino en FPC): se arrastra aparte.\n"
              "• En loops de 1-2 compases no sale, salvo que elijas su duración. Su sonido interno dura lo que la nota.\n\n"
              "v1.0.16 · 8 dic 2026\n"
              "• Ayuda: consejos al pasar el ratón, barra de ayuda abajo con ejemplos y botón \"?\" con una guía en 4 pasos (sale la primera vez).\n"
              "• Ajustes nuevos: versión, novedades, tamaño de la interfaz, consejos sí/no, cuándo suena el plugin, IA local y Acerca de.\n\n"
              "v1.0.14 · 7 dic 2026\n"
              "• Interfaz nueva: aspecto plano, lista de pistas con interruptores, variaciones en tarjetas, barra de la pista elegida.\n"
              "• El play de FL ya no hace sonar el plugin (no se duplica con los .mid arrastrados). Espacio = Escuchar.\n"
              "• Botón Nuevo: todo en blanco.\n\n"
              "v1.0.13 · 7 dic 2026\n"
              "• Densidad en vivo por pieza de percusión.\n"
              "• Notas ya puestas: mover, cambiar duración (borde) y fuerza (rueda); Alt = paso fino.\n"
              "• Tempo hasta 300 BPM.\n\n"
              "v1.0.12 · 7 dic 2026\n"
              "• Cada pieza de percusión se ve, se escucha en solo y se arrastra por separado (en C5).\n"
              "• .mid de percusión con una pista por pieza. Deshacer y Ctrl+Z. Notas con nombres como en FL.\n\n"
              "v1.0.11 · 7 dic 2026\n"
              "• Escuchar con tus samples: arrastra audios desde el browser de FL o el Explorador.\n\n"
              "v1.0.10 · 7 dic 2026\n"
              "• Instalador .exe que actualiza encima de la versión anterior.\n\n"
              "Antes (6 y 7 dic 2026)\n"
              "• Conexión con Claude integrada (MCP).\n"
              "• Tu melodía: 8 variaciones de un .mid tuyo o grabado.\n"
              "• Rejilla fina (tresillos y fusas), botón Más con agrupaciones rítmicas, género Gabber 90s.\n"
              "• Salida MIDI hacia otros canales de FL, densidad y swing en vivo.\n"
              "• Primera versión: IA local con Ollama y motor de reglas, un .mid por instrumento.");
}

static void styleLink (juce::TextButton& b)
{
    b.setColour (juce::TextButton::buttonColourId, Palette::cell);
}

SettingsPanel::SettingsPanel (RhythmAIProcessor& p, Actions a) : proc (p), actions (std::move (a))
{
    // General
    styleLabel (followL, U ("Cuándo suena el plugin"));
    followBox.addItemList ({ U ("Solo con Escuchar (recomendado)"), U ("También con el play de FL") }, 1);
    followBox.setSelectedItemIndex (proc.followHost.load() ? 1 : 0, juce::dontSendNotification);
    followBox.onChange = [this] { proc.followHost = followBox.getSelectedItemIndex() == 1; };
    styleLabel (scaleL, U ("Escala de la interfaz"));
    scaleBox.setTooltip (U ("Hace todo más grande o más pequeño (75-200 %). El tamaño de la ventana se cambia arrastrando la esquina y da más rejilla."));
    const int scales[] = { 75, 90, 100, 125, 150, 175, 200 };
    for (int i = 0; i < 7; ++i) scaleBox.addItem (juce::String (scales[i]) + " %", scales[i]);
    int current = proc.getUserFlag ("escalaGuardada") ? juce::jlimit (75, 200, (int) proc.getUserNumber ("escala", 100)) : 100;
    if (scaleBox.indexOfItemId (current) < 0) current = 100;     // una escala guardada de antes (80, 110...) cae en 100
    scaleBox.setSelectedId (current, juce::dontSendNotification);
    scaleBox.onChange = [this]
    {
        const int v = scaleBox.getSelectedId();
        proc.setUserNumber ("escala", v);
        proc.setUserFlag ("escalaGuardada", true);
        if (actions.scale) actions.scale (v / 100.0f);
    };
    styleLabel (tipsL, "Ayuda");
    styleLabel (liveL, U ("Edición"));
    tipsToggle.setToggleState (! proc.getUserFlag ("sinConsejos"), juce::dontSendNotification);
    tipsToggle.onClick = [this]
    {
        proc.setUserFlag ("sinConsejos", ! tipsToggle.getToggleState());
        if (actions.tooltips) actions.tooltips (tipsToggle.getToggleState());
    };
    liveToggle.setToggleState (proc.liveTrackChanges(), juce::dontSendNotification);
    liveToggle.onClick = [this] { proc.setUserFlag ("sinCambiosAlMomento", ! liveToggle.getToggleState()); };
    liveToggle.setTooltip (U ("Al cambiar una opción de una pista (o activarla), esa pista se rehace al momento en todas las variaciones; lo demás no cambia."));
    guideButton.onClick = [this]
    {
        if (actions.guide) actions.guide();
        if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->exitModalState (0);
    };
    harmonyToggle.setToggleState (proc.harmonizeWithLocked(), juce::dontSendNotification);
    harmonyToggle.onClick = [this] { proc.setUserFlag ("sinArmonizarFijada", ! harmonyToggle.getToggleState()); };
    harmonyToggle.setTooltip (U ("Al pulsar Generar con una pista fijada (Fijar), su tonalidad y sus acordes pasan a los ajustes y el resto de pistas evita chocar con sus notas."));
    for (auto* c : std::initializer_list<juce::Component*> { &followL, &followBox, &scaleL, &scaleBox, &tipsL, &tipsToggle, &liveL, &liveToggle, &harmonyToggle, &guideButton })
        general.addAndMakeVisible (c);

    // IA local
    styleLabel (modelL, "Modelo de Ollama");
    styleLabel (hostL, U ("Dirección de Ollama"));
    modelEd.setText (proc.getOllamaModel(), false);
    hostEd.setText (proc.getOllamaHost(), false);
    aiHelp.setText (U ("1. Instala Ollama (gratis).\n2. En una terminal: ollama pull ") + OllamaGenerator::defaultModel()
                    + U ("\nUn modelo de 3-4 mil millones de parámetros cabe en una tarjeta de 6 GB (qwen3 / qwen3.5: se apaga su modo de pensar).\nSin Ollama, apaga «IA local» arriba a la derecha y usa las Reglas."),
                    juce::dontSendNotification);
    aiHelp.setColour (juce::Label::textColourId, Palette::dim);
    aiHelp.setFont (juce::FontOptions (13.0f));
    aiHelp.setJustificationType (juce::Justification::topLeft);
    saveAi.setColour (juce::TextButton::buttonColourId, Palette::accent);
    saveAi.setColour (juce::TextButton::textColourOffId, Palette::bg);
    saveAi.onClick = [this] { save(); };
    styleLink (ollamaLink);
    ollamaLink.onClick = [] { juce::URL ("https://ollama.com/download").launchInDefaultBrowser(); };
    styleLabel (descL, U ("Descripción"));
    claudeToggle.setToggleState (proc.sendDescriptionToClaude(), juce::dontSendNotification);
    claudeToggle.onClick = [this] { proc.setUserFlag ("sinDescripcionAClaude", ! claudeToggle.getToggleState()); };
    claudeCodeToggle.setToggleState (! proc.getUserFlag ("sinClaudeCodeAuto"), juce::dontSendNotification);
    claudeCodeToggle.onClick = [this] { proc.setUserFlag ("sinClaudeCodeAuto", ! claudeCodeToggle.getToggleState()); };
    {
        const auto path = proc.claudeCodePath();
        claudeCodeL.setText (path.isNotEmpty() ? U ("Claude Code encontrado: ") + path
                                               : U ("Claude Code no está instalado: con Claude Desktop conectado, dile «atiende Rhythm AI» tras generar "
                                                    "(el plugin lo copia al portapapeles). Las palabras clave funcionan siempre."),
                             juce::dontSendNotification);
    }
    claudeCodeL.setColour (juce::Label::textColourId, Palette::dim);
    claudeCodeL.setFont (juce::FontOptions (12.5f));
    claudeCodeL.setJustificationType (juce::Justification::topLeft);
    for (auto* c : std::initializer_list<juce::Component*> { &modelL, &modelEd, &hostL, &hostEd, &aiHelp, &saveAi, &ollamaLink,
                                                             &descL, &claudeToggle, &claudeCodeToggle, &claudeCodeL })
        ai.addAndMakeVisible (c);

    // Novedades
    newsText.setMultiLine (true);
    newsText.setReadOnly (true);
    newsText.setScrollbarsShown (true);
    newsText.setFont (juce::FontOptions (13.5f));
    newsText.setText (changelog(), false);
    newsText.setIndents (10, 10);
    news.addAndMakeVisible (newsText);

    // Acerca de
    nameL.setText (rai::kAppName, juce::dontSendNotification);
    nameL.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    versionL.setText (U ("Versión ") + JucePlugin_VersionString + U (" · compilada el ") + __DATE__, juce::dontSendNotification);
    versionL.setColour (juce::Label::textColourId, Palette::accent);
    versionL.setFont (juce::FontOptions (14.0f));
    infoL.setText (U ("Ideas MIDI con IA local para FL Studio.\n"
                      "Formatos: VST3 y aplicación independiente (Windows).\n"
                      "IA: Ollama en tu PC (gratis) o motor de reglas. Conexión opcional con Claude Desktop.\n"
                      "Uso personal. Hecho con JUCE 8.\n\n"
                      "Las versiones nuevas se instalan encima con el .exe de Releases: no hace falta borrar nada."),
                   juce::dontSendNotification);
    infoL.setColour (juce::Label::textColourId, Palette::dim);
    infoL.setFont (juce::FontOptions (13.0f));
    infoL.setJustificationType (juce::Justification::topLeft);
    for (auto* b : { &releasesLink, &manualLink, &copyInfo }) styleLink (*b);
    releasesLink.onClick = [] { juce::URL ("https://github.com/mejoresiagratis-code/rhythm-ai-plugin/releases").launchInDefaultBrowser(); };
    manualLink.onClick = [] { juce::URL ("https://github.com/mejoresiagratis-code/rhythm-ai-plugin#readme").launchInDefaultBrowser(); };
    copyInfo.setTooltip (U ("Copia versión, sistema y anfitrión, para contar un fallo."));
    copyInfo.onClick = [this]
    {
        juce::PluginHostType host;
        juce::SystemClipboard::copyTextToClipboard (juce::String ("Rhythm AI ") + JucePlugin_VersionString + " (" + __DATE__ + ")\n"
            + juce::SystemStats::getOperatingSystemName() + "\nAnfitrión: " + host.getHostDescription()
            + "\nFormato: " + juce::AudioProcessor::getWrapperTypeDescription (proc.wrapperType));
        copyInfo.setButtonText ("Copiado");
    };
    for (auto* c : std::initializer_list<juce::Component*> { &nameL, &versionL, &infoL, &releasesLink, &manualLink, &copyInfo })
        about.addAndMakeVisible (c);

    tabs.setTabBarDepth (34);
    tabs.setOutline (0);
    tabs.setColour (juce::TabbedComponent::backgroundColourId, Palette::bg);
    tabs.addTab ("General", Palette::panel, &general, false);
    tabs.addTab ("IA local", Palette::panel, &ai, false);
    claude = std::make_unique<ClaudePanel> (proc);
    tabs.addTab ("Claude", Palette::panel, claude.get(), false);
    tabs.addTab ("Novedades", Palette::panel, &news, false);
    tabs.addTab ("Acerca de", Palette::panel, &about, false);
    addAndMakeVisible (tabs);
}

void SettingsPanel::save()
{
    proc.setOllamaModel (modelEd.getText());
    proc.setOllamaHost (hostEd.getText());
    proc.statusText = "Ajustes guardados. Modelo: " + proc.getOllamaModel();
    saveAi.setButtonText ("Guardado");
    if (actions.changed) actions.changed();
}

void SettingsPanel::paint (juce::Graphics& g) { g.fillAll (Palette::bg); }

void SettingsPanel::resized()
{
    tabs.setBounds (getLocalBounds().reduced (10));
    auto area = tabs.getLocalBounds().withTrimmedTop (34).reduced (20);
    area.setPosition (20, 20);

    {
        auto r = area;
        auto row = r.removeFromTop (46); placeField (row, followL, followBox, 300);
        r.removeFromTop (12);
        row = r.removeFromTop (46); placeField (row, scaleL, scaleBox, 160);
        r.removeFromTop (12);
        tipsL.setBounds (r.removeFromTop (14));
        r.removeFromTop (4);
        tipsToggle.setBounds (r.removeFromTop (28).withWidth (300));
        r.removeFromTop (6);
        guideButton.setBounds (r.removeFromTop (32).withWidth (200));
        r.removeFromTop (16);
        liveL.setBounds (r.removeFromTop (14));
        r.removeFromTop (4);
        liveToggle.setBounds (r.removeFromTop (28).withWidth (520));
        r.removeFromTop (4);
        harmonyToggle.setBounds (r.removeFromTop (28).withWidth (600));
    }
    {
        auto r = area;
        auto row = r.removeFromTop (46); placeField (row, modelL, modelEd, 260);
        r.removeFromTop (10);
        row = r.removeFromTop (46); placeField (row, hostL, hostEd, 340);
        r.removeFromTop (14);
        aiHelp.setBounds (r.removeFromTop (90));
        r.removeFromTop (10);
        auto b = r.removeFromTop (34);
        saveAi.setBounds (b.removeFromLeft (120));
        b.removeFromLeft (10);
        ollamaLink.setBounds (b.removeFromLeft (170));
        r.removeFromTop (18);
        descL.setBounds (r.removeFromTop (14));
        r.removeFromTop (4);
        claudeToggle.setBounds (r.removeFromTop (28).withWidth (600));
        claudeCodeToggle.setBounds (r.removeFromTop (28).withWidth (600));
        r.removeFromTop (4);
        claudeCodeL.setBounds (r.removeFromTop (48).withWidth (600));
    }
    newsText.setBounds (tabs.getLocalBounds().withTrimmedTop (34).withPosition (0, 0).reduced (10));
    {
        auto r = area;
        nameL.setBounds (r.removeFromTop (34));
        versionL.setBounds (r.removeFromTop (22));
        r.removeFromTop (12);
        infoL.setBounds (r.removeFromTop (130));
        r.removeFromTop (10);
        auto b = r.removeFromTop (34);
        releasesLink.setBounds (b.removeFromLeft (140));
        b.removeFromLeft (10);
        manualLink.setBounds (b.removeFromLeft (110));
        b.removeFromLeft (10);
        copyInfo.setBounds (b.removeFromLeft (170));
    }
}

void RhythmAIEditor::saveAll()
{
    if (proc.getSelected() == nullptr)
    {
        proc.statusText = U ("No hay ninguna variación que guardar: pulsa Generar primero.");
        refresh();
        return;
    }
    juce::PopupMenu m;
    const int last = (int) proc.getUserNumber ("formatoGuardar", 1);
    m.addSectionHeader (U ("Guardar la variación elegida"));
    m.addItem (1, U ("Pistas separadas (un .mid por pista y por pieza)"), true, last == 1);
    m.addItem (2, U ("Un .mid multipista (todas las pistas en un archivo)"), true, last == 2);
    m.addItem (3, U ("Las dos cosas"), true, last == 3);
    juce::Component::SafePointer<RhythmAIEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveAllButton),
        [safe] (int r) { if (safe != nullptr && r > 0) safe->saveAllAs (r); });
}

void RhythmAIEditor::saveAllAs (int choice)
{
    proc.setUserNumber ("formatoGuardar", choice);
    const auto mode = choice == 2 ? RhythmAIProcessor::SaveMode::multitrack
                    : choice == 3 ? RhythmAIProcessor::SaveMode::both : RhythmAIProcessor::SaveMode::separate;
    chooser = std::make_unique<juce::FileChooser> ("Carpeta donde guardar los .mid",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [this, mode] (const juce::FileChooser& fc)
        {
            auto folder = fc.getResult();
            if (folder == juce::File()) return;
            auto dir = proc.exportAll (folder, mode);
            proc.statusText = dir.isDirectory() ? "Guardado en " + dir.getFullPathName() : "No se pudo guardar.";
            if (dir.isDirectory()) dir.revealToUser();
            refresh();
        });
}

void RhythmAIEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg);
    // Logo.
    auto logo = getLocalBounds().reduced (20, 0).removeFromTop (52);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.setColour (Palette::text);
    const juce::String a ("Rhythm"), b (" AI");
    const int wa = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), a));
    g.drawText (a, logo.removeFromLeft (wa + 2), juce::Justification::centredLeft, false);
    g.setColour (Palette::accent);
    g.drawText (b, logo.removeFromLeft (40), juce::Justification::centredLeft, false);

    g.setColour (Palette::panel);
    g.fillRoundedRectangle (globalsArea.toFloat(), 12.0f);
    g.fillRoundedRectangle (densityArea.toFloat(), 9.0f);
    g.setColour (Palette::line.withAlpha (0.6f));
    g.drawVerticalLine (sidebarArea.getRight(), (float) sidebarArea.getY(), (float) sidebarArea.getBottom());
}

bool RhythmAIEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.undo(); return true; }
    if (k == juce::KeyPress::spaceKey && ! descriptionEditor.hasKeyboardFocus (false) && ! chordsEditor.hasKeyboardFocus (false))
    {
        playButton.triggerClick();
        return true;
    }
    return false;
}

void RhythmAIEditor::resized()
{
    if (sizeReady && ! fitting && getWidth() > 0)
    {
        proc.setUserNumber ("ventanaAncho", getWidth());
        proc.setUserNumber ("ventanaAlto", getHeight());
    }
    auto r = getLocalBounds();
    if (guide != nullptr) guide->setBounds (r);
    helpBar.setBounds (r.removeFromBottom (26).reduced (22, 2));

    // Fila 1: logo, estado y botones generales.
    auto top = r.removeFromTop (52).reduced (20, 10);
    top.removeFromLeft (100);
    versionLabel.setBounds (top.removeFromLeft (70));
    helpButton.setBounds (top.removeFromRight (32));
    top.removeFromRight (6);
    settingsButton.setBounds (top.removeFromRight (80));
    top.removeFromRight (6);
    srcRulesButton.setBounds (top.removeFromRight (58));
    top.removeFromRight (3);
    srcClaudeButton.setBounds (top.removeFromRight (58));
    top.removeFromRight (3);
    srcAiButton.setBounds (top.removeFromRight (64));
    top.removeFromRight (6);
    melodyButton.setBounds (top.removeFromRight (130));
    top.removeFromRight (6);
    presetButton.setBounds (top.removeFromRight (80));
    top.removeFromRight (6);
    newButton.setBounds (top.removeFromRight (74));
    top.removeFromRight (12);
    if (top.getWidth() > StatusChips::idealWidth() + 100) chips.setBounds (top.removeFromRight (StatusChips::idealWidth()));
    else chips.setBounds (0, 0, 0, 0);
    status.setBounds (top);

    // Fila 2: ajustes de la canción, descripción y Generar, en un panel.
    globalsArea = r.removeFromTop (98).reduced (20, 0);
    {
        auto g = globalsArea.reduced (14, 9);
        // Segunda fila: parte, emoción, variar estilo, ideas y lo entendido de la descripción.
        auto row2 = g.removeFromBottom (30);
        g.removeFromBottom (6);
        auto place = [&row2] (juce::Label& l, juce::Component& c, int labelW, int boxW)
        {
            l.setBounds (row2.removeFromLeft (labelW));
            c.setBounds (row2.removeFromLeft (boxW).reduced (0, 1));
            row2.removeFromLeft (12);
        };
        // Parte primero (como en una canción), luego emoción y variar estilo.
        place (partL, partSelector, 40, juce::jmin (partSelector.idealWidth() + 20, juce::jmax (300, row2.getWidth() - 40 - 520)));
        place (moodL, moodBox, 58, 150);
        place (varyL, varyBox, 86, 100);
        ideasButton.setBounds (row2.removeFromLeft (64).reduced (0, 1));
        row2.removeFromLeft (10);
        descChips.setBounds (row2);
        generateButton.setBounds (g.removeFromRight (124).withTrimmedTop (16));
        g.removeFromRight (12);
        placeField (g, styleL, styleBox, 150);
        placeField (g, bpmL, bpmSlider, 104);
        placeField (g, barsL, barsBox, 72);
        placeField (g, keyL, rootBox, 70);
        placeField (g, scaleL, scaleBox, 132);
        placeField (g, countL, countBox, 76);
        placeField (g, chordsL, chordsEditor, 140);
        placeField (g, descL, descriptionEditor, g.getWidth(), 0);
    }
    r.removeFromTop (12);

    // Izquierda: pistas.
    sidebarArea = r.removeFromLeft (252);
    {
        auto sb = sidebarArea.withTrimmedLeft (10).withTrimmedRight (10);
        trackViewport.setBounds (sb);
        const bool scroll = trackList.idealHeight() > sb.getHeight();
        trackList.setSize (sb.getWidth() - (scroll ? trackViewport.getScrollBarThickness() : 0), trackList.idealHeight());
    }

    // Derecha: paneles de las pistas a la vista, barra en vivo, rejillas, variaciones y transporte.
    auto main = r.reduced (16, 0).withTrimmedBottom (4);
    const int n = juce::jmax (1, (int) eyes.size());
    int panelH = Inspector::stripH;
    for (auto* p : panels) panelH = juce::jmax (panelH, p->idealHeight());
    constexpr int panelGap = 6, minViewH = 90;

    auto footer = main.removeFromBottom (48);
    main.removeFromBottom (10);
    playButton.setBounds (footer.removeFromLeft (118).reduced (0, 4));
    footer.removeFromLeft (14);
    saveAllButton.setBounds (footer.removeFromLeft (112).reduced (0, 8));
    footer.removeFromLeft (14);
    dragArea.setBounds (footer.removeFromRight (juce::jmin (260, juce::jmax (160, footer.getWidth()))));

    variations.setBounds (main.removeFromBottom (variations.idealHeight()));
    main.removeFromBottom (10);

    // Paneles apilados: si no caben, se desplazan (máximo un tercio del alto).
    {
        const int full = n * panelH + (n - 1) * panelGap;
        const int shown = juce::jmin (full, juce::jmax (panelH, main.getHeight() / 3));
        auto area = main.removeFromTop (shown);
        panelViewport.setBounds (area);
        const int w = area.getWidth() - (full > shown ? panelViewport.getScrollBarThickness() + 4 : 0);
        panelHolder.setSize (w, full);
        for (int i = 0; i < panels.size(); ++i) panels[i]->setBounds (0, i * (panelH + panelGap), w, panelH);
    }
    main.removeFromTop (10);

    auto tools = main.removeFromTop (32);
    soloButton.setBounds (tools.removeFromRight (56).reduced (0, 2));
    tools.removeFromRight (6);
    undoButton.setBounds (tools.removeFromRight (90).reduced (0, 2));
    tools.removeFromRight (6);
    seedButton.setBounds (tools.removeFromRight (150).reduced (0, 2));
    tools.removeFromRight (6);
    flButton.setBounds (tools.removeFromRight (110).reduced (0, 2));
    tools.removeFromRight (6);
    sendFlButton.setBounds (tools.removeFromRight (100).reduced (0, 2));
    tools.removeFromRight (6);
    patternsButton.setBounds (tools.removeFromRight (90).reduced (0, 2));
    tools.removeFromRight (12);
    densityArea = {};
    swingL.setBounds (tools.removeFromLeft (48));
    tools.removeFromLeft (8);
    swingLiveBox.setBounds (tools.removeFromLeft (juce::jmin (190, tools.getWidth())).reduced (0, 2));
    main.removeFromTop (6);
    ghostChips.setBounds (main.removeFromTop (28));
    main.removeFromTop (8);

    // Rejillas: una por pista a la vista, repartidas en el alto; si no caben, se desplazan.
    {
        constexpr int gap = 6;
        viewViewport.setBounds (main);
        int each = (main.getHeight() - (n - 1) * gap) / n;
        int w = main.getWidth();
        if (each < minViewH && n > 1)
        {
            each = minViewH;
            w -= viewViewport.getScrollBarThickness() + 4;
        }
        viewHolder.setSize (w, n * each + (n - 1) * gap);
        for (int i = 0; i < views.size(); ++i) views[i]->setBounds (0, i * (each + gap), w, each);
    }    repaint();   // el fondo de la barra de densidad se mueve con los paneles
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
    help.setText (U ("También puedes arrastrar un .mid (o un proyecto .flp, eligiendo pattern y canal) o un audio (wav, mp3, m4a...) a cualquier parte de la ventana. Para grabar: en FL manda el MIDI a "
                     "Rhythm AI (o toca con su canal seleccionado), pulsa Grabar y dale al play; al parar FL se crean las variaciones."),
                  juce::dontSendNotification);
    help.setColour (juce::Label::textColourId, Palette::dim);
    help.setFont (juce::FontOptions (12.0f));
    help.setJustificationType (juce::Justification::topLeft);

    audioButton.setButtonText (U ("Desde audio..."));
    audioButton.setTooltip (U ("Pasa a MIDI el audio de un instrumento (lead, screech, bajo, pad...) o de una batería. "
                               "Saca el tempo solo. También puedes arrastrar el audio aquí."));
    audioButton.onClick = [this]
    {
        if (proc.isConvertingAudio()) proc.cancelAudioConversion();
        else if (actions.chooseAudio) actions.chooseAudio();
        refresh();
    };
    loadButton.setButtonText (U ("Cargar .mid o .flp..."));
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

    styleLabel (nudgeL, U ("Mover audio"));
    const char* nudgeText[] = { "-1/8", "-1/16", "+1/16", "+1/8" };
    const double nudgeBeats[] = { -0.5, -0.25, 0.25, 0.5 };
    for (int i = 0; i < 4; ++i)
    {
        nudgeButtons[i].setButtonText (nudgeText[i]);
        nudgeButtons[i].setTooltip (U ("Mueve las notas del último audio pasado a MIDI (por si el tiempo 1 cae corrido). Rehace las variaciones y los .mid guardados."));
        const double amount = nudgeBeats[i];
        nudgeButtons[i].onClick = [this, amount] { proc.nudgeAudio (amount); refresh(); };
        addAndMakeVisible (nudgeButtons[i]);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &title, &summary, &asL, &buildL, &keyL, &help, &loadButton, &recordButton,
                                                             &createButton, &asBox, &buildBox, &keyBox, &audioButton, &nudgeL })
        addAndMakeVisible (c);
    refresh();
    setSize (600, 330);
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
    const bool busy = proc.isConvertingAudio();
    audioButton.setButtonText (busy ? U ("Cancelar (") + juce::String (juce::roundToInt (proc.audioConversionProgress() * 100.0)) + " %)"
                                    : U ("Desde audio..."));
    audioButton.setColour (juce::TextButton::buttonColourId, busy ? juce::Colour (0xffd03030) : Palette::cell);
    if (busy) summary.setText (proc.statusText, juce::dontSendNotification);
    const bool canNudge = proc.canNudgeAudio();
    for (auto& b : nudgeButtons) b.setEnabled (canNudge);
    const double moved = proc.audioNudge();
    nudgeL.setText (std::abs (moved) > 1.0e-6 ? U ("Mover audio (") + (moved > 0 ? "+" : "") + juce::String (juce::roundToInt (moved * 4.0)) + "/16)"
                                              : U ("Mover audio"), juce::dontSendNotification);
}

bool MelodyPanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (RhythmAIProcessor::isAudioFile (f)) return true;
    return false;
}

void MelodyPanel::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (RhythmAIProcessor::isAudioFile (f)) { if (actions.audio) actions.audio (juce::File (f)); return; }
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
    recordButton.setBounds (buttons.removeFromLeft (150));
    buttons.removeFromLeft (8);
    audioButton.setBounds (buttons.removeFromLeft (130));
    r.removeFromTop (6);
    {
        auto line = r.removeFromTop (24);
        nudgeL.setBounds (line.removeFromLeft (90));
        for (auto& b : nudgeButtons) { b.setBounds (line.removeFromLeft (58)); line.removeFromLeft (4); }
    }
    r.removeFromTop (8);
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

namespace
{
    juce::String agoText (juce::int64 ms)
    {
        if (ms <= 0) return {};
        const auto secs = (juce::Time::currentTimeMillis() - ms) / 1000;
        if (secs < 60) return U ("hace unos segundos");
        if (secs < 3600) return U ("hace ") + juce::String ((int) (secs / 60)) + " min";
        if (secs < 86400) return U ("hace ") + juce::String ((int) (secs / 3600)) + " h";
        return juce::Time (ms).formatted ("%d/%m %H:%M");
    }
}

ClaudePanel::ClaudePanel (RhythmAIProcessor& p) : proc (p)
{
    checks[0].title = U ("1. Servidor del plugin");
    checks[1].title = U ("2. Configurado en Claude Desktop");
    checks[2].title = U ("3. Claude conectado de verdad");
    for (auto& d : details)
    {
        d.setColour (juce::Label::textColourId, Palette::dim);
        d.setFont (juce::FontOptions (12.5f));
        d.setJustificationType (juce::Justification::topLeft);
        d.setText (U ("Comprobando..."), juce::dontSendNotification);
        addAndMakeVisible (d);
    }
    for (auto* l : { &nameHint, &instancesL, &examples, &codeL, &report })
    {
        l->setColour (juce::Label::textColourId, Palette::dim);
        l->setFont (juce::FontOptions (12.0f));
        l->setJustificationType (juce::Justification::topLeft);
    }
    report.setColour (juce::Label::textColourId, Palette::text);

    styleLabel (nameL, U ("Nombre de este Rhythm AI para Claude"));
    nameEd.setText (proc.getMcp().getCustomName(), false);
    nameEd.setTextToShowWhenEmpty (proc.getMcp().getInstanceName(), Palette::faint);
    nameEd.onTextChange = [this] { proc.setInstanceName (nameEd.getText()); };
    nameEd.setTooltip (U ("Si abres varios Rhythm AI (uno por canal), dile a Claude con cuál hablar: \"en el del bajo, ...\"."));
    nameHint.setText (U ("Vacío = el nombre del canal de FL (si lo da) o \"Rhythm AI N\"."), juce::dontSendNotification);

    recheck.onClick = [this] { runChecks(); };
    install.setColour (juce::TextButton::buttonColourId, Palette::accent);
    install.setColour (juce::TextButton::textColourOffId, Palette::bg);
    install.onClick = [this]
    {
        juce::String r;
        McpServer::installForClaudeDesktop (r);
        report.setText (r, juce::dontSendNotification);
        resized();
        runChecks();
    };
    examples.setText (U ("Pídele en el chat: \"lee el estado de Rhythm AI\", \"hazme un build de 16 compases\", \"pon el bajo en Rumble y regenera\", "
                         "\"carga mi Serum 2 en el lead\", \"guarda esto como preset Hard 150\". Usa tu plan de Claude: sin coste por generación."),
                      juce::dontSendNotification);
    codeL.setText (U ("Con Claude Code (u otro cliente MCP por HTTP):"), juce::dontSendNotification);
    code.setReadOnly (true);
    code.setText (McpServer::claudeCodeCommand(), false);
    copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (code.getText()); copy.setButtonText ("Copiado"); };
    for (auto* c : std::initializer_list<juce::Component*> { &nameL, &nameEd, &nameHint, &instancesL, &examples, &codeL, &report,
                                                             &code, &recheck, &install, &copy })
        addAndMakeVisible (c);
    runChecks();
    startTimer (3000);
}

void ClaudePanel::runChecks()
{
    if (busy->exchange (true)) return;
    const int port = proc.getMcp().getPort();
    auto safe = juce::Component::SafePointer<ClaudePanel> (this);
    auto flag = busy;
    // Las pruebas abren conexiones locales: van en otro hilo para no congelar la interfaz.
    juce::Thread::launch ([safe, flag, port]
    {
        auto r = std::make_shared<Result>();
        r->ping = port > 0 && McpServer::postLocal (port, McpServer::infoRequest(), 1500)["result"].isObject();
        r->config = McpServer::checkClaudeDesktop();
        r->instances = McpServer::findInstances (500);
        juce::MessageManager::callAsync ([safe, flag, r]
        {
            flag->store (false);
            if (safe != nullptr) safe->apply (*r);
        });
    });
}

void ClaudePanel::apply (const Result& r)
{
    auto& mcp = proc.getMcp();
    // 1. Servidor: escucha y responde a una petición de prueba.
    const bool serverOk = mcp.isListening() && r.ping;
    checks[0].state = serverOk ? 1 : 2;
    details[0].setText (mcp.statusText() + (mcp.isListening() && ! r.ping ? U (". No responde a la prueba: algo del PC bloquea 127.0.0.1.") : juce::String()),
                        juce::dontSendNotification);

    // 2. Claude Desktop: entrada "rhythm-ai" en su configuración y el puente en su sitio.
    checks[1].state = r.config.configured && r.config.bridgeOk ? 1 : 2;
    details[1].setText (r.config.detail, juce::dontSendNotification);

    // 3. Claude conectado: ha llegado algo de Claude (a esta instancia o a la principal, que reenvía).
    auto a = McpServer::activityToVar (mcp.getActivity());
    if (! mcp.isPrimary())
        for (auto& i : r.instances)
            if ((bool) i["principal"])
            {
                const auto pa = i["actividad"];
                if ((juce::int64) pa["contacto_ms"] > (juce::int64) a["contacto_ms"]) a = pa;
            }
    const auto clientMs = (juce::int64) a["cliente_ms"];
    const auto toolMs = (juce::int64) a["herramienta_ms"];
    juce::String t;
    if (clientMs > 0 || toolMs > 0)
    {
        checks[2].state = 1;
        if (clientMs > 0) t << U ("Se conectó ") << a["cliente"].toString() << " " << agoText (clientMs) << ". ";
        if (toolMs > 0) t << U ("Última orden: ") << a["herramienta"].toString() << " " << agoText (toolMs)
                          << " (" << a["llamadas"].toString() << U (" en total).");
        else t << U ("Aún no ha usado ninguna herramienta.");
    }
    else
    {
        checks[2].state = 2;
        t = U ("Claude todavía no ha hablado con este plugin. Con 1 y 2 en verde, abre Claude Desktop y escribe: "
               "\"lee el estado de Rhythm AI\". Se pondrá en verde en cuanto llegue la orden.");
    }
    details[2].setText (t, juce::dontSendNotification);

    // Instancias abiertas.
    juce::StringArray names;
    for (auto& i : r.instances)
    {
        auto n = i["nombre"].toString();
        juce::StringArray tags;
        if ((bool) i["principal"]) tags.add ("principal");
        if ((int) i["puerto"] == mcp.getPort()) tags.add ("este");
        if (! tags.isEmpty()) n << " (" << tags.joinIntoString (", ") << ")";
        names.add (n);
    }
    instancesL.setText (names.isEmpty() ? juce::String() : U ("Abiertos ahora: ") + names.joinIntoString (" · "), juce::dontSendNotification);
    nameEd.setTextToShowWhenEmpty (mcp.getInstanceName(), Palette::faint);
    install.setButtonText (r.config.configured && r.config.bridgeOk ? U ("Volver a conectar") : U ("Conectar con Claude Desktop"));
    repaint();
}

void ClaudePanel::paint (juce::Graphics& g)
{
    g.fillAll (Palette::panel);
    for (auto& c : checks)
    {
        const auto colour = c.state == 1 ? juce::Colour (0xff3cc97a) : c.state == 2 ? juce::Colour (0xffe5534b) : Palette::faint;
        g.setColour (colour);
        g.fillEllipse (c.dot.toFloat().withSizeKeepingCentre (12.0f, 12.0f));
        g.setColour (Palette::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (c.title + (c.state == 1 ? U ("  ·  bien") : c.state == 2 ? U ("  ·  falta") : juce::String()),
                    c.dot.withX (c.dot.getRight() + 6).withWidth (getWidth() - c.dot.getRight() - 20), juce::Justification::centredLeft);
    }
}

void ClaudePanel::resized()
{
    auto r = getLocalBounds().reduced (18, 14);
    auto row = r.removeFromTop (44);
    placeField (row, nameL, nameEd, 260);
    nameHint.setBounds (row.withTrimmedTop (14));
    r.removeFromTop (8);
    for (size_t i = 0; i < checks.size(); ++i)
    {
        checks[i].dot = r.removeFromTop (20).withWidth (16);
        details[i].setBounds (r.removeFromTop (i == 2 ? 46 : 34).withTrimmedLeft (22));
        r.removeFromTop (4);
    }
    auto buttons = r.removeFromTop (30);
    install.setBounds (buttons.removeFromLeft (230));
    buttons.removeFromLeft (8);
    recheck.setBounds (buttons.removeFromLeft (140));
    r.removeFromTop (6);
    report.setBounds (r.removeFromTop (report.getText().isEmpty() ? 0 : 48));
    instancesL.setBounds (r.removeFromTop (20));
    examples.setBounds (r.removeFromTop (48));
    codeL.setBounds (r.removeFromTop (18));
    auto c = r.removeFromTop (26);
    copy.setBounds (c.removeFromRight (80));
    c.removeFromRight (6);
    code.setBounds (c);
}

void RhythmAIEditor::showMelodyPanel()
{
    MelodyPanel::Actions a;
    a.load = [this] { loadMelody(); };
    a.create = [this] { readGlobals(); proc.createMelodyVariations(); refresh(); };
    a.changed = [] {};
    a.chooseAudio = [this] { chooseAudioForMidi(); };
    a.audio = [this] (const juce::File& f) { askAudioKind (f); };
    auto content = std::make_unique<MelodyPanel> (proc, std::move (a));
    juce::CallOutBox::launchAsynchronously (std::move (content), melodyButton.getBounds(), this);
}

void RhythmAIEditor::loadMelody()
{
    chooser = std::make_unique<juce::FileChooser> (U ("Elige tu melodía (.mid) o un proyecto de FL (.flp)"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.mid;*.midi;*.flp");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file.hasFileExtension ("flp")) loadFlp (file);
            else if (file.existsAsFile()) { proc.loadMelodyFile (file); refresh(); }
        });
}

void RhythmAIEditor::chooseAudioForMidi()
{
    chooser = std::make_unique<juce::FileChooser> (U ("Elige el audio de un instrumento o de una batería"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a;*.aac;*.wma;*.mp4");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile()) askAudioKind (file);
        });
}

void RhythmAIEditor::askAudioKind (const juce::File& file)
{
    if (proc.isConvertingAudio())
    {
        proc.statusText = U ("Espera: ya se está pasando otro audio a MIDI.");
        refresh();
        return;
    }
    juce::Component::SafePointer<RhythmAIEditor> safe (this);
    auto onConvert = [safe, file] (const RhythmAIProcessor::AudioImport& options)
    {
        if (safe == nullptr) return;
        safe->readGlobals();
        safe->proc.convertAudio (file, options);
        safe->refresh();
    };
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new AudioImportPanel (proc, file, std::move (onConvert)));
    o.content->setSize (520, 360);
    o.dialogTitle = U ("Pasar audio a MIDI");
    o.dialogBackgroundColour = Palette::bg;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = false;
    o.resizable = false;
    o.escapeKeyTriggersCloseButton = true;
    o.launchAsync();
}

// ----------------------------------------------------------------------------- Ventana "Pasar audio a MIDI"

AudioImportPanel::AudioImportPanel (RhythmAIProcessor& p, const juce::File& f,
                                    std::function<void (const RhythmAIProcessor::AudioImport&)> convert)
    : proc (p), file (f), onConvert (std::move (convert))
{
    title.setText (file.getFileName(), juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Palette::text);
    styleLabel (asL, U ("Qué es"));
    styleLabel (alignL, U ("Tiempo 1"));
    styleLabel (modeL, U ("Qué hago"));

    // Melódicos primero (van a Tu melodía) y la batería al final.
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums) { types.push_back (info.type); asBox.addItem (info.label, (int) types.size()); }
    types.push_back (Instrument::Drums);
    asBox.addItem (U ("Batería (kick, snare, hats)"), (int) types.size());
    const int remembered = (int) proc.getUserNumber ("audioComo", (double) (int) proc.melodyOptions.as);
    const auto it = std::find (types.begin(), types.end(), (Instrument) juce::jlimit (0, kNumInstruments - 1, remembered));
    asBox.setSelectedItemIndex (it == types.end() ? 0 : (int) (it - types.begin()), juce::dontSendNotification);
    asBox.setTooltip (U ("En qué pista va: lead, bajo, acordes... o batería (saca kicks, snares y hats)."));
    asBox.onChange = [this] { update(); };

    alignBox.addItem (U ("Que lo busque el plugin"), 1);
    alignBox.addItem (proc.hasAudioReference() ? U ("Igual que ") + proc.audioReferenceName() : U ("Igual que el último audio con golpes (aún no hay)"), 2);
    alignBox.setItemEnabled (2, proc.hasAudioReference());
    alignBox.addItem (U ("Con otro archivo: el tema completo o su batería..."), 3);
    alignBox.setSelectedId (proc.hasAudioReference() ? 2 : 1, juce::dontSendNotification);
    alignBox.setTooltip (U ("Un audio solo de melodía no dice dónde está el tiempo 1. Si lo alineas con la batería o con el tema completo, "
                            "el MIDI cae en su sitio aunque los audios no duren lo mismo."));
    alignBox.onChange = [this]
    {
        if (alignBox.getSelectedId() == 3)
        {
            chooser = std::make_unique<juce::FileChooser> (U ("Elige el tema completo o su batería"), file.getParentDirectory(),
                                                           "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a;*.aac;*.wma;*.mp4");
            juce::Component::SafePointer<AudioImportPanel> safe (this);
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe] (const juce::FileChooser& fc)
                {
                    if (safe == nullptr) return;
                    const auto r = fc.getResult();
                    if (r.existsAsFile()) safe->reference = r;
                    else if (! safe->reference.existsAsFile())
                        safe->alignBox.setSelectedId (safe->proc.hasAudioReference() ? 2 : 1, juce::dontSendNotification);
                    safe->update();
                });
        }
        update();
    };

    modeBox.addItem (U ("Añadir a lo que tengo"), 1);
    modeBox.addItem (U ("Empezar de cero con este audio"), 2);
    modeBox.setSelectedId (proc.getUserFlag ("audioDeCero") ? 2 : 1, juce::dontSendNotification);
    modeBox.setTooltip (U ("Empezar de cero deja el plugin como nuevo y pone el tempo, el tono, los acordes y los ajustes de la pista que salgan del audio."));
    modeBox.onChange = [this]
    {
        saveToggle.setToggleState (modeBox.getSelectedId() == 2, juce::dontSendNotification);
        update();
    };
    saveToggle.setToggleState (modeBox.getSelectedId() == 2, juce::dontSendNotification);
    saveToggle.setTooltip (U ("Guarda un preset con los ajustes y las variaciones de ahora (botón Presets) antes de cambiar nada."));

    alignInfo.setColour (juce::Label::textColourId, Palette::dim);
    alignInfo.setFont (juce::FontOptions (12.0f));
    warning.setColour (juce::Label::textColourId, juce::Colour (0xffe0a040));
    warning.setFont (juce::FontOptions (12.0f));
    warning.setJustificationType (juce::Justification::topLeft);
    for (auto* l : { &alignInfo, &warning, &help }) l->setMinimumHorizontalScale (1.0f);   // en dos líneas, sin estrechar
    help.setColour (juce::Label::textColourId, Palette::dim);
    help.setFont (juce::FontOptions (12.0f));
    help.setJustificationType (juce::Justification::topLeft);
    help.setText (U ("Saco el tempo, el tono, los acordes, la octava, la densidad y la figura, y los pongo en los ajustes de la pista. "
                     "Si después las notas caen corridas, usa Mover (±1/16 o ±1/8) en Tu melodía."),
                  juce::dontSendNotification);

    convertButton.setColour (juce::TextButton::buttonColourId, Palette::accent);
    convertButton.onClick = [this]
    {
        RhythmAIProcessor::AudioImport o;
        const int i = asBox.getSelectedItemIndex();
        o.as = juce::isPositiveAndBelow (i, (int) types.size()) ? types[(size_t) i] : Instrument::Lead;
        o.align = alignBox.getSelectedId() - 1;
        o.referenceFile = reference;
        if (o.align == 2 && ! reference.existsAsFile()) o.align = 0;
        o.fresh = modeBox.getSelectedId() == 2;
        o.saveFirst = saveToggle.getToggleState();
        proc.setUserNumber ("audioComo", (double) (int) o.as);
        proc.setUserFlag ("audioDeCero", o.fresh);
        auto callback = onConvert;
        close();   // borra este panel: no usar miembros después
        if (callback) callback (o);
    };
    cancelButton.onClick = [this] { close(); };

    for (auto* c : std::initializer_list<juce::Component*> { &title, &asL, &alignL, &modeL, &asBox, &alignBox, &modeBox, &alignInfo,
                                                             &warning, &saveToggle, &help, &convertButton, &cancelButton })
        addAndMakeVisible (c);
    update();
}

void AudioImportPanel::update()
{
    const bool drums = asBox.getSelectedItemIndex() == (int) types.size() - 1;
    juce::String info;
    switch (alignBox.getSelectedId())
    {
        case 2: info = U ("Usa el tempo y el tiempo 1 de ") + proc.audioReferenceName() + U (" y busca dónde empieza este audio dentro de él."); break;
        case 3: info = reference.existsAsFile() ? U ("Alineado con ") + reference.getFileName() + U (": su tempo, su tiempo 1 y dónde empieza este audio dentro de él.")
                                                : U ("Elige el archivo..."); break;
        default: info = drums ? U ("La batería marca el tiempo 1 sola y queda como referencia para los audios siguientes.")
                              : U ("Con solo melodía el tiempo 1 puede caer corrido: mejor alinéalo con la batería o el tema."); break;
    }
    alignInfo.setText (info, juce::dontSendNotification);
    const bool fresh = modeBox.getSelectedId() == 2;
    warning.setColour (juce::Label::textColourId, fresh ? juce::Colour (0xffe0a040) : Palette::dim);
    warning.setText (fresh ? U ("Se perderán los ajustes, las variaciones, los samples y los sonidos de ahora.")
                             + (saveToggle.getToggleState() ? U (" Antes se guardan en un preset.") : U (" Marca Guardar si los quieres."))
                           : U ("Se añade a lo que tienes: cambian el tempo, el tono, los acordes y los ajustes de esta pista; las variaciones se sustituyen."),
                     juce::dontSendNotification);
    saveToggle.onClick = [this] { update(); };
}

void AudioImportPanel::close()
{
    if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->exitModalState (0);
}

void AudioImportPanel::paint (juce::Graphics& g) { g.fillAll (Palette::bg); }

void AudioImportPanel::resized()
{
    auto r = getLocalBounds().reduced (16);
    title.setBounds (r.removeFromTop (26));
    r.removeFromTop (8);
    auto row = [&] (juce::Label& l, juce::ComboBox& b)
    {
        auto line = r.removeFromTop (28);
        l.setBounds (line.removeFromLeft (80));
        b.setBounds (line);
        r.removeFromTop (6);
    };
    row (asL, asBox);
    row (alignL, alignBox);
    alignInfo.setBounds (r.removeFromTop (34).withTrimmedLeft (80));
    r.removeFromTop (4);
    row (modeL, modeBox);
    warning.setBounds (r.removeFromTop (34).withTrimmedLeft (80));
    saveToggle.setBounds (r.removeFromTop (26).withTrimmedLeft (76));
    r.removeFromTop (6);
    auto buttons = r.removeFromBottom (30);
    cancelButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (8);
    convertButton.setBounds (buttons.removeFromRight (140));
    help.setBounds (r);
}

bool RhythmAIEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi") || f.endsWithIgnoreCase (".rhythmai") || f.endsWithIgnoreCase (".flp")
            || RhythmAIProcessor::isAudioFile (f)) return true;
    return false;
}

void RhythmAIEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileHover = false;
    repaint();
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".rhythmai")) { loadPresetFile (juce::File (f)); return; }
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".flp")) { loadFlp (juce::File (f)); return; }
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi"))
        {
            readGlobals();
            proc.loadMelodyFile (juce::File (f));
            refresh();
            return;
        }
    // Audio soltado fuera de una pista (en una pista sería su sample): pasarlo a MIDI.
    for (auto& f : files)
        if (RhythmAIProcessor::isAudioFile (f)) { askAudioKind (juce::File (f)); return; }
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

// ============================================================================= Emoción e ideas

void RhythmAIEditor::fillMoodBox (const juce::String& style, const juce::String& current)
{
    moodBox.clear (juce::dontSendNotification);
    moodBox.addItem (U ("Según género"), 1);
    moodBox.addItem (U ("Al azar (una por variación)"), 2);
    const auto own = Mood::namesFor (style);
    moodBox.addSectionHeading (U ("De ") + genreFor (style).name);
    int id = 10;
    for (auto& m : own) moodBox.addItem (m, id++);
    juce::StringArray others;
    for (auto& p : Mood::all()) if (! own.contains (p.name)) others.add (p.name);
    if (! others.isEmpty())
    {
        moodBox.addSectionHeading (U ("Otras emociones"));
        id = 100;
        for (auto& m : others) moodBox.addItem (m, id++);
    }
    if (current.isEmpty()) moodBox.setSelectedId (1, juce::dontSendNotification);
    else if (current == Mood::randomName()) moodBox.setSelectedId (2, juce::dontSendNotification);
    else
    {
        bool found = false;
        for (int i = 0; i < moodBox.getNumItems(); ++i)
            if (moodBox.getItemText (i) == current) { moodBox.setSelectedItemIndex (i, juce::dontSendNotification); found = true; }
        if (! found) moodBox.setSelectedId (1, juce::dontSendNotification);
    }
    // Ayuda de la emoción elegida al pasar el ratón.
    if (auto* p = Mood::find (moodBox.getText())) moodBox.setTooltip (p->name + ": " + p->hint);
    else moodBox.setTooltip (U ("Emoción de la canción"));
    moodBox.onChange = [this] { if (auto* p = Mood::find (moodBox.getText())) moodBox.setTooltip (p->name + ": " + p->hint); };
}

void RhythmAIEditor::showIdeasMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (U ("Ejemplos (sustituyen la descripción)"));
    const auto examples = Description::examples();
    for (int i = 0; i < examples.size(); ++i) menu.addItem (1 + i, examples[i]);
    menu.addSeparator();
    menu.addSectionHeader (U ("Palabras que entiendo (se añaden)"));
    const auto groups = Description::vocabularyGroups();
    std::vector<juce::String> words;
    for (auto& g : groups)
    {
        juce::PopupMenu sub;
        for (auto& w : g.second) { words.push_back (w); sub.addItem (1000 + (int) words.size() - 1, w); }
        menu.addSubMenu (g.first, sub);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ideasButton),
        [safe = juce::Component::SafePointer<RhythmAIEditor> (this), examples, words] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& ed = safe->descriptionEditor;
            if (r < 1000) ed.setText (examples[r - 1], true);
            else if (r - 1000 < (int) words.size())
            {
                auto text = ed.getText().trimEnd();
                if (text.isNotEmpty() && ! text.endsWithChar (',')) text << ",";
                ed.setText ((text.isNotEmpty() ? text + " " : juce::String()) + words[(size_t) (r - 1000)], true);
            }
            ed.moveCaretToEnd();
        });
}

// ============================================================================= Lo entendido de la descripción

void DescriptionChips::update (const juce::String& text, bool ollama)
{
    currentText = text;
    ollamaOn = ollama;
    chips.clear();
    const auto now = juce::Time::getMillisecondCounter();
    if (lastClaudeCheck == 0 || now - lastClaudeCheck > 4000)
    {
        claudeOk = proc.sourceClaude() && proc.sendDescriptionToClaude() && proc.claudeAvailable();
        lastClaudeCheck = juce::jmax ((juce::uint32) 1, now);
    }
    for (auto& w : Description::suggestions (text, 4))
    {
        Chip c;
        c.text = w;
        c.suggestion = true;
        c.tip = U ("Clic para completar con \"") + w + "\"";
        chips.push_back (c);
    }
    SongSettings s = proc.settings;   // para saber qué está elegido a mano
    s.description = text;
    for (auto& in : Description::parse (text))
    {
        Chip c;
        c.text = in.label;
        c.key = in.key;
        const bool off = proc.settings.descriptionOff.contains (in.key);
        c.active = ! off && Description::isEffective (in, s);
        c.tip = off ? U ("Quitado: clic para volver a usarlo.")
                    : c.active ? U ("Entendido de \"") + in.words + U ("\". Clic para no usarlo.")
                               : U ("No cambia nada: ya lo elegiste a mano (o ya está así). Clic para quitarlo.");
        if (off) c.text = U ("✕ ") + c.text;
        chips.push_back (c);
    }
    juce::StringArray who { U ("palabras clave") };
    if (ollamaOn) who.add (U ("IA local"));
    if (claudeOk) who.add ("Claude");
    engines = text.trim().isEmpty() ? juce::String() : U ("Lo interpretan: ") + who.joinIntoString (" + ");
    layoutChips();
    repaint();
}

void DescriptionChips::layoutChips()
{
    const juce::Font f (juce::FontOptions (12.0f));
    float x = 0.0f;
    const float h = (float) juce::jmax (0, getHeight() - 6);
    const float engineW = engines.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, engines) + 12.0f;
    const float limit = (float) getWidth() - engineW;
    hidden = 0;
    for (auto& c : chips)
    {
        const float w = juce::GlyphArrangement::getStringWidth (f, c.text) + (c.suggestion ? 18.0f : 14.0f);
        if (x + w > limit - 30.0f) { c.box = {}; ++hidden; continue; }
        c.box = { x, 3.0f, w, h };
        x += w + 6.0f;
    }
}

int DescriptionChips::chipAt (juce::Point<float> p) const
{
    for (size_t i = 0; i < chips.size(); ++i)
        if (! chips[i].box.isEmpty() && chips[i].box.contains (p)) return (int) i;
    return -1;
}

void DescriptionChips::paint (juce::Graphics& g)
{
    g.setFont (juce::FontOptions (12.0f));
    if (chips.empty())
    {
        g.setColour (Palette::faint);
        g.drawText (currentText.trim().isEmpty() ? U ("Escribe qué buscas: lo entiendo con palabras clave aunque no haya IA.")
                                                 : U ("No reconozco palabras clave (la IA local o Claude sí leen el texto entero). Pulsa Ideas."),
                    getLocalBounds(), juce::Justification::centredLeft, true);
    }
    for (size_t i = 0; i < chips.size(); ++i)
    {
        const auto& c = chips[i];
        if (c.box.isEmpty()) continue;
        const bool hot = (int) i == hover;
        if (c.suggestion)
        {
            g.setColour (hot ? Palette::line : Palette::panel);
            g.fillRoundedRectangle (c.box, 6.0f);
            g.setColour (Palette::accent.withAlpha (0.6f));
            g.drawRoundedRectangle (c.box.reduced (0.5f), 6.0f, 1.0f);
            g.setColour (Palette::accent);
            g.drawText (c.text + U (" ↵"), c.box, juce::Justification::centred, false);
            continue;
        }
        g.setColour (c.active ? Palette::accent.withAlpha (hot ? 0.32f : 0.2f) : Palette::cell);
        g.fillRoundedRectangle (c.box, 6.0f);
        g.setColour (c.active ? Palette::text : Palette::faint);
        g.drawText (c.text, c.box, juce::Justification::centred, false);
    }
    auto r = getLocalBounds();
    if (hidden > 0)
    {
        float x = 0.0f;
        for (auto& c : chips) if (! c.box.isEmpty()) x = juce::jmax (x, c.box.getRight() + 6.0f);
        g.setColour (Palette::dim);
        g.drawText ("+" + juce::String (hidden), juce::Rectangle<float> (x, 0.0f, 30.0f, (float) getHeight()), juce::Justification::centredLeft, false);
    }
    if (engines.isNotEmpty())
    {
        g.setColour (claudeOk || ollamaOn ? Palette::dim : Palette::faint);
        g.drawText (engines, r, juce::Justification::centredRight, false);
    }
}

void DescriptionChips::mouseMove (const juce::MouseEvent& e)
{
    const int h = chipAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void DescriptionChips::mouseDown (const juce::MouseEvent& e)
{
    const int i = chipAt (e.position);
    if (i < 0) return;
    const auto c = chips[(size_t) i];
    if (c.suggestion) { if (onComplete) onComplete (c.text); return; }
    auto& off = proc.settings.descriptionOff;
    if (off.contains (c.key)) off.removeString (c.key);
    else off.add (c.key);
    if (onChanged) onChanged();
}

juce::String DescriptionChips::getTooltip()
{
    const int i = chipAt (getMouseXYRelative().toFloat());
    return i >= 0 ? chips[(size_t) i].tip : juce::String();
}

// ============================================================================= Parte de la canción

PartSelector::PartSelector()
{
    setRepaintsOnMouseActivity (true);
}

void PartSelector::setPart (int p)
{
    p = juce::jlimit (0, (int) Arrange::kNumParts - 1, p);
    if (p != part) { part = p; repaint(); }
}

std::vector<juce::Rectangle<int>> PartSelector::segments() const
{
    // Cada botón tan ancho como su nombre; si sobra sitio, se reparte.
    const auto& order = Arrange::menuOrder();
    juce::Font f (juce::FontOptions (12.0f));
    std::vector<int> widths;
    int sum = 0;
    for (int p : order)
    {
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, Arrange::name (p))) + 18;
        widths.push_back (w);
        sum += w;
    }
    const float scale = sum > 0 ? (float) getWidth() / (float) sum : 1.0f;
    std::vector<juce::Rectangle<int>> r;
    float x = 0.0f;
    for (size_t i = 0; i < widths.size(); ++i)
    {
        const float w = (float) widths[i] * scale;
        r.push_back (juce::Rectangle<int> (juce::roundToInt (x), 0, juce::roundToInt (x + w) - juce::roundToInt (x), getHeight()));
        x += w;
    }
    return r;
}

int PartSelector::idealWidth() const
{
    juce::Font f (juce::FontOptions (12.0f));
    int sum = 0;
    for (int p : Arrange::menuOrder()) sum += juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, Arrange::name (p))) + 18;
    return sum;
}

int PartSelector::segmentAt (juce::Point<int> pt) const
{
    const auto r = segments();
    for (size_t i = 0; i < r.size(); ++i) if (r[i].contains (pt)) return (int) i;
    return -1;
}

void PartSelector::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (Palette::cell);
    g.fillRoundedRectangle (bounds, 6.0f);
    const auto& order = Arrange::menuOrder();
    const auto r = segments();
    g.setFont (juce::FontOptions (12.0f));
    for (size_t i = 0; i < r.size(); ++i)
    {
        const bool on = order[i] == part;
        auto box = r[i].toFloat().reduced (2.0f);
        if (on)
        {
            g.setColour (Palette::accent);
            g.fillRoundedRectangle (box, 5.0f);
        }
        else if ((int) i == hover)
        {
            g.setColour (Palette::line);
            g.fillRoundedRectangle (box, 5.0f);
        }
        // "Tema entero" se separa un poco: no es una parte, es el tema completo.
        if (order[i] == Arrange::Song && i > 0 && ! on)
        {
            g.setColour (Palette::line);
            g.drawVerticalLine (r[i].getX(), 6.0f, (float) getHeight() - 6.0f);
        }
        g.setColour (on ? Palette::bg : Palette::text);
        g.drawText (Arrange::name (order[i]), r[i], juce::Justification::centred, false);
    }
}

void PartSelector::mouseDown (const juce::MouseEvent& e)
{
    const int i = segmentAt (e.getPosition());
    if (i < 0) return;
    const int p = Arrange::menuOrder()[(size_t) i];
    if (p == part) return;
    part = p;
    repaint();
    if (onChange) onChange (part);
}

void PartSelector::mouseMove (const juce::MouseEvent& e)
{
    const int i = segmentAt (e.getPosition());
    if (i != hover) { hover = i; repaint(); }
}

juce::String PartSelector::getTooltip()
{
    const int i = hover >= 0 ? hover : -1;
    if (i < 0) return U ("Parte de la canción que se genera. Lo que eliges a mano y las pistas fijadas se respetan.");
    return Arrange::help (Arrange::menuOrder()[(size_t) i]);
}

// ============================================================================= Ver de fondo

void TrackView::paintGhosts (juce::Graphics& g, const Variation& v, const Geo& geo, const std::vector<int>& rowList)
{
    if (ghosts.empty() || rowList.empty()) return;
    const auto& area = geo.area;
    const bool hereMelodic = type != Instrument::Drums;
    const float stripH = juce::jmin (14.0f, (float) area.getHeight() / 4.0f);
    for (auto& gh : ghosts)
    {
        const Track* t = v.find (gh.type);
        if (t == nullptr) continue;
        const int onlyPitch = gh.type == Instrument::Drums && gh.piece >= 0 ? DrumMap::all()[(size_t) gh.piece].note : -1;
        const auto colour = Palette::colourFor (gh.type, gh.piece);
        for (auto& n : t->notes)
        {
            if (onlyPitch >= 0 && n.pitch != onlyPitch) continue;
            float y = 0.0f, h = 0.0f;
            auto it = std::find (rowList.begin(), rowList.end(), n.pitch);
            if (hereMelodic && gh.type != Instrument::Drums && it == rowList.end())
            {
                // Fuera del rango a la vista: la misma nota en la octava que cabe.
                for (size_t r = 0; r < rowList.size(); ++r)
                    if ((rowList[r] - n.pitch) % 12 == 0) { it = rowList.begin() + (long) r; break; }
            }
            const bool sameKind = hereMelodic == (gh.type != Instrument::Drums);
            if (sameKind && it != rowList.end())
            {
                y = geo.y0 + (float) std::distance (rowList.begin(), it) * geo.rowH + 1.0f;
                h = geo.rowH - 3.0f;
            }
            else
            {
                // Otra clase de pista (batería detrás de un bajo...): golpes en una franja abajo.
                y = (float) area.getBottom() - stripH;
                h = stripH - 2.0f;
            }
            juce::Rectangle<float> rect ((float) (geo.x0 + n.step * geo.colW + 1), y, juce::jmax (3.0f, (float) (n.length * geo.colW - 2)), h);
            if (! rect.intersects (area.toFloat())) continue;
            g.setColour (colour.withAlpha (0.16f));
            g.fillRoundedRectangle (rect, 2.0f);
            g.setColour (colour.withAlpha (0.45f));
            g.drawRoundedRectangle (rect, 2.0f, 1.0f);
        }
    }
}

void GhostChips::setCurrent (Instrument t, int piece)
{
    if (t == curType && piece == curPiece) return;
    curType = t;
    curPiece = piece;
    refresh();
}

void GhostChips::refresh()
{
    chips.clear();
    auto& s = proc.settings;
    for (auto& info : allInstruments())
    {
        if (info.type == Instrument::Drums)
        {
            for (int i = 0; i < DrumMap::kNumPieces; ++i)
            {
                if (! s.pieces[(size_t) i].enabled) continue;
                if (curType == Instrument::Drums && (curPiece < 0 || curPiece == i)) continue;   // ya se ve
                chips.push_back ({ Instrument::Drums, i, DrumMap::all()[(size_t) i].label, {} });
            }
        }
        else if (s.instruments[(size_t) info.type].enabled && info.type != curType)
            chips.push_back ({ info.type, -1, info.label, {} });
    }
    layout();
    repaint();
}

std::vector<TrackView::Ghost> GhostChips::selected() const
{
    std::vector<TrackView::Ghost> r;
    for (auto& c : chips) if (on.count (key (c.type, c.piece)) > 0) r.push_back ({ c.type, c.piece });
    return r;
}

void GhostChips::layout()
{
    juce::Font f (juce::FontOptions (12.0f));
    float x = 96.0f;
    for (auto& c : chips)
    {
        const float w = juce::GlyphArrangement::getStringWidth (f, c.label) + (on.count (key (c.type, c.piece)) ? 30.0f : 22.0f);
        c.box = { x, 3.0f, w, (float) getHeight() - 6.0f };
        x += w + 6.0f;
    }
}

void GhostChips::paint (juce::Graphics& g)
{
    layout();
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText (U ("Ver de fondo"), juce::Rectangle<int> (4, 0, 90, getHeight()), juce::Justification::centredLeft);
    float lastRight = 96.0f;
    for (auto& c : chips)
    {
        if (c.box.getRight() > (float) getWidth()) break;
        const bool active = on.count (key (c.type, c.piece)) > 0;
        const auto colour = Palette::colourFor (c.type, c.piece);
        g.setColour (active ? colour.withAlpha (0.18f) : Palette::cell);
        g.fillRoundedRectangle (c.box, c.box.getHeight() / 2.0f);
        g.setColour (active ? colour : Palette::line);
        g.drawRoundedRectangle (c.box.reduced (0.5f), c.box.getHeight() / 2.0f, 1.0f);
        g.setColour (active ? colour : Palette::dim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (c.label + (active ? U (" ✓") : juce::String()), c.box, juce::Justification::centred);
        lastRight = c.box.getRight();
    }
    if (chips.empty())
    {
        g.setColour (Palette::faint);
        g.drawText (U ("activa otra pista para verla detrás de esta"), juce::Rectangle<int> (100, 0, getWidth() - 100, getHeight()), juce::Justification::centredLeft);
    }
    else if (! on.empty() && lastRight + 20.0f < (float) getWidth())
    {
        g.setColour (Palette::faint);
        g.drawText (U ("en transparente detrás; solo para mirar, no se editan"),
                    juce::Rectangle<float> (lastRight + 14.0f, 0.0f, (float) getWidth() - lastRight - 14.0f, (float) getHeight()).toNearestInt(),
                    juce::Justification::centredLeft, true);
    }
}

void GhostChips::mouseDown (const juce::MouseEvent& e)
{
    for (auto& c : chips)
        if (c.box.contains (e.position))
        {
            const int k = key (c.type, c.piece);
            if (on.count (k) > 0) on.erase (k); else on.insert (k);
            repaint();
            if (onChange) onChange();
            return;
        }
}
