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
    add ("filter",  "Filter",   0.50f);
    add ("drive",   "Drive",    0.15f);
    add ("width",   "Width",    0.50f);
    add ("gate",    "Gate",     0.00f);
    add ("pitch",   "Pitch",    0.50f);
    add ("freeze",  "Freeze",   0.00f);
    add ("tremolo", "Tremolo",  0.00f);
    add ("phaser",  "Phaser",   0.00f);
    add ("sub",     "Sub",      0.20f);
    add ("air",     "Air",      0.15f);
    add ("punch",   "Punch",    0.20f);
    add ("glue",    "Glue",     0.25f);
    return { params.begin(), params.end() };
}

NightshotAudioProcessor::NightshotAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VENOM", createParameterLayout())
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
    pFilter  = apvts.getRawParameterValue ("filter");
    pDrive   = apvts.getRawParameterValue ("drive");
    pWidth   = apvts.getRawParameterValue ("width");
    pGate    = apvts.getRawParameterValue ("gate");
    pPitch   = apvts.getRawParameterValue ("pitch");
    pFreeze  = apvts.getRawParameterValue ("freeze");
    pTremolo = apvts.getRawParameterValue ("tremolo");
    pPhaser  = apvts.getRawParameterValue ("phaser");
    pSub     = apvts.getRawParameterValue ("sub");
    pAir     = apvts.getRawParameterValue ("air");
    pPunch   = apvts.getRawParameterValue ("punch");
    pGlue    = apvts.getRawParameterValue ("glue");

    // Allocate buffers up front: some hosts (plugin scanners / verification)
    // may call processBlock before prepareToPlay. Without this the capture,
    // delay and reverb buffers are empty and the first block can crash/hang
    // the host. prepareToPlay() will re-allocate at the real sample rate.
    prepareToPlay (44100.0, 512);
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
    filtLp1 = { 0.0f, 0.0f }; filtLp2 = { 0.0f, 0.0f };
    subWeightLp = { 0.0f, 0.0f }; airLp = { 0.0f, 0.0f };
    punchFast = { 0.0f, 0.0f }; punchSlow = { 0.0f, 0.0f };
    glueEnv = 0.0f; gatePhase = 0.0; tremPhase = 0.0; gateEnv = 1.0f;
    phaserX = {}; phaserY = {}; phaserFb = { 0.0f, 0.0f }; phaserPhase = 0.0;
    pitchPhase = { 0.0, 0.5 }; pitchStart = { 0.0, 0.0 }; pitchBlend = 0.0f;
    freezeOn = false; freezeCounter = 0;
    meterIn.store (0.0f); meterOut.store (0.0f);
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
    // Safety net if a host ever processes before prepareToPlay().
    if (capture[0].empty() || capture[1].empty()
        || delayBuf[0].empty() || delayBuf[1].empty())
        return;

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
    const float filter  = pFilter->load();
    const float driveA  = pDrive->load();
    const float width   = pWidth->load();
    const float gate    = pGate->load();
    const float pitch   = pPitch->load();
    const float freeze  = pFreeze->load();
    const float tremolo = pTremolo->load();
    const float phaser  = pPhaser->load();
    const float subA    = pSub->load();
    const float air     = pAir->load();
    const float punch   = pPunch->load();
    const float glue    = pGlue->load();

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

    // ---- v0.2 coefficients ----
    // FILTER: centre neutral, left = lowpass sweep, right = highpass sweep
    const float filtAmt = std::abs (filter - 0.5f) * 2.0f;
    const double filtCut = (filter < 0.5f)
        ? 18000.0 * std::pow (250.0 / 18000.0, filtAmt)
        : 30.0 * std::pow (3000.0 / 30.0, filtAmt);
    const float filtCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * filtCut / sr));
    const float subWeightCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 90.0 / sr));
    const float airCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 6000.0 / sr));
    const float punchFastCoef = (float) (1.0 - std::exp (-1.0 / (0.001 * sr)));
    const float punchSlowCoef = (float) (1.0 - std::exp (-1.0 / (0.080 * sr)));
    // PITCH: -12..+12 semitones, granular
    const double pitchSemi = (pitch - 0.5) * 24.0;
    const double pitchRate = std::pow (2.0, pitchSemi / 12.0);
    const int grainLen = juce::jmax (1024, (int) (sr * 0.09));
    const float pitchTarget = (std::abs (pitchSemi) > 0.05) ? 1.0f : 0.0f;
    float blockPeakIn = 0.0f, blockPeakOut = 0.0f;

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

        // ---- PITCH: two crossfaded grains from the capture buffer ----
        pitchBlend += 0.002f * (pitchTarget - pitchBlend);
        if (pitchBlend > 0.001f)
        {
            float pitched[2] = { 0.0f, 0.0f };
            for (int gr = 0; gr < 2; ++gr)
            {
                double& phase = pitchPhase[(size_t) gr];
                if (phase >= 1.0)
                {
                    phase -= 1.0;
                    pitchStart[(size_t) gr] = (double) writePos - grainLen;
                }
                float win = (float) std::sin (juce::MathConstants<double>::pi * phase);
                win *= win; // Hann-ish
                double pos = pitchStart[(size_t) gr] + phase * grainLen * pitchRate;
                for (int ch = 0; ch < 2; ++ch)
                    pitched[ch] += readCapture (ch, pos) * win;
                phase += 1.0 / grainLen;
            }
            for (int ch = 0; ch < 2; ++ch)
                wet[ch] = wet[ch] * (1.0f - pitchBlend) + pitched[ch] * pitchBlend;
        }

        // ---- FREEZE: loop the last half-beat, blend by knob ----
        if (freeze > 0.01f)
        {
            if (! freezeOn)
            {
                freezeOn = true;
                freezeLen = juce::jmax (1024, (int) (beatSamples * 0.5));
                freezeStart = (double) writePos - freezeLen;
                freezeCounter = 0;
            }
            float env = 1.0f;
            const int fade = 256;
            if (freezeCounter < fade) env = (float) freezeCounter / (float) fade;
            if (freezeLen - freezeCounter < fade)
                env = juce::jmin (env, (float) (freezeLen - freezeCounter) / (float) fade);
            for (int ch = 0; ch < 2; ++ch)
            {
                float fz = readCapture (ch, freezeStart + freezeCounter) * env;
                wet[ch] = wet[ch] * (1.0f - freeze) + fz * freeze;
            }
            if (++freezeCounter >= freezeLen) freezeCounter = 0;
        }
        else
            freezeOn = false;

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

        // ---- FILTER: DJ-style, left lowpass / right highpass ----
        if (filtAmt > 0.01f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                filtLp1[(size_t) ch] += filtCoef * (wet[ch] - filtLp1[(size_t) ch]);
                filtLp2[(size_t) ch] += filtCoef * (filtLp1[(size_t) ch] - filtLp2[(size_t) ch]);
                float filtered = (filter < 0.5f) ? filtLp2[(size_t) ch]
                                                 : wet[ch] - filtLp2[(size_t) ch];
                wet[ch] = wet[ch] * (1.0f - filtAmt) + filtered * filtAmt;
            }
        }

        // ---- DRIVE: warm saturation ----
        if (driveA > 0.001f)
        {
            const float dGain = 1.0f + driveA * 6.0f;
            const float norm = std::tanh (dGain * 0.8f);
            for (int ch = 0; ch < 2; ++ch)
                wet[ch] = wet[ch] * (1.0f - driveA)
                        + std::tanh (wet[ch] * dGain) / norm * 0.8f * driveA;
        }

        // ---- SUB weight + AIR brightness + PUNCH transients ----
        for (int ch = 0; ch < 2; ++ch)
        {
            if (subA > 0.001f)
            {
                subWeightLp[(size_t) ch] += subWeightCoef * (wet[ch] - subWeightLp[(size_t) ch]);
                wet[ch] += subWeightLp[(size_t) ch] * subA * 1.1f;
            }
            if (air > 0.001f)
            {
                airLp[(size_t) ch] += airCoef * (wet[ch] - airLp[(size_t) ch]);
                wet[ch] += (wet[ch] - airLp[(size_t) ch]) * air * 0.9f;
            }
            if (punch > 0.001f)
            {
                float a = std::abs (wet[ch]);
                punchFast[(size_t) ch] += punchFastCoef * (a - punchFast[(size_t) ch]);
                punchSlow[(size_t) ch] += punchSlowCoef * (a - punchSlow[(size_t) ch]);
                float transient = juce::jlimit (0.0f, 1.0f,
                    (punchFast[(size_t) ch] - punchSlow[(size_t) ch]) * 5.0f);
                wet[ch] *= 1.0f + punch * transient * 0.9f;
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

        // ---- PHASER: 4 allpasses, tempo-synced LFO sweep ----
        if (phaser > 0.001f)
        {
            double lfo = 0.5 + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * phaserPhase);
            double f = 300.0 * std::pow (1800.0 / 300.0, lfo);
            double t = std::tan (juce::MathConstants<double>::pi * f / sr);
            float apCoef = (float) ((t - 1.0) / (t + 1.0));
            for (int ch = 0; ch < 2; ++ch)
            {
                float x = wet[ch] + phaserFb[(size_t) ch] * 0.45f * phaser;
                for (int i = 0; i < 4; ++i)
                {
                    float y = apCoef * x + phaserX[(size_t) ch][(size_t) i]
                            - apCoef * phaserY[(size_t) ch][(size_t) i];
                    phaserX[(size_t) ch][(size_t) i] = x;
                    phaserY[(size_t) ch][(size_t) i] = y;
                    x = y;
                }
                phaserFb[(size_t) ch] = x;
                wet[ch] += x * phaser * 0.7f;
            }
        }
        phaserPhase += 0.5 / beatSamples; // half-note cycle
        if (phaserPhase >= 1.0) phaserPhase -= 1.0;

        // ---- TREMOLO: tempo-synced (8th notes), slight stereo offset ----
        if (tremolo > 0.001f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                double ph = tremPhase + (ch == 1 ? 0.125 : 0.0);
                float shape = 0.5f + 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * ph);
                wet[ch] *= 1.0f - tremolo * shape;
            }
        }
        tremPhase += 2.0 / beatSamples; // 2 cycles per beat = 8ths
        if (tremPhase >= 1.0) tremPhase -= 1.0;

        // ---- GATE: 16th-note trance pattern ----
        if (gate > 0.001f)
        {
            static const float pattern[16] = { 1,0,1,1, 0,1,0,1, 1,0,1,0, 1,1,0,0 };
            double beats = (ppq >= 0.0) ? ppq : gatePhase;
            int step = ((int) std::floor (beats * 4.0)) & 15;
            float target = pattern[step];
            float coef = (target > gateEnv) ? 0.02f : 0.002f;
            gateEnv += coef * (target - gateEnv);
            float g = 1.0f - gate * (1.0f - gateEnv);
            wet[0] *= g; wet[1] *= g;
        }
        gatePhase += 1.0 / beatSamples;

        // ---- WIDTH: mid/side, centre = normal stereo ----
        if (std::abs (width - 0.5f) > 0.001f)
        {
            float mid  = 0.5f * (wet[0] + wet[1]);
            float side = 0.5f * (wet[0] - wet[1]) * (width * 2.0f);
            wet[0] = mid + side;
            wet[1] = mid - side;
        }

        // ---- GLUE: soft-knee compression + makeup drive ----
        if (glue > 0.001f)
        {
            float peak = juce::jmax (std::abs (wet[0]), std::abs (wet[1]));
            float envCoef = (peak > glueEnv) ? 0.01f : 0.0005f;
            glueEnv += envCoef * (peak - glueEnv);
            float thresh = 0.85f - glue * 0.55f;
            float gain = 1.0f;
            if (glueEnv > thresh)
                gain = thresh + (glueEnv - thresh) * (1.0f - glue * 0.75f);
            gain = (glueEnv > 0.0001f) ? gain / glueEnv : 1.0f;
            float makeup = 1.0f + glue * 0.8f;
            for (int ch = 0; ch < 2; ++ch)
                wet[ch] = std::tanh (wet[ch] * gain * makeup);
        }

        // ---- MIX + soft limiter ----
        for (int ch = 0; ch < 2; ++ch)
        {
            float out = dry[ch] * (1.0f - mix) + wet[ch] * mix;
            out = std::tanh (out * 1.1f) / std::tanh (1.1f);
            out = juce::jlimit (-1.0f, 1.0f, out);
            (ch == 0 ? outL : outR)[n] = out;
            blockPeakIn  = juce::jmax (blockPeakIn,  std::abs (dry[ch]));
            blockPeakOut = juce::jmax (blockPeakOut, std::abs (out));
        }

        writePos = (writePos + 1) % bufSize;
    }

    meterIn.store (blockPeakIn);
    meterOut.store (blockPeakOut);
}

const char* NightshotAudioProcessor::presetName (int index)
{
    static const char* names[numPresets] = {
        "Dark Trap", "Half Time", "Chaos", "Build-Up Drop", "Reverse Void",
        "Hard 808", "Underwater", "Rage", "Vintage", "Space"
    };
    return (index >= 0 && index < numPresets) ? names[index] : "";
}

void NightshotAudioProcessor::applyPreset (int index)
{
    // dark speed chaos hard mix | delay reverb stutter buildup reverse chop |
    // filter drive width gate pitch freeze | tremolo phaser sub air punch glue
    static const float presets[numPresets][23] = {
        { .75f,.50f,.00f,.30f,.85f, .15f,.35f,.00f,.00f,.00f,.00f, .50f,.25f,.55f,.00f,.50f,.00f, .00f,.00f,.45f,.10f,.30f,.40f }, // Dark Trap
        { .45f,.00f,.00f,.20f,.90f, .00f,.20f,.55f,.00f,.00f,.00f, .45f,.15f,.50f,.00f,.50f,.00f, .25f,.00f,.35f,.10f,.20f,.30f }, // Half Time
        { .35f,.55f,.90f,.45f,.90f, .25f,.20f,.40f,.00f,.35f,.60f, .50f,.35f,.70f,.35f,.50f,.00f, .30f,.40f,.30f,.30f,.40f,.35f }, // Chaos
        { .25f,.50f,.10f,.35f,.95f, .20f,.25f,.30f,.95f,.00f,.00f, .65f,.30f,.60f,.45f,.50f,.00f, .55f,.25f,.25f,.45f,.50f,.45f }, // Build-Up Drop
        { .65f,.40f,.20f,.15f,.90f, .35f,.70f,.00f,.00f,.95f,.00f, .40f,.10f,.75f,.00f,.42f,.30f, .20f,.55f,.40f,.20f,.10f,.30f }, // Reverse Void
        { .40f,.50f,.00f,.95f,.85f, .00f,.10f,.00f,.00f,.00f,.00f, .50f,.55f,.45f,.00f,.50f,.00f, .00f,.00f,.80f,.15f,.70f,.60f }, // Hard 808
        { .90f,.42f,.00f,.05f,.90f, .30f,.55f,.00f,.00f,.20f,.00f, .18f,.05f,.65f,.00f,.46f,.25f, .45f,.65f,.55f,.00f,.05f,.35f }, // Underwater
        { .30f,.55f,.45f,.85f,.95f, .10f,.15f,.35f,.00f,.00f,.45f, .60f,.80f,.70f,.55f,.54f,.00f, .65f,.30f,.60f,.50f,.80f,.70f }, // Rage
        { .55f,.48f,.00f,.35f,.80f, .25f,.30f,.00f,.00f,.00f,.00f, .35f,.45f,.35f,.00f,.50f,.00f, .35f,.45f,.40f,.05f,.25f,.55f }, // Vintage
        { .50f,.45f,.15f,.05f,.90f, .55f,.85f,.00f,.00f,.40f,.00f, .42f,.05f,.90f,.00f,.50f,.45f, .30f,.70f,.35f,.55f,.10f,.30f }, // Space
    };
    static const char* ids[23] = { "dark","speed","chaos","hard","mix",
        "delay","reverb","stutter","buildup","reverse","chop",
        "filter","drive","width","gate","pitch","freeze",
        "tremolo","phaser","sub","air","punch","glue" };
    if (index < 0 || index >= numPresets) return;
    for (int i = 0; i < 23; ++i)
        if (auto* p = apvts.getParameter (ids[i]))
            p->setValueNotifyingHost (presets[index][i]);
}

void NightshotAudioProcessor::randomize()
{
    auto& r = juce::Random::getSystemRandom();
    auto set = [this] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
    };
    auto around = [&r] (float centre, float spread)
    {
        // centre-biased: average of two uniforms
        return centre + ((r.nextFloat() + r.nextFloat()) * 0.5f - 0.5f) * 2.0f * spread;
    };
    set ("dark",    r.nextFloat() * 0.9f);
    set ("speed",   around (0.5f, 0.30f));
    set ("chaos",   r.nextFloat() < 0.5f ? 0.0f : r.nextFloat() * 0.8f);
    set ("hard",    r.nextFloat() * 0.85f);
    set ("mix",     0.75f + r.nextFloat() * 0.25f);
    set ("delay",   r.nextFloat() * 0.6f);
    set ("reverb",  r.nextFloat() * 0.7f);
    set ("stutter", r.nextFloat() < 0.6f ? 0.0f : r.nextFloat() * 0.7f);
    set ("buildup", 0.0f);
    set ("reverse", r.nextFloat() < 0.6f ? 0.0f : r.nextFloat() * 0.8f);
    set ("chop",    r.nextFloat() < 0.6f ? 0.0f : r.nextFloat() * 0.7f);
    set ("filter",  around (0.5f, 0.35f));
    set ("drive",   r.nextFloat() * 0.7f);
    set ("width",   around (0.55f, 0.35f));
    set ("gate",    r.nextFloat() < 0.6f ? 0.0f : r.nextFloat() * 0.8f);
    set ("pitch",   around (0.5f, 0.22f));
    set ("freeze",  r.nextFloat() < 0.75f ? 0.0f : r.nextFloat() * 0.6f);
    set ("tremolo", r.nextFloat() < 0.5f ? 0.0f : r.nextFloat() * 0.8f);
    set ("phaser",  r.nextFloat() * 0.7f);
    set ("sub",     r.nextFloat() * 0.8f);
    set ("air",     r.nextFloat() * 0.6f);
    set ("punch",   r.nextFloat() * 0.8f);
    set ("glue",    0.2f + r.nextFloat() * 0.6f);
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
