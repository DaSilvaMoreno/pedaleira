#include "TunerView.h"

namespace ped
{
// mesmos nomes do Tuner::nomeNota, separados em letra + acidente para desenhar o acidente em vetor
static const char* const kLetras[12]    = { "Dó", "Dó", "Ré", "Mi", "Mi", "Fá", "Fá", "Sol", "Lá", "Lá", "Si", "Si" };
static const int         kAcidentes[12] = {   0,    1,    0,   -1,    0,    0,    1,    0,    -1,    0,   -1,    0  };

static float anguloCents (float c) { return juce::jmap (juce::jlimit (-50.0f, 50.0f, c), -50.0f, 50.0f, -1.05f, 1.05f); }

TunerView::TunerView()
{
    setOpaque (true);
    fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
    menosBtn.onClick = [this] { referenciaLa = juce::jlimit (430.0f, 450.0f, referenciaLa - 1.0f); repaint(); };
    maisBtn.onClick  = [this] { referenciaLa = juce::jlimit (430.0f, 450.0f, referenciaLa + 1.0f); repaint(); };
    for (auto* b : { &fecharBtn, &menosBtn, &maisBtn }) addAndMakeVisible (b);
}

void TunerView::analisar (Tuner& t)
{
    const auto l = t.analisar (referenciaLa);
    if (l.valida)
    {
        const bool novaNota = validoPor == 0 || l.midi != leitura.midi;
        leitura = l;
        validoPor = 10;  // segura a última nota ~0,5 s quando o som some
        centsSuave = novaNota ? l.cents : centsSuave + (l.cents - centsSuave) * 0.4f;
    }
    else if (validoPor > 0)
    {
        --validoPor;
    }
    repaint();
}

void TunerView::resized()
{
    auto r = margens.subtractedFrom (getLocalBounds()).reduced (14, 10);
    auto topo = r.removeFromTop (54);
    fecharBtn.setBounds (topo.removeFromRight (120).withSizeKeepingCentre (120, 48));
    areaTitulo = topo;

    auto base = r.removeFromBottom (56);
    auto ref = base.withSizeKeepingCentre (juce::jmin (base.getWidth(), 330), 52);
    menosBtn.setBounds (ref.removeFromLeft (60));
    maisBtn.setBounds (ref.removeFromRight (60));
    areaRef = ref;
    r.removeFromBottom (6);

    if (r.getWidth() > r.getHeight() * 13 / 10)
    {
        areaNota = r.removeFromLeft (r.getWidth() * 42 / 100);
        areaInfo = r.removeFromBottom (64);
        areaMostrador = r;
    }
    else
    {
        areaNota = r.removeFromTop (r.getHeight() * 40 / 100);
        areaInfo = r.removeFromBottom (72);
        areaMostrador = r;
    }
}

void TunerView::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);

    // título
    {
        auto t = areaTitulo;
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawText ("Afinador", t.removeFromTop (t.getHeight() * 6 / 10), juce::Justification::bottomLeft);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (utf8 ("Saída muda enquanto o afinador está aberto"), t, juce::Justification::topLeft);
    }

    const bool tem = validoPor > 0;
    const float c = centsSuave;
    const auto cor = ! tem ? Paleta::textoSec
                   : std::abs (c) < 3.0f  ? Paleta::ok
                   : std::abs (c) < 15.0f ? Paleta::alerta
                                          : Paleta::acento;

    desenharNota (g, areaNota.toFloat(), cor);
    desenharMostrador (g, areaMostrador.toFloat(), cor);

    // instruções
    auto info = areaInfo;
    if (tem)
    {
        const auto dica = std::abs (c) < 3.0f ? utf8 ("Afinado!")
                        : c < 0.0f ? utf8 ("Abaixo: aperte a corda")
                                   : utf8 ("Acima: afrouxe a corda");
        g.setColour (cor);
        g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
        g.drawFittedText (dica, info.removeFromTop (info.getHeight() / 2), juce::Justification::centred, 1);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (18.0f));
        const auto txtCents = (c > 0.05f ? "+" : "") + juce::String (c, 1).replaceCharacter ('.', ',');
        g.drawFittedText (txtCents + utf8 (" cents  ·  ") + juce::String (leitura.hz, 1).replaceCharacter ('.', ',') + " Hz",
                          info, juce::Justification::centred, 1);
    }
    else
    {
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
        g.drawFittedText ("Toque uma corda", info, juce::Justification::centred, 1);
    }

    // referência do Lá
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawFittedText (utf8 ("Lá = ") + juce::String ((int) referenciaLa) + " Hz", areaRef, juce::Justification::centred, 1);
}

void TunerView::desenharNota (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour cor)
{
    const float fs = juce::jmax (40.0f, juce::jmin (area.getHeight() * 0.80f, area.getWidth() * 0.40f));
    if (validoPor == 0)
    {
        g.setColour (Paleta::borda);
        g.setFont (juce::FontOptions (fs * 0.6f, juce::Font::bold));
        g.drawText ("--", area, juce::Justification::centred);
        return;
    }

    const int pc = ((leitura.midi % 12) + 12) % 12;
    const int oitava = leitura.midi / 12 - 1;
    const auto nome = utf8 (kLetras[pc]);
    const juce::Font fNome (juce::FontOptions (fs, juce::Font::bold));
    const juce::Font fOit (juce::FontOptions (fs * 0.34f, juce::Font::bold));
    const auto txtOit = juce::String (oitava);

    const float wNome = juce::GlyphArrangement::getStringWidth (fNome, nome);
    const float wAcid = kAcidentes[pc] != 0 ? fs * 0.26f : 0.0f;
    const float wOit = juce::GlyphArrangement::getStringWidth (fOit, txtOit);
    const float gap = fs * 0.05f;
    const float total = wNome + gap + juce::jmax (wAcid, wOit);

    const float x = area.getCentreX() - total * 0.5f;
    const float topo = area.getCentreY() - fs * 0.5f;
    g.setColour (cor);
    g.setFont (fNome);
    g.drawText (nome, juce::Rectangle<float> (x, topo, wNome + 4.0f, fs), juce::Justification::centredLeft, false);

    const float xs = x + wNome + gap;
    if (kAcidentes[pc] != 0)
        desenharAcidente (g, { xs, topo + fs * 0.14f, wAcid, fs * 0.40f }, kAcidentes[pc] < 0, cor);

    g.setColour (cor.withAlpha (0.7f));
    g.setFont (fOit);
    g.drawText (txtOit, juce::Rectangle<float> (xs, topo + fs * 0.56f, wOit + 4.0f, fs * 0.36f), juce::Justification::centredLeft, false);
}

void TunerView::desenharMostrador (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour cor)
{
    if (area.getHeight() < 30.0f) return;
    const float R = juce::jmin (area.getWidth() * 0.46f, area.getHeight() * 0.88f);
    const juce::Point<float> c (area.getCentreX(), area.getBottom() - area.getHeight() * 0.06f);
    const float faixa = juce::jmax (6.0f, R * 0.08f);
    const float rf = R * 0.92f;

    auto arco = [&] (float c0, float c1, juce::Colour col)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, rf, rf, 0.0f, anguloCents (c0), anguloCents (c1), true);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (faixa, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    };
    arco (-50.0f, 50.0f, Paleta::painel2);
    arco (-15.0f, 15.0f, Paleta::alerta.withAlpha (0.55f));
    arco (-3.0f, 3.0f, Paleta::ok);

    // marcas
    for (int k = -50; k <= 50; k += 5)
    {
        const float a = anguloCents ((float) k);
        const bool maior = k % 10 == 0;
        const auto p1 = c.getPointOnCircumference (rf - faixa * 0.5f - (maior ? R * 0.12f : R * 0.06f), a);
        const auto p2 = c.getPointOnCircumference (rf - faixa * 0.5f - 2.0f, a);
        g.setColour (k == 0 ? Paleta::texto : Paleta::textoSec.withAlpha (maior ? 0.9f : 0.5f));
        g.drawLine ({ p1, p2 }, k == 0 ? 3.0f : (maior ? 2.0f : 1.2f));
    }
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (juce::jlimit (12.0f, 16.0f, R * 0.08f)));
    for (int k : { -50, -25, 0, 25, 50 })
    {
        const auto p = c.getPointOnCircumference (R * 0.62f, anguloCents ((float) k));
        const auto txt = (k > 0 ? "+" : "") + juce::String (k);
        g.drawText (txt, juce::Rectangle<float> (48.0f, 20.0f).withCentre (p), juce::Justification::centred);
    }
    // bemol / sustenido nas pontas
    const float s = juce::jmax (14.0f, R * 0.14f);
    desenharAcidente (g, juce::Rectangle<float> (s * 0.6f, s).withCentre (c.getPointOnCircumference (R * 1.04f, -1.25f)), true, Paleta::textoSec);
    desenharAcidente (g, juce::Rectangle<float> (s * 0.6f, s).withCentre (c.getPointOnCircumference (R * 1.04f, 1.25f)), false, Paleta::textoSec);

    // ponteiro
    const bool tem = validoPor > 0;
    const float a = anguloCents (tem ? centsSuave : 0.0f);
    const auto ponta = c.getPointOnCircumference (rf + faixa * 0.3f, a);
    g.setColour (cor.withAlpha (tem ? 1.0f : 0.3f));
    g.drawLine ({ c, ponta }, juce::jmax (3.0f, R * 0.025f));
    const float rh = juce::jmax (8.0f, R * 0.06f);
    g.fillEllipse (juce::Rectangle<float> (rh * 2.0f, rh * 2.0f).withCentre (c));
}
} // namespace ped
