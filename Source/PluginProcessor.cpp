#include "PluginProcessor.h"
#include "PluginEditor.h"

SwellBassProcessor::SwellBassProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
   #if SWELL_DEV_UNLOCK
    swell::Licence::unlockForTesting();   // build de dev uniquement (option CMake), jamais en release
   #endif
}

juce::AudioProcessorValueTreeState::ParameterLayout SwellBassProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Amount",
                                                  NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "freq", 1 }, "Frequency",
                                                  NormalisableRange<float> (30.f, 200.f, 1.f, 0.6f), 75.f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "character", 1 }, "Character",
                                                  NormalisableRange<float> (0.f, 10.f, 0.1f), 0.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Output Gain",
                                                  NormalisableRange<float> (-24.f, 12.f, 0.1f), 0.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", modeNames(), 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "listen", 1 }, "Listen", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

bool SwellBassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void SwellBassProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    split.prepare (spec);
    split.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);

    harmLP.prepare (spec);  harmLP.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    dcHP.prepare (spec);    dcHP.setType (juce::dsp::StateVariableTPTFilterType::highpass);  dcHP.setCutoffFrequency (25.f);
    subLP.prepare (spec);   subLP.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    for (int c = 0; c < 2; ++c)
    {
        env[c] = slowEnv[c] = prevSample[c] = subEnv[c] = 0.f;
        subSign[c] = 1.f;
        for (auto& s : apState[c]) s = 0.f;
    }

    anaLP.prepare ({ sampleRate, (juce::uint32) samplesPerBlock, 1 });
    anaLP.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    anaLP.setCutoffFrequency (220.f);

    amountS.reset (sampleRate, 0.05);
    driveS.reset (sampleRate, 0.05);
    gainS.reset (sampleRate, 0.05);
}

void SwellBassProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    if (! licence->isUnlocked()) { buffer.clear(); bassLevel = 0.f; outLevel = 0.f; return; }

    if (analysing.load())
    {
        const float rel = std::exp (-1.f / (0.05f * (float) sr));
        for (int i = 0; i < n; ++i)
        {
            float x = 0.f;
            for (int c = 0; c < numCh; ++c) x += buffer.getSample (c, i);
            x /= (float) juce::jmax (1, numCh);
            const float lo = anaLP.processSample (0, x);
            const float al = std::abs (lo);
            aEnv = juce::jmax (al, aEnv * rel);
            ++aSamples;
            if (aEnv > 0.003f)                       // ~ -50 dB : il y a de la basse
            {
                ++aActive;
                aTot += (double) x * x;  aLow += (double) lo * lo;
                aPeak = juce::jmax (aPeak, al);
                if ((aPrev <= 0.f) != (lo <= 0.f)) ++aZc;
                if (aArmed && aEnv > 4.f * aEnvPrev + 0.01f) { ++aOnsets; aArmed = false; }
            }
            if (aEnv < aEnvPrev * 0.5f || aEnv < 0.003f) aArmed = true;
            aEnvPrev = aEnvPrev * 0.999f + aEnv * 0.001f;
            aPrev = lo;
        }
        const double need = 4.0 * sr;                 // 4 s de basse jouee
        analysisProgress = (float) juce::jmin (1.0, (double) aActive / need);
        if (aActive >= need || aSamples > 20.0 * sr)
        {
            analysing = false;
            analysisReady = true;
        }
    }

    if (apvts.getRawParameterValue ("bypass")->load() > 0.5f)
    {
        outLevel = buffer.getMagnitude (0, n);
        bassLevel = bassLevel * 0.9f;
        return;
    }

    const float freq   = apvts.getRawParameterValue ("freq")->load();
    const int   mode   = (int) apvts.getRawParameterValue ("mode")->load();
    const bool  listen = apvts.getRawParameterValue ("listen")->load() > 0.5f;

    amountS.setTargetValue (apvts.getRawParameterValue ("amount")->load() / 100.f);
    driveS.setTargetValue (1.f + apvts.getRawParameterValue ("character")->load() * 0.9f);
    gainS.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("gain")->load()));

    split.setCutoffFrequency (freq);
    harmLP.setCutoffFrequency (juce::jmin (freq * 4.f, 900.f));
    subLP.setCutoffFrequency (freq * 0.75f);

    const float atkFast = std::exp (-1.f / (0.001f * (float) sr));
    const float relFast = std::exp (-1.f / (0.030f * (float) sr));
    const float slowCo  = std::exp (-1.f / (0.120f * (float) sr));
    const float subCo   = std::exp (-1.f / (0.010f * (float) sr));
    const double lfoInc = juce::MathConstants<double>::twoPi * 0.25 / sr;

    float bassPeak = 0.f, outPeak = 0.f;

    for (int i = 0; i < n; ++i)
    {
        const float amount = amountS.getNextValue();
        const float drive  = driveS.getNextValue();
        const float gain   = gainS.getNextValue();
        lfoPhase += lfoInc;
        if (lfoPhase > juce::MathConstants<double>::twoPi) lfoPhase -= juce::MathConstants<double>::twoPi;

        for (int c = 0; c < numCh; ++c)
        {
            float* d = buffer.getWritePointer (c);
            const float x = d[i];
            float low = 0.f, high = 0.f;
            split.processSample (c, x, low, high);

            const float a = std::abs (low);
            env[c] = a > env[c] ? atkFast * env[c] + (1.f - atkFast) * a
                                : relFast * env[c] + (1.f - relFast) * a;
            slowEnv[c] = slowCo * slowEnv[c] + (1.f - slowCo) * a;

            float shaped = 0.f;
            switch (mode)
            {
                case 0: // Punchy: transient-accented saturation
                {
                    const float trans = juce::jmax (0.f, env[c] - slowEnv[c]);
                    const float g = 1.f + 6.f * trans / (slowEnv[c] + 0.01f);
                    shaped = std::tanh (low * drive * 2.f * juce::jmin (g, 4.f));
                    break;
                }
                case 1: // Warm: asymmetric -> even harmonics (tube-ish)
                {
                    const float v = low * drive * 2.f;
                    shaped = std::tanh (v + 0.35f * v * v);
                    break;
                }
                case 2: // Deep: sub-octave generator + gentle saturation
                {
                    if (prevSample[c] <= 0.f && low > 0.f) subSign[c] = -subSign[c];
                    prevSample[c] = low;
                    subEnv[c] = subCo * subEnv[c] + (1.f - subCo) * a;
                    const float sub = subLP.processSample (c, subSign[c] * subEnv[c] * 1.6f);
                    shaped = 0.6f * std::tanh (low * drive * 1.5f) + sub;
                    break;
                }
                default: // Phased: saturated + modulated allpass chain, opposite per side
                {
                    float v = std::tanh (low * drive * 1.8f);
                    const double ph = lfoPhase + (c == 1 ? juce::MathConstants<double>::pi : 0.0);
                    const float coef = 0.55f + 0.35f * (float) std::sin (ph);
                    for (int k = 0; k < 4; ++k)
                    {
                        const float y = -coef * v + apState[c][k];
                        apState[c][k] = v + coef * y;
                        v = y;
                    }
                    shaped = v;
                    break;
                }
            }

            const float enh = dcHP.processSample (c, harmLP.processSample (c, shaped)) * amount * 1.5f;
            const float out = (listen ? enh : (low + high + enh)) * gain;

            d[i] = out;
            bassPeak = juce::jmax (bassPeak, std::abs (low + enh));
            outPeak  = juce::jmax (outPeak, std::abs (out));
        }
    }

    if (numCh == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    bassLevel = juce::jmax (bassPeak, bassLevel.load() * 0.85f);
    outLevel  = juce::jmax (outPeak,  outLevel.load()  * 0.85f);
}

void SwellBassProcessor::startAnalysis()
{
    aTot = aLow = 0; aPeak = aPrev = aEnv = aEnvPrev = 0;
    aZc = aActive = aSamples = aOnsets = 0; aArmed = true;
    anaLP.reset();
    analysisProgress = 0.f;
    analysisReady = false;
    analysing = true;
}

SwellBassProcessor::Suggestion SwellBassProcessor::computeSuggestion() const
{
    Suggestion s;
    if (aActive < sr * 0.5) { s.type = swell::tr ("Not enough bass", "Pas assez de basse", "No hay suficiente bajo"); return s; }

    const double secs  = (double) aActive / sr;
    const float  f0    = (float) juce::jlimit (25.0, 250.0, (double) aZc / 2.0 / secs);
    const float  rmsLo = (float) std::sqrt (aLow / (double) aActive);
    const float  crest = aPeak / juce::jmax (1e-6f, rmsLo);                       // pique / moyen
    const float  lowShare = (float) (aLow / juce::jmax (1e-12, aTot));             // part du grave
    const float  busy  = (float) aActive / (float) juce::jmax<juce::int64> (1, aSamples); // sustain vs silences
    const float  notesPerSec = (float) aOnsets / (float) ((double) aSamples / sr);

    s.f0 = f0;
    const bool pluck = crest > 4.0f || (busy < 0.55f && notesPerSec > 2.0f);
    if (f0 < 62.f && ! pluck)
    {
        s.type = "808";
        s.mode = lowShare > 0.6f ? 0 : 2;                // deja grave -> Punchy, sinon Deep (sous-octave)
        s.freq = juce::jlimit (40.f, 110.f, f0 * 1.6f);
        s.character = lowShare > 0.6f ? 4.5f : 2.5f;
    }
    else if (pluck)
    {
        s.type = "Pluck";
        s.mode = 0;
        s.freq = juce::jlimit (50.f, 180.f, f0 * 2.0f);
        s.character = 3.0f;
    }
    else
    {
        s.type = "Bass line";
        s.mode = busy > 0.85f ? 3 : 1;                    // tres tenue -> Phased (largeur), sinon Warm
        s.freq = juce::jlimit (50.f, 200.f, f0 * 1.8f);
        s.character = 3.5f;
    }
    // basse faible dans le mix -> on pousse plus
    s.amount = juce::jlimit (25.f, 90.f, 75.f - 45.f * lowShare + 10.f * (crest > 6.f ? 1.f : 0.f));
    s.gain   = -s.amount * 0.05f;                          // compense le volume ajoute
    return s;
}

void SwellBassProcessor::applySuggestion (const Suggestion& s)
{
    auto set = [this] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set ("amount", s.amount); set ("freq", s.freq); set ("character", s.character);
    set ("gain", s.gain);     set ("mode", (float) s.mode);
}

void SwellBassProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void SwellBassProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* SwellBassProcessor::createEditor() { return swell::LicenceGuard::attach (new SwellBassEditor (*this)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SwellBassProcessor(); }
