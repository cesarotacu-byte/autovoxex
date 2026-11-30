#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace avx;

//==============================================================================
//  Definicion de parametros
namespace
{
using Range = juce::NormalisableRange<float>;
using Ptr   = std::unique_ptr<juce::RangedAudioParameter>;

Ptr makeFloat (const char* id, const char* name, Range range, float def,
               std::function<juce::String (float)> toText,
               std::function<float (const juce::String&)> fromText)
{
    auto attrs = juce::AudioParameterFloatAttributes()
                     .withStringFromValueFunction ([toText] (float v, int) { return toText (v); })
                     .withValueFromStringFunction (fromText);

    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def, attrs);
}

// 0..max mostrado como porcentaje
Ptr pct (const char* id, const char* name, float def, float maxV = 1.0f)
{
    return makeFloat (id, name, Range (0.0f, maxV), def,
                      [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; },
                      [] (const juce::String& t) { return t.getFloatValue() * 0.01f; });
}

// valor con unidad (dB, ms, Hz)
Ptr unit (const char* id, const char* name, float lo, float hi, float def, const char* suffix,
          int decimals, bool showSign, float skewCentre = 0.0f)
{
    Range r (lo, hi);
    if (skewCentre > 0.0f) r.setSkewForCentre (skewCentre);

    const juce::String sfx (suffix);
    return makeFloat (id, name, r, def,
                      [=] (float v)
                      {
                          juce::String s = juce::String (v, decimals);
                          if (showSign && v > 0.0f) s = "+" + s;
                          return s + " " + sfx;
                      },
                      [] (const juce::String& t) { return t.getFloatValue(); });
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (makeFloat (pid::gate, "Gate", Range (-80.0f, -20.0f), -80.0f,
                           [] (float v) { return v <= -79.5f ? juce::String ("OFF") : juce::String (v, 0) + " dB"; },
                           [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? -80.0f : t.getFloatValue(); }));

    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pid::key, 1 },   "Key",   keyNames(),   0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pid::scale, 1 }, "Scale", scaleNames(), 0));

    layout.add (pct (pid::tune, "Tune Amount", 1.0f));

    {
        Range r (0.0f, 100.0f);
        r.setSkewForCentre (20.0f);
        layout.add (makeFloat (pid::speed, "Retune Speed", r, 12.0f,
                               [] (float v) { return v < 0.5f ? juce::String ("HARD") : juce::String (v, 0) + " ms"; },
                               [] (const juce::String& t) { return t.containsIgnoreCase ("hard") ? 0.0f : t.getFloatValue(); }));
    }

    layout.add (pct (pid::deess, "DeEsser", 0.4f));
    layout.add (pct (pid::comp,  "Compressor", 0.4f));
    layout.add (unit (pid::hpf,  "Low Cut", 20.0f, 250.0f, 80.0f, "Hz", 0, false, 80.0f));
    layout.add (unit (pid::body, "EQ Body",     -6.0f, 6.0f, 0.0f, "dB", 1, true));
    layout.add (unit (pid::pres, "EQ Presence", -6.0f, 9.0f, 2.0f, "dB", 1, true));
    layout.add (unit (pid::air,  "EQ Air",      -6.0f, 9.0f, 2.0f, "dB", 1, true));
    layout.add (pct (pid::drive,   "Warmth", 0.15f));
    layout.add (pct (pid::doubler, "Doubler", 0.2f));
    layout.add (pct (pid::echo,    "Echo Mix", 0.1f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pid::echoDiv, 1 }, "Echo Time", echoDivNames(), 1));
    layout.add (pct (pid::echoFb,  "Echo Feedback", 0.3f, 0.85f));
    layout.add (pct (pid::reverb,  "Reverb Mix", 0.12f));
    layout.add (pct (pid::revSize, "Reverb Size", 0.5f));
    layout.add (unit (pid::revPre, "Reverb PreDelay", 0.0f, 100.0f, 20.0f, "ms", 0, false));
    layout.add (unit (pid::out,    "Output", -12.0f, 12.0f, 0.0f, "dB", 1, true));

    return layout;
}
} // namespace

//==============================================================================
AutoVoxExProcessor::AutoVoxExProcessor()
    : juce::AudioProcessor (BusesProperties()
                                .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    p.gate = get (pid::gate);       p.key = get (pid::key);         p.scale = get (pid::scale);
    p.tune = get (pid::tune);       p.speed = get (pid::speed);     p.deess = get (pid::deess);
    p.comp = get (pid::comp);       p.hpf = get (pid::hpf);         p.body = get (pid::body);
    p.pres = get (pid::pres);       p.air = get (pid::air);         p.drive = get (pid::drive);
    p.doubler = get (pid::doubler); p.echo = get (pid::echo);       p.echoDiv = get (pid::echoDiv);
    p.echoFb = get (pid::echoFb);   p.reverb = get (pid::reverb);   p.revSize = get (pid::revSize);
    p.revPre = get (pid::revPre);   p.out = get (pid::out);

    monoScratch.assign ((size_t) kChunk, 0.0f);
    revL.assign ((size_t) kChunk, 0.0f);
    revR.assign ((size_t) kChunk, 0.0f);

   #if AUTOVOXEX_DEMO
    avx::Trial::get();          // arranca (o recupera) la cuenta de los 3 dias
   #endif
}

bool AutoVoxExProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void AutoVoxExProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;

    gate.prepare (sr);
    pitch.prepare (sr);
    deesser.prepare (sr);
    eq.prepare (sr);
    comp.prepare (sr);
    sat.prepare (sr);
    doubler.prepare (sr);
    delay.prepare (sr);
    preDelay.prepare ((int) (0.12 * sr));
    reverb.setSampleRate (sr);
    reverb.reset();

    reverbMix.prepare (sr, 30.0);
    reverbMix.reset (*p.reverb);
    outGain.prepare (sr, 30.0);
    outGain.reset (avx::dbToGain (*p.out));

    setLatencySamples (pitch.getLatencySamples());
}

//==============================================================================
void AutoVoxExProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

   #if AUTOVOXEX_DEMO
    if (avx::Trial::get().isExpired())          // prueba terminada: silencio
    {
        buffer.clear();
        inLevel.store (0.0f);
        outLevel.store (0.0f);
        gainReductionDb.store (0.0f);
        return;
    }
   #endif

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int total = buffer.getNumSamples();
    if (numCh < 1 || total < 1)
        return;

    // --- parametros (una lectura por bloque) -----------------------------------
    gate.setThresholdDb (*p.gate);

    PitchCorrector::Params pp;
    pp.keyRoot  = (int) *p.key;
    pp.scale    = (int) *p.scale;
    pp.amount   = *p.tune;
    pp.retuneMs = *p.speed;
    pitch.setParams (pp);

    deesser.setAmount (*p.deess);
    eq.set (*p.hpf, *p.body, *p.pres, *p.air);
    comp.setAmount (*p.comp);
    sat.setDrive (*p.drive);
    doubler.setAmount (*p.doubler);

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 20.0 && *b < 400.0)
                    bpm = *b;

    const int divIdx = juce::jlimit (0, 4, (int) *p.echoDiv);
    const float delaySamples = (float) (kEchoBeats[divIdx] * 60.0 / bpm * sampleRate);
    delay.setParams (*p.echo, delaySamples, *p.echoFb);

    juce::Reverb::Parameters rp;
    rp.roomSize   = 0.30f + 0.65f * *p.revSize;
    rp.damping    = 0.55f;
    rp.wetLevel   = 0.33f;
    rp.dryLevel   = 0.0f;
    rp.width      = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
    preDelay.setDelay ((int) (*p.revPre * 0.001f * (float) sampleRate));

    reverbMix.setTarget (*p.reverb);
    outGain.setTarget (avx::dbToGain (*p.out));

    float* chL = buffer.getWritePointer (0);
    float* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    float inPeak = 0.0f, outPeak = 0.0f, grMax = 0.0f;

    for (int pos = 0; pos < total; pos += kChunk)
    {
        const int n = juce::jmin (kChunk, total - pos);
        float* l = chL + pos;
        float* r = chR != nullptr ? chR + pos : monoScratch.data();

        if (chR == nullptr)
            std::copy (l, l + n, r);

        for (int i = 0; i < n; ++i)
            inPeak = juce::jmax (inPeak, std::abs (l[i]), std::abs (r[i]));

        // --- cadena vocal --------------------------------------------------------
        gate.process (l, r, n);
        pitch.process (l, r, n);
        deesser.process (l, r, n);
        eq.process (l, r, n);
        comp.process (l, r, n);
        grMax = juce::jmax (grMax, comp.getGainReductionDb());
        sat.process (l, r, n);
        doubler.process (l, r, n);
        delay.process (l, r, n);

        // --- reverb en paralelo ----------------------------------------------------
        for (int i = 0; i < n; ++i)
        {
            const float send = preDelay.process (0.5f * (l[i] + r[i]));
            revL[(size_t) i] = send;
            revR[(size_t) i] = send;
        }
        reverb.processStereo (revL.data(), revR.data(), n);

        for (int i = 0; i < n; ++i)
        {
            const float wet = reverbMix.next();
            const float g   = outGain.next();

            float a = (l[i] + wet * revL[(size_t) i]) * g;
            float b = (r[i] + wet * revR[(size_t) i]) * g;

            if (! std::isfinite (a)) a = 0.0f;
            if (! std::isfinite (b)) b = 0.0f;

            if (chR == nullptr) a = 0.5f * (a + b);       // pista mono: sumamos el estereo del doble/eco

            l[i] = a;
            if (chR != nullptr) r[i] = b;

            outPeak = juce::jmax (outPeak, std::abs (a), std::abs (b));
        }
    }

    // --- medidores (caida suave, independiente del tamaño de bloque) --------------------
    const float fall = std::exp (-(float) total / (0.25f * (float) sampleRate));
    inLevel.store  (juce::jmax (inPeak,  inLevel.load()  * fall), std::memory_order_relaxed);
    outLevel.store (juce::jmax (outPeak, outLevel.load() * fall), std::memory_order_relaxed);
    gainReductionDb.store (juce::jmax (grMax, gainReductionDb.load() * fall), std::memory_order_relaxed);

    // si el host nos pasa mas canales de los que usamos, los dejamos en silencio
    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, total);
}

//==============================================================================
void AutoVoxExProcessor::setParam (const char* id, float realValue)
{
    if (auto* prm = apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (realValue));
}

void AutoVoxExProcessor::applyPreset (int index)
{
    const auto& list = presets();
    if (index < 0 || index >= (int) list.size())
        return;

    const auto& s = list[(size_t) index];
    setParam (pid::gate, s.gate);       setParam (pid::tune, s.tune);       setParam (pid::speed, s.speed);
    setParam (pid::deess, s.deess);     setParam (pid::comp, s.comp);       setParam (pid::hpf, s.hpf);
    setParam (pid::body, s.body);       setParam (pid::pres, s.pres);       setParam (pid::air, s.air);
    setParam (pid::drive, s.drive);     setParam (pid::doubler, s.doubler); setParam (pid::echo, s.echo);
    setParam (pid::echoDiv, (float) s.echoDiv);
    setParam (pid::echoFb, s.echoFb);   setParam (pid::reverb, s.reverb);   setParam (pid::revSize, s.revSize);
    setParam (pid::revPre, s.revPre);   setParam (pid::out, s.out);
}

AutoVoxExProcessor::KeyResult AutoVoxExProcessor::stopKeyLearningAndApply()
{
    pitch.stopLearning();

    KeyResult res;
    res.seconds = pitch.getLearnedSeconds();
    if (res.seconds < 2.0f)
        return res;

    float h[12];
    pitch.getHistogram (h);

    if (! PitchCorrector::estimateKey (h, res.root, res.minor, res.confidence))
        return res;

    res.valid = true;
    setParam (pid::key, (float) res.root);
    setParam (pid::scale, res.minor ? 0.0f : 1.0f);      // menor natural / mayor
    return res;
}

//==============================================================================
juce::AudioProcessorEditor* AutoVoxExProcessor::createEditor()
{
    return new AutoVoxExEditor (*this);
}

void AutoVoxExProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void AutoVoxExProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AutoVoxExProcessor();
}
