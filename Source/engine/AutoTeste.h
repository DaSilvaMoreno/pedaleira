#pragma once
// Teste de estresse dos pedais, rodado no próprio aparelho (só para desenvolvimento).
// Liga quando existe o arquivo "autoteste" na pasta de dados do app:
//   adb shell run-as com.moreno.pedaleira touch files/Pedaleira/autoteste
// Cada pedal processa um sinal de teste (nota + ruído + silêncio) com parâmetros no padrão, no
// mínimo, no máximo e sorteados. O resultado sai no logcat com a marca "AUTOTESTE".
#include "PedalBoard.h"
#include <juce_core/juce_core.h>
#include <thread>

namespace ped
{
struct AutoTeste
{
    static juce::File sinal()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Pedaleira").getChildFile ("autoteste");
    }

    static void talvezRodar()
    {
        if (! sinal().existsAsFile()) return;
        sinal().deleteFile();   // roda uma vez por pedido
        std::thread ([] { rodar(); }).detach();
    }

    static void log (const juce::String& s) { juce::Logger::outputDebugString ("AUTOTESTE " + s); }

    // IR de caixa (convolução): um impulso tem que sair em 0 e em 250 ms com um IR de "eco".
    // Testa também o IR carregado antes do prepare, que é o que acontece ao abrir o app.
    static int testeIR()
    {
        constexpr double sr = 48000.0;
        constexpr int bloco = 256;
        int problemas = 0;
        for (int antes = 0; antes < 2; ++antes)
        {
            Cabinet cab;
            juce::AudioBuffer<float> ir (1, 19200);
            ir.clear();
            ir.setSample (0, 0, 0.7f);
            ir.setSample (0, 12000, 0.7f);
            if (antes == 1) cab.carregarIR (std::move (ir), sr, "teste");
            cab.prepare (sr, bloco);
            if (antes == 0) cab.carregarIR (std::move (ir), sr, "teste");
            std::vector<float> buf ((size_t) bloco, 0.0f);
            for (int k = 0; k < 600 && ! cab.irPronto(); ++k)   // a Convolution prepara o IR em segundo plano
            {
                std::fill (buf.begin(), buf.end(), 0.0f);
                cab.process (buf.data(), bloco);
                juce::Thread::sleep (5);
            }
            const bool pronto = cab.irPronto();
            for (int k = 0; k < 100; ++k) { std::fill (buf.begin(), buf.end(), 0.0f); cab.process (buf.data(), bloco); }   // fim da troca suave
            std::vector<float> saida;
            for (int pos = 0; pos < 16384; pos += bloco)
            {
                std::fill (buf.begin(), buf.end(), 0.0f);
                if (pos == 0) buf[0] = 1.0f;
                cab.process (buf.data(), bloco);
                saida.insert (saida.end(), buf.begin(), buf.end());
            }
            auto picoEm = [&] (int a, int b) { float m = 0.0f; for (int i = a; i < b; ++i) m = std::max (m, std::abs (saida[(size_t) i])); return m; };
            const float p0 = picoEm (0, 64), p250 = picoEm (11950, 12050), fora = picoEm (300, 11700);
            const bool ok = pronto && p0 > 0.05f && p250 > 0.05f && std::abs (p0 - p250) < 0.25f * p0 && fora < 0.02f;
            if (! ok) ++problemas;
            log (juce::String (ok ? "IR ok" : "PROBLEMA IR") + (antes ? " (carregado antes do prepare)" : " (depois do prepare)")
                 + " pronto=" + juce::String ((int) pronto) + " pico0=" + juce::String (p0, 3) + " pico250ms=" + juce::String (p250, 3)
                 + " fora=" + juce::String (fora, 4));
        }
        return problemas;
    }

    static void rodar()
    {
        constexpr double sr = 48000.0;
        constexpr int bloco = 256, total = (int) (sr * 3.0);
        auto board = std::make_unique<PedalBoard>();
        juce::Random rnd (12345);
        std::vector<float> buf ((size_t) bloco);
        int problemas = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();

        for (int i = 0; i < board->size(); ++i)
        {
            auto& p = board->pedal (i);
            const juce::String id (p.id());
            // pedais que geram som sozinhos: o "rabo" no silêncio é esperado
            const bool geraSom = id == "drums" || id == "metronome" || id == "looper" || id == "freeze" || id == "basssynth";
            float piorPico = 0.0f, piorCauda = 0.0f;
            juce::String piorCfg;

            for (int cfg = 0; cfg < 7; ++cfg)
            {
                // 0 padrão, 1 mínimo, 2 máximo, 3..6 sorteados
                for (int k = 0; k < p.numParams(); ++k)
                {
                    const auto& in = p.paramInfo (k);
                    const float v = cfg == 0 ? in.def : cfg == 1 ? in.min : cfg == 2 ? in.max
                                  : in.min + rnd.nextFloat() * (in.max - in.min);
                    p.setParam (k, v);
                }
                p.prepare (sr, bloco);
                p.reset();

                int naoFinitos = 0;
                float pico = 0.0f;
                double caudaQ = 0.0; int caudaN = 0;
                float fase = 0.0f, env = 1.0f;
                juce::uint32 semente = 777u;
                for (int pos = 0; pos < total; pos += bloco)
                {
                    const int n = std::min (bloco, total - pos);
                    for (int s = 0; s < n; ++s)
                    {
                        const int t = pos + s;
                        float x = 0.0f;
                        if (t < (int) sr)   // 1 s: nota grave com harmônicos, "palhetada" a cada 0,25 s
                        {
                            if (t % 12000 == 0) env = 1.0f;
                            fase += 110.0f / (float) sr; if (fase >= 1.0f) fase -= 1.0f;
                            x = (std::sin (kTwoPi * fase) + 0.4f * std::sin (2.0f * kTwoPi * fase) + 0.2f * std::sin (3.0f * kTwoPi * fase)) * 0.45f * env;
                            env *= 0.99993f;
                        }
                        else if (t < (int) (sr * 1.5))   // 0,5 s de ruído
                        {
                            semente = semente * 1664525u + 1013904223u;
                            x = (float) (int) semente * (0.5f / 2147483648.0f);
                        }
                        buf[(size_t) s] = x;
                    }
                    p.processar (buf.data(), n);
                    for (int s = 0; s < n; ++s)
                    {
                        const float y = buf[(size_t) s];
                        if (! std::isfinite (y)) { ++naoFinitos; continue; }
                        pico = std::max (pico, std::abs (y));
                        if (pos + s >= total - (int) (sr * 0.25)) { caudaQ += (double) y * y; ++caudaN; }
                    }
                }
                const float cauda = caudaN > 0 ? (float) std::sqrt (caudaQ / caudaN) : 0.0f;
                const bool ruim = naoFinitos > 0 || pico > 8.0f || (! geraSom && cauda > 0.3f);
                if (ruim)
                {
                    ++problemas;
                    juce::String params;
                    for (int k = 0; k < p.numParams(); ++k) params << p.paramInfo (k).id << "=" << juce::String (p.getParam (k), 2) << " ";
                    log ("PROBLEMA " + id + " cfg" + juce::String (cfg) + " naoFinitos=" + juce::String (naoFinitos)
                         + " pico=" + juce::String (pico, 2) + " cauda=" + juce::String (cauda, 3) + " | " + params);
                }
                if (pico > piorPico) { piorPico = pico; piorCfg = "cfg" + juce::String (cfg); }
                piorCauda = std::max (piorCauda, cauda);
            }
            log (id.paddedRight (' ', 12) + " pico=" + juce::String (piorPico, 2) + " (" + piorCfg + ") cauda=" + juce::String (piorCauda, 3));
            // volta ao padrão para não deixar nada estranho
            for (int k = 0; k < p.numParams(); ++k) p.setParam (k, p.paramInfo (k).def);
        }
        problemas += testeIR();
        log ("FIM: " + juce::String (board->size()) + " pedais, " + juce::String (problemas) + " problemas, "
             + juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) + " s");
    }
};
} // namespace ped
