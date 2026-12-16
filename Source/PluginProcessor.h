#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"

class VoxStackProcessor : public juce::AudioProcessor
{
public:
    VoxStackProcessor();
    ~VoxStackProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VoxStack"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // ---- metering (written on audio thread, read by GUI) ----
    struct Meters
    {
        std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 };
        std::atomic<float> grGate { 0 }, grDeess { 0 }, grLevel { 0 }, grGlue { 0 }, grDuck { 0 };
        std::atomic<float> corr { 1 }, scDb { -120 };
        std::atomic<bool>  scConnected { false };
    } meters;

private:
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int num);
    void updateParams();

    double sr = 48000.0;
    int maxBlock = 512;
    int currentProgram = 0;
    int latency = 0;

    juce::AudioBuffer<float> work;
    std::vector<float> scMono;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    std::array<vox::Biquad, 2> hpfA, hpfB, lpf, eqLow, eqPocket, eqAir, monoHP;
    vox::Gate gate;
    vox::DeEsser deess;
    vox::Leveler leveler;
    vox::GlueComp glue;
    vox::Ducker ducker;
    vox::Stacker stacker;
    std::array<vox::DcBlocker, 2> satDc;
    std::array<vox::IntDelay, 2> dryDelay;

    juce::SmoothedValue<float> sIn, sOut, sMix, sStack, sWidth, sLevMakeup, sGlueMakeup;

    // cached raw parameter pointers
    struct P
    {
        std::atomic<float>* inGain; std::atomic<float>* hpfOn; std::atomic<float>* hpfFreq; std::atomic<float>* hpfSlope;
        std::atomic<float>* lpfOn; std::atomic<float>* lpfFreq;
        std::atomic<float>* gateOn; std::atomic<float>* gateThr; std::atomic<float>* gateRange; std::atomic<float>* gateAtt;
        std::atomic<float>* gateHold; std::atomic<float>* gateRel;
        std::atomic<float>* dsOn; std::atomic<float>* dsFreq; std::atomic<float>* dsThr; std::atomic<float>* dsRange;
        std::atomic<float>* dsMode; std::atomic<float>* dsListen;
        std::atomic<float>* levOn; std::atomic<float>* levAmount; std::atomic<float>* levGain;
        std::atomic<float>* glueOn; std::atomic<float>* glueThr; std::atomic<float>* glueRatio; std::atomic<float>* glueAtt;
        std::atomic<float>* glueRel; std::atomic<float>* glueKnee; std::atomic<float>* glueGain;
        std::atomic<float>* eqOn; std::atomic<float>* lowFreq; std::atomic<float>* lowGain; std::atomic<float>* pocketFreq;
        std::atomic<float>* pocketGain; std::atomic<float>* pocketQ; std::atomic<float>* airFreq; std::atomic<float>* airGain;
        std::atomic<float>* duckOn; std::atomic<float>* duckThr; std::atomic<float>* duckDepth; std::atomic<float>* duckPocket;
        std::atomic<float>* duckFreq; std::atomic<float>* duckAtt; std::atomic<float>* duckRel;
        std::atomic<float>* satOn; std::atomic<float>* satDrive; std::atomic<float>* satMode; std::atomic<float>* satMix;
        std::atomic<float>* stackOn; std::atomic<float>* stackVoices; std::atomic<float>* stackDetune; std::atomic<float>* stackDelay;
        std::atomic<float>* stackSpread; std::atomic<float>* stackVary; std::atomic<float>* stackLevel; std::atomic<float>* stackTone;
        std::atomic<float>* stackCenter;
        std::atomic<float>* width; std::atomic<float>* monoFreq; std::atomic<float>* mix; std::atomic<float>* outGain;
    } p {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxStackProcessor)
};
