#pragma once
// Manual do app: lista de capítulos (TelaManual) e o passo a passo guiado (GuiaManual), que escurece a tela,
// destaca o botão/área de cada passo, explica num balão e faz o exemplo na tela de verdade
// (abre a tela, liga o pedal, gira o knob...). No fim, a tela principal desfaz tudo que o manual mexeu.
#include "PedalLookAndFeel.h"

namespace ped
{
struct PassoManual
{
    juce::String titulo, texto;
    std::function<void()> acao;                    // o exemplo: roda ao chegar no passo
    std::function<void()> aoSair;                  // desfaz o exemplo ao sair do passo
    std::function<juce::Rectangle<int>()> alvo;    // área destacada (coordenadas do dono); vazia = sem destaque
    std::function<void (float)> animacao;          // opcional: chamada ~30x/s com t de 0 a 1 (repete)
    float duracao = 2.4f;                          // segundos de cada volta da animação
};

struct CapituloManual
{
    juce::String nome, resumo;
    std::vector<PassoManual> passos;
};

//==============================================================================
class GuiaManual : public juce::Component, private juce::Timer
{
public:
    GuiaManual();
    std::function<void()> onSair;   // terminou ou tocou em "Sair"

    void iniciar (const juce::String& capitulo, std::vector<PassoManual> passos);
    void sair();
    bool ativo() const { return isVisible(); }

    void paint (juce::Graphics&) override;
    void resized() override { posicionar(); }
    void mouseDown (const juce::MouseEvent&) override {}   // bloqueia toques no app durante o passo a passo

private:
    void timerCallback() override;
    void irPara (int i);
    void posicionar();
    juce::Rectangle<int> alvoAtual() const;

    juce::String nomeCapitulo;
    std::vector<PassoManual> passos;
    int atual = -1;
    double inicioPasso = 0.0;
    float pulso = 0.0f;
    juce::Rectangle<int> alvo, balao, areaTexto;
    juce::TextLayout layout;
    juce::TextButton sairBtn { "Sair" }, antBtn, proxBtn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuiaManual)
};

//==============================================================================
// Índice do manual: cartões com o resumo e os passos de cada capítulo, e o botão "Ver na tela".
class TelaManual : public juce::Component
{
public:
    TelaManual();
    std::function<void (int)> onVerNaTela;   // índice do capítulo
    std::function<void()> onFechar;
    juce::BorderSize<int> margens;

    void setCapitulos (const std::vector<CapituloManual>& c) { capitulos = c; resized(); repaint(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Cartao { juce::Rectangle<int> area, botao; bool lado = false; };
    std::vector<CapituloManual> capitulos;
    std::vector<Cartao> cartoes;
    juce::Rectangle<int> areaTitulo, areaLista;
    juce::TextButton fecharBtn { "Fechar" };
    float rolagem = 0.0f, rolagemInicio = 0.0f, alturaConteudo = 0.0f;
    bool rolando = false;
    int apertado = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TelaManual)
};
} // namespace ped
