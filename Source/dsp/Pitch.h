#pragma once
#include "Effect.h"

namespace ped
{
// Pitch shifter granular de baixa latência: 2 leituras de uma linha de atraso,
// defasadas meia janela, com crossfade senoidal. Latência ≈ janela/2.
struct GrainShifter
{
    DelayLine dl;
    float window = 1024.0f, phase = 0.0f, ratio = 1.0f;

    void prepare (double sr, float windowMs)
    {
        window = std::max (64.0f, windowMs * 0.001f * (float) sr);
        dl.prepare ((int) window * 2 + 8);
        phase = 0.0f;
    }
    void reset() { dl.reset(); phase = 0.0f; }
    void setSemitones (float st) { ratio = std::pow (2.0f, st / 12.0f); }

    inline float process (float x)
    {
        dl.push (x);
        // a fase avança (1 - ratio) por amostra: atraso cresce p/ baixo, diminui p/ cima
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        const float p2 = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
        const float d1 = 2.0f + phase * window, d2 = 2.0f + p2 * window;
        const float g1 = std::sin (kPi * phase), g2 = std::sin (kPi * p2); // g1² + g2² = 1
        return dl.read (d1) * g1 + dl.read (d2) * g2;
    }
};

// ---------------- Oitavador ----------------
class Octaver : public Effect
{
public:
    Octaver()
    {
        static const ParamInfo pDry  { "dry",   "Limpo",     0.0f, 100.0f, 80.0f, "%" };
        static const ParamInfo pSub2 { "sub2",  "-2 oitavas",0.0f, 100.0f, 0.0f, "%" };
        static const ParamInfo pSub1 { "sub1",  "-1 oitava", 0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pUp   { "up1",   "+1 oitava", 0.0f, 100.0f, 0.0f, "%" };
        static const ParamInfo pTone { "tone",  "Tom",       0.0f, 100.0f, 50.0f, "%" };
        addParam (pDry); addParam (pSub2); addParam (pSub1); addParam (pUp); addParam (pTone);
    }
    const char* id() const override   { return "octaver"; }
    const char* nome() const override { return "Oitavador"; }
    Category categoria() const override { return Category::Pitch; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        // janelas maiores para graves (mais estável), menores para o agudo (menos atraso)
        sub2.prepare (s, 50.0f); sub2.setSemitones (-24.0f);
        sub1.prepare (s, 40.0f); sub1.setSemitones (-12.0f);
        up1.prepare  (s, 25.0f); up1.setSemitones (12.0f);
        reset();
    }
    void reset() override { sub2.reset(); sub1.reset(); up1.reset(); toneLp.reset(); }
    int latencySamples() const override { return (int) (sub1.window * 0.5f); }

    void process (float* d, int n) override
    {
        const float dry = p (0) * 0.01f, s2 = p (1) * 0.01f, s1 = p (2) * 0.01f, u1 = p (3) * 0.01f;
        toneLp.lowPass (sr, 300.0f * std::pow (20.0f, p (4) * 0.01f), 0.7f);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            float y = 0.0f;
            if (s2 > 0.0f) y += sub2.process (x) * s2; else sub2.dl.push (x);
            if (s1 > 0.0f) y += sub1.process (x) * s1; else sub1.dl.push (x);
            if (u1 > 0.0f) y += up1.process (x)  * u1; else up1.dl.push (x);
            d[i] = x * dry + toneLp.process (y);
        }
    }
private:
    GrainShifter sub2, sub1, up1;
    Biquad toneLp;
};

// ---------------- Pitch shifter ----------------
class PitchShifter : public Effect
{
public:
    PitchShifter()
    {
        static const ParamInfo pSt   { "semitones", "Semitons", -12.0f, 12.0f, 5.0f, "st" };
        static const ParamInfo pFine { "fine",      "Ajuste",   -50.0f, 50.0f, 0.0f, "cents" };
        static const ParamInfo pMix  { "mix",       "Mistura",    0.0f, 100.0f, 50.0f, "%" };
        addParam (pSt); addParam (pFine); addParam (pMix);
    }
    const char* id() const override   { return "pitch"; }
    const char* nome() const override { return "Pitch Shifter"; }
    Category categoria() const override { return Category::Pitch; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; gs.prepare (s, 35.0f); reset(); }
    void reset() override { gs.reset(); }
    int latencySamples() const override { return (int) (gs.window * 0.5f); }

    void process (float* d, int n) override
    {
        gs.setSemitones (std::round (p (0)) + p (1) * 0.01f);
        const float mix = p (2) * 0.01f;
        for (int i = 0; i < n; ++i)
            d[i] = d[i] * (1.0f - mix) + gs.process (d[i]) * mix;
    }
private:
    GrainShifter gs;
};
} // namespace ped
