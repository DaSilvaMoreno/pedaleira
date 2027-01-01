#pragma once
#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>

namespace ped
{
// Cancela o "retorno" de interfaces que devolvem pela entrada USB o som que o celular manda para elas
// (mixers de live como a Joyo Momix, a M-VAVE Pocket Amp...). Sem isso o som da pedaleira volta pela
// entrada, é processado de novo e vira eco/microfonia (medido em 19/12: laço de ~63 ms no Xiaomi).
//
// Como funciona:
//  1. Uma thread de fundo compara o que saiu com o que entrou (correlação cruzada GCC-PHAT, com o
//     espectro cruzado acumulado no tempo: o laço é sempre igual, as notas mudam) e acha o atraso do
//     laço. Esse atraso é a latência REAL de ida e volta (o Android informa menos que isso).
//  2. Na thread de áudio, um filtro adaptativo NLMS curto, centrado nesse atraso, aprende o ganho/cor
//     do retorno e subtrai da entrada a cópia do som que o app mesmo mandou.
// Thread de áudio: só processarEntrada/registrarSaida (sem alocação, sem trava).
class CanceladorRetorno : private juce::Thread
{
public:
    CanceladorRetorno() : juce::Thread ("Retorno") {}
    ~CanceladorRetorno() override { stopThread (3000); }

    std::atomic<bool>  ligado { true };
    std::atomic<int>   atrasoFixo { -1 };        // laço já medido (USB direto): >0 amostras, 0 = não há retorno, -1 = procurar
    std::atomic<int>   atrasoDetectado { -1 };   // amostras (taxa do áudio); -1 = nenhum retorno achado
    std::atomic<float> reducaoDb { 0.0f };       // quanto o retorno foi abaixado (só vale com retorno achado)

    double atrasoMs() const
    {
        const int d = atrasoEmUso();
        const double sr = taxa.load();
        return d > 0 && sr > 0.0 ? 1000.0 * d / sr : -1.0;
    }

    int atrasoEmUso() const { const int f = atrasoFixo.load (std::memory_order_relaxed); return f < 0 ? atrasoDetectado.load (std::memory_order_relaxed) : f > 0 ? f : -1; }

    // Fora da thread de áudio (audioDeviceAboutToStart).
    void prepare (double sr, int maxBlock)
    {
        taxa = sr;
        dec = sr > 60000.0 ? 8 : 4;
        hist.assign ((size_t) tamHist, 0.0f);
        brutos.assign ((size_t) juce::jmax (maxBlock, 256), 0.0f);
        pesos.fill (0.0f);
        t = 0;
        acDecIn = acDecOut = 0.0f; contDec = 0;
        fifo.reset();
        atrasoDetectado = -1;
        zerarPesos = true;
        reiniciarAnalise = true;
        if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
    }

    // Thread de áudio: x = entrada crua do instrumento (antes do ganho). Limpa o retorno no lugar.
    void processarEntrada (float* x, int n)
    {
        if ((int) brutos.size() < n) return;   // não deveria acontecer (prepare reserva folga)
        std::copy (x, x + n, brutos.data());

        const int d = atrasoEmUso();
        if (zerarPesos.exchange (false)) { pesos.fill (0.0f); dAtual = d; }
        if (d != dAtual) { pesos.fill (0.0f); dAtual = d; }

        // as referências precisam já ter saído: d - N/2 > n
        if (! ligado.load (std::memory_order_relaxed) || d <= 0 || d - N / 2 <= n || d + N > tamHist)
        {
            reducaoDb = 0.0f;
            return;
        }

        double eIn = 0.0, eOut = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const juce::int64 tau = t + i;
            const juce::int64 base = tau - d + N / 2;   // pesos[k] multiplica hist[base - k]
            float est = 0.0f, energia = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                const float r = hist[(size_t) ((base - k) & mascara)];
                est += pesos[(size_t) k] * r;
                energia += r * r;
            }
            const float e = x[i] - est;
            if (energia > 1.0e-6f * N && std::isfinite (e))
            {
                const float g = mu * e / (energia + 1.0e-3f);
                for (int k = 0; k < N; ++k)
                    pesos[(size_t) k] += g * hist[(size_t) ((base - k) & mascara)];
            }
            eIn += (double) x[i] * x[i];
            eOut += (double) e * e;
            x[i] = std::isfinite (e) ? e : 0.0f;
        }

        // proteção: se o filtro divergir (saída bem maior que a entrada), recomeça do zero
        if (eOut > 4.0 * eIn + 1.0e-9) { pesos.fill (0.0f); std::copy (brutos.data(), brutos.data() + n, x); }
        else if (eIn > 1.0e-7)
        {
            const float r = (float) (10.0 * std::log10 ((eIn + 1.0e-12) / (eOut + 1.0e-12)));
            reducaoDb = 0.98f * reducaoDb.load (std::memory_order_relaxed) + 0.02f * r;
        }
    }

    // Thread de áudio: y = o que foi para a saída (mono). Chamar depois de processarEntrada, no mesmo bloco.
    void registrarSaida (const float* y, int n)
    {
        const int dd = dec.load (std::memory_order_relaxed);
        const int nb = (int) brutos.size();
        for (int i = 0; i < n; ++i)
        {
            hist[(size_t) ((t + i) & mascara)] = y[i];
            // análise: decimado (média de 'dd' amostras); a entrada vai crua (antes do cancelamento)
            acDecIn += i < nb ? brutos[(size_t) i] : 0.0f;
            acDecOut += y[i];
            if (++contDec >= dd)
            {
                const float a = acDecIn / (float) dd, b = acDecOut / (float) dd;
                acDecIn = acDecOut = 0.0f; contDec = 0;
                int s1, z1, s2, z2;
                fifo.prepareToWrite (1, s1, z1, s2, z2);
                if (z1 > 0) { fifoIn[(size_t) s1] = a; fifoOut[(size_t) s1] = b; fifo.finishedWrite (1); }
            }
        }
        t += n;
    }

private:
    // Menor laço aceito. No Android a ida e volta pela USB nunca chega perto disto (63 ms no Xiaomi); abaixo, o que a
    // análise acha é a repetição da própria nota (9 ms = Lá de 110 Hz): cancelaria a guitarra e deixaria o eco passar.
   #if JUCE_ANDROID
    static constexpr double kMenorLaco = 0.025;
   #else
    static constexpr double kMenorLaco = 0.008;
   #endif
    static constexpr int N = 192;                 // taps do NLMS (4 ms a 48 kHz) em volta do atraso
    static constexpr int tamHist = 1 << 15;       // 0,68 s a 48 kHz
    static constexpr juce::int64 mascara = tamHist - 1;
    static constexpr float mu = 0.03f;            // passo pequeno: a guitarra está sempre "falando junto"

    std::atomic<double> taxa { 48000.0 };
    std::atomic<int> dec { 4 };
    std::vector<float> hist, brutos;
    std::array<float, N> pesos {};
    juce::int64 t = 0;
    int dAtual = -1;
    std::atomic<bool> zerarPesos { false }, reiniciarAnalise { false };
    float acDecIn = 0.0f, acDecOut = 0.0f;
    int contDec = 0;

    // fila áudio -> análise (sinais decimados)
    static constexpr int tamFifo = 1 << 16;
    juce::AbstractFifo fifo { tamFifo };
    std::vector<float> fifoIn = std::vector<float> ((size_t) tamFifo, 0.0f), fifoOut = std::vector<float> ((size_t) tamFifo, 0.0f);

    // ---------------- análise (thread de fundo) ----------------
    static constexpr int ordemFFT = 14, tamFFT = 1 << ordemFFT, janela = tamFFT / 2;

    void run() override
    {
        juce::dsp::FFT fft (ordemFFT);
        std::vector<float> anelIn ((size_t) janela, 0.0f), anelOut ((size_t) janela, 0.0f);
        std::vector<float> bufA ((size_t) tamFFT * 2), bufB ((size_t) tamFFT * 2), r ((size_t) tamFFT * 2);
        std::vector<std::complex<double>> cruzado ((size_t) tamFFT / 2 + 1);
        int pos = 0, novos = 0, acertos = 0, falhas = 0, ultimoLag = -1, estimativas = 0;

        while (! threadShouldExit())
        {
            wait (200);
            if (reiniciarAnalise.exchange (false))
            {
                std::fill (cruzado.begin(), cruzado.end(), std::complex<double> {});
                std::fill (anelIn.begin(), anelIn.end(), 0.0f);
                std::fill (anelOut.begin(), anelOut.end(), 0.0f);
                pos = novos = acertos = falhas = estimativas = 0; ultimoLag = -1;
            }

            // puxa da fila
            int s1, z1, s2, z2;
            fifo.prepareToRead (fifo.getNumReady(), s1, z1, s2, z2);
            auto copiar = [&] (int s, int z)
            {
                for (int i = 0; i < z; ++i)
                {
                    anelIn[(size_t) pos] = fifoIn[(size_t) (s + i)];
                    anelOut[(size_t) pos] = fifoOut[(size_t) (s + i)];
                    pos = (pos + 1) % janela;
                }
            };
            copiar (s1, z1); copiar (s2, z2);
            fifo.finishedRead (z1 + z2);
            novos += z1 + z2;

            const int decA = dec.load();
            const double fsd = taxa.load() / decA;
            if (novos < (int) (fsd * 0.5)) continue;   // uma estimativa a cada ~0,5 s
            novos = 0;

            // só analisa se saiu som de verdade
            double eOut = 0.0, eIn = 0.0;
            for (int i = 0; i < janela; ++i) { eOut += (double) anelOut[(size_t) i] * anelOut[(size_t) i]; eIn += (double) anelIn[(size_t) i] * anelIn[(size_t) i]; }
            if (eOut / janela < 1.0e-7 || eIn / janela < 1.0e-8) continue;

            // janelas em ordem cronológica, com zero-padding (correlação linear)
            std::fill (bufA.begin(), bufA.end(), 0.0f);
            std::fill (bufB.begin(), bufB.end(), 0.0f);
            for (int i = 0; i < janela; ++i)
            {
                const int j = (pos + i) % janela;
                const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (janela - 1));
                bufA[(size_t) i] = anelIn[(size_t) j] * w;
                bufB[(size_t) i] = anelOut[(size_t) j] * w;
            }
            fft.performRealOnlyForwardTransform (bufA.data(), true);
            fft.performRealOnlyForwardTransform (bufB.data(), true);

            // espectro cruzado acumulado: entrada x conj(saída) -> pico no atraso da entrada em relação à saída
            for (int k = 0; k <= tamFFT / 2; ++k)
            {
                const std::complex<double> a (bufA[(size_t) (2 * k)], bufA[(size_t) (2 * k + 1)]);
                const std::complex<double> b (bufB[(size_t) (2 * k)], bufB[(size_t) (2 * k + 1)]);
                auto c = a * std::conj (b);
                const double m = std::abs (c);
                if (m > 0.0) c /= m;                       // PHAT por quadro: cada quadro pesa igual
                cruzado[(size_t) k] = 0.85 * cruzado[(size_t) k] + 0.15 * c;
            }
            ++estimativas;

            // volta para o tempo (PHAT de novo no acumulado)
            std::fill (r.begin(), r.end(), 0.0f);
            for (int k = 0; k <= tamFFT / 2; ++k)
            {
                auto c = cruzado[(size_t) k];
                const double m = std::abs (c);
                if (m > 0.0) c /= m;
                const double peso = std::abs (cruzado[(size_t) k]);   // coerência: faixas consistentes pesam mais
                r[(size_t) (2 * k)] = (float) (c.real() * peso);
                r[(size_t) (2 * k + 1)] = (float) (c.imag() * peso);
            }
            fft.performRealOnlyInverseTransform (r.data());

            const int lagMin = (int) (kMenorLaco * fsd), lagMax = juce::jmin (janela - 1, (int) (0.45 * fsd));
            int melhor = -1; float pico = 0.0f; double soma = 0.0;
            for (int L = lagMin; L <= lagMax; ++L)
            {
                const float v = r[(size_t) L];
                soma += std::abs (v);
                if (v > pico) { pico = v; melhor = L; }
            }
            const double media = soma / (lagMax - lagMin + 1);
            const double confianca = media > 0.0 ? pico / media : 0.0;

            if (estimativas >= 3 && confianca > 12.0 && melhor > 0)
            {
                acertos = (std::abs (melhor - ultimoLag) <= 1) ? acertos + 1 : 0;
                ultimoLag = melhor;
                falhas = 0;
                if (acertos >= 2)
                {
                    // refina com interpolação parabólica e passa para a taxa do áudio
                    const float y0 = r[(size_t) (melhor - 1)], y1 = r[(size_t) melhor], y2 = r[(size_t) (melhor + 1)];
                    const float den = y0 - 2.0f * y1 + y2;
                    const float frac = std::abs (den) > 1.0e-12f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (y0 - y2) / den) : 0.0f;
                    const int d = juce::roundToInt ((melhor + frac) * decA);
                    const int atual = atrasoDetectado.load();
                    if (atual < 0 || std::abs (d - atual) > decA)
                        atrasoDetectado = d;
                }
            }
            else if (++falhas >= 12)   // ~6 s sem sinal de retorno: desliga o cancelamento
            {
                atrasoDetectado = -1;
                acertos = 0;
            }
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CanceladorRetorno)
};
} // namespace ped
