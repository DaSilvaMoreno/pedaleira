#pragma once
// Modo foco (faixa de miniaturas + um pedal grande, bom para tocar ao vivo) e a tela de presets em cartões.
#include "PedalTile.h"
#include "../engine/Presets.h"
#include "../engine/FaixaFundo.h"
#include "../engine/AudioEngine.h"
#include "../engine/BibliotecaIR.h"

namespace ped
{
//==============================================================================
// Faixa no topo com a cadeia em miniatura (ligada pela linha do sinal) e o pedal escolhido em tamanho grande.
class ModoFoco : public juce::Component
{
public:
    ModoFoco (PedalBoard& b, CadeiaPedais& c);
    ~ModoFoco() override;

    std::function<void (int)> onSelecionar;     // pedal escolhido na faixa ou pelas setas
    std::function<void (int)> onAbrirAjustes;   // toque no corpo do pedal grande
    std::function<void()> onAdicionar;          // "+" no fim da faixa

    void setSelecionado (int idx);
    void atualizarOrdem();
    void atualizarEstados();                    // timer da UI
    // paisagem: pedal à esquerda e os ajustes completos (painel do pedal) à direita
    void setComPainel (bool c) { if (c != comPainel) { comPainel = c; resized(); } }
    juce::Rectangle<int> getAreaPainel() const { return areaPainel; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void montarGrande();
    void irPara (int delta);
    void refazerFaixa();
    void garantirVisivel();
    juce::Rectangle<float> areaItem (int pos) const;   // em coordenadas da faixa já rolada
    int itemEm (juce::Point<float>) const;              // posição na ordem, n = "+", -1 = nada
    float larguraConteudo() const;

    PedalBoard& board;
    CadeiaPedais& cadeia;
    std::unique_ptr<PedalTile> grande;
    juce::TextButton antBtn { juce::String::fromUTF8 ("\xe2\x97\x80") }, proxBtn { juce::String::fromUTF8 ("\xe2\x96\xb6") };
    std::vector<int> ordem;
    std::vector<bool> ligados;
    int sel = -1;
    juce::Rectangle<int> areaFaixa, areaPalco, areaDica, areaPainel;
    bool comPainel = false;
    juce::Image imgFaixa, imgPalco;
    bool faixaSuja = true;
    float rolagem = 0.0f, rolagemInicio = 0.0f, larguraItem = 80.0f;
    bool rolando = false, tocouFaixa = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModoFoco)
};

//==============================================================================
// Presets em cartões: abas por instrumento, miniaturas dos pedais de cada preset, atualizar/apagar os seus.
class TelaPresets : public juce::Component
{
public:
    TelaPresets (Presets& p, PedalBoard& b);

    std::function<void (int)> onEscolher;       // índice em presets.lista()
    std::function<void (int)> onAtualizar, onApagar, onExportar;
    std::function<void()> onSalvarAtual, onFechar, onImportar, onMapearMidi;
    juce::BorderSize<int> margens;

    void abrir();                               // recarrega e mostra a aba do preset atual
    void abrirRepertorio();                     // abre direto na aba Repertório
    void mostrarAba (int a);                    // 0 guitarra .. 4 repertório
    // Manual: área local de "aba<N>", "abas", "cartao0", "salvar", "fechar", "importar", "adicionarRep" ou "pedalMidi".
    juce::Rectangle<int> areaGuia (const juce::String& id) const;
    void recarregar();                          // lista mudou (salvou/apagou)

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Cartao { int i; juce::Rectangle<int> area, btnAtualizar, btnApagar, btnEnviar; std::vector<std::pair<int, bool>> pedais; };
    void montarCartoes();
    const juce::Image& mini (int idxPedal, bool ligado);
    // aba Repertório: lista ordenada dos presets do show
    struct LinhaRep { int pos = 0, i = -1; juce::Rectangle<int> area, btnSobe, btnDesce, btnTirar; };
    void montarRepertorio();
    void paintRepertorio (juce::Graphics&);
    void menuAdicionarRepertorio();
    std::vector<LinhaRep> linhasRep;

    Presets& presets;
    PedalBoard& board;
    int aba = 0;   // 0 guitarra, 1 baixo, 2 violão, 3 meus, 4 repertório
    static constexpr int kAbaRepertorio = 4;
    std::vector<Cartao> cartoes;
    std::vector<juce::Rectangle<int>> areasAba;
    juce::Rectangle<int> areaTitulo, areaLista, areaListaCheia, areaDicaRep;
    juce::TextButton fecharBtn { "Fechar" }, salvarBtn { "Salvar atual" }, importarBtn { "Importar preset" },
                     addRepBtn { "Adicionar preset" }, mapearRepBtn { "Pedal MIDI..." };
    std::map<int, juce::Image> minis;
    float rolagem = 0.0f, rolagemInicio = 0.0f, alturaConteudo = 0.0f;
    bool rolando = false;
    int apertado = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TelaPresets)
};
//==============================================================================
// Barra da faixa de fundo (música para tocar junto): play/pausa, repetir, posição e volume.
class BarraFaixa : public juce::Component, private juce::Timer
{
public:
    explicit BarraFaixa (FaixaFundo& f);
    std::function<void()> onEscolher;   // abrir o seletor de arquivos
    void setCarregando (bool c) { carregando = c; marcaA = -1.0; atualizar(); }
    void atualizar();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    struct Icone : public juce::Button
    {
        enum Tipo { Play, Repetir } tipo;
        bool pausa = false;
        Icone (Tipo t) : juce::Button ({}), tipo (t) {}
        void paintButton (juce::Graphics&, bool sobre, bool apertado) override;
    };
    void timerCallback() override;
    void buscar (float x);

    FaixaFundo& faixa;
    Icone playBtn { Icone::Play }, repetirBtn { Icone::Repetir };
    juce::TextButton escolherBtn { utf8 ("Escolher música") }, velBtn { "100%" }, abBtn { utf8 ("A–B") };
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Rectangle<int> areaTexto, areaBarra, areaVol;
    bool carregando = false;
    double ultimaPos = -1.0, marcaA = -1.0;   // marcaA: ponto A marcado, esperando o B
    void atualizarAB();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarraFaixa)
};
//==============================================================================
// "Como ligar": jeitos de conectar o instrumento ao celular, com desenhos, e dicas de latência/microfonia.
class TelaComoLigar : public juce::Component
{
public:
    TelaComoLigar();
    std::function<void()> onFechar;
    juce::BorderSize<int> margens;
    void paint (juce::Graphics&) override;
    void resized() override;

    enum class Peca { Guitarra, Interface, Adaptador, Celular, Fone, Ampli, Computador };
    struct Cartao { juce::String titulo, texto; std::vector<Peca> pecas; std::vector<juce::String> cabos; };

private:
    struct Conteudo : public juce::Component
    {
        std::vector<Cartao> cartoes;
        int medir (int largura);
        void paint (juce::Graphics&) override;
    };
    Conteudo conteudo;
    juce::Viewport vista;
    juce::TextButton fecharBtn { "Fechar" };
    juce::Rectangle<int> areaTitulo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TelaComoLigar)
};
//==============================================================================
// Biblioteca de IRs: lista os IRs guardados no app; tocar num deles passa a usá-lo no pedal Caixa.
class TelaIRs : public juce::Component
{
public:
    explicit TelaIRs (AudioEngine& e);
    std::function<void()> onFechar, onImportar, onMudou;
    std::function<void (const juce::String&)> onApagar;
    juce::BorderSize<int> margens;

    void recarregar();                 // relê a pasta da biblioteca
    void setImportando (bool i) { importando = i; importarBtn.setEnabled (! i); importarBtn.setButtonText (i ? juce::String::fromUTF8 ("Importando...") : juce::String::fromUTF8 ("Importar IRs")); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Linha { juce::String nome, info; bool modelo = false; juce::Rectangle<int> area, btnApagar; };
    void montar();
    AudioEngine& engine;
    std::vector<BibliotecaIR::Info> infos;
    std::vector<Linha> linhas;
    juce::TextButton fecharBtn { "Fechar" }, importarBtn { juce::String::fromUTF8 ("Importar IRs") };
    juce::Rectangle<int> areaTitulo, areaLista;
    float rolagem = 0.0f, rolagemInicio = 0.0f, alturaConteudo = 0.0f;
    bool rolando = false, importando = false;
    int apertado = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TelaIRs)
};
//==============================================================================
// Texto de um mapeamento ("Delay · liga/desliga") e o estado atual dele ("LIGADO", "45%") para avisos na tela.
juce::String descreverMapeamento (const Mapeamento& m, AudioEngine& e, const Presets& p);
juce::String estadoMapeamento (const Mapeamento& m, AudioEngine& e);

// Mapeamento MIDI: liga botões e knobs de controladores/pedaleiras MIDI às ações do app
// (trocar preset, ligar/desligar pedal, knobs, volumes, MUDO, afinador, looper, faixa).
class TelaMapa : public juce::Component
{
public:
    TelaMapa (AudioEngine& e, Presets& p);
    std::function<void()> onFechar, onMudou;   // onMudou: o mapa mudou (salvar)
    juce::BorderSize<int> margens;

    void abrir();                              // relê o mapa do motor e os controladores conectados
    void menuAdicionar();                      // menu com tudo que dá para mapear
    void menuDoPedal (int idxPedal);           // só o liga/desliga e os knobs de um pedal
    void capturou (int gatilho);               // o controlador respondeu enquanto aprendia
    bool aprendendo() const { return esperando; }
    void cancelarAprender();
    void atualizarDispositivos();
    juce::String descrever (const Mapeamento& m) const;
    // Manual: área local de "adicionar", "bluetooth", "fechar", "dica" ou "lista".
    juce::Rectangle<int> areaGuia (const juce::String& id) const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Linha { int i; juce::Rectangle<int> area, btnModo, btnApagar; };
    void montar();
    void aprender (const Mapeamento& m);
    void opcoesDoPedal (juce::PopupMenu& menu, int idxPedal, std::vector<Mapeamento>& opcoes);
    void mostrarMenu (juce::PopupMenu& menu, std::vector<Mapeamento> opcoes);
    void salvarNoMotor();

    AudioEngine& engine;
    Presets& presets;
    std::vector<Mapeamento> mapa;
    std::vector<Linha> linhas;
    Mapeamento pendente;
    bool esperando = false;
    juce::String textoDispositivos;
    juce::TextButton fecharBtn { "Fechar" }, adicionarBtn { "Adicionar" }, cancelarBtn { "Cancelar" },
                     bluetoothBtn { "Bluetooth..." };
    juce::Rectangle<int> areaTitulo, areaDica, areaAprender, areaLista;
    float rolagem = 0.0f, rolagemInicio = 0.0f, alturaConteudo = 0.0f;
    bool rolando = false;
    int apertado = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TelaMapa)
};
} // namespace ped