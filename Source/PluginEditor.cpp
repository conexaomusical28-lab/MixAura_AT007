#include "PluginEditor.h"

using namespace juce;

namespace
{
constexpr float baseW = 800.0f, baseH = 500.0f;

String keyName (int key, int scale) { return noteNames()[key] + (scale == 2 ? " menor" : " Maior"); }
String noteWithOctave (int midi) { return midi < 0 ? String ("--") : noteNames()[midi % 12] + String (midi / 12 - 1); }

const char* rootLabels[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

struct Preset
{
    const char* name;
    float speed, transition, tolCents, tolTime, amount, humanize, vibOn, vibDepth, flex, mix;
};
const Preset presets[] = {
    { "Vocal Perfeito",   20.0f, 120.0f,  0.0f,   0.0f, 1.00f, 0.20f, 1.0f, 1.00f, 0.00f, 1.0f },
    { "Natural Suave",    60.0f, 160.0f, 10.0f,  40.0f, 0.80f, 0.50f, 1.0f, 1.00f, 0.30f, 1.0f },
    { "Pop Moderno",      12.0f,  60.0f,  0.0f,   0.0f, 1.00f, 0.10f, 1.0f, 0.60f, 0.00f, 1.0f },
    { "Balada",           45.0f, 200.0f,  8.0f,  60.0f, 0.90f, 0.60f, 1.0f, 1.00f, 0.20f, 1.0f },
    { "Rap Melodico",      5.0f,  30.0f,  0.0f,   0.0f, 1.00f, 0.00f, 1.0f, 0.40f, 0.00f, 1.0f },
    { "Hard Tune (Trap)",  0.0f,   0.0f,  0.0f,   0.0f, 1.00f, 0.00f, 0.0f, 0.00f, 0.00f, 1.0f },
    { u8"MATUÊ — AUTO-TUNE PESADÍSSIMO",       0.0f,   0.0f,  0.0f,  0.0f, 1.00f, 0.00f, 0.0f, 0.00f, 0.00f, 1.0f },
    { u8"TETO — AUTO-TUNE MUITO PESADO",        3.0f,  20.0f,  0.0f,  0.0f, 1.00f, 0.00f, 1.0f, 0.25f, 0.00f, 1.0f },
    { u8"WIU — AUTO-TUNE PESADO",               8.0f,  40.0f,  0.0f,  0.0f, 1.00f, 0.05f, 1.0f, 0.45f, 0.05f, 1.0f },
    { u8"MC RYAN SP — AUTO-TUNE PESADO",        8.0f,  40.0f,  0.0f,  0.0f, 1.00f, 0.05f, 1.0f, 0.45f, 0.05f, 1.0f },
    { u8"MC CABELINHO — AUTO-TUNE MÉDIO-PESADO", 18.0f, 80.0f,  0.0f,  0.0f, 0.98f, 0.15f, 1.0f, 0.70f, 0.10f, 1.0f },
    { u8"OROCHI — AUTO-TUNE MÉDIO-PESADO",       18.0f, 80.0f,  0.0f,  0.0f, 0.98f, 0.15f, 1.0f, 0.70f, 0.10f, 1.0f },
    { u8"VEIGH — AUTO-TUNE MÉDIO",               35.0f, 120.0f, 0.0f,  0.0f, 0.92f, 0.30f, 1.0f, 0.90f, 0.20f, 1.0f },
    { u8"TZ DA CORONEL — AUTO-TUNE MÉDIO",       35.0f, 120.0f, 0.0f,  0.0f, 0.92f, 0.30f, 1.0f, 0.90f, 0.20f, 1.0f },
    { u8"MC TUTO — AUTO-TUNE MÉDIO",             35.0f, 120.0f, 0.0f,  0.0f, 0.92f, 0.30f, 1.0f, 0.90f, 0.20f, 1.0f },
    { u8"MC HARIEL — AUTO-TUNE LEVE",            60.0f, 160.0f, 10.0f, 40.0f, 0.80f, 0.50f, 1.0f, 1.00f, 0.30f, 1.0f },
    { u8"MC LEVI — AUTO-TUNE MUITO LEVE",        90.0f, 220.0f, 15.0f, 60.0f, 0.75f, 0.70f, 1.0f, 1.00f, 0.45f, 1.0f },
    { u8"MC IG — AUTO-TUNE LEVE A MÉDIO",        48.0f, 140.0f,  5.0f, 20.0f, 0.85f, 0.40f, 1.0f, 0.95f, 0.25f, 1.0f },
    { u8"L7NNON — AUTO-TUNE LEVE",               60.0f, 160.0f, 10.0f, 40.0f, 0.80f, 0.50f, 1.0f, 1.00f, 0.30f, 1.0f },
    { u8"BIN — AUTO-TUNE MÉDIO",                 35.0f, 120.0f, 0.0f,  0.0f, 0.92f, 0.30f, 1.0f, 0.90f, 0.20f, 1.0f },
    { u8"FILIPE RET — AUTO-TUNE LEVE",           60.0f, 160.0f, 10.0f, 40.0f, 0.80f, 0.50f, 1.0f, 1.00f, 0.30f, 1.0f },
};
} // namespace

AutoTune007Editor::AutoTune007Editor (AutoTune007Processor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& ap = proc.apvts;

    // ---- top bar
    for (auto& pr : presets) presetBox.addItem (String ("Preset: ") + pr.name, presetBox.getNumItems() + 1);
    presetBox.setTextWhenNothingSelected ("Preset: --");
    presetBox.onChange = [this] { if (presetBox.getSelectedItemIndex() >= 0) loadPreset (presetBox.getSelectedItemIndex()); };
    prevPreset.onClick = [this] { presetBox.setSelectedItemIndex ((jmax (0, presetBox.getSelectedItemIndex()) + presetBox.getNumItems() - 1) % presetBox.getNumItems()); };
    nextPreset.onClick = [this] { presetBox.setSelectedItemIndex ((presetBox.getSelectedItemIndex() + 1) % presetBox.getNumItems()); };
    for (auto* c : { (Component*) &presetBox, (Component*) &prevPreset, (Component*) &nextPreset }) addAndMakeVisible (c);
    setupToggle (bypassButton, ParamIDs::bypass, bypassAtt);
    setupKnob (inGain, "INPUT GAIN", ParamIDs::inGain, true);
    setupKnob (outGain, "OUTPUT GAIN", ParamIDs::outGain, true);

    // ---- correction panel (left)
    setupKnob (speed, "SPEED", ParamIDs::retune);
    setupKnob (transition, "NOTE TRANSITION", ParamIDs::transition);
    setupKnob (tolCents, "TOLERANCE CENTS", ParamIDs::tolCents);
    setupKnob (tolTime, "TOLERANCE TIME", ParamIDs::tolTime);
    setupToggle (vibratoButton, ParamIDs::vibratoOn, vibratoAtt);
    setupKnob (vibDepth, "VIBRATO DEPTH", ParamIDs::vibrato);
    vibDepth.slider.setSliderStyle (Slider::LinearHorizontal);
    vibDepth.slider.setTextBoxStyle (Slider::TextBoxRight, false, 64, 22);
    vibDepth.label.setJustificationType (Justification::centredLeft);

    // ---- right panel
    setupToggle (correctionButton, ParamIDs::correction, correctionAtt);
    correctionButton.setButtonText ("CORREÇÃO DE VOZ ON");
    correctionButton.setTooltip ("Pré-correção vocal: detecta a nota cantada, escolhe a nota permitida na escala e calcula o ajuste antes do deslocamento de pitch. Deixe ligada para corrigir notas fora da escala.");
    setupKnob (amount, "CORRECTION AMOUNT", ParamIDs::amount);
    setupKnob (mix, "MIX (DRY / WET)", ParamIDs::mix);
    setupKnob (humanize, "HUMANIZE", ParamIDs::humanize);
    setupKnob (flex, "FLEX-TUNE", ParamIDs::flexTune);
    setupKnob (formant, "FORMANT SHIFT", ParamIDs::formant);
    formantModeBox.addItemList (formantModeNames(), 1);
    addAndMakeVisible (formantModeBox);
    formantModeAtt = std::make_unique<ComboAtt> (ap, ParamIDs::formantMode, formantModeBox);
    makeLabel (lblFormant, "FORMANT");

    // ---- header readouts + graph
    makeLabel (lblIn, "INPUT", true); makeLabel (lblNote, "DETECTED NOTE", true);
    makeLabel (lblCents, "CENTS", true); makeLabel (lblOut, "OUTPUT", true);
    for (auto* l : { &valIn, &valNote, &valCents, &valOut })
    {
        makeLabel (*l, "--");
        l->setJustificationType (Justification::centred);
        l->setColour (Label::textColourId, AuraColours::text);
    }
    valNote.setColour (Label::textColourId, AuraColours::neonLight);
    for (auto* l : { &lblIn, &lblNote, &lblCents, &lblOut }) l->setJustificationType (Justification::centred);
    addAndMakeVisible (graph);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    // ---- keyboard
    addAndMakeVisible (keyboard);
    keyboard.onNoteClicked = [this] (int pc) { onKeyboardNote (pc); };
    setupToggle (midiButton, ParamIDs::midiTarget, midiAtt);
    midiButton.setTooltip ("Notas MIDI tocadas definem as notas-alvo");

    // ---- bottom: range, reference, root, scale, auto key
    makeLabel (hdrRange, "VOCAL RANGE", true);
    const char* rangeLabels[] = { "Bass", "Baritone", "Tenor", "Alto", "Mezzo", "Soprano", "Generic" };
    for (int i = 0; i < rangeNames().size(); ++i)
    {
        auto* b = rangeButtons.add (new TextButton (rangeLabels[i]));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { setParam (ParamIDs::range, (float) i); };
        addAndMakeVisible (b);
    }
    makeLabel (hdrRef, "REFERENCE", true);
    setupKnob (a4, "A4", ParamIDs::a4);
    a4.slider.setSliderStyle (Slider::LinearHorizontal);
    a4.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 72, 16);
    a4.label.setVisible (false);
    a4.slider.setDoubleClickReturnValue (true, 440.0);

    makeLabel (hdrRoot, "ROOT", true);
    for (int i = 0; i < 12; ++i)
    {
        auto* b = rootButtons.add (new TextButton (rootLabels[i]));
        b->onClick = [this, i] { setParam (ParamIDs::key, (float) i); };
        addAndMakeVisible (b);
    }

    makeLabel (hdrScale, "SCALE", true);
    scaleBox.addItemList (scaleNames(), 1);
    addAndMakeVisible (scaleBox);
    scaleAtt = std::make_unique<ComboAtt> (ap, ParamIDs::scale, scaleBox);
    resetScaleButton.onClick = [this] { onResetScale(); };
    addAndMakeVisible (resetScaleButton);
    makeLabel (lblMonitor, "MONITOR");
    monitorBox.addItemList (monitorNames(), 1);
    addAndMakeVisible (monitorBox);
    monitorAtt = std::make_unique<ComboAtt> (ap, ParamIDs::monitor, monitorBox);

    makeLabel (hdrAutoKey, "AUTO KEY", true);
    listenButton.onClick = [this] { onListenKey(); };
    applyKeyButton.onClick = [this] { onApplyKey(); };
    applyKeyButton.setEnabled (false);
    addAndMakeVisible (listenButton);
    addAndMakeVisible (applyKeyButton);
    makeLabel (autoKeyResult, "--");
    autoKeyResult.setFont (Font (FontOptions (17.0f, Font::bold)));
    autoKeyResult.setColour (Label::textColourId, AuraColours::text);
    makeLabel (autoKeyInfo, "Clique em AUTO KEY e toque a musica / voz por alguns segundos.");
    autoKeyInfo.setJustificationType (Justification::topLeft);
    autoKeyInfo.setFont (Font (FontOptions (11.5f)));

    makeLabel (hdrCorrection, "CORRECTION", true);
    makeLabel (hdrCharacter, "CORREÇÃO DE VOZ & SAÍDA", true);
    makeLabel (statusLabel, "");
    statusLabel.setJustificationType (Justification::centredRight);

    for (auto* k : { &formant, &inGain, &outGain }) k->slider.setDoubleClickReturnValue (true, 0.0);

    // Keep a compact 16:10 layout while allowing proportional resizing in the host.
    setResizable (true, true);
    setResizeLimits (720, 450, 1280, 800);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (baseW / baseH);
    setSize ((int) baseW, (int) baseH);
    startTimerHz (30);
}

AutoTune007Editor::~AutoTune007Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

Label& AutoTune007Editor::makeLabel (Label& l, const String& text, bool header)
{
    l.setText (text, dontSendNotification);
    l.setJustificationType (Justification::centredLeft);
    if (header)
    {
        l.setColour (Label::textColourId, AuraColours::neonLight);
        l.setFont (Font (FontOptions (13.0f, Font::bold)));
    }
    addAndMakeVisible (l);
    return l;
}

void AutoTune007Editor::setupToggle (TextButton& b, const char* id, std::unique_ptr<ButtonAtt>& att)
{
    b.setClickingTogglesState (true);
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAtt> (proc.apvts, id, b);
}

void AutoTune007Editor::setupKnob (Knob& k, const String& title, const char* paramId, bool small)
{
    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, small ? 56 : 76, 18);
    s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
    k.label.setText (title, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, s);
}

void AutoTune007Editor::setParam (const String& id, float plainValue)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

float AutoTune007Editor::getParam (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void AutoTune007Editor::loadPreset (int index)
{
    const auto& p = presets[jlimit (0, (int) std::size (presets) - 1, index)];
    setParam (ParamIDs::retune, p.speed);
    setParam (ParamIDs::transition, p.transition);
    setParam (ParamIDs::tolCents, p.tolCents);
    setParam (ParamIDs::tolTime, p.tolTime);
    setParam (ParamIDs::amount, p.amount);
    setParam (ParamIDs::humanize, p.humanize);
    setParam (ParamIDs::vibratoOn, p.vibOn);
    setParam (ParamIDs::vibrato, p.vibDepth);
    setParam (ParamIDs::flexTune, p.flex);
    setParam (ParamIDs::mix, p.mix);
}

void AutoTune007Editor::onKeyboardNote (int pc)
{
    const int scale = (int) getParam (ParamIDs::scale);
    bool current = getParam (ParamIDs::note (pc).toRawUTF8()) > 0.5f;

    if (scale != kManualScaleIndex) // start the custom set from the notes currently in use
    {
        const int bits = proc.telemetry.maskBits.load();
        for (int i = 0; i < 12; ++i) setParam (ParamIDs::note (i), ((bits >> i) & 1) ? 1.0f : 0.0f);
        setParam (ParamIDs::scale, (float) kManualScaleIndex);
        current = (bits >> pc) & 1;
    }
    setParam (ParamIDs::note (pc), current ? 0.0f : 1.0f);
}

void AutoTune007Editor::onResetScale()
{
    for (int i = 0; i < 12; ++i) setParam (ParamIDs::note (i), 1.0f);
    setParam (ParamIDs::scale, 1.0f); // Major on the current root
}

void AutoTune007Editor::onListenKey()
{
    listening = ! listening;
    if (listening)
    {
        proc.startKeyListening();
        applyKeyButton.setEnabled (false);
        autoKeyResult.setText ("Ouvindo...", dontSendNotification);
        autoKeyResult.setColour (Label::textColourId, AuraColours::text);
    }
    listenButton.setToggleState (listening, dontSendNotification);
    listenButton.setButtonText (listening ? "PARAR" : "AUTO KEY");
    updateKeyReadout();
}

void AutoTune007Editor::onApplyKey()
{
    const auto e = proc.getKeyEstimate();
    if (e.seconds <= 0.0f) return;
    setParam (ParamIDs::key, (float) e.key);
    setParam (ParamIDs::scale, (float) e.scale);
    if (listening) onListenKey();
}

void AutoTune007Editor::updateKeyReadout()
{
    const auto e = proc.getKeyEstimate();
    const float mono = proc.getMonophonyRatio();
    applyKeyButton.setEnabled (e.seconds >= 1.0f);

    if (e.seconds < 1.0f)
    {
        if (listening) autoKeyInfo.setText ("Analisando... toque varias frases (ideal: voz isolada, 8 s ou mais).", dontSendNotification);
        return;
    }

    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = proc.telemetry.histogram[i].load();
    const int predominant = (int) std::distance (h.begin(), std::max_element (h.begin(), h.end()));

    const int pct = (int) std::lround (e.confidence * 100.0f);
    autoKeyResult.setText (keyName (e.key, e.scale) + "   " + String (pct) + "%", dontSendNotification);
    autoKeyResult.setColour (Label::textColourId, e.reliable ? AuraColours::neonLight : Colour (0xffffb454));

    String info;
    info << (e.reliable ? "Confianca boa." : "BAIXA CONFIANCA - resultado provavel, nao confirmado.")
         << "  Alternativa: " << keyName (e.altKey, e.altScale)
         << "\nNota predominante: " << noteNames()[predominant] << "   |   " << String (e.seconds, 1) << " s analisados";

    const auto r = proc.getRecentKeyEstimate();
    if (r.reliable && e.reliable && (r.key != e.key || r.scale != e.scale))
        info << "\nPossivel mudanca de tom: trecho recente em " << keyName (r.key, r.scale);
    if (mono < 0.5f)
        info << "\nAviso: acompanhamento / acordes / varias vozes - deteccao limitada.";
    autoKeyInfo.setText (info, dontSendNotification);
}

void AutoTune007Editor::timerCallback()
{
    auto& t = proc.telemetry;
    const bool bypassed = getParam (ParamIDs::bypass) > 0.5f;
    const bool corrOn = getParam (ParamIDs::correction) > 0.5f;
    const bool voiced = t.voiced.load();
    const int target = t.target.load();
    const float midi = t.midi.load();
    const float cents = t.cents.load();
    const int mask = t.maskBits.load();

    const float inPk = t.inPeak.exchange (0.0f), outPk = t.outPeak.exchange (0.0f);
    inMeter.setPeak (inPk);
    outMeter.setPeak (outPk);
    auto follow = [] (float& db, float peak) { const float d = Decibels::gainToDecibels (peak, -60.0f); db = d > db ? d : db - 1.0f; };
    follow (inDb, inPk); follow (outDb, outPk);
    valIn.setText (inDb <= -59.0f ? "-inf dB" : String (inDb, 1) + " dB", dontSendNotification);
    valOut.setText (outDb <= -59.0f ? "-inf dB" : String (outDb, 1) + " dB", dontSendNotification);

    const int sung = voiced ? (int) std::lround (midi) : -1;
    valNote.setText (noteWithOctave (sung), dontSendNotification);
    const float dev = voiced ? (midi - (float) (target >= 0 ? target : sung)) * 100.0f : 0.0f;
    valCents.setText (voiced ? (dev >= 0 ? "+" : "") + String (dev, 1) : "--", dontSendNotification);

    keyboard.setState (sung, voiced ? target : -1, mask, t.midiBits.load());
    graph.push (voiced, midi, midi + (bypassed ? 0.0f : cents / 100.0f), mask);

    bypassButton.setButtonText (bypassed ? "BYPASSED" : "BYPASS");
    correctionButton.setButtonText (corrOn ? "CORREÇÃO DE VOZ ON" : "CORREÇÃO DE VOZ OFF");
    vibratoButton.setButtonText (getParam (ParamIDs::vibratoOn) > 0.5f ? "VIBRATO ON" : "VIBRATO OFF");
    vibDepth.slider.setEnabled (getParam (ParamIDs::vibratoOn) > 0.5f);

    const int key = (int) getParam (ParamIDs::key), range = (int) getParam (ParamIDs::range);
    for (int i = 0; i < rootButtons.size(); ++i) rootButtons[i]->setToggleState (i == key, dontSendNotification);
    for (int i = 0; i < rangeButtons.size(); ++i) rangeButtons[i]->setToggleState (i == range, dontSendNotification);

    statusLabel.setText ("TRACKING " + String ((int) std::lround (t.clarity.load() * 100.0f)) + "%   |   LATENCIA "
                         + String (proc.getLatencySamples() * 1000.0 / jmax (1.0, proc.getSampleRate()), 1) + " ms",
                         dontSendNotification);

    if (listening && ++keyTick % 15 == 0) updateKeyReadout();
}

void AutoTune007Editor::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff17111f), b.getCentreX(), 0.0f, AuraColours::background, b.getCentreX(), b.getBottom(), false));
    g.fillAll();

    const float s = getWidth() / baseW;
    g.setColour (AuraColours::panel);
    g.fillRect (Rectangle<float> (0, 0, b.getWidth(), 52 * s));
    g.setColour (AuraColours::neon.withAlpha (0.4f));
    g.fillRect (Rectangle<float> (0, 52 * s - 1.0f, b.getWidth(), 1.0f));

    for (auto r : panels)
    {
        g.setColour (AuraColours::panel.withAlpha (0.88f));
        g.fillRoundedRectangle (r, 10.0f * s);
        g.setColour (AuraColours::neon.withAlpha (0.2f));
        g.drawRoundedRectangle (r, 10.0f * s, 1.0f);
    }

    // logo
    Path m;
    const float lx = 10 * s, ly = 12 * s, lw = 28 * s, lh = 26 * s;
    m.startNewSubPath (lx, ly + lh); m.lineTo (lx + lw * 0.22f, ly); m.lineTo (lx + lw * 0.5f, ly + lh * 0.6f);
    m.lineTo (lx + lw * 0.78f, ly); m.lineTo (lx + lw, ly + lh);
    g.setGradientFill (ColourGradient (AuraColours::neonLight, lx, ly, AuraColours::neon, lx + lw, ly + lh, false));
    g.strokePath (m, PathStrokeType (3.5f * s, PathStrokeType::mitered, PathStrokeType::square));

    g.setFont (Font (FontOptions (14.0f * s, Font::bold)));
    g.setColour (AuraColours::text);
    g.drawText ("MIX AURA", Rectangle<float> (44 * s, 7 * s, 132 * s, 18 * s), Justification::centredLeft);
    g.setColour (AuraColours::neonLight);
    g.drawText ("AUTO TUNE", Rectangle<float> (44 * s, 24 * s, 132 * s, 18 * s), Justification::centredLeft);
}

void AutoTune007Editor::resized()
{
    const float s = getWidth() / baseW;
    auto R = [s] (float x, float y, float w, float h) { return Rectangle<float> (x * s, y * s, w * s, h * s); };
    auto I = [&R] (float x, float y, float w, float h) { return R (x, y, w, h).toNearestInt(); };
    auto knob = [&I] (Knob& k, float x, float y, float w, float h)
    {
        k.label.setBounds (I (x, y, w, 14));
        const float sliderW = jmin (w, h * 1.25f);
        k.slider.setBounds (I (x + (w - sliderW) * 0.5f, y + 14, sliderW, h - 14));
    };

    panels.clear();

    // ---- header: branding, preset navigation, gains, status and bypass
    prevPreset.setBounds (I (182, 11, 26, 28));
    presetBox.setBounds (I (210, 11, 236, 28));
    nextPreset.setBounds (I (448, 11, 26, 28));
    knob (inGain, 478, 1, 66, 49);
    knob (outGain, 544, 1, 66, 49);
    statusLabel.setBounds (I (614, 4, 180, 14));
    bypassButton.setBounds (I (682, 22, 110, 25));

    // ---- correction controls
    panels.add (R (8, 56, 208, 250));
    hdrCorrection.setBounds (I (16, 59, 190, 16));
    knob (speed, 13, 78, 98, 76);          knob (transition, 113, 78, 98, 76);
    knob (tolCents, 13, 155, 98, 76);      knob (tolTime, 113, 155, 98, 76);
    vibratoButton.setBounds (I (16, 234, 192, 24));
    vibDepth.label.setBounds (I (16, 261, 192, 14));
    vibDepth.slider.setBounds (I (16, 275, 192, 24));

    // ---- live readouts and pitch graph
    panels.add (R (222, 56, 348, 250));
    lblIn.setBounds (I (230, 61, 58, 14));        valIn.setBounds (I (230, 76, 58, 22));
    lblNote.setBounds (I (290, 61, 98, 14));      valNote.setBounds (I (290, 74, 98, 28));
    lblCents.setBounds (I (390, 61, 74, 14));     valCents.setBounds (I (390, 76, 74, 22));
    lblOut.setBounds (I (466, 61, 94, 14));       valOut.setBounds (I (466, 76, 94, 22));
    valNote.setFont (Font (FontOptions (23.0f * s, Font::bold)));
    valCents.setFont (Font (FontOptions (16.0f * s, Font::bold)));
    valIn.setFont (Font (FontOptions (13.0f * s, Font::bold)));
    valOut.setFont (Font (FontOptions (13.0f * s, Font::bold)));
    inMeter.setBounds (I (230, 105, 18, 190));
    graph.setBounds (I (250, 105, 292, 190));
    outMeter.setBounds (I (544, 105, 18, 190));

    // ---- correction amount, character controls and formant mode
    panels.add (R (578, 56, 214, 250));
    hdrCharacter.setBounds (I (586, 59, 198, 16));
    correctionButton.setBounds (I (586, 78, 198, 24));
    knob (amount, 583, 105, 100, 68);       knob (mix, 685, 105, 100, 68);
    knob (humanize, 583, 174, 100, 68);     knob (flex, 685, 174, 100, 68);
    lblFormant.setBounds (I (685, 247, 99, 14));
    formantModeBox.setBounds (I (685, 263, 99, 25));
    knob (formant, 583, 243, 100, 56);

    // ---- scale keyboard and root buttons
    panels.add (R (8, 312, 460, 114));
    keyboard.setBounds (I (16, 316, 444, 82));
    midiButton.setBounds (I (16, 399, 112, 23));
    resetScaleButton.setBounds (I (336, 399, 124, 23));

    panels.add (R (476, 312, 316, 114));
    hdrRoot.setBounds (I (484, 315, 300, 16));
    for (int i = 0; i < rootButtons.size(); ++i)
    {
        const int col = i % 6, row = i / 6;
        rootButtons[i]->setBounds (I (483 + col * 51, 334 + row * 27, 47, 24));
    }

    // ---- vocal range, reference, scale/monitor and key detection
    panels.add (R (8, 432, 242, 60));
    hdrRange.setBounds (I (15, 434, 226, 13));
    for (int i = 0; i < rangeButtons.size(); ++i)
    {
        const int col = i % 4, row = i / 4;
        rangeButtons[i]->setBounds (I (14 + col * 57, 448 + row * 21, 54, 19));
        rangeButtons[i]->setTooltip (rangeNames()[i]);
    }

    panels.add (R (258, 432, 84, 60));
    hdrRef.setBounds (I (265, 434, 70, 13));
    a4.slider.setBounds (I (263, 448, 74, 42));

    panels.add (R (350, 432, 150, 60));
    hdrScale.setBounds (I (357, 434, 136, 12));
    scaleBox.setBounds (I (357, 447, 136, 19));
    lblMonitor.setBounds (I (357, 467, 136, 12));
    monitorBox.setBounds (I (357, 479, 136, 13));

    panels.add (R (508, 432, 284, 60));
    hdrAutoKey.setBounds (I (515, 434, 90, 14));
    listenButton.setBounds (I (606, 433, 82, 20));
    applyKeyButton.setBounds (I (692, 433, 92, 20));
    autoKeyResult.setBounds (I (515, 453, 269, 17));
    autoKeyResult.setFont (Font (FontOptions (12.0f * s, Font::bold)));
    autoKeyInfo.setBounds (I (515, 470, 269, 20));
    autoKeyInfo.setFont (Font (FontOptions (9.5f * s)));
}

