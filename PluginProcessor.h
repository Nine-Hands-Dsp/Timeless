#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DelayDsp.h"
#include "NineHandsSize.h"

//==============================================================================
//  Timeless (NINE HANDS | DSP) : les delays légendaires réunis dans un rack
//==============================================================================
class TimelessProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TimelessProcessor();
    ~TimelessProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentPreset.load()); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //------------------------------------------------------------------ paramètres
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    struct P
    {
        std::atomic<float> *power, *machine, *time, *sync, *note, *feedback, *lowCut, *highCut, *mod, *rate, *age, *duck,
                           *drive, *mix, *stereo, *h1, *h2, *h3, *h4, *freeze, *trails, *killDry, *invert,
                           *spring, *diffuse, *oversampling;
    } prm {};
    float paramValue (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float realValue);         // thread de messages uniquement

    // temps effectif (ms) : synchro au tempo ou réglage libre
    double effectiveTimeMs() const;
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> hostHasBpm { false };

    //------------------------------------------------------------------ mesures (thread audio -> interface, sans verrou)
    std::atomic<float> inPeak[2], outPeak[2], wetPeak { 0.0f };
    std::atomic<float> duckGr { 0.0f }, modNow { 0.0f };
    std::atomic<double> currentRate { 48000.0 };
    struct HistPoint { float inDb, wetDb, mod; };
    static constexpr int kHistRate = 100;
    static constexpr int kFifo = 2048;
    juce::AbstractFifo histFifo { kFifo };
    std::array<HistPoint, kFifo> histData {};
    int pullHistory (HistPoint* dst, int maxN);

    //------------------------------------------------------------------ réglages de l'interface (enregistrés avec le projet)
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet
    std::atomic<int> glowIdx { 2 };          // 25 / 50 / 75 / 100 %
    std::atomic<int> currentPreset { 0 };
    std::atomic<bool> presetDirty { false };
    std::atomic<int> presetSerial { 0 };     // +1 à chaque preset chargé : son nom tout de suite, ni ligne d'état ni étoile
    juce::String presetName { "Default" };

    //------------------------------------------------------------------ presets
    struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<FactoryPreset>& factoryPresets();
    void loadFactoryPreset (int index);
    juce::ValueTree savePresetTree() const;
    void loadPresetTree (const juce::ValueTree& t, const juce::String& name);

    //------------------------------------------------------------------ MIDI Learn (aucun CC par défaut)
    static constexpr int kMaxParams = 64;
    std::atomic<int> learnParam { -1 };
    std::atomic<int> ccMap[128];
    std::atomic<int> lastLearnedCc { -1 };
    int  paramIndexOf (const juce::String& id) const;
    int  ccForParam (int paramIndex) const;
    void clearMidiFor (int paramIndex);
    std::atomic<int> midiActivity { 0 };

private:
    void timerCallback() override;          // file MIDI -> setValueNotifyingHost (thread de messages)
    std::atomic<float> pendingValue[kMaxParams];
    std::atomic<bool>  pendingSet[kMaxParams];
    std::atomic<int>   ccMin[128], ccMax[128];

    tl::Engine engine;                       // suréchantillonné OFF / x2 / x4 (saturations sans repliement, interpolation exacte)
    std::unique_ptr<juce::dsp::Oversampling<float>> os2, os4;
    int osMode = -1;                         // 0 OFF, 1 x2, 2 x4 (mode réellement appliqué)
    double osFade = 1.0;                     // fondu d'entrée de l'écho après un changement de suréchantillonnage
    double osOut = 1.0;                      // fondu de sortie avant le changement
    double osIn = 1.0;                       // fondu de l'entrée de la mémoire après le changement
    tl::Spring spring;
    juce::AudioBuffer<float> wet, spr;
    double springSm = 0.0;
    void applyOversampling (int mode);
    double dcX[2] {}, dcY[2] {};             // filtre anti-continu de l'écho (saturations asymétriques)
    double sr = 48000.0;
    int maxBlock = 512;
    double driveSm = 1.0, mixDrySm = 1.0, mixWetSm = 0.5, powerSm = 1.0, timeSm = 375.0;
    int histCount = 0;
    float histIn = 0, histWet = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelessProcessor)
};
