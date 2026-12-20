#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

static juce::String pid (const char* s) { return s; }

juce::AudioProcessorValueTreeState::ParameterLayout NightshotAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    auto add = [&params] (const char* id, const char* name, float def)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            juce::AudioParameterFloatAttributes().withLabel ("%")
                .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    };
    add ("dark",    "Dark",     0.35f);
    add ("speed",   "Speed",    0.50f);
    add ("chaos",   "Chaos",    0.00f);
    add ("hard",    "Hard",     0.25f);
    add ("mix",     "Mix",      0.80f);
    add ("delay",   "Delay",    0.00f);
    add ("reverb",  "Reverb",   0.15f);
    add ("stutter", "Stutter",  0.00f);
    add ("buildup", "Build-Up", 0.00f);
    add ("reverse", "Reverse",  0.00f);
    add ("chop",    "Chop",     0.00f);
    return { params.begin(), params.end() };
}

NightshotAudioProcessor::NightshotAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NIGHTSHOT", createParameterLayout())
{
    pDark    = apvts.getRawParameterValue ("dark");
    pSpeed   = apvts.getRawParameterValue ("speed");
    pChaos   = apvts.getRawParameterValue ("chaos");
    pHard    = apvts.getRawParameterValue ("hard");
    pMix     = apvts.getRawParameterValue ("mix");
    pDelay   = apvts.getRawParameterValue ("delay");
    pReverb  = apvts.getRawParameterValue ("reverb");
    pStutter = apvts.getRawParameterValue ("stutter");
    pBuildup = apvts.getRawParameterValue ("buildup");
    pReverse = apvts.getRawParameterValue ("reverse");
    pChop    = apvts.getRawParameterValue ("chop");
}

bool NightshotAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NightshotAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& c : capture) c.assign ((size_t) bufSize, 0.0f);
    writePos = 0;
    sliceCounter = 0;
    sliceActive = false;

    for (auto& d : delayBuf) d.assign ((size_t) (sr * 2.0), 0.0f);
    delayWrite = 0;
    delayLpState = { 0.0f, 0.0f };

    const int combTimes[4] = { 1557, 1617, 1491, 1422 }; // at 44.1k, Freeverb-ish
    const int apTimes[2]   = { 225, 556 };
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int i = 0; i < 4; ++i)
        {
            auto len = (int) (combTimes[i] * sr / 44100.0) + ch * 23;
            combs[(size_t) ch][(size_t) i].buf.assign ((size_t) len, 0.0f);
            combs[(size_t) ch][(size_t) i].pos = 0;
            combs[(size_t) ch][(size_t) i].lp = 0.0f;
        }
        for (int i = 0; i < 2; ++i)
        {
            auto len = (int) (apTimes[i] * sr / 44100.0) + ch * 17;
            allpasses[(size_t) ch][(size_t) i].buf.assign ((size_t) len, 0.0f);
            allpasses[(size_t) ch][(size_t) i].pos = 0;
        }
    }
    darkLp = { 0.0f, 0.0f }; subLp = { 0.0f, 0.0f }; hpLp = { 0.0f, 0.0f };
    holdSample = { 0.0f, 0.0f }; holdCounter = 0;
}

float NightshotAudioProcessor::readCapture (int ch, double pos) const
{
    double p = std::fmod (pos, (double) bufSize);
    if (p < 0) p += bufSize;
    int i0 = (int) p;
    int i1 = (i0 + 1) % bufSize;
    float frac = (float) (p - i0);
    const auto& buf = capture[(size_t) ch];
    return buf[(size_t) i0] * (1.0f - frac) + buf[(size_t) i1] * frac;
}

void NightshotAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    const float dark    = pDark->load();
    const float speed   = pSpeed->load();
    const float chaos   = pChaos->load();
    const float hard    = pHard->load();
    const float mix     = pMix->load();
    const float delayA  = pDelay->load();
    const float reverbA = pReverb->load();
    const float stutter = pStutter->load();
    const float buildup = pBuildup->load();
    const float reverseA= pReverse->load();
    const float chop    = pChop->load();

    double bpm = 140.0;
    double ppq = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (pos->getBpm()) bpm = *pos->getBpm();
            if (pos->getPpqPosition()) ppq = *pos->getPpqPosition();
        }
    const double beatSamples = sr * 60.0 / juce::jmax (40.0, bpm);

    // Slice amount: how much of the wet signal comes from the slice engine
    const float sliceAmount = juce::jlimit (0.0f, 1.0f,
        juce::jmax (juce::jmax (stutter, chaos * 0.9f),
                    juce::jmax (reverseA, juce::jmax (chop, buildup * 0.85f))));

    // SPEED: playback rate 0.5x .. 2x (pitch + feel), centre = 1x
    const double baseRate = std::pow (2.0, (speed - 0.5) * 2.0);

    // DARK lowpass coefficient: 18 kHz -> 800 Hz
    const double darkCutoff = 18000.0 * std::pow (800.0 / 18000.0, dark);
    const float darkCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * darkCutoff / sr));
    const float subCoef  = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 120.0 / sr));

    // Delay: dotted-eighth (0.75 beat), feedback grows with knob
    const int delayLen = juce::jlimit (64, (int) delayBuf[0].size() - 1, (int) (beatSamples * 0.75));
    const float delayFb = 0.25f + 0.45f * delayA;
    const float delayMix = delayA * 0.55f;

    // Reverb
    const float revDecay = 0.70f + 0.24f * reverbA;
    const float revMix = reverbA * 0.55f;

    // HARD
    const float drive = 1.0f + hard * 14.0f;
    const float crushBits = 16.0f - hard * 10.0f;          // 16 -> 6 bits
    const float crushSteps = std::pow (2.0f, crushBits);
    const int holdLen = 1 + (int) (hard * hard * 24.0f);   // sample-rate reduction

    auto* inL = buffer.getReadPointer (0);
    auto* inR = buffer.getReadPointer (1);
    auto* outL = buffer.getWritePointer (0);
    auto* outR = buffer.getWritePointer (1);

    std::uniform_real_distribution<float> uni (0.0f, 1.0f);

    for (int n = 0; n < numSamples; ++n)
    {
        float dry[2] = { inL[n], inR[n] };

        // Capture dry input for slice engine
        capture[0][(size_t) writePos] = dry[0];
        capture[1][(size_t) writePos] = dry[1];

        // ---- Slice engine (stutter / chaos / reverse / chop / build-up) ----
        float sliceOut[2] = { dry[0], dry[1] };
        if (sliceAmount > 0.001f)
        {
            if (sliceCounter <= 0)
            {
                // New slice: length from build-up phase or fixed 1/2 beat
                double lenBeats = 0.5;
                if (buildup > 0.01f)
                {
                    // 2-bar build-up: slices shrink 1 beat -> 1/16 beat
                    double phase = (ppq >= 0.0) ? std::fmod (ppq, 8.0) / 8.0
                                                : std::fmod ((double) writePos / (beatSamples * 8.0), 1.0);
                    lenBeats = std::pow (2.0, juce::jmap (phase, 0.0, 1.0, 0.0, -4.0));
                }
                else if (chaos > 0.01f && uni (rng) < chaos)
                {
                    const double choices[4] = { 0.25, 0.5, 0.5, 1.0 };
                    lenBeats = choices[rng() % 4];
                }
                sliceLength = juce::jmax (256, (int) (beatSamples * lenBeats));
                sliceCounter = sliceLength;

                // Where to read from: normally the slice that just played;
                // chop/chaos jump to a random earlier slice (last 2 beats)
                double jumpBeats = lenBeats;
                if ((chop > 0.01f && uni (rng) < chop) || (chaos > 0.01f && uni (rng) < chaos * 0.7f))
                    jumpBeats = 0.25 + uni (rng) * 1.75;

                sliceReversed = (reverseA > 0.01f && uni (rng) < reverseA)
                             || (chaos > 0.01f && uni (rng) < chaos * 0.4f);

                sliceRate = baseRate;
                if (chaos > 0.01f && uni (rng) < chaos * 0.5f)
                {
                    const double rates[4] = { 0.5, 1.0, 1.5, 2.0 };
                    sliceRate = rates[rng() % 4];
                }

                sliceStartPos = (double) writePos - beatSamples * jumpBeats;
                sliceReadPos = sliceReversed ? sliceStartPos + sliceLength * sliceRate
                                             : sliceStartPos;
                sliceActive = true;
            }

            // Short crossfade at slice edges to avoid clicks
            float env = 1.0f;
            const int fade = 128;
            int intoSlice = sliceLength - sliceCounter;
            if (intoSlice < fade) env = (float) intoSlice / (float) fade;
            if (sliceCounter < fade) env = juce::jmin (env, (float) sliceCounter / (float) fade);

            for (int ch = 0; ch < 2; ++ch)
                sliceOut[ch] = readCapture (ch, sliceReadPos) * env;

            sliceReadPos += sliceReversed ? -sliceRate : sliceRate;
            --sliceCounter;
        }
        else
        {
            sliceCounter = 0;
            sliceActive = false;
        }

        float wet[2];
        for (int ch = 0; ch < 2; ++ch)
            wet[ch] = dry[ch] * (1.0f - sliceAmount) + sliceOut[ch] * sliceAmount;

        // ---- BUILD-UP highpass sweep + gain rise ----
        if (buildup > 0.01f)
        {
            double phase = (ppq >= 0.0) ? std::fmod (ppq, 8.0) / 8.0
                                        : std::fmod ((double) writePos / (beatSamples * 8.0), 1.0);
            double hpCut = 80.0 * std::pow (40.0, phase * buildup); // 80 Hz -> ~3.2 kHz
            float hpCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * hpCut / sr));
            for (int ch = 0; ch < 2; ++ch)
            {
                hpLp[(size_t) ch] += hpCoef * (wet[ch] - hpLp[(size_t) ch]);
                float hp = wet[ch] - hpLp[(size_t) ch];
                wet[ch] = wet[ch] * (1.0f - buildup) + hp * buildup * (0.7f + 0.6f * (float) phase);
            }
        }

        // ---- DARK: lowpass + sub weight + gentle saturation ----
        if (dark > 0.001f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                darkLp[(size_t) ch] += darkCoef * (wet[ch] - darkLp[(size_t) ch]);
                subLp[(size_t) ch]  += subCoef * (wet[ch] - subLp[(size_t) ch]);
                float darkened = darkLp[(size_t) ch] + subLp[(size_t) ch] * 0.5f * dark;
                darkened = std::tanh (darkened * (1.0f + dark * 1.5f));
                wet[ch] = wet[ch] * (1.0f - dark * 0.85f) + darkened * dark * 0.85f;
            }
        }

        // ---- DELAY (tempo-synced, filtered feedback) ----
        if (delayA > 0.001f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& buf = delayBuf[(size_t) ch];
                int readPos = delayWrite - delayLen;
                if (readPos < 0) readPos += (int) buf.size();
                float delayed = buf[(size_t) readPos];
                delayLpState[(size_t) ch] += 0.35f * (delayed - delayLpState[(size_t) ch]);
                buf[(size_t) delayWrite] = wet[ch] + delayLpState[(size_t) ch] * delayFb;
                wet[ch] += delayed * delayMix;
            }
            delayWrite = (delayWrite + 1) % (int) delayBuf[0].size();
        }

        // ---- REVERB (Schroeder) ----
        if (reverbA > 0.001f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                float in = wet[ch] * 0.5f;
                float sum = 0.0f;
                for (auto& comb : combs[(size_t) ch])
                {
                    float y = comb.buf[(size_t) comb.pos];
                    comb.lp += 0.3f * (y - comb.lp);
                    comb.buf[(size_t) comb.pos] = in + comb.lp * revDecay;
                    comb.pos = (comb.pos + 1) % (int) comb.buf.size();
                    sum += y;
                }
                float rev = sum * 0.25f;
                for (auto& ap : allpasses[(size_t) ch])
                {
                    float y = ap.buf[(size_t) ap.pos];
                    float x = rev + y * 0.5f;
                    ap.buf[(size_t) ap.pos] = x;
                    ap.pos = (ap.pos + 1) % (int) ap.buf.size();
                    rev = y - x * 0.5f;
                }
                wet[ch] += rev * revMix;
            }
        }

        // ---- HARD: saturation + bitcrush + sample-rate reduction ----
        if (hard > 0.001f)
        {
            if (holdCounter <= 0)
            {
                holdSample = { wet[0], wet[1] };
                holdCounter = holdLen;
            }
            --holdCounter;
            for (int ch = 0; ch < 2; ++ch)
            {
                float x = holdSample[(size_t) ch];
                x = std::tanh (x * drive) / std::tanh (drive * 0.7f);
                x = std::round (x * crushSteps) / crushSteps;
                wet[ch] = wet[ch] * (1.0f - hard * 0.8f) + x * hard * 0.8f;
            }
        }

        // ---- MIX + soft limiter ----
        for (int ch = 0; ch < 2; ++ch)
        {
            float out = dry[ch] * (1.0f - mix) + wet[ch] * mix;
            out = std::tanh (out * 1.1f) / std::tanh (1.1f);
            (ch == 0 ? outL : outR)[n] = juce::jlimit (-1.0f, 1.0f, out);
        }

        writePos = (writePos + 1) % bufSize;
    }
}

void NightshotAudioProcessor::applyPreset (int index)
{
    // dark, speed, chaos, hard, mix, delay, reverb, stutter, buildup, reverse, chop
    static const float presets[6][11] = {
        { 0.75f, 0.50f, 0.00f, 0.30f, 0.85f, 0.15f, 0.35f, 0.00f, 0.00f, 0.00f, 0.00f }, // Dark Trap
        { 0.45f, 0.00f, 0.00f, 0.20f, 0.90f, 0.00f, 0.20f, 0.55f, 0.00f, 0.00f, 0.00f }, // Half Time
        { 0.35f, 0.55f, 0.90f, 0.45f, 0.90f, 0.25f, 0.20f, 0.40f, 0.00f, 0.35f, 0.60f }, // Chaos
        { 0.25f, 0.50f, 0.10f, 0.35f, 0.95f, 0.20f, 0.25f, 0.30f, 0.95f, 0.00f, 0.00f }, // Build-Up Drop
        { 0.65f, 0.40f, 0.20f, 0.15f, 0.90f, 0.35f, 0.70f, 0.00f, 0.00f, 0.95f, 0.00f }, // Reverse Void
        { 0.40f, 0.50f, 0.00f, 0.95f, 0.85f, 0.00f, 0.10f, 0.00f, 0.00f, 0.00f, 0.00f }, // Hard 808
    };
    static const char* ids[11] = { "dark","speed","chaos","hard","mix","delay","reverb","stutter","buildup","reverse","chop" };
    if (index < 0 || index >= 6) return;
    for (int i = 0; i < 11; ++i)
        if (auto* p = apvts.getParameter (ids[i]))
            p->setValueNotifyingHost (presets[index][i]);
}

void NightshotAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NightshotAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* NightshotAudioProcessor::createEditor()
{
    return new NightshotAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NightshotAudioProcessor();
}
