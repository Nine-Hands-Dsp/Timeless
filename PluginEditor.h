#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "NhMenu.h"
#include "WindowMinSize.h"
#include "NineHandsDefaultSize.h"
#include "NhRackKnob.h"

class TimelessEditor;

namespace TlUi
{
    using namespace juce;
    constexpr int kW = 960, kH = 540;            // taille par défaut, annoncée « 60 % »
    constexpr int kMaxW = 2400, kMaxH = 1350;    // 150 % (100 % = 1600 x 900)

    // thème Graphite (famille QMix / LMix), accent ambre (bande magnétique)
    namespace col
    {
        const Colour bg (0xff0c0f13), panelTop (0xff12161c), panelBottom (0xff0d1014), panelBorder (0xff1f2630), screen (0xff06080b),
                     screenBorder (0xff1f2630), grid (0xff141a21), label (0xff5d6675), text (0xffe9eef4), dim (0xff8d96a4),
                     accent (0xffffa040), accentHi (0xffffc078), chipOn (0xff2a1a09), face (0xff050608), pillBorder (0xff2a313b), segBg (0xff0a0d10),
                     segBorder (0xff2a313b), green (0xff3fbf9f), amber (0xffe8c45a), cool (0xff7fb2ff);
    }

    //------------------------------------------------------------------ potard (même construction que QMix / LMix)
    class Knob : public Component
    {
    public:
        Knob (TimelessEditor& e, String labelText);
        ~Knob() override;
        void attach (RangedAudioParameter* p, bool bipolar);
        void paint (Graphics&) override;
        void mouseDown (const MouseEvent&) override;
        void mouseDrag (const MouseEvent&) override;
        void mouseUp (const MouseEvent&) override;
        void mouseDoubleClick (const MouseEvent&) override;
        void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
        void tick();
        Point<float> centre() const;
        float ringRadius() const;
        String valueText() const;
        Rectangle<float> labelBox() const;
        float pillFont() const;
        float pillAlpha() const;
        void touchPill();
        nhrack::PillOverlay::Pill pill() const;
        float ringScale = 1.0f;
        Colour colour { col::accent };
        RangedAudioParameter* param = nullptr;
        String label;
        bool bipolar = false, enabledLook = true;
        float valueFont = 7.8f;
        std::function<String (float)> format;
        std::function<void()> extraMenu;
    private:
        TimelessEditor& ed;
        std::unique_ptr<ParameterAttachment> att;
        float norm = 0.0f, dragStart = 0.0f, shownAngle = 0.0f, prevAngle = 0.0f;
        Image face;
        int facePx = 0;
        double lastActive = -100.0;
        float lastNorm = -1.0f;
        bool dragging = false;
        float angleOf (float v) const;
    };

    //------------------------------------------------------------------ liste des machines
    class MachineList : public Component
    {
    public:
        explicit MachineList (TimelessEditor& e);
        void paint (Graphics&) override;
        void mouseDown (const MouseEvent&) override;
        void mouseMove (const MouseEvent&) override;
        void mouseExit (const MouseEvent&) override;
        Rectangle<float> rowRect (int m) const;
    private:
        TimelessEditor& ed;
        int hover = -1;
        float familyY (int f) const;
    };

    //------------------------------------------------------------------ écran : fiche de la machine, carte des échos, tonalité, mouvement
    class Screen : public Component
    {
    public:
        explicit Screen (TimelessEditor& e);
        void paint (Graphics&) override;
        void mouseDown (const MouseEvent&) override;
        void tick();
        void invalidate() { dirty = true; }
        Rectangle<float> headRect (int h) const;
        Rectangle<float> mapArea() const;
        Rectangle<float> toneArea() const;
        Rectangle<float> motionArea() const;
        int repeats = 0;
        float decayMs = 0.0f;
    private:
        TimelessEditor& ed;
        struct Tap { float ms, db, dark; int side; };
        std::vector<Tap> taps;
        float spanMs = 1000.0f;
        Path tonePaths[3];
        bool dirty = true;
        std::vector<TimelessProcessor::HistPoint> hist = std::vector<TimelessProcessor::HistPoint> (400, { -120.0f, -120.0f, 0.0f });
        std::vector<TimelessProcessor::HistPoint> tmp = std::vector<TimelessProcessor::HistPoint> ((size_t) TimelessProcessor::kFifo);
        int histPos = 0;
        void rebuild();
        void paintMap (Graphics&);
        void paintTone (Graphics&);
        void paintMotion (Graphics&);
    };

    //------------------------------------------------------------------ vumètres, temps, tap tempo
    class Meters : public Component
    {
    public:
        explicit Meters (TimelessEditor& e);
        void paint (Graphics&) override;
        void mouseDown (const MouseEvent&) override;
        void tick();
        Rectangle<float> tapRect() const;
        Rectangle<float> timeRect() const;
    private:
        TimelessEditor& ed;
        float lvIn[2] { -90, -90 }, lvOut[2] { -90, -90 }, lvWet = -90, hold[5] { -90, -90, -90, -90, -90 }; double holdT[5] {};
        std::vector<double> taps;
        float tapFlash = 0.0f, beat = 0.0f;
        double beatPhase = 0.0, lastT = 0.0;
    };
}

//==============================================================================
class TimelessEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TimelessEditor (TimelessProcessor&);
    ~TimelessEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    TimelessProcessor& proc;
    NhMenu::Fonts fonts;
    NhMenu::MenuLnf menuLnf;
    juce::Typeface::Ptr mono;
    juce::Font font (int weight, float h) const;   // 0 regular, 1 medium, 2 bold, 3 chiffres
    float sc() const { return (float) getWidth() / (float) TlUi::kW; }
    float glow() const { return 0.25f * (float) (juce::jlimit (0, 3, proc.glowIdx.load()) + 1); }

    void showStatus (const juce::String& s);
    void showMainMenu();
    void showParamMidiMenu (juce::RangedAudioParameter* p, const juce::String& title);
    void showMachineMenu();
    void showNoteMenu();
    void showStereoMenu();
    juce::PopupMenu::Options menuAt() const;
    void askRepaint (juce::Rectangle<int> r);
    bool toggleParam (const char* id);
    void selectMachine (int m);
    void tapTempo (double nowSeconds);

    TlUi::MachineList machines;
    TlUi::Screen screen;
    TlUi::Meters meters;
    nhrack::PillOverlay pills;
    TlUi::Knob driveKnob, mixKnob, timeKnob, fbKnob, lowKnob, highKnob, modKnob, rateKnob, ageKnob, duckKnob, diffKnob, springKnob;

private:
    friend int main (int, char**);                       // outil de captures (tools/render)
    void timerCallback() override;
    void setScaleIndex (int idx);
    static int scaleWidth (int idx);               // largeur de la fenetre a chaque taille du menu
    void useSoftwareRenderer();
    void trackHostWindow();
    void prevNextPreset (int dir);
    void savePreset();
    void loadPreset();
    void attachTimeKnob();

    std::unique_ptr<juce::Drawable> logo;
    wiga::WindowMinSize hostLock;
    nhsize::SizeKeeper sizeKeeper;
    int lastPresetSerial = 0;
    void* lastPeer = nullptr;
    double lastRendererCheck = 0, lastPaint = 0, pendingSince = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<double> tapTimes;

    juce::String status;

    juce::String lastStatusDrawn;      // texte affiché au dernier dessin (redessin quand il change)
    double statusTime = -10.0;
    float statusAlpha = 0.0f;
    juce::Rectangle<float> pill() const, pillPrev() const, pillNext() const, powerRect() const, osRect() const;
    void showOversamplingMenu();
    juce::Rectangle<float> stereoChip (int i) const, outChip (int i) const;
    int hoverZone = 0;
    std::vector<float> lastVals;
    float powerGlow = 1.0f;
    int lastGlow = -1, lastSync = -1;
    double lastBpm = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelessEditor)
};
