#pragma once
#include "Effect.h"
#include "Oversampler.h"
#include "CurvaAA.h"

namespace ped
{
// Overdrive / Distorção / Fuzz: mesmo motor, curvas e ganhos diferentes.
// Processa em 4x para reduzir aliasing. "Mistura" mantém graves limpos (bom para baixo).
class Drive : public Effect
{
public:
    enum class Tipo { Overdrive, Distorcao, Fuzz, Metal, FuzzOitava };

    explicit Drive (Tipo t) : tipo (t), curva (tabela (t))
    {
        static const ParamInfo pGain { "gain",  "Ganho",   0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pTone { "tone",  "Tom",     0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pLvl  { "level", "Volume", -24.0f, 12.0f, 0.0f, "dB" };
        static const ParamInfo pMix  { "mix",   "Mistura", 0.0f, 100.0f, 100.0f, "%" };
        addParam (pGain); addParam (pTone); addParam (pLvl); addParam (pMix);
    }

    const char* id() const override
    {
        switch (tipo) { case Tipo::Overdrive: return "overdrive"; case Tipo::Distorcao: return "distortion";
                        case Tipo::Fuzz: return "fuzz"; case Tipo::Metal: return "metal"; case Tipo::FuzzOitava: return "octfuzz"; }
        return "drive";
    }
    const char* nome() const override
    {
        switch (tipo) { case Tipo::Overdrive: return "Overdrive"; case Tipo::Distorcao: return "Distorção";
                        case Tipo::Fuzz: return "Fuzz"; case Tipo::Metal: return "Metal"; case Tipo::FuzzOitava: return "Fuzz Oitava"; }
        return "Drive";
    }
    Category categoria() const override { return Category::Drive; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        os.prepare (s, mb);
        dry.assign ((size_t) mb, 0.0f);
        preHp.highPass (s, tipo == Tipo::Fuzz || tipo == Tipo::FuzzOitava ? 60.0f
                         : tipo == Tipo::Overdrive ? 180.0f : tipo == Tipo::Metal ? 140.0f : 90.0f, 0.6f);
        scoop.peak (s, 650.0f, 0.7f, tipo == Tipo::Metal ? -7.0f : 0.0f);   // médios cavados do metal
        postLp.lowPass (s, 7500.0f, 0.6f);
        dcBlock.setCutoff (s, 15.0f);
        smGain.prepare (s); smLevel.prepare (s); smMix.prepare (s);
        smGain.snap (gainLin()); smLevel.snap (dbToGain (p (2))); smMix.snap (p (3) * 0.01f);
        reset();
    }
    void reset() override { os.reset(); preHp.reset(); postLp.reset(); tone.reset(); dcBlock.reset(); scoop.reset(); aa.reset (curva); recomecar = true; }
    int latencySamples() const override { return os.latencySamples(); }

    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        std::copy (d, d + n, dry.begin());

        // tom: passa-baixa de 800 Hz a 9 kHz (escala exponencial)
        const float t = p (1) * 0.01f;
        tone.lowPass (sr, 800.0f * std::pow (11.25f, t), 0.7f);

        smGain.setTarget (gainLin());
        smLevel.setTarget (dbToGain (p (2)) * makeup());
        smMix.setTarget (p (3) * 0.01f);
        if (recomecar)   // religado: não desliza dos valores antigos
        {
            smGain.snap (smGain.target); smLevel.snap (smLevel.target); smMix.snap (smMix.target);
            recomecar = false;
        }
        for (int i = 0; i < n; ++i) d[i] = preHp.process (d[i]);

        float* up = os.upsample (d, n);
        const int nu = n * Oversampler4x::kFactor;
        const float g0 = smGain.current, g1 = smGain.target;
        for (int i = 0; i < nu; ++i)
        {
            const float g = g0 + (g1 - g0) * (float) i / (float) nu;
            up[i] = aa.process (curva, up[i] * g);
        }
        smGain.snap (g1);
        os.downsample (d, n);

        for (int i = 0; i < n; ++i)
        {
            float y = postLp.process (tone.process (d[i]));
            if (tipo == Tipo::Metal) y = scoop.process (y);
            y = dcBlock.hp (y);
            const float m = smMix.next();
            d[i] = dry[(size_t) i] * (1.0f - m) + y * smLevel.next() * m;
        }
    }

private:
    float gainLin() const
    {
        const float g = p (0) * 0.01f;
        switch (tipo)
        {
            case Tipo::Overdrive: return dbToGain (0.0f + 36.0f * g);
            case Tipo::Distorcao: return dbToGain (12.0f + 42.0f * g);
            case Tipo::Fuzz:      return dbToGain (20.0f + 46.0f * g);
            case Tipo::Metal:     return dbToGain (24.0f + 40.0f * g);
            case Tipo::FuzzOitava:return dbToGain (14.0f + 40.0f * g);
        }
        return 1.0f;
    }
    float makeup() const { return tipo == Tipo::Overdrive ? 0.7f : tipo == Tipo::Distorcao ? 0.35f : tipo == Tipo::Metal ? 0.3f : 0.3f; }

    static const TabelaCurva& tabela (Tipo t)
    {
        static const TabelaCurva od ([] (double x) { return (double) shape (Tipo::Overdrive, (float) x); });
        static const TabelaCurva ds ([] (double x) { return (double) shape (Tipo::Distorcao, (float) x); });
        static const TabelaCurva fz ([] (double x) { return (double) shape (Tipo::Fuzz, (float) x); });
        static const TabelaCurva mt ([] (double x) { return (double) shape (Tipo::Metal, (float) x); });
        static const TabelaCurva fo ([] (double x) { return (double) shape (Tipo::FuzzOitava, (float) x); });
        return t == Tipo::Overdrive ? od : t == Tipo::Distorcao ? ds : t == Tipo::Fuzz ? fz : t == Tipo::Metal ? mt : fo;
    }

    static float shape (Tipo t, float x)
    {
        switch (t)
        {
            case Tipo::Overdrive: // suave e levemente assimétrico (harmônicos pares)
                return std::tanh (x + 0.2f) - 0.19738f;
            case Tipo::Distorcao: // mais duro, simétrico
                return x / std::pow (1.0f + std::pow (std::fabs (x), 2.5f), 0.4f);
            case Tipo::Metal: // duro e apertado
                return clampf (x / std::pow (1.0f + std::pow (std::fabs (x), 4.0f), 0.25f), -1.0f, 1.0f);
            case Tipo::FuzzOitava: // retificação de onda completa = oitava acima, depois fuzz
            {
                const float r = std::fabs (x) * 1.4f - 0.3f;
                return std::tanh (r * 1.6f) - std::tanh (-0.48f);   // tira o DC do silêncio (r = -0,3)
            }
            case Tipo::Fuzz: // assimétrico forte, quase quadrado
            {
                const float y = x > 0.0f ? std::tanh (x * 1.5f) : std::tanh (x * 0.7f) * 0.8f;
                return clampf (y * 1.2f, -1.0f, 1.0f);
            }
        }
        return x;
    }

    Tipo tipo;
    const TabelaCurva& curva;
    CurvaAA aa;
    bool recomecar = true;
    Oversampler4x os;
    std::vector<float> dry;
    Biquad preHp, postLp, tone, scoop;
    OnePole dcBlock;
    Smoothed smGain, smLevel, smMix;
};
} // namespace ped
