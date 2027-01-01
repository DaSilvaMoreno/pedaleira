#pragma once
// Curva de distorção sem "chiado digital" (aliasing): em vez de aplicar a curva amostra por amostra,
// usa a média dela entre uma amostra e a próxima (antiderivada de 1ª ordem, ADAA), somada ao oversampling.
// A curva e a integral ficam em tabela, montada uma vez fora da thread de áudio.
#include <array>
#include <cmath>

namespace ped
{
class TabelaCurva
{
public:
    static constexpr int kR = 12, kPorUnidade = 64, kN = 2 * kR * kPorUnidade + 1;   // de -12 a +12; fora disso a curva já saturou

    template <typename F> explicit TabelaCurva (F&& curva)
    {
        const double h = 1.0 / kPorUnidade;
        double soma = 0.0;
        for (int i = 0; i < kN; ++i)
        {
            const double x = -kR + i * h;
            if (i > 0)   // Simpson em 8 pedaços por passo
                for (int k = 0; k < 8; ++k)
                {
                    const double a = x - h + k * h / 8, b = a + h / 8;
                    soma += (b - a) / 6.0 * (curva (a) + 4.0 * curva (0.5 * (a + b)) + curva (b));
                }
            f[(size_t) i] = curva (x);
            g[(size_t) i] = soma;
        }
    }

    inline double valor (double x) const
    {
        if (x <= -kR) return f.front();
        if (x >= kR)  return f.back();
        const double pos = (x + kR) * kPorUnidade;
        const int i = std::min ((int) pos, kN - 2);
        return f[(size_t) i] + (f[(size_t) i + 1] - f[(size_t) i]) * (pos - i);
    }
    // integral da curva (Hermite cúbica: a derivada exata é a própria curva)
    inline double integral (double x) const
    {
        if (x <= -kR) return g.front() + (x + kR) * f.front();
        if (x >= kR)  return g.back()  + (x - kR) * f.back();
        const double pos = (x + kR) * kPorUnidade;
        const int i = std::min ((int) pos, kN - 2);
        const double t = pos - i, h = 1.0 / kPorUnidade;
        const double g0 = g[(size_t) i], dg = g[(size_t) i + 1] - g0;
        const double m0 = f[(size_t) i] * h, m1 = f[(size_t) i + 1] * h;
        return g0 + t * (m0 + t * ((3.0 * dg - 2.0 * m0 - m1) + t * (m0 + m1 - 2.0 * dg)));
    }

private:
    std::array<double, kN> f {}, g {};
};

// Estado de um estágio de distorção (um por curva em série).
struct CurvaAA
{
    double x1 = 0.0, g1 = 0.0;
    void reset (const TabelaCurva& t) { x1 = 0.0; g1 = t.integral (0.0); }
    inline float process (const TabelaCurva& t, float entrada)
    {
        // entrada inválida ou absurda não pode ficar presa no estado
        const double x = std::isfinite (entrada) ? std::min (1.0e5, std::max (-1.0e5, (double) entrada)) : 0.0;
        const double gx = t.integral (x), dx = x - x1;
        const double y = std::fabs (dx) > 1.0e-3 ? (gx - g1) / dx : t.valor (0.5 * (x + x1));
        x1 = x; g1 = gx;
        return (float) y;
    }
};
} // namespace ped
