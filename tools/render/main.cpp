// Vérifications du moteur + captures de l'interface de Timeless (hors plugin) : tools/render
#include "PluginEditor.h"
#include <juce_dsp/juce_dsp.h>
#include <random>
#include <iostream>
using namespace juce;

//------------------------------------------------------------------ guitare de test : cordes pincées (Karplus-Strong), notes détachées
struct TestGuitar
{
    double fs; std::mt19937 rng { 7 }; std::uniform_real_distribution<double> u { -1.0, 1.0 };
    std::vector<double> str; size_t pos = 0; double lp = 0, t = 0, next = 0; int note = 0;
    explicit TestGuitar (double f) : fs (f) {}
    void pluck (double hz)
    {
        str.assign ((size_t) std::max (8.0, fs / hz), 0.0);
        for (auto& v : str) v = u (rng) * 0.5;
        pos = 0;
    }
    float next1()
    {
        static const double notes[8] = { 196.0, 246.9, 293.7, 392.0, 329.6, 293.7, 246.9, 220.0 };
        if (t >= next) { pluck (notes[note++ % 8]); next += note % 4 == 0 ? 1.0 : 0.25; }
        double y = 0;
        if (! str.empty())
        {
            const size_t i1 = (pos + 1) % str.size();
            y = str[pos];
            str[pos] = 0.996 * 0.5 * (str[pos] + str[i1]);
            pos = i1;
        }
        t += 1.0 / fs;
        return (float) (y * (t < 3.0 || std::fmod (t, 4.0) < 2.0 ? 1.0 : 0.0));     // silences : on entend les répétitions
    }
};

static void setP (TimelessProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static int gOs = 1;   // suréchantillonnage des tests : 0 OFF, 1 2X, 2 4X

static void snap (Component& c, const String& name, float scale)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    File out = File::getCurrentWorkingDirectory().getChildFile (name);
    out.deleteFile();
    FileOutputStream os (out); PNGImageFormat png; png.writeImageToStream (img, os);
    std::cout << "ecrit " << out.getFullPathName() << " (" << img.getWidth() << "x" << img.getHeight() << ")\n";
}

// énergie relative au-dessus d'une fréquence (filtre passe-haut du 1er ordre, simple indicateur de bande passante)
static double hfRatioDb (const std::vector<float>& x, double fs, double fc)
{
    const double a = std::exp (-2 * MathConstants<double>::pi * fc / fs);
    double hp = 0, x1 = 0, eh = 0, ea = 0;
    for (float v : x) { hp = a * (hp + v - x1); x1 = v; eh += hp * hp; ea += (double) v * v; }
    return 10 * std::log10 ((eh + 1e-30) / (ea + 1e-30));
}

//------------------------------------------------------------------ analyse de qualité (tools/render analyse)
// niveau (dB) d'un sinus de fréquence f dans une fenêtre du signal (projection, fenêtre de Hann)
static double toneDb (const std::vector<float>& y, size_t a, size_t n, double f, double fs)
{
    double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n && a + i < y.size(); ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2 * MathConstants<double>::pi * (double) i / (double) n);
        const double ph = 2 * MathConstants<double>::pi * f * (double) (a + i) / fs;
        re += y[a + i] * h * std::cos (ph); im += y[a + i] * h * std::sin (ph); w += h;
    }
    return 20 * std::log10 (2.0 * std::sqrt (re * re + im * im) / w + 1e-12);
}

// perte par répétition : salve de sinus, feedback 80 %, temps fractionnaire (300,37 ms)
static double lossPerRepeat (int m, double f, double fs, int B)
{
    TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
    setP (p, "machine", (float) m); setP (p, "time", 300.37f); setP (p, "feedback", 80.0f); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f);
    setP (p, "age", 0.0f); setP (p, "mod", 0.0f); setP (p, "highCut", 20000.0f);
    p.prepareToPlay (fs, B);
    MidiBuffer midi; AudioBuffer<float> buf (2, B); std::vector<float> out;
    const int burst = (int) (0.12 * fs);
    for (int k = 0; k < (int) (2.4 * fs / B); ++k)
    {
        for (int i = 0; i < B; ++i) { const int n = k * B + i; const float v = n < burst ? (float) (0.1 * std::sin (2 * MathConstants<double>::pi * f * n / fs)) : 0.0f; buf.setSample (0, i, v); buf.setSample (1, i, v); }
        p.processBlock (buf, midi);
        for (int i = 0; i < B; ++i) out.push_back (buf.getSample (0, i));
    }
    const size_t T = (size_t) std::lround (0.30037 * fs), n = (size_t) (0.08 * fs);
    const double l1 = toneDb (out, T + (size_t) (0.02 * fs), n, f, fs), l5 = toneDb (out, 5 * T + (size_t) (0.02 * fs), n, f, fs);
    return (l5 - l1) / 4.0;
}

// énergie hors harmoniques (repliement + bruit) d'un sinus saturé, relative au fondamental
static double aliasDb (int m, double f0, float drive, double fs, int B)
{
    TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
    setP (p, "machine", (float) m); setP (p, "time", 50.0f); setP (p, "feedback", 60.0f); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f);
    setP (p, "age", 0.0f); setP (p, "mod", 0.0f); setP (p, "drive", drive);
    p.prepareToPlay (fs, B);
    MidiBuffer midi; AudioBuffer<float> buf (2, B); std::vector<float> out;
    for (int k = 0; k < (int) (2.0 * fs / B); ++k)
    {
        for (int i = 0; i < B; ++i) { const int n = k * B + i; const float v = (float) (0.5 * std::sin (2 * MathConstants<double>::pi * f0 * n / fs)); buf.setSample (0, i, v); buf.setSample (1, i, v); }
        p.processBlock (buf, midi);
        for (int i = 0; i < B; ++i) out.push_back (buf.getSample (0, i));
    }
    const int order = 15, N = 1 << order;
    dsp::FFT fft (order);
    std::vector<float> x ((size_t) N * 2, 0.0f);
    const size_t off = out.size() - (size_t) N;
    for (int i = 0; i < N; ++i)
    {
        const double w = 0.35875 - 0.48829 * std::cos (2 * MathConstants<double>::pi * i / N) + 0.14128 * std::cos (4 * MathConstants<double>::pi * i / N) - 0.01168 * std::cos (6 * MathConstants<double>::pi * i / N);
        x[(size_t) i] = (float) (out[off + (size_t) i] * w);
    }
    fft.performFrequencyOnlyForwardTransform (x.data());
    const double bin = fs / N; double fund = 0, alias = 0; std::vector<std::pair<double,double>> dbg;
    for (int k = (int) (20 / bin); k < N / 2; ++k)
    {
        const double fk = k * bin, pw = (double) x[(size_t) k] * x[(size_t) k];
        const double hn = fk / f0, d = std::abs (hn - std::round (hn)) * f0;
        if (std::abs (fk - f0) < 8 * bin) fund += pw;
        else if (d > 8 * bin) { alias += pw; if (getenv ("TL_DBG")) dbg.push_back ({ pw, fk }); }
    }
    if (getenv ("TL_DBG")) { std::sort (dbg.rbegin(), dbg.rend()); for (size_t i = 0; i < 6 && i < dbg.size(); ++i) std::cout << "      raie " << dbg[i].second << " Hz " << 10 * std::log10 (dbg[i].first / fund) << " dB\n"; }
    return 10 * std::log10 (alias / fund + 1e-30);
}

static void analyse()
{
    const double fs = 48000.0; const int B = 256;
    std::cout << "== Perte par repetition (dB), temps fractionnaire, feedback 80 % ==\n";
    for (int m = 0; m < tl::numMachines; ++m)
        std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16) << " 1 kHz " << String (lossPerRepeat (m, 1000.0, fs, B), 2)
                  << "   10 kHz " << String (lossPerRepeat (m, 10000.0, fs, B), 2) << "\n";
    std::cout << "== Repliement + bruit hors harmoniques (dB / fondamental), sinus 3,1 kHz pousse ==\n";
    for (int m = 0; m < tl::numMachines; ++m)
        std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16) << " drive 0 dB " << String (aliasDb (m, 3100.0, 0.0f, fs, B), 1)
                  << "   drive +18 dB " << String (aliasDb (m, 3100.0, 18.0f, fs, B), 1) << "\n";
}


//------------------------------------------------------------------ nouveautés 1.1.1 : souffle, ressort, diffusion, changement de suréchantillonnage
static void extras()
{
    const double fs = 48000.0; const int B = 256; MidiBuffer midi;
    std::cout << "== Souffle de fond (sans signal, AGE 25 %), selon le suréchantillonnage ==\n";
    for (int m : { (int) tl::mSpace, (int) tl::mMemory, (int) tl::mCompact })
    {
        std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16);
        for (int o = 0; o < 3; ++o)
        {
            TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) o);
            setP (p, "machine", (float) m); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f); setP (p, "feedback", 40.0f);
            p.prepareToPlay (fs, B);
            AudioBuffer<float> buf (2, B); double e = 0; int cnt = 0;
            for (int k = 0; k < (int) (3.0 * fs / B); ++k)
            {
                buf.clear(); p.processBlock (buf, midi);
                if (k > (int) (1.0 * fs / B)) for (int i = 0; i < B; ++i) { e += (double) buf.getSample (0, i) * buf.getSample (0, i); ++cnt; }
            }
            std::cout << "  " << (o == 0 ? "OFF " : o == 1 ? "2X " : "4X ") << String (10 * std::log10 (e / cnt + 1e-30), 1) << " dBFS";
        }
        std::cout << "\n";
    }
    std::cout << "== Ressort (Spring 100 %, Kill Dry, feedback 0) : RT60 et stabilite ==\n";
    {
        TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B);
        setP (p, "machine", (float) tl::mSpace); setP (p, "spring", 100.0f); setP (p, "feedback", 0.0f); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f);
        setP (p, "h1", 0); setP (p, "h2", 0); setP (p, "h3", 1); setP (p, "time", 2000.0f);
        p.prepareToPlay (fs, B);
        AudioBuffer<float> buf (2, B); std::vector<float> out;
        for (int k = 0; k < (int) (8.0 * fs / B); ++k)
        {
            buf.clear(); if (k == 0) { buf.setSample (0, 0, 0.8f); buf.setSample (1, 0, 0.8f); }
            p.processBlock (buf, midi);
            for (int i = 0; i < B; ++i) out.push_back (buf.getSample (0, i));
        }
        // énergie par tranches de 50 ms jusqu'à 1,9 s (avant l'écho de 2 s)
        double e0 = -1, t60 = -1; bool nan = false;
        for (size_t i = 0; i < out.size(); ++i) if (! std::isfinite (out[i])) nan = true;
        std::vector<double> sl;
        for (int w = 0; w < 38; ++w) { double e = 0; for (int i = 0; i < (int) (0.05 * fs); ++i) { const double v = out[(size_t) (w * 0.05 * fs) + (size_t) i]; e += v * v; } sl.push_back (10 * std::log10 (e + 1e-30)); }
        e0 = *std::max_element (sl.begin(), sl.end());
        for (int w = 0; w < 38; ++w) if (sl[(size_t) w] < e0 - 30.0 && t60 < 0) t60 = 2.0 * w * 0.05;   // -30 dB x 2
        std::cout << "  RT60 ~ " << String (t60, 2) << " s" << (nan ? "  NaN !" : "") << "\n";
    }
    std::cout << "== Diffusion : le niveau des repetitions ne change pas (sinus 1 kHz, fb 80 %) ==\n";
    for (float d : { 0.0f, 50.0f, 100.0f })
    {
        TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
        setP (p, "machine", (float) tl::mUltra); setP (p, "mod", 0.0f); setP (p, "feedback", 80.0f); setP (p, "diffuse", d);
        setP (p, "time", 300.0f); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f);
        p.prepareToPlay (fs, B);
        AudioBuffer<float> buf (2, B); double e = 0, ein = 0;
        for (int k = 0; k < (int) (4.0 * fs / B); ++k)
        {
            for (int i = 0; i < B; ++i) { const int nn = k * B + i; const float v = nn < (int) (0.1 * fs) ? (float) (0.2 * std::sin (2 * MathConstants<double>::pi * 1000.0 * nn / fs)) : 0.0f; buf.setSample (0, i, v); buf.setSample (1, i, v); ein += v * v; }
            p.processBlock (buf, midi);
            for (int i = 0; i < B; ++i) e += (double) buf.getSample (0, i) * buf.getSample (0, i);
        }
        std::cout << "  Diffuse " << String ((int) d).paddedLeft (' ', 3) << " %  energie de l'echo " << String (10 * std::log10 (e / ein), 2) << " dB\n";
    }
    std::cout << "== Changement de suréchantillonnage en lecture : saut maximal entre deux echantillons ==\n";
    {
        TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", 1.0f);
        setP (p, "machine", (float) tl::mUltra); setP (p, "mix", 50.0f);
        p.prepareToPlay (fs, B);
        AudioBuffer<float> buf (2, B); double ph = 0, worst = 0, prev = 0;
        for (int k = 0; k < (int) (3.0 * fs / B); ++k)
        {
            if (k == 200) setP (p, "oversampling", 2.0f);
            if (k == 400) setP (p, "oversampling", 0.0f);
            for (int i = 0; i < B; ++i) { const float v = (float) (0.3 * std::sin (ph)); ph += 2 * MathConstants<double>::pi * 220.0 / fs; buf.setSample (0, i, v); buf.setSample (1, i, v); }
            p.processBlock (buf, midi);
            for (int i = 0; i < B; ++i) { const double v = buf.getSample (0, i); if (k > 10 && std::abs (v - prev) > worst) { worst = std::abs (v - prev); std::cout << "   k=" << k << " i=" << i << " d=" << worst << "\n"; } prev = v; }
        }
        std::cout << "  saut max " << String (worst, 4) << " (sinus 220 Hz a 0,3 : pente naturelle " << String (0.3 * 2 * MathConstants<double>::pi * 220.0 / fs * 1.5, 4) << ")\n";
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    for (int a = 1; a < argc; ++a) if (String (argv[a]).startsWith ("os=")) gOs = String (argv[a]).getTrailingIntValue();
    if (argc > 1 && String (argv[1]) == "analyse") { analyse(); return 0; }
    if (argc > 1 && String (argv[1]) == "extras") { extras(); return 0; }
    const bool shotsOnly = argc > 1 && String (argv[1]) == "shots";
    const double fs = 48000.0; const int B = 256;
    MidiBuffer midi;

    if (! shotsOnly)
    {
        //-------------------------------------------------------------- 1. réponse impulsionnelle de chaque machine (1 passage)
        std::cout << "== Impulsion, TIME 300 ms, feedback 0, 100 % wet ==\n";
        for (int m = 0; m < tl::numMachines; ++m)
        {
            TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
            setP (p, "machine", (float) m); setP (p, "time", 300.0f); setP (p, "feedback", 0.0f); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f);
            setP (p, "age", 0.0f); setP (p, "mod", 0.0f);
            if (tl::machine (m).heads > 1) { setP (p, "h1", 0); setP (p, "h2", 0); setP (p, "h3", tl::machine (m).heads == 3 ? 1.0f : 0.0f); setP (p, "h4", tl::machine (m).heads == 4 ? 1.0f : 0.0f); }
            p.prepareToPlay (fs, B);
            AudioBuffer<float> buf (2, B); std::vector<float> out;
            for (int k = 0; k < (int) (0.6 * fs / B); ++k)
            {
                buf.clear(); if (k == 0) { buf.setSample (0, 0, 0.5f); buf.setSample (1, 0, 0.5f); }
                p.processBlock (buf, midi);
                for (int i = 0; i < B; ++i) out.push_back (buf.getSample (0, i));
            }
            int pk = 0; for (int i = 0; i < (int) out.size(); ++i) if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) pk])) pk = i;
            double e = 0; for (int i = pk - 200; i < pk + 2000 && i < (int) out.size(); ++i) if (i >= 0) e += (double) out[(size_t) i] * out[(size_t) i];
            std::vector<float> seg (out.begin() + jmax (0, pk - 200), out.begin() + jmin ((int) out.size(), pk + 2000));
            std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16) << " retard " << String (1000.0 * pk / fs, 2) << " ms  energie " << String (10 * std::log10 (e / 0.25 + 1e-30), 1)
                      << " dB  aigus > 5 kHz " << String (hfRatioDb (seg, fs, 5000.0), 1) << " dB\n";
        }

        //-------------------------------------------------------------- 1 bis. niveau d'un sinus 1 kHz -12 dBFS (le compander doit rendre l'unité)
        std::cout << "== Sinus 1 kHz -12 dBFS, 1 passage : niveau de l'echo ==\n";
        for (int m = 0; m < tl::numMachines; ++m)
        {
            TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
            setP (p, "machine", (float) m); setP (p, "time", 100.0f); setP (p, "feedback", 0.0f); setP (p, "mix", 100.0f); setP (p, "killDry", 1.0f);
            setP (p, "age", 0.0f); setP (p, "mod", 0.0f);
            p.prepareToPlay (fs, B);
            AudioBuffer<float> buf (2, B); double e = 0; int cnt = 0; double ph = 0;
            for (int k = 0; k < (int) (1.0 * fs / B); ++k)
            {
                for (int i = 0; i < B; ++i) { const float v = (float) (0.2512 * std::sin (ph)); ph += 2 * MathConstants<double>::pi * 1000.0 / fs; buf.setSample (0, i, v); buf.setSample (1, i, v); }
                p.processBlock (buf, midi);
                if (k > (int) (0.5 * fs / B)) for (int i = 0; i < B; ++i) { e += (double) buf.getSample (0, i) * buf.getSample (0, i); ++cnt; }
            }
            std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16) << " " << String (10 * std::log10 (e / cnt / (0.2512 * 0.2512 * 0.5)), 2) << " dB\n";
        }

        //-------------------------------------------------------------- 2. stabilité : feedback 120 %, bruit puis 12 s, toutes machines, tous modes stéréo
        std::cout << "== Stabilite (feedback 120 %, 12 s) ==\n";
        for (int m = 0; m < tl::numMachines; ++m)
        {
            float worst = 0; bool nan = false;
            for (int st = 0; st < 4; ++st)
            {
                TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
                setP (p, "machine", (float) m); setP (p, "time", 180.0f); setP (p, "feedback", 120.0f); setP (p, "mix", 100.0f); setP (p, "stereo", (float) st);
                setP (p, "h1", 1); setP (p, "h2", 1); setP (p, "h3", 1); setP (p, "h4", 1);
                p.prepareToPlay (fs, B);
                AudioBuffer<float> buf (2, B); std::mt19937 r (3); std::normal_distribution<float> nd (0.0f, 0.3f);
                for (int k = 0; k < (int) (12 * fs / B); ++k)
                {
                    for (int i = 0; i < B; ++i) { const float v = k < 40 ? nd (r) : 0.0f; buf.setSample (0, i, v); buf.setSample (1, i, v); }
                    if (k == 200) setP (p, "time", 40.0f);                    // grand saut de temps en pleine oscillation
                    p.processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < B; ++i) { const float v = buf.getSample (c, i); if (! std::isfinite (v)) nan = true; worst = jmax (worst, std::abs (v)); }
                }
            }
            std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16) << " crete max " << String (Decibels::gainToDecibels (worst), 1) << " dBFS" << (nan ? "  NaN !" : "") << "\n";
        }

        //-------------------------------------------------------------- 3. charge processeur
        std::cout << "== Charge processeur (48 kHz stereo, 4 tetes, modulation) ==\n";
        for (int m = 0; m < tl::numMachines; ++m)
        {
            TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
            setP (p, "machine", (float) m); setP (p, "h1", 1); setP (p, "h2", 1); setP (p, "h3", 1); setP (p, "h4", 1); setP (p, "duck", 50.0f);
            p.prepareToPlay (fs, B);
            TestGuitar gt (fs); AudioBuffer<float> buf (2, B);
            const double t0 = Time::getMillisecondCounterHiRes();
            for (int k = 0; k < (int) (10 * fs / B); ++k)
            {
                for (int i = 0; i < B; ++i) { const float v = gt.next1(); buf.setSample (0, i, v); buf.setSample (1, i, v); }
                p.processBlock (buf, midi);
            }
            std::cout << "  " << String (tl::machine (m).name).paddedRight (' ', 16) << " " << String ((Time::getMillisecondCounterHiRes() - t0) / 100.0, 2) << " %\n";
        }

        //-------------------------------------------------------------- 4. bypass : sortie = entrée exacte (TRAILS coupé)
        {
            TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
            setP (p, "power", 0.0f); setP (p, "trails", 0.0f); p.prepareToPlay (fs, B);
            AudioBuffer<float> buf (2, B); double diff = 0;
            for (int k = 0; k < 400; ++k)
            {
                for (int i = 0; i < B; ++i) { const float v = (float) std::sin (0.05 * (k * B + i)); buf.setSample (0, i, v); buf.setSample (1, i, v); }
                AudioBuffer<float> ref; ref.makeCopyOf (buf);
                p.processBlock (buf, midi);
                if (k > 20) for (int i = 0; i < B; ++i) diff = jmax (diff, (double) std::abs (buf.getSample (0, i) - ref.getSample (0, i)));
            }
            std::cout << "Bypass : ecart max " << String (Decibels::gainToDecibels ((float) diff + 1e-12f), 1) << " dB\n";
        }
    }

    //-------------------------------------------------------------- 5. captures
    auto shot = [&] (int preset, const String& name, std::function<void (TimelessProcessor&)> tweak)
    {
        TimelessProcessor p; p.setPlayConfigDetails (2, 2, fs, B); setP (p, "oversampling", (float) gOs);
        p.loadFactoryPreset (preset);
        if (tweak) tweak (p);
        p.prepareToPlay (fs, B);
        TimelessEditor ed (p); ed.setSize (960, 540);
        TestGuitar gt (fs); AudioBuffer<float> buf (2, B);
        for (int k = 0; k < (int) (6.5 * fs / B); ++k)
        {
            for (int i = 0; i < B; ++i) { const float v = gt.next1() * 0.7f; buf.setSample (0, i, v); buf.setSample (1, i, v); }
            p.processBlock (buf, midi);
            if (k % 6 == 0) ed.timerCallback();
        }
        for (int i = 0; i < 4; ++i) ed.timerCallback();
        ed.statusTime = -10; ed.statusAlpha = 0;
        snap (ed, name, 2.0f);
        if (name == "timeless_space_tape.png") { ed.showStatus ("FEEDBACK  72.0 %"); ed.statusAlpha = 1.0f; snap (ed, "timeless_status.png", 2.0f); }
    };
    shot (1, "timeless_space_tape.png", {});
    shot (8, "timeless_memory_lane.png", {});
    shot (6, "timeless_drum_echo.png", {});
    shot (18, "timeless_ping_pong.png", {});
    return 0;
}
