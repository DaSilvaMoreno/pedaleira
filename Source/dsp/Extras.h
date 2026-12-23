#pragma once
// Pedais extras: wah, volume, boost, vibrato, rotativo, ring mod, lo-fi e o pedal de expressão.
#include "Effect.h"

namespace ped
{
// ---------------- Wah (pedal ou automático) ----------------
class Wah : public Effect
{
public:
    Wah()
    {
        static const char* const modos[] = { "Pedal", "Auto" };
        static const ParamInfo pModo { "mode",  "Modo",        0.0f, 1.0f, 0.0f, "", 0.0f, modos };
        static const ParamInfo pPos  { "pos",   "Posição",     0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pQ    { "q",     "Ressonância", 1.0f, 12.0f, 5.0f, "" };
        static const ParamInfo pSens { "sens",  "Sensib.",     0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pMix  { "mix",   "Mistura",     0.0f, 100.0f, 100.0f, "%" };
        addParam (pModo); addParam (pPos); addParam (pQ); addParam (pSens); addParam (pMix);
    }
    const char* id() const override   { return "wah"; }
    const char* nome() const override { return "Wah"; }
    Category categoria() const override { return Category::Filtro; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; posS.prepare (s, 15.0f); reset(); }
    void reset() override { bp.reset(); env = 0.0f; posS.snap (p (1) * 0.01f); cont = 0; }

    void process (float* d, int n) override
    {
        const bool autoW = p (0) > 0.5f;
        const float q = p (2), sens = p (3) * 0.01f, mix = p (4) * 0.01f;
        const float atk = timeCoef (4.0f, sr), rel = timeCoef (150.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            if (autoW)
            {
                const float a = std::fabs (x);
                env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
                posS.setTarget (clampf (env * (2.0f + 30.0f * sens), 0.0f, 1.0f));
            }
            else posS.setTarget (p (1) * 0.01f);
            const float pos = posS.next();
            if ((cont++ & 15) == 0)
                bp.bandPass (sr, 350.0f * std::pow (2200.0f / 350.0f, pos), q);
            const float y = bp.process (x) * 2.0f;
            d[i] = x * (1.0f - mix) + y * mix;
        }
    }
private:
    Biquad bp; Smoothed posS; float env = 0.0f; unsigned cont = 0;
};

// ---------------- Pedal de volume ----------------
class VolumePedal : public Effect
{
public:
    VolumePedal()
    {
        static const ParamInfo pVol { "volume", "Volume", 0.0f, 100.0f, 100.0f, "%" };
        addParam (pVol);
    }
    const char* id() const override   { return "volume"; }
    const char* nome() const override { return "Volume"; }
    Category categoria() const override { return Category::Dinamica; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; g.prepare (s, 12.0f); reset(); }
    void reset() override { const float v = p (0) * 0.01f; g.snap (v * v); }
    void process (float* d, int n) override
    {
        const float v = p (0) * 0.01f;
        g.setTarget (v * v);   // curva "de áudio": metade do curso ≈ -12 dB
        for (int i = 0; i < n; ++i) d[i] *= g.next();
    }
private:
    Smoothed g;
};

// ---------------- Boost limpo com graves/agudos ----------------
class Boost : public Effect
{
public:
    Boost()
    {
        static const ParamInfo pGain { "gain",   "Ganho",  0.0f, 20.0f, 6.0f, "dB" };
        static const ParamInfo pBass { "bass",   "Graves", -12.0f, 12.0f, 0.0f, "dB" };
        static const ParamInfo pTreb { "treble", "Agudos", -12.0f, 12.0f, 0.0f, "dB" };
        addParam (pGain); addParam (pBass); addParam (pTreb);
    }
    const char* id() const override   { return "boost"; }
    const char* nome() const override { return "Boost"; }
    Category categoria() const override { return Category::Drive; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; g.prepare (s, 20.0f); reset(); }
    void reset() override { lo.reset(); hi.reset(); g.snap (dbToGain (p (0))); ultB = ultT = 1000.0f; }
    void process (float* d, int n) override
    {
        if (p (1) != ultB) { ultB = p (1); lo.lowShelf (sr, 150.0f, ultB); }
        if (p (2) != ultT) { ultT = p (2); hi.highShelf (sr, 3000.0f, ultT); }
        g.setTarget (dbToGain (p (0)));
        for (int i = 0; i < n; ++i)
        {
            const float y = hi.process (lo.process (d[i])) * g.next();
            d[i] = std::tanh (y * 0.7f) / 0.7f;   // só arredonda picos muito altos
        }
    }
private:
    Biquad lo, hi; Smoothed g; float ultB = 1000.0f, ultT = 1000.0f;
};

// ---------------- Vibrato (só o sinal modulado) ----------------
class Vibrato : public Effect
{
public:
    Vibrato()
    {
        static const ParamInfo pRate  { "rate",  "Velocidade", 0.5f, 10.0f, 5.0f, "Hz", 4.0f };
        static const ParamInfo pDepth { "depth", "Profund.",   0.0f, 100.0f, 40.0f, "%" };
        addParam (pRate); addParam (pDepth);
    }
    const char* id() const override   { return "vibrato"; }
    const char* nome() const override { return "Vibrato"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; dl.prepare ((int) (0.02 * s)); reset(); }
    void reset() override { dl.reset(); lfo.reset(); }
    void process (float* d, int n) override
    {
        lfo.setRate (sr, p (0));
        const float base = 0.005f * (float) sr, depth = 0.004f * (float) sr * p (1) * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            dl.push (d[i]);
            d[i] = dl.read (base + depth * lfo.sine());
        }
    }
private:
    DelayLine dl; Lfo lfo;
};

// ---------------- Caixa rotativa (corneta + tambor) ----------------
class Rotary : public Effect
{
public:
    Rotary()
    {
        static const char* const vel[] = { "Lento", "Rápido" };
        static const ParamInfo pVel   { "speed", "Velocidade", 0.0f, 1.0f, 0.0f, "", 0.0f, vel };
        static const ParamInfo pDepth { "depth", "Profund.",   0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pMix   { "mix",   "Mistura",    0.0f, 100.0f, 100.0f, "%" };
        addParam (pVel); addParam (pDepth); addParam (pMix);
    }
    const char* id() const override   { return "rotary"; }
    const char* nome() const override { return "Rotativo"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        dl.prepare ((int) (0.01 * s));
        xo.setCutoff (s, 800.0f);
        reset();
    }
    void reset() override { dl.reset(); xo.reset(); fh = fd = 0.0f; rh = 0.8f; rd = 0.7f; }

    void process (float* d, int n) override
    {
        const bool rapido = p (0) > 0.5f;
        const float alvoH = rapido ? 6.7f : 0.8f, alvoD = rapido ? 5.9f : 0.7f;
        // a corneta acelera mais rápido que o tambor (inércia)
        const float kh = 1.0f - timeCoef (700.0f, sr), kd = 1.0f - timeCoef (2500.0f, sr);
        const float depth = p (1) * 0.01f, mix = p (2) * 0.01f;
        const float base = 0.002f * (float) sr, desv = 0.0008f * (float) sr * depth;
        for (int i = 0; i < n; ++i)
        {
            rh += (alvoH - rh) * kh;
            rd += (alvoD - rd) * kd;
            fh += rh / (float) sr; if (fh >= 1.0f) fh -= 1.0f;
            fd += rd / (float) sr; if (fd >= 1.0f) fd -= 1.0f;
            const float sh = std::sin (kTwoPi * fh), sd = std::sin (kTwoPi * fd);

            const float x = d[i];
            const float grave = xo.lp (x), agudo = x - grave;
            dl.push (agudo);
            const float corneta = dl.read (base + desv * sh) * (1.0f - 0.45f * depth * (0.5f + 0.5f * std::cos (kTwoPi * fh)));
            const float tambor = grave * (1.0f - 0.3f * depth * (0.5f + 0.5f * sd));
            d[i] = x * (1.0f - mix) + (corneta + tambor) * mix;
        }
    }
private:
    DelayLine dl; OnePole xo;
    float fh = 0.0f, fd = 0.0f, rh = 0.8f, rd = 0.7f;
};

// ---------------- Ring modulator ----------------
class RingMod : public Effect
{
public:
    RingMod()
    {
        static const ParamInfo pFreq { "freq", "Frequência", 20.0f, 2000.0f, 300.0f, "Hz", 300.0f };
        static const ParamInfo pMix  { "mix",  "Mistura",    0.0f, 100.0f, 50.0f, "%" };
        addParam (pFreq); addParam (pMix);
    }
    const char* id() const override   { return "ring"; }
    const char* nome() const override { return "Ring Mod"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { fase = 0.0f; }
    void process (float* d, int n) override
    {
        const float inc = p (0) / (float) sr, mix = p (1) * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const float c = std::sin (kTwoPi * fase);
            fase += inc; if (fase >= 1.0f) fase -= 1.0f;
            d[i] = d[i] * (1.0f - mix) + d[i] * c * mix;
        }
    }
private:
    float fase = 0.0f;
};

// ---------------- Lo-fi (redutor de bits e de taxa) ----------------
class LoFi : public Effect
{
public:
    LoFi()
    {
        static const ParamInfo pBits { "bits", "Bits",    2.0f, 16.0f, 8.0f, "" };
        static const ParamInfo pRate { "rate", "Taxa",    500.0f, 48000.0f, 8000.0f, "Hz", 6000.0f };
        static const ParamInfo pTone { "tone", "Tom",     0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pMix  { "mix",  "Mistura", 0.0f, 100.0f, 100.0f, "%" };
        addParam (pBits); addParam (pRate); addParam (pTone); addParam (pMix);
    }
    const char* id() const override   { return "lofi"; }
    const char* nome() const override { return "Lo-Fi"; }
    Category categoria() const override { return Category::Drive; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { acc = 1.0f; seg = 0.0f; tom.reset(); }
    void process (float* d, int n) override
    {
        const float niveis = std::pow (2.0f, p (0) - 1.0f);
        const float inc = p (1) / (float) sr, mix = p (3) * 0.01f;
        tom.setCutoff (sr, 800.0f * std::pow (20.0f, p (2) * 0.01f));
        for (int i = 0; i < n; ++i)
        {
            acc += inc;
            if (acc >= 1.0f) { acc -= std::floor (acc); seg = std::round (clampf (d[i], -1.0f, 1.0f) * niveis) / niveis; }
            d[i] = d[i] * (1.0f - mix) + tom.lp (seg) * mix;
        }
    }
private:
    float acc = 1.0f, seg = 0.0f; OnePole tom;
};

// ---------------- Pedal de expressão ----------------
// Não mexe no som: move um parâmetro de outro pedal (wah, volume, whammy, mistura do delay...).
// A posição vem da tela (arrastar o pedal) ou de um controlador MIDI (CC configurável).
class Expression : public Effect
{
public:
    struct Alvo { const char* pedal; const char* param; };
    static constexpr int kAlvos = 16;
    static const Alvo* alvos()
    {
        static const Alvo a[kAlvos] = {
            { "wah", "pos" }, { "volume", "volume" }, { "pitch", "semitones" }, { "delay", "mix" },
            { "reverb", "mix" }, { "overdrive", "gain" }, { "amp", "gain" }, { "chorus", "depth" },
            { "phaser", "rate" }, { "tremolo", "rate" }, { "lofi", "rate" },
            { "harmonizer", "lvl1" }, { "shimmer", "mix" }, { "envfilter", "range" }, { "univibe", "rate" }, { "metal", "gain" } };
        return a;
    }

    Expression()
    {
        static const char* const nomes[kAlvos] = { "Wah", "Volume", "Pitch (whammy)", "Delay: mistura", "Reverb: mistura",
                                                   "Overdrive: ganho", "Amp: ganho", "Chorus: profund.",
                                                   "Phaser: veloc.", "Tremolo: veloc.", "Lo-Fi: taxa",
                                                   "Harmonizador: voz 1", "Shimmer: mistura", "Filtro env.: faixa",
                                                   "Uni-Vibe: veloc.", "Metal: ganho" };
        static const ParamInfo pPos { "pos",   "Posição",  0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pAlv { "alvo",  "Controla", 0.0f, (float) (kAlvos - 1), 0.0f, "", 0.0f, nomes };
        static const ParamInfo pMin { "min",   "Mínimo",   0.0f, 100.0f, 0.0f, "%" };
        static const ParamInfo pMax { "max",   "Máximo",   0.0f, 100.0f, 100.0f, "%" };
        static const ParamInfo pCC  { "cc",    "CC MIDI",  1.0f, 127.0f, 11.0f, "" };
        addParam (pPos); addParam (pAlv); addParam (pMin); addParam (pMax); addParam (pCC);
    }
    const char* id() const override   { return "expr"; }
    const char* nome() const override { return "Expressão"; }
    Category categoria() const override { return Category::Controle; }

    // a PedalBoard resolve os alvos uma vez, depois de criar todos os pedais
    void setDestino (int i, Effect* fx, int param) { destinos[(size_t) i] = { fx, param }; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { ult.fill (-1.0f); }

    void process (float*, int) override
    {
        // só escreve quando algo mudou: assim o knob do pedal-alvo continua utilizável
        const std::array<float, 4> agora { p (0), p (1), p (2), p (3) };
        if (agora == ult) return;
        ult = agora;
        const int a = (int) std::lround (agora[1]);
        if (a < 0 || a >= kAlvos) return;
        auto [fx, k] = destinos[(size_t) a];
        if (fx == nullptr || k < 0) return;
        const auto& info = fx->paramInfo (k);
        const float frac = (agora[2] + (agora[3] - agora[2]) * agora[0] * 0.01f) * 0.01f;
        fx->setParam (k, info.min + frac * (info.max - info.min));
    }

    int ccMidi() const { return (int) std::lround (p (4)); }
    int indicePosicao() const { return 0; }

private:
    std::array<std::pair<Effect*, int>, kAlvos> destinos {};
    std::array<float, 4> ult {};
};
} // namespace ped
