// Troca de preset com o som tocando: o volume tem que descer e voltar sem estalo, e rápido.
// Precisa do motor inteiro (AudioEngine e módulos da JUCE); usar os .obj do app para Windows, menos o Main.obj.
#include <JuceHeader.h>
#include "engine/Presets.h"
#include <cstdio>
#include <thread>

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    ped::AudioEngine e;
    e.emPlugin = true;
    e.mudo = false;
    e.volumeSaidaDb = -18.0f;   // longe do limiter: aqui só interessa a troca
    constexpr int sr = 48000, bloco = 128;
    e.preparar (sr, bloco);
    ped::Presets ps (e);
    std::atomic<bool> fim { false };
    std::vector<float> saida;
    saida.reserve (sr * 60);
    std::atomic<int> pos { 0 };
    std::atomic<bool> calar { false };   // pausa na guitarra; depois dela entra uma nota nova
    std::thread audio ([&]
    {
        float in[bloco], l[bloco], r[bloco], vol = 1.0f;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; ! fim; ++k)
        {
            for (int i = 0; i < bloco; ++i) in[i] = (vol = juce::jlimit (0.0f, 1.0f, vol + (calar ? -1.0f : 1.0f) / (0.015f * sr))) * 0.2f * (float) std::sin (2.0 * 3.14159265358979 * 110.0 * (k * bloco + i) / sr);
            const float* ins[] = { in }; float* outs[] = { l, r };
            e.processar (ins, 1, outs, 2, bloco);
            saida.insert (saida.end(), l, l + bloco);
            pos = (int) saida.size();
            while (juce::Time::getMillisecondCounterHiRes() - t0 < 1000.0 * (k + 1) * bloco / sr) std::this_thread::yield();
        }
    });
    int falhas = 0, trocas = 0;
    std::vector<std::pair<int, double>> marcas;
    std::vector<juce::String> nomes;
    std::vector<int> notas;
    for (auto& it : ps.lista())
    {
        if (! it.fabrica) continue;
        std::this_thread::sleep_for (std::chrono::milliseconds (550));
        const int p = pos.load();
        const auto t = juce::Time::getMillisecondCounterHiRes();
        ps.aplicar (it);
        marcas.push_back ({ p, juce::Time::getMillisecondCounterHiRes() - t });
        nomes.push_back (it.nome);
        // referência: o ataque de uma nota nova neste preset, sem troca nenhuma
        std::this_thread::sleep_for (std::chrono::milliseconds (550));
        calar = true;
        std::this_thread::sleep_for (std::chrono::milliseconds (250));
        notas.push_back (pos.load());
        calar = false;
    }
    std::this_thread::sleep_for (std::chrono::milliseconds (550));
    fim = true; audio.join();
    for (size_t k = 0; k < marcas.size(); ++k)
    {
        ++trocas;
        const int p = marcas[k].first;
        auto salto = [&] (int a, int b) { float m = 0; for (int i = std::max (2, a); i < std::min (b, (int) saida.size()); ++i) m = std::max (m, std::fabs (saida[(size_t) i] - 2 * saida[(size_t) i - 1] + saida[(size_t) i - 2])); return m; };
        const float normal = std::max ({ salto (p - sr / 5, p - 256), salto (p + sr / 3, p + sr / 2), salto (notas[k], notas[k] + sr / 5) }), troca = salto (p - 128, p + sr / 5);
        int ini = -1, fimSil = -1;
        for (int i = p; i < p + sr / 5; ++i) if (std::fabs (saida[(size_t) i]) < 1.0e-6f && std::fabs (saida[(size_t) i + 32]) < 1.0e-6f) { if (ini < 0) ini = i; fimSil = i + 32; }
        const double sil = ini < 0 ? 0 : 1000.0 * (fimSil - ini) / sr;
        const bool ok = sil > 0 && sil < 40 && troca < normal * 1.5f + 0.001f && marcas[k].second < 80;
        if (! ok) ++falhas;
        std::printf ("%s silencio %4.1f ms, chamada %4.1f ms, degrau %.4f (tocando %.4f)  %s\n", ok ? "ok   " : "FALHA", sil, marcas[k].second, troca, normal, nomes[k].toRawUTF8());
    }
    std::printf ("%d trocas, %d falhas\n", trocas, falhas);
    return falhas;
}
