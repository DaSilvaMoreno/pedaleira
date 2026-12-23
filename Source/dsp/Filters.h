#pragma once
#include "Effect.h"

namespace ped
{
// EQ gráfico de 7 bandas (serve para guitarra e baixo).
class GraphicEq : public Effect
{
public:
    static constexpr int kBands = 7;

    GraphicEq()
    {
        static const ParamInfo b[kBands] = {
            { "b62",  "62",   -15.0f, 15.0f, 0.0f, "dB" },
            { "b125", "125",  -15.0f, 15.0f, 0.0f, "dB" },
            { "b250", "250",  -15.0f, 15.0f, 0.0f, "dB" },
            { "b500", "500",  -15.0f, 15.0f, 0.0f, "dB" },
            { "b1k",  "1k",   -15.0f, 15.0f, 0.0f, "dB" },
            { "b2k",  "2k",   -15.0f, 15.0f, 0.0f, "dB" },
            { "b4k",  "4k",   -15.0f, 15.0f, 0.0f, "dB" } };
        static const ParamInfo lvl { "level", "Volume", -15.0f, 15.0f, 0.0f, "dB" };
        for (auto& i : b) addParam (i);
        addParam (lvl);
    }
    const char* id() const override   { return "eq"; }
    const char* nome() const override { return "Equalizador"; }
    Category categoria() const override { return Category::Filtro; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        for (auto& c : cache) c = 1000.0f; // força recálculo
        level.prepare (s); level.snap (dbToGain (p (kBands)));
        reset();
    }
    void reset() override { for (auto& f : bands) f.reset(); }

    void process (float* d, int n) override
    {
        static const float freqs[kBands] = { 62.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f };
        for (int b = 0; b < kBands; ++b)
        {
            const float g = p (b);
            if (g != cache[b])
            {
                cache[b] = g;
                if (b == 0)                bands[b].lowShelf  (sr, freqs[b] * 1.4f, g);
                else if (b == kBands - 1)  bands[b].highShelf (sr, freqs[b] * 0.8f, g);
                else                       bands[b].peak      (sr, freqs[b], 1.1f, g);
            }
        }
        level.setTarget (dbToGain (p (kBands)));
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            for (int b = 0; b < kBands; ++b) if (cache[b] != 0.0f) x = bands[b].process (x);
            d[i] = x * level.next();
        }
    }
private:
    Biquad bands[kBands];
    float cache[kBands] {};
    Smoothed level;
};
} // namespace ped
