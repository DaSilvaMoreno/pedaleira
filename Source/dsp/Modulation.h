#pragma once
#include "Effect.h"

namespace ped
{
// ---------------- Chorus ----------------
class Chorus : public Effect
{
public:
    Chorus()
    {
        static const ParamInfo pRate  { "rate",  "Velocidade", 0.05f, 5.0f, 0.8f, "Hz", 0.8f };
        static const ParamInfo pDepth { "depth", "Profund.",   0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pMix   { "mix",   "Mistura",    0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pLow   { "lowcut","Corte grave",20.0f, 400.0f, 20.0f, "Hz", 100.0f };
        addParam (pRate); addParam (pDepth); addParam (pMix); addParam (pLow);
    }
    const char* id() const override   { return "chorus"; }
    const char* nome() const override { return "Chorus"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; dl.prepare ((int) (0.05 * s)); reset(); }
    void reset() override { dl.reset(); lfo.reset(); lowcut.reset(); }

    void process (float* d, int n) override
    {
        lfo.setRate (sr, p (0));
        lowcut.highPass (sr, p (3), 0.7f);
        const float base = 0.012f * (float) sr, depth = 0.006f * (float) sr * p (1) * 0.01f;
        const float mix = p (2) * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            dl.push (x);
            const float wet = lowcut.process (dl.read (base + depth * lfo.triangle()));
            d[i] = x * (1.0f - 0.5f * mix) + wet * mix;
        }
    }
private:
    DelayLine dl; Lfo lfo; Biquad lowcut;
};

// ---------------- Flanger ----------------
class Flanger : public Effect
{
public:
    Flanger()
    {
        static const ParamInfo pRate  { "rate",     "Velocidade", 0.05f, 5.0f, 0.3f, "Hz", 0.5f };
        static const ParamInfo pDepth { "depth",    "Profund.",   0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pFb    { "feedback", "Realim.",  -95.0f, 95.0f, 50.0f, "%" };
        static const ParamInfo pMix   { "mix",      "Mistura",    0.0f, 100.0f, 50.0f, "%" };
        addParam (pRate); addParam (pDepth); addParam (pFb); addParam (pMix);
    }
    const char* id() const override   { return "flanger"; }
    const char* nome() const override { return "Flanger"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; dl.prepare ((int) (0.02 * s)); reset(); }
    void reset() override { dl.reset(); lfo.reset(); fbState = 0.0f; }

    void process (float* d, int n) override
    {
        lfo.setRate (sr, p (0));
        const float minD = 0.0005f * (float) sr, range = 0.006f * (float) sr * p (1) * 0.01f;
        const float fb = p (2) * 0.01f, mix = p (3) * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            dl.push (x + fbState * fb);
            const float wet = dl.read (minD + range * (0.5f + 0.5f * lfo.sine()));
            fbState = wet;
            d[i] = x * (1.0f - 0.5f * mix) + wet * mix;
        }
    }
private:
    DelayLine dl; Lfo lfo; float fbState = 0.0f;
};

// ---------------- Phaser ----------------
class Phaser : public Effect
{
public:
    Phaser()
    {
        static const char* const estagios[] = { "4", "6", "8" };
        static const ParamInfo pRate  { "rate",     "Velocidade", 0.05f, 8.0f, 0.5f, "Hz", 1.0f };
        static const ParamInfo pDepth { "depth",    "Profund.",   0.0f, 100.0f, 80.0f, "%" };
        static const ParamInfo pFb    { "feedback", "Realim.",    0.0f, 90.0f, 40.0f, "%" };
        static const ParamInfo pSt    { "stages",   "Estágios",   0.0f, 2.0f, 0.0f, "", 0.0f, estagios };
        static const ParamInfo pMix   { "mix",      "Mistura",    0.0f, 100.0f, 50.0f, "%" };
        addParam (pRate); addParam (pDepth); addParam (pFb); addParam (pSt); addParam (pMix);
    }
    const char* id() const override   { return "phaser"; }
    const char* nome() const override { return "Phaser"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { for (auto& z : ap) z = 0.0f; lfo.reset(); fbState = 0.0f; }

    void process (float* d, int n) override
    {
        lfo.setRate (sr, p (0));
        const int stages = 4 + 2 * (int) std::lround (p (3));
        const float depth = p (1) * 0.01f, fb = p (2) * 0.01f, mix = p (4) * 0.01f;
        const float fMin = 200.0f, fMax = 200.0f + 3000.0f * depth;
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f + 0.5f * lfo.sine();
            const float f = fMin * std::pow (fMax / fMin, m);
            const float t = std::tan (kPi * f / (float) sr);
            const float a = (t - 1.0f) / (t + 1.0f);
            float y = d[i] + fbState * fb;
            for (int s = 0; s < stages; ++s)
            {
                const float o = a * y + ap[s];
                ap[s] = y - a * o;
                y = o;
            }
            fbState = y;
            d[i] = d[i] * (1.0f - 0.5f * mix) + y * mix;
        }
    }
private:
    float ap[8] {}; Lfo lfo; float fbState = 0.0f;
};

// ---------------- Tremolo ----------------
class Tremolo : public Effect
{
public:
    Tremolo()
    {
        static const char* const formas[] = { "Seno", "Triângulo", "Quadrada" };
        static const ParamInfo pRate  { "rate",  "Velocidade", 0.5f, 15.0f, 5.0f, "Hz", 4.0f };
        static const ParamInfo pDepth { "depth", "Profund.",   0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pShape { "shape", "Forma",      0.0f, 2.0f, 0.0f, "", 0.0f, formas };
        addParam (pRate); addParam (pDepth); addParam (pShape);
    }
    const char* id() const override   { return "tremolo"; }
    const char* nome() const override { return "Tremolo"; }
    Category categoria() const override { return Category::Modulacao; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; sq.setCutoff (s, 60.0f); reset(); }
    void reset() override { lfo.reset(); sq.reset(); }

    void process (float* d, int n) override
    {
        lfo.setRate (sr, p (0));
        const float depth = p (1) * 0.01f;
        const int shape = (int) std::lround (p (2));
        for (int i = 0; i < n; ++i)
        {
            float m;
            if (shape == 0)      m = lfo.sine();
            else if (shape == 1) m = lfo.triangle();
            else                 m = sq.lp (lfo.sine() >= 0.0f ? 1.0f : -1.0f); // quadrada suavizada
            d[i] *= 1.0f - depth * (0.5f + 0.5f * m);
        }
    }
private:
    Lfo lfo; OnePole sq;
};
} // namespace ped
