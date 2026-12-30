#include "PluginEditor.h"
#include <BinaryData.h>

static const juce::Colour pink (0xffff2bb0), dark (0xff0d0a14), grey (0xff2a2638);
static const juce::Colour colours[8] { juce::Colour (0xffd8d8e0), juce::Colour (0xffffd21f), juce::Colour (0xffff2bb0), juce::Colour (0xff25a8ff),
    juce::Colour (0xff4cea3a), juce::Colour (0xffb04dff), juce::Colour (0xff20e0d0), juce::Colour (0xffff8a2b) };
static const juce::Rectangle<float> graph (70, 322, 1190, 259);
static const char* effectIds[] { "thr","ratio","att","rel","essThr","essAmt","drive","satMix","excite","width","input","output","mix" };
static const char* effectNames[] { "Threshold","Ratio","Attack","Release","DeEss Thr","DeEss Amt","Drive","Sat Mix","Exciter","Width","Input","Output","Mix" };
static float xOf (float hz) { return graph.getX() + graph.getWidth() * std::log10 (hz / 20.0f) / 3.0f; }
static float yOf (float db) { return graph.getCentreY() - juce::jlimit (-12.0f, 12.0f, db) * graph.getHeight() / 24.0f; }

Neon::Neon()
{
    setColour (juce::ComboBox::backgroundColourId, dark);
    setColour (juce::ComboBox::outlineColourId, grey);
    setColour (juce::PopupMenu::backgroundColourId, dark);
    setColour (juce::TextButton::buttonColourId, dark);
    setColour (juce::TextButton::buttonOnColourId, pink.darker (0.3f));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}
void Neon::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const float size = (float) juce::jmin (w, h) - 6.0f, rad = size / 2, angle = a0 + pos * (a1 - a0);
    const juce::Point<float> c ((float) x + (float) w / 2, (float) y + (float) h / 2);
    g.setColour (grey); g.fillEllipse (c.x - rad + 4, c.y - rad + 4, size - 8, size - 8);
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, rad, rad, 0, a0, angle, true);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (arc, juce::PathStrokeType (3));
    g.setColour (juce::Colours::white);
    g.drawLine ({ c, c.getPointOnCircumference (rad - 6, angle) }, 2.5f);
}

Canvas::Canvas (Processor& p) : proc (p)
{
    setLookAndFeel (&neon);
    background = juce::ImageCache::getFromMemory (BinaryData::ui_jpg, BinaryData::ui_jpgSize);
    auto knob = [this] (const juce::String& id, juce::Rectangle<int> r, juce::Colour colour)
    {
        auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 16);
        s->setColour (juce::Slider::rotarySliderFillColourId, colour);
        s->setBounds (r);
        addAndMakeVisible (s);
        knobLinks.add (new SliderLink (proc.state, id, *s));
        s->onDragStart = [this] { proc.undo.beginNewTransaction(); };
        return s;
    };
    auto button = [this] (const juce::String& name, juce::Rectangle<int> r, std::function<void()> click)
    {
        auto* b = buttons.add (new juce::TextButton (name));
        b->setBounds (r); b->onClick = std::move (click);
        addAndMakeVisible (b);
        return b;
    };
    auto link = [this] (juce::TextButton* b, const char* id)
    { b->setClickingTogglesState (true); buttonLinks.add (new ButtonLink (proc.state, id, *b)); };

    for (int b = 0; b < numBands; ++b)
    {
        const int x = 22 + b * 156;
        bandOn[b].setButtonText (juce::String (b + 1));
        bandOn[b].setClickingTogglesState (true);
        bandOn[b].setColour (juce::TextButton::buttonOnColourId, colours[b].darker (0.4f));
        bandOn[b].setBounds (x + 4, 626, 34, 26);
        addAndMakeVisible (bandOn[b]);
        buttonLinks.add (new ButtonLink (proc.state, bid (b, "on"), bandOn[b]));
        typeBox[b].addItemList (types, 1);
        typeBox[b].setBounds (x + 42, 626, 108, 26);
        slopeBox[b].addItemList ({ "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1);
        slopeBox[b].setBounds (x + 26, 757, 102, 24);
        addAndMakeVisible (typeBox[b]); addAndMakeVisible (slopeBox[b]);
        typeLink[b] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, bid (b, "type"), typeBox[b]);
        slopeLink[b] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, bid (b, "slope"), slopeBox[b]);
        const char* ids[] { "freq", "gain", "q" };
        for (int k = 0; k < 3; ++k) knob (bid (b, ids[k]), { x + 2 + k * 50, 668, 50, 76 }, colours[b]);
    }
    knob ("output", { 55, 808, 72, 84 }, pink);
    knob ("mix", { 213, 808, 72, 84 }, pink);
    for (int i = 0; i < 13; ++i)
    {
        effectKnob[i] = knob (effectIds[i], { 70 + (i % 7) * 170, 370 + (i / 7) * 150, 110, 110 }, pink);
        effectKnob[i]->setVisible (false);
    }
    const char* onIds[] { "compOn", "essOn", "satOn", "excOn" };
    const char* onNames[] { "Compresor", "De-Esser", "Saturacion", "Exciter" };
    for (int i = 0; i < 4; ++i)
    {
        effectToggle[i] = button (onNames[i], { 80 + i * 170, 650, 150, 36 }, nullptr);
        link (effectToggle[i], onIds[i]);
        effectToggle[i]->setVisible (false);
    }

    msBox.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    msBox.setBounds (448, 279, 113, 31);
    addAndMakeVisible (msBox);
    msLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "msMode", msBox);
    link (button ("Auto Gain", { 585, 279, 125, 31 }, nullptr), "autoGain");
    auto* pre = button ("Post", { 878, 280, 105, 31 }, nullptr);
    pre->onClick = [this, pre] { scopeChoice = 1 - scopeChoice; pre->setButtonText (scopeChoice ? "Post" : "Pre"); };
    other = proc.state.copyState();
    button ("A/B", { 1005, 279, 47, 32 }, [this] { auto now = proc.state.copyState(); proc.state.replaceState (other.createCopy()); other = now; });
    button ("Copy", { 1063, 279, 52, 32 }, [this] { other = proc.state.copyState(); });
    button ("Undo", { 1138, 279, 48, 32 }, [this] { proc.undo.undo(); });
    button ("Redo", { 1188, 279, 48, 32 }, [this] { proc.undo.redo(); });
    auto* solo = button ("Solo", { 1260, 824, 75, 38 }, nullptr);
    solo->setClickingTogglesState (true);
    solo->onClick = [this, solo] { proc.solo = solo->getToggleState() ? selected : -1; };
    link (button ("Bypass", { 1348, 824, 88, 38 }, nullptr), "bypass");
    link (button ("Limitador", { 1455, 824, 116, 38 }, nullptr), "limOn");
    button ("Artistas", { 625, 12, 123, 44 }, [this] { showEffects (false); });
    button ("Presets", { 756, 12, 112, 44 }, [this] { presets(); });
    button ("EQ", { 876, 12, 87, 44 }, [this] { showEffects (false); });
    button ("Dinamica", { 971, 12, 121, 44 }, [this] { showEffects (true); });
    button ("Saturacion", { 1100, 12, 133, 44 }, [this] { showEffects (true); });
    artistBox.addItemList (artists, 1);
    artistBox.setTextWhenNothingSelected ("Todos los artistas...");
    artistBox.setBounds (1318, 87, 260, 36);
    artistBox.onChange = [this] { if (artistBox.getSelectedItemIndex() >= 0) choose (artistBox.getSelectedItemIndex()); };
    addAndMakeVisible (artistBox);
    setSize (1600, 900);
    startTimerHz (30);
}
Canvas::~Canvas() { proc.solo = -1; setLookAndFeel (nullptr); }

void Canvas::choose (int a) { proc.applyArtist (a); artistBox.setSelectedItemIndex (a, juce::dontSendNotification); repaint(); }
void Canvas::showEffects (bool show)
{
    effects = show;
    for (auto* s : effectKnob) s->setVisible (show);
    for (int i = 0; i < 4; ++i) effectToggle[i]->setVisible (show);
    for (int i = 0; i < numBands * 3; ++i) knobs[i]->setVisible (! show);
    for (int b = 0; b < numBands; ++b) { bandOn[b].setVisible (! show); typeBox[b].setVisible (! show); slopeBox[b].setVisible (! show); }
    repaint();
}
void Canvas::presets()
{
    juce::PopupMenu m;
    m.addItem (1, "Guardar preset..."); m.addItem (2, "Cargar preset..."); m.addItem (3, "Reset");
    juce::Component::SafePointer<Canvas> safe (this);
    m.showMenuAsync ({}, [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r < 3) { safe->file (r == 1); return; }
        safe->proc.undo.beginNewTransaction();
        for (auto* p : safe->proc.getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    });
}
void Canvas::file (bool save)
{
    chooser = std::make_unique<juce::FileChooser> (save ? "Guardar preset" : "Cargar preset", juce::File(), "*.rskeq");
    const int flags = juce::FileBrowserComponent::canSelectFiles
        | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
    juce::Component::SafePointer<Canvas> safe (this);
    chooser->launchAsync (flags, [safe, save] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (safe == nullptr || f == juce::File()) return;
        if (save) { if (auto xml = safe->proc.state.copyState().createXml()) xml->writeTo (f.withFileExtension ("rskeq")); }
        else if (auto xml = juce::parseXML (f))
            if (xml->hasTagName ("STATE")) safe->proc.state.replaceState (juce::ValueTree::fromXml (*xml));
    });
}

juce::Point<float> Canvas::node (int b) const
{
    const int type = juce::roundToInt (proc.get (bid (b, "type")));
    const bool hasGain = type == lowShelf || type == highShelf || type == bell;
    return { xOf (proc.get (bid (b, "freq"))), yOf (hasGain ? proc.get (bid (b, "gain")) : 0.0f) };
}
int Canvas::nodeAt (juce::Point<float> pt) const
{
    for (int b = 0; b < numBands; ++b)
        if (proc.get (bid (b, "on")) > 0.5f && node (b).getDistanceFrom (pt) < 16) return b;
    return -1;
}
void Canvas::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.position;
    if (pt.y > 130 && pt.y < 255 && pt.x > 65 && pt.x < 1538) // ritratti
    {
        const int lefts[] { 66,203,315,427,539,651,763,874,985,1097,1209,1320,1432 };
        for (int i = 12; i >= 0; --i)
            if (pt.x >= (float) lefts[i]) { choose (i); break; }
        return;
    }
    if (effects || ! graph.expanded (14).contains (pt)) return;
    const int b = nodeAt (pt);
    if (b >= 0)
    {
        selected = b;
        if (proc.solo >= 0) proc.solo = b;
        proc.undo.beginNewTransaction();
    }
}
void Canvas::mouseDrag (const juce::MouseEvent& e)
{
    if (effects || nodeAt (e.mouseDownPosition) < 0) if (effects || ! graph.expanded (14).contains (e.mouseDownPosition)) return;
    proc.set (bid (selected, "freq"), 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - graph.getX()) / graph.getWidth())));
    proc.set (bid (selected, "gain"), juce::jlimit (-12.0f, 12.0f, (graph.getCentreY() - e.position.y) * 24.0f / graph.getHeight()));
}
void Canvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (effects || ! graph.contains (e.position)) return;
    const int hit = nodeAt (e.position);
    if (hit >= 0) { proc.set (bid (hit, "on"), 0); return; }
    for (int b = 0; b < numBands; ++b)
        if (proc.get (bid (b, "on")) < 0.5f)
        {
            selected = b;
            proc.set (bid (b, "on"), 1); proc.set (bid (b, "type"), (float) bell);
            mouseDrag (e);
            return;
        }
}
void Canvas::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (! effects) proc.set (bid (selected, "q"), juce::jlimit (0.1f, 12.0f, proc.get (bid (selected, "q")) * std::pow (2.0f, w.deltaY)));
}

void Canvas::timerCallback()
{
    for (int i = 0; i < 2048; ++i)
    {
        const float window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / 2047.0f);
        spectrum[i] = proc.scope[scopeChoice][i].load() * window;
        spectrum[i + 2048] = 0;
    }
    fft.performFrequencyOnlyForwardTransform (spectrum);
    const double rate = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    for (int i = 0; i < 256; ++i)
    {
        const double hz = 20.0 * std::pow (1000.0, i / 255.0);
        const int bin = juce::jlimit (0, 1023, (int) (hz * 2048.0 / rate));
        const float db = juce::Decibels::gainToDecibels (spectrum[bin] / 512.0f);
        shown[i] = juce::jmax (juce::jmap (juce::jlimit (-90.0f, 0.0f, db), -90.0f, 0.0f, 0.0f, 1.0f), shown[i] * 0.85f);
    }
    repaint();
}

void Canvas::paint (juce::Graphics& g)
{
    g.drawImage (background, getLocalBounds().toFloat());
    auto box = [&] (juce::Rectangle<int> r) { g.setColour (dark); g.fillRect (r); };
    auto write = [&] (const juce::String& s, juce::Rectangle<int> r, float size, juce::Justification j = juce::Justification::centred)
    {
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold)));
        g.drawText (s, r, j);
    };
    box ({ 20, 272, 1248, 520 }); // grafico e bande ridisegnati dal vivo
    box ({ 1282, 272, 304, 520 });
    box ({ 1250, 812, 330, 66 });

    const int a = juce::jlimit (0, artists.size() - 1,
                                (int) proc.state.state.getProperty ("artist", 0));
    const int lefts[] { 66,203,315,427,539,651,763,874,985,1097,1209,1320,1432 };
    g.setColour (pink);
    box ({ 20, 800, 0, 0 });
    g.setColour (pink);
    if (a < 13) g.drawRoundedRectangle ((float) lefts[a], 135.0f, a == 0 ? 130.0f : 102.0f, 118.0f, 8, 3);
    if (a < 13) g.drawImage (background, 1330, 290, 212, 204, lefts[a] + 4, 140, a == 0 ? 120 : 96, 92);
    else write (artists[a].substring (0, 1), { 1330, 290, 212, 204 }, 140);
    write (artists[a], { 1292, 505, 290, 34 }, 26);
    const bool dembow = (a >= 8 && a <= 12) || a >= 23;
    g.setColour (pink);
    write (dembow ? "Perfil: Dembow" : "Perfil: Regueton", { 1292, 540, 290, 24 }, 17);
    const char* what[] { "Corte de graves", "Cuerpo", "Medios", "Presencia", "Brillo / aire" };
    const int which[] { 0, 1, 2, 4, 6 };
    for (int i = 0; i < 5; ++i)
    {
        const int b = which[i];
        const auto value = i == 0 ? juce::String (proc.get (bid (b, "freq")), 0) + " Hz" : juce::String (proc.get (bid (b, "gain")), 1) + " dB";
        write (juce::String (what[i]) + ": " + value, { 1296, 580 + i * 28, 286, 24 }, 16, juce::Justification::centredLeft);
    }
    write ("Perfil original inspirado en el estilo", { 1286, 740, 296, 22 }, 13);

    auto meter = [&] (int x, int y, float peak)
    {
        const float level = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak) + 48.0f) / 48.0f);
        g.setColour (dark); g.fillRect (x, y, 145, 9);
        g.setColour (level > 0.95f ? juce::Colours::red : juce::Colours::limegreen);
        g.fillRect (x, y, juce::roundToInt (level * 145), 9);
    };
    for (int c = 0; c < 2; ++c) { meter (443, 834 + c * 17, proc.inPeak[c]); meter (1062, 834 + c * 17, proc.outPeak[c]); }

    if (effects)
    {
        write ("DINAMICA Y SATURACION", { 20, 325, 1248, 30 }, 22);
        for (int i = 0; i < 13; ++i)
            write (effectNames[i], { effectKnob[i]->getX() - 20, effectKnob[i]->getBottom() + 2, 150, 20 }, 15);
        return;
    }
    for (float hz : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f })
    {
        g.setColour (grey); g.drawVerticalLine ((int) xOf (hz), graph.getY(), graph.getBottom());
        write (hz < 1000 ? juce::String ((int) hz) : juce::String ((int) hz / 1000) + "k", { (int) xOf (hz) - 25, 590, 50, 18 }, 13);
    }
    for (int db = -12; db <= 12; db += 6)
    {
        g.setColour (grey); g.drawHorizontalLine ((int) yOf ((float) db), graph.getX(), graph.getRight());
        write (juce::String (db), { 28, (int) yOf ((float) db) - 9, 36, 18 }, 13);
    }
    juce::Path area, curve;
    area.startNewSubPath (graph.getX(), graph.getBottom());
    for (int i = 0; i < 256; ++i)
        area.lineTo (graph.getX() + graph.getWidth() * (float) i / 255.0f, graph.getBottom() - shown[i] * graph.getHeight());
    area.lineTo (graph.getRight(), graph.getBottom());
    g.setColour (juce::Colour (0x558050d0)); g.fillPath (area);
    for (int x = 0; x <= 297; ++x)
    {
        const float hz = 20.0f * std::pow (1000.0f, (float) x / 297.0f);
        const juce::Point<float> pt (xOf (hz), yOf ((float) juce::Decibels::gainToDecibels (proc.magnitude (hz))));
        if (x == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    g.setColour (pink); g.strokePath (curve, juce::PathStrokeType (3.5f));
    for (int b = 0; b < numBands; ++b)
    {
        g.setColour (colours[b].withAlpha (b == selected ? 0.9f : 0.35f));
        g.drawRoundedRectangle (21.0f + (float) b * 156, 621, 153, 166, 8, 2);
        const char* labels[] { "Frec", "Gan", "Q" };
        for (int k = 0; k < 3; ++k) write (labels[k], { 24 + b * 156 + k * 50, 741, 50, 14 }, 12);
        if (proc.get (bid (b, "on")) < 0.5f) continue;
        const auto pt = node (b);
        g.setColour (colours[b]); g.fillEllipse (pt.x - 13, pt.y - 13, 26, 26);
        g.setColour (juce::Colours::black);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pt.x - 13, pt.y - 13, 26, 26), juce::Justification::centred);
    }
}

Editor::Editor (Processor& p) : AudioProcessorEditor (p), canvas (p)
{
    addAndMakeVisible (canvas);
    setResizable (true, true);
    setResizeLimits (960, 540, 1600, 900);
    getConstrainer()->setFixedAspectRatio (16.0 / 9.0);
    setSize (1280, 720);
}
void Editor::resized()
{
    // Canvas uses a fixed 1600 x 900 coordinate system; give it real bounds
    // before applying the scale to fit the host editor.
    canvas.setBounds (0, 0, 1600, 900);
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1600.0f));
}
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
