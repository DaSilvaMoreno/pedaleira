#pragma once
// Mini pedais + a case da pedaleira: só os pedais montados aparecem, em fileiras sobre os trilhos,
// ligados por cabos. Um espaço "+" adiciona pedais; toque longo abre o menu do pedal.
#include "PedalLookAndFeel.h"
#include "../engine/PedalBoard.h"

namespace ped
{
void desenharCache (juce::Graphics& g, const juce::Image& img, juce::Rectangle<int> area);   // imagem na escala da tela
void desenharMiniatura (juce::Graphics& g, const Effect& fx, juce::Rectangle<float> area, bool ligado);

//==============================================================================
// Um pedal na case, desenhado como pedal real (gabinete, knobs, chaves, LED).
// Toque no corpo = abre os ajustes; toque na chave = liga/desliga (duplo: 2ª chave tem função própria);
// toque longo = menu; arrastar = muda a posição; pedal de balanço: arrastar na vertical = pisar.
class PedalTile : public juce::Component, private juce::Timer
{
public:
    PedalTile (Effect& e, int indicePedal);

    std::function<void (int)> onSelecionar, onAlternar, onChave2, onMenu;
    std::function<void (int, juce::Point<int> posTela)> onArrastar;
    std::function<void (int)> onSoltar;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { if (! isVisible()) { imgTudo = {}; fundo = {}; sujo = true; } }   // libera memória das imagens
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void setSelecionado (bool s) { if (s != selecionado) { selecionado = s; invalidar(); } }
    void invalidar();   // estado mudou: refaz a imagem do pedal
    // Repinta se o estado mudou por fora (preset, tela de parâmetros, MIDI). Chamado pelo timer da UI.
    bool atualizarEstado();

    int indice() const { return idx; }
    Effect& efeito() { return fx; }
    bool estaArrastando() const { return arrastando; }

    static constexpr float proporcao = 0.68f;    // largura/altura de referência do espaço
    static constexpr float alturaJack = 0.20f;   // altura relativa dos jacks laterais
    static juce::Rectangle<float> corpoDe (juce::Rectangle<float> espaco);
    static juce::Rectangle<float> gabineteNoEspaco (const Effect&, juce::Rectangle<float> espaco);

private:
    void timerCallback() override;      // toque longo
    juce::Rectangle<float> corpo() const;
    int chaveEm (juce::Point<float>) const;
    void desenharBalanco (juce::Graphics&, juce::Rectangle<float> r);
    void desenharTudo (juce::Graphics&);
    juce::Image imgTudo;
    bool sujo = true;

    Effect& fx;
    const int idx;
    juce::Image fundo;
    const void* visualCache = nullptr;
    bool selecionado = false, ultimoLigado = false, apertado = false;
    bool arrastando = false, toqueLongo = false, naChave = false, ajustando = false;
    int chaveApertada = -1, ultimoContador = -1, alvoToque = -1, paramAjuste = -1;
    bool alvoEToggle = false;
    struct Alvo { int param; juce::Rectangle<float> area; bool toggle; };
    std::vector<Alvo> alvos;   // knobs, faders e mini chaves desenhados (para tocar direto no pedal)
    double piscaAte = 0.0;
    float posInicial = 0.0f;
    std::array<float, 32> ultimosParams { [] { std::array<float, 32> a {}; a.fill (-1.0e30f); return a; }() };
    int ultimoLooper = -1;
    juce::Point<int> posToque;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalTile)
};
//==============================================================================
// A case: moldura de alumínio, deck com trilhos, pedais montados em fileiras e cabos.
class CadeiaPedais : public juce::Component
{
public:
    explicit CadeiaPedais (PedalBoard& b);
    ~CadeiaPedais() override;

    std::function<void (int)> onSelecionar;       // pedal tocado
    std::function<void()> onEstadoMudou;          // liga/desliga pela case
    std::function<void (int)> onMontagemMudou;    // pedal adicionado (índice) ou removido (-1)

    void setSelecionado (int idx, bool rolarAte = true);
    void atualizarOrdem();                        // depois de trocar preset / montar / desmontar
    void atualizarEstados();                      // timer da UI (~20 Hz)
    void setRodape (const juce::String& texto, juce::Colour cor);   // status (latência) na borda da case
    bool fecharGaveta();                          // botão voltar: true se a gaveta estava aberta
    void alternar (int idx);                      // chave de pisar (liga/desliga; looper: grava/toca)
    void chave2 (int idx);                        // 2ª chave do pedal duplo
    void abrirGaveta() { abrirMenuAdicionar(); }  // modo foco: "+" leva à gaveta
    // Manual: área (coordenadas locais) de "pedal<N>" (índice na PedalBoard), "adicionar" ou "case".
    juce::Rectangle<int> areaGuia (const juce::String& id) const;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class BotaoAdicionar;
    class Gaveta : public juce::Component
    {
    public:
        explicit Gaveta (CadeiaPedais& o);
        void abrir();
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        struct Item { int idx; juce::Rectangle<int> area; };
        int itemEm (juce::Point<int>) const;
        void preencher();
        std::vector<Category> abas;
        std::vector<juce::Rectangle<int>> areasAba;
        int abaAtual = 0, abaApertada = -1;
        CadeiaPedais& dono;
        std::vector<Item> itens;
        juce::TextButton fecharBtn { "Fechar" };
        juce::Rectangle<int> areaTitulo;
        int idxApertado = -1;
    };
    void montarPedal (int idx);

    void arrastar (int idx, juce::Point<int> posTela);
    void soltar (int idx);
    void abrirMenuAdicionar();
    void abrirMenuPedal (int idx);
    void mover (int idx, int delta);
    void calcularGrade();
    void desenharFundo (juce::Graphics&);
    void desenharCabos (juce::Graphics&);
    juce::Image composto;      // fundo + jacks + cabos
    juce::String chaveCabos;
    juce::Rectangle<int> slot (int posicao) const;
    void posicionar (const std::vector<int>& ordem, bool animar, int exceto = -1);
    bool haPedaisNaGaveta() const;

    PedalBoard& board;
    juce::OwnedArray<PedalTile> tiles;          // indexado pelo índice do pedal na PedalBoard
    std::vector<int> ordemVisual, ordemProvisoria;
    std::unique_ptr<BotaoAdicionar> addBtn;
    std::unique_ptr<Gaveta> gaveta;

    juce::Rectangle<int> areaCase, areaDeck;
    juce::Image fundo;
    juce::Rectangle<int> fundoTam;
    juce::String rodape;
    juce::Colour corRodape;
    int tileW = 96, tileH = 140, gapX = 20, gapY = 16, colunas = 1, linhas = 1;
    juce::Point<int> origem;
    int selecionado = -1;
    int idxArrasto = -1;
    juce::Point<int> offsetArrasto;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CadeiaPedais)
};
} // namespace ped
