#pragma once
// Visual da pedaleira: paleta, cores por categoria e o LookAndFeel (knobs, botões, combos, sliders).
// Tudo desenhado em código (vetorial), sem imagens.
#include <JuceHeader.h>
#include "../dsp/Effect.h"

namespace ped
{
inline juce::String utf8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

// Textos escritos para o celular: no computador trocam "celular" e "toque" pelos termos certos.
inline juce::String textoApp (const char* s)
{
    auto t = utf8 (s);
   #if JUCE_WINDOWS || JUCE_MAC || JUCE_LINUX
    // as frases inteiras vêm antes das palavras soltas
    static const char* const trocas[][2] = {
        { " No Android, o botão voltar do celular faz o mesmo.", " A tecla Esc faz o mesmo." },
        { "(ou no botão voltar do celular)", "(ou aperte Esc)" },
        { " (com adaptador OTG no celular)", "" }, { " (com adaptador OTG)", "" }, { " (adaptador OTG)", "" },
        { "do celular", "do computador" }, { "no celular", "no computador" },
        { "Arraste o dedo", "Arraste o mouse" }, { "com o dedo", "com o mouse" },
        { "Segurar o dedo no pedal", "Clicar com o botão direito no pedal" }, { "Segurando o dedo no pedal", "Clicando com o botão direito no pedal" },
        { "Toque duas vezes", "Clique duas vezes" }, { "Toque de novo", "Clique de novo" }, { "toque de novo", "clique de novo" },
        { "Toque mais uma vez", "Clique mais uma vez" }, { "Toque para", "Clique para" },
        { "Toque aqui", "Clique aqui" }, { "toque aqui", "clique aqui" }, { "toque nele", "clique nele" },
        { "Toque em ", "Clique em " }, { "toque em ", "clique em " }, { "Toque no ", "Clique no " },
        { "Toque num", "Clique num" }, { "toque na chave", "clique na chave" } };
    for (auto& p : trocas) t = t.replace (utf8 (p[0]), utf8 (p[1]));
   #endif
    return t;
}

namespace Paleta
{
    const juce::Colour fundo      { 0xff111318 };  // fundo geral (quase preto azulado)
    const juce::Colour painel     { 0xff1b1e25 };  // barras e cartões
    const juce::Colour painel2    { 0xff252932 };  // botões / campos
    const juce::Colour borda      { 0xff3a3f4b };
    const juce::Colour texto      { 0xffeef0f4 };
    const juce::Colour textoSec   { 0xff9ba2b0 };
    const juce::Colour acento     { 0xffffb347 };  // âmbar: seleção, foco
    const juce::Colour perigo     { 0xffe5483e };  // mudo, clip
    const juce::Colour ok         { 0xff4cd07d };  // afinado, som ligado
    const juce::Colour alerta     { 0xfff2c94c };
    const juce::Colour ledLigado  { 0xffff4a3d };
    const juce::Colour ledApagado { 0xff3a1512 };
}

juce::Colour corCategoria (Category c);
juce::String nomeCategoria (Category c);

// Formata valor + unidade no estilo brasileiro (vírgula decimal): "3,5 dB", "380 ms", "4,0:1".
juce::String formatarValor (float v, const ParamInfo& info);

// Desenha um sustenido/bemol vetorial (evita depender de glifos ♯/♭ na fonte do sistema).
void desenharAcidente (juce::Graphics& g, juce::Rectangle<float> r, bool bemol, juce::Colour cor);

// Parafuso decorativo de gabinete
void desenharParafuso (juce::Graphics& g, juce::Point<float> c, float raio);

class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();

    // Knob de pedal: saia serrilhada, tampa com gradiente, marcador branco e arco de valor.
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    // Horizontal: trilho que também é medidor (propriedade "nivel" do slider, ganho linear).
    // Vertical: fader de EQ com linha de zero.
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 12; }
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& bg,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    juce::Font getPopupMenuFont() override;
    void getIdealPopupMenuItemSize (const juce::String&, bool isSeparator, int standardHeight, int& w, int& h) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColour) override;

    juce::Font getAlertWindowTitleFont() override   { return juce::FontOptions (22.0f, juce::Font::bold); }
    juce::Font getAlertWindowMessageFont() override { return juce::FontOptions (18.0f); }
    juce::Font getAlertWindowFont() override        { return juce::FontOptions (17.0f); }
    int getAlertWindowButtonHeight() override       { return 48; }

    int getDefaultScrollbarWidth() override { return 14; }
};
} // namespace ped
