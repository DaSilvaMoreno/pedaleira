#pragma once
// Tela de parâmetros do pedal selecionado: gabinete na cor da categoria, chave liga/desliga,
// seletores (modelos/modos) e grade de knobs grandes.
#include "PedalLookAndFeel.h"

namespace ped
{
class Cabinet;

// Seletor segmentado (substitui o ComboBox para parâmetros de escolha: mais fácil de tocar no palco).
class Seletor : public juce::Component
{
public:
    Seletor (Effect& e, int param, juce::Colour cor);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    int opcaoEm (float x) const;
    Effect& fx;
    const int k;
    const juce::Colour cor;
    juce::StringArray opcoes;
};

// Knob (ou fader vertical, no EQ) com nome em cima e valor com unidade embaixo.
class ControleParam : public juce::Component
{
public:
    ControleParam (Effect& e, int param, juce::Colour cor, bool fader);
    void paint (juce::Graphics&) override;
    void resized() override;
    void sincronizar();   // relê o valor do efeito (preset trocado por fora)
    bool eFader() const { return fader; }
private:
    Effect& fx;
    const int k;
    const bool fader;
    juce::Slider slider;
};

class PainelPedal : public juce::Component
{
public:
    PainelPedal (Effect& e, std::function<void()> carregarIR);

    void paint (juce::Graphics&) override;
    void resized() override;
    void atualizarEstado();   // timer da UI: LED/chave e nome do IR

    Effect& efeito() { return fx; }

    // Quando definido, mostra o botão "Pedaleira" (volta para a case).
    void setOnFechar (std::function<void()> f);
    void mostrarFechar (bool);
    // Botão "MIDI": mapear o liga/desliga e os knobs deste pedal num controlador.
    void setOnMidi (std::function<void()> f);
    // Manual: área local de "chave", "midi", "voltar", "knob0", "knobs" ou "ir".
    juce::Rectangle<int> areaGuia (const juce::String& id) const;

private:
    void atualizarChave();
    void tap();
    juce::OwnedArray<juce::TextButton> acoes;
    juce::String legendaAcoes;
    juce::Rectangle<int> areaLegAcoes;
    std::vector<double> taps;
    int paramTempo = -1, ultimoEstadoLooper = -1;
    juce::String textoIR() const;

    Effect& fx;
    Cabinet* cab = nullptr;
    const juce::Colour cor;

    juce::TextButton chaveBtn, fecharBtn { "Voltar" }, midiBtn { "MIDI" };
    std::function<void()> onFechar, onMidi;
    juce::OwnedArray<Seletor> seletores;
    juce::StringArray nomesSeletores;
    juce::OwnedArray<ControleParam> controles;
    juce::TextButton irBtn { juce::String::fromUTF8 ("Escolher IR...") }, modeloBtn { "Usar modelo" };

    juce::Rectangle<int> areaCabecalho, areaFace;
    bool cabecalhoLateral = false;   // paisagem baixa: nome/LED/chave numa coluna à esquerda
    std::vector<juce::Rectangle<int>> legendas;   // títulos sobre os seletores / linha do IR
    bool ultimoLigado = false;
    juce::String ultimoIR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PainelPedal)
};
} // namespace ped
