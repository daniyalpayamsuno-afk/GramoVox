#pragma once

#include "FactoryPresets.h"
#include "Spectrum.h"
#include <juce_audio_processors/juce_audio_processors.h>

class GramoProcessor final : public juce::AudioProcessor
{
public:
    GramoProcessor();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;
    const juce::String getName() const override { return "GramoVox"; }
    double getTailLengthSeconds() const override { return .75; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    void applyFactory(int);
    juce::String displayedPreset() const;
    bool storePreset(const juce::String&);
    bool loadUserPreset(const juce::File&);
    juce::Array<juce::File> userPresets() const;
    void stepPreset(int);
    bool isBypassed() const noexcept { return bypass->load(std::memory_order_relaxed)>.5f; }

    juce::AudioProcessorValueTreeState parameters;
    gramo::SpectrumBridge telemetry;
    std::atomic<float> telemetrySampleRate{48000};
    std::atomic<bool> displayBypassed{false};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    static juce::File presetDirectory();
    void run(juce::AudioBuffer<float>&,bool);
    gramo::Settings currentValues() const noexcept;
    juce::ValueTree snapshot(juce::String name);
    bool applyState(juce::ValueTree tree);
    void setPreset(juce::String);
    std::array<std::atomic<float>*,gramo::count> raw {};
    std::atomic<float>* bypass=nullptr;
    gramo::Engine engine;
    mutable juce::CriticalSection presetMutex;
    juce::String presetName{"DEFAULT"};
};
