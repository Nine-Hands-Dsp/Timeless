#include "PluginEditor.h"
#include "NineHandsStatusText.h"
#include "BinaryData.h"

// ---- niveaux des vu-metres (NINE HANDS | DSP) ---------------------------------------------------------------
// Lit le niveau crete accumule par le thread audio depuis la derniere image. REAPER envoie l'audio par paquets :
// une image sans paquet recu lisait 0 et faisait retomber le vu-metre, qui remontait a l'image suivante
// (scintillement). -1 = aucun bloc audio depuis la derniere lecture : on redonne la derniere valeur recue
// pendant ~5 images (~165 ms), puis 0 (transport arrete, piste muette).
#include <unordered_map>
#include <atomic>
static float nhTakeLevel (std::atomic<float>& a)
{
    struct Hold { float last = 0.0f; int idle = 0; };
    static auto* holds = new std::unordered_map<const void*, Hold>();      // thread de messages uniquement, jamais detruit
    auto& h = (*holds)[(const void*) &a];
    const float v = a.exchange (-1.0f);
    if (v >= 0.0f) { h.last = v; h.idle = 0; return v; }
    if (++h.idle < 5) return h.last;
    h.last = 0.0f;
    return 0.0f;
}
// --------------------------------------------------------------------------------------------------------------


using namespace juce;
using namespace TlUi;
using NhMenu::fnt;

//==============================================================================
namespace
{
    double nowS() { return Time::getMillisecondCounterHiRes() * 0.001; }
    String dbStr (double d) { return (d > 0.0049 ? "+" : "") + String (d, std::abs (d) < 10.0 ? 2 : 1) + " dB"; }
    String hzStr (double f) { return f >= 1000.0 ? String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : String ((int) std::round (f)) + " Hz"; }
    String msStr (double ms) { return ms >= 1000.0 ? String (ms / 1000.0, 2) + " s" : String (ms, ms < 100.0 ? 1 : 0) + " ms"; }
    const String dot = String (" ") + String::charToString (0xB7) + String (" ");

    // lumière d'ambiance de la façade : source sur la diagonale haut gauche (45°)
    void paintFacade (Graphics& g, Rectangle<float> r)
    {
        g.setColour (col::bg); g.fillRect (r);
        const float d = r.getWidth() + r.getHeight();
        ColourGradient lit (Colours::white.withAlpha (0.045f), r.getX(), r.getY(), Colours::black.withAlpha (0.12f), r.getX() + d * 0.5f, r.getY() + d * 0.5f, false);
        g.setGradientFill (lit); g.fillRect (r);
        const float c = d * 0.36f;
        ColourGradient sat (Colours::transparentWhite, r.getX() + c * 0.5f - d * 0.08f, r.getY() + c * 0.5f - d * 0.08f,
                            Colours::transparentWhite, r.getX() + c * 0.5f + d * 0.08f, r.getY() + c * 0.5f + d * 0.08f, false);
        sat.addColour (0.5, Colours::white.withAlpha (0.03f));
        g.setGradientFill (sat); g.fillRect (r);
    }

    void paintPanel (Graphics& g, Rectangle<float> r, float s, Colour top = col::panelTop, Colour bottom = col::panelBottom)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (1.5f * s, 2.0f * s), 7.0f * s);
        ColourGradient bg (top, r.getX(), r.getY(), bottom, r.getRight(), r.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, 7.0f * s);       // sans cadre : la zone se lit par sa matière et son ombre
    }

    void paintChip (Graphics& g, Rectangle<float> r, const String& t, bool on, float s, const Font& f, float glow, bool dimText = false)
    {
        Graphics::ScopedSaveState ss (g);
        // sans cadre : allumé = fond teinté de l'accent + léger halo, éteint = fond neutre
        if (on)
        {
            g.setColour (col::accent.withAlpha (0.10f * glow)); g.fillRoundedRectangle (r.expanded (2.5f * s), 6.0f * s);
            g.setColour (col::chipOn.interpolatedWith (col::accent, 0.16f)); g.fillRoundedRectangle (r, 4.0f * s);
        }
        else { g.setColour (col::segBg.brighter (0.25f)); g.fillRoundedRectangle (r, 4.0f * s); }
        g.setColour (on ? col::accentHi : dimText ? col::dim : Colour (0xffc3cad3));
        g.setFont (f);
        g.drawFittedText (t, r.toNearestInt(), Justification::centred, 1, 0.8f);
    }

    void title (Graphics& g, const Font& f, const String& t, Rectangle<float> r, Justification j = Justification::centredLeft)
    {
        g.setFont (f); g.setColour (col::dim); g.drawText (t, r, j, false);
    }
}

//==============================================================================
//  Potard
//==============================================================================
Knob::Knob (TimelessEditor& e, String l) : label (std::move (l)), ed (e)
{
    ed.pills.add (this, [this] { return pill(); }, [this] { return ed.font (1, pillFont()); });
}

Knob::~Knob() { ed.pills.remove (this); }

void Knob::attach (RangedAudioParameter* p, bool bip)
{
    att.reset();
    param = p; bipolar = bip;
    att = std::make_unique<ParameterAttachment> (*p, [this] (float v) { norm = param->convertTo0to1 (v); repaint(); });
    att->sendInitialUpdate();
    shownAngle = prevAngle = angleOf (norm);
}

float Knob::angleOf (float v) const { return MathConstants<float>::pi * (-0.75f + 1.5f * v); }

Point<float> Knob::centre() const
{
    const float s = ed.sc();
    const float d = jmin ((float) getWidth(), (float) getHeight() - 13.0f * s);
    return { getWidth() * 0.5f, d * 0.5f + (1.0f - ringScale) * d * 0.25f };
}

float Knob::ringRadius() const
{
    const float s = ed.sc();
    const float d = jmin ((float) getWidth(), (float) getHeight() - 13.0f * s);
    return (d * 0.5f - jmax (2.0f * s, d * 0.04f) - 1.0f * s) * ringScale;
}

String Knob::valueText() const
{
    if (param == nullptr) return {};
    return format ? format (param->convertFrom0to1 (norm)) : param->getCurrentValueAsText();
}

void Knob::touchPill() { lastActive = Time::getMillisecondCounterHiRes() * 0.001; }

float Knob::pillAlpha() const
{
   #ifdef NHRACK_SHOW_PILLS
    return 1.0f;
   #endif
    const double idle = Time::getMillisecondCounterHiRes() * 0.001 - lastActive;
    return (float) jlimit (0.0, 1.0, 1.0 - (idle - 2.5) / 0.35);
}

void Knob::tick()
{
    if (std::abs (norm - lastNorm) > 1.0e-6f) { if (lastNorm >= 0.0f) touchPill(); lastNorm = norm; }
    shownAngle = angleOf (norm);
    if (std::abs (shownAngle - prevAngle) > 1.0e-5f) { prevAngle = shownAngle; repaint(); }       // toujours net : aucun flou de mouvement
    const int px = jmax (8, (int) std::ceil (2.0f * nhrack::faceRadius (ringRadius()) * Component::getApproximateScaleFactorForComponent (this)));
    if (px != facePx) { facePx = px; face = nhrack::makeAnodisedFace (px); repaint(); }
}

void Knob::paint (Graphics& g)
{
    g.setOpacity (1.0f);          // les images du potard ne prennent jamais l'opacité d'un texte en fondu
    const float s = ed.sc();
    nhrack::Look k;
    k.c = centre(); k.ring = ringRadius(); k.angle = shownAngle;
    k.a0 = angleOf (0.0f); k.a1 = angleOf (1.0f); k.from = bipolar ? 0.0f : k.a0;
    k.s = s; k.glow = ed.glow(); k.alpha = enabledLook ? 1.0f : 0.35f;
    k.colour = colour; k.face = &face;
    nhrack::paintKnob (g, k);
    g.setFont (ed.font (2, 8.4f * s).withExtraKerningFactor (0.14f));
    g.setColour (col::dim.withMultipliedAlpha (k.alpha));
    g.drawText (label, labelBox(), Justification::centred, false);
}

Rectangle<float> Knob::labelBox() const
{
    const float s = ed.sc();
    const float ly = jmin ((float) getHeight() - 12.0f * s, centre().y + ringRadius() + 7.0f * s);
    return Rectangle<float> (-20.0f * s, ly, (float) getWidth() + 40.0f * s, 11.0f * s);
}

float Knob::pillFont() const
{
    const float s = ed.sc();
    return jlimit (valueFont, valueFont * 1.35f, ringRadius() / s * 0.19f) * s;
}

nhrack::PillOverlay::Pill Knob::pill() const
{
    nhrack::PillOverlay::Pill p;
    if (param == nullptr) return p;
    const float s = ed.sc();
    p.text = valueText();
    const Font f = ed.font (1, pillFont());
    p.r = nhrack::pillRect (centre(), ringRadius(), angleOf (norm), p.text, f, s);
    { const float rr = ringRadius() * 0.92f; p.ringBox = Rectangle<float> (rr * 2, rr * 2).withCentre (centre()); }
    {
        const auto lb = labelBox();
        const float lw = GlyphArrangement::getStringWidth (ed.font (2, 8.4f * s).withExtraKerningFactor (0.14f), label) + 4.0f * s;
        if (lw > 5.0f * s) p.labelBox = Rectangle<float> (lw, 9.0f * s).withCentre ({ lb.getCentreX(), lb.getY() + 5.5f * s });
    }
    p.c = centre(); p.ring = ringRadius(); p.angle = angleOf (norm); p.gap = 3.5f * s;
    p.colour = colour;
    p.alpha = pillAlpha() * (enabledLook ? 1.0f : 0.35f);
    p.visible = p.alpha > 0.001f;
    return p;
}

void Knob::mouseDown (const MouseEvent& e)
{
    touchPill();
    if (param == nullptr) return;
    if (e.mods.isPopupMenu()) { if (extraMenu) extraMenu(); else ed.showParamMidiMenu (param, param->getName (64)); return; }
    dragging = true; dragStart = norm;
    att->beginGesture();
    e.source.enableUnboundedMouseMovement (true);
}

void Knob::mouseDrag (const MouseEvent& e)
{
    if (! dragging || param == nullptr) return;
    const float k = e.mods.isShiftDown() ? 0.0008f : 0.0045f;
    const float v = jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() * k / jmax (0.6f, ed.sc()));
    att->setValueAsPartOfGesture (param->convertFrom0to1 (v));
}

void Knob::mouseUp (const MouseEvent& e)
{
    touchPill();
    if (! dragging) return;
    dragging = false;
    att->endGesture();
    e.source.enableUnboundedMouseMovement (false);
}

void Knob::mouseDoubleClick (const MouseEvent&)
{
    touchPill();
    if (param != nullptr) att->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
}

void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    touchPill();
    if (param == nullptr) return;
    const int steps = param->getNumSteps();
    float step = (e.mods.isShiftDown() ? 0.005f : 0.03f) * (w.deltaY >= 0 ? 1.0f : -1.0f) * jmin (1.0f, std::abs (w.deltaY) * 4.0f);
    if (steps > 1 && steps < 64) step = (w.deltaY >= 0 ? 1.0f : -1.0f) / (float) (steps - 1);
    att->setValueAsCompleteGesture (param->convertFrom0to1 (jlimit (0.0f, 1.0f, norm + step)));
}

//==============================================================================
//  Liste des machines (4 familles)
//==============================================================================
MachineList::MachineList (TimelessEditor& e) : ed (e) {}

float MachineList::familyY (int f) const
{
    int before = 0;
    for (int m = 0; m < tl::numMachines; ++m) if (tl::machine (m).family < f) ++before;
    return 24.0f + 13.0f * (float) f + 18.5f * (float) before;
}

Rectangle<float> MachineList::rowRect (int m) const
{
    const float s = ed.sc();
    const int f = tl::machine (m).family;
    int idx = 0;
    for (int k = 0; k < m; ++k) if (tl::machine (k).family == f) ++idx;
    return { 6.0f * s, (familyY (f) + 13.0f + 18.5f * (float) idx) * s, (float) getWidth() - 12.0f * s, 17.0f * s };
}

void MachineList::paint (Graphics& g)
{
    const float s = ed.sc();
    paintPanel (g, getLocalBounds().toFloat(), s, Colour (0xff0b0e12), Colour (0xff090b0f));
    title (g, ed.font (2, 7.6f * s).withExtraKerningFactor (0.18f), "MACHINES", Rectangle<float> (12 * s, 8 * s, 120 * s, 10 * s));
    const int cur = (int) ed.proc.prm.machine->load();
    for (int f = 0; f < tl::numFamilies; ++f)
    {
        const float y = (familyY (f) + 1.0f) * s;
        g.setFont (ed.font (2, 6.6f * s).withExtraKerningFactor (0.16f));
        g.setColour (col::label);
        g.drawText (tl::familyName (f), Rectangle<float> (12 * s, y, 120 * s, 10 * s), Justification::centredLeft, false);
        const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), tl::familyName (f));
        g.setColour (Colour (0xff1a2028));
        g.fillRect (Rectangle<float> (12 * s + tw + 6 * s, y + 5 * s, (float) getWidth() - 30 * s - tw, 1.0f));
    }
    for (int m = 0; m < tl::numMachines; ++m)
    {
        const auto r = rowRect (m);
        const bool on = m == cur, hi = m == hover;
        if (on)
        {
            g.setColour (col::accent.withAlpha (0.08f * ed.glow())); g.fillRoundedRectangle (r.expanded (2.0f * s), 5.0f * s);
            g.setColour (col::chipOn); g.fillRoundedRectangle (r, 4.0f * s);
        }
        else if (hi) { g.setColour (Colour (0xff141a21)); g.fillRoundedRectangle (r, 4.0f * s); }
        // LED
        const auto led = Rectangle<float> (5.0f * s, 5.0f * s).withCentre ({ r.getX() + 9.0f * s, r.getCentreY() });
        if (on)
        {
            ColourGradient halo (col::accent.withAlpha (0.45f * ed.glow()), led.getCentreX(), led.getCentreY(), col::accent.withAlpha (0.0f), led.getCentreX() + 7.0f * s, led.getCentreY(), true);
            g.setGradientFill (halo); g.fillEllipse (led.expanded (5.0f * s));
            g.setColour (col::accentHi); g.fillEllipse (led);
            g.setColour (Colours::white.withAlpha (0.7f)); g.fillEllipse (led.reduced (1.6f * s));
        }
        else { g.setColour (Colour (0xff1e242c)); g.fillEllipse (led); g.setColour (Colour (0xff2c333d)); g.drawEllipse (led, 0.8f); }
        const auto& M = tl::machine (m);
        g.setFont (ed.font (1, 9.4f * s));
        g.setColour (on ? Colours::white : hi ? col::text : Colour (0xffc3cad3));
        g.drawText (M.name, r.withTrimmedLeft (17.0f * s), Justification::centredLeft, false);
        g.setFont (ed.font (3, 7.2f * s));
        g.setColour (on ? col::accentHi : col::label);
        g.drawText (M.year, r.withTrimmedRight (6.0f * s), Justification::centredRight, false);
    }
}

void MachineList::mouseMove (const MouseEvent& e)
{
    int h = -1;
    for (int m = 0; m < tl::numMachines; ++m) if (rowRect (m).contains (e.position)) h = m;
    if (h != hover) { hover = h; repaint(); }
}

void MachineList::mouseExit (const MouseEvent&) { if (hover >= 0) { hover = -1; repaint(); } }

void MachineList::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { ed.showMachineMenu(); return; }
    for (int m = 0; m < tl::numMachines; ++m) if (rowRect (m).contains (e.position)) { ed.selectMachine (m); return; }
}

//==============================================================================
//  Écran
//==============================================================================
Screen::Screen (TimelessEditor& e) : ed (e) {}

Rectangle<float> Screen::mapArea() const    { const float s = ed.sc(); return { 12 * s, 62 * s, (float) getWidth() - 24 * s, 156 * s }; }
Rectangle<float> Screen::toneArea() const   { const float s = ed.sc(); return { 12 * s, 228 * s, 252 * s, 72 * s }; }
Rectangle<float> Screen::motionArea() const { const float s = ed.sc(); return { 272 * s, 228 * s, (float) getWidth() - 284 * s, 72 * s }; }

Rectangle<float> Screen::headRect (int h) const
{
    const float s = ed.sc();
    const auto& M = tl::machine ((int) ed.proc.prm.machine->load());
    const float w = 19.0f * s, gap = 4.0f * s;
    const float x0 = (float) getWidth() - 14.0f * s - (float) M.heads * (w + gap) + gap;
    return { x0 + (float) h * (w + gap), 34.0f * s, w, 14.0f * s };
}

void Screen::rebuild()
{
    dirty = false;
    auto& P = ed.proc.prm;
    const int mi = jlimit (0, tl::numMachines - 1, (int) P.machine->load());
    const auto& M = tl::machine (mi);
    const double T = ed.proc.effectiveTimeMs();
    const bool frz = P.freeze->load() > 0.5f;
    double fb = frz ? 1.0 : P.feedback->load() * 0.01;
    const int stereo = (int) P.stereo->load();
    const bool hd[4] = { P.h1->load() > 0.5f, P.h2->load() > 0.5f, P.h3->load() > 0.5f, P.h4->load() > 0.5f };
    std::vector<double> rat;
    for (int h = 0; h < M.heads; ++h) if (M.heads == 1 || hd[h]) rat.push_back (M.ratio[h]);
    if (rat.empty()) rat.push_back (M.ratio[M.heads - 1]);
    const double nh = (double) rat.size();
    const double loss = frz ? 1.0 : jmin (1.0, tl::Engine::passMagnitude (mi, 700.0, P.lowCut->load(), P.highCut->load(), T, P.age->load() * 0.01));
    const double fbN = fb / nh * loss, outN = loss / std::sqrt (nh);

    // simulation de la boucle (pas de 1 ms, 4 s), deux canaux
    const int N = 4000;
    std::vector<double> wl ((size_t) N, 0.0), wr ((size_t) N, 0.0), ol ((size_t) N, 0.0), orr ((size_t) N, 0.0);
    std::vector<int> dl, dr;
    for (auto r : rat) { dl.push_back (jmax (1, (int) std::lround (T * r))); dr.push_back (jmax (1, (int) std::lround (T * r * (stereo == 3 ? tl::Engine::wideRatio() : 1.0)))); }
    wl[0] = 1.0; wr[0] = stereo == 2 ? 0.0 : 1.0;
    for (int t = 1; t < N; ++t)
    {
        double rl = 0, rr = 0;
        for (size_t h = 0; h < dl.size(); ++h) { if (t - dl[h] >= 0) rl += wl[(size_t) (t - dl[h])]; if (t - dr[h] >= 0) rr += wr[(size_t) (t - dr[h])]; }
        ol[(size_t) t] = rl * outN; orr[(size_t) t] = rr * outN;
        if (stereo == 2) { wl[(size_t) t] += fbN * rr * nh / nh; wr[(size_t) t] += fbN * rl; }
        else { wl[(size_t) t] += fbN * rl; wr[(size_t) t] += fbN * rr; }
        // la saturation borne la boucle (comme la machine)
        wl[(size_t) t] = std::tanh (wl[(size_t) t]); wr[(size_t) t] = std::tanh (wr[(size_t) t]);
    }
    taps.clear();
    float last = 0.0f;
    const double tMax = T * rat.back();
    auto collect = [&] (const std::vector<double>& o, int side)
    {
        for (int t = 1; t < N; ++t)
        {
            const double v = std::abs (o[(size_t) t]);
            if (v < 0.002) continue;
            taps.push_back ({ (float) t, (float) tl::gainToDb (v), (float) jmin (1.0, t / jmax (1.0, tMax) / 9.0), side });
            last = jmax (last, (float) t);
        }
    };
    collect (ol, 0);
    if (stereo >= 2) collect (orr, 1);
    spanMs = jlimit ((float) jmin (4000.0, 2.2 * tMax + 40.0), 4000.0f, last * 1.06f + (float) T * 0.3f);
    if (frz || fb >= 0.995) spanMs = 4000.0f;
    repeats = 0; decayMs = 0.0f;
    for (auto& t : taps) { if (t.db > -40.0f && t.side == 0) ++repeats; if (t.db > -60.0f) decayMs = jmax (decayMs, t.ms); }
    if (frz || fbN >= 0.999) decayMs = -1.0f;

    // réponse d'un passage, de 2 passages et de 4 passages
    const auto ta = toneArea();
    for (int k = 0; k < 3; ++k)
    {
        const int pw = k == 0 ? 1 : k == 1 ? 2 : 4;
        Path p;
        for (int i = 0; i <= 120; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 120.0);
            const double db = pw * tl::gainToDb (tl::Engine::passMagnitude (mi, f, P.lowCut->load(), P.highCut->load(), T, P.age->load() * 0.01));
            const float x = ta.getX() + ta.getWidth() * (float) i / 120.0f;
            const float y = ta.getY() + 12.0f * ed.sc() + (float) jlimit (0.0, 1.0, (6.0 - db) / 42.0) * (ta.getHeight() - 22.0f * ed.sc());
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        tonePaths[k] = p;
    }
}

void Screen::tick()
{
    const int n = ed.proc.pullHistory (tmp.data(), (int) tmp.size());
    for (int i = 0; i < n; ++i) { hist[(size_t) histPos] = tmp[(size_t) i]; histPos = (histPos + 1) % (int) hist.size(); }
    if (dirty) { rebuild(); ed.askRepaint (getBoundsInParent()); }
    else if (n > 0) ed.askRepaint (motionArea().translated ((float) getX(), (float) getY()).getSmallestIntegerContainer().expanded (2));
}

void Screen::paint (Graphics& g)
{
    if (dirty) rebuild();
    const float s = ed.sc();
    const auto r = getLocalBounds().toFloat();
    g.setColour (col::screen);
    g.fillRoundedRectangle (r, 7.0f * s);

    const int mi = (int) ed.proc.prm.machine->load();
    const auto& M = tl::machine (mi);
    // fiche
    g.setColour (col::text);
    g.setFont (ed.font (2, 17.0f * s));
    g.drawText (M.name, Rectangle<float> (16 * s, 9 * s, 300 * s, 22 * s), Justification::centredLeft, false);
    g.setFont (ed.font (0, 8.2f * s));
    g.setColour (col::dim);
    g.drawText (String (M.year), Rectangle<float> (16 * s, 31 * s, 330 * s, 12 * s), Justification::centredLeft, false);
    g.setFont (ed.font (0, 7.8f * s));
    g.setColour (col::label);
    g.drawText (M.hint, Rectangle<float> (16 * s, 43 * s, 360 * s, 12 * s), Justification::centredLeft, false);
    // étiquette technique
    {
        const auto f = ed.font (2, 6.9f * s).withExtraKerningFactor (0.14f);
        const String type = String::fromUTF8 (M.type);
        const float tw = GlyphArrangement::getStringWidth (f, type) + 16 * s;
        const auto tr = Rectangle<float> ((float) getWidth() - 14 * s - tw, 12 * s, tw, 15 * s);
        g.setColour (Colour (0xff12161b)); g.fillRoundedRectangle (tr, 7.5f * s);
        g.setColour (col::accent.withAlpha (0.14f)); g.fillRoundedRectangle (tr, 7.5f * s);
        g.setFont (f); g.setColour (col::accentHi);
        g.drawText (type, tr, Justification::centred, false);
    }
    // têtes de lecture
    if (M.heads > 1)
    {
        g.setFont (ed.font (2, 6.6f * s).withExtraKerningFactor (0.16f));
        g.setColour (col::label);
        g.drawText ("PLAYBACK HEADS", Rectangle<float> (headRect (0).getX() - 84 * s, 34 * s, 78 * s, 14 * s), Justification::centredRight, false);
        const bool hd[4] = { ed.proc.prm.h1->load() > 0.5f, ed.proc.prm.h2->load() > 0.5f, ed.proc.prm.h3->load() > 0.5f, ed.proc.prm.h4->load() > 0.5f };
        for (int h = 0; h < M.heads; ++h)
            paintChip (g, headRect (h), String (h + 1), hd[h], s, ed.font (1, 8.0f * s), ed.glow());
    }
    paintMap (g);
    paintTone (g);
    paintMotion (g);
}

void Screen::paintMap (Graphics& g)
{
    const float s = ed.sc();
    const auto a = mapArea();
    g.setColour (Colour (0xff090c10)); g.fillRoundedRectangle (a, 5.0f * s);
    const float x0 = a.getX() + 22.0f * s, x1 = a.getRight() - 10.0f * s;
    const float yTop = a.getY() + 14.0f * s, yBase = a.getBottom() - 18.0f * s;
    auto xOf = [&] (float ms) { return x0 + (x1 - x0) * ms / spanMs; };
    auto yOf = [&] (float db) { return yBase - (yBase - yTop) * jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f); };
    // grille
    g.setFont (ed.font (0, 7.0f * s));
    for (int db : { 0, -12, -24, -36, -48 })
    {
        const float y = yOf ((float) db);
        g.setColour (col::grid); g.drawHorizontalLine ((int) y, x0, x1);
        g.setColour (col::label.withAlpha (0.8f));
        g.drawText (String (db), Rectangle<float> (a.getX() + 2 * s, y - 5 * s, 18 * s, 10 * s), Justification::centredRight, false);
    }
    float step = 50.0f;
    for (float st : { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f }) { step = st; if (spanMs / st <= 9.0f) break; }
    for (float t = 0; t <= spanMs + 1.0f; t += step)
    {
        const float x = xOf (t);
        g.setColour (col::grid); g.drawVerticalLine ((int) x, yTop, yBase);
        g.setColour (col::label);
        g.drawText (t >= 1000.0f ? String (t / 1000.0f, 2) + " s" : String ((int) t) + (t == 0 ? "" : " ms"), Rectangle<float> (x - 22 * s, yBase + 3 * s, 44 * s, 10 * s), Justification::centred, false);
    }
    // impulsion sèche
    {
        const float x = xOf (0.0f);
        g.setColour (Colours::white.withAlpha (0.55f));
        g.fillRoundedRectangle (Rectangle<float> (x - 1.2f * s, yOf (0.0f), 2.4f * s, yBase - yOf (0.0f)), 1.2f * s);
        g.setFont (ed.font (2, 6.4f * s).withExtraKerningFactor (0.12f));
        g.drawText ("DRY", Rectangle<float> (x + 3 * s, yTop - 9 * s, 30 * s, 9 * s), Justification::centredLeft, false);
    }
    // échos
    const bool ping = (int) ed.proc.prm.stereo->load() >= 2;
    const float gl = ed.glow();
    for (auto& t : taps)
    {
        if (t.ms > spanMs) continue;
        const float x = xOf (t.ms) + (t.side == 1 ? 2.2f * s : 0.0f);
        const float y = yOf (t.db);
        const Colour c = (t.side == 1 ? col::cool : col::accent).interpolatedWith (Colour (0xff5a3a1c), t.side == 1 ? 0.0f : t.dark * 0.75f);
        const float w = 2.6f * s;
        ColourGradient bar (c.withAlpha (0.95f), x, y, c.withAlpha (0.15f), x, yBase, false);
        g.setGradientFill (bar);
        g.fillRoundedRectangle (Rectangle<float> (x - w * 0.5f, y, w, yBase - y), w * 0.5f);
        g.setColour (c.withAlpha (0.20f * gl));
        g.fillEllipse (Rectangle<float> (9.0f * s, 9.0f * s).withCentre ({ x, y }));
        g.setColour (Colours::white.withAlpha (0.85f));
        g.fillEllipse (Rectangle<float> (3.0f * s, 3.0f * s).withCentre ({ x, y }));
    }
    // légende
    g.setFont (ed.font (2, 6.6f * s).withExtraKerningFactor (0.14f));
    g.setColour (col::dim);
    String leg = "ECHO MAP";
    if (ping) leg << "   " << String::charToString (0x25CF) << " LEFT  " << String::charToString (0x25CF) << " RIGHT";
    const float lw = GlyphArrangement::getStringWidth (g.getCurrentFont(), leg);
    const float lx0 = x1 - lw;
    g.drawText (leg, Rectangle<float> (lx0, a.getY() + 3 * s, lw + 2, 10 * s), Justification::centredLeft, false);
    if (ping)
    {
        const float lx = lx0 + GlyphArrangement::getStringWidth (g.getCurrentFont(), "ECHO MAP   ");
        g.setColour (col::accent); g.fillEllipse (Rectangle<float> (4.5f * s, 4.5f * s).withCentre ({ lx + 2.6f * s, a.getY() + 8 * s }));
        const float rx = lx0 + GlyphArrangement::getStringWidth (g.getCurrentFont(), String ("ECHO MAP   ") + String::charToString (0x25CF) + " LEFT  ");
        g.setColour (col::cool); g.fillEllipse (Rectangle<float> (4.5f * s, 4.5f * s).withCentre ({ rx + 2.6f * s, a.getY() + 8 * s }));
    }
}

void Screen::paintTone (Graphics& g)
{
    const float s = ed.sc();
    const auto a = toneArea();
    g.setColour (Colour (0xff090c10)); g.fillRoundedRectangle (a, 5.0f * s);
    g.setFont (ed.font (2, 6.6f * s).withExtraKerningFactor (0.14f));
    g.setColour (col::dim);
    g.drawText ("REPEAT TONE", Rectangle<float> (a.getX() + 8 * s, a.getY() + 3 * s, 100 * s, 9 * s), Justification::centredLeft, false);
    g.setColour (col::label);
    g.setFont (ed.font (0, 6.4f * s));
    g.drawText ("1st  2nd  4th repeat", Rectangle<float> (a.getRight() - 108 * s, a.getY() + 3 * s, 100 * s, 9 * s), Justification::centredRight, false);
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        const float x = a.getX() + a.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
        g.setColour (col::grid); g.drawVerticalLine ((int) x, a.getY() + 12 * s, a.getBottom() - 9 * s);
        g.setColour (col::label);
        g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f), Rectangle<float> (x - 12 * s, a.getBottom() - 9 * s, 24 * s, 8 * s), Justification::centred, false);
    }
    g.saveState();
    g.reduceClipRegion (a.reduced (1.0f).toNearestInt());
    const float al[3] = { 1.0f, 0.55f, 0.3f };
    for (int k = 2; k >= 0; --k)
    {
        if (k == 0)
        {
            Path fill (tonePaths[0]);
            fill.lineTo (a.getRight(), a.getBottom()); fill.lineTo (a.getX(), a.getBottom()); fill.closeSubPath();
            g.setGradientFill (ColourGradient (col::accent.withAlpha (0.22f), 0, a.getY(), col::accent.withAlpha (0.0f), 0, a.getBottom(), false));
            g.fillPath (fill);
        }
        g.setColour (col::accent.withAlpha (al[k]));
        g.strokePath (tonePaths[k], PathStrokeType ((k == 0 ? 1.5f : 1.1f) * s));
    }
    g.restoreState();
}

void Screen::paintMotion (Graphics& g)
{
    const float s = ed.sc();
    const auto a = motionArea();
    g.setColour (Colour (0xff090c10)); g.fillRoundedRectangle (a, 5.0f * s);
    g.setFont (ed.font (2, 6.6f * s).withExtraKerningFactor (0.14f));
    g.setColour (col::dim);
    g.drawText ("ECHO & MOTION", Rectangle<float> (a.getX() + 8 * s, a.getY() + 3 * s, 120 * s, 9 * s), Justification::centredLeft, false);
    g.setColour (col::label);
    g.setFont (ed.font (0, 6.4f * s));
    g.drawText ("echo level  /  wow, flutter, LFO", Rectangle<float> (a.getRight() - 160 * s, a.getY() + 3 * s, 152 * s, 9 * s), Justification::centredRight, false);
    const auto pa = a.withTrimmedTop (13 * s).reduced (6 * s, 3 * s);
    const int N = (int) hist.size();
    Path env, mod;
    env.startNewSubPath (pa.getX(), pa.getBottom());
    for (int i = 0; i < N; ++i)
    {
        const auto& p = hist[(size_t) ((histPos + i) % N)];
        const float x = pa.getX() + pa.getWidth() * (float) i / (float) (N - 1);
        env.lineTo (x, pa.getBottom() - pa.getHeight() * jlimit (0.0f, 1.0f, (p.wetDb + 60.0f) / 60.0f));
        const float my = pa.getCentreY() - jlimit (-1.0f, 1.0f, p.mod * 2.2f) * pa.getHeight() * 0.42f;
        if (i == 0) mod.startNewSubPath (x, my); else mod.lineTo (x, my);
    }
    env.lineTo (pa.getRight(), pa.getBottom()); env.closeSubPath();
    g.saveState();
    g.reduceClipRegion (a.reduced (1.0f).toNearestInt());
    g.setGradientFill (ColourGradient (Colour (0x55d7dee8), 0, pa.getY(), Colour (0x08d7dee8), 0, pa.getBottom(), false));
    g.fillPath (env);
    g.setColour (col::grid); g.drawHorizontalLine ((int) pa.getCentreY(), pa.getX(), pa.getRight());
    g.setColour (col::accent.withAlpha (0.25f * ed.glow())); g.strokePath (mod, PathStrokeType (3.5f * s));
    g.setColour (col::accentHi); g.strokePath (mod, PathStrokeType (1.2f * s));
    g.setGradientFill (ColourGradient (Colour (0x00090c10), pa.getRight() - 30 * s, 0, Colour (0xff090c10), pa.getRight(), 0, false));
    g.fillRect (Rectangle<float> (pa.getRight() - 30 * s, a.getY() + 12 * s, 30 * s + 6 * s, a.getHeight() - 13 * s));
    g.restoreState();
}

void Screen::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { ed.showMainMenu(); return; }
    const auto& M = tl::machine ((int) ed.proc.prm.machine->load());
    static const char* ids[4] = { "h1", "h2", "h3", "h4" };
    if (M.heads > 1)
        for (int h = 0; h < M.heads; ++h)
            if (headRect (h).expanded (2.0f).contains (e.position))
            {
                const bool on = ed.toggleParam (ids[h]);
                ed.showStatus ("HEAD " + String (h + 1) + (on ? "  ON" : "  OFF"));
                invalidate(); repaint();
                return;
            }
}

//==============================================================================
//  Vumètres, temps, tap tempo
//==============================================================================
Meters::Meters (TimelessEditor& e) : ed (e) {}

Rectangle<float> Meters::tapRect() const  { const float s = ed.sc(); return { 75 * s, 250 * s, 99 * s, 50 * s }; }
Rectangle<float> Meters::timeRect() const { const float s = ed.sc(); return { 75 * s, 18 * s, 99 * s, 46 * s }; }

void Meters::tick()
{
    const double t = nowS();
    auto upd = [&] (float& lv, float& hd, double& ht, std::atomic<float>& src)
    {
        const float db = (float) tl::gainToDb (nhTakeLevel (src));
        lv = db > lv ? db : jmax (db, lv - 0.75f);
        if (db >= hd || t - ht > 1.5) { hd = db; ht = t; }
    };
    for (int c = 0; c < 2; ++c) { upd (lvIn[c], hold[c], holdT[c], ed.proc.inPeak[c]); upd (lvOut[c], hold[3 + c], holdT[3 + c], ed.proc.outPeak[c]); }
    upd (lvWet, hold[2], holdT[2], ed.proc.wetPeak);
    // repère de tempo : clignote au rythme du temps d'écho
    const double T = jmax (20.0, ed.proc.effectiveTimeMs());
    const double dt = lastT > 0 ? t - lastT : 0.0; lastT = t;
    beatPhase += dt * 1000.0 / T;
    if (beatPhase >= 1.0) { beatPhase -= std::floor (beatPhase); beat = 1.0f; }
    else beat *= 0.78f;
    tapFlash *= 0.8f;
    ed.askRepaint (getBoundsInParent());
}

void Meters::paint (Graphics& g)
{
    const float s = ed.sc();
    const auto r = getLocalBounds().toFloat();
    paintPanel (g, r, s, Colour (0xff0b0e12), Colour (0xff090b0f));
    const auto tf = ed.font (2, 7.6f * s).withExtraKerningFactor (0.18f);
    title (g, tf, "IN", Rectangle<float> (3 * s, 8 * s, 26 * s, 10 * s), Justification::centred);
    title (g, tf, "WET", Rectangle<float> (21 * s, 8 * s, 23 * s, 10 * s), Justification::centred);
    title (g, tf, "OUT", Rectangle<float> (38 * s, 8 * s, 26 * s, 10 * s), Justification::centred);
    const float top = 22 * s, h = 206 * s;
    auto yDb = [&] (float db) { return top + jlimit (0.0f, 1.0f, -db / 60.0f) * h; };
    auto bar = [&] (float x, float lv, float hd, int kind)
    {
        const auto br = Rectangle<float> (x * s, top, 7.0f * s, h);
        g.setColour (col::face); g.fillRoundedRectangle (br, 1.5f * s);
        if (lv > -60.0f)
        {
            auto fill = br.withTop (yDb (lv)).reduced (1.0f, 0.0f).withTrimmedBottom (1.0f);
            if (kind == 1) g.setGradientFill (ColourGradient (col::accentHi, 0, top, Colour (0xff5a3a1c), 0, top + h, false));
            else if (kind == 2) g.setGradientFill (ColourGradient (Colour (0xffc9d3df), 0, top, Colour (0xff4a525d), 0, top + h, false));
            else
            {
                ColourGradient cg (Colour (0xffff4b4e), 0, top, Colour (0xff2f6f6a), 0, top + h, false);
                cg.addColour (0.1, col::amber); cg.addColour (0.3, col::green);
                g.setGradientFill (cg);
            }
            g.fillRect (fill);
        }
        g.setColour (Colours::white.withAlpha (0.8f));
        if (hd > -60.0f) g.fillRect (Rectangle<float> (x * s + 1.0f, yDb (hd) - 0.5f * s, 7.0f * s - 2.0f, 1.2f * s));
    };
    bar (8, lvIn[0], hold[0], 0); bar (16.5f, lvIn[1], hold[1], 0);
    bar (29, lvWet, hold[2], 1);
    bar (43, lvOut[0], hold[3], 2); bar (51.5f, lvOut[1], hold[4], 2);
    g.setFont (ed.font (0, 6.4f * s));
    g.setColour (col::label);
    for (int db : { 0, -12, -24, -36, -48, -60 })
        g.drawText (String (db), Rectangle<float> (58 * s, yDb ((float) db) - 5 * s, 13 * s, 10 * s), Justification::centredRight, false);
    g.setFont (ed.font (3, 8.0f * s));
    g.setColour (col::text);
    auto pk = [] (float a, float b) { const float m = jmax (a, b); return m <= -60.0f ? String ("-inf") : (m > 0.05f ? "+" : "") + String (m, 1); };
    g.drawText (pk (hold[0], hold[1]), Rectangle<float> (3 * s, top + h + 4 * s, 26 * s, 11 * s), Justification::centred, false);
    g.drawText (pk (hold[3], hold[4]), Rectangle<float> (36 * s, top + h + 4 * s, 26 * s, 11 * s), Justification::centred, false);

    // temps
    const bool sync = ed.proc.prm.sync->load() > 0.5f;
    const double T = ed.proc.effectiveTimeMs();
    title (g, tf, "TIME", Rectangle<float> (75 * s, 8 * s, 60 * s, 10 * s));
    {   // repère de tempo
        const auto led = Rectangle<float> (5.0f * s, 5.0f * s).withCentre ({ 170 * s, 13 * s });
        if (beat > 0.02f)
        {
            ColourGradient halo (col::accent.withAlpha (0.5f * beat * ed.glow()), led.getCentreX(), led.getCentreY(), col::accent.withAlpha (0.0f), led.getCentreX() + 7 * s, led.getCentreY(), true);
            g.setGradientFill (halo); g.fillEllipse (led.expanded (5 * s));
        }
        g.setColour (Colour (0xff1e242c).interpolatedWith (col::accentHi, beat)); g.fillEllipse (led);
    }
    g.setFont (ed.font (3, 19.0f * s));
    g.setColour (col::text);
    g.drawText (T >= 1000.0 ? String (T / 1000.0, 3) : String (T, T < 100 ? 1 : 0), Rectangle<float> (75 * s, 18 * s, 78 * s, 24 * s), Justification::centredRight, false);
    g.setFont (ed.font (1, 7.2f * s));
    g.setColour (col::dim);
    g.drawText (T >= 1000.0 ? "s" : "ms", Rectangle<float> (155 * s, 25 * s, 20 * s, 12 * s), Justification::centredLeft, false);
    g.setFont (ed.font (1, 7.6f * s));
    g.setColour (sync ? col::accentHi : col::dim);
    const String bpm = String (ed.proc.hostBpm.load(), 1) + " BPM";
    g.drawText (sync ? String ("SYNC ") + tl::noteName ((int) ed.proc.prm.note->load()) + dot + bpm : String ("FREE") + dot + "HOST " + bpm,
                Rectangle<float> (75 * s, 44 * s, 99 * s, 11 * s), Justification::centredRight, false);
    g.setColour (Colour (0xff1a2028)); g.drawHorizontalLine ((int) (62 * s), 75 * s, 174 * s);

    // répétitions, déclin
    auto row = [&] (float y, const String& k, const String& v, Colour c)
    {
        g.setFont (ed.font (2, 6.9f * s).withExtraKerningFactor (0.14f));
        g.setColour (col::dim);
        g.drawText (k, Rectangle<float> (75 * s, y * s, 99 * s, 9 * s), Justification::centredLeft, false);
        g.setFont (ed.font (3, 12.0f * s));
        g.setColour (c);
        g.drawText (v, Rectangle<float> (75 * s, (y + 8) * s, 99 * s, 15 * s), Justification::centredRight, false);
    };
    row (68, "REPEATS", ed.screen.repeats >= 60 ? String ("INF") : String (ed.screen.repeats), col::text);
    row (96, "DECAY  -60 dB", ed.screen.decayMs < 0 ? String ("HOLD") : msStr (ed.screen.decayMs), ed.screen.decayMs < 0 ? col::accentHi : col::text);
    {
        const auto& M = tl::machine ((int) ed.proc.prm.machine->load());
        const double bw = jmin ((double) ed.proc.prm.highCut->load(), tl::Engine::lpCutoff (M, ed.proc.effectiveTimeMs(), ed.proc.prm.age->load() * 0.01));
        row (124, M.bbdStages > 0 ? "BANDWIDTH  (BBD CLOCK)" : "BANDWIDTH", hzStr (bw), col::text);
    }
    // ducking
    {
        const float gr = ed.proc.duckGr.load();
        g.setFont (ed.font (2, 6.9f * s).withExtraKerningFactor (0.14f));
        g.setColour (col::dim);
        g.drawText ("DUCKING", Rectangle<float> (75 * s, 156 * s, 99 * s, 9 * s), Justification::centredLeft, false);
        const auto br = Rectangle<float> (75 * s, 168 * s, 99 * s, 6 * s);
        g.setColour (col::face); g.fillRoundedRectangle (br, 3 * s);
        const float w = br.getWidth() * jlimit (0.0f, 1.0f, gr / 30.0f);
        if (w > 0.5f) { g.setColour (col::accent); g.fillRoundedRectangle (br.withWidth (w), 3 * s); }
        g.setFont (ed.font (3, 9.0f * s));
        g.setColour (ed.proc.prm.duck->load() > 0.5f ? col::text : col::label);
        g.drawText (gr > 0.05f ? "-" + String (gr, 1) + " dB" : String ("0.0 dB"), Rectangle<float> (75 * s, 177 * s, 99 * s, 12 * s), Justification::centredRight, false);
    }
    g.setColour (Colour (0xff1a2028)); g.drawHorizontalLine ((int) (198 * s), 75 * s, 174 * s);
    // stéréo
    {
        static const char* sm[4] = { "MONO", "STEREO", "PING-PONG", "WIDE" };
        g.setFont (ed.font (2, 6.9f * s).withExtraKerningFactor (0.14f));
        g.setColour (col::dim);
        g.drawText ("OUTPUT", Rectangle<float> (75 * s, 204 * s, 99 * s, 9 * s), Justification::centredLeft, false);
        g.setFont (ed.font (1, 9.4f * s));
        g.setColour (col::text);
        g.drawText (sm[jlimit (0, 3, (int) ed.proc.prm.stereo->load())], Rectangle<float> (75 * s, 214 * s, 99 * s, 14 * s), Justification::centredRight, false);
    }
    // TAP
    {
        const auto tr = tapRect();
        g.setColour (col::segBg.brighter (0.25f)); g.fillRoundedRectangle (tr, 6 * s);
        if (tapFlash > 0.02f)
        {
            g.setColour (col::accent.withAlpha (0.18f * tapFlash * ed.glow())); g.fillRoundedRectangle (tr.expanded (3 * s), 8 * s);
            g.setColour (col::chipOn.interpolatedWith (col::accent.withAlpha (0.4f), tapFlash * 0.4f)); g.fillRoundedRectangle (tr, 6 * s);
        }
        g.setFont (ed.font (2, 13.0f * s).withExtraKerningFactor (0.2f));
        g.setColour (col::text);
        g.drawText ("TAP", tr.withTrimmedBottom (14 * s).withTrimmedTop (6 * s), Justification::centred, false);
        g.setFont (ed.font (2, 6.4f * s).withExtraKerningFactor (0.18f));
        g.setColour (col::label);
        g.drawText ("TEMPO", tr.withTrimmedTop (34 * s).withTrimmedBottom (7 * s), Justification::centred, false);
    }
}

void Meters::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { ed.showMainMenu(); return; }
    if (tapRect().contains (e.position)) { tapFlash = 1.0f; ed.tapTempo (nowS()); return; }
    if (timeRect().contains (e.position)) { ed.showNoteMenu(); return; }
}

//==============================================================================
//  Fenêtre
//==============================================================================
TimelessEditor::TimelessEditor (TimelessProcessor& p)
    : AudioProcessorEditor (p), proc (p), machines (*this), screen (*this), meters (*this),
      driveKnob (*this, "DRIVE"), mixKnob (*this, "MIX"), timeKnob (*this, "TIME"), fbKnob (*this, "FEEDBACK"), lowKnob (*this, "LOW CUT"),
      highKnob (*this, "HIGH CUT"), modKnob (*this, "WOW / MOD"), rateKnob (*this, "RATE"), ageKnob (*this, "AGE"), duckKnob (*this, "DUCK"),
      diffKnob (*this, "DIFFUSE"), springKnob (*this, "SPRING")
{
    fonts.reg  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsRegular_ttf, BinaryData::PoppinsRegular_ttfSize);
    fonts.med  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    fonts.bold = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    mono       = Typeface::createSystemTypefaceFor (BinaryData::IBMPlexMonoSemiBold_ttf, BinaryData::IBMPlexMonoSemiBold_ttfSize);
    menuLnf.f = fonts;
    logo = Drawable::createFromImageData (BinaryData::NineHandsLogoWhite_svg, BinaryData::NineHandsLogoWhite_svgSize);

    setOpaque (true);
    addAndMakeVisible (machines);
    addAndMakeVisible (screen);
    addAndMakeVisible (meters);
    auto& ap = proc.apvts;
    auto pct = [] (float v) { return String ((int) std::round (v)) + " %"; };
    driveKnob.attach (ap.getParameter ("drive"), false); driveKnob.format = [] (float v) { return dbStr (v); };
    mixKnob.attach (ap.getParameter ("mix"), false);     mixKnob.format = pct;
    attachTimeKnob();
    fbKnob.attach (ap.getParameter ("feedback"), false); fbKnob.format = pct;
    lowKnob.attach (ap.getParameter ("lowCut"), false);  lowKnob.format = [] (float v) { return v <= 20.5f ? String ("OFF") : hzStr (v); };
    highKnob.attach (ap.getParameter ("highCut"), false); highKnob.format = [] (float v) { return v >= 19900.0f ? String ("OFF") : hzStr (v); };
    modKnob.attach (ap.getParameter ("mod"), false);     modKnob.format = pct;
    rateKnob.attach (ap.getParameter ("rate"), false);   rateKnob.format = [] (float v) { return String (v, v < 1 ? 2 : 1) + " Hz"; };
    ageKnob.attach (ap.getParameter ("age"), false);     ageKnob.format = pct;
    duckKnob.attach (ap.getParameter ("duck"), false);   duckKnob.format = pct;
    diffKnob.attach (ap.getParameter ("diffuse"), false); diffKnob.format = pct;
    springKnob.attach (ap.getParameter ("spring"), false); springKnob.format = pct;
    for (auto* k : { &driveKnob, &mixKnob, &timeKnob, &fbKnob, &lowKnob, &highKnob, &modKnob, &rateKnob, &ageKnob, &duckKnob, &diffKnob, &springKnob })
        addAndMakeVisible (k);
    addAndMakeVisible (pills);

    setResizable (true, true);
    setResizeLimits (kW, kH, kMaxW, kMaxH);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setScaleIndex (nhsize::openIndex ("Timeless", proc.uiSizeIdx.load(), 3));   // taille de l'instance, sinon taille par défaut choisie

    for (auto* prm : proc.getParameters()) lastVals.push_back (prm->getValue());
    powerGlow = proc.prm.power->load() > 0.5f ? 1.0f : 0.0f;
    startTimerHz (30);
}

TimelessEditor::~TimelessEditor() { PopupMenu::dismissAllActiveMenus(); stopTimer(); hostLock.detach(); }

void TimelessEditor::attachTimeKnob()
{
    const bool sync = proc.prm.sync->load() > 0.5f;
    lastSync = sync ? 1 : 0;
    if (sync) { timeKnob.attach (proc.apvts.getParameter ("note"), false); timeKnob.format = [] (float v) { return String (tl::noteName ((int) std::round (v))); }; }
    else      { timeKnob.attach (proc.apvts.getParameter ("time"), false); timeKnob.format = [] (float v) { return msStr (v); }; }
}

Font TimelessEditor::font (int w, float h) const
{
    if (w == 3) return fnt (mono, h);
    return fnt (w == 0 ? fonts.reg : w == 1 ? fonts.med : fonts.bold, h);
}

int TimelessEditor::scaleWidth (int idx)
{
    static const int ws[3] = { kW, 1200, 1600 };
    return ws[jlimit (0, 2, idx)];
}

void TimelessEditor::setScaleIndex (int idx)
{
    const int w = scaleWidth (idx);
    setSize (w, w * kH / kW);
}

void TimelessEditor::resized()
{
    const float s = sc();
    auto R = [s] (float x, float y, float w, float h) { return Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt(); };
    machines.setBounds (R (10, 47, 188, 310));
    screen.setBounds (R (206, 47, 554, 310));
    meters.setBounds (R (768, 47, 182, 310));
    driveKnob.setBounds (R (37, 392, 100, 112));
    mixKnob.setBounds (R (784, 383, 76, 86));
    springKnob.setBounds (R (858, 383, 76, 86));
    int i = 0;
    for (auto* k : { &timeKnob, &fbKnob, &lowKnob, &highKnob, &modKnob, &rateKnob, &ageKnob, &duckKnob, &diffKnob })
    { k->ringScale = 0.8f; k->setBounds (R (189.0f + 63.0f * (float) i++, 418, 62, 72)); }
    driveKnob.ringScale = 0.88f; mixKnob.ringScale = 0.80f; springKnob.ringScale = 0.80f;
    pills.setBounds (getLocalBounds());
    pills.toFront (false);
    screen.invalidate();
    hostLock.setMinimumSize (kW, kH);
}

// ------------------------------------------------------------------ zones de la façade
Rectangle<float> TimelessEditor::pill() const     { const float s = sc(); return Rectangle<float> (236 * s, 24 * s).withCentre ({ 480 * s, 23 * s }); }
Rectangle<float> TimelessEditor::pillPrev() const { const auto p = pill(); return p.withWidth (p.getHeight() * 0.9f); }
Rectangle<float> TimelessEditor::pillNext() const { const auto p = pill(); return p.withTrimmedLeft (p.getWidth() - p.getHeight() * 0.9f); }
Rectangle<float> TimelessEditor::powerRect() const { const float s = sc(); return Rectangle<float> (24 * s, 24 * s).withCentre ({ 930 * s, 23 * s }); }
Rectangle<float> TimelessEditor::osRect() const    { const float s = sc(); return Rectangle<float> (46 * s, 19 * s).withCentre ({ 886 * s, 23 * s }); }
Rectangle<float> TimelessEditor::outChip (int i) const
{
    const float s = sc();
    return { (780.0f + 53.0f * (float) (i % 3)) * s, (474.0f + 23.0f * (float) (i / 3)) * s, 50.0f * s, 19.0f * s };
}
Rectangle<float> TimelessEditor::stereoChip (int i) const
{
    static const char* n[4] = { "Mono", "Stereo", "Ping-Pong", "Wide" };
    const float s = sc();
    const auto f = font (1, 10.0f * s);
    float x = 196.0f * s;
    for (int k = 0; k < i; ++k) x += GlyphArrangement::getStringWidth (f, n[k]) + 17.0f * s;
    return { x, 388.0f * s, GlyphArrangement::getStringWidth (f, n[i]) + 14.0f * s, 19.0f * s };
}

void TimelessEditor::paint (Graphics& g)
{
    lastPaint = nowS(); pendingSince = 0;
    const float s = sc();
    g.fillAll (col::bg);
    paintFacade (g, getLocalBounds().toFloat());

    // en-tête
    if (auto* lg = logo.get())
        lg->drawWithin (g, Rectangle<float> (18 * s, 17 * s, 132 * s, 12 * s), RectanglePlacement::xLeft | RectanglePlacement::yMid, 0.92f);
    g.setColour (col::text.withAlpha (0.18f));
    g.fillRect (Rectangle<float> (162 * s, 14 * s, 1.0f, 18 * s));
    g.setColour (col::text);
    g.setFont (font (2, 18 * s));
    g.drawText ("Timeless", Rectangle<float> (174 * s, 12 * s, 100 * s, 22 * s), Justification::centredLeft, false);
    g.setColour (col::dim);
    g.setFont (font (1, 8.0f * s).withExtraKerningFactor (0.2f));
    g.drawText ("LEGENDARY DELAYS", Rectangle<float> (262 * s, 15 * s, 130 * s, 18 * s), Justification::centredLeft, false);

    // pastille presets / ligne d'état
    {
        const auto p = pill();
        Graphics::ScopedSaveState ss (g);
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (p.translated (0, 1.0f), p.getHeight() * 0.5f);
        g.setColour (col::face);
        g.fillRoundedRectangle (p, p.getHeight() * 0.5f);
        g.setFont (font (1, 12.0f * s));
        for (int side = 0; side < 2; ++side)
        {
            const auto r = side == 0 ? pillPrev() : pillNext();
            const bool hl = hoverZone == (side == 0 ? 1 : 2);
            Path t;
            const float cx = r.getCentreX() + (side == 0 ? 2.0f : -2.0f) * s, cy = r.getCentreY(), h = 5.5f * 0.548f * s * 1.75f;
            if (side == 0) t.addTriangle (cx + h * 0.6f, cy - h, cx + h * 0.6f, cy + h, cx - h * 0.8f, cy);
            else           t.addTriangle (cx - h * 0.6f, cy - h, cx - h * 0.6f, cy + h, cx + h * 0.8f, cy);
            g.setColour (hl ? Colours::white : col::text.withAlpha (0.6f));
            g.fillPath (t);
        }
        if (statusAlpha > 0.0f)                                // la ligne d'état remplace le nom entre les flèches, toujours affichées
        {
            g.setColour (col::accentHi);
            nhstatus::draw (g, status, p.reduced (p.getHeight() * 0.95f, 0), Justification::centred);   // chiffres à chasse fixe
        }
        else
        {
            g.setColour (col::text);
            g.drawFittedText (proc.presetName + (proc.presetDirty.load() ? " *" : ""), p.reduced (p.getHeight() * 0.95f, 0).toNearestInt(), Justification::centred, 1, 0.8f);
        }
    }

    // tempo + latence
    {
        const bool sync = proc.prm.sync->load() > 0.5f;
        const String l = String (proc.hostBpm.load(), 1) + " BPM" + dot + " ";
        const String t = sync ? String ("SYNC ") + tl::noteName ((int) proc.prm.note->load()) : String ("ZERO LATENCY");
        const auto f = font (1, 7.6f * s).withExtraKerningFactor (0.2f);
        const float wT = GlyphArrangement::getStringWidth (f, t), wL = GlyphArrangement::getStringWidth (f, l);
        const float xr = 856 * s;
        g.setFont (f);
        g.setColour (col::dim);
        g.drawText (l, Rectangle<float> (xr - wT - wL - 2, 15 * s, wL + 2, 16 * s), Justification::centredRight, false);
        g.setColour (sync ? col::accent : col::dim);
        g.drawText (t, Rectangle<float> (xr - wT - 1, 15 * s, wT + 2, 16 * s), Justification::centredLeft, false);
    }

    // suréchantillonnage : OFF en gris, 2X / 4X en bleu (actif)
    {
        Graphics::ScopedSaveState ss (g);
        const auto r = osRect();
        const int om = jlimit (0, 2, (int) proc.prm.oversampling->load());
        const Colour blue (0xff4da3ff);
        g.setColour (om == 0 ? col::segBg.brighter (0.25f) : blue.withAlpha (0.16f));
        g.fillRoundedRectangle (r, 4.0f * s);
        g.setFont (font (2, 6.2f * s).withExtraKerningFactor (0.14f));
        g.setColour (col::label);
        g.drawText ("OS", r.withWidth (17.0f * s).translated (3.0f * s, 0), Justification::centred, false);
        g.setFont (font (1, 8.6f * s));
        g.setColour (om == 0 ? col::dim : blue);
        g.drawText (om == 0 ? "OFF" : om == 1 ? "2X" : "4X", r.withTrimmedLeft (18.0f * s), Justification::centred, false);
    }

    // interrupteur général
    {
        const auto r = powerRect();
        if (powerGlow > 0.01f)
        {
            ColourGradient halo (col::accent.withAlpha (0.35f * glow() * powerGlow), r.getCentreX(), r.getCentreY(), col::accent.withAlpha (0.0f), r.getCentreX() + r.getWidth(), r.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillEllipse (r.expanded (r.getWidth() * 0.5f));
        }
        g.setColour (Colour (0xff161b22)); g.fillEllipse (r);
        NhMenu::drawIco (g, NhMenu::icoBypass, r.reduced (5.5f * s), col::accent.interpolatedWith (col::dim.withAlpha (0.6f), 1.0f - powerGlow));
    }

    // panneaux du bas
    paintPanel (g, Rectangle<float> (10 * s, 365 * s, 165 * s, 165 * s), s);
    paintPanel (g, Rectangle<float> (183 * s, 365 * s, 577 * s, 165 * s), s);
    paintPanel (g, Rectangle<float> (768 * s, 365 * s, 182 * s, 165 * s), s);
    g.setFont (font (2, 8.0f * s).withExtraKerningFactor (0.2f));
    g.setColour (col::dim);
    g.drawText ("INPUT", Rectangle<float> (22 * s, 372 * s, 100 * s, 12 * s), Justification::centredLeft, false);
    g.drawText ("ECHO", Rectangle<float> (196 * s, 372 * s, 100 * s, 12 * s), Justification::centredLeft, false);
    g.drawText ("OUTPUT", Rectangle<float> (780 * s, 372 * s, 100 * s, 12 * s), Justification::centredLeft, false);

    // modes stéréo
    static const char* sn[4] = { "Mono", "Stereo", "Ping-Pong", "Wide" };
    const int st = (int) proc.prm.stereo->load();
    for (int i = 0; i < 4; ++i) paintChip (g, stereoChip (i), sn[i], st == i, s, font (1, 10.0f * s), glow());
    {
        static const char* hints[4] = { "Mono echo, identical on both sides", "True stereo: left and right echo their own input, modulation in quadrature",
                                        "Repeats bounce left / right", "Right side 7 % longer: the wet / dry / wet spread of the 80s rigs" };
        const auto last = stereoChip (3);
        const auto hr = Rectangle<float> (last.getRight() + 12 * s, 384 * s, 748 * s - last.getRight() - 12 * s, 28 * s);
        g.setFont (font (0, 8.2f * s));
        g.setColour (col::dim);
        g.drawFittedText (hints[jlimit (0, 3, st)], hr.toNearestInt(), Justification::centredLeft, 2, 0.9f);
    }

    // sortie : synchro, note, freeze, trails, kill dry, inversion
    const String outT[6] = { "SYNC", String ("NOTE ") + tl::noteName ((int) proc.prm.note->load()), "FREEZE", "TRAILS", "KILL DRY", "FB INV" };
    const bool outOn[6] = { proc.prm.sync->load() > 0.5f, proc.prm.sync->load() > 0.5f, proc.prm.freeze->load() > 0.5f,
                            proc.prm.trails->load() > 0.5f, proc.prm.killDry->load() > 0.5f, proc.prm.invert->load() > 0.5f };
    for (int i = 0; i < 6; ++i) paintChip (g, outChip (i), outT[i], outOn[i], s, font (1, 7.6f * s).withExtraKerningFactor (0.04f), glow(), i == 1 && ! outOn[1]);
}

void TimelessEditor::mouseMove (const MouseEvent& e)
{
    const int z = pillPrev().contains (e.position) ? 1 : pillNext().contains (e.position) ? 2 : 0;
    if (z != hoverZone) { hoverZone = z; repaint (pill().expanded (4).toNearestInt()); }
}

bool TimelessEditor::toggleParam (const char* id)
{
    auto* p = proc.apvts.getParameter (id);
    const bool on = p->getValue() < 0.5f;
    p->beginChangeGesture(); p->setValueNotifyingHost (on ? 1.0f : 0.0f); p->endChangeGesture();
    return on;
}

void TimelessEditor::selectMachine (int m)
{
    proc.setParam ("machine", (float) m);
    proc.presetDirty = true;
    screen.invalidate();
    repaint();
}

void TimelessEditor::tapTempo (double t)
{
    if (! tapTimes.empty() && t - tapTimes.back() > 2.2) tapTimes.clear();
    tapTimes.push_back (t);
    if (tapTimes.size() > 5) tapTimes.erase (tapTimes.begin());
    if (tapTimes.size() < 2) { showStatus ("TAP AGAIN"); return; }
    const double ms = 1000.0 * (tapTimes.back() - tapTimes.front()) / (double) (tapTimes.size() - 1);
    if (proc.prm.sync->load() > 0.5f) toggleParam ("sync");
    proc.setParam ("time", (float) jlimit (1.0, 2000.0, ms));
    showStatus ("TAP  " + msStr (ms) + dot + String (60000.0 / ms, 1) + " BPM");
}

void TimelessEditor::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    static const char* outIds[6] = { "sync", "note", "freeze", "trails", "killDry", "invert" };
    if (e.mods.isPopupMenu())
    {
        for (int i = 0; i < 4; ++i) if (stereoChip (i).contains (p)) { showStereoMenu(); return; }
        if (osRect().contains (p)) { showOversamplingMenu(); return; }
        for (int i = 0; i < 6; ++i) if (outChip (i).contains (p))
        {
            if (i == 1) showNoteMenu();
            else showParamMidiMenu (proc.apvts.getParameter (outIds[i]), proc.apvts.getParameter (outIds[i])->getName (40));
            return;
        }
        showMainMenu();
        return;
    }
    if (pill().contains (p))
    {
        statusTime = -10.0;                                    // la ligne d'état ne bloque pas les clics
        if (pillPrev().contains (p)) prevNextPreset (-1);
        else if (pillNext().contains (p)) prevNextPreset (1);
        else
        {
            PopupMenu m; m.setLookAndFeel (&menuLnf);
            NhMenu::addHeader (m, fonts, NhMenu::icoPreset, col::accent, "Presets", proc.presetName);
            const auto& fp = TimelessProcessor::factoryPresets();
            for (int i = 0; i < (int) fp.size(); ++i)
                m.addItem (i + 1, fp[(size_t) i].name, true, proc.currentPreset.load() == i && ! proc.presetDirty.load());
            m.addSeparator();
            m.addItem (900, "Save Preset...");
            m.addItem (901, "Load Preset...");
            m.showMenuAsync (NineHandsWindow::centredOn (m, menuLnf, localAreaToGlobal (pill().toNearestInt())), [this, alive = Component::SafePointer<Component> (this)] (int r)
            {
                if (alive == nullptr) return;
                if (r >= 1 && r < 900) proc.loadFactoryPreset (r - 1);
                else if (r == 900) savePreset();
                else if (r == 901) loadPreset();
                screen.invalidate();
                repaint();
            });
        }
        return;
    }
    if (powerRect().contains (p)) { toggleParam ("power"); return; }
    if (osRect().contains (p)) { showOversamplingMenu(); return; }
    for (int i = 0; i < 4; ++i)
        if (stereoChip (i).contains (p)) { proc.setParam ("stereo", (float) i); proc.presetDirty = true; screen.invalidate(); repaint(); return; }
    for (int i = 0; i < 6; ++i)
        if (outChip (i).contains (p))
        {
            if (i == 1) showNoteMenu();
            else toggleParam (outIds[i]);
            screen.invalidate();
            repaint();
            return;
        }
}

void TimelessEditor::prevNextPreset (int dir)
{
    const int n = (int) TimelessProcessor::factoryPresets().size();
    const int cur = proc.currentPreset.load();
    proc.loadFactoryPreset (((cur < 0 ? 0 : cur) + dir + n) % n);
    screen.invalidate();
    repaint();
}

static File presetFolder()
{
    auto f = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Nine Hands DSP").getChildFile ("Timeless");
    f.createDirectory();
    return f;
}

void TimelessEditor::savePreset()
{
    chooser = std::make_unique<FileChooser> ("Save Timeless preset", presetFolder().getChildFile (proc.presetName + ".timeless"), "*.timeless");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == File()) return;
        f = NineHandsSettings::withExtension (f, "timeless");
        if (auto xml = proc.savePresetTree().createXml()) xml->writeTo (f);
        proc.presetName = f.getFileNameWithoutExtension();
        proc.presetDirty = false; proc.currentPreset = -1;
        repaint();
    });
}

void TimelessEditor::loadPreset()
{
    chooser = std::make_unique<FileChooser> ("Load Timeless preset", presetFolder(), "*.timeless");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (auto xml = XmlDocument::parse (f))
            proc.loadPresetTree (ValueTree::fromXml (*xml), f.getFileNameWithoutExtension());
        screen.invalidate();
        repaint();
    });
}

void TimelessEditor::showStatus (const String& s) { status = s; statusTime = nowS(); }

// ------------------------------------------------------------------ menus (toujours ouverts là où on clique)
PopupMenu::Options TimelessEditor::menuAt() const { return PopupMenu::Options().withMousePosition(); }

void TimelessEditor::showParamMidiMenu (RangedAudioParameter* p, const String& title)
{
    if (p == nullptr) return;
    const int pi = proc.paramIndexOf (p->paramID);
    if (pi < 0) return;
    const int cc = proc.ccForParam (pi);
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    NhMenu::addHeader (m, fonts, NhMenu::icoMidi, col::accent, title, cc >= 0 ? "MIDI CC " + String (cc) : String ("No MIDI CC"));
    m.addItem (1, "MIDI Learn", true, proc.learnParam.load() == pi);
    if (cc >= 0) m.addItem (2, "Clear MIDI");
    if (proc.learnParam.load() >= 0) m.addItem (3, "Cancel MIDI Learn");
    m.showMenuAsync (menuAt(), [this, pi, alive = Component::SafePointer<Component> (this)] (int r)
    {
        if (alive == nullptr) return;
        if (r == 1) proc.learnParam = pi;
        else if (r == 2) proc.clearMidiFor (pi);
        else if (r == 3) proc.learnParam = -1;
    });
}

void TimelessEditor::showMachineMenu()
{
    const int pi = proc.paramIndexOf ("machine");
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    const auto& cur = tl::machine ((int) proc.prm.machine->load());
    NhMenu::addHeader (m, fonts, NhMenu::icoShape, col::accent, "Machine", String (cur.name));
    for (int f = 0; f < tl::numFamilies; ++f)
    {
        m.addSectionHeader (tl::familyName (f));
        for (int k = 0; k < tl::numMachines; ++k)
            if (tl::machine (k).family == f) m.addItem (100 + k, String (tl::machine (k).name), true, (int) proc.prm.machine->load() == k);
    }
    m.addSeparator();
    PopupMenu midi;
    midi.addItem (1, "MIDI Learn" + (proc.ccForParam (pi) >= 0 ? "  (CC " + String (proc.ccForParam (pi)) + ")" : String()), true, proc.learnParam.load() == pi);
    if (proc.ccForParam (pi) >= 0) midi.addItem (2, "Clear MIDI");
    m.addSubMenu ("MIDI", midi);
    m.showMenuAsync (menuAt(), [this, pi, alive = Component::SafePointer<Component> (this)] (int r)
    {
        if (alive == nullptr) return;
        if (r >= 100) selectMachine (r - 100);
        else if (r == 1) proc.learnParam = pi;
        else if (r == 2) proc.clearMidiFor (pi);
    });
}

void TimelessEditor::showNoteMenu()
{
    const int pi = proc.paramIndexOf ("note");
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    NhMenu::addHeader (m, fonts, NhMenu::icoRange, col::accent, "Tempo Sync", String (proc.hostBpm.load(), 1) + " BPM (host)");
    m.addItem (10, "Sync To Host Tempo", true, proc.prm.sync->load() > 0.5f);
    m.addSeparator();
    const int cur = (int) proc.prm.note->load();
    for (int i = tl::numNotes() - 1; i >= 0; --i)
        m.addItem (100 + i, String (tl::noteName (i)) + "   (" + msStr (60000.0 / jmax (20.0, proc.hostBpm.load()) * tl::noteBeats (i)) + ")", true, cur == i);
    m.addSeparator();
    PopupMenu midi;
    midi.addItem (1, "MIDI Learn: Note" + (proc.ccForParam (pi) >= 0 ? "  (CC " + String (proc.ccForParam (pi)) + ")" : String()), true, proc.learnParam.load() == pi);
    if (proc.ccForParam (pi) >= 0) midi.addItem (2, "Clear MIDI");
    m.addSubMenu ("MIDI", midi);
    m.showMenuAsync (menuAt(), [this, pi, alive = Component::SafePointer<Component> (this)] (int r)
    {
        if (alive == nullptr) return;
        if (r == 10) toggleParam ("sync");
        else if (r >= 100) { proc.setParam ("note", (float) (r - 100)); if (proc.prm.sync->load() < 0.5f) toggleParam ("sync"); }
        else if (r == 1) proc.learnParam = pi;
        else if (r == 2) proc.clearMidiFor (pi);
        screen.invalidate(); repaint();
    });
}

void TimelessEditor::showOversamplingMenu()
{
    const int pi = proc.paramIndexOf ("oversampling");
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    static const char* on[3] = { "Off", "2X", "4X" };
    const int cur = jlimit (0, 2, (int) proc.prm.oversampling->load());
    NhMenu::addHeader (m, fonts, NhMenu::icoRange, col::accent, "Oversampling", on[cur]);
    m.addItem (100, "Off (Lowest CPU)", true, cur == 0);
    m.addItem (101, "2X", true, cur == 1);
    m.addItem (102, "4X (Finest Saturation)", true, cur == 2);
    m.addSeparator();
    PopupMenu midi;
    midi.addItem (1, "MIDI Learn" + (proc.ccForParam (pi) >= 0 ? "  (CC " + String (proc.ccForParam (pi)) + ")" : String()), true, proc.learnParam.load() == pi);
    if (proc.ccForParam (pi) >= 0) midi.addItem (2, "Clear MIDI");
    m.addSubMenu ("MIDI", midi);
    m.showMenuAsync (menuAt(), [this, pi] (int r)
    {
        if (r >= 100) proc.setParam ("oversampling", (float) (r - 100));
        else if (r == 1) proc.learnParam = pi;
        else if (r == 2) proc.clearMidiFor (pi);
        repaint();
    });
}

void TimelessEditor::showStereoMenu()
{
    const int pi = proc.paramIndexOf ("stereo");
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    static const char* sn[4] = { "Mono", "Stereo", "Ping-Pong", "Wide" };
    NhMenu::addHeader (m, fonts, NhMenu::icoStereo, col::accent, "Stereo Mode", sn[jlimit (0, 3, (int) proc.prm.stereo->load())]);
    for (int i = 0; i < 4; ++i) m.addItem (100 + i, sn[i], true, (int) proc.prm.stereo->load() == i);
    m.addSeparator();
    PopupMenu midi;
    midi.addItem (1, "MIDI Learn" + (proc.ccForParam (pi) >= 0 ? "  (CC " + String (proc.ccForParam (pi)) + ")" : String()), true, proc.learnParam.load() == pi);
    if (proc.ccForParam (pi) >= 0) midi.addItem (2, "Clear MIDI");
    m.addSubMenu ("MIDI", midi);
    m.showMenuAsync (menuAt(), [this, pi, alive = Component::SafePointer<Component> (this)] (int r)
    {
        if (alive == nullptr) return;
        if (r >= 100) { proc.setParam ("stereo", (float) (r - 100)); proc.presetDirty = true; }
        else if (r == 1) proc.learnParam = pi;
        else if (r == 2) proc.clearMidiFor (pi);
        screen.invalidate(); repaint();
    });
}

void TimelessEditor::showMainMenu()
{
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    NhMenu::addHeader (m, fonts, NhMenu::icoAnalyzer, col::accent, "Timeless", "Legendary Delays");
    PopupMenu pres, mach, st, midi, size, gl;
    const auto& fp = TimelessProcessor::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i) pres.addItem (1 + i, fp[(size_t) i].name, true, proc.currentPreset.load() == i && ! proc.presetDirty.load());
    pres.addSeparator();
    pres.addItem (90, "Save Preset...");
    pres.addItem (91, "Load Preset...");
    for (int f = 0; f < tl::numFamilies; ++f)
    {
        mach.addSectionHeader (tl::familyName (f));
        for (int k = 0; k < tl::numMachines; ++k)
            if (tl::machine (k).family == f) mach.addItem (100 + k, tl::machine (k).name, true, (int) proc.prm.machine->load() == k);
    }
    static const char* sn[4] = { "Mono", "Stereo", "Ping-Pong", "Wide" };
    for (int i = 0; i < 4; ++i) st.addItem (120 + i, sn[i], true, (int) proc.prm.stereo->load() == i);
    midi.addItem (160, "Right-click a knob or button to learn", false, false);
    if (proc.learnParam.load() >= 0) midi.addItem (161, "Cancel MIDI Learn");
    midi.addItem (162, "Clear All MIDI");
    static const char* sz[3] = { "60 %", "75 %", "100 %" };
    const int defSz = nhsize::defaultIndex ("Timeless", 3);
    const int cur = nhsize::openIndex ("Timeless", proc.uiSizeIdx.load(), 3);
    PopupMenu defSizes;
    for (int i = 0; i < 3; ++i)
    {
        size.addItem (170 + i, String (sz[i]) + (i == defSz ? "  (Default)" : ""), true, cur == i);
        defSizes.addItem (nhsize::idDefault + i, sz[i], true, i == defSz);
    }
    size.addSeparator();
    size.addSubMenu ("Default Size", defSizes);     // taille des nouvelles fenêtres, commune à toutes les instances
    for (int i = 0; i < 4; ++i) gl.addItem (180 + i, String ((i + 1) * 25) + " %", true, proc.glowIdx.load() == i);
    m.addSubMenu ("Presets", pres);
    m.addSubMenu ("Machine", mach);
    m.addSubMenu ("Stereo Mode", st);
    {
        PopupMenu osm;
        static const char* on[3] = { "Off", "2X", "4X" };
        for (int i = 0; i < 3; ++i) osm.addItem (130 + i, on[i], true, (int) proc.prm.oversampling->load() == i);
        m.addSubMenu ("Oversampling", osm);
    }
    m.addItem (140, "Sync To Host Tempo", true, proc.prm.sync->load() > 0.5f);
    m.addItem (141, "Freeze (Infinite Repeat)", true, proc.prm.freeze->load() > 0.5f);
    m.addItem (142, "Trails When Bypassed", true, proc.prm.trails->load() > 0.5f);
    m.addItem (143, "Kill Dry (100 % Wet)", true, proc.prm.killDry->load() > 0.5f);
    m.addItem (144, "Feedback Invert", true, proc.prm.invert->load() > 0.5f);
    m.addSeparator();
    m.addSubMenu ("MIDI", midi);
    m.addSubMenu ("Plugin Size", size);
    m.addSubMenu ("Glow Intensity", gl);
    m.showMenuAsync (menuAt(), [this, alive = Component::SafePointer<Component> (this)] (int r)
    {
        if (alive == nullptr) return;
        if (r >= 1 && r < 90) proc.loadFactoryPreset (r - 1);
        else if (r == 90) savePreset();
        else if (r == 91) loadPreset();
        else if (r >= 100 && r < 100 + tl::numMachines) selectMachine (r - 100);
        else if (r >= 120 && r < 124) { proc.setParam ("stereo", (float) (r - 120)); proc.presetDirty = true; }
        else if (r >= 130 && r < 133) proc.setParam ("oversampling", (float) (r - 130));
        else if (r == 140) toggleParam ("sync");
        else if (r == 141) toggleParam ("freeze");
        else if (r == 142) toggleParam ("trails");
        else if (r == 143) toggleParam ("killDry");
        else if (r == 144) toggleParam ("invert");
        else if (r == 161) proc.learnParam = -1;
        else if (r == 162) for (auto& x : proc.ccMap) x = -1;
        else if (r >= 170 && r < 173) { proc.uiSizeIdx = r - 170; setScaleIndex (r - 170); }
        else if (r >= nhsize::idDefault && r < nhsize::idDefault + 3) { nhsize::setDefaultIndex ("Timeless", r - nhsize::idDefault); proc.uiSizeIdx = -1; setScaleIndex (r - nhsize::idDefault); }
        else if (r >= 180 && r < 184) proc.glowIdx = r - 180;
        screen.invalidate();
        repaint(); machines.repaint(); meters.repaint();
    });
}

// ------------------------------------------------------------------ anti-gel v2
void TimelessEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if ((void*) peer != lastPeer) { lastPeer = (void*) peer; repaint(); }
    lastRendererCheck = nowS();
   #if JUCE_WINDOWS
    if (peer != nullptr)
    {
        int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        if (sw < 0) sw = 0;
        if (peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
    }
   #endif
}

void TimelessEditor::trackHostWindow()
{
    if (auto* peer = getPeer())
    {
        void* handle = peer->getNativeHandle();
        if (handle != nullptr && ! hostLock.isAttachedTo (handle))
        {
            Component::SafePointer<Component> top (&peer->getComponent());
            hostLock.attach (handle, [top] { return top != nullptr ? top->getWidth() : 0; });
            hostLock.setMinimumSize (kW, kH);
            hostLock.setMaximumSize (kMaxW, kMaxH);
            hostLock.enforceNow();
        }
        if (getWidth() < kW - 2) hostLock.enforceNow();
    }
    else hostLock.detach();
}

void TimelessEditor::parentHierarchyChanged() { useSoftwareRenderer(); trackHostWindow(); }
void TimelessEditor::visibilityChanged()      { useSoftwareRenderer(); if (isShowing()) repaint(); }

void TimelessEditor::askRepaint (Rectangle<int> r)
{
    if (pendingSince <= 0.0) pendingSince = nowS();
    repaint (r);
}

// ------------------------------------------------------------------ 30 Hz
void TimelessEditor::timerCallback()
{
    const double t = nowS();
    if ((void*) getPeer() != lastPeer || t - lastRendererCheck > 1.0) { useSoftwareRenderer(); trackHostWindow(); }
    sizeKeeper.tick (*this, getWidth(), [this] { return scaleWidth (nhsize::openIndex ("Timeless", proc.uiSizeIdx.load(), 3)); }, [this] (int) { setScaleIndex (nhsize::openIndex ("Timeless", proc.uiSizeIdx.load(), 3)); });
    if (pendingSince > 0.0 && t - pendingSince > 1.5 && isShowing())
    {
        lastPeer = nullptr; useSoftwareRenderer(); repaint(); pendingSince = 0.0;
    }

    const int syncNow = proc.prm.sync->load() > 0.5f ? 1 : 0;
    if (syncNow != lastSync) attachTimeKnob();

    // changements de réglages (souris, automation, MIDI) -> ligne d'état
    auto& params = proc.getParameters();
    bool facade = false;
    const String nhStatus0 = status; const double nhStatusT0 = statusTime; const bool nhDirty0 = proc.presetDirty.load(); int nhChanged = 0;
    const int serial = proc.presetSerial.load(); const bool presetLoaded = serial != lastPresetSerial; lastPresetSerial = serial;
    for (int i = 0; i < params.size() && i < (int) lastVals.size(); ++i)
    {
        const float v = params[i]->getValue();
        if (std::abs (v - lastVals[(size_t) i]) > 1.0e-5f)
        {
            lastVals[(size_t) i] = v; ++nhChanged;
            auto* rp = dynamic_cast<RangedAudioParameter*> (params[i]);
            if (rp == nullptr) continue;
            const String id = rp->paramID;
            String txt = rp->getName (40).toUpperCase() + "  ";
            if (dynamic_cast<AudioParameterBool*> (rp) != nullptr) txt << (v > 0.5f ? "ON" : "OFF");
            else if (id == "drive") txt << dbStr (rp->convertFrom0to1 (v));
            else if (id == "machine") txt = String (tl::machine ((int) rp->convertFrom0to1 (v)).name).toUpperCase();
            else txt << rp->getCurrentValueAsText() << (rp->getLabel().isNotEmpty() ? " " + rp->getLabel() : String());
            if (id == "power") txt = v > 0.5f ? "TIMELESS ON" : "TIMELESS BYPASSED";
            showStatus (txt);
            screen.invalidate();
            if (id != "drive" && id != "mix" && id != "time" && id != "feedback" && id != "lowCut" && id != "highCut" && id != "mod" && id != "rate"
                && id != "age" && id != "duck" && id != "diffuse" && id != "spring") facade = true;
            if (id == "machine") machines.repaint();
            if (id != "power" && id != "oversampling") proc.presetDirty = true;
        }
    }
    if (nhChanged > 2 || presetLoaded)   // changement de preset (flèches, menu, A / B, MIDI) : le nom du preset, pas un réglage, ni étoile « modifié »
    {
        proc.presetDirty = nhDirty0;
        if (nowS () - nhStatusT0 < 0.15) { status = nhStatus0; statusTime = nhStatusT0; }   // message voulu juste avant (A / B…)
        else statusTime = -10.0;
    }
    if (std::abs (proc.hostBpm.load() - lastBpm) > 0.01) { lastBpm = proc.hostBpm.load(); facade = true; screen.invalidate(); }
    if (proc.glowIdx.load() != lastGlow) { lastGlow = proc.glowIdx.load(); facade = true; machines.repaint(); }
    if (facade) askRepaint (getLocalBounds());

    // MIDI Learn
    const int lp = proc.learnParam.load();
    if (lp >= 0) showStatus ("MIDI LEARN  " + proc.getParameters()[lp]->getName (40));
    const int ll = proc.lastLearnedCc.exchange (-1);
    if (ll >= 0)
    {
        const int pi = proc.ccMap[ll].load();
        if (pi >= 0) showStatus ("CC " + String (ll) + "  " + proc.getParameters()[pi]->getName (40));
    }

    const float na = t - statusTime < 2.5 && status.isNotEmpty() ? 1.0f : 0.0f;       // ligne d'état sans fondu ; ensuite le nom revient, jamais d'écran vide
    if (std::abs (na - statusAlpha) > 0.001f || (na > 0.0f && status != lastStatusDrawn)) { statusAlpha = na; lastStatusDrawn = status; askRepaint (pill().expanded (4).toNearestInt()); }
    const bool pw = proc.prm.power->load() > 0.5f;
    const float pg = pw ? jmin (1.0f, powerGlow + 0.45f) : jmax (0.0f, powerGlow - 0.28f);
    if (std::abs (pg - powerGlow) > 0.001f) { powerGlow = pg; askRepaint (powerRect().expanded (powerRect().getWidth()).toNearestInt()); }

    screen.tick();
    meters.tick();
    for (auto* k : { &driveKnob, &mixKnob, &timeKnob, &fbKnob, &lowKnob, &highKnob, &modKnob, &rateKnob, &ageKnob, &duckKnob, &diffKnob, &springKnob }) k->tick();
    pills.update();
}
