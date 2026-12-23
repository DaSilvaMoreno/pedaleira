#pragma once
// Oversampling 4x leve (filtros Butterworth de 6ª ordem) para reduzir aliasing nas distorções.
#include "DspUtil.h"

namespace ped
{
class Oversampler4x
{
public:
    static constexpr int kFactor = 4;

    void prepare (double baseRate, int maxBlock)
    {
        const double osRate = baseRate * kFactor;
        const float  fc     = (float) (0.45 * baseRate); // 90% do Nyquist original (21,6 kHz em 48k)
        const float qs[3] = { 0.5176f, 0.7071f, 1.9319f };
        for (int i = 0; i < 3; ++i) { up[i].lowPass (osRate, fc, qs[i]); down[i] = up[i]; }
        buffer.assign ((size_t) (maxBlock * kFactor), 0.0f);
        reset();
    }
    void reset() { for (auto& b : up) b.reset(); for (auto& b : down) b.reset(); }

    // Gera o bloco em 4x e devolve ponteiro (tamanho n * 4).
    float* upsample (const float* in, int n)
    {
        float* o = buffer.data();
        for (int i = 0; i < n; ++i)
            for (int k = 0; k < kFactor; ++k)
            {
                float x = (k == 0) ? in[i] * (float) kFactor : 0.0f;
                for (auto& b : up) x = b.process (x);
                o[i * kFactor + k] = x;
            }
        return o;
    }

    void downsample (float* out, int n)
    {
        const float* o = buffer.data();
        for (int i = 0; i < n; ++i)
        {
            float y = 0.0f;
            for (int k = 0; k < kFactor; ++k)
            {
                float x = o[i * kFactor + k];
                for (auto& b : down) x = b.process (x);
                y = x; // decimação: fica com a última
            }
            out[i] = y;
        }
    }

    int latencySamples() const { return 2; } // aproximado (fase dos IIR)

private:
    Biquad up[3], down[3];
    std::vector<float> buffer;
};
} // namespace ped
