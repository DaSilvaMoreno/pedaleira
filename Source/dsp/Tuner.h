#pragma once
// Afinador: a thread de áudio só empurra amostras numa FIFO sem trava;
// a detecção (YIN) roda na UI, ~15 vezes por segundo.
#include "DspUtil.h"
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace ped
{
class Tuner
{
public:
    struct Leitura { bool valida = false; float hz = 0.0f; int midi = 0; float cents = 0.0f; };

    // buffers alocados uma vez só: prepare() pode rodar enquanto a UI analisa
    Tuner() : fifoBuf ((size_t) kFifo, 0.0f), analysis ((size_t) kWindow, 0.0f), yin ((size_t) kWindow / 2, 0.0f) {}

    void prepare (double sampleRate)
    {
        // sr/decim são lidos pela UI: atômicos para não haver corrida
        sr = sampleRate;
        decim = sampleRate > 60000.0 ? 4 : 2;          // analisa a ~24 kHz (suficiente até ~1,2 kHz)
        decLp.lowPass (sampleRate, 1500.0f, 0.7f);
        decLp.reset();
    }

    // Thread de áudio.
    void push (const float* d, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float x = decLp.process (d[i]);
            if (++decCount < decim) continue;
            decCount = 0;
            int s1, z1, s2, z2;
            fifo.prepareToWrite (1, s1, z1, s2, z2);
            if (z1 > 0) { fifoBuf[(size_t) s1] = x; fifo.finishedWrite (1); }
        }
    }

    // Thread da UI. referenciaLa = 440 Hz padrão.
    Leitura analisar (float referenciaLa = 440.0f)
    {
        // pega tudo que chegou, mantendo a janela deslizante
        int s1, z1, s2, z2;
        const int ready = fifo.getNumReady();
        fifo.prepareToRead (ready, s1, z1, s2, z2);
        auto append = [this] (const float* src, int cnt)
        {
            if (cnt <= 0) return;
            if (cnt >= kWindow) { std::copy (src + cnt - kWindow, src + cnt, analysis.begin()); return; }
            std::move (analysis.begin() + cnt, analysis.end(), analysis.begin());
            std::copy (src, src + cnt, analysis.end() - cnt);
        };
        append (fifoBuf.data() + s1, z1);
        append (fifoBuf.data() + s2, z2);
        fifo.finishedRead (z1 + z2);

        Leitura r;
        const double rate = sr.load() / decim.load();
        float rms = 0.0f;
        for (float v : analysis) rms += v * v;
        rms = std::sqrt (rms / (float) kWindow);
        if (rms < 0.003f) return r; // silêncio

        // YIN: diferença cumulativa normalizada
        const int half = kWindow / 2;
        const int minLag = (int) (rate / 1200.0), maxLag = std::min (half - 1, (int) (rate / 28.0));
        yin[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float sum = 0.0f;
            for (int i = 0; i < half; ++i) { const float dlt = analysis[(size_t) i] - analysis[(size_t) (i + tau)]; sum += dlt * dlt; }
            running += sum;
            yin[(size_t) tau] = running > 0.0f ? sum * (float) tau / running : 1.0f;
        }
        int tauEst = -1;
        for (int tau = std::max (2, minLag); tau < maxLag; ++tau)
            if (yin[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < maxLag && yin[(size_t) (tau + 1)] < yin[(size_t) tau]) ++tau;
                tauEst = tau; break;
            }
        if (tauEst < 0) return r;

        // interpolação parabólica
        const float a = yin[(size_t) (tauEst - 1)], b = yin[(size_t) tauEst], c = yin[(size_t) (tauEst + 1)];
        const float den = a - 2.0f * b + c;
        const float better = (float) tauEst + (std::fabs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f);
        r.hz = (float) rate / better;
        const float notaReal = 69.0f + 12.0f * std::log2 (r.hz / referenciaLa);
        r.midi = (int) std::lround (notaReal);
        r.cents = (notaReal - (float) r.midi) * 100.0f;
        r.valida = true;
        return r;
    }

    static juce::String nomeNota (int midi)
    {
        static const char* nomes[] = { "Dó", "Dó#", "Ré", "Mi♭", "Mi", "Fá", "Fá#", "Sol", "Lá♭", "Lá", "Si♭", "Si" };
        return juce::String (juce::CharPointer_UTF8 (nomes[((midi % 12) + 12) % 12])) + juce::String (midi / 12 - 1);
    }

private:
    static constexpr int kFifo = 16384, kWindow = 4096;
    std::atomic<double> sr { 48000.0 };
    std::atomic<int> decim { 2 };
    int decCount = 0;
    Biquad decLp;
    juce::AbstractFifo fifo { kFifo };
    std::vector<float> fifoBuf, analysis, yin;
};
} // namespace ped
