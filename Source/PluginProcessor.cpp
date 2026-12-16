#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

//==============================================================================
namespace
{
String fmtDb (float v, int)   { return (v >= 0 ? "+" : "") + String (v, 1) + " dB"; }
String fmtDbU (float v, int)  { return String (v, 1) + " dB"; }
String fmtHz (float v, int)   { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; }
String fmtMs (float v, int)   { return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; }
String fmtPct (float v, int)  { return String (roundToInt (v)) + " %"; }
String fmtCt (float v, int)   { return String (v, 1) + " ct"; }
String fmtRatio (float v, int){ return String (v, 1) + ":1"; }
String fmtMono (float v, int) { return v <= 20.5f ? String ("Off") : fmtHz (v, 0); }
String fmtVoices (float v, int) { return String (roundToInt (v)); }

NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
{
    NormalisableRange<float> r (lo, hi, step);
    r.setSkewForCentre (centre);
    return r;
}

std::unique_ptr<AudioParameterFloat> fp (const String& id, const String& name, NormalisableRange<float> range,
                                         float def, String (*fmt) (float, int), const String& label = {})
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
        AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (fmt));
}

std::unique_ptr<AudioParameterBool> bp (const String& id, const String& name, bool def)
{
    return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
}

std::unique_ptr<AudioParameterChoice> cp (const String& id, const String& name, StringArray choices, int def)
{
    return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def);
}
} // namespace

AudioProcessorValueTreeState::ParameterLayout VoxStackProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;

    // Input / filters
    l.add (fp ("in_gain",  "Input Gain", { -24.0f, 24.0f, 0.1f }, 0.0f, fmtDb));
    l.add (bp ("hpf_on",   "HPF On", true));
    l.add (fp ("hpf_freq", "HPF Freq", skewed (20.0f, 600.0f, 140.0f, 1.0f), 120.0f, fmtHz));
    l.add (cp ("hpf_slope","HPF Slope", { "12 dB", "24 dB" }, 1));
    l.add (bp ("lpf_on",   "LPF On", false));
    l.add (fp ("lpf_freq", "LPF Freq", skewed (2000.0f, 20000.0f, 8000.0f, 1.0f), 16000.0f, fmtHz));

    // Gate
    l.add (bp ("gate_on",   "Gate On", true));
    l.add (fp ("gate_thr",  "Gate Threshold", { -80.0f, 0.0f, 0.1f }, -50.0f, fmtDbU));
    l.add (fp ("gate_range","Gate Range", { 0.0f, 60.0f, 0.1f }, 15.0f, fmtDbU));
    l.add (fp ("gate_att",  "Gate Attack", skewed (0.1f, 20.0f, 2.0f), 1.0f, fmtMs));
    l.add (fp ("gate_hold", "Gate Hold", skewed (0.0f, 300.0f, 50.0f), 40.0f, fmtMs));
    l.add (fp ("gate_rel",  "Gate Release", skewed (10.0f, 1000.0f, 150.0f), 160.0f, fmtMs));

    // De-esser
    l.add (bp ("ds_on",    "De-Ess On", true));
    l.add (fp ("ds_freq",  "De-Ess Freq", skewed (3000.0f, 12000.0f, 6500.0f, 1.0f), 6500.0f, fmtHz));
    l.add (fp ("ds_thr",   "De-Ess Threshold", { -60.0f, 0.0f, 0.1f }, -30.0f, fmtDbU));
    l.add (fp ("ds_range", "De-Ess Range", { 0.0f, 24.0f, 0.1f }, 8.0f, fmtDbU));
    l.add (cp ("ds_mode",  "De-Ess Mode", { "Split", "Wide" }, 0));
    l.add (bp ("ds_listen","De-Ess Listen", false));

    // Leveler
    l.add (bp ("lev_on",     "Leveler On", true));
    l.add (fp ("lev_amount", "Leveler Amount", { 0.0f, 100.0f, 0.1f }, 40.0f, fmtPct));
    l.add (fp ("lev_gain",   "Leveler Gain", { 0.0f, 18.0f, 0.1f }, 2.0f, fmtDb));

    // Glue comp
    l.add (bp ("glue_on",   "Glue On", true));
    l.add (fp ("glue_thr",  "Glue Threshold", { -40.0f, 0.0f, 0.1f }, -18.0f, fmtDbU));
    l.add (fp ("glue_ratio","Glue Ratio", skewed (1.0f, 10.0f, 3.0f, 0.1f), 3.0f, fmtRatio));
    l.add (fp ("glue_att",  "Glue Attack", skewed (0.1f, 100.0f, 10.0f), 8.0f, fmtMs));
    l.add (fp ("glue_rel",  "Glue Release", skewed (20.0f, 1000.0f, 150.0f), 120.0f, fmtMs));
    l.add (fp ("glue_knee", "Glue Knee", { 0.0f, 12.0f, 0.1f }, 6.0f, fmtDbU));
    l.add (fp ("glue_gain", "Glue Makeup", { 0.0f, 18.0f, 0.1f }, 2.0f, fmtDb));

    // Tone EQ
    l.add (bp ("eq_on",          "EQ On", true));
    l.add (fp ("eq_low_freq",    "Low Shelf Freq", skewed (40.0f, 500.0f, 160.0f, 1.0f), 200.0f, fmtHz));
    l.add (fp ("eq_low_gain",    "Low Shelf Gain", { -12.0f, 12.0f, 0.1f }, -2.0f, fmtDb));
    l.add (fp ("eq_pocket_freq", "Pocket Freq", skewed (600.0f, 6000.0f, 2200.0f, 1.0f), 2500.0f, fmtHz));
    l.add (fp ("eq_pocket_gain", "Pocket Gain", { -12.0f, 6.0f, 0.1f }, -3.0f, fmtDb));
    l.add (fp ("eq_pocket_q",    "Pocket Q", skewed (0.3f, 4.0f, 1.0f, 0.01f), 1.0f, [] (float v, int) { return String (v, 2); }));
    l.add (fp ("eq_air_freq",    "Air Freq", skewed (5000.0f, 18000.0f, 10000.0f, 1.0f), 10000.0f, fmtHz));
    l.add (fp ("eq_air_gain",    "Air Gain", { -12.0f, 12.0f, 0.1f }, 2.0f, fmtDb));

    // Lead duck (sidechain)
    l.add (bp ("duck_on",     "Duck On", false));
    l.add (fp ("duck_thr",    "Duck Threshold", { -60.0f, 0.0f, 0.1f }, -35.0f, fmtDbU));
    l.add (fp ("duck_depth",  "Duck Depth", { 0.0f, 18.0f, 0.1f }, 3.0f, fmtDbU));
    l.add (fp ("duck_pocket", "Duck Pocket", { 0.0f, 12.0f, 0.1f }, 5.0f, fmtDbU));
    l.add (fp ("duck_freq",   "Duck Pocket Freq", skewed (800.0f, 6000.0f, 2400.0f, 1.0f), 2500.0f, fmtHz));
    l.add (fp ("duck_att",    "Duck Attack", skewed (1.0f, 100.0f, 10.0f), 10.0f, fmtMs));
    l.add (fp ("duck_rel",    "Duck Release", skewed (20.0f, 1000.0f, 200.0f), 220.0f, fmtMs));

    // Saturation
    l.add (bp ("sat_on",    "Saturation On", true));
    l.add (fp ("sat_drive", "Sat Drive", { 0.0f, 24.0f, 0.1f }, 4.0f, fmtDbU));
    l.add (cp ("sat_mode",  "Sat Mode", { "Tape", "Tube" }, 0));
    l.add (fp ("sat_mix",   "Sat Mix", { 0.0f, 100.0f, 0.1f }, 100.0f, fmtPct));

    // Stacker
    l.add (bp ("stack_on",     "Stack On", true));
    l.add (fp ("stack_voices", "Stack Voices", { 1.0f, 4.0f, 1.0f }, 2.0f, fmtVoices));
    l.add (fp ("stack_detune", "Stack Detune", { 0.0f, 30.0f, 0.1f }, 9.0f, fmtCt));
    l.add (fp ("stack_delay",  "Stack Delay", { 0.0f, 40.0f, 0.1f }, 14.0f, fmtMs));
    l.add (fp ("stack_spread", "Stack Spread", { 0.0f, 100.0f, 0.1f }, 85.0f, fmtPct));
    l.add (fp ("stack_vary",   "Stack Humanize", { 0.0f, 100.0f, 0.1f }, 40.0f, fmtPct));
    l.add (fp ("stack_level",  "Stack Level", { -24.0f, 6.0f, 0.1f }, -4.0f, fmtDb));
    l.add (fp ("stack_tone",   "Stack Tone", skewed (2000.0f, 20000.0f, 8000.0f, 1.0f), 10000.0f, fmtHz));
    l.add (bp ("stack_center", "Stack Center Voice", true));

    // Output
    l.add (fp ("width",     "Width", { 0.0f, 200.0f, 0.1f }, 120.0f, fmtPct));
    l.add (fp ("mono_freq", "Mono Low", skewed (20.0f, 400.0f, 120.0f, 1.0f), 120.0f, fmtMono));
    l.add (fp ("mix",       "Mix", { 0.0f, 100.0f, 0.1f }, 100.0f, fmtPct));
    l.add (fp ("out_gain",  "Output Gain", { -24.0f, 24.0f, 0.1f }, 0.0f, fmtDb));

    return l;
}

//==============================================================================
VoxStackProcessor::VoxStackProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "VoxStack", createLayout())
{
    auto g = [this] (const char* id) { auto* r = apvts.getRawParameterValue (id); jassert (r != nullptr); return r; };

    p.inGain = g ("in_gain"); p.hpfOn = g ("hpf_on"); p.hpfFreq = g ("hpf_freq"); p.hpfSlope = g ("hpf_slope");
    p.lpfOn = g ("lpf_on"); p.lpfFreq = g ("lpf_freq");
    p.gateOn = g ("gate_on"); p.gateThr = g ("gate_thr"); p.gateRange = g ("gate_range"); p.gateAtt = g ("gate_att");
    p.gateHold = g ("gate_hold"); p.gateRel = g ("gate_rel");
    p.dsOn = g ("ds_on"); p.dsFreq = g ("ds_freq"); p.dsThr = g ("ds_thr"); p.dsRange = g ("ds_range");
    p.dsMode = g ("ds_mode"); p.dsListen = g ("ds_listen");
    p.levOn = g ("lev_on"); p.levAmount = g ("lev_amount"); p.levGain = g ("lev_gain");
    p.glueOn = g ("glue_on"); p.glueThr = g ("glue_thr"); p.glueRatio = g ("glue_ratio"); p.glueAtt = g ("glue_att");
    p.glueRel = g ("glue_rel"); p.glueKnee = g ("glue_knee"); p.glueGain = g ("glue_gain");
    p.eqOn = g ("eq_on"); p.lowFreq = g ("eq_low_freq"); p.lowGain = g ("eq_low_gain"); p.pocketFreq = g ("eq_pocket_freq");
    p.pocketGain = g ("eq_pocket_gain"); p.pocketQ = g ("eq_pocket_q"); p.airFreq = g ("eq_air_freq"); p.airGain = g ("eq_air_gain");
    p.duckOn = g ("duck_on"); p.duckThr = g ("duck_thr"); p.duckDepth = g ("duck_depth"); p.duckPocket = g ("duck_pocket");
    p.duckFreq = g ("duck_freq"); p.duckAtt = g ("duck_att"); p.duckRel = g ("duck_rel");
    p.satOn = g ("sat_on"); p.satDrive = g ("sat_drive"); p.satMode = g ("sat_mode"); p.satMix = g ("sat_mix");
    p.stackOn = g ("stack_on"); p.stackVoices = g ("stack_voices"); p.stackDetune = g ("stack_detune"); p.stackDelay = g ("stack_delay");
    p.stackSpread = g ("stack_spread"); p.stackVary = g ("stack_vary"); p.stackLevel = g ("stack_level"); p.stackTone = g ("stack_tone");
    p.stackCenter = g ("stack_center");
    p.width = g ("width"); p.monoFreq = g ("mono_freq"); p.mix = g ("mix"); p.outGain = g ("out_gain");
}

bool VoxStackProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    if (in != AudioChannelSet::mono() && in != AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

//==============================================================================
void VoxStackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = jmax (512, samplesPerBlock);

    work.setSize (2, maxBlock);
    scMono.assign ((size_t) maxBlock, 0.0f);

    oversampler = std::make_unique<dsp::Oversampling<float>> (2, 1,
                      dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampler->initProcessing ((size_t) maxBlock);
    latency = (int) std::round (oversampler->getLatencyInSamples());
    setLatencySamples (latency);

    for (auto* arr : { &hpfA, &hpfB, &lpf, &eqLow, &eqPocket, &eqAir, &monoHP })
        for (auto& b : *arr) b.reset();

    gate.prepare (sr);
    deess.prepare (sr);
    leveler.prepare (sr);
    glue.prepare (sr);
    ducker.prepare (sr);
    stacker.prepare (sr);
    for (auto& d : satDc) d.prepare (sr);
    for (auto& d : dryDelay) d.prepare (latency);

    for (auto* s : { &sIn, &sOut, &sMix, &sStack, &sWidth, &sLevMakeup, &sGlueMakeup })
        s->reset (sr, 0.03);

    sIn.setCurrentAndTargetValue (vox::dbToGain (p.inGain->load()));
    sOut.setCurrentAndTargetValue (vox::dbToGain (p.outGain->load()));
    sMix.setCurrentAndTargetValue (p.mix->load() * 0.01f);
    sStack.setCurrentAndTargetValue (vox::dbToGain (p.stackLevel->load()));
    sWidth.setCurrentAndTargetValue (p.width->load() * 0.01f);
    sLevMakeup.setCurrentAndTargetValue (vox::dbToGain (p.levGain->load()));
    sGlueMakeup.setCurrentAndTargetValue (vox::dbToGain (p.glueGain->load()));

    updateParams();
}

void VoxStackProcessor::updateParams()
{
    const double q24a = 0.5412, q24b = 1.3066; // 4th order Butterworth sections
    const bool steep = p.hpfSlope->load() > 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        hpfA[(size_t) c].set (vox::Biquad::HP, sr, p.hpfFreq->load(), steep ? q24a : 0.7071);
        hpfB[(size_t) c].set (vox::Biquad::HP, sr, p.hpfFreq->load(), q24b);
        lpf[(size_t) c].set (vox::Biquad::LP, sr, p.lpfFreq->load(), 0.7071);
        eqLow[(size_t) c].set (vox::Biquad::LowShelf, sr, p.lowFreq->load(), 0.7071, p.lowGain->load());
        eqPocket[(size_t) c].set (vox::Biquad::Peak, sr, p.pocketFreq->load(), p.pocketQ->load(), p.pocketGain->load());
        eqAir[(size_t) c].set (vox::Biquad::HighShelf, sr, p.airFreq->load(), 0.7071, p.airGain->load());
        monoHP[(size_t) c].set (vox::Biquad::HP, sr, jmax (20.0f, p.monoFreq->load()), 0.7071);
    }

    gate.setParams (p.gateThr->load(), p.gateRange->load(), p.gateAtt->load(), p.gateHold->load(), p.gateRel->load());
    deess.setParams (p.dsFreq->load(), p.dsThr->load(), p.dsRange->load());
    leveler.setAmount (p.levAmount->load() * 0.01f);
    glue.setParams (p.glueThr->load(), p.glueRatio->load(), p.glueAtt->load(), p.glueRel->load(), p.glueKnee->load());
    ducker.setParams (p.duckThr->load(), p.duckDepth->load(), p.duckPocket->load(), p.duckFreq->load(),
                      p.duckAtt->load(), p.duckRel->load());
    stacker.setTone (p.stackTone->load());

    sIn.setTargetValue (vox::dbToGain (p.inGain->load()));
    sOut.setTargetValue (vox::dbToGain (p.outGain->load()));
    sMix.setTargetValue (p.mix->load() * 0.01f);
    sStack.setTargetValue (vox::dbToGain (p.stackLevel->load()));
    sWidth.setTargetValue (p.width->load() * 0.01f);
    sLevMakeup.setTargetValue (vox::dbToGain (p.levGain->load()));
    sGlueMakeup.setTargetValue (vox::dbToGain (p.glueGain->load()));
}

//==============================================================================
void VoxStackProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int total = buffer.getNumSamples();

    // meters are max-hold atomics; the editor reads them with exchange(0)
    for (int start = 0; start < total; start += maxBlock)
        processChunk (buffer, start, jmin (maxBlock, total - start));
}

void VoxStackProcessor::processChunk (AudioBuffer<float>& buffer, int start, int n)
{
    updateParams();

    // ---- sidechain (read before main, buffers may alias) ----
    bool scActive = false;
    if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0)
    {
        auto sc = getBusBuffer (buffer, true, 1);
        const int scCh = sc.getNumChannels();
        if (scCh > 0)
        {
            scActive = true;
            for (int i = 0; i < n; ++i)
            {
                float s = 0;
                for (int c = 0; c < scCh; ++c) s += sc.getSample (c, start + i);
                scMono[(size_t) i] = s / (float) scCh;
            }
        }
    }
    meters.scConnected = scActive;

    // ---- main input -> work ----
    {
        auto in = getBusBuffer (buffer, true, 0);
        const int inCh = in.getNumChannels();
        if (inCh == 0) { work.clear (0, n); }
        else
        {
            work.copyFrom (0, 0, in, 0, start, n);
            work.copyFrom (1, 0, in, inCh > 1 ? 1 : 0, start, n);
        }
    }

    float* L = work.getWritePointer (0);
    float* R = work.getWritePointer (1);

    // ---- flags ----
    const bool hpfOn = p.hpfOn->load() > 0.5f, steep = p.hpfSlope->load() > 0.5f, lpfOn = p.lpfOn->load() > 0.5f;
    const bool gateOn = p.gateOn->load() > 0.5f, dsOn = p.dsOn->load() > 0.5f, dsSplit = p.dsMode->load() < 0.5f;
    const bool dsListen = dsOn && p.dsListen->load() > 0.5f;
    const bool levOn = p.levOn->load() > 0.5f, glueOn = p.glueOn->load() > 0.5f, eqOn = p.eqOn->load() > 0.5f;
    const bool duckOn = p.duckOn->load() > 0.5f && scActive;
    const bool satOn = p.satOn->load() > 0.5f, tube = p.satMode->load() > 0.5f;
    const bool stackOn = p.stackOn->load() > 0.5f, center = p.stackCenter->load() > 0.5f;
    const bool monoOn = p.monoFreq->load() > 20.5f;

    float grGate = 0, grDs = 0, grLev = 0, grGlue = 0, grDuck = 0, scMax = -120.0f;
    float pkInL = 0, pkInR = 0, pkOutL = 0, pkOutR = 0;

    // ================= STAGE 1: per-sample dynamics & tone =================
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];
        pkInL = jmax (pkInL, std::abs (l)); pkInR = jmax (pkInR, std::abs (r));

        const float ig = sIn.getNextValue();
        l *= ig; r *= ig;

        if (hpfOn)
        {
            l = hpfA[0].process (l); r = hpfA[1].process (r);
            if (steep) { l = hpfB[0].process (l); r = hpfB[1].process (r); }
        }
        if (lpfOn) { l = lpf[0].process (l); r = lpf[1].process (r); }

        // Gate (linked)
        if (gateOn)
        {
            const float gg = gate.process (0.5f * (l + r));
            l *= gg; r *= gg;
            grGate = jmax (grGate, -vox::gainToDb (gg));
        }

        // De-esser
        if (dsOn)
        {
            const float g = deess.detect (0.5f * (l + r));
            grDs = jmax (grDs, deess.lastGr);
            if (dsSplit || dsListen)
            {
                const float lowL = deess.low (0, l), lowR = deess.low (1, r);
                const float hiL = l - lowL, hiR = r - lowR;
                if (dsListen) { l = hiL; r = hiR; }
                else          { l = lowL + hiL * g; r = lowR + hiR * g; }
            }
            else { l *= g; r *= g; }
        }

        // Leveler (opto)
        if (levOn)
        {
            const float g = leveler.process (0.5f * (l + r));
            const float mk = sLevMakeup.getNextValue();
            l *= g * mk; r *= g * mk;
            grLev = jmax (grLev, leveler.grDb);
        }
        else sLevMakeup.skip (1);

        // Glue (VCA)
        if (glueOn)
        {
            const float g = glue.process (jmax (std::abs (l), std::abs (r)));
            const float mk = sGlueMakeup.getNextValue();
            l *= g * mk; r *= g * mk;
            grGlue = jmax (grGlue, glue.grDb);
        }
        else sGlueMakeup.skip (1);

        // Tone EQ
        if (eqOn)
        {
            l = eqAir[0].process (eqPocket[0].process (eqLow[0].process (l)));
            r = eqAir[1].process (eqPocket[1].process (eqLow[1].process (r)));
        }

        // Lead duck
        if (duckOn)
        {
            const float g = ducker.process (scMono[(size_t) i]);
            l = ducker.bellProcess (0, l) * g;
            r = ducker.bellProcess (1, r) * g;
            grDuck = jmax (grDuck, ducker.grB + ducker.grP * 0.5f);
            scMax = jmax (scMax, ducker.lastScDb);
        }
        else if (scActive)
        {
            ducker.process (scMono[(size_t) i]);   // keep meter alive
            scMax = jmax (scMax, ducker.lastScDb);
        }

        L[i] = l; R[i] = r;
    }

    // ================= STAGE 2: oversampled saturation (always run for constant latency) =================
    {
        dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 2, (size_t) n);
        auto up = oversampler->processSamplesUp (block);

        if (satOn)
        {
            const float k = vox::dbToGain (p.satDrive->load());
            const float invK = 1.0f / k;
            const float mix = p.satMix->load() * 0.01f;
            const size_t un = up.getNumSamples();
            for (size_t c = 0; c < 2; ++c)
            {
                float* d = up.getChannelPointer (c);
                for (size_t i = 0; i < un; ++i)
                {
                    const float x = d[i];
                    const float u = k * x;
                    float y;
                    if (tube) y = u >= 0.0f ? std::tanh (u) : std::tanh (0.72f * u) / 0.72f;
                    else      y = std::tanh (u + 0.08f * u * u * u / (1.0f + std::abs (u * u * u))) ;
                    y *= invK;
                    d[i] = x + mix * (y - x);
                }
            }
        }
        oversampler->processSamplesDown (block);

        if (satOn && tube)
            for (int i = 0; i < n; ++i) { L[i] = satDc[0].process (L[i]); R[i] = satDc[1].process (R[i]); }
    }

    // ================= STAGE 3: stacker, width, mix, output =================
    auto in = getBusBuffer (buffer, true, 0);
    const int inCh = in.getNumChannels();
    const int voices = jlimit (1, 4, (int) std::round (p.stackVoices->load()));
    const float detune = p.stackDetune->load(), dly = p.stackDelay->load();
    const float spread = p.stackSpread->load() * 0.01f, vary = p.stackVary->load() * 0.01f;
    const float voiceNorm = std::sqrt (2.0f / (float) voices);

    double sLR = 0, sLL = 0, sRR = 0;

    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];

        const float stackGain = sStack.getNextValue();
        if (stackOn)
        {
            float vl = 0, vr = 0;
            stacker.process (0.5f * (l + r), vl, vr, voices, detune, dly, spread, vary, stackGain * voiceNorm);
            if (center) { l += vl; r += vr; }
            else        { l = vl;  r = vr; }
        }

        // width + mono low
        const float wv = sWidth.getNextValue();
        const float m = 0.5f * (l + r);
        float s = 0.5f * (l - r) * wv;
        if (monoOn) s = monoHP[1].process (monoHP[0].process (s));
        l = m + s; r = m - s;

        // dry (latency aligned) – the dry buffer was overwritten, read from host input copy
        const float dl = inCh > 0 ? in.getSample (0, start + i) : 0.0f;
        const float dr = inCh > 1 ? in.getSample (1, start + i) : dl;
        const float dL = dryDelay[0].process (dl), dR = dryDelay[1].process (dr);

        const float mx = sMix.getNextValue();
        const float og = sOut.getNextValue();
        l = (dL + mx * (l - dL)) * og;
        r = (dR + mx * (r - dR)) * og;

        L[i] = l; R[i] = r;
        pkOutL = jmax (pkOutL, std::abs (l)); pkOutR = jmax (pkOutR, std::abs (r));
        sLR += (double) l * r; sLL += (double) l * l; sRR += (double) r * r;
    }

    // ---- work -> output ----
    auto out = getBusBuffer (buffer, false, 0);
    for (int c = 0; c < out.getNumChannels(); ++c)
        out.copyFrom (c, start, work, jmin (c, 1), 0, n);

    // ---- meters (max-hold, GUI decays) ----
    auto maxStore = [] (std::atomic<float>& a, float v) { if (v > a.load()) a.store (v); };
    maxStore (meters.inL, pkInL);  maxStore (meters.inR, pkInR);
    maxStore (meters.outL, pkOutL); maxStore (meters.outR, pkOutR);
    maxStore (meters.grGate, grGate); maxStore (meters.grDeess, grDs);
    maxStore (meters.grLevel, grLev); maxStore (meters.grGlue, grGlue); maxStore (meters.grDuck, grDuck);
    meters.scDb = scMax;
    if (sLL > 1e-10 && sRR > 1e-10)
        meters.corr = (float) (sLR / std::sqrt (sLL * sRR));
}

//==============================================================================
int VoxStackProcessor::getNumPrograms() { return (int) voxpresets::all().size(); }

const String VoxStackProcessor::getProgramName (int index)
{
    const auto& ps = voxpresets::all();
    return isPositiveAndBelow (index, (int) ps.size()) ? String (ps[(size_t) index].name) : String();
}

void VoxStackProcessor::setCurrentProgram (int index)
{
    const auto& ps = voxpresets::all();
    if (! isPositiveAndBelow (index, (int) ps.size()))
        return;
    currentProgram = index;

    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& kv : ps[(size_t) index].values)
        if (auto* rp = apvts.getParameter (kv.first))
            rp->setValueNotifyingHost (rp->convertTo0to1 (kv.second));
}

void VoxStackProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VoxStackProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            currentProgram = vt.getProperty ("program", 0);
            apvts.replaceState (vt);
        }
}

AudioProcessorEditor* VoxStackProcessor::createEditor() { return new VoxStackEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoxStackProcessor(); }
