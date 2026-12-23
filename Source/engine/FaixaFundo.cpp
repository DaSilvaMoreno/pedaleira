#include "FaixaFundo.h"

namespace ped
{
FaixaFundo::FaixaFundo()
{
    saida.setSize (2, 4096);
    saida.clear();
}

FaixaFundo::~FaixaFundo()
{
    atual = nullptr;
}

//==============================================================================
std::unique_ptr<FaixaFundo::Dados> FaixaFundo::decodificar (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();   // WAV, AIFF, FLAC, OGG, MP3 (+ formatos do sistema no iPhone)
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr)   // nome sem extensão conhecida: tenta pelo conteúdo
        rd.reset (fm.createReaderFor (std::make_unique<juce::FileInputStream> (f)));
    if (rd == nullptr || rd->sampleRate <= 0.0 || rd->lengthInSamples <= 0) return nullptr;

    const auto total = juce::jmin (rd->lengthInSamples, (juce::int64) (kMaxSegundos * rd->sampleRate));
    auto d = std::make_unique<Dados>();
    d->taxa = rd->sampleRate;
    try { d->amostras.resize ((size_t) total * 2); }
    catch (...) { return nullptr; }   // sem memória

    constexpr int bloco = 32768;
    juce::AudioBuffer<float> tmp (2, bloco);
    juce::int64 pos = 0;
    while (pos < total)
    {
        const int qtd = (int) juce::jmin ((juce::int64) bloco, total - pos);
        tmp.clear();
        if (! rd->read (&tmp, 0, qtd, pos, true, true)) break;
        const float* l = tmp.getReadPointer (0);
        const float* r = tmp.getReadPointer (rd->numChannels > 1 ? 1 : 0);
        auto* o = d->amostras.data() + pos * 2;
        for (int i = 0; i < qtd; ++i)
        {
            o[2 * i]     = (int16_t) juce::jlimit (-32767.0f, 32767.0f, l[i] * 32767.0f);
            o[2 * i + 1] = (int16_t) juce::jlimit (-32767.0f, 32767.0f, r[i] * 32767.0f);
        }
        pos += qtd;
    }
    d->quadros = pos;
    if (pos <= 0) return nullptr;
    d->amostras.resize ((size_t) pos * 2);
    return d;
}

void FaixaFundo::instalar (std::unique_ptr<Dados> dados, const juce::File& f)
{
    tocandoFlag = false;
    auto* novo = dados.release();
    auto* velho = dono.release();
    atual.store (novo);
    // espera o áudio soltar a música antiga (ele nunca lê sem conferir "atual" de novo)
    int esperas = 0;
    while (velho != nullptr && emUso.load() == velho && esperas++ < 250)
        juce::Thread::sleep (2);
    if (velho != nullptr && emUso.load() != velho) delete velho;   // (se o áudio travou, melhor vazar que quebrar)
    dono.reset (novo);
    nomeFaixa = novo != nullptr ? f.getFileNameWithoutExtension() : juce::String();
    arquivoFaixa = novo != nullptr ? f : juce::File();
    duracaoSeg = novo != nullptr ? (double) novo->quadros / novo->taxa : 0.0;
    posSeg = 0.0;
    abB = -1.0;
}

void FaixaFundo::descarregar() { instalar (nullptr, juce::File()); }

void FaixaFundo::tocar()
{
    if (! temFaixa()) return;
    if (! repetir.load() && ! temAB() && posicao() >= duracao() - 0.05) pedidoPos = 0.0;   // acabou: recomeça
    tocandoFlag = true;
}

//==============================================================================
void FaixaFundo::prepare (double sampleRate, int maxBlock)
{
    taxaSaida = sampleRate;
    saida.setSize (2, juce::jmax (maxBlock, 256), false, true, false);
    saida.clear();
    accL.assign (kGrao, 0.0f); accR.assign (kGrao, 0.0f);
    prontoL.assign (kHop, 0.0f); prontoR.assign (kHop, 0.0f);
    regiao.assign (2 * kBusca + kCorr + 4, 0.0f);
    natural.assign (kCorr, 0.0f);
    janela.resize (kGrao);
    for (int j = 0; j < kGrao; ++j)   // Hann periódica: com 50% de sobreposição soma exatamente 1
        janela[(size_t) j] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) j / (float) kGrao);
    ganhoAtual = 0.0f;
    lidosProntos = kHop;
    if (pedidoPos.load() < 0.0) pedidoPos = posSeg.load();   // aparelho reabriu: continua de onde estava
}

int FaixaFundo::mapear (juce::int64 i, const Dados& d) const
{
    const auto len = d.quadros;
    const double a = abA.load (std::memory_order_relaxed), b = abB.load (std::memory_order_relaxed);
    if (b > a)
    {
        const auto ai = juce::jlimit ((juce::int64) 0, len, (juce::int64) (a * d.taxa));
        const auto bi = juce::jlimit ((juce::int64) 0, len, (juce::int64) (b * d.taxa));
        if (bi - ai > 64 && i >= bi) i = ai + (i - ai) % (bi - ai);
    }
    else if (repetir.load (std::memory_order_relaxed) && len > 0 && i >= len)
        i %= len;
    return (i < 0 || i >= len) ? -1 : (int) i;
}

void FaixaFundo::quadro (const Dados& d, double p, float& l, float& r) const
{
    // interpolação de Hermite (4 pontos): troca a taxa do arquivo pela do aparelho sem chiado
    const auto i = (juce::int64) std::floor (p);
    const float t = (float) (p - (double) i);
    float xl[4], xr[4];
    for (int k = 0; k < 4; ++k)
    {
        const int m = mapear (i - 1 + k, d);
        xl[k] = m < 0 ? 0.0f : (float) d.amostras[(size_t) m * 2] * (1.0f / 32768.0f);
        xr[k] = m < 0 ? 0.0f : (float) d.amostras[(size_t) m * 2 + 1] * (1.0f / 32768.0f);
    }
    auto herm = [t] (const float* x)
    {
        const float c1 = 0.5f * (x[2] - x[0]);
        const float c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
        const float c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
        return ((c3 * t + c2) * t + c1) * t + x[1];
    };
    l = herm (xl);
    r = herm (xr);
}

void FaixaFundo::reiniciarEm (double p)
{
    const double r = dadosAnteriores != nullptr ? dadosAnteriores->taxa / taxaSaida : 1.0;
    posGrao = p;
    inicioAnterior = p - kHop * r;   // a "continuação natural" do grão anterior cai exatamente em p
    std::fill (accL.begin(), accL.end(), 0.0f);
    std::fill (accR.begin(), accR.end(), 0.0f);
    lidosProntos = kHop;
}

void FaixaFundo::novoGrao (const Dados& d)
{
    const double r = d.taxa / taxaSaida;
    const double s = (double) velocidade.load (std::memory_order_relaxed);

    // laços: volta o ponteiro (e a referência do grão anterior, para o alinhamento continuar valendo)
    const double a = abA.load (std::memory_order_relaxed) * d.taxa, b = abB.load (std::memory_order_relaxed) * d.taxa;
    if (b > a + 64.0)
    {
        if (posGrao >= b) { const double v = std::floor ((posGrao - a) / (b - a)) * (b - a); posGrao -= v; inicioAnterior -= v; }
    }
    else if (repetir.load (std::memory_order_relaxed))
    {
        const double len = (double) d.quadros;
        if (posGrao >= len) { posGrao -= len; inicioAnterior -= len; }
    }
    else if (posGrao >= (double) d.quadros)
    {
        tocandoFlag = false;   // acabou a música
        pedidoPos = 0.0;
    }

    // WSOLA: procura, perto da posição nominal, o trecho que melhor continua o grão anterior
    const double nat0 = inicioAnterior + kHop * r;
    const double base = posGrao - kBusca * r;
    float l, rr;
    for (int k = 0; k < (int) regiao.size(); ++k) { quadro (d, base + k * r, l, rr); regiao[(size_t) k] = l + rr; }
    for (int j = 0; j < kCorr; ++j) { quadro (d, nat0 + j * r, l, rr); natural[(size_t) j] = l + rr; }
    auto nota = [this] (int delta)
    {
        float c = 0.0f, e = 1.0e-6f;
        for (int j = 0; j < kCorr; j += 4)
        {
            const float x = regiao[(size_t) (delta + j)];
            c += natural[(size_t) j] * x;
            e += x * x;
        }
        return c / std::sqrt (e);
    };
    int melhor = kBusca;
    float melhorNota = nota (kBusca) + 1.0e-4f;   // empate: fica na posição nominal
    for (int delta = 0; delta <= 2 * kBusca; delta += 2)
    {
        if (delta == kBusca) continue;
        const float v = nota (delta);
        if (v > melhorNota) { melhorNota = v; melhor = delta; }
    }
    const double inicio = base + melhor * r;

    for (int j = 0; j < kGrao; ++j)
    {
        quadro (d, inicio + j * r, l, rr);
        const float w = janela[(size_t) j];
        accL[(size_t) j] += w * l;
        accR[(size_t) j] += w * rr;
    }
    std::copy (accL.begin(), accL.begin() + kHop, prontoL.begin());
    std::copy (accR.begin(), accR.begin() + kHop, prontoR.begin());
    std::copy (accL.begin() + kHop, accL.end(), accL.begin());
    std::copy (accR.begin() + kHop, accR.end(), accR.begin());
    std::fill (accL.begin() + kHop, accL.end(), 0.0f);
    std::fill (accR.begin() + kHop, accR.end(), 0.0f);

    inicioAnterior = inicio;
    posGrao += kHop * r * s;
}

bool FaixaFundo::render (int n)
{
    Dados* d;
    do { d = atual.load(); emUso.store (d); } while (d != atual.load());
    struct Solta { std::atomic<Dados*>& e; ~Solta() { e.store (nullptr); } } solta { emUso };

    if (d == nullptr || n > saida.getNumSamples() || accL.empty()) { ganhoAtual = 0.0f; return false; }
    if (d != dadosAnteriores) { dadosAnteriores = d; reiniciarEm (0.0); }
    const double pedido = pedidoPos.exchange (-1.0);
    if (pedido >= 0.0) reiniciarEm (pedido * d->taxa);

    const bool ativo = tocandoFlag.load (std::memory_order_relaxed);
    if (! ativo && ganhoAtual <= 0.0001f) return false;

    auto* l = saida.getWritePointer (0);
    auto* r = saida.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        if (lidosProntos >= kHop) { novoGrao (*d); lidosProntos = 0; }
        l[i] = prontoL[(size_t) lidosProntos];
        r[i] = prontoR[(size_t) lidosProntos];
        ++lidosProntos;
    }

    // volume com rampa (sem estalo ao mexer, dar play ou pausar)
    const float alvo = ativo ? juce::Decibels::decibelsToGain (volumeDb.load (std::memory_order_relaxed), -60.0f) : 0.0f;
    const float passo = (alvo - ganhoAtual) / (float) juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
    {
        ganhoAtual += passo;
        l[i] *= ganhoAtual;
        r[i] *= ganhoAtual;
    }
    ganhoAtual = alvo;
    posSeg = juce::jmax (0.0, posGrao / d->taxa);
    return true;
}
} // namespace ped
