#pragma once
// Afinador em tela cheia: nota grande em português, ponteiro de cents e referência do Lá ajustável.
#include "PedalLookAndFeel.h"
#include "../dsp/Tuner.h"

namespace ped
{
class TunerView : public juce::Component
{
public:
    TunerView();

    std::function<void()> onFechar;

    void setMargens (juce::BorderSize<int> m) { margens = m; resized(); }
    void analisar (Tuner& t);   // chamado pelo timer da UI (~20 Hz)

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override {}   // não deixa toques passarem para trás

private:
    void desenharNota (juce::Graphics&, juce::Rectangle<float> area, juce::Colour cor);
    void desenharMostrador (juce::Graphics&, juce::Rectangle<float> area, juce::Colour cor);

    juce::TextButton fecharBtn { "Fechar" }, menosBtn { "-" }, maisBtn { "+" };
    juce::BorderSize<int> margens;
    juce::Rectangle<int> areaTitulo, areaNota, areaMostrador, areaInfo, areaRef;

    Tuner::Leitura leitura;
    int validoPor = 0;
    float centsSuave = 0.0f;
    float referenciaLa = 440.0f;
};
} // namespace ped
