#pragma once
// Ferramentas de estudo em forma de pedal: metrônomo.
#include "Effect.h"
#include "DspUtil.h"
#include <cstdint>

namespace ped
{
// Pedais que marcam tempo: a UI lê para piscar o LED (batida 0 = cabeça do compasso).
struct ComPulso
{
    virtual ~ComPulso() = default;
    std::atomic<int> batida { 0 }, contador { 0 };
};

// ---------------- Metrônomo (clique somado ao sinal, com acento no 1º tempo) ----------------
class Metronome : public Effect, public ComPulso
{
public:
    Metronome()
    {
        static const char* compassos[] = { "2/4", "3/4", "4/4", "6/8", nullptr };
        static const char* sons[]      = { "Clique", "Madeira", "Bip", nullptr };
        static const ParamInfo pBpm { "bpm",    "Andamento", 40.0f, 240.0f, 100.0f, "BPM" };
        static const ParamInfo pVol { "volume", "Volume",     0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pCmp { "meter",  "Compasso",   0.0f, 3.0f, 2.0f, "", 0.0f, compassos };
        static const ParamInfo pSom { "sound",  "Som",        0.0f, 2.0f, 0.0f, "", 0.0f, sons };
        addParam (pBpm); addParam (pVol); addParam (pCmp); addParam (pSom);
    }
    const char* id() const override   { return "metronome"; }
    const char* nome() const override { return "Metrônomo"; }
    Category categoria() const override { return Category::Controle; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { amostra = 0.0; env = 0.0f; fase = 0.0f; batidaInterna = -1; }

    void process (float* d, int n) override
    {
        const double periodo = sr * 60.0 / (double) std::clamp (p (0), 40.0f, 240.0f);
        const int cmp = (int) std::lround (p (2));
        const int batidasPorCompasso = cmp == 0 ? 2 : cmp == 1 ? 3 : cmp == 2 ? 4 : 6;
        const int som = (int) std::lround (p (3));
        const float vol = p (1) * 0.01f * 0.5f;
        const float decai = std::exp (-1.0f / (float) (sr * (som == 2 ? 0.06 : som == 1 ? 0.012 : 0.02)));

        for (int i = 0; i < n; ++i)
        {
            if (amostra <= 0.0)
            {
                batidaInterna = (batidaInterna + 1) % batidasPorCompasso;
                const bool acento = batidaInterna == 0;
                freq = (som == 1 ? 900.0f : som == 2 ? 880.0f : 1600.0f) * (acento ? 1.5f : 1.0f);
                if (cmp == 3 && batidaInterna == 3) freq *= 1.2f;   // 6/8: acento secundário
                env = acento ? 1.0f : 0.6f;
                fase = 0.0f;
                batida.store (batidaInterna, std::memory_order_relaxed);
                contador.fetch_add (1, std::memory_order_relaxed);
                amostra += periodo;
            }
            amostra -= 1.0;

            if (env > 1.0e-4f)
            {
                fase += freq / (float) sr;
                if (fase >= 1.0f) fase -= 1.0f;
                float s = std::sin (kTwoPi * fase);
                if (som == 1) s = s > 0.0f ? 1.0f : -1.0f;            // madeira: mais "estalado"
                d[i] += s * env * vol * (som == 1 ? 0.5f : 1.0f);
                env *= decai;
            }
        }
    }

private:
    double amostra = 0.0;
    float env = 0.0f, fase = 0.0f, freq = 1000.0f;
    int batidaInterna = -1;
};

// ---------------- Bateria eletrônica: ritmos de 16 passos com sons sintetizados ----------------
// Bumbo (seno com queda de afinação), caixa (tom + ruído), chimbal fechado/aberto, aro e tons
// para a virada. Tudo sintetizado na hora: nada é alocado na thread de áudio.
class DrumMachine : public Effect, public ComPulso
{
public:
    DrumMachine()
    {
        static const char* estilos[] = { "Rock", "Pop", "Funk", "Balada", "Shuffle", "Metal", "Disco",
                                         "Reggae", "Bossa nova", "Samba", "Baião", nullptr };
        static const char* viradas[] = { "Sem virada", "Virada 4", "Virada 8", nullptr };
        static const ParamInfo pBpm { "bpm",    "Andamento", 40.0f, 240.0f, 96.0f, "BPM" };
        static const ParamInfo pVol { "volume", "Volume",     0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pTom { "tone",   "Brilho",     0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pEst { "style",  "Ritmo",      0.0f, 10.0f, 0.0f, "", 0.0f, estilos };
        static const ParamInfo pVir { "fill",   "Virada",     0.0f, 2.0f, 1.0f, "", 0.0f, viradas };
        addParam (pBpm); addParam (pVol); addParam (pTom); addParam (pEst); addParam (pVir);
    }
    const char* id() const override   { return "drums"; }
    const char* nome() const override { return "Bateria"; }
    Category categoria() const override { return Category::Controle; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override
    {
        restante = 0.0; passo = -1; compasso = 0;
        kEnv = kPitch = kFase = sTom = sRuido = sFase = hEnv = rEnv = rFase = tEnv = tFase = 0.0f;
        hpA = hpB = lpS = 0.0f;
    }

    void process (float* d, int n) override
    {
        const auto& e = estilo();
        const double semicolcheia = sr * 60.0 / (double) std::clamp (p (0), 40.0f, 240.0f) / 4.0;
        const float vol = p (1) * 0.01f * 0.6f;
        const float brilho = p (2) * 0.01f;
        const int cadaVirada = (int) std::lround (p (4)) == 1 ? 4 : (int) std::lround (p (4)) == 2 ? 8 : 0;

        const float fsr = (float) sr;
        const float dK = std::exp (-1.0f / (fsr * 0.30f)), dKp = std::exp (-1.0f / (fsr * 0.035f));
        const float dSt = std::exp (-1.0f / (fsr * 0.07f)), dSn = std::exp (-1.0f / (fsr * (0.10f + 0.08f * brilho)));
        const float dR = std::exp (-1.0f / (fsr * 0.018f)), dT = std::exp (-1.0f / (fsr * 0.22f));
        const float cLp = 1.0f - std::exp (-kTwoPi * (2500.0f + 9000.0f * brilho) / fsr);
        const float cHat = 1.0f - std::exp (-kTwoPi * 3300.0f / fsr);    // passa-alta do chimbal (~3,3 kHz)
        const float cGlide = 1.0f - std::exp (-1.0f / (fsr * 0.04f));    // queda de afinação do tom (~40 ms)

        for (int i = 0; i < n; ++i)
        {
            if (restante <= 0.0)
            {
                passo = (passo + 1) % 16;
                if (passo == 0) ++compasso;
                const bool virada = cadaVirada > 0 && compasso % cadaVirada == 0 && passo >= 12;
                disparar (e, passo, virada);
                // swing: semicolcheias pares duram mais, ímpares menos
                restante += semicolcheia * ((passo % 2 == 0) ? 1.0 + e.swing : 1.0 - e.swing);
                if (passo % 4 == 0)
                {
                    batida.store (passo == 0 ? 0 : passo / 4, std::memory_order_relaxed);
                    contador.fetch_add (1, std::memory_order_relaxed);
                }
            }
            restante -= 1.0;

            float s = 0.0f;
            // bumbo
            if (kEnv > 1.0e-4f)
            {
                kFase += (48.0f + 120.0f * kPitch) / fsr; if (kFase >= 1.0f) kFase -= 1.0f;
                s += std::sin (kTwoPi * kFase) * kEnv * 1.1f;
                kEnv *= dK; kPitch *= dKp;
            }
            // ruído branco barato (LCG) para caixa e pratos
            semente = semente * 1664525u + 1013904223u;
            const float ruido = (float) (int) semente * (1.0f / 2147483648.0f);
            // caixa
            if (sTom > 1.0e-4f || sRuido > 1.0e-4f)
            {
                sFase += 185.0f / fsr; if (sFase >= 1.0f) sFase -= 1.0f;
                s += std::sin (kTwoPi * sFase) * sTom * 0.45f + ruido * sRuido * 0.55f;
                sTom *= dSt; sRuido *= dSn;
            }
            // chimbal: ruído com passa-alta (duas etapas)
            if (hEnv > 1.0e-4f)
            {
                hpA += (ruido - hpA) * cHat;
                const float h1 = ruido - hpA;
                hpB += (h1 - hpB) * cHat;
                s += (h1 - hpB) * hEnv * (0.30f + 0.25f * brilho);
                hEnv *= hDecai;
            }
            // aro / clave
            if (rEnv > 1.0e-4f)
            {
                rFase += 1750.0f / fsr; if (rFase >= 1.0f) rFase -= 1.0f;
                s += std::sin (kTwoPi * rFase) * rEnv * 0.28f;   // seno: sem aliasing
                rEnv *= dR;
            }
            // tons da virada
            if (tEnv > 1.0e-4f)
            {
                tFase += tFreq / fsr; if (tFase >= 1.0f) tFase -= 1.0f;
                s += std::sin (kTwoPi * tFase) * tEnv * 0.8f;
                tEnv *= dT; tFreq += (tFreqFim - tFreq) * cGlide;
            }
            lpS += (s - lpS) * cLp;   // "Brilho": filtro geral
            d[i] += std::tanh (lpS * vol * 1.4f) * 0.75f;
        }
    }

private:
    struct Estilo { const char *k, *s, *h, *o, *r; double swing; };

    const Estilo& estilo() const
    {
        static const Estilo tabela[] = {
            //  bumbo               caixa               chimbal fechado     chimbal aberto      aro/clave
            { "x.......x.x.....", "....X.......X...", "x.x.x.x.x.x.x.x.", "................", "................", 0.0 },  // Rock
            { "x.....x.x.......", "....X.......X...", "xoxoxoxoxoxoxoxo", "................", "................", 0.0 },  // Pop
            { "x.x...x...x..x..", "....X..o.o..X..o", "xoxoxoxoxoxoxo.o", "..............x.", "................", 0.0 },  // Funk
            { "x.......x..x....", "....X.......X...", "x.x.x.x.x.x.x.x.", "................", "................", 0.0 },  // Balada
            { "x.......x.......", "....X.......X...", "x.x.x.x.x.x.x.x.", "................", "................", 0.33 }, // Shuffle
            { "xxxxxxxxxxxxxxxx", "....X.......X...", "x...x...x...x...", "................", "................", 0.0 },  // Metal
            { "x...x...x...x...", "....X.......X...", "x...x...x...x...", "..x...x...x...x.", "................", 0.0 },  // Disco
            { "........x.......", "................", "x.x.x.x.x.x.x.x.", "................", "........x.......", 0.2 },  // Reggae
            { "x..ox..ox..ox..o", "................", "xoxoxoxoxoxoxoxo", "................", "x..x..x...x.x...", 0.0 },  // Bossa nova
            { "o..xo..xo..xo..x", "x.ox.ox.x.ox.ox.", "Xoxoxoxoxoxoxoxo", "................", "................", 0.0 },  // Samba
            { "x..x....x..x....", "................", "x.x.x.x.x.x.x.x.", "...x...x...x...x", "....x.......x...", 0.0 },  // Baião
        };
        return tabela[std::clamp ((int) std::lround (p (3)), 0, 10)];
    }

    static float vel (char c) { return c == 'X' ? 1.0f : c == 'x' ? 0.8f : c == 'o' ? 0.35f : 0.0f; }

    void disparar (const Estilo& e, int i, bool virada)
    {
        if (virada)
        {
            // virada no último tempo: caixa, caixa, tom agudo, tom grave (+ bumbo no começo)
            if (i == 12) { kEnv = 0.9f; kPitch = 1.0f; kFase = 0.0f; }
            if (i == 12 || i == 13) { sTom = i == 12 ? 1.0f : 0.7f; sRuido = sTom; }
            if (i == 14) { tEnv = 0.9f; tFreq = 210.0f; tFreqFim = 170.0f; tFase = 0.0f; }
            if (i == 15) { tEnv = 1.0f; tFreq = 140.0f; tFreqFim = 105.0f; tFase = 0.0f; }
            return;
        }
        if (const float v = vel (e.k[i]); v > 0.0f) { kEnv = v; kPitch = 1.0f; kFase = 0.0f; }
        if (const float v = vel (e.s[i]); v > 0.0f) { sTom = v; sRuido = v; sFase = 0.0f; }
        if (const float v = vel (e.r[i]); v > 0.0f) { rEnv = v; rFase = 0.0f; }
        const float vo = vel (e.o[i]), vh = vel (e.h[i]);
        if (vo > 0.0f)      { hEnv = vo; hDecai = std::exp (-1.0f / ((float) sr * 0.22f)); }
        else if (vh > 0.0f) { hEnv = vh; hDecai = std::exp (-1.0f / ((float) sr * 0.035f)); }   // fechado abafa o aberto
    }

    double restante = 0.0;
    int passo = -1, compasso = 0;
    std::uint32_t semente = 22222u;
    float kEnv = 0.0f, kPitch = 0.0f, kFase = 0.0f;
    float sTom = 0.0f, sRuido = 0.0f, sFase = 0.0f;
    float hEnv = 0.0f, hDecai = 0.99f, hpA = 0.0f, hpB = 0.0f;
    float rEnv = 0.0f, rFase = 0.0f;
    float tEnv = 0.0f, tFase = 0.0f, tFreq = 150.0f, tFreqFim = 120.0f;
    float lpS = 0.0f;
};
} // namespace ped
