#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
static NormalisableRange<float> logRange (float lo, float hi, float step = 0.0f)
{
    NormalisableRange<float> r (lo, hi,
        [] (float a, float b, float v) { return a * std::pow (b / a, v); },
        [] (float a, float b, float x) { return std::log (x / a) / std::log (b / a); });
    if (step > 0) r.interval = step;
    return r;
}

static String hzText (float v, int)
{
    if (v >= 1000.0f) return String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
    return String ((int) std::round (v)) + " Hz";
}

AudioProcessorValueTreeState::ParameterLayout TimelessProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto dB = AudioParameterFloatAttributes().withLabel ("dB");
    const auto pc = AudioParameterFloatAttributes().withLabel ("%");
    StringArray machines; for (int m = 0; m < tl::numMachines; ++m) machines.add (tl::machine (m).name);
    StringArray notes; for (int i = 0; i < tl::numNotes(); ++i) notes.add (tl::noteName (i));

    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "power", 1 }, "Power", true));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "machine", 1 }, "Machine", machines, 0));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "time", 1 }, "Time", logRange (1.0f, 2000.0f, 0.1f), 375.0f,
                                                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 100 ? 1 : 0) + " ms"; })));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "sync", 1 }, "Sync", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "note", 1 }, "Note", notes, 8));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "feedback", 1 }, "Feedback", NormalisableRange<float> (0.0f, 120.0f, 0.1f), 40.0f, pc));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "lowCut", 1 }, "Low Cut", logRange (20.0f, 1000.0f), 20.0f,
                                                   AudioParameterFloatAttributes().withStringFromValueFunction (hzText)));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "highCut", 1 }, "High Cut", logRange (1000.0f, 20000.0f), 20000.0f,
                                                   AudioParameterFloatAttributes().withStringFromValueFunction (hzText)));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "mod", 1 }, "Mod", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pc));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "rate", 1 }, "Rate", logRange (0.05f, 10.0f), 1.0f,
                                                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 1 ? 2 : 1) + " Hz"; })));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "age", 1 }, "Age", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, pc));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "duck", 1 }, "Duck", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pc));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "drive", 1 }, "Drive", NormalisableRange<float> (-12.0f, 24.0f, 0.01f), 0.0f, dB));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, pc));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stereo", 1 }, "Stereo Mode", StringArray { "Mono", "Stereo", "Ping-Pong", "Wide" }, 1));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "h1", 1 }, "Head 1", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "h2", 1 }, "Head 2", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "h3", 1 }, "Head 3", true));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "h4", 1 }, "Head 4", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "freeze", 1 }, "Freeze", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "trails", 1 }, "Trails", true));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "killDry", 1 }, "Kill Dry", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "invert", 1 }, "Feedback Invert", false));
    // ajoutés en 1.1.0, en fin de liste (les assignations MIDI et les automations existantes ne bougent pas)
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "spring", 1 }, "Spring", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pc));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "diffuse", 1 }, "Diffuse", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pc));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "oversampling", 1 }, "Oversampling", StringArray { "Off", "2X", "4X" }, 1));
    return l;
}

//==============================================================================
TimelessProcessor::TimelessProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TIMELESS", createLayout())
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    prm = { g ("power"), g ("machine"), g ("time"), g ("sync"), g ("note"), g ("feedback"), g ("lowCut"), g ("highCut"), g ("mod"), g ("rate"),
            g ("age"), g ("duck"), g ("drive"), g ("mix"), g ("stereo"), g ("h1"), g ("h2"), g ("h3"), g ("h4"), g ("freeze"), g ("trails"),
            g ("killDry"), g ("invert"), g ("spring"), g ("diffuse"), g ("oversampling") };
    for (auto& v : inPeak) v = 0.0f;
    for (auto& v : outPeak) v = 0.0f;
    for (int i = 0; i < 128; ++i) { ccMap[i] = -1; ccMin[i] = 127; ccMax[i] = 0; }
    for (int i = 0; i < kMaxParams; ++i) { pendingValue[i] = 0.0f; pendingSet[i] = false; }
    jassert (getParameters().size() <= kMaxParams);
    startTimerHz (60);
}

TimelessProcessor::~TimelessProcessor() { stopTimer(); }

bool TimelessProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
}

void TimelessProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    currentRate = sampleRate;
    maxBlock = jmax (64, samplesPerBlock);
    // moteur en x2 : filtres demi-bande à phase linéaire ; leur retard est retranché à la lecture des têtes,
    // donc l'écho tombe pile au temps réglé et le plugin n'ajoute aucune latence (le signal sec n'est pas retardé)
    // x2 et x4 préparés d'avance : changer de suréchantillonnage en cours de lecture n'alloue rien
    os2 = std::make_unique<dsp::Oversampling<float>> (2, 1, dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    os4 = std::make_unique<dsp::Oversampling<float>> (2, 2, dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    os2->initProcessing ((size_t) maxBlock); os4->initProcessing ((size_t) maxBlock);
    engine.prepare (sr * 4.0, maxBlock * 4);
    osMode = -1;
    applyOversampling (jlimit (0, 2, (int) prm.oversampling->load()));
    osFade = 1.0; osIn = 1.0; osOut = 1.0;
    spring.prepare (sr);
    springSm = prm.spring->load() * 0.01;
    wet.setSize (2, maxBlock);
    spr.setSize (4, maxBlock);
    for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0.0;
    driveSm = Decibels::decibelsToGain ((double) prm.drive->load());
    powerSm = prm.power->load() > 0.5f ? 1.0 : 0.0;
    timeSm = effectiveTimeMs();
    {
        const double m = prm.mix->load() * 0.01;
        mixDrySm = prm.killDry->load() > 0.5f ? 0.0 : jmin (1.0, 2.0 * (1.0 - m));
        mixWetSm = jmin (1.0, 2.0 * m);
    }
    histCount = 0;
    setLatencySamples (0);
}

void TimelessProcessor::applyOversampling (int mode)
{
    osMode = mode;
    const int f = mode == 2 ? 4 : mode == 1 ? 2 : 1;
    engine.setRate (sr * (double) f, f);
    // retard des filtres demi-bande retranché à la lecture des têtes : l'écho tombe pile au temps réglé, aucune latence
    if (mode == 1)      { os2->reset(); engine.setLatencyCompensation (2.0 * (double) os2->getLatencyInSamples()); }
    else if (mode == 2) { os4->reset(); engine.setLatencyCompensation (4.0 * (double) os4->getLatencyInSamples()); }
    else                engine.setLatencyCompensation (0.0);
    osFade = 0.0;
    osIn = 0.0;
}

double TimelessProcessor::effectiveTimeMs() const
{
    if (prm.sync->load() > 0.5f)
    {
        const double bpm = jlimit (20.0, 400.0, hostBpm.load());
        return jlimit (1.0, 2000.0, 60000.0 / bpm * tl::noteBeats ((int) prm.note->load()));
    }
    return (double) prm.time->load();
}

int TimelessProcessor::pullHistory (HistPoint* dst, int maxN)
{
    int s1, n1, s2, n2;
    histFifo.prepareToRead (jmin (maxN, histFifo.getNumReady()), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) dst[i] = histData[(size_t) (s1 + i)];
    for (int i = 0; i < n2; ++i) dst[n1 + i] = histData[(size_t) (s2 + i)];
    histFifo.finishedRead (n1 + n2);
    return n1 + n2;
}

//==============================================================================
void TimelessProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numIn = jmin (2, getTotalNumInputChannels()), numOut = jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    for (int c = numOut; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || numOut == 0) return;
    if (n > maxBlock)                                           // bloc plus grand qu'annoncé : découpé, jamais d'allocation
    {
        for (int s0 = 0; s0 < n; s0 += maxBlock)
        {
            AudioBuffer<float> part (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), s0, jmin (maxBlock, n - s0));
            processBlock (part, midi);
        }
        return;
    }

    //-------------------------------------------------------------- MIDI : Learn + CC appris (file vers le thread de messages)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        const int lp = learnParam.load();
        if (lp >= 0)
        {
            for (auto& x : ccMap) if (x.load() == lp) x = -1;
            ccMap[cc] = lp; learnParam = -1; lastLearnedCc = cc;
            ccMin[cc] = v; ccMax[cc] = v;
        }
        const int pi = ccMap[cc].load();
        if (pi < 0 || pi >= kMaxParams) continue;
        if (v < ccMin[cc].load()) ccMin[cc] = v;
        if (v > ccMax[cc].load()) ccMax[cc] = v;
        const int lo = ccMin[cc].load(), hi = ccMax[cc].load();
        float x = (float) v / 127.0f;
        if (hi - lo >= 64) x = jlimit (0.0f, 1.0f, ((float) (v - lo) - 1.0f) / jmax (1.0f, (float) (hi - lo) - 2.0f));
        pendingValue[pi] = x;
        pendingSet[pi] = true;
        midiActivity.fetch_add (1);
    }
    midi.clear();

    //-------------------------------------------------------------- tempo de l'hôte
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) { hostBpm = *bpm; hostHasBpm = true; }

    //-------------------------------------------------------------- réglages du bloc
    const bool on = prm.power->load() > 0.5f, trails = prm.trails->load() > 0.5f;
    const double powerT = on ? 1.0 : 0.0;
    const double tT = effectiveTimeMs();
    // pédale d'expression / automation du temps : rampe douce (le moteur glisse ou fond lui-même)
    timeSm += (tT - timeSm) * jmin (1.0, (double) n / (0.03 * sr));
    if (std::abs (tT - timeSm) < 0.05) timeSm = tT;

    tl::Params p;
    p.machine = jlimit (0, tl::numMachines - 1, (int) prm.machine->load());
    p.timeMs = timeSm;
    p.feedback = prm.feedback->load() * 0.01;
    p.lowCut = prm.lowCut->load();
    p.highCut = prm.highCut->load();
    p.mod = prm.mod->load() / 50.0;
    p.rateHz = prm.rate->load();
    p.age = prm.age->load() * 0.01;
    p.drive = 1.0;                                   // le gain d'entrée est appliqué ici (lissé)
    p.stereo = (int) prm.stereo->load();
    p.heads[0] = prm.h1->load() > 0.5f; p.heads[1] = prm.h2->load() > 0.5f; p.heads[2] = prm.h3->load() > 0.5f; p.heads[3] = prm.h4->load() > 0.5f;
    p.freeze = prm.freeze->load() > 0.5f;
    p.invert = prm.invert->load() > 0.5f;
    p.diffuse = prm.diffuse->load() * 0.01;
    {
        // changement de suréchantillonnage : l'écho s'efface (20 ms), la mémoire repart à neuf au nouveau taux, puis l'écho revient (40 ms)
        const int want = jlimit (0, 2, (int) prm.oversampling->load());
        if (want != osMode && osOut <= 0.0) { applyOversampling (want); osOut = 1.0; }
    }
    // éteint : avec TRAILS, les répétitions continuent mais plus rien n'entre dans la machine
    p.inputGate = on ? 1.0 : (trails ? 0.0 : 1.0);
    engine.setDuck (prm.duck->load() * 0.01);

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numIn > 1 ? buffer.getReadPointer (1) : inL;
    float* wL = wet.getWritePointer (0); float* wR = wet.getWritePointer (1);

    // gain d'entrée (DRIVE) lissé, appliqué à une copie de l'entrée dans le tampon d'écho
    const double driveT = Decibels::decibelsToGain ((double) prm.drive->load());
    const double aSm = 1.0 - std::exp (-1.0 / (0.02 * sr));
    float inPk[2] = { 0, 0 };
    for (int i = 0; i < n; ++i)
    {
        driveSm += (driveT - driveSm) * aSm;
        inPk[0] = jmax (inPk[0], std::abs (inL[i])); inPk[1] = jmax (inPk[1], std::abs (inR[i]));
        wL[i] = (float) (inL[i] * driveSm); wR[i] = (float) (inR[i] * driveSm);
    }
    // juste après un changement de suréchantillonnage, ce qui entre dans la mémoire vide arrive en fondu (15 ms) :
    // le premier écho ne démarre pas net au milieu de l'onde
    if (osIn < 1.0)
    {
        const double st = 1.0 / (0.015 * sr);
        for (int i = 0; i < n; ++i) { osIn = jmin (1.0, osIn + st); wL[i] *= (float) osIn; wR[i] *= (float) osIn; }
    }
    if (osMode == 0) engine.process (wL, wR, wL, wR, n, p);
    else
    {
        auto& ovs = osMode == 2 ? *os4 : *os2;
        float* chans[2] = { wL, wR };
        dsp::AudioBlock<float> blk (chans, 2, (size_t) n);
        auto up = ovs.processSamplesUp (blk);
        float* uL = up.getChannelPointer (0); float* uR = up.getChannelPointer (1);
        engine.process (uL, uR, uL, uR, (int) up.getNumSamples(), p);
        ovs.processSamplesDown (blk);
    }
    // anti-continu de l'écho (5 Hz)
    {
        const double dcR = 1.0 - 2.0 * tl::kPi * 5.0 / sr;
        for (int c = 0; c < 2; ++c)
        {
            float* w = c == 0 ? wL : wR;
            for (int i = 0; i < n; ++i) { const double y = w[i] - dcX[c] + dcR * dcY[c]; dcX[c] = w[i]; dcY[c] = y; w[i] = (float) y; }
        }
    }
    if (jlimit (0, 2, (int) prm.oversampling->load()) != osMode)
    {
        const double st = 1.0 / (0.02 * sr);
        for (int i = 0; i < n; ++i) { osOut = jmax (0.0, osOut - st); wL[i] *= (float) osOut; wR[i] *= (float) osOut; }
    }
    // après un changement de suréchantillonnage : l'écho revient en fondu (40 ms)
    if (osFade < 1.0)
    {
        const double st = 1.0 / (0.04 * sr);
        for (int i = 0; i < n; ++i) { osFade = jmin (1.0, osFade + st); wL[i] *= (float) osFade; wR[i] *= (float) osFade; }
    }
    // ressort : nourri par l'entrée (après DRIVE) et par l'écho, comme une cuve à ressorts placée derrière la bande
    {
        const double sT = prm.spring->load() * 0.01;
        if (sT > 1.0e-4 || springSm > 1.0e-4)
        {
            float* sL = spr.getWritePointer (0); float* sR = spr.getWritePointer (1);
            float* rL = spr.getWritePointer (2); float* rR = spr.getWritePointer (3);
            for (int i = 0; i < n; ++i) { sL[i] = (float) (inL[i] * driveSm * p.inputGate * 0.7 + wL[i]); sR[i] = (float) (inR[i] * driveSm * p.inputGate * 0.7 + wR[i]); }
            spring.process (sL, sR, rL, rR, n, 0.78);
            for (int i = 0; i < n; ++i)
            {
                springSm += (sT - springSm) * aSm;
                const float g = (float) (2.2 * springSm * springSm);     // course progressive
                wL[i] += g * rL[i]; wR[i] += g * rR[i];
            }
        }
        else if (springSm != 0.0) { springSm = 0.0; spring.reset(); }
    }

    //-------------------------------------------------------------- mélange : sec à l'unité jusqu'à 50 %, puis l'écho passe devant
    const double m = prm.mix->load() * 0.01;
    const bool kill = prm.killDry->load() > 0.5f;
    const double dryT = kill ? 0.0 : jmin (1.0, 2.0 * (1.0 - m)), wetT = jmin (1.0, 2.0 * m);
    float* oL = buffer.getWritePointer (0);
    float* oR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;
    float outPk[2] = { 0, 0 }, wPk = 0;
    const int hop = jmax (1, (int) std::lround (sr / kHistRate));
    for (int i = 0; i < n; ++i)
    {
        mixDrySm += (dryT - mixDrySm) * aSm;
        mixWetSm += (wetT - mixWetSm) * aSm;
        powerSm += (powerT - powerSm) * aSm;
        const double dl = inL[i], dr = inR[i];
        // éteint : sortie = entrée (+ traînées d'écho si TRAILS)
        const double wetGain = mixWetSm * (trails ? 1.0 : powerSm);
        const double dryGain = 1.0 + powerSm * (mixDrySm - 1.0);
        const double yl = dl * dryGain + wL[i] * wetGain;
        const double yr = dr * dryGain + wR[i] * wetGain;
        oL[i] = (float) yl;
        if (oR != nullptr) oR[i] = (float) yr;
        else oL[i] = (float) (0.5 * (yl + yr));
        outPk[0] = jmax (outPk[0], (float) std::abs (yl)); outPk[1] = jmax (outPk[1], (float) std::abs (yr));
        wPk = jmax (wPk, std::abs (wL[i]), std::abs (wR[i]));
        histIn = jmax (histIn, (float) jmax (std::abs (dl), std::abs (dr)));
        histWet = jmax (histWet, std::abs (wL[i]), std::abs (wR[i]));
        if (++histCount >= hop)
        {
            int s1, n1, s2, n2;
            histFifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) histData[(size_t) s1] = { (float) tl::gainToDb (histIn), (float) tl::gainToDb (histWet), (float) engine.modView };
            histFifo.finishedWrite (n1);
            histCount = 0; histIn = histWet = 0.0f;
        }
    }

    //-------------------------------------------------------------- vers l'interface
    auto maxAtomic = [] (std::atomic<float>& a, float v) { float o = a.load(); while (v > o && ! a.compare_exchange_weak (o, v)) {} };
    maxAtomic (inPeak[0], inPk[0]); maxAtomic (inPeak[1], numIn > 1 ? inPk[1] : inPk[0]);
    maxAtomic (outPeak[0], outPk[0]); maxAtomic (outPeak[1], outPk[1]);
    maxAtomic (wetPeak, wPk);
    duckGr = (float) engine.duckGrDb();
    modNow = (float) engine.modView;
}

//==============================================================================
void TimelessProcessor::timerCallback()
{
    auto& params = getParameters();
    for (int i = 0; i < params.size() && i < kMaxParams; ++i)
        if (pendingSet[i].exchange (false))
        {
            auto* p = params[i];
            p->beginChangeGesture();
            p->setValueNotifyingHost (pendingValue[i].load());
            p->endChangeGesture();
        }
}

void TimelessProcessor::setParam (const char* id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

int TimelessProcessor::paramIndexOf (const String& id) const
{
    auto& params = getParameters();
    for (int i = 0; i < params.size(); ++i)
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (params[i]))
            if (wp->paramID == id) return i;
    return -1;
}

int TimelessProcessor::ccForParam (int pi) const
{
    for (int c = 0; c < 128; ++c) if (ccMap[c].load() == pi) return c;
    return -1;
}

void TimelessProcessor::clearMidiFor (int pi)
{
    for (auto& x : ccMap) if (x.load() == pi) x = -1;
    if (learnParam.load() == pi) learnParam = -1;
}

//==============================================================================
const std::vector<TimelessProcessor::FactoryPreset>& TimelessProcessor::factoryPresets()
{
    using namespace tl;
    static const std::vector<FactoryPreset> p = {
        { "Default", {} },
        { "Space Tape - Dub Echo", { { "machine", mSpace }, { "h1", 0 }, { "h2", 1 }, { "h3", 1 }, { "time", 480 }, { "feedback", 72 }, { "mix", 45 },
                                     { "lowCut", 120 }, { "highCut", 6000 }, { "age", 40 }, { "mod", 60 }, { "spring", 25 } } },
        { "Space Tape - Rhythm 1+2+3", { { "machine", mSpace }, { "h1", 1 }, { "h2", 1 }, { "h3", 1 }, { "sync", 1 }, { "note", 8 }, { "feedback", 35 }, { "mix", 35 } } },
        { "Space Tape - Runaway", { { "machine", mSpace }, { "time", 420 }, { "feedback", 108 }, { "mix", 50 }, { "age", 55 }, { "mod", 70 } } },
        { "Plex - Slapback", { { "machine", mPlex }, { "time", 110 }, { "feedback", 10 }, { "mix", 40 }, { "drive", 3 } } },
        { "Plex - Lead Sparkle", { { "machine", mPlex }, { "time", 420 }, { "feedback", 38 }, { "mix", 30 }, { "drive", 4 } } },
        { "Drum Echo - Four Heads", { { "machine", mDrum }, { "h1", 0 }, { "h2", 0 }, { "h3", 1 }, { "h4", 1 }, { "sync", 1 }, { "note", 8 }, { "feedback", 45 }, { "mix", 40 } } },
        { "Drum Echo - Swell", { { "machine", mDrum }, { "h1", 1 }, { "h2", 1 }, { "h3", 1 }, { "h4", 1 }, { "time", 300 }, { "feedback", 70 }, { "mix", 45 }, { "mod", 70 }, { "diffuse", 30 } } },
        { "Memory Lane - Chorus Echo", { { "machine", mMemory }, { "time", 420 }, { "feedback", 45 }, { "mod", 100 }, { "rate", 0.8f }, { "mix", 40 } } },
        { "Memory Lane - Vibrato Haze", { { "machine", mMemory }, { "time", 60 }, { "feedback", 20 }, { "mod", 100 }, { "rate", 5.5f }, { "mix", 50 } } },
        { "Bucket 300 - Warm Slap", { { "machine", mBucket }, { "time", 120 }, { "feedback", 15 }, { "mix", 40 } } },
        { "Green Copy - Mod Lead", { { "machine", mCarbon }, { "time", 450 }, { "feedback", 40 }, { "mod", 70 }, { "rate", 1.2f }, { "mix", 32 } } },
        { "Compact Digital - 80s Lead", { { "machine", mCompact }, { "time", 330 }, { "feedback", 35 }, { "mix", 30 }, { "mod", 0 } } },
        { "Dynamic Digital - Ducked Lead", { { "machine", mDynamic }, { "sync", 1 }, { "note", 9 }, { "feedback", 40 }, { "duck", 60 }, { "mix", 40 }, { "stereo", 3 } } },
        { "Rack 42 - Vocal Slap", { { "machine", mRack42 }, { "time", 95 }, { "feedback", 0 }, { "mix", 30 }, { "lowCut", 150 }, { "highCut", 9000 }, { "mod", 20 } } },
        { "British Digital - Vocal Throw", { { "machine", mBritish }, { "sync", 1 }, { "note", 6 }, { "feedback", 30 }, { "duck", 35 }, { "lowCut", 200 }, { "highCut", 7000 }, { "mix", 30 } } },
        { "Eighties Rack - Wet / Dry / Wet", { { "machine", mEighties }, { "stereo", 3 }, { "time", 420 }, { "feedback", 30 }, { "mod", 40 }, { "mix", 40 } } },
        { "Ultra Mod - Stereo Wash", { { "machine", mUltra }, { "time", 380 }, { "feedback", 45 }, { "mod", 70 }, { "rate", 0.45f }, { "mix", 35 } } },
        { "Ping-Pong Eighths", { { "machine", mDynamic }, { "stereo", 2 }, { "sync", 1 }, { "note", 5 }, { "feedback", 50 }, { "mix", 35 } } },
        { "Metal Lead 7-String (Ducked)", { { "machine", mDynamic }, { "sync", 1 }, { "note", 9 }, { "feedback", 35 }, { "duck", 70 }, { "lowCut", 250 },
                                            { "highCut", 6000 }, { "mix", 35 }, { "stereo", 3 } } },
        // ajoutés en 1.1.0 (en fin de liste : les numéros des presets existants ne bougent pas)
        { "Space Tape - Echo + Spring", { { "machine", mSpace }, { "h1", 0 }, { "h2", 0 }, { "h3", 1 }, { "time", 360 }, { "feedback", 45 }, { "mix", 40 }, { "spring", 45 }, { "age", 30 } } },
        { "Ultra Mod - Diffused Ambience", { { "machine", mUltra }, { "stereo", 3 }, { "time", 520 }, { "feedback", 62 }, { "mod", 60 }, { "rate", 0.35f }, { "diffuse", 75 }, { "lowCut", 150 }, { "mix", 40 } } },
        { "Rack 42 - Diffused Vocal", { { "machine", mRack42 }, { "sync", 1 }, { "note", 5 }, { "feedback", 28 }, { "diffuse", 45 }, { "lowCut", 200 }, { "highCut", 8000 }, { "duck", 30 }, { "mix", 28 } } },
    };
    return p;
}

int TimelessProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String TimelessProcessor::getProgramName (int i) { return isPositiveAndBelow (i, (int) factoryPresets().size()) ? String (factoryPresets()[(size_t) i].name) : String(); }
void TimelessProcessor::setCurrentProgram (int i) { if (isPositiveAndBelow (i, getNumPrograms())) loadFactoryPreset (i); }

// les presets ne touchent ni à Power, ni à FREEZE, ni à TRAILS, ni au suréchantillonnage
static bool isPresetParam (const String& id) { return id != "power" && id != "freeze" && id != "trails" && id != "oversampling"; }

void TimelessProcessor::loadFactoryPreset (int index)
{
    const auto& fp = factoryPresets()[(size_t) jlimit (0, (int) factoryPresets().size() - 1, index)];
    // chaque réglage passe directement à sa valeur finale (valeur du preset, sinon défaut) : aucun état intermédiaire entendu
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<RangedAudioParameter*> (p))
            if (isPresetParam (wp->paramID))
            {
                float v = wp->getDefaultValue();
                for (const auto& kv : fp.values)
                    if (wp->paramID == kv.first) v = wp->convertTo0to1 (kv.second);
                if (std::abs (wp->getValue() - v) > 1.0e-7f) wp->setValueNotifyingHost (v);
            }
    currentPreset = index;
    presetName = fp.name;
    presetDirty = false;
}

ValueTree TimelessProcessor::savePresetTree() const
{
    ValueTree t ("TIMELESSPRESET");
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (p))
            if (isPresetParam (wp->paramID))
                t.setProperty (wp->paramID, p->getValue(), nullptr);
    return t;
}

void TimelessProcessor::loadPresetTree (const ValueTree& t, const String& name)
{
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (p))
            if (isPresetParam (wp->paramID) && t.hasProperty (wp->paramID))
                p->setValueNotifyingHost ((float) t[wp->paramID]);
    presetName = name;
    currentPreset = -1;
    presetDirty = false;
}

//==============================================================================
void TimelessProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("uiSize", uiSizeIdx.load(), nullptr);
    state.setProperty ("glow", glowIdx.load(), nullptr);
    state.setProperty ("preset", currentPreset.load(), nullptr);
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("presetDirty", presetDirty.load(), nullptr);
    String map;
    for (int c = 0; c < 128; ++c)
        if (ccMap[c].load() >= 0)
            if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (getParameters()[ccMap[c].load()]))
                map << c << "=" << wp->paramID << ";";
    state.setProperty ("midiMap", map, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void TimelessProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto t = ValueTree::fromXml (*xml);
        if (! t.isValid()) return;
        apvts.replaceState (t);
        uiSizeIdx    = (int) t.getProperty ("uiSize", -1);
        uiSizeIdx = -1;   // NINEHANDS_SIZE_SESSION : la fenetre rouvre a la taille par defaut du plugin (taille de l'instance gardee pendant la session seulement)
        glowIdx      = (int) t.getProperty ("glow", 2);
        currentPreset = (int) t.getProperty ("preset", 0);
        presetName   = t.getProperty ("presetName", "Default").toString();
        presetDirty  = (bool) t.getProperty ("presetDirty", false);
        for (auto& x : ccMap) x = -1;
        for (auto& e : StringArray::fromTokens (t.getProperty ("midiMap").toString(), ";", ""))
        {
            const int c = e.upToFirstOccurrenceOf ("=", false, false).getIntValue();
            const int pi = paramIndexOf (e.fromFirstOccurrenceOf ("=", false, false));
            if (isPositiveAndBelow (c, 128) && pi >= 0) ccMap[c] = pi;
        }
    }
}

AudioProcessorEditor* TimelessProcessor::createEditor() { return new TimelessEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TimelessProcessor(); }
