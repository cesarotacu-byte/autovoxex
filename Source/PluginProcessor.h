#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include "Shared.h"
#include "Trial.h"
#include "DSP/Effects.h"
#include "DSP/PitchCorrector.h"

class AutoVoxExProcessor : public juce::AudioProcessor
{
public:
    AutoVoxExProcessor();
    ~AutoVoxExProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

   #if AUTOVOXEX_DEMO
    const juce::String getName() const override { return "AutoVoxEx Demo"; }
   #else
    const juce::String getName() const override { return "AutoVoxEx"; }
   #endif
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // Los presets viven en la interfaz (el host guarda el estado completo)
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    //  Para la interfaz
    juce::AudioProcessorValueTreeState apvts;

    void applyPreset (int index);

    struct KeyResult { bool valid = false; int root = 0; bool minor = true; float confidence = 0.0f; float seconds = 0.0f; };
    void startKeyLearning()                { pitch.startLearning(); }
    bool isKeyLearning() const             { return pitch.isLearning(); }
    float getKeyLearningSeconds() const    { return pitch.getLearnedSeconds(); }
    KeyResult stopKeyLearningAndApply();

    float getDetectedMidi() const noexcept  { return pitch.getDetectedMidi(); }
    float getCorrectedMidi() const noexcept { return pitch.getCorrectedMidi(); }

    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, gainReductionDb { 0.0f };

private:
    static constexpr int kChunk = 1024;

    void setParam (const char* id, float realValue);

    struct Params
    {
        std::atomic<float> *gate, *key, *scale, *tune, *speed, *deess, *comp, *hpf, *body, *pres, *air,
                           *drive, *doubler, *echo, *echoDiv, *echoFb, *reverb, *revSize, *revPre, *out;
    } p {};

    // cadena
    avx::NoiseGate gate;
    avx::PitchCorrector pitch;
    avx::DeEsser deesser;
    avx::VocalEQ eq;
    avx::Compressor comp;
    avx::Saturator sat;
    avx::Doubler doubler;
    avx::PingPongDelay delay;
    juce::Reverb reverb;
    avx::FixedDelay preDelay;
    avx::Smoother reverbMix, outGain;

    std::vector<float> monoScratch, revL, revR;
    double sampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoVoxExProcessor)
};
