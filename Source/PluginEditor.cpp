/*
  ------------------------------------------------------------------------------
    PluginEditor.cpp

    See PluginEditor.h.

    Author: Olivier Doaré, github.com/odoare
    (c) 2026 Olivier Doaré
    SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-FXME-Commercial
  ------------------------------------------------------------------------------
*/

#include "PluginEditor.h"
#include "RegionPanel.h"
#include "GlobalPanel.h"

using namespace dede;

namespace
{
    const char* const helpBody =
        "Dede splits the incoming signal into frequency regions and gives each "
        "one its own stereo delay, plus a send to a shared reverb.\n\n"
        "Drawing regions:\n"
        "  drag on empty space to draw a new one; shift+drag draws one anywhere,\n"
        "    over other regions too, or click + on a free row of the column\n"
        "  drag a border to move it, drag inside to move the whole band; a border\n"
        "    sticks to another region's for a few pixels, so the two meet exactly\n"
        "  drag the dashed line to set the gate: what rises above it passes\n"
        "  drag the dotted line to set the ceiling: what rises above it is cut\n"
        "    (at the top it is off; the two lines push each other apart)\n"
        "    what the lines do exactly is the region's Dynamics tab: under the\n"
        "    gate an expander (a hard gate by default, with a range), over the\n"
        "    ceiling a compressor, a limiter or a cut (the default), each with\n"
        "    its knee, attack and release; per bin in Spectral, a multiband\n"
        "    compressor / expander in Live. Its Gate and Ceiling switches follow\n"
        "    the lines (off at the end of their range): switching one off parks\n"
        "    its line there, switching it on brings it back where it was\n"
        "  drag the solid line up and down for the gain, the round handle on it\n"
        "    left and right for the pan\n"
        "  select a region (click it, or its row in the column) to show its\n"
        "    settings under the spectrum, where they stay while its lines and\n"
        "    handles are dragged. On the right, always in view, its output:\n"
        "    Dry, Delay and the reverb send. On the left, tabs in signal\n"
        "    order: dynamics;\n"
        "    spectral (pitch in semitones, freeze tonal or wash, held, retriggered\n"
        "    or gated on and off at a synced rate, with a stereo width; blur);\n"
        "    delay;\n"
        "    degrade (saturation, bit-crush, downsample, transpose, a pitch shift\n"
        "    in semitones, and freq shift, every frequency moved by a number of\n"
        "    Hz), each placed before the delay, in its loop, where every repeat\n"
        "    goes through it again (transpose there climbs by its interval at\n"
        "    each repeat, freq shift spirals up or down), or after it)\n"
        "  a region's Dry adds its own band, panned and through the stages placed\n"
        "    before the delay, but not delayed,\n"
        "    on top of the global dry; its reverb send takes Dry and Delay after\n"
        "    their levels\n"
        "  a region's presets (everything but its frequency range) are in the bar\n"
        "    over its output knobs, \"...\" for the browser\n"
        "  ctrl+drag a region to copy it (every setting) and place the copy\n"
        "  a moved region's borders stick to the other regions' borders too\n"
        "  double-click a line (gate, ceiling, gain) or the pan handle to reset\n"
        "    it (the gate and the ceiling to off)\n"
        "  Delete or Backspace removes the selected region\n\n"
        "Region column (one row per slot; click a row to select its region):\n"
        "  x frees the slot: the region is deleted, the slot can be drawn again\n"
        "  On off stops the band feeding the region: its tails ring out\n"
        "  S solos: every region not soloed is silenced (the dry signal is kept)\n"
        "  the bars: how much of the region's energy its gate lets through, then\n"
        "    its output level (left, right), shown even when silenced by a solo\n\n"
        "Delay times read three ways, chosen per region: seconds, a proportion "
        "of a whole note at the host tempo (0.25 is a quarter note), or a "
        "multiple of the period of the last MIDI note received. The panel shows "
        "what each side currently comes to in milliseconds.\n\n"
        "Spectrum view:\n"
        "  wheel zooms the level axis, ctrl+wheel the frequency axis\n"
        "  alt+drag or middle-drag pans, double-click resets (away\n"
        "    from the lines and handles)\n"
        "  the view measures exactly as the gates do (same window size, peak\n"
        "    detector, no averaging), so a trace over a gate line passes it\n"
        "  in the Live engine the gates compare each band's whole level instead:\n"
        "    it shows as a shaded column in each region, topped by a solid line\n"
        "  the hold badge keeps the loudest levels for a while (off, 1, 3, 10 s,\n"
        "    or for good): a thin line over the spectrum, and in Live a dashed\n"
        "    line in each region, to place a gate against the loudest the sound\n"
        "    has been rather than against a moving trace. Changing it starts over\n\n"
        "Under the region rows: the levels of the dry signal, the summed "
        "delays, the reverb return and the output trim, then the output meter "
        "(RMS bars, peak markers held for a second, red over 0 dBFS).\n\n"
        "The gear button opens the global controls: the shared reverb (room, "
        "damping, width), the engine (Spectral, or Live for zero latency), "
        "stereo or mono bands and the pan law, the FFT size, and the size of "
        "the window (for every instance). Its own help "
        "button explains each.";
}

//==============================================================================
DedeAudioProcessorEditor::DedeAudioProcessorEditor (DedeAudioProcessor& p)
    : fxme::ScalableEditor (p, dede::appProperties()), processor (p)
{
    setLookAndFeel (&laf);

    topBar.setAccentColour (theme::accent);
    topBar.setBackgroundColour (theme::topBarBg);
    addAndMakeVisible (topBar);
    addAndMakeVisible (hairlineGlow);   // right after the bar: above it, below the rest

    presetBar.setAccentColour (theme::accent);
    // The bar walks the list; its "..." opens the full browser (saving,
    // renaming, deleting) in a callout under it.
    presetBar.setBrowserButtonVisible (true);
    presetBar.setBrowserSize (320, 380);

    globalButton.setTooltip (tips::bar::global);
    globalButton.onClick = [this] { showGlobalPanel(); };

    infoButton.setColours ({ theme::accent, theme::text, theme::panel, theme::panelLine });
    infoButton.setInfo (theme::displayName, helpBody);
    topBar.setRightControls ({ { &presetBar, 236 },
                               { &globalButton, 24 }, { &infoButton, 22 } });

    fxme::SpectrumDisplay::Colours specColours;
    specColours.plotBackground = theme::plotBack;
    specColours.grid           = theme::grid;
    specColours.gridZero       = theme::gridZero;
    specColours.text           = theme::text;
    specColours.dimText        = theme::dimText;
    specColours.panelLine      = theme::panelLine;
    spectrum.setColours (specColours);
    spectrum.setDbRange (gateFloorDb, gateCeilDb);
    spectrum.sampleRateProvider = [this] { return processor.getSampleRate(); };
    spectrum.addTrace ({ &processor.getInputTap(), theme::trace,
                         [] { return juce::String ("input"); }, 1.4f });

    // The trace has to show exactly what the gates and ceilings compare
    // against, so the view measures the way the splitter does:
    //  - the same window size (followed in timerCallback when it changes);
    //  - peak detector: where many bins share one point (the highs), the
    //    point shows the loudest, so the trace is over a gate line exactly
    //    when some bin there passes it (an average would draw a passing tone
    //    under the line);
    //  - no temporal averaging: the gate reacts to each frame as it is.
    // All three are locked, so they cannot drift from the DSP from the GUI.
    // The window is the same too (periodic Hann) and the dB scale is the
    // splitter's (FxmeTools' CoreSplitterTests pins that the analyser reads a
    // tone at exactly the gate's level).
    spectrum.setFftOrder (processor.getFftOrder());
    spectrum.setFftSizeLocked (true);
    {
        auto view = spectrum.getViewState();
        view.mode = fxme::SpectrumDisplay::Mode::peak;
        view.averaging = false;
        // Held maxima on by default: they are what a gate is best placed
        // against. The "hold" badge changes it (off, 1, 3, 10 s, for good).
        view.holdSeconds = 3.0f;
        spectrum.setViewState (view);
        spectrum.setMeasurementLocked (true);
    }

    spectrum.setNumRegions (maxRegions);
    spectrum.setGainRange (minGainDb, maxGainDb);
    spectrum.setGateRange (gateFloorDb, gateCeilDb);
    spectrum.setCeilingRange (gateFloorDb, gateCeilDb);
    spectrum.setCeilingEnabled (true);

    // A dragged border sticks to a neighbour's for a few pixels, so regions
    // can be made to meet exactly.
    spectrum.setEdgeSnapPixels (8.0f);
    wireRegionEditor();
    refreshRegionsFromParameters (true);
    addAndMakeVisible (spectrum);
    addAndMakeVisible (column);
    addAndMakeVisible (outputMeter);

    setUpKnob (dryKnob,      theme::accent);
    setUpKnob (wetKnob,      theme::accent);
    setUpKnob (revLevelKnob, theme::specViolet);
    setUpKnob (outKnob,      theme::accent);

    dryKnob.setTooltip (tips::bar::dry);
    wetKnob.setTooltip (tips::bar::delays);
    revLevelKnob.setTooltip (tips::bar::reverb);
    outKnob.setTooltip (tips::bar::output);

    processor.getPresetManager().addChangeListener (this);
    startTimerHz (20);

    setResizable (true, true);
    const int dockMinWidth = 3 * theme::margin + theme::regionColumnWidth + RegionPanel::minimumWidth();
    setResizeLimits (juce::jmax (theme::minEditorWidth, dockMinWidth), theme::minEditorHeight, 2400, 1600);
    setSize (theme::defaultWidth, theme::defaultHeight);

    // Dede's icon in the top bar's free space; it and the company logo open
    // the splash, which then waits for a click (time to follow the link).
    topBar.setDecoration (assetImage ("icont_png"));
    topBar.onLogoClicked = [this] { splash.show (-1); };

    splash.setImage (assetImage ("splash_jpg"));
    splash.setLink ("fx-mechanics.com", juce::URL ("https://fx-mechanics.com"), logoImage());
    splash.setLinkColour (theme::accent);
    addChildComponent (splash);
    splash.setBounds (getLocalBounds());
    if (processor.takeFirstSplash())
        splash.show (3000);
}

DedeAudioProcessorEditor::~DedeAudioProcessorEditor()
{
    stopTimer();
    regionPanel.reset();
    processor.getPresetManager().removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void DedeAudioProcessorEditor::setUpKnob (fxme::FxmeSlider& knob, juce::Colour accent)
{
    knob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    knob.setShowLabel (true);
    theme::styleKnob (knob, accent);
    addAndMakeVisible (knob);
}

//==============================================================================
void DedeAudioProcessorEditor::setParameter (const juce::String& id, float value)
{
    if (auto* p = processor.getAPVTS().getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

int DedeAudioProcessorEditor::findFreeSlot() const
{
    for (int i = 0; i < maxRegions; ++i)
        if (auto* p = processor.getAPVTS().getRawParameterValue (ids::region (i, ids::rgOn)))
            if (p->load() <= 0.5f)
                return i;

    return -1;
}

fxme::SpectrumRegionEditor::Region
DedeAudioProcessorEditor::regionFromParameters (int slot) const
{
    auto& apvts = processor.getAPVTS();
    const auto value = [&apvts, slot] (const char* suffix)
    {
        auto* p = apvts.getRawParameterValue (ids::region (slot, suffix));
        return p != nullptr ? p->load() : 0.0f;
    };

    const float a = value (ids::rgFLo), b = value (ids::rgFHi);

    fxme::SpectrumRegionEditor::Region r;
    r.active = value (ids::rgOn) > 0.5f;
    r.lowHz  = juce::jmin (a, b);
    r.highHz = juce::jmax (a, b);
    r.gateDb = value (ids::rgGate);
    r.ceilingDb = value (ids::rgCeil);
    r.gainDb = value (ids::rgGain);
    r.pan    = value (ids::rgPan);
    // A region that is off, or silenced by another's solo, is drawn
    // dimmed: desaturated and darker (the view sets its own alphas, so the
    // colour itself has to change).
    const bool heard = ! anySoloed() || value (ids::rgSolo) > 0.5f;
    const bool fed   = value (ids::rgActive) > 0.5f;
    r.colour = heard && fed ? theme::regionColour (slot)
                            : theme::regionColour (slot).withMultipliedSaturation (0.35f)
                                                         .withMultipliedBrightness (0.55f);
    r.label  = juce::String (slot + 1);
    return r;
}

void DedeAudioProcessorEditor::refreshRegionsFromParameters (bool force)
{
    for (int i = 0; i < maxRegions; ++i)
    {
        const auto r = regionFromParameters (i);
        const auto& shown = shownRegions[i];

        const auto same = [] (float a, float b) { return juce::approximatelyEqual (a, b); };

        const bool changed = force
            || r.active != shown.active
            || ! same (r.lowHz,  shown.lowHz)
            || ! same (r.highHz, shown.highHz)
            || ! same (r.gateDb, shown.gateDb)
            || ! same (r.ceilingDb, shown.ceilingDb)
            || ! same (r.gainDb, shown.gainDb)
            || ! same (r.pan,    shown.pan)
            || r.colour != shown.colour;

        if (! changed)
            continue;

        shownRegions[i] = r;
        spectrum.setRegion (i, r);
    }
}

void DedeAudioProcessorEditor::beginGesture (int slot,
                                             fxme::SpectrumRegionEditor::Handle handle,
                                             bool begin)
{
    using Handle = fxme::SpectrumRegionEditor::Handle;

    // The parameters a handle writes to, so a drag is bracketed as one host
    // automation gesture on exactly those.
    std::vector<const char*> touched;
    switch (handle)
    {
        case Handle::leftEdge:  touched = { ids::rgFLo }; break;
        case Handle::rightEdge: touched = { ids::rgFHi }; break;
        // Either level line can push the other along, so a drag of one is a
        // gesture on both.
        case Handle::gate:
        case Handle::ceiling:   touched = { ids::rgGate, ids::rgCeil }; break;
        case Handle::gain:      touched = { ids::rgGain }; break;
        case Handle::pan:       touched = { ids::rgPan }; break;
        case Handle::body:      touched = { ids::rgFLo, ids::rgFHi }; break;
        case Handle::none:
        default:                return;
    }

    for (auto* suffix : touched)
        if (auto* p = processor.getAPVTS().getParameter (ids::region (slot, suffix)))
            begin ? p->beginChangeGesture() : p->endChangeGesture();
}

void DedeAudioProcessorEditor::wireRegionEditor()
{
    using Region = fxme::SpectrumRegionEditor::Region;
    using Handle = fxme::SpectrumRegionEditor::Handle;

    spectrum.onRegionChanged = [this] (int slot, const Region& r)
    {
        setParameter (ids::region (slot, ids::rgFLo),  r.lowHz);
        setParameter (ids::region (slot, ids::rgFHi),  r.highHz);
        setParameter (ids::region (slot, ids::rgGate), r.gateDb);
        setParameter (ids::region (slot, ids::rgCeil), r.ceilingDb);
        setParameter (ids::region (slot, ids::rgGain), r.gainDb);
        setParameter (ids::region (slot, ids::rgPan),  r.pan);
        shownRegions[slot] = r;
    };

    spectrum.onRegionCreate = [this] (float lowHz, float highHz)
    {
        const int slot = findFreeSlot();
        if (slot >= 0)
            createRegion (slot, lowHz, highHz);
        return slot;
    };

    spectrum.onRegionDelete = [this] (int slot) { freeSlot (slot); };

    spectrum.onRegionDuplicate = [this] (int source) { return duplicateRegion (source); };

    // A double click on a line or the pan handle: back to the parameter's
    // default (for the gate and the ceiling that is off, at the end of the
    // range).
    spectrum.onHandleDoubleClicked = [this] (int slot, Handle handle)
    {
        const char* suffix = handle == Handle::gate    ? ids::rgGate
                           : handle == Handle::ceiling ? ids::rgCeil
                           : handle == Handle::gain    ? ids::rgGain
                           : handle == Handle::pan     ? ids::rgPan : nullptr;
        if (suffix == nullptr)
            return;

        if (auto* p = processor.getAPVTS().getParameter (ids::region (slot, suffix)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
        refreshRegionsFromParameters (false);
    };

    // The column and the view share the selection both ways.
    // The column, the view and the dock share the selection.
    spectrum.onSelectionChanged = [this] (int slot)
    {
        column.setSelectedRow (slot);
        showRegion (slot);
    };
    column.onRowClicked = [this] (int slot)
    {
        spectrum.setSelectedRegion (slot);
        spectrum.grabKeyboardFocus();          // so Delete acts on it at once
    };
    column.onFreeClicked = [this] (int slot) { freeSlot (slot); };

    // The column's + on a free row: an octave in the middle of the view (on
    // the log axis), selected at once so its borders can be dragged even
    // where it lands inside another region.
    column.onCreateClicked = [this] (int slot)
    {
        const float lo = spectrum.getViewLowHz(), hi = spectrum.getViewHighHz();
        const float centre = std::sqrt (lo * hi);
        const float half = juce::jmin (std::sqrt (2.0f), std::sqrt (hi / lo));
        createRegion (slot, juce::jmax (lo, centre / half), juce::jmin (hi, centre * half));
        spectrum.setSelectedRegion (slot);
        spectrum.grabKeyboardFocus();
    };

    spectrum.onDragStart = [this] (int slot, Handle handle) { beginGesture (slot, handle, true); };
    spectrum.onDragEnd   = [this] (int slot, Handle handle) { beginGesture (slot, handle, false); };
}

void DedeAudioProcessorEditor::createRegion (int slot, float lowHz, float highHz)
{
    // A new region starts from every default (gate and ceiling off, 0 dB,
    // centred, its own band at 0 dB, no delay, every effect off): the band
    // the user drew is the only thing they have expressed an opinion about.
    // The slot may hold an earlier region's settings, or a preset's.
    resetSlotToDefaults (slot);
    setParameter (ids::region (slot, ids::rgFLo), lowHz);
    setParameter (ids::region (slot, ids::rgFHi), highHz);
    setParameter (ids::region (slot, ids::rgOn),  1.0f);

    refreshRegionsFromParameters (true);
}

void DedeAudioProcessorEditor::resetSlotToDefaults (int slot)
{
    // "on" is left to the caller, to be set once the rest is in place.
    const auto prefix = ids::region (slot, "");
    for (auto* param : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (ranged->getParameterID().startsWith (prefix)
                && ranged->getParameterID() != ids::region (slot, ids::rgOn))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());

    // The defaults are no region preset.
    processor.getRegionPresets (slot).setCurrentPreset ({}, false, false);
}

int DedeAudioProcessorEditor::duplicateRegion (int source)
{
    const int copy = findFreeSlot();
    if (copy < 0 || ! juce::isPositiveAndBelow (source, maxRegions))
        return -1;

    // Every parameter of the source slot, by its suffix, except solo (a
    // listening aid, not a setting) and "on" (set last, once the copy is
    // complete, so the slot is never in use half-copied).
    const auto sourcePrefix = ids::region (source, "");
    for (auto* param : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
        if (ranged == nullptr || ! ranged->getParameterID().startsWith (sourcePrefix))
            continue;

        const auto suffix = ranged->getParameterID().substring (sourcePrefix.length());
        if (suffix == ids::rgSolo || suffix == ids::rgOn)
            continue;

        if (auto* target = processor.getAPVTS().getParameter (ids::region (copy, suffix.toRawUTF8())))
            target->setValueNotifyingHost (ranged->getValue());
    }

    // The copy shows the original's region preset, modified or not as the
    // original is.
    auto& from = processor.getRegionPresets (source);
    processor.getRegionPresets (copy).setCurrentPreset (from.getCurrentPresetName(),
                                                        from.currentPresetIsFactory(), from.isDirty());

    setParameter (ids::region (copy, ids::rgOn), 1.0f);
    refreshRegionsFromParameters (true);
    return copy;
}

void DedeAudioProcessorEditor::freeSlot (int slot)
{
    if (spectrum.getSelectedRegion() == slot)
        spectrum.setSelectedRegion (-1);

    setParameter (ids::region (slot, ids::rgOn), 0.0f);
    refreshRegionsFromParameters (true);
}

bool DedeAudioProcessorEditor::anySoloed() const
{
    auto& apvts = processor.getAPVTS();
    for (int i = 0; i < maxRegions; ++i)
    {
        auto* on   = apvts.getRawParameterValue (ids::region (i, ids::rgOn));
        auto* solo = apvts.getRawParameterValue (ids::region (i, ids::rgSolo));
        if (on != nullptr && solo != nullptr && on->load() > 0.5f && solo->load() > 0.5f)
            return true;
    }
    return false;
}

void DedeAudioProcessorEditor::showRegion (int slot)
{
    if (! juce::isPositiveAndBelow (slot, maxRegions))
        slot = -1;

    if (slot == (regionPanel != nullptr ? regionPanel->getSlot() : -1))
        return;

    regionPanel.reset();
    if (slot >= 0)
    {
        regionPanel = std::make_unique<RegionPanel> (processor, slot, regionSession);
        addAndMakeVisible (*regionPanel);
        regionPanel->setBounds (dockArea);
    }

    repaint (dockArea);
}

void DedeAudioProcessorEditor::showGlobalPanel()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<GlobalPanel> (processor),
                                            getLocalArea (&topBar,
                                                          globalButton.getBounds().toFloat())
                                                .toNearestInt(),
                                            this);
}

//==============================================================================
void DedeAudioProcessorEditor::timerCallback()
{
    refreshRegionsFromParameters (false);

    // The view drops the selection by itself when the selected region goes
    // away under it (a preset load, automation of its slot), without a word.
    const int selected = spectrum.getSelectedRegion();
    if (selected != (regionPanel != nullptr ? regionPanel->getSlot() : -1))
    {
        column.setSelectedRow (selected);
        showRegion (selected);
    }

    // Follow the splitter's window once a new FFT size has been applied (it
    // is applied asynchronously, so poll what the processor actually runs).
    const int order = processor.getFftOrder();
    if (order != spectrum.getFftOrder())
        spectrum.setFftOrder (order);

    // The live engine's gates compare each band's level, which sums every
    // bin of the band and so sits above the trace for anything noisy: show it
    // in each region, so the lines are set against what they are compared to.
    const bool live = processor.isLiveEngine();
    spectrum.setLevelMarkersEnabled (live);
    if (live)
        for (int i = 0; i < maxRegions; ++i)
            spectrum.setRegionLevel (i, processor.getBandLevelDb (i),
                                     processor.takeBandPeakLevelDb (i));
}

void DedeAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // Loading a preset can move every region at once, so the view is rebuilt
    // from the parameters rather than merely repainted.
    refreshRegionsFromParameters (true);
    repaint();
}

juce::Image DedeAudioProcessorEditor::assetImage (const char* resourceName)
{
   #if DEDE_HAS_BINARY_DATA
    int size = 0;
    if (const char* data = BinaryData::getNamedResource (resourceName, size))
        return juce::ImageCache::getFromMemory (data, size);
   #else
    juce::ignoreUnused (resourceName);
   #endif
    return {};
}

juce::Image DedeAudioProcessorEditor::logoImage()
{
   #if DEDE_HAS_BINARY_DATA
    return juce::ImageCache::getFromMemory (BinaryData::logo686_png, BinaryData::logo686_pngSize);
   #else
    return {};
   #endif
}

void DedeAudioProcessorEditor::paint (juce::Graphics& g)
{
    theme::paintBackground (g, getLocalBounds().toFloat());

    // The dock with no region selected: what to do to fill it.
    if (regionPanel == nullptr && ! dockArea.isEmpty())
    {
        const auto dock = dockArea.toFloat();
        g.setColour (theme::panel.withAlpha (0.6f));
        g.fillRoundedRectangle (dock, 5.0f);
        g.setColour (theme::panelLine);
        g.drawRoundedRectangle (dock.reduced (0.5f), 5.0f, 1.0f);

        g.setColour (theme::dimText);
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText ("Select a region (on the spectrum or in the column) to edit it here, "
                    "or drag on empty space (shift+drag anywhere) to draw one",
                    dockArea.reduced (16), juce::Justification::centred);
    }
}

void DedeAudioProcessorEditor::HairlineGlow::paint (juce::Graphics& g)
{
    // The line itself, 1.5 px thick, is exactly the top bar's own hairline
    // (drawn over, brighter): the component starts `above` + 0.5 px above it.
    // The glow fades away on each side.
    const float lineY = (float) above + 0.5f;
    const float width = (float) getWidth();

    g.setGradientFill (juce::ColourGradient (theme::accent.withAlpha (0.0f), 0.0f, 0.0f,
                                             theme::accent.withAlpha (0.22f), 0.0f, lineY, false));
    g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, width, lineY));

    g.setGradientFill (juce::ColourGradient (theme::accent.withAlpha (0.30f), 0.0f, lineY + 1.5f,
                                             theme::accent.withAlpha (0.0f), 0.0f, lineY + 1.5f + (float) below, false));
    g.fillRect (juce::Rectangle<float> (0.0f, lineY + 1.5f, width, (float) below));

    g.setColour (theme::accent.withAlpha (0.9f));
    g.fillRect (juce::Rectangle<float> (0.0f, lineY, width, 1.5f));
}

void DedeAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    topBar.setBounds (area.removeFromTop (theme::topBarHeight));

    // The top bar's hairline is its bottom 1.5 px.
    const int lineY = topBar.getBottom() - 2;
    hairlineGlow.setBounds (0, lineY - HairlineGlow::above, getWidth(),
                            HairlineGlow::above + 2 + HairlineGlow::below);

    area.reduce (theme::margin, theme::margin);

    // The left column, top to bottom: the region rows, which take whatever
    // height the knobs and the meter leave, the four level knobs in a 2 x 2
    // grid, and the output meter at the very bottom.
    auto left = area.removeFromLeft (theme::regionColumnWidth);
    area.removeFromLeft (theme::margin);

    // The selected region's settings, docked under the spectrum.
    dockArea = area.removeFromBottom (RegionPanel::preferredHeight());
    area.removeFromBottom (theme::margin);
    spectrum.setBounds (area);
    if (regionPanel != nullptr)
        regionPanel->setBounds (dockArea);

    splash.setBounds (getLocalBounds());

    outputMeter.setBounds (left.removeFromBottom (OutputMeter::preferredHeight));
    left.removeFromBottom (theme::margin);

    auto knobs = left.removeFromBottom (2 * theme::levelKnobHeight);
    left.removeFromBottom (theme::margin);
    column.setBounds (left);

    const int knobW = knobs.getWidth() / 2;
    fxme::FxmeSlider* const grid[] { &dryKnob, &wetKnob, &revLevelKnob, &outKnob };
    for (int i = 0; i < 4; ++i)
        grid[i]->setBounds (juce::Rectangle<int> (knobs.getX() + (i % 2) * knobW,
                                                  knobs.getY() + (i / 2) * theme::levelKnobHeight,
                                                  knobW, theme::levelKnobHeight).reduced (4));
}
