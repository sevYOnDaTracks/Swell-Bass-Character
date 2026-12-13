#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Licence/SwellLicence.h"
#include "SwellLang.h"

class SwellBassProcessor : public juce::AudioProcessor
{
public:
    SwellBassProcessor();
    ~SwellBassProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Swell Bass Character"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::StringArray modeNames() { return { "Punchy", "Warm", "Deep", "Phased" }; }

    juce::SharedResourcePointer<swell::Licence> licence;

    // ---- "Auto" : ecoute la basse puis propose un reglage
    struct Suggestion { juce::String type; float f0 = 0, amount = 50, freq = 75, character = 0, gain = 0; int mode = 0; };
    void startAnalysis();
    Suggestion computeSuggestion() const;   // a appeler quand analysisReady
    void applySuggestion (const Suggestion&);
    std::atomic<bool> analysing { false }, analysisReady { false };
    std::atomic<float> analysisProgress { 0.f };

    // Metering for UI
    std::atomic<float> bassLevel { 0.0f }, outLevel { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    double sr = 44100.0;
    juce::dsp::LinkwitzRileyFilter<float> split;   // crossover
    juce::dsp::StateVariableTPTFilter<float> harmLP, dcHP, subLP;

    // Per-channel state
    float env[2] {}, slowEnv[2] {}, prevSample[2] {}, subSign[2] { 1.f, 1.f }, subEnv[2] {};
    float apState[2][4] {}; double lfoPhase = 0.0;

    juce::dsp::StateVariableTPTFilter<float> anaLP;
    double aTot = 0, aLow = 0; float aPeak = 0, aPrev = 0, aEnv = 0, aEnvPrev = 0;
    juce::int64 aZc = 0, aActive = 0, aSamples = 0, aOnsets = 0; bool aArmed = true;

    juce::SmoothedValue<float> amountS, driveS, gainS;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwellBassProcessor)
};
