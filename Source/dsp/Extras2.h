#pragma once
// Mais pedais: limiter, swell, EQ paramétrico, filtro de envelope, delay reverso, mola, shimmer,
// freeze, looper, harmonizador, detune, synth de baixo, simulador/preamp de violão, preamp de baixo,
// uni-vibe e slicer. Tudo mono, sem alocação no process().
#include "Effect.h"
#include "Pitch.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace ped
{
// ============================ DINÂMICA ============================
class Limiter : public Effect
{
public:
    Limiter()
    {
        static const ParamInfo pThr { "threshold", "Limiar", -30.0f, 0.0f, -6.0f, "dB" };
        static const ParamInfo pRel { "release",   "Soltura", 10.0f, 500.0f, 80.0f, "ms", 80.0f };
        static const ParamInfo pVol { "level",     "Volume", -12.0f, 12.0f, 0.0f, "dB" };
        addParam (pThr); addParam (pRel); addParam (pVol);
    }
    const char* id() const override   { return "limiter"; }
    const char* nome() const override { return "Limiter"; }
    Category categoria() const override { return Category::Dinamica; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { g = 1.0f; }
    void process (float* d, int n) override
    {
        const float thr = dbToGain (p (0)), rel = timeCoef (p (1), sr), out = dbToGain (p (2));
        for (int i = 0; i < n; ++i)
        {
            // o volume entra ANTES do limite: a saída nunca passa do limiar (teto real)
            const float x = d[i] * out;
            const float a = std::fabs (x);
            const float alvo = a > thr ? thr / a : 1.0f;
            g = alvo < g ? alvo : alvo + (g - alvo) * rel;   // ataque instantâneo, soltura suave
            d[i] = x * g;
        }
    }
private:
    float g = 1.0f;
};

// Swell: cada nota entra em fade-in (som de "violino").
class Swell : public Effect
{
public:
    Swell()
    {
        static const ParamInfo pSens { "sens",   "Sensib.", -70.0f, -20.0f, -50.0f, "dB" };
        static const ParamInfo pAtk  { "attack", "Ataque",  50.0f, 3000.0f, 600.0f, "ms", 600.0f };
        addParam (pSens); addParam (pAtk);
    }
    const char* id() const override   { return "swell"; }
    const char* nome() const override { return "Swell"; }
    Category categoria() const override { return Category::Dinamica; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { env = 0.0f; g = 0.0f; }
    void process (float* d, int n) override
    {
        const float thr = dbToGain (p (0));
        const float sobe = 1.0f / (0.001f * p (1) * (float) sr);
        const float atk = timeCoef (2.0f, sr), rel = timeCoef (60.0f, sr);
        const float desce = 1.0f / (0.03f * (float) sr);   // some em ~30 ms em qualquer taxa de amostragem
        for (int i = 0; i < n; ++i)
        {
            const float a = std::fabs (d[i]);
            env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
            if (env > thr) g = std::min (1.0f, g + sobe);
            else           g = std::max (0.0f, g - desce);   // silêncio: prepara o próximo swell
            d[i] *= g * g;
        }
    }
private:
    float env = 0.0f, g = 0.0f;
};

// ============================ FILTRO / EQ ============================
class ParamEq : public Effect
{
public:
    ParamEq()
    {
        static const ParamInfo pHp   { "hp",     "Passa-alta", 20.0f, 300.0f, 20.0f, "Hz", 80.0f };
        static const ParamInfo pLow  { "low",    "Graves",    -15.0f, 15.0f, 0.0f, "dB" };
        static const ParamInfo pMid  { "mid",    "Médios",    -15.0f, 15.0f, 0.0f, "dB" };
        static const ParamInfo pMidF { "midf",   "Freq. méd.", 200.0f, 5000.0f, 800.0f, "Hz", 1000.0f };
        static const ParamInfo pQ    { "q",      "Largura",    0.3f, 5.0f, 1.0f, "" };
        static const ParamInfo pHigh { "high",   "Agudos",    -15.0f, 15.0f, 0.0f, "dB" };
        static const ParamInfo pLvl  { "level",  "Volume",    -15.0f, 15.0f, 0.0f, "dB" };
        addParam (pHp); addParam (pLow); addParam (pMid); addParam (pMidF); addParam (pQ); addParam (pHigh); addParam (pLvl);
    }
    const char* id() const override   { return "parameq"; }
    const char* nome() const override { return "EQ Paramétrico"; }
    Category categoria() const override { return Category::Filtro; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; ult.fill (-999.0f); reset(); }
    void reset() override { for (auto* b : { &hp, &lo, &md, &hi }) b->reset(); }
    void process (float* d, int n) override
    {
        const std::array<float, 6> k { p (0), p (1), p (2), p (3), p (4), p (5) };
        if (k != ult)
        {
            ult = k;
            hp.highPass (sr, k[0], 0.7f); lo.lowShelf (sr, 120.0f, k[1]);
            md.peak (sr, k[3], k[4], k[2]); hi.highShelf (sr, 4000.0f, k[5]);
        }
        const float g = dbToGain (p (6));
        for (int i = 0; i < n; ++i) d[i] = hi.process (md.process (lo.process (hp.process (d[i])))) * g;
    }
private:
    Biquad hp, lo, md, hi; std::array<float, 6> ult {};
};

// Filtro de envelope (auto-wah de baixo): passa-baixa ou passa-faixa que abre com a palhetada.
class EnvFilter : public Effect
{
public:
    EnvFilter()
    {
        static const char* const modos[] = { "Passa-baixa", "Passa-faixa" };
        static const char* const dirs[]  = { "Sobe", "Desce" };
        static const ParamInfo pModo { "mode",  "Filtro",      0.0f, 1.0f, 0.0f, "", 0.0f, modos };
        static const ParamInfo pDir  { "dir",   "Direção",     0.0f, 1.0f, 0.0f, "", 0.0f, dirs };
        static const ParamInfo pSens { "sens",  "Sensib.",     0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pQ    { "q",     "Ressonância", 0.7f, 10.0f, 4.0f, "" };
        static const ParamInfo pFx   { "range", "Faixa",       0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pMix  { "mix",   "Mistura",     0.0f, 100.0f, 100.0f, "%" };
        addParam (pModo); addParam (pDir); addParam (pSens); addParam (pQ); addParam (pFx); addParam (pMix);
    }
    const char* id() const override   { return "envfilter"; }
    const char* nome() const override { return "Filtro Envelope"; }
    Category categoria() const override { return Category::Filtro; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { f.reset(); env = 0.0f; cont = 0; }
    void process (float* d, int n) override
    {
        const bool bp = p (0) > 0.5f, desce = p (1) > 0.5f;
        const float sens = p (2) * 0.01f, q = p (3), topo = 600.0f + 4400.0f * p (4) * 0.01f, mix = p (5) * 0.01f;
        const float atk = timeCoef (3.0f, sr), rel = timeCoef (180.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i], a = std::fabs (x);
            env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
            if ((cont++ & 15) == 0)
            {
                float e = clampf (env * (2.0f + 40.0f * sens), 0.0f, 1.0f);
                if (desce) e = 1.0f - e;
                const float fc = 150.0f * std::pow (topo / 150.0f, e);
                if (bp) f.bandPass (sr, fc, q); else f.lowPass (sr, fc, q);
            }
            const float y = f.process (x) * (bp ? 2.0f : 1.0f);
            d[i] = x * (1.0f - mix) + y * mix;
        }
    }
private:
    Biquad f; float env = 0.0f; unsigned cont = 0;
};

// ============================ TEMPO ============================
// Delay reverso: toca os últimos "Tempo" ms de trás para frente (2 cabeças com crossfade).
class ReverseDelay : public Effect
{
public:
    ReverseDelay()
    {
        static const ParamInfo pTime { "time",     "Tempo",      200.0f, 1500.0f, 600.0f, "ms", 600.0f };
        static const ParamInfo pFb   { "feedback", "Repetições", 0.0f, 70.0f, 20.0f, "%" };
        static const ParamInfo pTone { "tone",     "Tom",        0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pMix  { "mix",      "Mistura",    0.0f, 100.0f, 50.0f, "%" };
        addParam (pTime); addParam (pFb); addParam (pTone); addParam (pMix);
    }
    const char* id() const override   { return "reverse"; }
    const char* nome() const override { return "Delay Reverso"; }
    Category categoria() const override { return Category::Tempo; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; dl.prepare ((int) (s * 3.2)); reset(); }
    void reset() override { dl.reset(); c = 0.0f; lp.reset(); ultimo = 0.0f; }
    void process (float* d, int n) override
    {
        const float L = std::max (64.0f, p (0) * 0.001f * (float) sr);
        const float fb = p (1) * 0.01f, mix = p (3) * 0.01f;
        lp.setCutoff (sr, 1500.0f + 12000.0f * p (2) * 0.01f);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            dl.push (x + ultimo * fb);
            c += 1.0f; if (c >= L) c -= L;
            const float c2 = c + L * 0.5f >= L ? c - L * 0.5f : c + L * 0.5f;
            const float y = dl.read (2.0f * c + 1.0f) * std::sin (kPi * c / L)
                          + dl.read (2.0f * c2 + 1.0f) * std::sin (kPi * c2 / L);
            ultimo = lp.lp (y);
            d[i] = x + ultimo * mix;
        }
    }
private:
    DelayLine dl; OnePole lp; float c = 0.0f, ultimo = 0.0f;
};

// Reverb de mola: atraso curto realimentado com cadeia de all-pass dispersivos (o "boing").
class SpringReverb : public Effect
{
public:
    SpringReverb()
    {
        static const ParamInfo pDec  { "decay", "Duração",  0.0f, 100.0f, 55.0f, "%" };
        static const ParamInfo pTone { "tone",  "Tom",      0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pDrip { "drip",  "Gotejar",  0.0f, 100.0f, 40.0f, "%" };
        static const ParamInfo pMix  { "mix",   "Mistura",  0.0f, 100.0f, 30.0f, "%" };
        addParam (pDec); addParam (pTone); addParam (pDrip); addParam (pMix);
    }
    const char* id() const override   { return "spring"; }
    const char* nome() const override { return "Reverb de Mola"; }
    Category categoria() const override { return Category::Tempo; }
    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        dl1.prepare ((int) (0.06 * s)); dl2.prepare ((int) (0.06 * s));
        hp.highPass (s, 250.0f, 0.7f);
        reset();
    }
    void reset() override { dl1.reset(); dl2.reset(); for (auto& z : ap) z = 0.0f; lp.reset(); hp.reset(); fb1 = fb2 = 0.0f; }
    void process (float* d, int n) override
    {
        const float g = 0.55f + 0.4f * p (0) * 0.01f;
        lp.setCutoff (sr, 1800.0f + 4500.0f * p (1) * 0.01f);
        const float drip = p (2) * 0.01f, mix = p (3) * 0.01f;
        const float t1 = 0.0337f * (float) sr, t2 = 0.0411f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float x = hp.process (d[i]);
            float s = std::tanh (x * (1.0f + 6.0f * drip)) / (1.0f + 2.0f * drip);
            // dispersão: 8 all-pass de 1ª ordem (atrasam mais os agudos → "chirp")
            float y = s + fb1 * g;
            for (auto& z : ap) { const float o = -0.62f * y + z; z = y + 0.62f * o; y = o; }
            dl1.push (y);
            fb1 = lp.lp (dl1.read (t1));
            dl2.push (s + fb2 * g * 0.9f);
            fb2 = dl2.read (t2);
            d[i] += (fb1 + 0.5f * fb2) * mix;
        }
    }
private:
    DelayLine dl1, dl2; float ap[8] {}; OnePole lp; Biquad hp; float fb1 = 0.0f, fb2 = 0.0f;
};

// Shimmer: reverb longo com realimentação afinada uma oitava (ou quinta) acima.
class Shimmer : public Effect
{
public:
    Shimmer()
    {
        static const char* const ints[] = { "Oitava", "Quinta" };
        static const ParamInfo pDec { "decay",    "Duração",  0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pShm { "shimmer",  "Shimmer",  0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pTon { "tone",     "Tom",      0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pMix { "mix",      "Mistura",  0.0f, 100.0f, 35.0f, "%" };
        static const ParamInfo pInt { "interval", "Intervalo",0.0f, 1.0f, 0.0f, "", 0.0f, ints };
        addParam (pDec); addParam (pShm); addParam (pTon); addParam (pMix); addParam (pInt);
    }
    const char* id() const override   { return "shimmer"; }
    const char* nome() const override { return "Shimmer"; }
    Category categoria() const override { return Category::Tempo; }
    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        rv.setSampleRate (s);
        wet.assign ((size_t) mb, 0.0f); fb.assign ((size_t) mb, 0.0f);
        gs.prepare (s, 60.0f); lowcut.highPass (s, 200.0f, 0.7f);
        reset();
    }
    void reset() override { rv.reset(); gs.reset(); lowcut.reset(); std::fill (fb.begin(), fb.end(), 0.0f); ultN = 0; }
    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        juce::Reverb::Parameters prm;
        prm.roomSize = 0.72f + 0.23f * p (0) * 0.01f;   // até 0,95: longo, mas sempre acaba
        prm.damping = 0.8f - 0.75f * p (2) * 0.01f;
        prm.wetLevel = 1.0f; prm.dryLevel = 0.0f; prm.width = 1.0f;
        rv.setParameters (prm);
        gs.setSemitones (p (4) > 0.5f ? 7.0f : 12.0f);
        const float shm = p (1) * 0.0045f, mix = p (3) * 0.01f;
        for (int i = 0; i < n; ++i)
            wet[(size_t) i] = lowcut.process (d[i]) * 0.5f + (i < ultN ? fb[(size_t) i] * shm : 0.0f);
        rv.processMono (wet.data(), n);
        for (int i = 0; i < n; ++i)
        {
            fb[(size_t) i] = std::tanh (gs.process (wet[(size_t) i]));   // laço limitado: nunca dispara
            d[i] += wet[(size_t) i] * mix;
        }
        ultN = n;
    }
private:
    juce::Reverb rv; GrainShifter gs; Biquad lowcut; std::vector<float> wet, fb; int ultN = 0;
};

// Freeze: ao ligar, captura o som e o sustenta para sempre (pise de novo para capturar outro).
class Freeze : public Effect
{
public:
    Freeze()
    {
        static const ParamInfo pMix { "mix",     "Mistura",  0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pCap { "capture", "Captura",  50.0f, 600.0f, 180.0f, "ms" };
        static const ParamInfo pTon { "tone",    "Tom",      0.0f, 100.0f, 60.0f, "%" };
        addParam (pMix); addParam (pCap); addParam (pTon);
    }
    const char* id() const override   { return "freeze"; }
    const char* nome() const override { return "Freeze"; }
    Category categoria() const override { return Category::Tempo; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; rv.setSampleRate (s); wet.assign ((size_t) mb, 0.0f); reset(); }
    void reset() override { rv.reset(); amostras = 0; congelado = false; }
    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        const int cap = (int) (p (1) * 0.001f * (float) sr);
        const bool agora = amostras >= cap;
        if (agora != congelado || amostras == 0)
        {
            congelado = agora;
            juce::Reverb::Parameters prm;
            prm.roomSize = 0.9f; prm.damping = 0.6f - 0.55f * p (2) * 0.01f;
            prm.wetLevel = 1.0f; prm.dryLevel = 0.0f; prm.width = 1.0f;
            prm.freezeMode = congelado ? 1.0f : 0.0f;
            rv.setParameters (prm);
        }
        for (int i = 0; i < n; ++i) wet[(size_t) i] = d[i];
        rv.processMono (wet.data(), n);
        const float mix = p (0) * 0.01f;
        for (int i = 0; i < n; ++i) d[i] += wet[(size_t) i] * mix * (congelado ? 1.5f : 0.3f);
        if (amostras < cap + n) amostras += n;   // para de contar depois de congelar (sem overflow)
    }
private:
    juce::Reverb rv; std::vector<float> wet; int amostras = 0; bool congelado = false;
};

// Looper: grava, toca, sobrepõe. Comandos chegam da UI por uma fila sem trava; o buffer é alocado no prepare.
// Nada de cópias grandes na thread de áudio: o backup para "desfazer" é feito amostra a amostra durante
// a primeira volta de cada camada, e desfazer troca os buffers (swap de ponteiros).
class Looper : public Effect
{
public:
    enum Estado { Vazio = 0, Gravando, Tocando, Sobrepondo, Parado };
    enum Comando { Nenhum = 0, Pisar, Parar, Limpar, Desfazer };

    Looper()
    {
        static const ParamInfo pVol { "level", "Volume do loop", -24.0f, 6.0f, 0.0f, "dB" };
        addParam (pVol);
    }
    const char* id() const override   { return "looper"; }
    const char* nome() const override { return "Looper"; }
    Category categoria() const override { return Category::Controle; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb; srA.store (s);
        const double seg = s > 50000.0 ? 30.0 : 60.0;   // ~11 MB por buffer no máximo
        const auto n = (size_t) (seg * s);
        if (buf.size() != n)
        {
            try { buf.assign (n, 0.0f); desfazer.assign (n, 0.0f); }
            catch (...) { buf.clear(); desfazer.clear(); }
            estado = Vazio; len = 0; pos = 0; restanteBackup = 0; corrigir = 0; temDesfazer = false;
        }
        vol.prepare (s, 20.0f);
    }
    void reset() override {}   // nunca apaga o loop ao religar

    // A UI e a thread do MIDI chamam (nunca o áudio): a trava curta é só entre elas; o áudio lê sem travar.
    void comandar (Comando c)
    {
        while (travaFila.test_and_set (std::memory_order_acquire)) {}
        const unsigned w = escrita.load (std::memory_order_relaxed);
        if (w - leitura.load (std::memory_order_acquire) < (unsigned) fila.size())   // senão: fila cheia
        {
            fila[w % fila.size()].store ((int) c, std::memory_order_relaxed);
            escrita.store (w + 1, std::memory_order_release);
        }
        travaFila.clear (std::memory_order_release);
    }
    Estado getEstado() const { return (Estado) estado.load(); }
    float progresso() const { return progressoA.load(); }
    float duracaoSeg() const { return (float) lenA.load() / (float) std::max (1.0, srA.load()); }

    void process (float* d, int n) override
    {
        if (buf.empty()) return;
        processarComandos();
        vol.setTarget (dbToGain (p (0)));
        const int maxLen = (int) buf.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            const auto e = (Estado) estado.load (std::memory_order_relaxed);
            if (e == Tocando || e == Sobrepondo)
            {
                const size_t k = (size_t) pos;
                if (corrigir > 0)        { buf[k] = desfazer[k]; --corrigir; }         // completa um "desfazer"
                if (restanteBackup > 0)  { desfazer[k] = buf[k]; --restanteBackup; }   // backup da camada
                const float l = buf[k];
                d[i] = x + l * vol.next();
                if (e == Sobrepondo) buf[k] = l * 0.98f + x;   // camadas antigas decaem de leve: não satura
                if (++pos >= len) pos = 0;
            }
            else if (e == Gravando)
            {
                buf[(size_t) pos] = x;
                if (++pos >= maxLen) fecharGravacao();
            }
        }
        lenA.store (estado.load() == Gravando ? pos : len);
        progressoA.store (len > 0 ? (float) pos / (float) len : 0.0f);
    }

private:
    void fecharGravacao()
    {
        len = std::max (1, pos);
        // fade curtíssimo nas pontas: evita estalo na emenda do loop (no máximo ~200 amostras)
        const int f = std::min (len / 2, (int) (0.004 * sr));
        for (int i = 0; i < f; ++i)
        {
            const float g = (float) i / (float) f;
            buf[(size_t) i] *= g;
            buf[(size_t) (len - 1 - i)] *= g;
        }
        pos = 0;
        temDesfazer = false;
        estado.store (Tocando);
    }

    void processarComandos()
    {
        unsigned r = leitura.load (std::memory_order_relaxed);
        const unsigned w = escrita.load (std::memory_order_acquire);
        for (; r != w; ++r)
            executar (fila[r % fila.size()].load (std::memory_order_relaxed));
        leitura.store (r, std::memory_order_release);
    }

    void executar (int c)
    {
        const auto e = (Estado) estado.load();
        switch (c)
        {
            case Pisar:
                if (e == Vazio)            { pos = 0; len = 0; estado.store (Gravando); }
                else if (e == Gravando)    fecharGravacao();
                else if (e == Tocando)     { restanteBackup = len; corrigir = 0; temDesfazer = true; estado.store (Sobrepondo); }
                else if (e == Sobrepondo)  estado.store (Tocando);   // o backup continua até fechar a volta
                else if (e == Parado)      { pos = 0; estado.store (Tocando); }
                break;
            case Parar:  if (e != Vazio) { if (e == Gravando) fecharGravacao(); estado.store (Parado); } break;
            case Limpar: estado.store (Vazio); len = 0; pos = 0; temDesfazer = false; restanteBackup = 0; corrigir = 0; break;
            case Desfazer:
                if (temDesfazer && len > 0)
                {
                    // posições ainda não visitadas na volta atual não mudaram: depois da troca o valor
                    // certo delas está em "desfazer" e é copiado de volta conforme o loop passa por elas.
                    std::swap (buf, desfazer);
                    corrigir = restanteBackup;
                    restanteBackup = 0;
                    temDesfazer = false;
                    if (e == Sobrepondo) estado.store (Tocando);
                }
                break;
            default: break;
        }
    }

    std::vector<float> buf, desfazer;
    int len = 0, pos = 0, restanteBackup = 0, corrigir = 0;
    bool temDesfazer = false;
    Smoothed vol;
    std::array<std::atomic<int>, 8> fila {};
    std::atomic<unsigned> escrita { 0 }, leitura { 0 };
    std::atomic_flag travaFila = ATOMIC_FLAG_INIT;
    std::atomic<int> estado { Vazio }, lenA { 0 };
    std::atomic<float> progressoA { 0.0f };
    std::atomic<double> srA { 44100.0 };
};
// ============================ PITCH ============================
class Harmonizer : public Effect
{
public:
    Harmonizer()
    {
        static const ParamInfo pI1 { "int1",  "Voz 1",     -12.0f, 12.0f, 4.0f, "st" };
        static const ParamInfo pI2 { "int2",  "Voz 2",     -12.0f, 12.0f, 7.0f, "st" };
        static const ParamInfo pL1 { "lvl1",  "Nível 1",    0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pL2 { "lvl2",  "Nível 2",    0.0f, 100.0f, 0.0f, "%" };
        static const ParamInfo pDr { "dry",   "Limpo",      0.0f, 100.0f, 100.0f, "%" };
        addParam (pI1); addParam (pI2); addParam (pL1); addParam (pL2); addParam (pDr);
    }
    const char* id() const override   { return "harmonizer"; }
    const char* nome() const override { return "Harmonizador"; }
    Category categoria() const override { return Category::Pitch; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; v1.prepare (s, 35.0f); v2.prepare (s, 38.0f); reset(); }
    void reset() override { v1.reset(); v2.reset(); }
    int latencySamples() const override { return (int) (v1.window * 0.5f); }
    void process (float* d, int n) override
    {
        v1.setSemitones (std::round (p (0))); v2.setSemitones (std::round (p (1)));
        const float l1 = p (2) * 0.01f, l2 = p (3) * 0.01f, dr = p (4) * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            const float a = l1 > 0.0f ? v1.process (x) * l1 : (v1.dl.push (x), 0.0f);
            const float b = l2 > 0.0f ? v2.process (x) * l2 : (v2.dl.push (x), 0.0f);
            d[i] = x * dr + a + b;
        }
    }
private:
    GrainShifter v1, v2;
};

// Detune / dobrador: duas cópias levemente desafinadas e atrasadas (som "largo").
class Detune : public Effect
{
public:
    Detune()
    {
        static const ParamInfo pCt  { "cents", "Desafinar", 0.0f, 30.0f, 9.0f, "cents" };
        static const ParamInfo pDl  { "delay", "Atraso",    0.0f, 40.0f, 12.0f, "ms" };
        static const ParamInfo pMix { "mix",   "Mistura",   0.0f, 100.0f, 50.0f, "%" };
        addParam (pCt); addParam (pDl); addParam (pMix);
    }
    const char* id() const override   { return "detune"; }
    const char* nome() const override { return "Detune"; }
    Category categoria() const override { return Category::Pitch; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; a.prepare (s, 30.0f); b.prepare (s, 33.0f); dl.prepare ((int) (0.05 * s)); reset(); }
    void reset() override { a.reset(); b.reset(); dl.reset(); }
    void process (float* d, int n) override
    {
        a.setSemitones (p (0) * 0.01f); b.setSemitones (-p (0) * 0.01f);
        const float t = std::max (1.0f, p (1) * 0.001f * (float) sr), mix = p (2) * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            dl.push (x);
            const float atr = dl.read (t);
            d[i] = x * (1.0f - 0.5f * mix) + (a.process (x) + b.process (atr)) * 0.5f * mix;
        }
    }
private:
    GrainShifter a, b; DelayLine dl;
};

// Synth de baixo: divisor de oitava (flip-flop) gera onda quadrada que segue a nota, com filtro ressonante
// aberto pelo envelope. Funciona melhor tocando uma nota por vez.
class BassSynth : public Effect
{
public:
    BassSynth()
    {
        static const char* const oits[] = { "Mesma", "-1 oitava" };
        static const ParamInfo pOit { "octave", "Oitava",      0.0f, 1.0f, 1.0f, "", 0.0f, oits };
        static const ParamInfo pFc  { "cutoff", "Filtro",      80.0f, 3000.0f, 400.0f, "Hz", 500.0f };
        static const ParamInfo pQ   { "q",      "Ressonância", 0.7f, 8.0f, 3.0f, "" };
        static const ParamInfo pEnv { "env",    "Envelope",    0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pSyn { "synth",  "Synth",       0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pDry { "dry",    "Limpo",       0.0f, 100.0f, 40.0f, "%" };
        addParam (pOit); addParam (pFc); addParam (pQ); addParam (pEnv); addParam (pSyn); addParam (pDry);
    }
    const char* id() const override   { return "basssynth"; }
    const char* nome() const override { return "Synth de Baixo"; }
    Category categoria() const override { return Category::Pitch; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; pre.lowPass (s, 250.0f, 0.7f); reset(); }
    void reset() override { pre.reset(); filt.reset(); env = 0.0f; ff = 1.0f; sq = 1.0f; acima = false; cont = 0; suave.reset(); }
    void process (float* d, int n) override
    {
        const bool oitava = p (0) > 0.5f;
        const float fc = p (1), q = p (2), envAmt = p (3) * 0.01f, syn = p (4) * 0.01f, dry = p (5) * 0.01f;
        const float atk = timeCoef (2.0f, sr), rel = timeCoef (90.0f, sr);
        suave.setCutoff (sr, 4000.0f);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i], f = pre.process (x), a = std::fabs (x);
            env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
            // cruzamento por zero com histerese
            const float h = 0.15f * env + 1.0e-4f;
            if (! acima && f > h) { acima = true; sq = -sq; if (sq > 0.0f) ff = -ff; }
            else if (acima && f < -h) acima = false;
            // sq troca a cada ciclo da nota = 1 oitava abaixo; "Mesma" usa o próprio cruzamento
            const float onda = suave.lp (oitava ? sq : (acima ? 1.0f : -1.0f));
            if ((cont++ & 15) == 0)
                filt.lowPass (sr, std::min (0.45f * (float) sr, fc * (1.0f + 12.0f * envAmt * clampf (env * 4.0f, 0.0f, 1.0f))), q);
            const float y = filt.process (onda * clampf (env * 3.0f, 0.0f, 1.0f)) * 0.6f;
            d[i] = x * dry + y * syn;
        }
    }
private:
    Biquad pre, filt; OnePole suave;
    float env = 0.0f, ff = 1.0f, sq = 1.0f; bool acima = false; unsigned cont = 0;   // ff: 2 oitavas (reservado)
};

// ============================ AMP / PREAMP ============================
// Simulador de violão: transforma captador magnético em "violão" (corpo, brilho, 12 cordas).
class AcousticSim : public Effect
{
public:
    AcousticSim()
    {
        static const char* const tipos[] = { "Aço", "Nylon", "12 cordas" };
        static const ParamInfo pTipo { "type",   "Violão",  0.0f, 2.0f, 0.0f, "", 0.0f, tipos };
        static const ParamInfo pBody { "body",   "Corpo",   0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pTop  { "bright", "Brilho",  0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pMix  { "mix",    "Mistura", 0.0f, 100.0f, 100.0f, "%" };
        static const ParamInfo pLvl  { "level",  "Volume", -12.0f, 12.0f, 0.0f, "dB" };
        addParam (pTipo); addParam (pBody); addParam (pTop); addParam (pMix); addParam (pLvl);
    }
    const char* id() const override   { return "acoustic"; }
    const char* nome() const override { return "Simulador de Violão"; }
    Category categoria() const override { return Category::Amp; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; doze.prepare (s, 25.0f); doze.setSemitones (12.0f); ult.fill (-1.0f); reset(); }
    void reset() override { for (auto* b : { &hp, &b1, &b2, &cut, &pres, &lp }) b->reset(); doze.reset(); }
    void process (float* d, int n) override
    {
        const std::array<float, 3> k { p (0), p (1), p (2) };
        if (k != ult)
        {
            ult = k;
            const int tipo = (int) std::lround (k[0]);
            const float body = k[1] * 0.01f, top = k[2] * 0.01f;
            hp.highPass (sr, 75.0f, 0.7f);
            b1.peak (sr, tipo == 1 ? 105.0f : 115.0f, 2.2f, 2.0f + 8.0f * body);
            b2.peak (sr, 230.0f, 1.6f, 1.0f + 5.0f * body);
            cut.peak (sr, 450.0f, 0.9f, -6.0f);                 // tira o "anasalado" do captador
            pres.peak (sr, tipo == 1 ? 2500.0f : 4000.0f, 0.8f, 2.0f + 9.0f * top);
            lp.lowPass (sr, tipo == 1 ? 6500.0f : 12000.0f, 0.7f);
        }
        const bool doze12 = (int) std::lround (k[0]) == 2;
        const float mix = p (3) * 0.01f, g = dbToGain (p (4)) * 0.7f;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            float y = lp.process (pres.process (cut.process (b2.process (b1.process (hp.process (x))))));
            if (doze12) y += doze.process (y) * 0.45f; else doze.dl.push (y);
            d[i] = (x * (1.0f - mix) + y * mix) * g;
        }
    }
private:
    Biquad hp, b1, b2, cut, pres, lp; GrainShifter doze; std::array<float, 3> ult {};
};

// Preamp de violão: EQ de 3 bandas com médio ajustável, presença e filtro anti-microfonia (notch).
class AcousticPreamp : public Effect
{
public:
    AcousticPreamp()
    {
        static const ParamInfo pLow  { "low",   "Graves",       -12.0f, 12.0f, 0.0f, "dB" };
        static const ParamInfo pMid  { "mid",   "Médios",       -12.0f, 12.0f, 0.0f, "dB" };
        static const ParamInfo pMidF { "midf",  "Freq. méd.",   200.0f, 3000.0f, 800.0f, "Hz", 800.0f };
        static const ParamInfo pHigh { "high",  "Agudos",       -12.0f, 12.0f, 0.0f, "dB" };
        static const ParamInfo pNf   { "notch", "Anti-microf.", 60.0f, 600.0f, 120.0f, "Hz", 150.0f };
        static const ParamInfo pNd   { "depth", "Corte notch",   0.0f, 24.0f, 0.0f, "dB" };
        static const ParamInfo pLvl  { "level", "Volume",       -12.0f, 12.0f, 0.0f, "dB" };
        addParam (pLow); addParam (pMid); addParam (pMidF); addParam (pHigh); addParam (pNf); addParam (pNd); addParam (pLvl);
    }
    const char* id() const override   { return "acpreamp"; }
    const char* nome() const override { return "Preamp de Violão"; }
    Category categoria() const override { return Category::Amp; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; ult.fill (-999.0f); reset(); }
    void reset() override { for (auto* b : { &hp, &lo, &md, &hi, &nt }) b->reset(); }
    void process (float* d, int n) override
    {
        const std::array<float, 6> k { p (0), p (1), p (2), p (3), p (4), p (5) };
        if (k != ult)
        {
            ult = k;
            hp.highPass (sr, 60.0f, 0.7f); lo.lowShelf (sr, 100.0f, k[0]); md.peak (sr, k[2], 1.0f, k[1]);
            hi.highShelf (sr, 5000.0f, k[3]); nt.peak (sr, k[4], 10.0f, -k[5]);
        }
        const float g = dbToGain (p (6));
        for (int i = 0; i < n; ++i) d[i] = nt.process (hi.process (md.process (lo.process (hp.process (d[i]))))) * g;
    }
private:
    Biquad hp, lo, md, hi, nt; std::array<float, 6> ult {};
};

// Preamp/DI de baixo: saturação valvulada misturada com o limpo e EQ ativo.
class BassPreamp : public Effect
{
public:
    BassPreamp()
    {
        static const ParamInfo pDrv  { "drive", "Drive",      0.0f, 100.0f, 30.0f, "%" };
        static const ParamInfo pBld  { "blend", "Mistura",    0.0f, 100.0f, 60.0f, "%" };
        static const ParamInfo pLow  { "low",   "Graves",    -12.0f, 12.0f, 2.0f, "dB" };
        static const ParamInfo pMid  { "mid",   "Médios",    -12.0f, 12.0f, 0.0f, "dB" };
        static const ParamInfo pMidF { "midf",  "Freq. méd.", 250.0f, 2000.0f, 700.0f, "Hz", 700.0f };
        static const ParamInfo pHigh { "high",  "Agudos",    -12.0f, 12.0f, 1.0f, "dB" };
        static const ParamInfo pLvl  { "level", "Volume",    -12.0f, 12.0f, 0.0f, "dB" };
        addParam (pDrv); addParam (pBld); addParam (pLow); addParam (pMid); addParam (pMidF); addParam (pHigh); addParam (pLvl);
    }
    const char* id() const override   { return "basspreamp"; }
    const char* nome() const override { return "Preamp de Baixo"; }
    Category categoria() const override { return Category::Amp; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; ult.fill (-999.0f); pre.highPass (s, 120.0f, 0.7f); post.lowPass (s, 5000.0f, 0.7f); reset(); }
    void reset() override { for (auto* b : { &lo, &md, &hi, &pre, &post }) b->reset(); }
    void process (float* d, int n) override
    {
        const std::array<float, 4> k { p (2), p (3), p (4), p (5) };
        if (k != ult) { ult = k; lo.lowShelf (sr, 80.0f, k[0]); md.peak (sr, k[2], 0.9f, k[1]); hi.highShelf (sr, 3500.0f, k[3]); }
        const float drv = dbToGain (6.0f + 30.0f * p (0) * 0.01f), bld = p (1) * 0.01f, g = dbToGain (p (6));
        const float comp = 1.0f / std::sqrt (drv);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            // caminho saturado sem o grave (grave limpo e firme vem do sinal original)
            const float s = post.process (std::tanh (pre.process (x) * drv) * comp * 1.6f);
            const float y = x * (1.0f - bld) + (x * 0.5f + s) * bld;
            d[i] = hi.process (md.process (lo.process (y))) * g;
        }
    }
private:
    Biquad lo, md, hi, pre, post; std::array<float, 4> ult {};
};

// ============================ MODULAÇÃO ============================
// Uni-vibe: 4 all-pass com frequências escalonadas e LFO assimétrico (lâmpada + fotocélula).
class UniVibe : public Effect
{
public:
    UniVibe()
    {
        static const char* const modos[] = { "Chorus", "Vibrato" };
        static const ParamInfo pRate { "rate",  "Velocidade", 0.3f, 10.0f, 2.0f, "Hz", 2.0f };
        static const ParamInfo pInt  { "depth", "Intensid.",  0.0f, 100.0f, 70.0f, "%" };
        static const ParamInfo pModo { "mode",  "Modo",       0.0f, 1.0f, 0.0f, "", 0.0f, modos };
        static const ParamInfo pLvl  { "level", "Volume",    -12.0f, 6.0f, 0.0f, "dB" };
        addParam (pRate); addParam (pInt); addParam (pModo); addParam (pLvl);
    }
    const char* id() const override   { return "univibe"; }
    const char* nome() const override { return "Uni-Vibe"; }
    Category categoria() const override { return Category::Modulacao; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { for (auto& z : ap) z = 0.0f; lfo.reset(); lamp = 0.0f; cont = 0; }
    void process (float* d, int n) override
    {
        lfo.setRate (sr, p (0));
        const float depth = p (1) * 0.01f, g = dbToGain (p (3));
        const bool vib = p (2) > 0.5f;
        static constexpr float base[4] = { 80.0f, 250.0f, 900.0f, 2500.0f };
        const float lampK = 1.0f - timeCoef (12.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float s = 0.5f + 0.5f * lfo.sine();
            lamp += (s * s - lamp) * lampK;                     // lâmpada: sobe rápido, curva assimétrica
            const float m = 1.0f + 3.0f * depth * lamp;
            float y = d[i];
            if ((cont++ & 7) == 0)   // coeficientes a cada 8 amostras: a lâmpada é lenta
                for (int k = 0; k < 4; ++k)
                {
                    const float t = std::tan (kPi * std::min (0.45f * (float) sr, base[k] * m) / (float) sr);
                    coef[k] = (t - 1.0f) / (t + 1.0f);
                }
            for (int k = 0; k < 4; ++k)
            {
                const float a = coef[k];
                const float o = a * y + ap[k];
                ap[k] = y - a * o;
                y = o;
            }
            d[i] = (vib ? y : 0.5f * (d[i] + y)) * g;
        }
    }
private:
    float ap[4] {}, coef[4] {}; Lfo lfo; float lamp = 0.0f; unsigned cont = 0;
};

// Slicer: corta o som em ritmo (padrões de 8 passos).
class Slicer : public Effect
{
public:
    Slicer()
    {
        static const char* const pads[] = { "Colcheias", "Galope", "Síncope", "Pulsado" };
        static const ParamInfo pBpm  { "bpm",    "Andamento", 40.0f, 220.0f, 110.0f, "BPM" };
        static const ParamInfo pPad  { "pattern","Padrão",    0.0f, 3.0f, 0.0f, "", 0.0f, pads };
        static const ParamInfo pDep  { "depth",  "Profund.",  0.0f, 100.0f, 100.0f, "%" };
        static const ParamInfo pSm   { "smooth", "Suavidade", 1.0f, 30.0f, 4.0f, "ms" };
        addParam (pBpm); addParam (pPad); addParam (pDep); addParam (pSm);
    }
    const char* id() const override   { return "slicer"; }
    const char* nome() const override { return "Slicer"; }
    Category categoria() const override { return Category::Modulacao; }
    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; reset(); }
    void reset() override { fase = 0.0f; g = 1.0f; }
    void process (float* d, int n) override
    {
        static constexpr uint8_t padroes[4] = { 0b11111111, 0b10110110, 0b10010010, 0b10101010 };
        const float passo = p (0) / 60.0f * 4.0f / (float) sr;   // semicolcheias
        const uint8_t pad = padroes[juce::jlimit (0, 3, (int) std::lround (p (1)))];
        const float dep = p (2) * 0.01f, k = 1.0f - timeCoef (p (3), sr);
        for (int i = 0; i < n; ++i)
        {
            fase += passo; if (fase >= 8.0f) fase -= 8.0f;
            const int s = (int) fase;
            const bool aberto = ((pad >> (7 - s)) & 1) != 0 && (fase - (float) s) < 0.6f;
            g += ((aberto ? 1.0f : 1.0f - dep) - g) * k;
            d[i] *= g;
        }
    }
private:
    float fase = 0.0f, g = 1.0f;
};
} // namespace ped
