#include "PedalLookAndFeel.h"

namespace ped
{
juce::Colour corCategoria (Category c)
{
    // tons próprios, sem cores-assinatura de fabricantes
    switch (c)
    {
        case Category::Dinamica:  return juce::Colour (0xff3d7fd6); // azul
        case Category::Drive:     return juce::Colour (0xffe07a2e); // laranja
        case Category::Filtro:    return juce::Colour (0xff8f96a3); // grafite/prata
        case Category::Modulacao: return juce::Colour (0xff8a5ad6); // roxo
        case Category::Tempo:     return juce::Colour (0xff23a58c); // verde-azulado
        case Category::Amp:       return juce::Colour (0xffc04a34); // tijolo
        case Category::Pitch:     return juce::Colour (0xffd6b23a); // mostarda
        case Category::Controle:  return juce::Colour (0xff4b525e); // pedal de expressão: preto fosco
    }
    return juce::Colours::grey;
}

juce::String nomeCategoria (Category c)
{
    switch (c)
    {
        case Category::Dinamica:  return utf8 ("Dinâmica");
        case Category::Drive:     return utf8 ("Drive");
        case Category::Filtro:    return utf8 ("Filtro e EQ");
        case Category::Controle:  return utf8 ("Controle");
        case Category::Modulacao: return utf8 ("Modulação");
        case Category::Tempo:     return utf8 ("Tempo");
        case Category::Amp:       return utf8 ("Amp");
        case Category::Pitch:     return utf8 ("Pitch");
    }
    return {};
}

juce::String formatarValor (float v, const ParamInfo& info)
{
    const float span = info.max - info.min;
    const int casas = span > 50.0f ? 0 : (span >= 10.0f ? 1 : 2);
    const juce::String unidade = utf8 (info.unidade);
    const bool bipolar = info.min < 0.0f && info.max > 0.0f;

    juce::String s = juce::String (v, casas).replaceCharacter ('.', ',');
    if (casas == 0) s = juce::String (juce::roundToInt (v));
    if (bipolar && v > 0.0f && s != "0" && ! s.startsWith ("0,0")) s = "+" + s;

    if (unidade == "Hz" && v >= 1000.0f)   // "6,5 kHz" / "20 kHz" (cabe melhor embaixo do knob)
    {
        const float k = v / 1000.0f;
        return (k >= 10.0f ? juce::String (juce::roundToInt (k)) : juce::String (k, 1).replaceCharacter ('.', ',')) + " kHz";
    }
    if (unidade.isEmpty()) return s;
    if (unidade.startsWithChar (':') || unidade == "%") return s + unidade;
    return s + " " + unidade;
}

void desenharAcidente (juce::Graphics& g, juce::Rectangle<float> r, bool bemol, juce::Colour cor)
{
    g.setColour (cor);
    const float w = r.getWidth(), h = r.getHeight();
    if (bemol)
    {
        // haste + barriga
        const float x = r.getX() + w * 0.25f, t = juce::jmax (1.5f, w * 0.14f);
        g.fillRect (juce::Rectangle<float> (x, r.getY(), t, h));
        juce::Path p;
        p.startNewSubPath (x + t * 0.5f, r.getY() + h * 0.62f);
        p.cubicTo (x + w * 0.55f, r.getY() + h * 0.45f, x + w * 0.85f, r.getY() + h * 0.62f, x + t * 0.5f, r.getBottom() - t * 0.3f);
        g.strokePath (p, juce::PathStrokeType (t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        const float t = juce::jmax (1.5f, w * 0.10f), tb = juce::jmax (2.0f, h * 0.10f);
        g.fillRect (juce::Rectangle<float> (r.getX() + w * 0.30f, r.getY() + h * 0.08f, t, h * 0.88f));
        g.fillRect (juce::Rectangle<float> (r.getX() + w * 0.62f, r.getY(), t, h * 0.88f));
        for (float yy : { 0.36f, 0.66f })
        {
            juce::Path p;
            p.startNewSubPath (r.getX() + w * 0.08f, r.getY() + h * (yy + 0.06f));
            p.lineTo (r.getRight() - w * 0.08f, r.getY() + h * (yy - 0.06f));
            g.strokePath (p, juce::PathStrokeType (tb));
        }
    }
}

void desenharParafuso (juce::Graphics& g, juce::Point<float> c, float raio)
{
    auto r = juce::Rectangle<float> (raio * 2.0f, raio * 2.0f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9ccd3), r.getTopLeft(), juce::Colour (0xff50545c), r.getBottomRight(), false));
    g.fillEllipse (r);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    juce::Path fenda;
    fenda.addRectangle (-raio * 0.75f, -raio * 0.12f, raio * 1.5f, raio * 0.24f);
    g.fillPath (fenda, juce::AffineTransform::rotation (0.6f).translated (c));
}

//==============================================================================
PedalLookAndFeel::PedalLookAndFeel()
{
    using namespace Paleta;
    auto& cs = getCurrentColourScheme();
    cs.setUIColour (ColourScheme::windowBackground, fundo);
    cs.setUIColour (ColourScheme::widgetBackground, painel2);
    cs.setUIColour (ColourScheme::menuBackground, painel);
    cs.setUIColour (ColourScheme::outline, borda);
    cs.setUIColour (ColourScheme::defaultText, texto);
    cs.setUIColour (ColourScheme::defaultFill, acento);
    cs.setUIColour (ColourScheme::highlightedText, juce::Colours::black);
    cs.setUIColour (ColourScheme::highlightedFill, acento);
    cs.setUIColour (ColourScheme::menuText, texto);
    setColourScheme (cs);

    setColour (juce::ResizableWindow::backgroundColourId, fundo);
    setColour (juce::DocumentWindow::backgroundColourId, fundo);
    setColour (juce::TextButton::buttonColourId, painel2);
    setColour (juce::TextButton::buttonOnColourId, acento.darker (0.2f));
    setColour (juce::TextButton::textColourOffId, texto);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ComboBox::backgroundColourId, painel2);
    setColour (juce::ComboBox::textColourId, texto);
    setColour (juce::ComboBox::outlineColourId, borda);
    setColour (juce::ComboBox::arrowColourId, acento);
    setColour (juce::PopupMenu::backgroundColourId, painel);
    setColour (juce::PopupMenu::textColourId, texto);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, acento.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, texto);
    setColour (juce::Label::textColourId, texto);
    setColour (juce::Slider::textBoxTextColourId, texto);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, acento);
    setColour (juce::Slider::trackColourId, acento);
    setColour (juce::AlertWindow::backgroundColourId, painel);
    setColour (juce::AlertWindow::textColourId, texto);
    setColour (juce::AlertWindow::outlineColourId, borda);
    setColour (juce::TextEditor::backgroundColourId, fundo);
    setColour (juce::TextEditor::textColourId, texto);
    setColour (juce::TextEditor::outlineColourId, borda);
    setColour (juce::TextEditor::focusedOutlineColourId, acento);
    setColour (juce::ScrollBar::thumbColourId, borda.brighter (0.3f));
    setColour (juce::ListBox::backgroundColourId, fundo);
    setColour (juce::ListBox::textColourId, texto);
    setColour (juce::ToggleButton::textColourId, texto);
    setColour (juce::ToggleButton::tickColourId, acento);
}

//==============================================================================
void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float raio = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float trilho = juce::jmax (3.0f, raio * 0.10f);
    const float raioArco = raio - trilho * 0.5f;
    const float angulo = startAngle + pos * (endAngle - startAngle);
    const auto corValor = s.findColour (juce::Slider::rotarySliderFillColourId);

    // arco de fundo
    juce::Path fundoArco;
    fundoArco.addCentredArc (c.x, c.y, raioArco, raioArco, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2a2e37));
    g.strokePath (fundoArco, juce::PathStrokeType (trilho, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // arco de valor (parâmetros bipolares partem do zero)
    float inicio = startAngle;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        inicio = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);
    if (std::abs (angulo - inicio) > 0.01f)
    {
        juce::Path arco;
        arco.addCentredArc (c.x, c.y, raioArco, raioArco, 0.0f, juce::jmin (inicio, angulo), juce::jmax (inicio, angulo), true);
        g.setColour (corValor);
        g.strokePath (arco, juce::PathStrokeType (trilho, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // saia serrilhada
    const float rk = raioArco - trilho - juce::jmax (2.0f, raio * 0.06f);
    if (rk < 4.0f) return;
    auto saia = juce::Rectangle<float> (rk * 2.0f, rk * 2.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (saia.translated (0.0f, rk * 0.08f).expanded (rk * 0.04f));
    g.setColour (juce::Colour (0xff17191e));
    g.fillEllipse (saia);
    g.setColour (juce::Colour (0xff353a45));
    for (int i = 0; i < 28; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 28.0f;
        const auto p1 = c.getPointOnCircumference (rk * 0.84f, a);
        const auto p2 = c.getPointOnCircumference (rk * 0.98f, a);
        g.drawLine ({ p1, p2 }, juce::jmax (1.0f, rk * 0.05f));
    }

    // tampa com gradiente
    const float rc = rk * 0.78f;
    auto tampa = juce::Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a606c), tampa.getX(), tampa.getY(),
                                             juce::Colour (0xff1e2127), tampa.getRight(), tampa.getBottom(), false));
    g.fillEllipse (tampa);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (tampa.reduced (1.0f), 1.2f);

    // marcador
    juce::Path ponteiro;
    const float esp = juce::jmax (2.5f, rk * 0.11f);
    ponteiro.addRoundedRectangle (-esp * 0.5f, -rk * 0.96f, esp, rk * 0.62f, esp * 0.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (ponteiro, juce::AffineTransform::rotation (angulo).translated (c));
}

void PedalLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                         juce::Slider::SliderStyle estilo, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto corValor = s.findColour (juce::Slider::rotarySliderFillColourId);

    if (estilo == juce::Slider::LinearHorizontal)
    {
        // trilho = medidor de nível segmentado
        auto trilho = area.withSizeKeepingCentre (area.getWidth(), juce::jmin (18.0f, area.getHeight() * 0.5f));
        g.setColour (juce::Colour (0xff0b0c0f));
        g.fillRoundedRectangle (trilho, 5.0f);
        g.setColour (Paleta::borda);
        g.drawRoundedRectangle (trilho, 5.0f, 1.0f);

        const float nivel = (float) (double) s.getProperties().getWithDefault ("nivel", 0.0);
        const float db = juce::jlimit (-60.0f, 0.0f, juce::Decibels::gainToDecibels (nivel, -100.0f));
        const float frac = (db + 60.0f) / 60.0f;
        auto seg = trilho.reduced (3.0f, 4.0f);
        const int n = juce::jmax (8, (int) (seg.getWidth() / 7.0f));
        const float sw = seg.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float rel = (float) i / (float) n;          // 0..1 na escala -60..0 dB
            const float dbSeg = -60.0f + rel * 60.0f;
            const auto cor = dbSeg > -3.0f ? Paleta::perigo : dbSeg > -12.0f ? Paleta::alerta : Paleta::ok;
            g.setColour (rel < frac ? cor : cor.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float> (seg.getX() + (float) i * sw, seg.getY(), sw - 2.0f, seg.getHeight()));
        }

        // cursor do ganho
        auto cursor = juce::Rectangle<float> (16.0f, juce::jmin (area.getHeight() - 4.0f, 36.0f)).withCentre ({ pos, area.getCentreY() });
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cursor.translated (0.0f, 2.0f), 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6e8ec), cursor.getX(), cursor.getY(),
                                                 juce::Colour (0xff8d929c), cursor.getX(), cursor.getBottom(), false));
        g.fillRoundedRectangle (cursor, 4.0f);
        g.setColour (juce::Colour (0xff2a2d33));
        g.fillRect (cursor.withSizeKeepingCentre (2.0f, cursor.getHeight() * 0.6f));
        return;
    }

    if (estilo == juce::Slider::LinearVertical)
    {
        // fader de EQ
        auto fenda = area.withSizeKeepingCentre (8.0f, area.getHeight());
        g.setColour (juce::Colour (0xff0b0c0f));
        g.fillRoundedRectangle (fenda, 4.0f);

        // marcas
        g.setColour (Paleta::textoSec.withAlpha (0.35f));
        for (int i = 0; i <= 6; ++i)
        {
            const float yy = area.getY() + area.getHeight() * (float) i / 6.0f;
            const float meia = (i == 3) ? area.getWidth() * 0.32f : area.getWidth() * 0.18f;
            g.fillRect (juce::Rectangle<float> (area.getCentreX() - meia, yy - 0.5f, meia * 2.0f, 1.0f));
        }

        const float zero = (s.getMinimum() < 0.0 && s.getMaximum() > 0.0) ? s.getPositionOfValue (0.0) : area.getBottom();
        g.setColour (corValor);
        g.fillRoundedRectangle (juce::Rectangle<float> (fenda.getX(), juce::jmin (zero, pos), fenda.getWidth(), std::abs (zero - pos)), 3.0f);

        auto cursor = juce::Rectangle<float> (juce::jmin (area.getWidth() * 0.8f, 46.0f), 24.0f).withCentre ({ area.getCentreX(), pos });
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cursor.translated (0.0f, 2.0f), 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4c515c), cursor.getX(), cursor.getY(),
                                                 juce::Colour (0xff1d2026), cursor.getX(), cursor.getBottom(), false));
        g.fillRoundedRectangle (cursor, 4.0f);
        g.setColour (corValor.brighter (0.3f));
        g.fillRect (cursor.withSizeKeepingCentre (cursor.getWidth() - 8.0f, 3.0f));
        return;
    }

    LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0.0f, 0.0f, estilo, s);
}

juce::Label* PedalLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (17.0f, juce::Font::bold));
    l->setColour (juce::Label::textColourId, Paleta::texto);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setMinimumHorizontalScale (0.6f);
    return l;
}

//==============================================================================
void PedalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                                             bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const float canto = juce::jmin (10.0f, r.getHeight() * 0.25f);
    auto base = bg;
    if (down) base = base.brighter (0.18f);
    else if (highlighted) base = base.brighter (0.06f);

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), canto);
    g.setGradientFill (juce::ColourGradient (base.brighter (0.10f), 0.0f, r.getY(), base.darker (0.18f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, canto);
    g.setColour (b.getToggleState() ? base.brighter (0.45f) : Paleta::borda);
    g.drawRoundedRectangle (r, canto, 1.2f);
}

juce::Font PedalLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::FontOptions (juce::jlimit (13.0f, 19.0f, (float) h * 0.40f), juce::Font::bold);
}

void PedalLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                  .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 2), juce::Justification::centred, 2, 0.75f);
}

//==============================================================================
void PedalLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& cb)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.5f);
    const float canto = juce::jmin (10.0f, r.getHeight() * 0.25f);
    const auto base = cb.findColour (juce::ComboBox::backgroundColourId);
    g.setGradientFill (juce::ColourGradient (base.brighter (0.08f), 0.0f, r.getY(), base.darker (0.15f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, canto);
    g.setColour (cb.hasKeyboardFocus (true) ? Paleta::acento : cb.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, canto, 1.2f);

    // seta
    const float s = juce::jmin (12.0f, (float) h * 0.28f);
    const juce::Point<float> c (r.getRight() - 20.0f, r.getCentreY());
    juce::Path seta;
    seta.addTriangle (c.x - s * 0.6f, c.y - s * 0.3f, c.x + s * 0.6f, c.y - s * 0.3f, c.x, c.y + s * 0.4f);
    g.setColour (cb.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (seta);
}

juce::Font PedalLookAndFeel::getComboBoxFont (juce::ComboBox& cb)
{
    return juce::FontOptions (juce::jlimit (14.0f, 19.0f, (float) cb.getHeight() * 0.42f), juce::Font::bold);
}

void PedalLookAndFeel::positionComboBoxText (juce::ComboBox& cb, juce::Label& l)
{
    l.setBounds (10, 1, cb.getWidth() - 44, cb.getHeight() - 2);
    l.setFont (getComboBoxFont (cb));
}

//==============================================================================
juce::Font PedalLookAndFeel::getPopupMenuFont() { return juce::FontOptions (19.0f); }

void PedalLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int alturaPadrao, int& w, int& h)
{
    if (isSeparator) { w = 50; h = 12; return; }
    h = alturaPadrao > 0 ? alturaPadrao : 52; // alvo de toque confortável (menus longos pedem menos)
    w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), text)) + 64;
}

void PedalLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Paleta::painel);
    g.setColour (Paleta::borda);
    g.drawRect (0, 0, w, h, 1);
}

void PedalLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                                          bool isActive, bool isHighlighted, bool isTicked, bool,
                                          const juce::String& text, const juce::String&, const juce::Drawable*,
                                          const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (Paleta::borda);
        g.fillRect (area.withSizeKeepingCentre (area.getWidth() - 20, 1));
        return;
    }
    auto r = area.reduced (4, 2);
    if (isHighlighted && isActive)
    {
        g.setColour (Paleta::acento.withAlpha (0.22f));
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
    }
    if (isTicked)
    {
        g.setColour (Paleta::acento);
        g.fillRoundedRectangle (r.removeFromLeft (6).toFloat().reduced (0.0f, 8.0f), 3.0f);
    }
    else r.removeFromLeft (6);
    g.setColour (textColour != nullptr ? *textColour : (isActive ? Paleta::texto : Paleta::textoSec));
    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, r.reduced (12, 0), juce::Justification::centredLeft, 1);
}
} // namespace ped
