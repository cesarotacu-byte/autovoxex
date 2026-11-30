#include "PluginEditor.h"

#include <deque>

using namespace avx;

namespace
{
constexpr int kDesignW = 1000, kDesignH = 640;

//==============================================================================
namespace col
{
const juce::Colour bgTop     (0xff090412);
const juce::Colour bgBottom  (0xff1d0a38);
const juce::Colour panelTop  (0xff1a0d2f);
const juce::Colour panelBot  (0xff110920);
const juce::Colour scope     (0xff0a0516);
const juce::Colour magenta   (0xffff2fd0);
const juce::Colour cyan      (0xff1de9ff);
const juce::Colour violet    (0xff9a6bff);
const juce::Colour lime      (0xffb6ff3b);
const juce::Colour text      (0xffeee6ff);
const juce::Colour dim       (0xff8f81b8);
const juce::Colour track     (0xff2c1c49);
}

const char* const kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::String noteName (int midi)
{
    const int pc = ((midi % 12) + 12) % 12;
    return juce::String (kNoteNames[pc]) + juce::String (midi / 12 - 1);
}

juce::Font uiFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
//  Estilo neon
class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId,       col::text);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,  col::magenta.withAlpha (0.4f));

        setColour (juce::ComboBox::backgroundColourId, col::scope);
        setColour (juce::ComboBox::textColourId,       col::text);
        setColour (juce::ComboBox::outlineColourId,    col::violet.withAlpha (0.6f));
        setColour (juce::ComboBox::arrowColourId,      col::cyan);

        setColour (juce::PopupMenu::backgroundColourId,            col::panelBot);
        setColour (juce::PopupMenu::textColourId,                  col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::magenta.withAlpha (0.55f));
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);

        setColour (juce::Label::textColourId, col::text);
    }

    juce::Font getLabelFont (juce::Label&) override       { return uiFont (12.5f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (13.0f, true); }
    juce::Font getPopupMenuFont() override                { return uiFont (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (12.5f, true); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float d = juce::jmin (area.getWidth(), area.getHeight());
        const auto  c = area.getCentre();
        const float radius = d * 0.5f;
        const float arcR = radius - 3.0f;
        const float angle = startAngle + pos * (endAngle - startAngle);
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

        juce::Path trackPath;
        trackPath.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (col::track);
        g.strokePath (trackPath, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (pos > 0.002f)
        {
            juce::Path v;
            v.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);

            const float widths[3] = { 11.0f, 8.0f, 5.5f };
            const float alphas[3] = { 0.07f, 0.12f, 0.2f };
            for (int i = 0; i < 3; ++i)
            {
                g.setColour (accent.withAlpha (alphas[i]));
                g.strokePath (v, juce::PathStrokeType (widths[i], juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (accent);
            g.strokePath (v, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const auto body = juce::Rectangle<float> (d, d).withCentre (c).reduced (9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2860), body.getX(), body.getY(),
                                                 juce::Colour (0xff120a22), body.getX(), body.getBottom(), false));
        g.fillEllipse (body);
        g.setColour (accent.withAlpha (0.35f));
        g.drawEllipse (body, 1.2f);

        juce::Path pointer;
        const float len = body.getHeight() * 0.3f;
        pointer.addRoundedRectangle (-1.6f, -body.getHeight() * 0.5f + 4.0f, 3.2f, len, 1.6f);
        g.setColour (juce::Colours::white);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (r, 6.0f, 1.2f);

        juce::Path arrow;
        const float ax = (float) w - 15.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4.5f, ay - 2.0f, ax + 4.5f, ay - 2.0f, ax, ay + 3.5f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        const auto accent = on ? col::magenta : col::cyan;

        if (on)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillRoundedRectangle (r.expanded (1.5f), 8.0f);
        }
        g.setColour (on ? accent.withAlpha (0.35f) : col::scope.brighter (down ? 0.25f : highlighted ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (accent.withAlpha (highlighted || on ? 1.0f : 0.65f));
        g.drawRoundedRectangle (r, 6.0f, 1.3f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.getToggleState() ? juce::Colours::white : col::cyan);
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};

//==============================================================================
//  Mando con titulo
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const char* paramId, const juce::String& titleText, juce::Colour accent)
        : title (titleText)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setMouseDragSensitivity (180);
        addAndMakeVisible (slider);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::dim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (title, getLocalBounds().removeFromTop (15), juce::Justification::centred);
    }

    void resized() override { slider.setBounds (getLocalBounds().withTrimmedTop (14)); }

private:
    juce::String title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
//  Medidor vertical (valor normalizado 0..1)
class MeterBar : public juce::Component
{
public:
    MeterBar (const juce::String& labelText, bool fromTopToBottom) : label (labelText), fromTop (fromTopToBottom) {}

    void setValue (float v)
    {
        v = juce::jlimit (0.0f, 1.0f, v);
        if (std::abs (v - value) > 0.002f) { value = v; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto txt = b.removeFromBottom (13.0f);
        auto bar = b.reduced (1.0f);

        g.setColour (col::scope);
        g.fillRoundedRectangle (bar, 3.0f);

        const float h = bar.getHeight() * value;
        auto fill = fromTop ? bar.withHeight (h) : bar.withTop (bar.getBottom() - h);
        if (h > 0.5f)
        {
            g.setGradientFill (juce::ColourGradient (col::magenta, bar.getX(), bar.getY(),
                                                     col::cyan, bar.getX(), bar.getBottom(), false));
            g.fillRoundedRectangle (fill, 3.0f);
        }
        g.setColour (col::violet.withAlpha (0.45f));
        g.drawRoundedRectangle (bar, 3.0f, 1.0f);

        g.setColour (col::dim);
        g.setFont (uiFont (9.5f, true));
        g.drawText (label, txt, juce::Justification::centred);
    }

private:
    juce::String label;
    bool fromTop;
    float value = 0.0f;
};

//==============================================================================
//  Visor de afinacion: voz original (cian) y voz corregida (magenta) sobre las notas de la escala
class PitchView : public juce::Component
{
public:
    void setScale (int rootNote, int scaleIndex) { root = rootNote; scaleIdx = scaleIndex; }

    void push (float detected, float corrected)
    {
        histDet.push_back (detected);
        histCor.push_back (corrected);
        while (histDet.size() > kPoints) { histDet.pop_front(); histCor.pop_front(); }

        if (detected > 0.0f)
        {
            lastDetected = detected;
            lastCorrected = corrected;
            hasVoice = true;
            if (! viewInitialised) { viewCentre = detected; viewInitialised = true; }
            viewCentre += 0.06f * (detected - viewCentre);
        }
        else
            hasVoice = false;

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::scope);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (col::violet.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        const auto area = b.reduced (6.0f);
        const float infoW = 96.0f, labelW = 32.0f;
        const auto plot = area.withTrimmedLeft (labelW).withTrimmedRight (infoW);

        constexpr float span = 24.0f;
        const float lo = juce::jmax (36.0f, viewCentre - span * 0.5f);
        const float rowH = plot.getHeight() / span;
        auto yOf = [&] (float midi) { return plot.getBottom() - (midi - lo) / span * plot.getHeight(); };

        const unsigned mask = avx::scaleMask (scaleIdx);

        // --- filas de notas -------------------------------------------------------
        float lastLabelY = 1.0e9f;
        for (int n = (int) std::floor (lo) - 1; n <= (int) std::ceil (lo + span) + 1; ++n)
        {
            const int deg = (((n - root) % 12) + 12) % 12;
            const bool inScale = (mask & (1u << deg)) != 0;
            const float yc = yOf ((float) n);
            const auto row = juce::Rectangle<float> (plot.getX(), yc - rowH * 0.5f, plot.getWidth(), rowH);
            const auto clipped = row.getIntersection (plot);
            if (clipped.isEmpty()) continue;

            if (inScale)
            {
                g.setColour ((deg == 0 ? col::magenta : col::violet).withAlpha (deg == 0 ? 0.22f : 0.12f));
                g.fillRect (clipped);
                g.setColour ((deg == 0 ? col::magenta : col::violet).withAlpha (0.35f));
                g.drawHorizontalLine ((int) yc, plot.getX(), plot.getRight());

                // la etiqueta se omite si pisaria a la anterior (semitonos contiguos de la escala)
                if (yc > plot.getY() + 4.0f && yc < plot.getBottom() - 4.0f && lastLabelY - yc >= 11.0f)
                {
                    lastLabelY = yc;
                    g.setColour (deg == 0 ? col::magenta : col::dim);
                    g.setFont (uiFont (10.0f, deg == 0));
                    g.drawText (noteName (n), juce::Rectangle<float> (area.getX(), yc - 7.0f, labelW - 3.0f, 14.0f),
                                juce::Justification::centredRight);
                }
            }
        }

        // --- trazas --------------------------------------------------------------
        g.saveState();
        g.reduceClipRegion (plot.toNearestInt());

        auto drawTrace = [&] (const std::deque<float>& h, juce::Colour c, float width, bool glow)
        {
            juce::Path path;
            bool pen = false;
            const int count = (int) h.size();
            for (int i = 0; i < count; ++i)
            {
                const float v = h[(size_t) i];
                if (v <= 0.0f) { pen = false; continue; }
                const float x = plot.getX() + (float) i / (float) (kPoints - 1) * plot.getWidth()
                                + plot.getWidth() * (1.0f - (float) count / (float) kPoints);
                const float y = yOf (v);
                if (! pen) { path.startNewSubPath (x, y); pen = true; }
                else         path.lineTo (x, y);
            }
            if (glow)
            {
                g.setColour (c.withAlpha (0.12f)); g.strokePath (path, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (c.withAlpha (0.25f)); g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (c);
            g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };

        drawTrace (histDet, col::cyan.withAlpha (0.75f), 1.4f, false);
        drawTrace (histCor, col::magenta, 2.4f, true);
        g.restoreState();

        // --- informacion numerica ------------------------------------------------------
        auto info = area.withLeft (plot.getRight() + 8.0f);
        g.setColour (col::dim);
        g.setFont (uiFont (9.5f, true));
        g.drawText ("SALIDA", info.removeFromTop (12.0f), juce::Justification::centred);

        if (hasVoice)
        {
            const int outNote = (int) std::lround (lastCorrected);
            g.setColour (col::magenta);
            g.setFont (uiFont (30.0f, true));
            g.drawText (noteName (outNote), info.removeFromTop (38.0f), juce::Justification::centred);

            const int inNote = (int) std::lround (lastDetected);
            const int cents  = (int) std::lround ((lastDetected - (float) inNote) * 100.0f);
            info.removeFromTop (8.0f);
            g.setColour (col::dim);
            g.setFont (uiFont (9.5f, true));
            g.drawText ("ENTRADA", info.removeFromTop (12.0f), juce::Justification::centred);
            g.setColour (col::cyan);
            g.setFont (uiFont (15.0f, true));
            g.drawText (noteName (inNote), info.removeFromTop (20.0f), juce::Justification::centred);
            g.setColour (std::abs (cents) > 25 ? col::lime : col::dim);
            g.setFont (uiFont (11.5f));
            g.drawText ((cents > 0 ? "+" : "") + juce::String (cents) + " ct", info.removeFromTop (16.0f), juce::Justification::centred);
        }
        else
        {
            g.setColour (col::dim.withAlpha (0.6f));
            g.setFont (uiFont (26.0f, true));
            g.drawText ("--", info.removeFromTop (38.0f), juce::Justification::centred);
            info.removeFromTop (8.0f);
            g.setFont (uiFont (11.0f));
            g.drawFittedText (T ("sin voz"), info.removeFromTop (30).toNearestInt(), juce::Justification::centredTop, 1);
        }
    }

private:
    static constexpr size_t kPoints = 200;
    std::deque<float> histDet, histCor;
    float lastDetected = 0.0f, lastCorrected = 0.0f, viewCentre = 57.0f;
    bool hasVoice = false, viewInitialised = false;
    int root = 0, scaleIdx = 0;
};

#if AUTOVOXEX_DEMO
//==============================================================================
//  Cartel que tapa el plugin cuando termina la prueba
class ExpiredOverlay : public juce::Component
{
public:
    ExpiredOverlay()
    {
        buy.setButtonText (T ("COMPRAR LA VERSIÓN COMPLETA"));
        buy.setToggleState (true, juce::dontSendNotification);          // aspecto magenta
        buy.onClick = [] { juce::URL (AUTOVOXEX_BUY_URL).launchInDefaultBrowser(); };
        addAndMakeVisible (buy);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bgTop.withAlpha (0.95f));

        g.setGradientFill (juce::ColourGradient (col::magenta, 0.0f, 200.0f, col::cyan, (float) getWidth(), 260.0f, false));
        g.setFont (uiFont (54.0f, true));
        g.drawText (T ("PRUEBA TERMINADA"), 0, 190, getWidth(), 70, juce::Justification::centred);

        g.setColour (col::text);
        g.setFont (uiFont (17.0f));
        g.drawFittedText (T ("Los 3 días de prueba de AutoVoxEx han terminado.\n"
                             "Compra la versión completa para seguir usándolo: tus proyectos se abrirán igual."),
                          juce::Rectangle<int> (180, 275, getWidth() - 360, 70), juce::Justification::centred, 3);
    }

    void resized() override
    {
        buy.setBounds (getLocalBounds().withSizeKeepingCentre (340, 46).translated (0, 90));
    }

private:
    juce::TextButton buy;
};
#endif

} // namespace

//==============================================================================
//  Contenido (1000 x 640)
class EditorContent : public juce::Component, private juce::Timer
{
public:
    explicit EditorContent (AutoVoxExProcessor& proc)
        : processor (proc),
          kTune   (proc.apvts, pid::tune,    T ("AFINACIÓN"), col::magenta),
          kSpeed  (proc.apvts, pid::speed,   "VELOCIDAD",     col::magenta),
          kGate   (proc.apvts, pid::gate,    "GATE",          col::cyan),
          kHpf    (proc.apvts, pid::hpf,     "GRAVES",        col::cyan),
          kDeess  (proc.apvts, pid::deess,   "DE-ESSER",      col::cyan),
          kComp   (proc.apvts, pid::comp,    T ("COMPRESIÓN"), col::cyan),
          kBody   (proc.apvts, pid::body,    "CUERPO",        col::violet),
          kPres   (proc.apvts, pid::pres,    "PRESENCIA",     col::violet),
          kAir    (proc.apvts, pid::air,     "AIRE",          col::violet),
          kDrive  (proc.apvts, pid::drive,   "CALOR",         col::magenta),
          kDouble (proc.apvts, pid::doubler, "DOBLE",         col::lime),
          kEcho   (proc.apvts, pid::echo,    "ECO",           col::lime),
          kEchoFb (proc.apvts, pid::echoFb,  "REPETICIONES",  col::lime),
          kRev    (proc.apvts, pid::reverb,  "REVERB",        col::cyan),
          kRevSz  (proc.apvts, pid::revSize, T ("TAMAÑO"),    col::cyan),
          kRevPre (proc.apvts, pid::revPre,  "PRE-DELAY",     col::cyan),
          kOut    (proc.apvts, pid::out,     "SALIDA",        col::magenta),
          meterIn ("IN", false), meterOut ("OUT", false), meterGr ("GR", true)
    {
        setLookAndFeel (&laf);

        for (auto* k : { &kTune, &kSpeed, &kGate, &kHpf, &kDeess, &kComp, &kBody, &kPres, &kAir, &kDrive,
                         &kDouble, &kEcho, &kEchoFb, &kRev, &kRevSz, &kRevPre, &kOut })
            addAndMakeVisible (*k);

        for (auto* m : { &meterIn, &meterOut, &meterGr })
            addAndMakeVisible (*m);

        addAndMakeVisible (pitchView);

        keyBox.addItemList (keyNames(), 1);
        scaleBox.addItemList (scaleNames(), 1);
        echoDivBox.addItemList (echoDivNames(), 1);
        for (auto* c : { &keyBox, &scaleBox, &echoDivBox })
            addAndMakeVisible (*c);

        keyAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, pid::key, keyBox);
        scaleAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, pid::scale, scaleBox);
        echoDivAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, pid::echoDiv, echoDivBox);

        presetBox.setTextWhenNothingSelected ("PRESETS");
        for (size_t i = 0; i < presets().size(); ++i)
            presetBox.addItem (T (presets()[i].name), (int) i + 1);
        presetBox.onChange = [this] { processor.applyPreset (presetBox.getSelectedId() - 1); };
        addAndMakeVisible (presetBox);

        learnButton.setButtonText (T ("ESCUCHAR TONALIDAD"));
        learnButton.onClick = [this] { toggleLearning(); };
        addAndMakeVisible (learnButton);

        learnStatus.setJustificationType (juce::Justification::centred);
        learnStatus.setFont (uiFont (11.0f));
        learnStatus.setColour (juce::Label::textColourId, col::dim);
        learnStatus.setText (T ("Reproduce la voz y pulsa para detectar la tonalidad"), juce::dontSendNotification);
        addAndMakeVisible (learnStatus);

       #if AUTOVOXEX_DEMO
        trialLabel.setJustificationType (juce::Justification::centred);
        trialLabel.setFont (uiFont (11.5f, true));
        trialLabel.setColour (juce::Label::textColourId, col::lime);
        addAndMakeVisible (trialLabel);
        addChildComponent (overlay);
       #endif

        setSize (kDesignW, kDesignH);
       #if AUTOVOXEX_DEMO
        updateTrialUi();
       #endif
        startTimerHz (30);
    }

    ~EditorContent() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    //--------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();

        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, all.getHeight(), false));
        g.fillRect (all);

        // resplandores de fondo
        g.setGradientFill (juce::ColourGradient (col::magenta.withAlpha (0.16f), 120.0f, 20.0f, col::magenta.withAlpha (0.0f), 120.0f, 380.0f, true));
        g.fillRect (all);
        g.setGradientFill (juce::ColourGradient (col::cyan.withAlpha (0.12f), 930.0f, 620.0f, col::cyan.withAlpha (0.0f), 930.0f, 300.0f, true));
        g.fillRect (all);

        // lineas de barrido muy tenues
        g.setColour (juce::Colours::white.withAlpha (0.018f));
        for (int y = 0; y < kDesignH; y += 3)
            g.drawHorizontalLine (y, 0.0f, (float) kDesignW);

        // titulo con degradado
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.setGradientFill (juce::ColourGradient (col::magenta, 28.0f, 10.0f, col::cyan, 290.0f, 60.0f, false));
            g.setFont (uiFont (44.0f, true));
            g.drawText ("AUTOVOXEX", juce::Rectangle<int> (26, 8, 340, 50), juce::Justification::centredLeft);
        }
        g.setColour (col::dim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (T ("VOCAL ENGINE  ·  REGGAETON / TRAP"), juce::Rectangle<int> (30, 56, 360, 16), juce::Justification::centredLeft);

        // paneles
        drawPanel (g, { 20.0f, 88.0f, 640.0f, 272.0f }, T ("AFINACIÓN AUTOMÁTICA"), col::magenta);
        drawPanel (g, { 676.0f, 88.0f, 304.0f, 272.0f }, "LIMPIEZA", col::cyan);
        drawPanel (g, { 20.0f, 372.0f, 420.0f, 250.0f }, "TONO", col::violet);
        drawPanel (g, { 456.0f, 372.0f, 524.0f, 250.0f }, "ESPACIO", col::lime);

        g.setColour (col::dim);
        g.setFont (uiFont (10.5f));
        g.drawFittedText (T ("Cuerpo 220 Hz  ·  Presencia 3,2 kHz  ·  Aire 10 kHz"),
                          juce::Rectangle<int> (30, 584, 400, 30), juce::Justification::centred, 1);

        g.setColour (col::dim);
        g.setFont (uiFont (10.0f, true));
        g.drawText ("TIEMPO ECO", echoDivBox.getBounds().withY (echoDivBox.getY() - 14).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("TONALIDAD", keyBox.getBounds().withY (keyBox.getY() - 14).withHeight (14).withWidth (190), juce::Justification::centredLeft);
    }

    void resized() override
    {
        presetBox.setBounds (456, 30, 210, 30);
       #if AUTOVOXEX_DEMO
        trialLabel.setBounds (436, 64, 250, 16);
        overlay.setBounds (getLocalBounds());
       #endif

        meterIn.setBounds  (688, 10, 26, 74);
        meterOut.setBounds (716, 10, 26, 74);
        meterGr.setBounds  (744, 10, 26, 74);
        kOut.setBounds (800, 4, 150, 82);

        pitchView.setBounds (34, 126, 424, 222);

        keyBox.setBounds   (470, 140, 86, 28);
        scaleBox.setBounds (562, 140, 92, 28);
        learnButton.setBounds (470, 182, 184, 30);
        learnStatus.setBounds (466, 214, 192, 30);
        kTune.setBounds  (470, 248, 92, 108);
        kSpeed.setBounds (562, 248, 92, 108);

        kGate.setBounds  (684, 124, 144, 114);
        kHpf.setBounds   (828, 124, 144, 114);
        kDeess.setBounds (684, 242, 144, 114);
        kComp.setBounds  (828, 242, 144, 114);

        kBody.setBounds  (30, 440, 98, 134);
        kPres.setBounds  (128, 440, 98, 134);
        kAir.setBounds   (226, 440, 98, 134);
        kDrive.setBounds (324, 440, 98, 134);

        kDouble.setBounds (466, 402, 122, 106);
        kEcho.setBounds   (588, 402, 122, 106);
        echoDivBox.setBounds (726, 440, 90, 28);
        kEchoFb.setBounds (836, 402, 134, 106);
        kRev.setBounds    (466, 514, 122, 104);
        kRevSz.setBounds  (588, 514, 122, 104);
        kRevPre.setBounds (710, 514, 122, 104);
    }

private:
    static void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent)
    {
        g.setColour (accent.withAlpha (0.07f));
        g.fillRoundedRectangle (r.expanded (2.0f), 14.0f);

        g.setGradientFill (juce::ColourGradient (col::panelTop, r.getX(), r.getY(), col::panelBot, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (accent.withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.2f);

        g.setColour (accent);
        g.fillRoundedRectangle (r.getX() + 14.0f, r.getY() + 12.0f, 3.0f, 14.0f, 1.5f);
        g.setFont (uiFont (12.5f, true));
        g.drawText (title, juce::Rectangle<float> (r.getX() + 24.0f, r.getY() + 9.0f, r.getWidth() - 40.0f, 20.0f),
                    juce::Justification::centredLeft);
    }

    void toggleLearning()
    {
        if (! processor.isKeyLearning())
        {
            processor.startKeyLearning();
            learnButton.setToggleState (true, juce::dontSendNotification);
            learnButton.setButtonText (T ("DETENER Y APLICAR"));
            return;
        }

        const auto res = processor.stopKeyLearningAndApply();
        learnButton.setToggleState (false, juce::dontSendNotification);
        learnButton.setButtonText (T ("ESCUCHAR TONALIDAD"));

        if (res.valid)
        {
            learnStatus.setColour (juce::Label::textColourId, col::lime);
            learnStatus.setText (T ("Detectado: ") + keyNames()[res.root] + (res.minor ? " menor" : " mayor")
                                     + " (" + juce::String (juce::roundToInt (juce::jlimit (0.0f, 1.0f, res.confidence) * 100.0f)) + " %)",
                                 juce::dontSendNotification);
        }
        else
        {
            learnStatus.setColour (juce::Label::textColourId, col::magenta);
            learnStatus.setText (T ("Muy poca voz detectada (") + juce::String (res.seconds, 1) + " s). Prueba de nuevo.",
                                 juce::dontSendNotification);
        }
    }

    static float levelToNorm (float linear)
    {
        const float db = avx::gainToDb (linear);
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    }

   #if AUTOVOXEX_DEMO
    void updateTrialUi()
    {
        auto& trial = avx::Trial::get();
        const bool expired = trial.isExpired();

        overlay.setVisible (expired);
        if (expired)
            overlay.toFront (false);

        trialLabel.setText (expired ? T ("DEMO · prueba terminada")
                                    : T ("DEMO · quedan ") + avx::Trial::formatRemaining (trial.getRemainingMs()),
                            juce::dontSendNotification);
    }
   #endif

    void timerCallback() override
    {
       #if AUTOVOXEX_DEMO
        if (++trialTick % 30 == 0)
            updateTrialUi();
        if (trialTick >= 1800)                  // cada minuto: refresca el registro de la prueba
        {
            trialTick = 0;
            avx::Trial::get().refresh (juce::Time::currentTimeMillis());
        }
       #endif

        pitchView.setScale ((int) *processor.apvts.getRawParameterValue (pid::key),
                            (int) *processor.apvts.getRawParameterValue (pid::scale));

        const float det = processor.getDetectedMidi();
        const float cor = processor.getCorrectedMidi();
        pitchView.push (det, det > 0.0f ? cor : -1.0f);

        meterIn.setValue  (levelToNorm (processor.inLevel.load()));
        meterOut.setValue (levelToNorm (processor.outLevel.load()));
        meterGr.setValue  (processor.gainReductionDb.load() / 18.0f);

        if (processor.isKeyLearning())
        {
            learnStatus.setColour (juce::Label::textColourId, col::cyan);
            learnStatus.setText (T ("Escuchando… ") + juce::String (processor.getKeyLearningSeconds(), 1)
                                     + T (" s (mejor con 10 s o más)"),
                                 juce::dontSendNotification);
        }
    }

    //--------------------------------------------------------------------------
    AutoVoxExProcessor& processor;
    NeonLookAndFeel laf;

    Knob kTune, kSpeed, kGate, kHpf, kDeess, kComp, kBody, kPres, kAir, kDrive,
         kDouble, kEcho, kEchoFb, kRev, kRevSz, kRevPre, kOut;

    MeterBar meterIn, meterOut, meterGr;
    PitchView pitchView;
    juce::ComboBox keyBox, scaleBox, echoDivBox, presetBox;
    juce::TextButton learnButton;
    juce::Label learnStatus;

   #if AUTOVOXEX_DEMO
    juce::Label trialLabel;
    ExpiredOverlay overlay;
    int trialTick = 0;
   #endif

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt, echoDivAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditorContent)
};

//==============================================================================
AutoVoxExEditor::AutoVoxExEditor (AutoVoxExProcessor& p)
    : juce::AudioProcessorEditor (&p), content (std::make_unique<EditorContent> (p))
{
    addAndMakeVisible (*content);

    setResizable (true, true);
    setResizeLimits (kDesignW / 2, kDesignH / 2, kDesignW * 2, kDesignH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kDesignW / (double) kDesignH);

    setSize (kDesignW, kDesignH);
}

AutoVoxExEditor::~AutoVoxExEditor() = default;

void AutoVoxExEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bgTop);
}

void AutoVoxExEditor::resized()
{
    const float scale = (float) getWidth() / (float) kDesignW;
    content->setBounds (0, 0, kDesignW, kDesignH);
    content->setTransform (juce::AffineTransform::scale (scale));
}
