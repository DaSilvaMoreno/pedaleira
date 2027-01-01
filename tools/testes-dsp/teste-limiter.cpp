// Teste do limiter da saída. Compilar a partir da raiz do projeto, por exemplo:
//   clang++ -O2 -std=c++20 -ISource/dsp tools/testes-dsp/teste-limiter.cpp -o teste-limiter
#include "LimiterSaida.h"
#include <cstdio>
using namespace ped;

static int falhas = 0;
static void confere (bool ok, const char* nome, double valor)
{
    std::printf ("%s  %s (%.3f)\n", ok ? "ok   " : "FALHA", nome, valor);
    if (! ok) ++falhas;
}

// distorção (tudo o que não é a fundamental) em %, no último segundo; f inteiro
static double distorcao (const std::vector<float>& x, int sr, int f)
{
    double s = 0, c = 0, t = 0;
    const int ini = (int) x.size() - sr;
    for (int i = 0; i < sr; ++i)
    {
        const double w = 2.0 * 3.14159265358979 * f * i / sr, v = x[(size_t) (ini + i)];
        s += v * std::sin (w); c += v * std::cos (w); t += v * v;
    }
    const double fund = 2.0 * (s * s + c * c) / sr;
    return 100.0 * std::sqrt (std::max (0.0, t - fund) / t);
}

int main()
{
    for (int sr : { 44100, 48000, 96000 })
    {
        std::printf ("--- %d Hz\n", sr);
        LimiterSaida l;

        // abaixo do teto: idêntico
        l.prepare (sr);
        double dif = 0;
        for (int i = 0; i < sr; ++i)
        {
            const float x = 0.88f * std::sin (kTwoPi * 220.0f * (float) i / (float) sr);
            dif = std::max (dif, (double) std::fabs (x * l.proximo (std::fabs (x)) - x));
        }
        confere (dif == 0.0, "abaixo do teto passa intacto", dif);

        // ruído com saltos de volume enormes: nunca passa do teto
        l.prepare (sr);
        double pico = 0; unsigned r = 1;
        for (int i = 0; i < 4 * sr; ++i)
        {
            r = r * 1664525u + 1013904223u;
            const float vol = (i / (sr / 7)) % 3 == 0 ? 8.0f : (i / (sr / 7)) % 3 == 1 ? 0.3f : 1.5f;
            const float x = (float) (int) r / 2147483648.0f * vol;
            pico = std::max (pico, (double) std::fabs (x * l.proximo (std::fabs (x))));
        }
        confere (pico <= LimiterSaida::kTeto + 1.0e-5, "nunca passa do teto", pico);

        // notas 6 dB acima do máximo: distorção do limiter contra a do corte seco antigo
        for (int f : { 31, 82, 220, 1319 })
        {
            l.prepare (sr);
            std::vector<float> a, b;
            for (int i = 0; i < 3 * sr; ++i)
            {
                const float x = 2.0f * (float) std::sin (2.0 * 3.14159265358979 * f * i / sr);
                a.push_back (x * l.proximo (std::fabs (x)));
                b.push_back (clampf (x, -1.0f, 1.0f));
            }
            const double da = distorcao (a, sr, f), db = distorcao (b, sr, f);
            std::printf ("       %4d Hz a +6 dB: corte antigo %.1f %%, limiter %.3f %%\n", f, db, da);
            confere (da < 1.0, "distorcao abaixo de 1 %", da);
        }

        // depois do pico o volume volta ao normal
        l.prepare (sr);
        l.proximo (4.0f);
        float g = 0;
        for (int i = 0; i < 2 * sr; ++i) g = l.proximo (0.1f);
        confere (g == 1.0f, "volume volta ao normal", g);
    }
    std::printf ("%d falhas\n", falhas);
    return falhas;
}
