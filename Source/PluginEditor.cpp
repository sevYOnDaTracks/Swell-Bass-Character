#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace Col
{
    const Colour bg     { 0xff121417 };
    const Colour panel  { 0xff1a1d21 };
    const Colour card   { 0xff20242a };
    const Colour line   { 0xff2c3138 };
    const Colour cyan   { 0xff4fe3e8 };
    const Colour amber  { 0xffffb43a };
    const Colour text   { 0xffdfe3e8 };
    const Colour dim    { 0xff7c8590 };
}

static juce::StringArray modeHints()
{
    return swell::tr ({ { "808 attack", "Attaque 808", "Ataque 808" },
                        { "Tube saturation", "Saturation tube", "Saturación de válvula" },
                        { "Sub-octave", "Sous-octave", "Suboctava" },
                        { "Stereo width", "Largeur stéréo", "Anchura estéreo" } });
}

// ---- Presets par type de basse
struct Preset { const char* category; const char* name; float amount, freq, character, gain; int mode; };
static const Preset presets[] =
{
    { "808",       "808 Punch",          60, 70,  4.0f, -2.5f, 0 },
    { "808",       "808 Deep Sub",       55, 55,  2.0f, -2.0f, 2 },
    { "808",       "808 Dirty",          70, 80,  8.0f, -4.0f, 1 },
    { "808",       "808 Trap Boom",      75, 50,  3.0f, -3.5f, 2 },
    { "808",       "808 Wide",           50, 90,  5.0f, -2.0f, 3 },
    { "Bass Line", "Bass Line Warm",     45, 100, 3.5f, -1.5f, 1 },
    { "Bass Line", "Bass Line Round",    40, 80,  2.0f, -1.5f, 2 },
    { "Bass Line", "Bass Line Wide",     50, 120, 4.0f, -2.0f, 3 },
    { "Bass Line", "Funk Slap",          55, 130, 3.0f, -2.0f, 0 },
    { "Pluck",     "Pluck Tight",        55, 120, 3.0f, -2.0f, 0 },
    { "Pluck",     "Pluck Bright",       65, 160, 5.5f, -3.0f, 1 },
    { "Pluck",     "Pluck Fat",          60, 90,  2.5f, -2.5f, 2 },
    { "Pluck",     "Pluck Spacey",       50, 140, 4.0f, -2.0f, 3 },
};

//==============================================================================
SwellLookAndFeel::SwellLookAndFeel()
{
    setColour (Label::textColourId, Col::text);
    setColour (PopupMenu::backgroundColourId, Col::panel);
    setColour (PopupMenu::textColourId, Col::text);
    setColour (PopupMenu::headerTextColourId, Col::cyan);
    setColour (PopupMenu::highlightedBackgroundColourId, Col::cyan.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
}

void SwellLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float start, float end, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    const int segs = 31;
    for (int i = 0; i < segs; ++i)
    {
        const float t = (float) i / (segs - 1);
        const float a = start + t * (end - start) - MathConstants<float>::halfPi;
        const bool on = t <= pos + 0.001f && pos > 0.001f;
        g.setColour (on ? Col::cyan.interpolatedWith (Col::amber, t * t) : Col::line);
        const float r1 = r - 9, r2 = r - (on ? 1.f : 3.f);
        g.drawLine (c.x + r1 * std::cos (a), c.y + r1 * std::sin (a),
                    c.x + r2 * std::cos (a), c.y + r2 * std::sin (a), 2.2f);
    }

    const float kr = r * 0.66f;
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - kr, c.y - kr + 3, kr * 2, kr * 2);
    ColourGradient body (Colour (0xff2c3138), c.x, c.y - kr, Colour (0xff181b1f), c.x, c.y + kr, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (Colours::white.withAlpha (0.07f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.f);

    const float pa = angle - MathConstants<float>::halfPi;
    g.setColour (Col::text);
    g.drawLine (c.x + kr * 0.55f * std::cos (pa), c.y + kr * 0.55f * std::sin (pa),
                c.x + kr * 0.9f * std::cos (pa), c.y + kr * 0.9f * std::sin (pa), 2.f);

    g.setColour (Col::dim);
    g.setFont (FontOptions (12.f));
    const double v = s.getValue();
    String t;
    if (s.getName() == "amount")      t = String ((int) std::round (v)) + " %";
    else if (s.getName() == "freq")   t = String ((int) std::round (v)) + " Hz";
    else if (s.getName() == "gain")   t = (v > 0 ? "+" : "") + String (v, 1) + " dB";
    else                              t = String (v, 1);
    g.drawText (t, Rectangle<float> (b.getX(), c.y + kr * 0.2f, b.getWidth(), kr * 0.6f), Justification::centred);
}

void SwellLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    g.setColour (on ? Col::amber.withAlpha (0.18f) : Col::card.brighter (over ? 0.08f : 0.f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? Col::amber : Col::line);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.f);
}

void SwellLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? Col::amber : Col::text);
    g.setFont (FontOptions (b.getButtonText().length() > 2 ? 11.f : 16.f).withKerningFactor (0.08f));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred);
}

//==============================================================================
MainView::MainView (SwellBassProcessor& p, std::function<void (float)> scaleFn)
    : proc (p), setScale (std::move (scaleFn))
{
    setLookAndFeel (&lnf);
    logo = ImageFileFormat::loadFrom (BinaryData::swellmark_png, BinaryData::swellmark_pngSize);

    const char* ids[]   = { "amount", "freq", "character", "gain" };
    const char* names[] = { "AMOUNT", "FREQUENCY", "CHARACTER", "OUTPUT" };
    for (int i = 0; i < 4; ++i)
    {
        knobs[i].setName (ids[i]);
        knobs[i].setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        knobs[i].setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        knobs[i].setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible (knobs[i]);
        knobAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], knobs[i]);
        knobs[i].setDoubleClickReturnValue (true, proc.apvts.getParameterRange (ids[i])
                                                      .convertFrom0to1 (proc.apvts.getParameter (ids[i])->getDefaultValue()));

        labels[i].setText (names[i], dontSendNotification);
        labels[i].setJustificationType (Justification::centred);
        labels[i].setFont (FontOptions (11.f).withKerningFactor (0.15f));
        labels[i].setColour (Label::textColourId, Col::dim);
        addAndMakeVisible (labels[i]);
    }

    for (auto* b : { &listenBtn, &bypassBtn })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    listenAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "listen", listenBtn);
    bypassAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassBtn);

    settingsBtn.setButtonText (String::fromUTF8 ("\xe2\x9a\x99"));   // engrenage
    settingsBtn.onClick = [this] { showSettings(); };
    addAndMakeVisible (settingsBtn);

    presetBtn.setButtonText (proc.apvts.state.getProperty ("presetName", "Presets").toString());
    presetBtn.onClick = [this] { showPresets(); };
    addAndMakeVisible (presetBtn);

    autoBtn.setTooltip (swell::tr ("Play your bass: the plugin listens and suggests a setting",
                                   "Joue ta basse : le plugin l'écoute et propose un réglage",
                                   "Toca tu bajo: el plugin lo escucha y propone un ajuste"));
    autoBtn.onClick = [this]
    {
        if (proc.analysing.load()) { proc.analysing = false; autoStatus = {}; return; }
        proc.startAnalysis();
        autoStatus = swell::tr ("Listening... play your bass", "Écoute... joue ta basse", "Escuchando... toca tu bajo");
    };
    addAndMakeVisible (autoBtn);

    badge = std::make_unique<swell::LicenceBadge> (Col::dim, Col::cyan);
    addAndMakeVisible (*badge);

    startTimerHz (40);
}

MainView::~MainView() { setLookAndFeel (nullptr); }

void MainView::loadPreset (int i)
{
    const auto& pr = presets[i];
    SwellBassProcessor::Suggestion s;
    s.amount = pr.amount; s.freq = pr.freq; s.character = pr.character; s.gain = pr.gain; s.mode = pr.mode;
    proc.applySuggestion (s);
    proc.apvts.state.setProperty ("presetName", pr.name, nullptr);
    presetBtn.setButtonText (pr.name);
}

void MainView::showPresets()
{
    PopupMenu m;
    String cat;
    PopupMenu sub;
    auto flush = [&] { if (cat.isNotEmpty()) m.addSubMenu (cat, sub); sub = {}; };
    for (int i = 0; i < (int) std::size (presets); ++i)
    {
        if (cat != presets[i].category) { flush(); cat = presets[i].category; }
        sub.addItem (presets[i].name, [this, i] { loadPreset (i); });
    }
    flush();
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (presetBtn));
}

void MainView::showSettings()
{
    PopupMenu sizes;
    const float cur = (float) proc.apvts.state.getProperty ("uiScale", 1.0);
    for (float s : { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f })
        sizes.addItem (String ((int) std::round (s * 100)) + " %", true, std::abs (s - cur) < 0.02f,
                       [this, s] { setScale (s); });

    PopupMenu m;
    m.addSectionHeader ("Swell Bass Character  v" JucePlugin_VersionString);
    m.addSubMenu (swell::tr ("Interface size", "Taille de l'interface", "Tamaño de la interfaz"), sizes);
    m.addSeparator();
    m.addItem (swell::tr ("My account / licences (swell-audio.fr)", "Mon compte / licences (swell-audio.fr)", "Mi cuenta / licencias (swell-audio.fr)"), [] { URL ("https://swell-audio.fr/compte").launchInDefaultBrowser(); });
    m.addItem (swell::tr ("Swell Audio website", "Site Swell Audio", "Web de Swell Audio"), [] { URL ("https://swell-audio.fr").launchInDefaultBrowser(); });
    m.addSeparator();
    m.addItem (swell::tr ("Deactivate the licence on this computer", "Désactiver la licence sur cet ordinateur", "Desactivar la licencia en este ordenador"),
               proc.licence->isUnlocked(), false, [this]
    {
        AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon,
            swell::tr ("Deactivate licence", "Désactiver la licence", "Desactivar licencia"),
            swell::tr ("The licence will be removed from this computer and its slot freed up on swell-audio.fr.",
                       "La licence sera retirée de cet ordinateur et sa place libérée sur swell-audio.fr.",
                       "La licencia se quitará de este ordenador y su plaza quedará libre en swell-audio.fr."),
            swell::tr ("Deactivate", "Désactiver", "Desactivar"), swell::tr ("Cancel", "Annuler", "Cancelar"), this,
            ModalCallbackFunction::create ([this] (int r) { if (r == 1) proc.licence->deactivate(); }));
    });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (settingsBtn));
}

void MainView::timerCallback()
{
    const float amt   = proc.apvts.getRawParameterValue ("amount")->load() / 100.f;
    const float audio = jlimit (0.f, 1.f, proc.bassLevel.load() * 1.4f);
    const float target = jlimit (0.f, 1.f, amt * (0.55f + 0.45f * audio) + 0.25f * audio * amt);
    level += (target - level) * (target > level ? 0.5f : 0.12f);
    meter += (jlimit (0.f, 1.f, proc.outLevel.load()) - meter) * 0.3f;
    phase += 0.012f + 0.03f * level;

    Random& rnd = Random::getSystemRandom();
    for (auto& b : bars)
        b += (level * (0.55f + 0.45f * rnd.nextFloat()) - b) * 0.25f;

    // résultat de l'écoute "Auto"
    autoBtn.setToggleState (proc.analysing.load(), dontSendNotification);
    if (proc.analysisReady.exchange (false))
    {
        const auto s = proc.computeSuggestion();
        if (s.f0 > 0)
        {
            proc.applySuggestion (s);
            autoStatus = swell::tr ("Detected: ", "Détecté : ", "Detectado: ") + s.type + "  ~" + String ((int) s.f0) + " Hz  ->  "
                       + SwellBassProcessor::modeNames()[s.mode];
            const auto autoName = swell::tr ("Auto: ", "Auto : ", "Auto: ") + s.type;
            proc.apvts.state.setProperty ("presetName", autoName, nullptr);
            presetBtn.setButtonText (autoName);
        }
        else autoStatus = s.type + swell::tr (" - try again while playing the bass", " - recommence en jouant la basse", " - vuelve a intentarlo tocando el bajo");
        autoStatusTicks = 40 * 6;
    }
    if (! proc.analysing.load() && autoStatusTicks > 0 && --autoStatusTicks == 0)
        autoStatus = {};

    repaint();
}

void MainView::resized()
{
    auto r = getLocalBounds().reduced (16, 0);
    auto header = r.removeFromTop (58);
    settingsBtn.setBounds (header.removeFromRight (34).withSizeKeepingCentre (32, 32));
    header.removeFromRight (6);
    badge->setBounds (header.removeFromRight (190).withSizeKeepingCentre (190, 24));
    header.removeFromLeft (330);
    presetBtn.setBounds (header.removeFromLeft (190).withSizeKeepingCentre (190, 30));
    header.removeFromLeft (8);
    autoBtn.setBounds (header.removeFromLeft (80).withSizeKeepingCentre (80, 30));

    r.removeFromBottom (14);
    auto knobs4 = r.removeFromBottom (150);
    knobArea = knobs4.toFloat();
    r.removeFromBottom (12);

    auto right = r.removeFromRight (120);
    r.removeFromRight (12);
    visualArea = r.toFloat();
    modesArea  = visualArea.reduced (16, 0).withTrimmedTop (14).withHeight (54);

    auto btns = right.removeFromBottom (84);
    listenBtn.setBounds (btns.removeFromTop (36).reduced (8, 3));
    btns.removeFromTop (6);
    bypassBtn.setBounds (btns.removeFromTop (36).reduced (8, 3));
    meterArea = right.toFloat();

    auto k = knobs4.reduced (30, 14);
    const int w = k.getWidth() / 4;
    for (int i = 0; i < 4; ++i)
    {
        auto cell = k.removeFromLeft (w);
        labels[i].setBounds (cell.removeFromTop (20));
        knobs[i].setBounds (cell.withSizeKeepingCentre (104, 104));
    }
}

Rectangle<float> MainView::modeCard (int i) const
{
    const float w = (modesArea.getWidth() - 6.f) / 4.f;
    return { modesArea.getX() + 3.f + i * w, modesArea.getY() + 3.f, w, modesArea.getHeight() - 6.f };
}

void MainView::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
        if (modeCard (i).contains (e.position))
        {
            if (auto* prm = proc.apvts.getParameter ("mode"))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
            return;
        }
}

void MainView::paint (Graphics& g)
{
    g.fillAll (Col::bg);

    auto header = getLocalBounds().removeFromTop (58).toFloat();
    if (logo.isValid())
        g.drawImageWithin (logo, 16, 13, 36, 32, RectanglePlacement::centred);
    g.setColour (Col::line);
    g.drawVerticalLine (64, 16.f, 42.f);

    g.setFont (FontOptions (22.f, Font::bold).withKerningFactor (0.18f));
    g.setColour (Colours::white);
    g.drawText ("BASS", Rectangle<float> (78, 0, 80, header.getHeight()), Justification::centredLeft);
    g.setColour (Col::cyan);
    g.setFont (FontOptions (22.f).withKerningFactor (0.18f));
    g.drawText ("CHARACTER", Rectangle<float> (152, 0, 200, header.getHeight()), Justification::centredLeft);

    g.setColour (Col::line);
    g.drawHorizontalLine (57, 0.f, (float) getWidth());

    drawVisual (g, visualArea);
    drawModes (g);

    // colonne vu-mètre
    g.setColour (Col::panel);
    g.fillRoundedRectangle (meterArea.withTrimmedBottom (90), 10.f);
    auto mtr = meterArea.withTrimmedBottom (90).reduced (38, 30);
    g.setColour (Col::dim);
    g.setFont (FontOptions (10.f).withKerningFactor (0.15f));
    g.drawText ("OUT", meterArea.withHeight (26).translated (0, 4), Justification::centred);
    const int segs = 24;
    const float sh = mtr.getHeight() / segs;
    for (int i = 0; i < segs; ++i)
    {
        const float t = (float) i / segs;
        auto seg = Rectangle<float> (mtr.getX(), mtr.getBottom() - (i + 1) * sh + 1.5f, mtr.getWidth(), sh - 3.f);
        g.setColour (t < meter ? (t > 0.8f ? Col::amber : Col::cyan) : Col::line);
        g.fillRoundedRectangle (seg, 1.5f);
    }

    // bande des boutons
    g.setColour (Col::panel);
    g.fillRoundedRectangle (knobArea, 12.f);
    for (int i = 1; i < 4; ++i)
    {
        const float x = knobArea.getX() + 30 + i * (knobArea.getWidth() - 60) / 4.f;
        g.setColour (Col::line);
        g.drawVerticalLine ((int) x, knobArea.getY() + 24, knobArea.getBottom() - 24);
    }
}

void MainView::drawModes (Graphics& g)
{
    const int mode = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const auto names = SwellBassProcessor::modeNames();
    const auto hints = modeHints();

    // rail segmenté
    g.setColour (Colour (0xff0e1013));
    g.fillRoundedRectangle (modesArea, modesArea.getHeight() * 0.5f);
    g.setColour (Col::line);
    g.drawRoundedRectangle (modesArea, modesArea.getHeight() * 0.5f, 1.f);

    for (int i = 0; i < 4; ++i)
    {
        auto r = modeCard (i);
        const bool on = i == mode;
        if (on)
        {
            ColourGradient fill (Col::amber.withAlpha (0.22f), r.getX(), r.getY(), Col::amber.withAlpha (0.08f), r.getX(), r.getBottom(), false);
            g.setGradientFill (fill);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (Col::amber.withAlpha (0.7f));
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.f);
        }

        // mini forme d'onde à gauche du nom
        auto ic = r.withTrimmedLeft (18).withWidth (34).reduced (0, r.getHeight() * 0.3f);
        Path w;
        for (int k = 0; k <= 30; ++k)
        {
            const float t = k / 30.f, ph = t * MathConstants<float>::twoPi * 1.5f + (on ? phase * 4.f : 0.f);
            float v = std::sin (ph);
            if (i == 0) v = std::tanh (3.f * v) * (1.f - 0.6f * t);
            if (i == 1) v = std::tanh (2.f * v + 0.6f * v * v) * 0.8f;
            if (i == 2) v = 0.5f * std::sin (ph) + 0.4f * (std::sin (ph * 0.5f) > 0 ? 1.f : -1.f);
            if (i == 3) v = std::sin (ph + std::sin (ph * 0.3f) * 2.f);
            const Point<float> pt (ic.getX() + t * ic.getWidth(), ic.getCentreY() - v * ic.getHeight() * 0.5f);
            k == 0 ? w.startNewSubPath (pt) : w.lineTo (pt);
        }
        g.setColour (on ? Col::amber : Col::dim.withAlpha (0.6f));
        g.strokePath (w, PathStrokeType (1.5f));

        auto tr = r.withTrimmedLeft (62);
        g.setColour (on ? Colours::white : Col::text.withAlpha (0.7f));
        g.setFont (FontOptions (14.f, Font::bold));
        g.drawText (names[i], tr.withTrimmedBottom (r.getHeight() * 0.42f), Justification::bottomLeft);
        g.setColour (on ? Col::amber.withAlpha (0.8f) : Col::dim);
        g.setFont (FontOptions (10.f));
        g.drawText (hints[i], tr.withTrimmedTop (r.getHeight() * 0.6f), Justification::topLeft);
    }
}

void MainView::drawVisual (Graphics& g, Rectangle<float> a)
{
    g.setColour (Col::panel);
    g.fillRoundedRectangle (a, 12.f);

    Graphics::ScopedSaveState s (g);
    Path clip; clip.addRoundedRectangle (a, 12.f);
    g.reduceClipRegion (clip);

    g.setColour (Colours::white.withAlpha (0.04f));
    for (float y = a.getY() + 12; y < a.getBottom(); y += 18)
        for (float x = a.getX() + 12; x < a.getRight(); x += 18)
            g.fillEllipse (x, y, 1.6f, 1.6f);

    const auto c = a.getCentre().translated (0, 22);
    const float R = jmin (a.getWidth(), a.getHeight() - 70.f) * 0.27f;

    ColourGradient glow (Col::cyan.withAlpha (0.05f + 0.22f * level), c.x, c.y, Colours::transparentBlack, c.x + R * 2.f, c.y, true);
    g.setGradientFill (glow);
    g.fillEllipse (c.x - R * 2, c.y - R * 2, R * 4, R * 4);

    const int n = 64;
    for (int i = 0; i < n; ++i)
    {
        const float ang = (float) i / n * MathConstants<float>::twoPi;
        const float len = 6.f + bars[i] * R * 0.7f;
        const float r1 = R * 1.12f, r2 = r1 + len;
        g.setColour (Col::cyan.interpolatedWith (Col::amber, bars[i]).withAlpha (0.35f + 0.65f * bars[i]));
        g.drawLine (c.x + r1 * std::cos (ang), c.y + r1 * std::sin (ang),
                    c.x + r2 * std::cos (ang), c.y + r2 * std::sin (ang), 2.4f);
    }

    g.setColour (Colour (0xff0c0e11));
    g.fillEllipse (c.x - R * 1.04f, c.y - R * 1.04f, R * 2.08f, R * 2.08f);
    g.setColour (Col::line);
    g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 3.f);

    const float pr = R * (0.86f + 0.06f * level * (0.5f + 0.5f * std::sin (phase * 12.f)));
    ColourGradient cone (Colour (0xff1c2a31), c.x, c.y, Colour (0xff07090b), c.x + pr, c.y, true);
    g.setGradientFill (cone);
    g.fillEllipse (c.x - pr, c.y - pr, pr * 2, pr * 2);
    for (int k = 1; k <= 5; ++k)
    {
        const float t = std::fmod (phase + k * 0.2f, 1.f);
        g.setColour (Col::cyan.withAlpha ((1.f - t) * (0.1f + 0.55f * level)));
        const float rr = pr * (0.3f + 0.7f * t);
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 1.4f);
    }

    const float dr = pr * (0.3f + 0.12f * level);
    ColourGradient capG (Colour (0xffffd27a), c.x - dr * 0.4f, c.y - dr * 0.5f, Colour (0xffff7a2e), c.x + dr, c.y + dr, false);
    g.setGradientFill (capG);
    g.fillEllipse (c.x - dr, c.y - dr, dr * 2, dr * 2);
    ColourGradient capGlow (Col::amber.withAlpha (0.2f + 0.5f * level), c.x, c.y, Colours::transparentBlack, c.x + dr * 2.4f, c.y, true);
    g.setGradientFill (capGlow);
    g.fillEllipse (c.x - dr * 2.4f, c.y - dr * 2.4f, dr * 4.8f, dr * 4.8f);

    // pied : analyse Auto en cours / résultat, sinon mode + fréquence
    auto foot = a.removeFromBottom (40).reduced (40, 10);
    if (proc.analysing.load())
    {
        g.setColour (Col::line);
        g.fillRoundedRectangle (foot.removeFromBottom (4), 2.f);
        g.setColour (Col::amber);
        g.fillRoundedRectangle (Rectangle<float> (foot.getX(), foot.getBottom(), foot.getWidth() * proc.analysisProgress.load(), 4), 2.f);
    }
    g.setColour (autoStatus.isNotEmpty() ? Col::amber : Col::dim);
    g.setFont (FontOptions (11.f).withKerningFactor (0.12f));
    const String txt = autoStatus.isNotEmpty() ? autoStatus
                     : SwellBassProcessor::modeNames()[(int) proc.apvts.getRawParameterValue ("mode")->load()].toUpperCase()
                         + "  /  " + String ((int) proc.apvts.getRawParameterValue ("freq")->load()) + " HZ";
    g.drawText (txt, foot, Justification::centred);
}

//==============================================================================
SwellBassEditor::SwellBassEditor (SwellBassProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p, [this] (float s) { applyScale (s); })
{
    addAndMakeVisible (view);
    view.setBounds (0, 0, MainView::BaseW, MainView::BaseH);
    const float s = jlimit (0.5f, 2.f, (float) proc.apvts.state.getProperty ("uiScale", 1.0));

    setResizable (true, true);
    setResizeLimits (MainView::BaseW / 2, MainView::BaseH / 2, MainView::BaseW * 2, MainView::BaseH * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) MainView::BaseW / MainView::BaseH);
    setSize (roundToInt (MainView::BaseW * s), roundToInt (MainView::BaseH * s));
}

void SwellBassEditor::applyScale (float s)
{
    setSize (roundToInt (MainView::BaseW * s), roundToInt (MainView::BaseH * s));
}

void SwellBassEditor::resized()
{
    const float s = (float) getWidth() / MainView::BaseW;
    view.setTransform (AffineTransform::scale (s));
    proc.apvts.state.setProperty ("uiScale", s, nullptr);
}
