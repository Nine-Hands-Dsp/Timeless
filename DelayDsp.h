#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

//==============================================================================
//  Timeless (NINE HANDS | DSP) : moteur de delay à 12 machines
//  bande, tambour magnétique, BBD et numériques ; ressort et diffusion en option
//==============================================================================
namespace tl
{
    constexpr double kPi = 3.14159265358979323846;
    inline double dbToGain (double d) { return std::pow (10.0, d / 20.0); }
    inline double gainToDb (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }

    enum Kind { kTape = 0, kDrum, kBbd, kDigital };
    enum Family { famTape = 0, famBbd, famPedal, famRack, numFamilies };
    inline const char* familyName (int f)
    {
        static const char* n[numFamilies] = { "TAPE & DRUM", "ANALOG BBD", "DIGITAL PEDAL", "STUDIO RACK" };
        return n[std::clamp (f, 0, numFamilies - 1)];
    }

    //------------------------------------------------------------------ fiche de chaque machine
    struct Machine
    {
        const char* name;      // nom affiché
        const char* ref;       // machine d'origine
        const char* year;
        const char* type;      // ligne technique courte
        const char* hint;      // description d'une ligne
        int family; Kind kind;
        int heads; float ratio[4];             // têtes de lecture (bande / tambour), en fraction de TIME
        double lpHz, hpHz;                     // bande passante d'un passage
        double bumpHz, bumpDb, bumpQ;          // bosse de tête / résonance grave
        double presHz, presDb;                 // présence du préampli
        double preDrive;                       // saturation du préampli (0 = propre)
        double loopDrive, asym;                // saturation dans la boucle
        double wow, wowHz, flutter, flutterHz; // fluctuations (fraction du temps)
        double lfoMs, lfoHz; int lfoShape;     // modulation type chorus (ms), 0 sinus, 1 triangle
        double noiseDb;                        // souffle / bruit d'horloge
        int bbdStages; double bbdBw;           // BBD : étages, bande passante = bbdBw x fréquence d'horloge
        bool compander;                        // compresseur / expanseur 2:1
        int bits;                              // convertisseurs (0 = transparents)
        bool glide;                            // changement de temps : glissé (analogique) ou fondu (numérique)
        int maxMs;                             // plage d'origine (affichée)
    };

    enum MachineId { mSpace = 0, mPlex, mDrum, mMemory, mBucket, mCarbon, mCompact, mDynamic, mRack42, mBritish, mEighties, mUltra, numMachines };

    inline const Machine& machine (int i)
    {
        static const Machine m[numMachines] = {
            //  name            ref                                 year    type                                hint
            { "Space Tape",     "",         "1974", "TAPE  \xc2\xb7  3 HEADS",           "Warm multi-head tape, wow & flutter, runaway self-oscillation",
              famTape, kTape, 3, { 1.0f / 3, 2.0f / 3, 1.0f, 0 },
              5800, 85, 110, 2.5, 0.9, 3000, 0.0, 0.35, 1.7, 0.18,
              0.0019, 0.55, 0.00075, 6.8, 0, 0, 0, -68, 0, 0, false, 0, true, 531 },
            { "Plex Tape",      "",            "1970", "TAPE  \xc2\xb7  FET PREAMP",         "Single-head tape with the famous preamp sparkle and slapback",
              famTape, kTape, 1, { 1.0f, 0, 0, 0 },
              7200, 60, 95, 1.6, 0.8, 3200, 2.0, 0.7, 1.35, 0.25,
              0.0013, 0.45, 0.0006, 9.5, 0, 0, 0, -70, 0, 0, false, 0, true, 750 },
            { "Drum Echo",      "",                 "1961", "MAGNETIC DRUM  \xc2\xb7  4 HEADS",  "Tube preamp, 4 heads on a spinning drum, dark swirling repeats",
              famTape, kDrum, 4, { 0.25f, 0.5f, 0.75f, 1.0f },
              4400, 120, 160, 1.8, 0.8, 2500, 0.0, 0.55, 1.9, 0.3,
              0.0007, 2.6, 0.0004, 12.0, 0, 0, 0, -66, 0, 0, false, 0, true, 300 },
            { "Memory Lane",    "","1976", "BBD  \xc2\xb7  8192 STAGES  \xc2\xb7  COMPANDER", "Lush analog echo with chorus / vibrato, gets darker as it gets longer",
              famBbd, kBbd, 1, { 1.0f, 0, 0, 0 },
              4200, 45, 120, 0.8, 0.7, 3000, 0.0, 0.25, 1.4, 0.12,
              0, 0, 0.00012, 30.0, 3.2, 0.9, 1, -76, 8192, 0.30, true, 0, true, 550 },
            { "Bucket 300",     "",                        "1981", "BBD  \xc2\xb7  4096 STAGES  \xc2\xb7  300 MS",    "Short, warm and round analog repeats, the slapback king",
              famBbd, kBbd, 1, { 1.0f, 0, 0, 0 },
              3400, 70, 140, 1.0, 0.7, 3000, 0.0, 0.2, 1.3, 0.1,
              0, 0, 0.0001, 25.0, 0.6, 0.5, 0, -74, 4096, 0.30, false, 0, true, 300 },
            { "Green Copy",     "",                  "2008", "BBD  \xc2\xb7  600 MS  \xc2\xb7  MOD",        "Dark modern analog delay with slow triangle modulation",
              famBbd, kBbd, 1, { 1.0f, 0, 0, 0 },
              3000, 55, 110, 1.2, 0.7, 3000, 0.0, 0.2, 1.5, 0.12,
              0, 0, 0.0001, 28.0, 2.4, 1.2, 1, -74, 8192, 0.30, true, 0, true, 600 },
            { "Compact Digital","",                        "1986", "DIGITAL  \xc2\xb7  12 BIT  \xc2\xb7  800 MS",  "Clean, bright and precise: the stage digital delay",
              famPedal, kDigital, 1, { 1.0f, 0, 0, 0 },
              7000, 40, 0, 0.0, 0.7, 3000, 0.0, 0.0, 0.7, 0.0,
              0, 0, 0, 0, 0.5, 0.6, 0, -86, 0, 0, false, 12, false, 800 },
            { "Dynamic Digital","",               "1985", "DIGITAL  \xc2\xb7  16 BIT  \xc2\xb7  DYNAMIC DELAY", "Studio-clean full band repeats, made to duck under the playing",
              famRack, kDigital, 1, { 1.0f, 0, 0, 0 },
              19000, 20, 0, 0.0, 0.7, 3000, 0.0, 0.0, 0.7, 0.0,
              0, 0, 0, 0, 1.6, 0.9, 0, -96, 0, 0, false, 16, false, 2000 },
            { "Rack 42",        "",                    "1981", "DIGITAL  \xc2\xb7  VCO  \xc2\xb7  FB INVERT",   "Gritty, characterful early digital, the vocal slapback of the studios",
              famRack, kDigital, 1, { 1.0f, 0, 0, 0 },
              11500, 35, 0, 0.0, 0.7, 4000, 0.8, 0.06, 0.9, 0.05,
              0, 0, 0, 0, 2.2, 0.6, 1, -82, 0, 0, false, 12, false, 2400 },
            { "British Digital","",                   "1978", "DIGITAL  \xc2\xb7  18 kHz  \xc2\xb7  CONSTANT BW", "Crisp, solid and wide: the broadcast-grade studio delay",
              famRack, kDigital, 1, { 1.0f, 0, 0, 0 },
              18000, 20, 0, 0.0, 0.7, 3000, 0.0, 0.1, 0.8, 0.02,
              0, 0, 0, 0, 0.9, 0.5, 0, -90, 0, 0, false, 14, false, 1600 },
            { "Eighties Rack",  "",                  "1983", "DIGITAL  \xc2\xb7  12 BIT COMPANDED  \xc2\xb7  17 kHz", "Warm digital with analog LFO, the wet / dry / wet lead sound",
              famRack, kDigital, 1, { 1.0f, 0, 0, 0 },
              17000, 25, 0, 0.0, 0.7, 2500, 0.6, 0.08, 1.0, 0.06,
              0, 0, 0, 0, 2.6, 0.8, 0, -88, 0, 0, false, 13, false, 1500 },
            { "Ultra Mod",      "",                   "1986", "DIGITAL  \xc2\xb7  PRISTINE  \xc2\xb7  STEREO MOD",   "Pristine stereo delay with smooth detuned modulation",
              famRack, kDigital, 1, { 1.0f, 0, 0, 0 },
              20000, 15, 0, 0.0, 0.7, 3000, 0.0, 0.0, 0.6, 0.0,
              0, 0, 0, 0, 3.0, 0.45, 0, -110, 0, 0, false, 0, false, 2000 },
        };
        return m[std::clamp (i, 0, numMachines - 1)];
    }

    // valeurs de notes de la synchro (en noires)
    inline int numNotes() { return 14; }
    inline const char* noteName (int i)
    {
        static const char* n[14] = { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1/1" };
        return n[std::clamp (i, 0, 13)];
    }
    inline double noteBeats (int i)
    {
        static const double b[14] = { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 4.0 / 3.0, 2.0, 3.0, 4.0 };
        return b[std::clamp (i, 0, 13)];
    }

    //------------------------------------------------------------------ filtre à variables d'état (TPT, Zavalishin) : stable sous modulation
    struct Svf
    {
        double g = 0, k = 1.414, a1 = 0, a2 = 0, a3 = 0, m0 = 0, m1 = 0, m2 = 1, ic1 = 0, ic2 = 0;
        void reset() { ic1 = ic2 = 0; }
        void setup (double fs, double f, double q)
        {
            f = std::clamp (f, 5.0, 0.49 * fs);
            g = std::tan (kPi * f / fs); k = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void lp (double fs, double f, double q) { setup (fs, f, q); m0 = 0; m1 = 0; m2 = 1; }
        void hp (double fs, double f, double q) { setup (fs, f, q); m0 = 1; m1 = -k; m2 = -1; }
        void bell (double fs, double f, double q, double db)
        {
            const double A = std::pow (10.0, db / 40.0);
            f = std::clamp (f, 5.0, 0.49 * fs);
            g = std::tan (kPi * f / fs); k = 1.0 / (q * A);
            a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
            m0 = 1; m1 = k * (A * A - 1.0); m2 = 0;
        }
        inline double process (double v0)
        {
            const double v3 = v0 - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            return m0 * v0 + m1 * v1 + m2 * v2;
        }
        // module de la réponse (pour l'affichage)
        double mag (double fs, double f) const
        {
            const double w = 2.0 * kPi * f / fs;
            // transformée bilinéaire : s = (1/g') * (z-1)/(z+1) avec g = tan(w0/2) ; réponse analogique équivalente
            const double sIm = std::tan (w * 0.5) / g;               // s = j * sIm (fréquence normalisée)
            // H(s) = m0 + m1 * (s / (s^2 + k s + 1)) + m2 * (1 / (s^2 + k s + 1)) avec s normalisé (bp = s/den, lp = 1/den)
            const double dRe = 1.0 - sIm * sIm, dIm = k * sIm;
            const double den = dRe * dRe + dIm * dIm;
            // bp = j sIm / (dRe + j dIm) ; lp = 1 / (dRe + j dIm)
            const double bpRe = (sIm * dIm) / den, bpIm = (sIm * dRe) / den;
            const double lpRe = dRe / den, lpIm = -dIm / den;
            const double re = m0 + m1 * bpRe + m2 * lpRe, im = m1 * bpIm + m2 * lpIm;
            return std::sqrt (re * re + im * im);
        }
    };

    //------------------------------------------------------------------ tanh avec anti-repliement (ADAA d'ordre 1)
    struct AdaaTanh
    {
        double x1 = 0, F1 = 0;
        static double logcosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
        void reset() { x1 = 0; F1 = 0; }
        inline double process (double x)
        {
            const double F = logcosh (x), d = x - x1;
            const double y = std::abs (d) < 1.0e-6 ? std::tanh (0.5 * (x + x1)) : (F - F1) / d;
            x1 = x; F1 = F;
            return y;
        }
    };

    // saturation réglable : y = sat(drive * (x + biais)) / drive, centrée (biais asymétrique = harmoniques paires)
    struct Saturator
    {
        AdaaTanh t; double drive = 1, bias = 0, off = 0;
        void set (double d, double asym)
        {
            drive = std::max (0.05, d);
            if (asym != bias) { bias = asym; off = std::tanh (bias); reset(); }
        }
        // état initial au repos (entrée nulle) : aucun clic au démarrage
        void reset() { t.x1 = bias; t.F1 = AdaaTanh::logcosh (bias); }
        inline double process (double x) { return (t.process (drive * x + bias) - off) / drive; }
    };

    // écrêtage des convertisseurs numériques : rigoureusement linéaire jusqu'à 0,8 (aucune coloration des répétitions),
    // puis genou doux jusqu'au plafond de 1,0 (0 dBFS), continu en valeur et en pente
    inline double digitalClip (double x)
    {
        const double a = std::abs (x);
        if (a <= 0.8) return x;
        const double y = 0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2);
        return x < 0 ? -y : y;
    }

    // entrée analogique d'un appareil numérique (avant son filtre anti-repliement) : même courbe que digitalClip,
    // calculée en ADAA dès qu'elle sort de la zone linéaire ; strictement transparente en dessous
    struct FrontEndClip
    {
        // Strictement transparent tant que le signal reste sous le genou. Dès qu'il l'approche, passage en ADAA
        // (sans repliement), avec un fondu de 64 échantillons entre les deux voies ; retour au mode transparent
        // seulement après 0,5 s sous 0,6 (hystérésis longue : jamais de va-et-vient qui moduler le son).
        double x1 = 0, F1 = 0, mix = 0; int quiet = 0; bool adaa = false;
        static double F (double x)
        {
            const double a = std::abs (x);
            if (a <= 0.8) return 0.5 * a * a;
            return 0.8 * a + 0.04 * AdaaTanh::logcosh ((a - 0.8) / 0.2) - 0.32;
        }
        void reset() { x1 = 0; F1 = 0; quiet = 0; adaa = false; mix = 0; }
        inline double process (double x, int holdSamples)
        {
            const double a = std::abs (x);
            if (a > 0.72) { adaa = true; quiet = 0; }
            else if (adaa && a < 0.6) { if (++quiet > holdSamples) adaa = false; }
            else quiet = 0;
            const double Fx = F (x), d = x - x1;
            const double ya = std::abs (d) < 1.0e-6 ? digitalClip (0.5 * (x + x1)) : (Fx - F1) / d;
            x1 = x; F1 = Fx;
            const double tgt = adaa ? 1.0 : 0.0;
            if (mix != tgt) mix = tgt > mix ? std::min (tgt, mix + 1.0 / 64.0) : std::max (tgt, mix - 1.0 / 64.0);
            return mix <= 0.0 ? x : mix >= 1.0 ? ya : x + mix * (ya - x);
        }
    };

    // convertisseurs « compandés » à gain variable : le pas de quantification suit le niveau
    // le grain reste sous le signal au lieu d'un plancher fixe
    inline bool gainRanging (int m) { return m == mRack42 || m == mEighties; }

    //------------------------------------------------------------------ bruit (xorshift) : blanc et rose léger
    struct Noise
    {
        uint32_t s = 22222u;
        inline double white() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s * (2.0 / 4294967296.0) - 1.0; }
    };

    // fluctuations lentes et aléatoires (wow, dérive) : bruit filtré deux fois
    struct Drift
    {
        Noise n; double a = 0, y1 = 0, y2 = 0;
        void set (double fs, double hz, uint32_t seed) { a = 1.0 - std::exp (-2.0 * kPi * hz / fs); n.s = seed; }
        inline double next() { y1 += a * (n.white() * 1.8 - y1); y2 += a * (y1 - y2); return y2 * 3.0; }
    };

    //------------------------------------------------------------------ ligne de retard (interpolation d'Hermite, double précision)
    struct Line
    {
        std::vector<float> b; int size = 0, w = 0;
        void prepare (int n) { size = 1; while (size < n) size <<= 1; b.assign ((size_t) size, 0.0f); w = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); w = 0; }
        inline void push (double x) { b[(size_t) w] = (float) x; w = (w + 1) & (size - 1); }
        // lecture à l'échantillon près (retard entier) : rigoureusement transparente, aucune perte d'aigu
        inline double readInt (int d) const { d = std::clamp (d, 1, size - 4); return b[(size_t) ((w - d) & (size - 1))]; }
        inline double read (double d) const      // d = retard en échantillons (>= 2)
        {
            d = std::clamp (d, 3.0, (double) size - 4.0);
            const double rp = (double) w - d;
            const double fl = std::floor (rp);
            const double t = rp - fl;
            const int i = (int) fl;
            const int M = size - 1;
            const double xm1 = b[(size_t) ((i - 1) & M)], x0 = b[(size_t) (i & M)], x1 = b[(size_t) ((i + 1) & M)], x2 = b[(size_t) ((i + 2) & M)];
            const double c1 = 0.5 * (x1 - xm1), c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
            return ((c3 * t + c2) * t + c1) * t + x0;
        }
    };

    //------------------------------------------------------------------ étage du 1er ordre (étagère haute), pour la pré / désaccentuation des bandes
    //  H(s) = (1 + s/w1) / (1 + s/w2) : gain 1 dans le grave, w2/w1 dans l'aigu ; l'inverse est exact (zéro et pôle échangés)
    struct Shelf1
    {
        double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
        void reset() { x1 = y1 = 0; }
        void set (double fs, double fz, double fp)
        {
            const double K = 2.0 * fs, wz = 2.0 * kPi * fz, wp = 2.0 * kPi * fp;
            const double nb0 = K / wz + 1.0, nb1 = 1.0 - K / wz, na0 = K / wp + 1.0, na1 = 1.0 - K / wp;
            b0 = nb0 / na0; b1 = nb1 / na0; a1 = na1 / na0;
        }
        inline double process (double x) { const double y = b0 * x + b1 * x1 - a1 * y1; x1 = x; y1 = y; return y; }
    };

    // passe-tout de Schroeder : la diffusion étale chaque répétition sans changer son niveau ni sa couleur
    struct Allpass
    {
        std::vector<float> b; int size = 0, w = 0;
        void prepare (int n) { size = 1; while (size < n) size <<= 1; b.assign ((size_t) size, 0.0f); w = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        inline double process (double x, int d, double g)
        {
            const double dl = b[(size_t) ((w - d) & (size - 1))];
            const double v = x + g * dl;
            b[(size_t) w] = (float) v; w = (w + 1) & (size - 1);
            return dl - g * v;
        }
    };

    //------------------------------------------------------------------ réglages d'un bloc
    struct Params
    {
        int machine = 0;
        double timeMs = 375;
        double feedback = 0.4;          // 0 .. 1.2
        double lowCut = 20, highCut = 20000;
        double mod = 0.5;               // 0 .. 2 (1 = d'origine)
        double rateHz = 1.0;
        double age = 0.25;              // 0 .. 1
        double drive = 1.0;             // gain d'entrée (linéaire)
        int stereo = 1;                 // 0 mono, 1 stereo, 2 ping-pong, 3 wide
        bool heads[4] = { false, false, true, true };
        double diffuse = 0.0;           // 0 .. 1 : diffusion des répétitions (passe-tout dans la boucle)
        bool freeze = false, invert = false;
        double inputGate = 1.0;         // 0 = entrée coupée (trails / freeze)
    };

    //==========================================================================
    //  Un canal de machine : écriture, têtes, traitement d'un passage, boucle
    //==========================================================================
    struct Channel
    {
        Line line;
        Svf hpM, hpU, bump, pres, lp1, lp2, lpU, preHp;
        Saturator pre, loop;
        AdaaTanh bbdClip;
        FrontEndClip front;
        Shelf1 emph, deemph;                         // bande : pré-accentuation avant la saturation, désaccentuation après
        Allpass diff[4];                             // diffusion
        double clockPh = 0.0;                        // sifflement d'horloge des BBD
        Noise noise;
        // compander BBD
        double envW = 1e-3, envR = 1e-3;
        // retards
        double dCur = 0, dA = 0, dB = 0, xf = 1.0;   // glissé (dCur) ou fondu (dA -> dB)
        double fbState = 0;                         // sortie du passage précédent (pour la boucle)
        double quantErr = 0;
        void reset()
        {
            line.clear(); hpM.reset(); hpU.reset(); bump.reset(); pres.reset(); lp1.reset(); lp2.reset(); lpU.reset(); preHp.reset();
            pre.reset(); loop.reset(); bbdClip.reset(); front.reset(); emph.reset(); deemph.reset();
            for (auto& d : diff) d.clear();
            envW = envR = 1e-3; fbState = 0; xf = 1.0; quantErr = 0; clockPh = 0.0;
        }
    };

    class Engine
    {
    public:
        // maxRate = plus haute fréquence de travail possible (suréchantillonnage le plus fort) : toute la mémoire est réservée ici,
        // changer ensuite de suréchantillonnage (setRate) n'alloue plus rien
        void prepare (double maxRate, int maxBlock)
        {
            const int n = (int) std::ceil (maxRate * 3.2) + 64;       // 2 s + glissé, têtes, modulation et WIDE
            const int nd = (int) std::ceil (maxRate * 0.009) + 8;     // passe-tout de diffusion (jusqu'à 8 ms)
            for (auto& c : ch)
            {
                c.line.prepare (n); c.noise.s = 1234567u + (uint32_t) (&c - ch) * 977u;
                for (auto& d : c.diff) d.prepare (nd);
            }
            (void) maxBlock;
            setRate (maxRate, 1);
        }

        // fs = fréquence de travail, osFactor = facteur de suréchantillonnage (1, 2 ou 4)
        void setRate (double sampleRate, int osFactor)
        {
            fs = sampleRate; os = std::max (1, osFactor);
            wowL.set (fs, 0.9, 11u); wowR.set (fs, 0.9, 23u); jit.set (fs, 18.0, 37u);
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < 4; ++k)
                    diffLen[c][k] = std::max (1, (int) std::lround ((kDiffMs[k] + (c == 0 ? 0.0 : 0.17 * (k + 1))) * 0.001 * fs));
            configuredFor = -1;
            reset();
        }

        // retard propre au suréchantillonnage (aller-retour des filtres), retranché à chaque lecture : l'écho tombe pile au temps affiché
        void setLatencyCompensation (double samples) { latComp = std::max (0.0, samples); }

        void reset()
        {
            for (auto& c : ch) c.reset();
            first = true; phWow = phFl = phLfo = 0; duckEnv = 0; duckGain = 1; freezeSm = 0; fbSm = 0;
            switchGain = 1.0; active = -1; switching = false;
        }

        double sampleRate() const { return fs; }
        static double wideRatio() { return 1.07; }

        void process (const float* inL, const float* inR, float* wetL, float* wetR, int n, const Params& p)
        {
            // sous-blocs de 32 échantillons : filtres, coupures et horloge des BBD suivent les réglages sans escalier audible
            for (int s0 = 0; s0 < n; s0 += kSub)
            {
                const int m = std::min (kSub, n - s0);
                processChunk (inL + s0, inR + s0, wetL + s0, wetR + s0, m, p);
            }
        }

        void setDuck (double amt) { duckAmt = amt; }
        double duckGrDb() const { return -gainToDb (duckGain); }
        double modView = 0.0;            // pour l'affichage (MOTION)
        int activeMachine() const { return active; }

        //------------------------------------------------------------------ réponse d'un passage (affichage)
        static double passMagnitude (int mi, double f, double lowCut, double highCut, double timeMs, double age, double fsD = 96000.0)
        {
            const Machine& M = machine (mi);
            Svf a, b, c, d, e, h;
            a.hp (fsD, M.hpHz, 0.707); b.hp (fsD, lowCut, 0.707);
            if (M.bumpDb != 0.0) c.bell (fsD, M.bumpHz, M.bumpQ, M.bumpDb); else c.bell (fsD, 100.0, 0.7, 0.0);
            const double fc = lpCutoff (M, timeMs, age);
            d.lp (fsD, fc, 0.5412); e.lp (fsD, fc, 1.3066); h.lp (fsD, highCut, 0.707);
            return a.mag (fsD, f) * b.mag (fsD, f) * c.mag (fsD, f) * d.mag (fsD, f) * e.mag (fsD, f) * (highCut >= 19900.0 ? 1.0 : h.mag (fsD, f));
        }

        static double lpCutoff (const Machine& M, double timeMs, double age)
        {
            double fc = M.lpHz;
            if (M.bbdStages > 0)
            {
                const double fclk = (double) M.bbdStages / (2.0 * std::max (0.02, timeMs * 0.001));   // horloge des BBD
                fc = std::min (fc, std::max (900.0, M.bbdBw * fclk));
            }
            const double ageLoss = M.kind == kDigital ? 1.0 - 0.25 * age : 1.0 - 0.45 * age;     // bande usée, têtes sales
            return fc * ageLoss;
        }

    private:
        static constexpr int kSub = 32;
        static constexpr double kCmpRef = 0.25, kCmpFloor = 2.0e-3, kCmpFloorR = 0.0223606797749979;   // sqrt (kCmpFloor * kCmpRef)
        double fs = 96000.0, latComp = 0.0;
        int os = 2;
        static constexpr double kDiffMs[4] = { 1.7, 3.1, 4.9, 6.7 };
        int diffLen[2][4] {};
        double diffSm = 0.0;
        Channel ch[2];
        Drift wowL, wowR, jit;
        double phWow = 0, phFl = 0, phLfo = 0;
        double duckAmt = 0.0, duckEnv = 0, duckGain = 1, freezeSm = 0, fbSm = 0, switchGain = 1.0;
        double lcSm = 20.0, hcSm = 20000.0, duckTgt = 1.0;
        unsigned duckCount = 0;
        bool first = true, switching = false;
        int active = -1;

        void processChunk (const float* inL, const float* inR, float* wetL, float* wetR, int n, const Params& p)
        {
            if (active < 0) active = p.machine;
            if (p.machine != active && ! switching) switching = true;
            const Machine& M = machine (active);

            const double tSamp = std::clamp (p.timeMs, 1.0, 2000.0) * 0.001 * fs;
            const double tR = p.stereo == 3 ? tSamp * wideRatio() : tSamp;
            if (first)
            {
                for (int c = 0; c < 2; ++c) { const double t = c == 0 ? tSamp : tR; ch[c].dCur = ch[c].dA = ch[c].dB = t; ch[c].xf = 1.0; }
                fbSm = p.freeze ? 1.0 : p.feedback; freezeSm = p.freeze ? 1.0 : 0.0;
                lcSm = p.lowCut; hcSm = p.highCut;
                first = false;
            }
            // filtres : coupures lissées (domaine logarithmique, ~25 ms), horloge des BBD tirée du retard réellement lu
            const double kS = 1.0 - std::exp (-(double) n / (0.025 * fs));
            lcSm = std::exp (std::log (lcSm) + (std::log (std::max (10.0, p.lowCut)) - std::log (lcSm)) * kS);
            hcSm = std::exp (std::log (hcSm) + (std::log (std::max (200.0, p.highCut)) - std::log (hcSm)) * kS);
            const double shownMs = (M.glide ? ch[0].dCur : ch[0].dB) / fs * 1000.0;
            setupFilters (p, M, shownMs);

            const double glideA = 1.0 - std::exp (-1.0 / (0.16 * fs));   // pente du glissé (vitesse de bande)
            const double glideLim = 0.45;                                 // jamais plus d'une octave de glissement
            const double xfStep = 1.0 / (0.035 * fs);                     // fondu numérique 35 ms
            const double fbT = p.freeze ? 1.0 : std::clamp (p.feedback, 0.0, 1.25) * (p.invert ? -1.0 : 1.0);
            const double frT = p.freeze ? 1.0 : 0.0;
            const double smA = 1.0 - std::exp (-1.0 / (0.03 * fs));
            const double swStep = 1.0 / (0.012 * fs);
            const double rateK = std::clamp (p.rateHz, 0.05, 10.0);
            const double tapeRate = M.kind == kTape || M.kind == kDrum ? std::clamp (rateK, 0.25, 4.0) : 1.0;
            const double modK = std::clamp (p.mod, 0.0, 2.0) * (1.0 + 1.6 * p.age);
            const double lfoK = std::clamp (p.mod, 0.0, 2.0);
            // bruit et quantification rapportés à la bande audio : même souffle et même grain quel que soit le suréchantillonnage
            const double osK = std::sqrt ((double) os);
            const double nLevel = dbToGain (M.noiseDb) * (0.25 + 1.5 * p.age) * (M.kind == kDigital ? 0.5 : 1.0) * osK;
            const double cmpA = 1.0 - std::exp (-1.0 / (0.0015 * fs)), cmpR = 1.0 - std::exp (-1.0 / (0.045 * fs));
            const double qStep = M.bits > 0 ? std::pow (2.0, 1 - M.bits) * osK : 0.0;
            const bool tapeKind = M.kind == kTape || M.kind == kDrum;
            // horloge des BBD : son sifflement résiduel (vraies puces), qui monte avec AGE ; seulement s'il tombe dans la bande de travail
            const double fclk = M.bbdStages > 0 ? (double) M.bbdStages / (2.0 * std::max (1.0e-3, shownMs * 0.001)) : 0.0;
            const double whine = (M.bbdStages > 0 && fclk < 0.45 * fs) ? dbToGain (-52.0 + 30.0 * p.age) : 0.0;
            const double clkInc = fclk / fs;
            const double diffT = std::clamp (p.diffuse, 0.0, 1.0) * (p.freeze ? 0.0 : 1.0);
            const double diffA = 1.0 - std::exp (-(double) n / (0.03 * fs));
            const bool ranging = gainRanging (active);
            const bool digital = M.kind == kDigital;
            // l'ADAA retarde d'un demi-échantillon : retranché à la lecture pour que la boucle garde le temps exact
            const double comp = latComp + (digital ? 0.0 : 0.5) + (M.compander ? 0.5 : 0.0);
            const double dA = 1.0 - std::exp (-1.0 / (0.003 * fs)), dR = 1.0 - std::exp (-1.0 / (0.25 * fs));
            const int holdQuiet = (int) (0.5 * fs);
            const double gDn = 1.0 - std::exp (-1.0 / (0.004 * fs)), gUp = 1.0 - std::exp (-1.0 / (0.12 * fs));

            const bool hasTapeMod = (M.wow > 0.0 || M.flutter > 0.0) && modK > 1.0e-6;
            const bool hasLfo = M.lfoMs > 0.0 && lfoK > 1.0e-6;
            diffSm += (diffT - diffSm) * diffA;
            const double dg = 0.62 * diffSm;                 // gain des passe-tout (0 = pas de diffusion)
            const bool useDiff = dg > 1.0e-4;
            int nh = 0; double rat[4];
            for (int h = 0; h < M.heads; ++h) if (M.heads == 1 || p.heads[h]) rat[nh++] = M.ratio[h];
            if (nh == 0) { rat[0] = M.ratio[M.heads - 1]; nh = 1; }
            const double outNorm = 1.0 / std::sqrt ((double) nh), fbNorm = 1.0 / (double) nh;

            for (int i = 0; i < n; ++i)
            {
                // changement de machine : fondu de l'écho (12 ms), bascule, puis retour
                if (switching)
                {
                    switchGain -= swStep;
                    if (switchGain <= 0.0)
                    {
                        switchGain = 0.0; switching = false; active = p.machine; configure();
                        const Machine& M2 = machine (active);
                        setupFilters (p, M2, (M2.glide ? ch[0].dCur : ch[0].dB) / fs * 1000.0);
                        // la suite du sous-bloc (échantillon courant compris) reprend avec la nouvelle machine :
                        // aucun échantillon sauté, la mémoire garde le temps exact
                        processChunk (inL + i, inR + i, wetL + i, wetR + i, n - i, p);
                        return;
                    }
                }
                else if (switchGain < 1.0) switchGain = std::min (1.0, switchGain + swStep);

                fbSm += (fbT - fbSm) * smA;
                freezeSm += (frT - freezeSm) * smA;

                // modulation (fraction de temps pour la bande, échantillons pour les LFO)
                phWow += M.wowHz * tapeRate / fs; if (phWow >= 1) phWow -= 1;
                phFl  += M.flutterHz * tapeRate / fs; if (phFl >= 1) phFl -= 1;
                phLfo += (M.lfoHz > 0 ? rateK : 0.0) / fs; if (phLfo >= 1) phLfo -= 1;
                double fracM[2] = { 0, 0 }, lfoS[2] = { 0, 0 };
                if (hasTapeMod || hasLfo)
                {
                const double j = hasTapeMod ? jit.next() : 0.0;
                for (int c = 0; c < 2; ++c)
                {
                    const double off = c == 0 ? 0.0 : 0.25;
                    if (hasTapeMod)
                    {
                    const double w = 0.55 * std::sin (2 * kPi * (phWow + off * 0.3)) + 0.3 * std::sin (2 * kPi * (phWow * 1.73 + 0.37 + off)) + 0.45 * (c == 0 ? wowL : wowR).next();
                    const double f = 0.7 * std::sin (2 * kPi * phFl) + 0.3 * std::sin (2 * kPi * (phFl * 1.91 + 0.21)) + 0.25 * j;
                    fracM[c] = (M.wow * w + M.flutter * f) * modK;
                    }
                    if (! hasLfo) continue;
                    const double ph = phLfo + (p.stereo == 0 ? 0.0 : off);
                    const double fr = ph - std::floor (ph);
                    const double sh = M.lfoShape == 1 ? (fr < 0.5 ? 4.0 * fr - 1.0 : 3.0 - 4.0 * fr) : std::sin (2 * kPi * fr);
                    lfoS[c] = (sh + 1.0) * 0.5 * M.lfoMs * 0.001 * fs * lfoK;
                    if (c == 0) modView = fracM[0] * 100.0 + sh * 0.16 * lfoK;
                }
                if (! hasLfo) modView = fracM[0] * 100.0;
                }
                else modView = 0.0;

                // entrée
                const double xl = inL[i] * p.inputGate, xr = inR[i] * p.inputGate;
                double xin[2];
                if (p.stereo == 0 || p.stereo == 2) { const double m = 0.5 * (xl + xr); xin[0] = m; xin[1] = p.stereo == 2 ? 0.0 : m; }
                else { xin[0] = xl; xin[1] = xr; }
                const double inMono = std::max (std::abs ((double) inL[i]), std::abs ((double) inR[i]));

                double wet[2];
                for (int c = 0; c < 2; ++c)
                {
                    auto& C = ch[c];
                    const double target = c == 0 ? tSamp : tR;
                    if (M.glide) C.dCur += std::clamp ((target - C.dCur) * glideA, -glideLim, glideLim);
                    else
                    {
                        if (C.xf >= 1.0 && std::abs (target - C.dB) > 0.5) { C.dA = C.dB; C.dB = target; C.xf = 0.0; }
                        if (C.xf < 1.0) C.xf = std::min (1.0, C.xf + xfStep);
                    }
                    double r = 0;
                    for (int h = 0; h < nh; ++h)
                    {
                        if (M.glide)
                            r += C.line.read (C.dCur * rat[h] * (1.0 + fracM[c]) + lfoS[c] - comp);
                        else
                        {
                            const double b = C.dB * rat[h] + lfoS[c] - comp;
                            if (C.xf >= 1.0 && ! hasLfo) r += C.line.readInt ((int) std::lround (b));   // retard fixe : lecture exacte
                            else if (C.xf >= 1.0) r += C.line.read (b);
                            else
                            {
                                // fondu à gain constant : les deux lectures sont le même signal décalé (corrélées),
                                // un fondu à puissance constante ferait une bosse de +3 dB
                                const double g = 0.5 - 0.5 * std::cos (kPi * C.xf);
                                r += (1.0 - g) * C.line.read (C.dA * rat[h] + lfoS[c] - comp) + g * C.line.read (b);
                            }
                        }
                    }
                    // expanseur BBD (la boucle repasse dans le compander à chaque passage)
                    if (M.compander)
                    {
                        const double a = std::abs (r);
                        C.envR += (a - C.envR) * (a > C.envR ? cmpA : cmpR);
                        r *= std::max (C.envR, kCmpFloorR) / kCmpRef;
                    }
                    if (whine > 0.0)
                    {
                        C.clockPh += clkInc; if (C.clockPh >= 1.0) C.clockPh -= 1.0;
                        r += whine * std::sin (2.0 * kPi * C.clockPh);   // filtré ensuite par la reconstruction (lp1 / lp2)
                    }
                    // un passage : bande passante, bosse, saturation (fondu vers l'identité en FREEZE)
                    double y = C.hpM.process (r);
                    y = C.hpU.process (y);
                    if (M.bumpDb != 0.0) y = C.bump.process (y);
                    y = C.lp1.process (y);
                    y = C.lp2.process (y);
                    y = C.lpU.process (y);
                    // numérique : passage linéaire (limite transparente sous 0,8, qui ne joue qu'en auto-oscillation)
                    // bande : la saturation travaille sur un signal pré-accentué (les aigus saturent et se tassent les premiers)
                    if (digital) y = 1.25 * digitalClip (y * 0.8);         // sécurité seulement : linéaire jusqu'à 0 dBFS
                    else if (tapeKind) y = C.deemph.process (C.loop.process (C.emph.process (y)));
                    else y = C.loop.process (y);
                    if (useDiff)
                        for (int k = 0; k < 4; ++k) y = C.diff[k].process (y, diffLen[c][k], dg);
                    const double pass = r + (1.0 - freezeSm) * (y - r);
                    wet[c] = pass * outNorm;
                    C.fbState = pass * fbNorm;
                }

                // écriture : entrée (préampli) + boucle (ping-pong : croisée)
                for (int c = 0; c < 2; ++c)
                {
                    auto& C = ch[c];
                    double x = xin[c] * (1.0 - freezeSm);
                    if (M.preDrive > 0.0) { x = C.pres.process (x); x = C.pre.process (x); }
                    const double fbIn = p.stereo == 2 ? ch[1 - c].fbState : C.fbState;
                    double w = x + fbIn * fbSm;
                    w += C.noise.white() * nLevel * (1.0 - freezeSm);
                    if (M.compander)
                    {
                        const double a = std::abs (w);
                        C.envW += (a - C.envW) * (a > C.envW ? cmpA : cmpR);
                        w *= kCmpRef / std::sqrt (std::max (C.envW, kCmpFloor) * kCmpRef);
                        w = C.bbdClip.process (w * 1.4) / 1.4;                           // écrêtage doux des BBD (ADAA)
                    }
                    if (digital)
                    {
                        w = C.front.process (w, holdQuiet);                                          // entrée + réinjection, saturées avant le convertisseur (ADAA)
                        if (qStep > 0.0 && freezeSm < 0.99)
                        {
                            double st = qStep;
                            if (ranging)                                                  // gain variable : 4 bits de plage
                            {
                                const double a = std::abs (w);
                                C.envW += (a - C.envW) * (a > C.envW ? cmpA : cmpR);
                                st *= std::clamp (std::pow (2.0, std::ceil (std::log2 (std::max (C.envW * 2.0, 1.0e-6)))), 1.0 / 16.0, 1.0);
                            }
                            w = std::round (w / st) * st;
                        }
                    }
                    if (! std::isfinite (w)) w = 0.0;
                    C.line.push (w);
                }

                // ducking : l'écho s'efface sous le jeu
                double g = switchGain;
                if (duckAmt > 0.0005)
                {
                    duckEnv += (inMono - duckEnv) * (inMono > duckEnv ? dA : dR);
                    if ((duckCount++ & 7) == 0)
                    {
                        const double over = std::clamp ((gainToDb (duckEnv) + 42.0) / 30.0, 0.0, 1.0);
                        duckTgt = dbToGain (-30.0 * duckAmt * over);
                    }
                    duckGain += (duckTgt - duckGain) * (duckTgt < duckGain ? gDn : gUp);
                    g *= duckGain;
                }
                else duckGain += (1.0 - duckGain) * gUp;
                if (p.stereo == 0) { const double mm = wet[0]; wet[0] = wet[1] = mm; }
                wetL[i] = (float) (wet[0] * g);
                wetR[i] = (float) (wet[1] * g);
            }
        }

        void configure()
        {
            const Machine& M = machine (active);
            for (auto& c : ch)
            {
                c.pre.set (1.0 + 2.5 * M.preDrive, M.preDrive > 0 ? 0.12 : 0.0);
                c.envW = c.envR = 1.0e-3;
            }
        }

        void setupFilters (const Params& p, const Machine& M, double timeMs)
        {
            if (active >= 0 && configuredFor != active) { configure(); configuredFor = active; }
            const double fc = lpCutoff (M, timeMs, p.age);
            for (auto& c : ch)
            {
                c.hpM.hp (fs, M.hpHz, 0.707);
                c.hpU.hp (fs, lcSm, 0.707);
                if (M.bumpDb != 0.0) c.bump.bell (fs, M.bumpHz, M.bumpQ, M.bumpDb);
                c.lp1.lp (fs, fc, 0.5412); c.lp2.lp (fs, fc, 1.3066);
                // HIGH CUT au maximum : filtre ouvert à 0,45 fs (transparent dans l'audio, le moteur tourne en x2)
                c.lpU.lp (fs, hcSm >= 19900.0 ? 0.45 * fs : std::min (hcSm, 0.45 * fs), 0.707);
                c.pres.bell (fs, M.presHz, 0.7, M.presDb);
                // pré-accentuation d'enregistrement (+8 dB dans l'aigu) et désaccentuation de lecture exactement inverse
                c.emph.set (fs, 2400.0, 6000.0); c.deemph.set (fs, 6000.0, 2400.0);
                // la saturation de la boucle s'ouvre avec l'âge (bande saturée, BBD poussés)
                c.loop.set (M.loopDrive * (1.0 + 0.6 * p.age), M.asym);
            }
        }
        int configuredFor = -1;
    };

    //==========================================================================
    //  Réverbe à ressort : chaîne de passe-tout « étirés » (dispersion : le « boing » et les gouttes
    //  des vrais ressorts, les aigus arrivent avant les graves), dans une boucle retardée et filtrée.
    //  Deux ressorts de longueurs différentes (gauche / droite), comme une cuve à 2 ressorts.
    //==========================================================================
    class Spring
    {
    public:
        void prepare (double sampleRate)
        {
            fs = sampleRate;
            K = std::max (1, (int) std::lround (fs / (2.0 * 4300.0)));          // étirement : dispersion sous ~4,3 kHz
            for (int c = 0; c < 2; ++c)
            {
                for (auto& a : ap[c]) { a.prepare (K + 2); }
                const double ms = c == 0 ? 37.0 : 43.3;
                loopLen[c] = (int) std::lround (ms * 0.001 * fs);
                line[c].prepare ((int) std::ceil (0.06 * fs) + 8);
                lp[c].lp (fs, 4300.0, 0.6); hp[c].hp (fs, 120.0, 0.707);
                outLp[c].lp (fs, 5200.0, 0.707); outHp[c].hp (fs, 180.0, 0.707);
                tone[c].bell (fs, 1900.0, 1.2, 3.5);                               // timbre métallique des ressorts courts
                drift[c].set (fs, 0.7, 101u + 17u * (uint32_t) c);
            }
            reset();
        }
        void reset()
        {
            for (int c = 0; c < 2; ++c)
            {
                for (auto& a : ap[c]) a.clear();
                line[c].clear(); lp[c].reset(); hp[c].reset(); outLp[c].reset(); outHp[c].reset(); tone[c].reset(); fbS[c] = 0.0;
            }
        }
        // in / out en place (out = réverbe seule) ; decay 0..1
        void process (const float* inL, const float* inR, float* outL, float* outR, int n, double decay)
        {
            const double g = 0.62 + 0.26 * std::clamp (decay, 0.0, 1.0);           // ~1,5 à 4 s
            for (int i = 0; i < n; ++i)
            {
                const double x[2] = { inL[i], inR[i] };
                double y[2];
                for (int c = 0; c < 2; ++c)
                {
                    double v = x[c] * 0.6 + fbS[c] * g;
                    for (int k = 0; k < kStages; ++k) v = ap[c][k].process (v, K, 0.62);
                    const double d = drift[c].next() * 0.00025 * fs;                  // très léger mouvement des ressorts
                    v = hp[c].process (lp[c].process (v));
                    line[c].push (v);
                    const double r = line[c].read (loopLen[c] + d + 4.0);
                    fbS[c] = r;
                    y[c] = tone[c].process (outHp[c].process (outLp[c].process (r)));
                }
                outL[i] = (float) y[0]; outR[i] = (float) y[1];
            }
        }
    private:
        static constexpr int kStages = 60;
        double fs = 48000.0; int K = 5;
        Allpass ap[2][kStages];
        Line line[2];
        int loopLen[2] {};
        Svf lp[2], hp[2], outLp[2], outHp[2], tone[2];
        Drift drift[2];
        double fbS[2] {};
    };
}
