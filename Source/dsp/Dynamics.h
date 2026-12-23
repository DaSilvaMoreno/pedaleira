#pragma once
#include "Effect.h"

namespace ped
{
// ---------------- Noise gate ----------------
class NoiseGate : public Effect
{
public:
    NoiseGate()
    {
        static const ParamInfo pThr { "threshold", "Limiar",  -90.0f, -10.0f, -60.0f, "dB" };
        static const ParamInfo pRel { "release",   "Soltura",   5.0f, 500.0f, 80.0f, "ms", 80.0f };
        addParam (pThr); addParam (pRel);
    }
    const char* id() const override   { return "gate"; }
    const char* nome() const override { return "Noise Gate"; }
    Category categoria() const override { return Category::Dinamica; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { env = 0.0f; gain = 0.0f; }

    void process (float* d, int n) override
    {
        const float open  = dbToGain (p (0));
        const float close = open * 0.5f;              // histerese de 6 dB
        const float envRel = timeCoef (30.0f, sr);
        const float att = timeCoef (1.0f, sr), rel = timeCoef (p (1), sr);
        for (int i = 0; i < n; ++i)
        {
            const float a = std::fabs (d[i]);
            env = a > env ? a : env * envRel;
            if (env > open) isOpen = true; else if (env < close) isOpen = false;
            const float t = isOpen ? 1.0f : 0.0f;
            gain = t + (gain - t) * (t > gain ? att : rel);
            d[i] *= gain;
        }
    }
private:
    float env = 0.0f, gain = 0.0f; bool isOpen = false;
};

// ---------------- Compressor ----------------
class Compressor : public Effect
{
public:
    Compressor()
    {
        static const ParamInfo pThr { "threshold", "Limiar",   -50.0f, 0.0f, -24.0f, "dB" };
        static const ParamInfo pRat { "ratio",     "Taxa",       1.0f, 20.0f, 4.0f, ":1", 4.0f };
        static const ParamInfo pAtt { "attack",    "Ataque",     0.1f, 100.0f, 10.0f, "ms", 10.0f };
        static const ParamInfo pRel { "release",   "Soltura",   10.0f, 1000.0f, 150.0f, "ms", 150.0f };
        static const ParamInfo pMk  { "makeup",    "Volume",   -12.0f, 24.0f, 6.0f, "dB" };
        static const ParamInfo pMix { "mix",       "Mistura",    0.0f, 100.0f, 100.0f, "%" };
        addParam (pThr); addParam (pRat); addParam (pAtt); addParam (pRel); addParam (pMk); addParam (pMix);
    }
    const char* id() const override   { return "comp"; }
    const char* nome() const override { return "Compressor"; }
    Category categoria() const override { return Category::Dinamica; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { envDb = -100.0f; }

    void process (float* d, int n) override
    {
        const float thr = p (0), ratio = p (1);
        const float att = timeCoef (p (2), sr), rel = timeCoef (p (3), sr);
        const float makeup = dbToGain (p (4)), wet = p (5) * 0.01f;
        const float knee = 6.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            const float inDb = gainToDb (std::fabs (x));
            envDb = inDb > envDb ? inDb + (envDb - inDb) * att : inDb + (envDb - inDb) * rel;
            // curva com joelho suave
            const float over = envDb - thr;
            float red = 0.0f;
            if (over > knee * 0.5f)       red = over * (1.0f - 1.0f / ratio);
            else if (over > -knee * 0.5f) { const float k = over + knee * 0.5f; red = (1.0f - 1.0f / ratio) * k * k / (2.0f * knee); }
            const float y = x * dbToGain (-red) * makeup;
            d[i] = x * (1.0f - wet) + y * wet;
            lastRed = red;
        }
        reducaoDb.store (lastRed, std::memory_order_relaxed);
    }
    std::atomic<float> reducaoDb { 0.0f }; // para o medidor da UI
    float lastRed = 0.0f;
private:
    float envDb = -100.0f;
};
} // namespace ped
