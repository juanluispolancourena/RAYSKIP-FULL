#include "PluginProcessor.h"

const juce::StringArray types { "Low Cut", "High Cut", "Low Shelf", "High Shelf", "Bell", "Notch", "Band Pass" };
const juce::StringArray artists { "Daddy Yankee","Bad Bunny","Feid","Karol G","J Balvin","Anuel AA","Ozuna","Don Omar",
 "El Alfa","Rochy RD","Mozart La Para","Bulin 47","Lapiz Conciente","Wisin","Yandel","Tego Calderon","Rauw Alejandro",
 "Arcangel","Nicky Jam","Myke Towers","Zion","Lennox","Chencho Corleone","Chimbala","La Perversa","Tokischa","Yailin" };

// Profili originali: low cut Hz, corpo dB, medi dB, presenza Hz, presenza dB, aria dB, Q medi
static const float prof[27][7] = {
 {80,2,-3,2500,2.5f,4,1.4f},{75,2.5f,-2,3000,2,3,1.2f},{90,1,-2.5f,3500,2,4,1.3f},{110,0,-2,3200,2.5f,4.5f,1.2f},
 {90,1,-2,3000,2,4,1},{85,2,-3,2800,3,2.5f,1.5f},{100,1,-2,3600,2.5f,4,1.2f},{75,3,-2.5f,2200,2,2,1},
 {90,3,-3.5f,3000,4,3,1.6f},{90,2,-3,2800,3.5f,3,1.5f},{85,2,-3,2600,3,2,1.4f},{85,2,-2.5f,3200,3,2.5f,1.3f},
 {70,2,-2,2400,2,2,1},{85,1,-2.5f,2700,3,3,1.3f},{95,1,-2,3300,2.5f,3.5f,1.2f},{65,3,-1.5f,1900,2,1,0.9f},
 {100,0,-2.5f,4000,2,5,1.3f},{85,1.5f,-3,2900,3,3,1.4f},{80,2,-2,2500,2,3,1.1f},{75,2,-2.5f,3000,2.5f,3,1.2f},
 {100,0.5f,-2,3400,2,4,1.1f},{80,2,-2,2600,2.5f,3,1.1f},{100,1,-2,3500,2,4.5f,1.2f},{90,2.5f,-3,3100,3.5f,2.5f,1.5f},
 {110,1,-2.5f,3300,3,3.5f,1.3f},{100,1,-3,3000,3,3,1.4f},{120,0.5f,-2,3800,2,4,1.2f} };

struct Simple { const char* id; float lo, hi, def; };
static const Simple simple[] { {"thr",-48,0,-18},{"ratio",1,12,3},{"att",0.1f,100,8},{"rel",10,600,100},
 {"essThr",-48,0,-24},{"essAmt",0,100,50},{"drive",0,24,6},{"satMix",0,100,25},{"excite",0,100,20},{"width",0,200,100},
 {"input",-18,18,0},{"output",-18,18,0},{"mix",0,100,100},{"msMode",0,2,0} };
static const char* toggles[] { "compOn","essOn","satOn","excOn","limOn","bypass","autoGain" };

juce::String bid (int b, const char* w) { return "b" + juce::String (b) + w; }

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [&l] (juce::String id, float lo, float hi, float def, float step = 0.01f, float skew = 1.0f)
    { l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, id, juce::NormalisableRange<float> (lo, hi, step, skew), def)); };
    const int type[] { lowCut, lowShelf, bell, bell, bell, bell, highShelf, highCut };
    const float freq[] { 80, 180, 450, 1000, 2500, 5000, 12000, 20000 };
    for (int b = 0; b < numBands; ++b)
    {
        num (bid (b, "on"), 0, 1, b == 3 || b == 5 ? 0.0f : 1.0f, 1);
        num (bid (b, "type"), 0, 6, (float) type[b], 1);
        num (bid (b, "freq"), 20, 20000, freq[b], 0.1f, 0.25f);
        num (bid (b, "gain"), -12, 12, 0);
        num (bid (b, "q"), 0.1f, 12, b == 0 || b == 7 ? 0.71f : 1.0f, 0.01f, 0.4f);
        num (bid (b, "slope"), 0, 2, b == 7 ? 1.0f : 0.0f, 1);
    }
    for (auto& s : simple) num (s.id, s.lo, s.hi, s.def, juce::String (s.id) == "msMode" ? 1.0f : 0.01f);
    for (auto* id : toggles) l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, id, juce::String (id) == "limOn"));
    return l;
}

Processor::Processor() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
    .withOutput ("Out", juce::AudioChannelSet::stereo())), state (*this, &undo, "STATE", layout())
{
    const char* names[] { "on", "type", "freq", "gain", "q", "slope" };
    for (int b = 0; b < numBands; ++b)
    {
        for (int i = 0; i < 6; ++i) bands[b].p[i] = state.getRawParameterValue (bid (b, names[i]));
        for (int s = 0; s < 4; ++s)
        {
            bands[b].c[s] = new juce::dsp::IIR::Coefficients<float> (1, 0, 0, 1, 0, 0);
            for (int ch = 0; ch < 2; ++ch) bands[b].f[ch][s].coefficients = bands[b].c[s];
        }
    }
}

void Processor::set (const juce::String& id, float v)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void Processor::applyArtist (int a)
{
    a = juce::jlimit (0, (int) artists.size() - 1, a);
    const auto* v = prof[a];
    undo.beginNewTransaction();
    auto band = [this] (int b, int type, float f, float g, float q)
    { set (bid (b, "on"), 1); set (bid (b, "type"), (float) type); set (bid (b, "freq"), f); set (bid (b, "gain"), g); set (bid (b, "q"), q); };
    band (0, lowCut, v[0], 0, 0.71f);      band (1, lowShelf, 160, v[1], 0.8f);
    band (2, bell, 400, v[2], v[6]);       band (4, bell, v[3], v[4], 1.0f);
    band (6, highShelf, 10000, v[5], 0.7f);
    set (bid (3, "on"), 0); set (bid (5, "on"), 0);
    state.state.setProperty ("artist", a, nullptr);
}

void Processor::design (Band& b, int type)
{
    using C = juce::dsp::IIR::ArrayCoefficients<float>;
    const float f = juce::jmin (b.freq, (float) sr * 0.45f), g = juce::Decibels::decibelsToGain (b.gain);
    const bool cut = type == lowCut || type == highCut;
    const int slope = juce::jlimit (0, 2, juce::roundToInt (b.p[5]->load()));
    b.stages = cut ? (1 << slope) : 1; // 12, 24, 48 dB/oct; never exceed 4 stages
    for (int s = 0; s < b.stages; ++s)
    {
        // Q di Butterworth per la cascata
        float q = b.q;
        if (cut) q = b.q * 0.7071f / std::cos (juce::MathConstants<float>::pi * (float) (2 * s + 1) / (float) (4 * b.stages));
        switch (type)
        {
            case lowCut:    *b.c[s] = C::makeHighPass (sr, f, q); break;
            case highCut:   *b.c[s] = C::makeLowPass (sr, f, q); break;
            case lowShelf:  *b.c[s] = C::makeLowShelf (sr, f, q, g); break;
            case highShelf: *b.c[s] = C::makeHighShelf (sr, f, q, g); break;
            case notch:     *b.c[s] = C::makeNotch (sr, f, q); break;
            case bandPass:  *b.c[s] = C::makeBandPass (sr, f, q); break;
            default:        *b.c[s] = C::makePeakFilter (sr, f, q, g); break;
        }
    }
}

double Processor::magnitude (float hz) const
{
    double m = 1;
    for (auto& b : bands)
        if (b.p[0]->load() > 0.5f)
            for (int s = 0; s < b.stages; ++s) m *= b.c[s]->getMagnitudeForFrequency (hz, sr);
    return m;
}

void Processor::prepareToPlay (double rate, int block)
{
    sr = rate;
    juce::dsp::ProcessSpec s { rate, (juce::uint32) block, 2 }, mono { rate, (juce::uint32) block, 1 };
    for (auto& b : bands)
    {
        b.freq = b.p[2]->load(); b.gain = b.p[3]->load(); b.q = b.p[4]->load();
        design (b, juce::jlimit (0, 6, juce::roundToInt (b.p[1]->load())));
        for (auto& ch : b.f) for (auto& f : ch) { f.prepare (mono); f.reset(); }
    }
    for (auto& f : soloFilter)
    {
        *f.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (rate, 1000.0f, 2.0f);
        f.prepare (mono);
    }
    comp.prepare (s); limiter.prepare (s);
    dry.setSize (2, block);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    return out == l.getMainInputChannelSet() && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), ch = juce::jmin (2, buffer.getNumChannels());
    if (n == 0) return;
    for (int c = 0; c < ch; ++c) inPeak[c] = buffer.getMagnitude (c, 0, n);
    if (get ("bypass") > 0.5f) { for (int c = 0; c < ch; ++c) outPeak[c] = inPeak[c].load(); return; }
    if (dry.getNumSamples() < n) dry.setSize (2, n, false, false, true);
    for (int c = 0; c < ch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);
    auto gain = [] (float db) { return juce::Decibels::decibelsToGain (db); };
    buffer.applyGain (gain (get ("input")));

    // EQ, coefficienti aggiornati ogni 32 campioni per evitare click
    const int ms = ch == 2 ? juce::roundToInt (get ("msMode")) : 0; // 0 stereo, 1 mid, 2 side
    auto encode = [&] (float scale)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = buffer.getSample (0, i), b = buffer.getSample (1, i);
            buffer.setSample (0, i, (a + b) * scale); buffer.setSample (1, i, (a - b) * scale);
        }
    };
    if (ms > 0) encode (0.5f);
    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        const float k = 1.0f - std::exp (-(float) len / (0.02f * (float) sr));
        for (auto& b : bands)
        {
            b.freq += k * (b.p[2]->load() - b.freq);
            b.gain += k * (b.p[3]->load() - b.gain);
            b.q    += k * (b.p[4]->load() - b.q);
            design (b, juce::jlimit (0, 6, juce::roundToInt (b.p[1]->load())));
            if (b.p[0]->load() < 0.5f) continue;
            for (int c = 0; c < ch; ++c)
            {
                if ((ms == 1 && c == 1) || (ms == 2 && c == 0)) continue;
                auto* d = buffer.getWritePointer (c, start);
                for (int s = 0; s < b.stages; ++s)
                    for (int i = 0; i < len; ++i) d[i] = b.f[c][s].processSample (d[i]);
            }
        }
    }
    if (ms > 0) encode (1.0f);

    if (get ("autoGain") > 0.5f)
    {
        double sum = 0;
        for (float hz : { 120.0f, 350.0f, 1000.0f, 3000.0f, 8000.0f }) sum += juce::Decibels::gainToDecibels (magnitude (hz));
        buffer.applyGain (gain (-(float) sum / 5.0f));
    }
    const int s = solo.load();
    if (s >= 0)
        for (int c = 0; c < ch; ++c)
        {
            *soloFilter[c].coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (sr, juce::jmin (bands[s].freq, (float) sr * 0.45f), 2.0f);
            auto* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i) d[i] = soloFilter[c].processSample (d[i]);
        }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    const bool essOn = get ("essOn") > 0.5f, satOn = get ("satOn") > 0.5f, excOn = get ("excOn") > 0.5f;
    const float essT = gain (get ("essThr")), essA = get ("essAmt") / 100.0f, d = gain (get ("drive")),
                sat = get ("satMix") / 100.0f, exc = get ("excite") / 100.0f;
    const float kEss = 1.0f - std::exp (-37700.0f / (float) sr), kExc = 1.0f - std::exp (-22000.0f / (float) sr);
    for (int c = 0; c < ch; ++c)
    {
        auto* data = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float x = data[i];
            if (essOn)
            {
                essLow[c] += kEss * (x - essLow[c]);
                const float h = x - essLow[c];
                essEnv[c] = juce::jmax (std::abs (h), essEnv[c] * 0.995f);
                if (essEnv[c] > essT) x = essLow[c] + h * (1.0f - essA * (1.0f - essT / essEnv[c]));
            }
            if (satOn) x += sat * (std::tanh (x * d) / std::sqrt (d) - x);
            if (excOn)
            {
                excLow[c] += kExc * (x - excLow[c]);
                x += exc * 0.5f * std::tanh (3.0f * (x - excLow[c]));
            }
            data[i] = x;
        }
    }
    if (get ("compOn") > 0.5f)
    {
        comp.setThreshold (get ("thr")); comp.setRatio (get ("ratio")); comp.setAttack (get ("att")); comp.setRelease (get ("rel"));
        comp.process (ctx);
    }
    if (ch == 2)
        for (int i = 0; i < n; ++i)
        {
            const float a = buffer.getSample (0, i), b = buffer.getSample (1, i);
            const float m = 0.5f * (a + b), side = 0.5f * (a - b) * get ("width") / 100.0f;
            buffer.setSample (0, i, m + side); buffer.setSample (1, i, m - side);
        }
    const float wet = get ("mix") / 100.0f;
    buffer.applyGain (wet);
    for (int c = 0; c < ch; ++c) buffer.addFrom (c, 0, dry, c, 0, n, 1.0f - wet);
    buffer.applyGain (gain (get ("output")));
    if (get ("limOn") > 0.5f)
    {
        limiter.setThreshold (-0.3f); limiter.setRelease (80.0f);
        limiter.process (ctx);
        for (int c = 0; c < ch; ++c) juce::FloatVectorOperations::clip (buffer.getWritePointer (c), buffer.getReadPointer (c), -0.966f, 0.966f, n);
    }
    for (int c = 0; c < ch; ++c) outPeak[c] = buffer.getMagnitude (c, 0, n);
    for (int i = 0; i < n; ++i)
    {
        scope[0][scopePos] = dry.getSample (0, i);
        scope[1][scopePos] = buffer.getSample (0, i);
        scopePos = (scopePos + 1) % 2048;
    }
}

void Processor::getStateInformation (juce::MemoryBlock& m)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, m);
}
void Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) state.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
