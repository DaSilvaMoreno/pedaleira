#pragma once
// Faixa de fundo: toca uma música (MP3/WAV/OGG/FLAC) junto com a pedaleira, para praticar.
// A música é decodificada inteira na memória (16 bits estéreo) numa thread de fundo; o áudio só lê
// dela, sem travas. Velocidade sem mudar o tom (WSOLA) e repetição de um trecho (A–B).
#include <JuceHeader.h>

namespace ped
{
class FaixaFundo
{
public:
    struct Dados
    {
        std::vector<int16_t> amostras;   // L R L R ...
        juce::int64 quadros = 0;
        double taxa = 44100.0;
    };

    FaixaFundo();
    ~FaixaFundo();

    // ---- qualquer thread: lê e decodifica o arquivo (pode levar alguns segundos) ----
    static std::unique_ptr<Dados> decodificar (const juce::File& arquivo);
    static constexpr double kMaxSegundos = 15.0 * 60.0;

    // ---- UI ----
    void instalar (std::unique_ptr<Dados> dados, const juce::File& arquivo);   // troca a música (espera o áudio soltar a antiga)
    void descarregar();
    bool temFaixa() const { return atual.load() != nullptr; }
    juce::String nome() const { return nomeFaixa; }
    juce::File arquivo() const { return arquivoFaixa; }
    void tocar();
    void pausar() { tocandoFlag = false; }
    bool tocando() const { return tocandoFlag.load(); }
    void irPara (double segundos) { pedidoPos = juce::jmax (0.0, segundos); }
    double posicao() const { return posSeg.load(); }
    double duracao() const { return duracaoSeg.load(); }
    void setRepetir (bool r) { repetir = r; }
    bool repetindo() const { return repetir.load(); }
    void setVelocidade (float v) { velocidade = juce::jlimit (0.5f, 1.25f, v); }
    float getVelocidade() const { return velocidade.load(); }
    // trecho A–B (segundos); b <= a desliga
    void setAB (double a, double b) { abA = a; abB = b; }
    void limparAB() { abB = -1.0; }
    bool temAB() const { return abB.load() > abA.load(); }
    double pontoA() const { return abA.load(); }
    double pontoB() const { return abB.load(); }
    std::atomic<float> volumeDb { -6.0f };

    // ---- áudio ----
    void prepare (double sampleRate, int maxBlock);
    void release() {}
    bool render (int n);   // false: parada e em silêncio (L/R não preenchidos)
    const float* esquerda() const { return saida.getReadPointer (0); }
    const float* direita() const  { return saida.getReadPointer (1); }

private:
    static constexpr int kGrao = 2048, kHop = kGrao / 2, kBusca = 384, kCorr = 512;

    int mapear (juce::int64 i, const Dados& d) const;   // índice real do quadro (laço A–B / repetir) ou -1
    void quadro (const Dados& d, double p, float& l, float& r) const;
    void novoGrao (const Dados& d);
    void reiniciarEm (double posQuadros);

    std::atomic<Dados*> atual { nullptr };
    std::atomic<Dados*> emUso { nullptr };
    std::unique_ptr<Dados> dono;
    juce::String nomeFaixa;
    juce::File arquivoFaixa;

    std::atomic<bool> tocandoFlag { false }, repetir { true };
    std::atomic<float> velocidade { 1.0f };
    std::atomic<double> pedidoPos { -1.0 }, posSeg { 0.0 }, duracaoSeg { 0.0 }, abA { 0.0 }, abB { -1.0 };

    // estado do áudio
    double taxaSaida = 48000.0;
    double posGrao = 0.0, inicioAnterior = 0.0;   // em quadros do arquivo
    Dados* dadosAnteriores = nullptr;
    std::vector<float> accL, accR, prontoL, prontoR, janela, regiao, natural;
    int lidosProntos = kHop;
    float ganhoAtual = 0.0f;
    juce::AudioBuffer<float> saida;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FaixaFundo)
};
} // namespace ped
