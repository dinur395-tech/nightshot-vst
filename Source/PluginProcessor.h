#pragma once
#include <JuceHeader.h>
#include <array>
#include <random>

class NightshotAudioProcessor : public juce::AudioProcessor
{
public:
    NightshotAudioProcessor();
    ~NightshotAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NIGHTSHOT"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void applyPreset (int index);

private:
    std::atomic<float>* pDark = nullptr;
    std::atomic<float>* pSpeed = nullptr;
    std::atomic<float>* pChaos = nullptr;
    std::atomic<float>* pHard = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pDelay = nullptr;
    std::atomic<float>* pReverb = nullptr;
    std::atomic<float>* pStutter = nullptr;
    std::atomic<float>* pBuildup = nullptr;
    std::atomic<float>* pReverse = nullptr;
    std::atomic<float>* pChop = nullptr;

    double sr = 44100.0;

    // Circular capture buffer (stereo, ~8 seconds)
    static constexpr int bufSize = 1 << 19; // 524288 samples
    std::array<std::vector<float>, 2> capture;
    int writePos = 0;

    // Slice playback state
    double sliceReadPos = 0.0;
    double sliceStartPos = 0.0;
    int sliceCounter = 0;
    int sliceLength = 11025;
    double sliceRate = 1.0;
    bool sliceReversed = false;
    bool sliceActive = false;
    std::mt19937 rng { 12345 };

    // Delay
    std::array<std::vector<float>, 2> delayBuf;
    int delayWrite = 0;
    std::array<float, 2> delayLpState { 0.0f, 0.0f };

    // Schroeder reverb: 4 combs + 2 allpass per channel
    struct Comb { std::vector<float> buf; int pos = 0; float lp = 0.0f; };
    struct Allpass { std::vector<float> buf; int pos = 0; };
    std::array<std::array<Comb, 4>, 2> combs;
    std::array<std::array<Allpass, 2>, 2> allpasses;

    // Dark lowpass + sub
    std::array<float, 2> darkLp { 0.0f, 0.0f };
    std::array<float, 2> subLp { 0.0f, 0.0f };
    // Build-up highpass
    std::array<float, 2> hpLp { 0.0f, 0.0f };
    // Bitcrush sample-hold
    std::array<float, 2> holdSample { 0.0f, 0.0f };
    int holdCounter = 0;

    float readCapture (int ch, double pos) const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NightshotAudioProcessor)
};
