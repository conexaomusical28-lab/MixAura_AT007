#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include "Parameters.h"
#include "DSP/TuneEngine.h"

class AutoTune007Processor : public juce::AudioProcessor
{
public:
    AutoTune007Processor();
    ~AutoTune007Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (ParamIDs::bypass); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Key detection: GUI starts listening, then asks for the estimate. */
    void startKeyListening() { clearHistogram.store (true); }
    void getDetectedKey (int& key, int& scale) const;
    aura::KeyEstimate getKeyEstimate() const;
    aura::KeyEstimate getRecentKeyEstimate() const;
    float getMonophonyRatio() const { return telemetry.monophony.load(); }

    juce::AudioProcessorValueTreeState apvts;

    struct Telemetry
    {
        std::atomic<float> clarity { 0.0f }, monophony { 1.0f };
        std::atomic<float> hz { 0.0f }, midi { 0.0f }, cents { 0.0f }, inPeak { 0.0f }, outPeak { 0.0f };
        std::atomic<int> target { -1 }, maskBits { 0xFFF };
        std::atomic<bool> voiced { false };
        std::array<std::atomic<float>, 12> histogram {}, recent {};
        std::atomic<int> midiBits { 0 };
    } telemetry;

private:
    aura::TuneEngine engine;
    std::atomic<bool> clearHistogram { false };
    std::atomic<float>* pBypass = nullptr, *pKey = nullptr, *pScale = nullptr, *pRetune = nullptr,
                      * pHumanize = nullptr, *pFlex = nullptr, *pA4 = nullptr, *pTransition = nullptr, *pAmount = nullptr,
                      * pVibrato = nullptr, *pFormant = nullptr, *pRange = nullptr, *pInGain = nullptr, *pOutGain = nullptr,
                      * pMonitor = nullptr, *pCorrection = nullptr, *pTolCents = nullptr, *pTolTime = nullptr,
                      * pVibOn = nullptr, *pFormantMode = nullptr, *pMix = nullptr, *pMidi = nullptr;
    std::array<int, 12> midiHeld {};
    std::array<std::atomic<float>*, 12> pNotes {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoTune007Processor)
};
