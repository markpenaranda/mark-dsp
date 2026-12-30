#include "Widgets.h"
#include "Gear.h"
#include <BinaryData.h>

using namespace juce;

const Theme& themeFor (int rig)
{
    static const Theme ember  { Colour (0xffbfd0c8), Colour (0xfff2f0e6), Colour (0xff8fa79d), Colour (0xff1d3835), Colour (0xff5b736d), Colour (0xffc43f27), Colour (0xff1f3f3b), Colour (0xfff2f0e6), Colour (0xffdcdfd2), 0, mdsp::Ember };
    static const Theme girder { Colour (0xff14171b), Colour (0xff22272d), Colour (0xff3a424b), Colour (0xffdfe5ea), Colour (0xff93a0ac), Colour (0xfff0bd2c), Colour (0xff39424c), Colour (0xfff0bd2c), Colour (0xff181c21), 12, mdsp::Girder };
    static const Theme fathom { Colour (0xff0c2331), Colour (0xff163a4f), Colour (0xff3d6478), Colour (0xfff0ebdd), Colour (0xffa3bcc4), Colour (0xffff7a55), Colour (0xffe9e0ca), Colour (0xff14384c), Colour (0xff0f2c3d), 0, mdsp::Fathom };
    return rig == mdsp::Girder ? girder : rig == mdsp::Fathom ? fathom : ember;
}

static Typeface::Ptr face (Face f)
{
    static const std::array<Typeface::Ptr, 4> faces {
        Typeface::createSystemTypefaceFor (BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize),
        Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize),
        Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize),
        Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize) };
    return faces[(size_t) f];
}

Font uiFont (Face f, float height) { return Font (FontOptions (face (f)).withHeight (height)); }

//==============================================================================
Look::Look() : current (&themeFor (0)) { setTheme (*current); }
const Theme& Look::of (const Component& c)
{
    if (auto* l = dynamic_cast<Look*> (&c.getLookAndFeel())) return l->theme();
    return themeFor (0);
}

Typeface::Ptr Look::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName()) return face (f.isBold() ? Face::bodyBold : Face::body);
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void Look::getIdealPopupMenuItemSize (const String& text, bool separator, int standardHeight, int& w, int& h)
{
    LookAndFeel_V4::getIdealPopupMenuItemSize (text, separator, standardHeight, w, h);
    if (Layout::touch && ! separator) h = jmax (h, 40);
}

void Look::setTheme (const Theme& t)
{
    current = &t;
    setColourScheme ({ t.panel, t.well, t.panel, t.edge, t.ink, t.accent, t.pointer, t.accent, t.ink });
    setColour (PopupMenu::backgroundColourId, t.panel);
    setColour (PopupMenu::textColourId, t.ink);
    setColour (PopupMenu::headerTextColourId, t.faint);
    setColour (PopupMenu::highlightedBackgroundColourId, t.ink);
    setColour (PopupMenu::highlightedTextColourId, t.panel);
    setColour (TextButton::textColourOffId, t.ink);
    setColour (TooltipWindow::backgroundColourId, t.ink);
    setColour (TooltipWindow::textColourId, t.panel);
    setColour (Label::textColourId, t.ink);
    setColour (TextEditor::textColourId, t.ink);
    setColour (TextEditor::backgroundColourId, t.well);
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto& t = *current;
    const auto area = Rectangle<int> (x, y, w, h).toFloat();
    const float size = jmin (area.getWidth(), area.getHeight()), r = size * 0.5f - 7;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    const bool hot = s.isMouseOverOrDragging() && s.isEnabled();

    if (const auto* tint = s.getProperties().getVarPointer ("hardware"))
    {
        const auto col = Colour::fromString (tint->toString());
        for (int i = 0; i <= 10; ++i)
        {
            const float a = start + (float) i * 0.1f * (end - start), len = i % 5 == 0 ? 5.5f : 3.5f;
            g.setColour (col.withAlpha ((float) i * 0.1f <= pos + 0.001f ? 0.95f : 0.38f));
            g.drawLine (Line<float> (c.getPointOnCircumference (r + 1.5f, a), c.getPointOnCircumference (r + 1.5f + len, a)), 1.7f);
        }
        gear::drawKnob (g, t.rig, c, r - 3, angle, hot);
        return;
    }

    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (float) i * 0.1f * (end - start);
        const bool lit = (float) i * 0.1f <= pos + 0.001f;
        g.setColour (lit ? t.accent : t.edge);
        const float len = i % 5 == 0 ? 5.0f : 3.0f;
        g.drawLine (Line<float> (c.getPointOnCircumference (r + 2, a), c.getPointOnCircumference (r + 2 + len, a)), 1.6f);
    }

    const float body = r - 2;
    Path p;
    if (t.knobSides > 0) p.addPolygon (c, t.knobSides, body, angle);
    else p.addEllipse (Rectangle<float> (body * 2, body * 2).withCentre (c));
    g.setColour (hot ? t.knob.brighter (0.18f) : t.knob);
    g.fillPath (p);
    if (t.knobSides > 0) { g.setColour (t.edge.brighter (0.25f)); g.strokePath (p, PathStrokeType (1.2f)); }
    else { g.setColour (t.pointer.withAlpha (0.16f)); g.drawEllipse (Rectangle<float> (body * 1.3f, body * 1.3f).withCentre (c), 1.2f); }
    g.setColour (t.pointer);
    g.drawLine (Line<float> (c.getPointOnCircumference (body * 0.35f, angle), c.getPointOnCircumference (body * 0.92f, angle)), jmax (2.2f, body * 0.11f));
}

void Look::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle style, Slider& s)
{
    const auto& t = *current;
    const auto area = Rectangle<int> (x, y, w, h).toFloat();
    const bool hot = s.isMouseOverOrDragging();
    if (style == Slider::LinearVertical)
    {
        const float cx = area.getCentreX(), zero = area.getY() + area.getHeight() * (float) (1 - s.valueToProportionOfLength (jlimit (s.getMinimum(), s.getMaximum(), 0.0)));
        g.setColour (t.rig == mdsp::Girder ? t.edge.brighter (0.5f) : t.edge);
        g.fillRect (Rectangle<float> (3, area.getHeight()).withCentre (area.getCentre()));
        g.fillRect (Rectangle<float> (14, 1.4f).withCentre ({ cx, zero }));
        g.setColour (t.accent);
        g.fillRect (Rectangle<float>::leftTopRightBottom (cx - 1.5f, jmin (pos, zero), cx + 1.5f, jmax (pos, zero)));
        const auto body = t.rig == mdsp::Girder ? t.knob.brighter (0.45f) : t.knob;
        g.setColour (hot ? body.brighter (0.18f) : body);
        const auto cap = Rectangle<float> (22, 11).withCentre ({ cx, pos });
        g.fillRoundedRectangle (cap, t.knobSides > 0 ? 1.0f : 4.0f);
        g.setColour (t.pointer);
        g.fillRect (Rectangle<float> (14, 1.8f).withCentre (cap.getCentre()));
        return;
    }
    const float cy = area.getCentreY();
    g.setColour (t.edge);
    g.fillRect (area.getX(), cy - 1.5f, area.getWidth(), 3.0f);
    g.setColour (t.accent);
    g.fillRect (area.getX(), cy - 1.5f, pos - area.getX(), 3.0f);
    g.setColour (hot ? t.knob.brighter (0.18f) : t.knob);
    g.fillRoundedRectangle (Rectangle<float> (9, 18).withCentre ({ pos, cy }), t.knobSides > 0 ? 1.0f : 4.0f);
}

void Look::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto& t = *current;
    const auto r = b.getLocalBounds().toFloat().reduced (0.75f);
    const float corner = t.knobSides > 0 ? 2.0f : 6.0f;
    g.setColour (down || b.getToggleState() ? t.ink : over ? t.well.interpolatedWith (t.ink, 0.12f) : t.well);
    g.fillRoundedRectangle (r, corner);
    g.setColour (b.hasKeyboardFocus (true) ? t.accent : t.edge);
    g.drawRoundedRectangle (r, corner, b.hasKeyboardFocus (true) ? 2.0f : 1.2f);
}

void Look::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    g.setColour (down || b.getToggleState() ? current->panel : current->ink);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred);
}

//==============================================================================
Control::Control (RangedAudioParameter& param, const String& text, Slider::SliderStyle style) : label (text)
{
    pot.touched = [this] { repaint(); };
    pot.setSliderStyle (style);
    pot.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    pot.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    pot.setTitle (param.getName (64));
    addAndMakeVisible (pot);
    link = std::make_unique<SliderParameterAttachment> (param, pot);
    pot.setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    pot.onValueChange = [this] { repaint(); };
}

void Control::makeHardware (Colour c)
{
    ink = c;
    pot.getProperties().set ("hardware", c.toString());
}

void Control::resized()
{
    auto r = getLocalBounds();
    if (pot.getSliderStyle() == Slider::LinearHorizontal) { pot.setBounds (r.withTrimmedLeft (70)); return; }
    r.removeFromBottom (18);
    pot.setBounds (r);
}

void Control::parentHierarchyChanged()
{
    // A finger covers the label, so the value also appears in a bubble above it.
    if (Layout::touch) if (auto* editor = findParentComponentOfClass<AudioProcessorEditor>()) pot.setPopupDisplayEnabled (true, false, editor);
}

void Control::paint (Graphics& g)
{
    const auto& t = Look::of (*this);
    const bool live = pot.isMouseOverOrDragging();
    g.setColour (ink ? *ink : live ? t.accent.interpolatedWith (t.ink, t.knobSides > 0 ? 0.0f : 0.25f) : t.ink);
    g.setFont (uiFont (live ? Face::narrowBold : Face::narrow, 15.5f));
    auto r = getLocalBounds();
    const auto text = live ? pot.getTextFromValue (pot.getValue()) : label;
    if (pot.getSliderStyle() == Slider::LinearHorizontal) g.drawText (text, r.removeFromLeft (66), Justification::centredRight, false);
    else g.drawText (text, r.removeFromBottom (18), Justification::centred, false);
}

//==============================================================================
Lamp::Lamp (RangedAudioParameter& param, const String& name, bool showText) : Button (name), text (showText)
{
    setClickingTogglesState (true);
    setTitle (param.getName (64));
    link = std::make_unique<ButtonParameterAttachment> (param, *this);
}

void Lamp::paintButton (Graphics& g, bool over, bool)
{
    const auto& t = Look::of (*this);
    auto r = getLocalBounds().toFloat();
    const auto lamp = r.removeFromLeft (r.getHeight()).withSizeKeepingCentre (14, 14);
    const bool on = getToggleState();
    g.setColour (on ? t.accent : t.well);
    if (t.knobSides > 0) g.fillRect (lamp); else g.fillEllipse (lamp);
    g.setColour (over || hasKeyboardFocus (false) ? t.ink : on ? t.accent.darker (0.3f) : t.faint);
    if (t.knobSides > 0) g.drawRect (lamp, 1.5f); else g.drawEllipse (lamp, 1.5f);
    if (! text) return;
    g.setColour (on ? t.ink : t.faint);
    g.setFont (uiFont (Face::narrowBold, 16));
    g.drawText (getButtonText(), r.withTrimmedLeft (3), Justification::centredLeft, false);
}

//==============================================================================
Picker::Picker (RangedAudioParameter& param, StringArray names, StringArray notes, bool isVertical)
    : vertical (isVertical), link (param, [this] (float v) { for (int i = 0; i < options.size(); ++i) options[i]->setToggleState (i == roundToInt (v), dontSendNotification); })
{
    for (int i = 0; i < names.size(); ++i)
    {
        auto* o = options.add (new Option (names[i], notes[i]));
        o->onClick = [this, i] { link.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (o);
    }
    link.sendInitialUpdate();
}

void Picker::resized()
{
    auto r = getLocalBounds();
    const int n = options.size(), step = (vertical ? r.getHeight() : r.getWidth()) / n;
    for (auto* o : options) o->setBounds ((vertical ? r.removeFromTop (step) : r.removeFromLeft (step)).reduced (vertical ? 0 : 2, vertical ? 3 : 0));
}

void Picker::Option::paintButton (Graphics& g, bool over, bool)
{
    const auto& t = Look::of (*this);
    auto r = getLocalBounds().toFloat().reduced (0.75f);
    const bool on = getToggleState();
    const float corner = t.knobSides > 0 ? 2.0f : 6.0f;
    g.setColour (on ? t.ink : over ? t.well.interpolatedWith (t.ink, 0.12f) : t.well);
    g.fillRoundedRectangle (r, corner);
    if (hasKeyboardFocus (false)) { g.setColour (t.accent); g.drawRoundedRectangle (r, corner, 2); }
    g.setColour (on ? t.panel : t.ink);
    if (note.isEmpty())
    {
        g.setFont (uiFont (Face::narrowBold, 14.5f));
        g.drawText (getButtonText(), r, Justification::centred, false);
        return;
    }
    r = r.reduced (12, 0);
    g.setFont (uiFont (Face::narrowBold, 22));
    g.drawText (getButtonText(), r, Justification::centredLeft, false);
    g.setColour ((on ? t.panel : t.faint).withMultipliedAlpha (on ? 0.8f : 1.0f));
    g.setFont (uiFont (Face::narrow, 14.5f));
    g.drawText (note, r, Justification::centredRight, false);
}

//==============================================================================
MicPad::MicPad (Processor& p, int rig)
{
    setTooltip ("Drag A and B. Left is the centre of the speaker, right is its edge. Up moves the mic back.");
    const int params[4] = { mdsp::MicAPos, mdsp::MicADist, mdsp::MicBPos, mdsp::MicBDist };
    for (int i = 0; i < 4; ++i)
    {
        links.push_back (std::make_unique<ParameterAttachment> (p.rigParameter (rig, params[i]), [this, i] (float v) { value[i] = v * 0.1f; repaint(); }));
        links.back()->sendInitialUpdate();
    }
}

Rectangle<float> MicPad::field() const { return getLocalBounds().toFloat().reduced (16, 14).withTrimmedBottom (26); }
Point<float> MicPad::spot (int m) const { const auto f = field(); return { f.getX() + value[m * 2] * f.getWidth(), f.getBottom() - value[m * 2 + 1] * f.getHeight() }; }

void MicPad::paint (Graphics& g)
{
    const auto& t = Look::of (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.75f);
    Path clip; clip.addRoundedRectangle (r, t.knobSides > 0 ? 2.0f : 6.0f);
    g.setColour (t.well);
    g.fillPath (clip);
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);
        // Half a speaker seen from above: dust cap at the left, cone sloping up to the rim.
        const auto f = field();
        const float base = r.getBottom() - 6, top = f.getBottom() + 12;
        Path cone;
        cone.startNewSubPath (r.getX(), base);
        cone.lineTo (f.getX() + f.getWidth() * 0.16f, base);
        cone.quadraticTo (f.getX() + f.getWidth() * 0.6f, base - 4, f.getRight(), top);
        cone.lineTo (r.getRight(), top);
        g.setColour (t.ink);
        g.strokePath (cone, PathStrokeType (2.4f));
        Path cap;
        cap.addCentredArc (f.getX(), base, f.getWidth() * 0.15f, 13, 0, 0, MathConstants<float>::halfPi, true);
        g.setColour (t.faint);
        g.strokePath (cap, PathStrokeType (2.0f));
        g.setColour (t.edge.withAlpha (0.6f));
        for (int i = 1; i < 4; ++i) g.fillRect (f.getX(), f.getY() + f.getHeight() * (float) i * 0.25f, f.getWidth(), 1.0f);
    }
    g.setFont (uiFont (Face::narrow, 13.5f));
    g.setColour (t.faint);
    g.drawText ("Far", r.reduced (8, 4), Justification::topRight, false);
    g.drawText ("Edge", r.reduced (8, 3), Justification::bottomRight, false);
    for (int m = 1; m >= 0; --m)
    {
        const auto c = spot (m);
        g.setColour (m == 0 ? t.accent : t.knob.interpolatedWith (t.ink, t.knobSides > 0 ? 0.35f : 0.0f));
        const auto dot = Rectangle<float> (24, 24).withCentre (c);
        g.fillEllipse (dot);
        if (held == m) { g.setColour (t.ink); g.drawEllipse (dot.expanded (3), 1.5f); }
        g.setColour (m == 0 ? (t.rig == mdsp::Ember ? Colours::white : t.ground) : t.rig == mdsp::Fathom ? t.ground : Colours::white);
        g.setFont (uiFont (Face::narrowBold, 16));
        g.drawText (m == 0 ? "A" : "B", dot, Justification::centred, false);
    }
}

void MicPad::mouseDown (const MouseEvent& e)
{
    held = spot (0).getDistanceFrom (e.position) <= spot (1).getDistanceFrom (e.position) ? 0 : 1;
    links[(size_t) held * 2]->beginGesture();
    links[(size_t) held * 2 + 1]->beginGesture();
    mouseDrag (e);
}
void MicPad::mouseDrag (const MouseEvent& e)
{
    if (held < 0) return;
    const auto f = field();
    links[(size_t) held * 2]->setValueAsPartOfGesture (10 * jlimit (0.0f, 1.0f, (e.position.x - f.getX()) / f.getWidth()));
    links[(size_t) held * 2 + 1]->setValueAsPartOfGesture (10 * jlimit (0.0f, 1.0f, (f.getBottom() - e.position.y) / f.getHeight()));
}
void MicPad::mouseUp (const MouseEvent&)
{
    if (held < 0) return;
    links[(size_t) held * 2]->endGesture();
    links[(size_t) held * 2 + 1]->endGesture();
    held = -1;
    repaint();
}

PopupMenu::Options menuFor (Component& target)
{
    auto o = PopupMenu::Options().withTargetComponent (target);
    return Layout::touch ? o.withParentComponent (target.getTopLevelComponent()) : o;
}

//==============================================================================
Chooser::Chooser (RangedAudioParameter& param, StringArray n)
    : names (std::move (n)), link (param, [this] (float v) { current = jlimit (0, names.size() - 1, roundToInt (v)); setButtonText (names[current]); })
{
    setTitle (param.getName (64));
    onClick = [this]
    {
        PopupMenu menu;
        for (int i = 0; i < names.size(); ++i) menu.addItem (i + 1, names[i], true, i == current);
        menu.showMenuAsync (menuFor (*this), [safe = SafePointer<Chooser> (this)] (int id) { if (safe != nullptr && id > 0) safe->link.setValueAsCompleteGesture ((float) (id - 1)); });
    };
    link.sendInitialUpdate();
}

/** On Android the picker hands over a document, not a path, so it is copied into the app's own folder. */
static File pickedFile (const FileChooser& fc)
{
   #if JUCE_ANDROID
    const auto url = fc.getURLResult();
    if (url.isEmpty()) return {};
    const auto document = AndroidDocument::fromDocument (url);
    const auto in = document.createInputStream();
    if (in == nullptr) return {};
    const auto folder = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Mark DSP").getChildFile ("Impulse responses");
    auto name = File::createLegalFileName (document.getInfo().getName());
    if (name.isEmpty()) name = "Impulse response.wav";
    const auto file = folder.getChildFile (name);
    TemporaryFile fresh (file);
    if (folder.createDirectory().failed()) return {};
    {
        FileOutputStream out (fresh.getFile());
        if (! out.openedOk() || out.writeFromInputStream (*in, 64 << 20) <= 0) return {};
    }
    return fresh.overwriteTargetFileWithTemporary() ? file : File();
   #else
    return fc.getResult();
   #endif
}

IrPicker::IrPicker (Processor& p, int r, std::function<void (String)> report) : proc (p), rig (r), say (std::move (report))
{
    load.setTooltip ("Use your own speaker impulse response (WAV or AIFF) in place of the built-in cabinet.");
    addAndMakeVisible (load);
    addChildComponent (clear);
    clear.onClick = [this] { proc.clearIr (rig); refresh(); };
    load.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Choose a speaker impulse response", proc.irFile (rig), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto file = pickedFile (fc);
            if (file == File()) return;
            if (const auto error = proc.loadIr (rig, file); error.isNotEmpty()) say (error);
            refresh();
        });
    };
}

void IrPicker::refresh()
{
    const auto file = proc.irFile (rig);
    if (file == shown) return;
    shown = file;
    load.setButtonText (loaded() ? file.getFileNameWithoutExtension() : "Load IR...");
    clear.setVisible (loaded());
    if (onChange) onChange();
}

void IrPicker::resized()
{
    auto r = getLocalBounds();
    load.setBounds (r.removeFromRight (150));
    r.removeFromRight (6);
    clear.setBounds (r.removeFromRight (76));
}

//==============================================================================
void Meter::push (float peak)
{
    const float db = jlimit (-60.0f, 0.0f, mdsp::gainToDb (peak));
    level = jmax (db, level - 1.6f);
    if (db >= hold || ++age > 36) { hold = jmax (db, hold - 1.0f); if (db >= hold) age = 0; }
    repaint();
}

void Meter::paint (Graphics& g)
{
    const auto& t = Look::of (*this);
    const auto r = getLocalBounds().toFloat();
    const auto at = [&r] (float db) { return r.getWidth() * (db + 60) / 60; };
    g.setColour (t.well);
    g.fillRect (r);
    g.setColour (level > -3 ? Colour (0xffd8402a) : t.knobSides > 0 ? t.accent : t.ink);
    g.fillRect (r.withWidth (at (level)));
    g.setColour (t.ink);
    if (hold > -59) g.fillRect (at (hold) - 1, r.getY(), 2.0f, r.getHeight());
    g.setColour (t.faint);
    for (float db : { -36.0f, -18.0f, -6.0f }) g.fillRect (at (db), r.getBottom() - 4, 1.0f, 4.0f);
}
