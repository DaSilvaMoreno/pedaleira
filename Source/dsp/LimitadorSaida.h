#pragma once
#include "DspUtil.h"
#include <array>

namespace ped
{
// Limitador da saída: segura os picos em -1 dBFS baixando o volume com ~1 ms de antecedência,
// em vez de cortar a onda (o corte seco soa "estourado"). Sem alocação na thread de áudio.
// Ganho = média de L valores do mínimo em janela de L: nunca passa do teto.
class LimitadorSaida
{
public:
    static constexpr int kMax = 192;      // 1 ms até 192 kHz
    static constexpr float kTeto = 0.891f; // -1 dBFS

    void prepare (double sr)
    {
        L = std::max (8, std::min (kMax, (int) (sr * 0.001)));
        solta = timeCoef (120.0f, sr);
        reset();
    }
    void reset()
    {
        dl.fill (0.0f); dr.fill (0.0f); pedido.fill (1.0f); ganho.fill (1.0f);
        env = 1.0f; soma = (double) L; p = 0;
    }
    inline void process (float& l, float& r)
    {
        const float pico = std::max (std::fabs (l), std::fabs (r));
        pedido[(size_t) p] = pico > kTeto ? kTeto / pico : 1.0f;
        float m = 1.0f;
        for (int i = 0; i < L; ++i) m = std::min (m, pedido[(size_t) i]);
        env = m < env ? m : m + (env - m) * solta;
        soma += (double) env - (double) ganho[(size_t) p];
        ganho[(size_t) p] = env;
        dl[(size_t) p] = l; dr[(size_t) p] = r;
        if (++p >= L) p = 0;               // p aponta agora para a amostra mais antiga (L - 1 atrás)
        const float g = (float) (soma / L);
        l = clampf (dl[(size_t) p] * g, -1.0f, 1.0f);
        r = clampf (dr[(size_t) p] * g, -1.0f, 1.0f);
    }

private:
    std::array<float, kMax> dl {}, dr {}, pedido {}, ganho {};
    int L = 48, p = 0;
    float env = 1.0f, solta = 0.999f;
    double soma = 48.0;
};
} // namespace ped
