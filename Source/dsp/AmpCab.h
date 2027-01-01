#pragma once
#include "Effect.h"
#include "Oversampler.h"
#include "CurvaAA.h"
#include <juce_dsp/juce_dsp.h>

namespace ped
{
// ---------------- Timbres de amplificador (genéricos, por estilo) ----------------
struct VozAmp
{
    float preDb, faixaDb;     // ganho de entrada: preDb + faixaDb * knob
    float hp;                 // passa-alta antes da 1ª válvula (0 = sem; "tight" no metal)
    int estagios;             // 1 ou 2 estágios de pré
    float graveF, medioF, medioOff, agudoF, presF, lp;   // tone stack (lp 0 = sem corte de agudos)
    float saida;              // compensação de volume
};

// 0..3 mantêm o som dos presets antigos
inline const VozAmp& vozAmp (int m)
{
    static const VozAmp v[] = {
        {  -6.0f, 20.0f,  30.0f, 1, 120.0f, 650.0f,  0.0f, 3200.0f, 4500.0f, 11000.0f, 1.2f  },  // 0 Limpo
        {   6.0f, 30.0f,  30.0f, 1, 120.0f, 650.0f,  0.0f, 3200.0f, 4500.0f, 11000.0f, 0.6f  },  // 1 Crunch
        {  18.0f, 36.0f,  30.0f, 2, 120.0f, 650.0f, -3.0f, 3200.0f, 4500.0f, 11000.0f, 0.6f  },  // 2 Alto ganho
        {   0.0f, 26.0f,   0.0f, 1,  80.0f, 500.0f,  0.0f, 2500.0f, 5000.0f,     0.0f, 0.6f  },  // 3 Baixo valvulado
        {   0.0f, 24.0f,  60.0f, 1, 110.0f, 900.0f,  1.0f, 2800.0f, 5500.0f, 12000.0f, 0.9f  },  // 4 Brilhante (classe A)
        {   4.0f, 28.0f,  40.0f, 1, 100.0f, 700.0f,  2.0f, 2600.0f, 4000.0f,  8000.0f, 0.7f  },  // 5 Blues (tweed)
        {  22.0f, 34.0f, 140.0f, 2, 100.0f, 750.0f, -6.0f, 3500.0f, 5000.0f,  9500.0f, 0.55f },  // 6 Metal moderno
        { -10.0f, 16.0f,  40.0f, 1, 150.0f, 600.0f, -1.0f, 3000.0f, 4000.0f,  7000.0f, 1.3f  },  // 7 Jazz (transistor)
        {  -6.0f, 22.0f,  25.0f, 1,  70.0f, 400.0f, -2.0f, 3000.0f, 6000.0f,     0.0f, 1.1f  },  // 8 Baixo moderno
        { -14.0f, 12.0f,  70.0f, 1, 100.0f, 800.0f, -1.0f, 3500.0f, 7000.0f,     0.0f, 1.4f  },  // 9 Violão
        {  10.0f, 30.0f,  30.0f, 1,  70.0f, 550.0f,  1.5f, 2500.0f, 4500.0f,  6500.0f, 0.5f  },  // 10 Baixo drive (rock)
        { -12.0f, 14.0f,  25.0f, 1,  60.0f, 450.0f, -3.0f, 3500.0f, 7000.0f,     0.0f, 1.4f  }   // 11 Baixo hi-fi (transistor)
    };
    return v[juce::jlimit (0, 11, m)];
}

// Núcleo do amplificador, usado pelo "Amplificador" e pelos combos.
class NucleoAmp
{
public:
    void prepare (double s, int mb)
    {
        sr = s; maxBlock = mb;
        os.prepare (s, mb);
        const double osr = s * Oversampler4x::kFactor;
        interHp.setCutoff (osr, 120.0f);
        dcBlock.setCutoff (s, 10.0f);
        vol.prepare (s); vol.snap (1.0f);
        lastKey.fill (-1.0f);
        reset();
    }
    void reset()
    {
        os.reset(); couplingHp.reset(); interHp.reset(); dcBlock.reset();
        bass.reset(); mid.reset(); treble.reset(); presence.reset(); brightCut.reset();
        sag = 1.0f;
        recomecar = true;
        aa1.reset (valvula1()); aa2.reset (valvula2()); aaPot.reset (potencia());
    }
    int latencia() const { return os.latencySamples(); }

    // ganho 0..100; graves/médios/agudos/presença 0..10; volumeDb
    void process (float* d, int n, int model, float ganho, float gr, float md, float ag, float pr, float volumeDb)
    {
        if (n > maxBlock) n = maxBlock;
        const auto& vz = vozAmp (model);
        updateTone (model, gr, md, ag, pr);
        const float pre = dbToGain (vz.preDb + vz.faixaDb * ganho * 0.01f);
        const bool comHp = vz.hp > 0.0f;
        const bool dois = vz.estagios >= 2;

        const auto& t1 = valvula1(); const auto& t2 = valvula2(); const auto& tp = potencia();
        float* up = os.upsample (d, n);
        const int nu = n * Oversampler4x::kFactor;
        const float sagRel = timeCoef (80.0f, sr * Oversampler4x::kFactor);
        for (int i = 0; i < nu; ++i)
        {
            float x = (comHp ? couplingHp.hp (up[i]) : up[i]) * pre;
            x = aa1.process (t1, x);                      // 1º estágio (válvula, leve assimetria)
            if (dois)
            {
                x = interHp.hp (x) * 8.0f;
                x = aa2.process (t2, x);                  // 2º estágio
            }
            // saturação de potência com "sag" (compressão quando toca forte)
            const float a = std::fabs (x);
            sag = a > sag ? sag + (a - sag) * 0.01f : sag * sagRel + (1.0f - sagRel) * a;
            x = aaPot.process (tp, x * (1.2f - 0.3f * clampf (sag, 0.0f, 1.0f)));
            up[i] = x;
        }
        os.downsample (d, n);

        vol.setTarget (dbToGain (volumeDb) * vz.saida);
        if (recomecar) { vol.snap (vol.target); recomecar = false; }   // religado: não desliza do volume antigo
        const bool corta = vz.lp > 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float y = bass.process (d[i]);
            y = mid.process (y);
            y = treble.process (y);
            y = presence.process (y);
            if (corta) y = brightCut.process (y);
            d[i] = dcBlock.hp (y) * vol.next();
        }
    }

private:
    static const TabelaCurva& valvula1() { static const TabelaCurva t ([] (double x) { return std::tanh (x + 0.1) - std::tanh (0.1); }); return t; }
    static const TabelaCurva& valvula2() { static const TabelaCurva t ([] (double x) { return std::tanh (x - 0.15) + std::tanh (0.15); }); return t; }
    static const TabelaCurva& potencia() { static const TabelaCurva t ([] (double x) { return std::tanh (x); }); return t; }

    void updateTone (int model, float gr, float md, float ag, float pr)
    {
        const std::array<float, 5> key { (float) model, gr, md, ag, pr };
        if (key == lastKey) return;
        const bool trocouModelo = (int) lastKey[0] != model;
        lastKey = key;
        const auto& vz = vozAmp (model);
        auto knob = [] (float v) { return (v - 5.0f) * 2.4f; }; // 0..10 -> -12..+12 dB
        if (trocouModelo && vz.hp > 0.0f) couplingHp.setCutoff (sr * Oversampler4x::kFactor, vz.hp);
        const float nyq = (float) sr * 0.45f;
        bass.lowShelf (sr, vz.graveF, knob (gr));
        mid.peak (sr, vz.medioF, 0.8f, knob (md) + vz.medioOff);
        treble.highShelf (sr, juce::jmin (vz.agudoF, nyq), knob (ag));
        presence.peak (sr, juce::jmin (vz.presF, nyq), 0.7f, knob (pr) * 0.6f);
        if (vz.lp > 0.0f) brightCut.lowPass (sr, juce::jmin (vz.lp, nyq), 0.7f);
    }

    double sr = 48000.0;
    int maxBlock = 512;
    Oversampler4x os;
    OnePole couplingHp, interHp, dcBlock;
    Biquad bass, mid, treble, presence, brightCut;
    Smoothed vol;
    CurvaAA aa1, aa2, aaPot;
    bool recomecar = true;
    float sag = 1.0f;
    std::array<float, 5> lastKey { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
};

// ---------------- Amplificador (cabeçote) ----------------
class Amp : public Effect
{
public:
    Amp()
    {
        static const char* const modelos[] = { "Limpo", "Crunch", "Alto ganho", "Baixo", "Brilhante", "Blues",
                                               "Metal", "Jazz", "Baixo moderno", "Violão" };
        static const ParamInfo pModel { "model",    "Modelo",   0.0f, 9.0f, 1.0f, "", 0.0f, modelos };
        static const ParamInfo pGain  { "gain",     "Ganho",    0.0f, 100.0f, 50.0f, "%" };
        static const ParamInfo pBass  { "bass",     "Graves",   0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pMid   { "mid",      "Médios",   0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pTreb  { "treble",   "Agudos",   0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pPres  { "presence", "Presença", 0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pVol   { "master",   "Volume", -30.0f, 6.0f, -6.0f, "dB" };
        addParam (pModel); addParam (pGain); addParam (pBass); addParam (pMid);
        addParam (pTreb); addParam (pPres); addParam (pVol);
    }
    const char* id() const override   { return "amp"; }
    const char* nome() const override { return "Amplificador"; }
    Category categoria() const override { return Category::Amp; }

    void prepare (double s, int mb) override { sr = s; maxBlockSize = mb; nucleo.prepare (s, mb); }
    void reset() override { nucleo.reset(); }
    int latencySamples() const override { return nucleo.latencia(); }
    void process (float* d, int n) override
    {
        nucleo.process (d, n, (int) std::lround (p (0)), p (1), p (2), p (3), p (4), p (5), p (6));
    }

private:
    NucleoAmp nucleo;
};

// ---------------- Resposta de alto-falante por filtros ----------------
inline const char* const* nomesCaixas()
{
    static const char* const tipos[] = { "1x12", "4x12", "Baixo 4x10", "Baixo 1x15", "2x12 aberta", "1x10",
                                         "4x12 vintage", "2x12 fechada", "Baixo 8x10", "Baixo 2x10", "Violão", "Direto",
                                         "Baixo 1x12", "Baixo 4x10 + corneta" };
    return tipos;
}
constexpr int kNumCaixas = 14;

class ModeloFalante
{
public:
    void prepare (double s) { sr = s; lastKey = -1.0f; reset(); }
    void reset() { for (auto& b : f) b.reset(); }
    void process (float* d, int n, int tipo, float mic01)
    {
        if (tipo == kDireto) return;   // sem caixa: som intacto
        update (tipo, mic01);
        for (int i = 0; i < n; ++i)
        {
            float y = d[i];
            for (int k = 0; k < usados; ++k) y = f[k].process (y);
            d[i] = y * nivel;
        }
    }

private:
    static constexpr int kDireto = 11;

    // Aproximação da resposta de um alto-falante: ressonância grave, corte de agudos e "picos" de cone.
    void update (int t, float mic)
    {
        t = juce::jlimit (0, kNumCaixas - 1, t);
        const float key = (float) t * 1000.0f + mic;
        if (key == lastKey) return;
        lastKey = key;
        struct Spec { float hp, res, resDb, peak, peakDb, notch, notchDb, lp; };
        static const Spec specs[kNumCaixas] = {
            {  80.0f, 110.0f, 4.0f, 2500.0f, 4.0f,  900.0f, -4.0f,  5500.0f },   // 1x12 aberta
            {  90.0f, 100.0f, 6.0f, 2000.0f, 5.0f,  600.0f, -4.0f,  5000.0f },   // 4x12 fechada
            {  40.0f,  70.0f, 3.0f, 1800.0f, 3.0f,  400.0f, -4.0f,  4500.0f },   // baixo 4x10
            {  35.0f,  55.0f, 5.0f, 1200.0f, 2.0f,  300.0f, -4.0f,  3000.0f },   // baixo 1x15
            {  75.0f, 105.0f, 4.0f, 2800.0f, 4.5f, 1000.0f, -3.0f,  6000.0f },   // 2x12 aberta
            { 120.0f, 140.0f, 5.0f, 2200.0f, 5.0f, 1100.0f, -3.0f,  4800.0f },   // 1x10 pequena
            {  85.0f,  95.0f, 6.0f, 1800.0f, 6.0f,  550.0f, -5.0f,  4200.0f },   // 4x12 vintage (falantes antigos)
            {  80.0f, 100.0f, 5.0f, 2300.0f, 4.0f,  700.0f, -4.0f,  5500.0f },   // 2x12 fechada
            {  38.0f,  60.0f, 5.0f, 1500.0f, 3.0f,  450.0f, -4.0f,  4000.0f },   // baixo 8x10
            {  50.0f,  85.0f, 3.0f, 2200.0f, 3.0f,  500.0f, -3.0f,  5500.0f },   // baixo 2x10
            {  60.0f, 120.0f, 1.0f, 3500.0f, 1.0f,  800.0f, -1.0f, 15000.0f },   // violão (faixa larga + tweeter)
            {  20.0f, 100.0f, 0.0f, 2000.0f, 0.0f,  800.0f,  0.0f, 20000.0f },   // direto (sem caixa)
            {  55.0f,  90.0f, 4.0f, 2000.0f, 3.0f,  450.0f, -3.0f,  4500.0f },   // baixo 1x12 (cubo de ensaio)
            {  42.0f,  70.0f, 3.0f, 3500.0f, 3.0f,  450.0f, -4.0f,  9000.0f } }; // baixo 4x10 com corneta (slap)
        const auto& s = specs[t];
        const float nyq = (float) sr * 0.45f;
        f[0].highPass (sr, s.hp, 0.9f);
        f[1].peak (sr, s.res, 1.4f, s.resDb);
        f[2].peak (sr, s.notch, 1.0f, s.notchDb);
        f[3].peak (sr, s.peak, 1.5f, s.peakDb - 6.0f * mic);
        f[4].lowPass (sr, juce::jmin (nyq, s.lp * (1.0f - 0.35f * mic)), 0.8f);
        f[5].lowPass (sr, juce::jmin (nyq, s.lp * 1.6f), 0.6f);
        usados = 6; nivel = 1.0f;
        const bool guitarra = t <= 1 || (t >= 4 && t <= 7);
        if (guitarra)
        {
            // o que falta para soar como caixa microfonada: o cone "quebra" em picos e vales entre 1 e 5 kHz
            // e o agudo despenca logo depois (sem isso a distorção fica com chiado de abelha)
            f[6].peak (sr, s.res * 3.6f, 1.2f, -2.0f);
            f[7].peak (sr, s.peak * 1.42f, 3.5f, 3.0f);
            f[8].peak (sr, s.peak * 1.85f, 4.0f, -4.5f);
            f[9].lowPass (sr, juce::jmin (nyq, s.lp * (1.25f - 0.25f * mic)), 1.0f);
            usados = 10; nivel = 0.93f;   // mesmo volume de antes
        }
    }

    double sr = 48000.0;
    Biquad f[10];
    int usados = 6;
    float nivel = 1.0f;
    float lastKey = -1.0f;
};

// ---------------- Caixa (cab): IR carregado pelo usuário ou modelo por filtros ----------------
class Cabinet : public Effect
{
public:
    Cabinet()
    {
        static const ParamInfo pType { "type",  "Caixa",    0.0f, (float) (kNumCaixas - 1), 0.0f, "", 0.0f, nomesCaixas() };
        static const ParamInfo pMic  { "mic",   "Microfone",0.0f, 100.0f, 50.0f, "%" };   // centro <-> borda do cone
        static const ParamInfo pLvl  { "level", "Volume", -12.0f, 12.0f, 0.0f, "dB" };
        // cortes como nos carregadores de IR: tiram o "embolado" do grave e o chiado do agudo
        static const ParamInfo pLow  { "locut", "Corte grave", 20.0f, 400.0f, 20.0f, "Hz", 80.0f };
        static const ParamInfo pHigh { "hicut", "Corte agudo", 2000.0f, 20000.0f, 20000.0f, "Hz", 6000.0f };
        addParam (pType); addParam (pMic); addParam (pLvl); addParam (pLow); addParam (pHigh);
    }
    const char* id() const override   { return "cab"; }
    const char* nome() const override { return "Caixa"; }
    Category categoria() const override { return Category::Amp; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        conv.prepare ({ s, (juce::uint32) mb, 1 });
        falante.prepare (s);
        reset();
    }
    void reset() override { conv.reset(); falante.reset(); hp.reset(); lp.reset(); ultimoLow = ultimoHigh = -1.0f; }
    int latencySamples() const override { return 0; } // Convolution padrão (sem cabeça uniforme) não tem latência

    // Chamar da thread de mensagens. A JUCE carrega o IR em segundo plano, sem travar o áudio.
    // IR já decodificado (o buffer é movido para dentro da Convolution, que o processa em segundo plano).
    void carregarIR (juce::AudioBuffer<float>&& ir, double irSampleRate, const juce::String& nome)
    {
        conv.loadImpulseResponse (std::move (ir), irSampleRate, juce::dsp::Convolution::Stereo::no,
                                  juce::dsp::Convolution::Trim::yes, juce::dsp::Convolution::Normalise::yes);
        nomeIR = nome;
        usandoIR = true;
    }
    void usarModelo() { usandoIR = false; nomeIR.clear(); }
    juce::String getNomeIR() const { return nomeIR; }   // vazio = modelo interno
    // a Convolution começa com um IR de 1 amostra (passa direto) até o IR de verdade ficar pronto
    bool irPronto() const { return usandoIR.load() && conv.getCurrentIRSize() > 1; }

    void process (float* d, int n) override
    {
        if (usandoIR.load (std::memory_order_relaxed))
        {
            float* chans[] = { d };
            juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
            conv.process (juce::dsp::ProcessContextReplacing<float> (block));
        }
        else
            falante.process (d, n, (int) std::lround (p (0)), p (1) * 0.01f);

        const float fLow = p (3), fHigh = juce::jmin (p (4), (float) sr * 0.45f);
        if (fLow != ultimoLow)   { ultimoLow = fLow;   hp.highPass (sr, fLow); }
        if (fHigh != ultimoHigh) { ultimoHigh = fHigh; lp.lowPass (sr, fHigh); }
        const bool usaHp = fLow > 25.0f, usaLp = p (4) < 19000.0f;
        const float g = dbToGain (p (2));
        for (int i = 0; i < n; ++i)
        {
            float y = d[i];
            if (usaHp) y = hp.process (y);
            if (usaLp) y = lp.process (y);
            d[i] = y * g;
        }
    }

private:
    juce::dsp::Convolution conv;
    std::atomic<bool> usandoIR { false };
    juce::String nomeIR;
    ModeloFalante falante;
    Biquad hp, lp;
    float ultimoLow = -1.0f, ultimoHigh = -1.0f;
};

// ---------------- Combo: amplificador + alto-falante + reverb numa caixa só ----------------
class Combo : public Effect
{
public:
    struct Modelo { const char* nome; int voz, caixa; float mic; };
    static const Modelo& modelo (int k)
    {
        static const Modelo m[] = {
            { "Limpo 2x12",      0,  4, 0.35f },
            { "Brilhante 2x12",  4,  4, 0.30f },
            { "Blues 1x12",      5,  0, 0.40f },
            { "Britânico 2x12",  1,  6, 0.40f },
            { "Alto ganho 2x12", 2,  7, 0.45f },
            { "Metal 2x12",      6,  7, 0.40f },
            { "Jazz 1x12",       7,  0, 0.55f },
            { "Mini 1x10",       1,  5, 0.35f },
            { "Baixo 1x15",      3,  3, 0.40f },
            { "Baixo 2x10",      8,  9, 0.30f },
            { "Violão",          9, 10, 0.20f } };
        return m[juce::jlimit (0, kNumModelos - 1, k)];
    }
    static constexpr int kNumModelos = 11;

    Combo()
    {
        static const char* const nomes[] = { modelo (0).nome, modelo (1).nome, modelo (2).nome, modelo (3).nome, modelo (4).nome,
                                             modelo (5).nome, modelo (6).nome, modelo (7).nome, modelo (8).nome, modelo (9).nome,
                                             modelo (10).nome };
        static const ParamInfo pModel { "model",  "Modelo", 0.0f, (float) (kNumModelos - 1), 2.0f, "", 0.0f, nomes };
        static const ParamInfo pGain  { "gain",   "Ganho",  0.0f, 100.0f, 40.0f, "%" };
        static const ParamInfo pBass  { "bass",   "Graves", 0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pMid   { "mid",    "Médios", 0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pTreb  { "treble", "Agudos", 0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pRev   { "reverb", "Reverb", 0.0f, 100.0f, 15.0f, "%" };
        static const ParamInfo pVol   { "master", "Volume", -30.0f, 6.0f, -6.0f, "dB" };
        addParam (pModel); addParam (pGain); addParam (pBass); addParam (pMid);
        addParam (pTreb); addParam (pRev); addParam (pVol);
    }
    const char* id() const override   { return "combo"; }
    const char* nome() const override { return "Combo"; }
    Category categoria() const override { return Category::Amp; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        nucleo.prepare (s, mb);
        falante.prepare (s);
        rev.setSampleRate (s);
        ultimoRev = -1.0f;
        reset();
    }
    void reset() override { nucleo.reset(); falante.reset(); rev.reset(); }
    int latencySamples() const override { return nucleo.latencia(); }

    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        const auto& m = modelo ((int) std::lround (p (0)));
        nucleo.process (d, n, m.voz, p (1), p (2), p (3), p (4), 5.0f, p (6));
        falante.process (d, n, m.caixa, m.mic);

        // reverb de mola/sala do combo (só quando o knob está acima de zero)
        const float r = p (5) * 0.01f;
        if (r > 0.001f)
        {
            if (r != ultimoRev)
            {
                ultimoRev = r;
                juce::Reverb::Parameters pr;
                pr.roomSize = 0.45f; pr.damping = 0.55f; pr.width = 0.0f; pr.freezeMode = 0.0f;
                pr.wetLevel = r * 0.45f; pr.dryLevel = 1.0f;
                rev.setParameters (pr);
            }
            rev.processMono (d, n);
        }
    }

private:
    NucleoAmp nucleo;
    ModeloFalante falante;
    juce::Reverb rev;
    float ultimoRev = -1.0f;
};

// ---------------- Cubo de guitarra: pré + falante + reverb de mola + tremolo ----------------
class CuboGuitarra : public Effect
{
public:
    struct Modelo { const char* nome; int voz, caixa; float mic; };
    static const Modelo& modelo (int k)
    {
        static const Modelo m[] = {
            { "Limpo 2x12",      0,  4, 0.35f },
            { "Brilhante 2x12",  4,  4, 0.30f },
            { "Blues 1x12",      5,  0, 0.40f },
            { "Crunch 1x12",     1,  0, 0.40f },
            { "Britânico 2x12",  1,  6, 0.40f },
            { "Rock 4x12",       2,  6, 0.45f },
            { "Alto ganho 2x12", 2,  7, 0.45f },
            { "Metal 4x12",      6,  1, 0.40f },
            { "Jazz 1x12",       7,  0, 0.55f },
            { "Mini 1x10",       1,  5, 0.35f } };
        return m[juce::jlimit (0, kNumModelos - 1, k)];
    }
    static constexpr int kNumModelos = 10;

    CuboGuitarra()
    {
        static const char* const nomes[] = { modelo (0).nome, modelo (1).nome, modelo (2).nome, modelo (3).nome, modelo (4).nome,
                                             modelo (5).nome, modelo (6).nome, modelo (7).nome, modelo (8).nome, modelo (9).nome };
        static const ParamInfo pModel { "model",  "Modelo",  0.0f, (float) (kNumModelos - 1), 0.0f, "", 0.0f, nomes };
        static const ParamInfo pGain  { "gain",   "Ganho",   0.0f, 100.0f, 35.0f, "%" };
        static const ParamInfo pBass  { "bass",   "Graves",  0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pMid   { "mid",    "Médios",  0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pTreb  { "treble", "Agudos",  0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pRev   { "reverb", "Reverb",  0.0f, 100.0f, 20.0f, "%" };
        static const ParamInfo pTrem  { "trem",   "Tremolo", 0.0f, 100.0f, 0.0f, "%" };
        static const ParamInfo pVol   { "master", "Volume", -30.0f, 6.0f, -6.0f, "dB" };
        addParam (pModel); addParam (pGain); addParam (pBass); addParam (pMid);
        addParam (pTreb); addParam (pRev); addParam (pTrem); addParam (pVol);
    }
    const char* id() const override   { return "cuboguitarra"; }
    const char* nome() const override { return "Cubo de guitarra"; }
    Category categoria() const override { return Category::Amp; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        nucleo.prepare (s, mb);
        falante.prepare (s);
        rev.setSampleRate (s);
        ultimoRev = -1.0f;
        reset();
    }
    void reset() override { nucleo.reset(); falante.reset(); rev.reset(); fase = 0.0f; }
    int latencySamples() const override { return nucleo.latencia(); }

    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        const auto& m = modelo ((int) std::lround (p (0)));
        nucleo.process (d, n, m.voz, p (1), p (2), p (3), p (4), 5.0f, p (7));
        falante.process (d, n, m.caixa, m.mic);

        // tremolo de válvula (5,5 Hz, onda suave)
        const float t = clampf (p (6) * 0.01f, 0.0f, 1.0f);
        if (t > 0.001f)
        {
            const float passo = (float) (5.5 / sr);
            for (int i = 0; i < n; ++i)
            {
                fase += passo; if (fase >= 1.0f) fase -= 1.0f;
                const float lfo = 0.5f + 0.5f * std::sin (fase * 6.2831853f);
                d[i] *= 1.0f - t * 0.9f * lfo;
            }
        }

        // reverb de mola (só quando o knob está acima de zero)
        const float r = p (5) * 0.01f;
        if (r > 0.001f)
        {
            if (r != ultimoRev)
            {
                ultimoRev = r;
                juce::Reverb::Parameters pr;
                pr.roomSize = 0.38f; pr.damping = 0.45f; pr.width = 0.0f; pr.freezeMode = 0.0f;
                pr.wetLevel = r * 0.5f; pr.dryLevel = 1.0f;
                rev.setParameters (pr);
            }
            rev.processMono (d, n);
        }
    }

private:
    NucleoAmp nucleo;
    ModeloFalante falante;
    juce::Reverb rev;
    float ultimoRev = -1.0f, fase = 0.0f;
};

// ---------------- Cubo de baixo: compressor + pré + falante de baixo ----------------
class CuboBaixo : public Effect
{
public:
    struct Modelo { const char* nome; int voz, caixa; float mic; };
    static const Modelo& modelo (int k)
    {
        static const Modelo m[] = {
            { "Valvulado 1x15", 3,  3, 0.40f },
            { "Moderno 4x10",   8, 13, 0.30f },
            { "Moderno 2x10",   8,  9, 0.30f },
            { "Hi-fi 2x10",    11,  9, 0.20f },
            { "Rock 4x10",     10,  2, 0.40f },
            { "Drive 1x15",    10,  3, 0.45f },
            { "Ensaio 1x12",   11, 12, 0.35f },
            { "Stack 8x10",     3,  8, 0.45f } };
        return m[juce::jlimit (0, kNumModelos - 1, k)];
    }
    static constexpr int kNumModelos = 8;

    CuboBaixo()
    {
        static const char* const nomes[] = { modelo (0).nome, modelo (1).nome, modelo (2).nome, modelo (3).nome,
                                             modelo (4).nome, modelo (5).nome, modelo (6).nome, modelo (7).nome };
        static const ParamInfo pModel { "model",  "Modelo",     0.0f, (float) (kNumModelos - 1), 0.0f, "", 0.0f, nomes };
        static const ParamInfo pGain  { "gain",   "Ganho",      0.0f, 100.0f, 30.0f, "%" };
        static const ParamInfo pBass  { "bass",   "Graves",     0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pMid   { "mid",    "Médios",     0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pTreb  { "treble", "Agudos",     0.0f, 10.0f, 5.0f, "" };
        static const ParamInfo pComp  { "comp",   "Compressor", 0.0f, 100.0f, 25.0f, "%" };
        static const ParamInfo pVol   { "master", "Volume",   -30.0f, 6.0f, -6.0f, "dB" };
        addParam (pModel); addParam (pGain); addParam (pBass); addParam (pMid);
        addParam (pTreb); addParam (pComp); addParam (pVol);
    }
    const char* id() const override   { return "cubobaixo"; }
    const char* nome() const override { return "Cubo de baixo"; }
    Category categoria() const override { return Category::Amp; }

    void prepare (double s, int mb) override
    {
        sr = s; maxBlockSize = mb;
        nucleo.prepare (s, mb);
        falante.prepare (s);
        ataque = timeCoef (5.0f, s);
        soltura = timeCoef (150.0f, s);
        reset();
    }
    void reset() override { nucleo.reset(); falante.reset(); env = 0.0f; }
    int latencySamples() const override { return nucleo.latencia(); }

    void process (float* d, int n) override
    {
        if (n > maxBlockSize) n = maxBlockSize;
        const auto& m = modelo ((int) std::lround (p (0)));

        // compressor de entrada (como nos cubos de baixo): um knob só = limiar e razão juntos
        const float c = clampf (p (5) * 0.01f, 0.0f, 1.0f);
        if (c > 0.001f)
        {
            const float razao = 1.0f + 7.0f * c, inclina = 1.0f - 1.0f / razao;
            const float limiarDb = -12.0f - 18.0f * c;
            const float ganhoComp = dbToGain (9.0f * c);
            for (int i = 0; i < n; ++i)
            {
                const float a = std::fabs (d[i]);
                env = a > env ? ataque * env + (1.0f - ataque) * a : soltura * env + (1.0f - soltura) * a;
                const float acima = 20.0f * std::log10 (env + 1.0e-9f) - limiarDb;
                d[i] *= (acima > 0.0f ? dbToGain (-acima * inclina) : 1.0f) * ganhoComp;
            }
        }
        nucleo.process (d, n, m.voz, p (1), p (2), p (3), p (4), 5.0f, p (6));
        falante.process (d, n, m.caixa, m.mic);
    }

private:
    NucleoAmp nucleo;
    ModeloFalante falante;
    float env = 0.0f, ataque = 0.9f, soltura = 0.999f;
};} // namespace ped
