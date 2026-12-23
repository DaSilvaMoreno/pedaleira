#pragma once
#include "Effect.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace ped
{
// ---------------- Delay (digital ou "analógico" com filtro e modulação) ----------------
class Delay : public Effect
{
public:
    static constexpr float kMaxMs = 2000.0f;

    Delay()
    {
        static const char* const modos[] = { "Digital", "Analógico", "Fita" };
        static const ParamInfo pTime { "time",     "Tempo",    20.0f, kMaxMs, 380.0f, "ms", 400.0f };
        static const ParamInfo pFb   { "feedback", "Repetições",0.0f, 95.0f, 35.0f, "%" };
        static const ParamInfo pMix  { "mix",      "Mistura",   0.0f, 100.0f, 30.0f, "%" };
        static const ParamInfo pTone { "tone",     "Tom",       0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pMod  { "mod",      "Modulação", 0.0f, 100.0f, 15.0f, "%" };
        static const ParamInfo pMode { "mode",     "Modo",      0.0f, 2.0f, 0.0f, "", 0.0f, modos };
        addParam (pTime); addParam (pFb); addParam (pMix); addParam (pTone); addParam (pMod); addParam (pMode);
    }
    const char* id() const override   { return "delay"; }
    const char* nome() const override { return "Delay"; }
    Category categoria() const override { return Category::Tempo; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        dl.prepare ((int) (s * (kMaxMs + 50.0f) * 0.001f));
        time.prepare (s, 250.0f); time.snap (p (0) * 0.001f * (float) s);
        lfo.reset();
        reset();
    }
    void reset() override { dl.reset(); lp.reset(); hp.reset(); }

    void process (float* d, int n) override
    {
        const int modo = (int) std::lround (p (5));
        const bool analog = modo >= 1, fita = modo == 2;
        const float t = p (3) * 0.01f;
        lp.setCutoff (sr, fita ? 900.0f + 3000.0f * t : analog ? 1200.0f + 3500.0f * t : 2000.0f + 14000.0f * t);
        hp.setCutoff (sr, fita ? 150.0f : 80.0f);
        lfo.setRate (sr, fita ? 0.9f : analog ? 0.6f : 0.25f);
        flutter.setRate (sr, 6.3f);
        time.setTarget (p (0) * 0.001f * (float) sr);
        const float fb = p (1) * 0.01f, mix = p (2) * 0.01f;
        const float modAmt = p (4) * 0.01f * (fita ? 0.004f : 0.002f) * (float) sr; // até 2 ms (fita: 4 ms)
        const float flut = fita ? 0.00025f * (float) sr * (0.3f + p (4) * 0.01f) : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            const float dt = std::max (2.0f, time.next() + modAmt * lfo.sine() + flut * flutter.sine());
            float wet = dl.read (dt);
            float fbSig = hp.hp (lp.lp (wet)) * fb;
            if (analog) fbSig = std::tanh (fbSig * (fita ? 1.8f : 1.2f)) / (fita ? 1.8f : 1.2f); // satura as repetições (ganho do laço = fb)
            dl.push (x + fbSig);
            d[i] = x + wet * mix;
        }
    }
private:
    DelayLine dl; OnePole lp, hp; Lfo lfo, flutter; Smoothed time;
};

// ---------------- Reverb ----------------
class Reverb : public Effect
{
public:
    Reverb()
    {
        static const ParamInfo pSize { "size",  "Tamanho",  0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pDamp { "damp",  "Abafar",   0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pMix  { "mix",   "Mistura",  0.0f, 100.0f, 25.0f, "%" };
        static const ParamInfo pLow  { "lowcut","Corte grave", 20.0f, 500.0f, 120.0f, "Hz", 120.0f };
        static const char* const tipos[] = { "Sala", "Hall", "Placa" };
        static const ParamInfo pTipo { "type",     "Tipo",       0.0f, 2.0f, 1.0f, "", 0.0f, tipos };
        static const ParamInfo pPre  { "predelay", "Pré-atraso", 0.0f, 150.0f, 20.0f, "ms" };
        addParam (pSize); addParam (pDamp); addParam (pMix); addParam (pLow); addParam (pTipo); addParam (pPre);
    }
    const char* id() const override   { return "reverb"; }
    const char* nome() const override { return "Reverb"; }
    Category categoria() const override { return Category::Tempo; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        rv.setSampleRate (s);          // aloca: só aqui, fora do áudio
        pre.prepare ((int) (0.16 * s));
        wet.assign ((size_t) mb, 0.0f);
        reset();
    }
    void reset() override { rv.reset(); lowcut.reset(); pre.reset(); }

    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        const int tipo = (int) std::lround (p (4));
        juce::Reverb::Parameters prm;
        const float sz = p (0) * 0.01f;
        prm.roomSize = tipo == 0 ? 0.2f + 0.45f * sz : tipo == 1 ? 0.55f + 0.43f * sz : 0.45f + 0.5f * sz;
        prm.damping  = tipo == 2 ? p (1) * 0.004f : p (1) * 0.01f;   // placa: brilhante
        prm.wetLevel = 1.0f; prm.dryLevel = 0.0f; prm.width = 1.0f;
        rv.setParameters (prm);
        lowcut.highPass (sr, p (3), 0.7f);
        const float alvo = std::max (1.0f, p (5) * 0.001f * (float) sr);
        if (atraso < 1.0f) atraso = alvo;
        const float k = 1.0f - timeCoef (60.0f, sr);   // pré-atraso desliza: sem cliques ao girar
        for (int i = 0; i < n; ++i)
        {
            atraso += (alvo - atraso) * k;
            pre.push (lowcut.process (d[i]));
            wet[(size_t) i] = pre.read (atraso);
        }
        rv.processMono (wet.data(), n);
        const float mix = p (2) * 0.01f;
        for (int i = 0; i < n; ++i) d[i] += wet[(size_t) i] * mix;
    }
private:
    juce::Reverb rv; Biquad lowcut; std::vector<float> wet; DelayLine pre; float atraso = 0.0f;
};
} // namespace ped
