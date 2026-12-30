#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

constexpr int numBands = 8;
extern const juce::StringArray types, artists;
enum Type { lowCut, highCut, lowShelf, highShelf, bell, notch, bandPass };
juce::String bid (int band, const char* what);

class Processor : public juce::AudioProcessor
{
public:
    Processor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RAYSKIP EQ PRO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    float get (const juce::String& id) const { return state.getRawParameterValue (id)->load(); }
    void set (const juce::String& id, float value);
    void applyArtist (int);
    double magnitude (float hz) const;

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inPeak[2] {}, outPeak[2] {}, scope[2][2048] {};
    std::atomic<int> solo { -1 };
private:
    struct Band
    {
        std::atomic<float>* p[6]; // on, type, freq, gain, q, slope
        juce::dsp::IIR::Filter<float> f[2][4];
        juce::dsp::IIR::Coefficients<float>::Ptr c[4];
        float freq = 1000, gain = 0, q = 1;
        int stages = 1;
    } bands[numBands];
    void design (Band&, int type);
    juce::dsp::Compressor<float> comp;
    juce::dsp::Limiter<float> limiter;
    juce::dsp::IIR::Filter<float> soloFilter[2];
    juce::AudioBuffer<float> dry;
    double sr = 44100;
    float essLow[2] {}, essEnv[2] {}, excLow[2] {};
    int scopePos = 0;
};
