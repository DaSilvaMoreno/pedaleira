#include "PedalTile.h"
#include "PedalVisual.h"
#include "../dsp/Extras2.h"
#include "../dsp/Extras3.h"

namespace ped
{
// Desenha uma imagem gerada na resolução da tela sem reamostragem suave (caminho rápido do renderizador).
void desenharCache (juce::Graphics& g, const juce::Image& img, juce::Rectangle<int> area)
{
    if (img.isNull()) return;
    juce::Graphics::ScopedSaveState s (g);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageTransformed (img, juce::AffineTransform::scale ((float) area.getWidth() / (float) img.getWidth(),
                                                               (float) area.getHeight() / (float) img.getHeight())
                                     .translated ((float) area.getX(), (float) area.getY()));
}

// Rótulo de knob que cabe na largura: tenta o nome inteiro, depois abreviações comuns, depois corta com ponto.
static juce::String rotuloKnob (const juce::String& nome, const juce::Font& f, float largura)
{
    if (nome == "CORTE GRAVE" && juce::GlyphArrangement::getStringWidth (f, nome) > largura * 1.08f) return "C. GRAVE";
    auto cabe = [&] (const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s) <= largura * 1.08f; };
    if (cabe (nome)) return nome;
    static const char* const pares[][2] = {
        { "GANHO", "GAN." }, { "GRAVES", "GRAV." }, { "GRAVE", "GRAV." }, { "MÉDIOS", "MÉD." }, { "MÉDIO", "MÉD." },
        { "AGUDOS", "AGUD." }, { "AGUDO", "AGUD." }, { "PRESENÇA", "PRES." }, { "VOLUME", "VOL." }, { "MISTURA", "MIX" },
        { "REPETIÇÕES", "REPET." }, { "VELOCIDADE", "VELOC." }, { "PROFUNDIDADE", "PROF." }, { "PROFUND.", "PROF." },
        { "MODULAÇÃO", "MOD." }, { "SENSIBILIDADE", "SENS." }, { "FREQUÊNCIA", "FREQ." }, { "RESSONÂNCIA", "RESS." },
        { "REALIMENTAÇÃO", "REALIM." }, { "DURAÇÃO", "DUR." }, { "SHIMMER", "SHIM." }, { "LIMIAR", "LIM." },
        { "ATAQUE", "ATAQ." }, { "SOLTURA", "SOLT." }, { "INTENSIDADE", "INTENS." }, { "ANDAMENTO", "BPM" }, { "COMPASSO", "COMP." },
        { "SENSIB.", "SENS." } };
    auto s = nome;
    for (auto& p : pares) s = s.replace (utf8 (p[0]), utf8 (p[1]));
    if (cabe (s)) return s;
    while (s.length() > 3 && ! cabe (s + ".")) s = s.dropLastCharacters (1).trimEnd();
    return s.endsWithChar ('.') ? s : s + ".";
}

// Miniatura do pedal (gaveta e faixa do modo foco). Caixas de som saem mais largas que o retângulo.
void desenharMiniatura (juce::Graphics& g, const Effect& fx, juce::Rectangle<float> mini, bool ligado)
{
    const auto& v = visualDe (fx);
    if (v.gab == Gabinete::Expressao)
    {
        g.setColour (v.cor);
        g.fillRoundedRectangle (mini, 5.0f);
        g.setGradientFill (juce::ColourGradient (v.cor.brighter (0.3f), 0.0f, mini.getY(), v.cor.darker (0.5f), 0.0f, mini.getBottom(), false));
        g.fillRoundedRectangle (mini, 5.0f);
        auto plat = mini.reduced (mini.getWidth() * 0.12f, mini.getHeight() * 0.06f);
        g.setColour (juce::Colour (0xff15171a));
        g.fillRoundedRectangle (plat, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        for (float y = plat.getY() + 6.0f; y < plat.getBottom() - 3.0f; y += 4.0f) g.fillRect (plat.getX() + 2.0f, y, plat.getWidth() - 4.0f, 1.2f);
        desenharLed (g, { mini.getCentreX(), mini.getBottom() - 4.0f }, 2.0f, ligado);
    }
    else if (eCaixaDeSom (v))
    {
        // miniatura de caixa de som: mais larga, com painel e tela de falantes
        auto cx = mini.withSizeKeepingCentre (mini.getWidth() * 1.05f, mini.getWidth() * 0.95f).translated (0.0f, mini.getHeight() * 0.04f);
        auto painel = v.gab == Gabinete::Combo ? cx.withHeight (cx.getHeight() * 0.40f).reduced (cx.getWidth() * 0.045f, cx.getHeight() * 0.035f)
                                                : juce::Rectangle<float>();
        desenharGabinete (g, v, cx, {}, {}, painel, false);
        const float yk = cx.getY() + cx.getHeight() * (v.gab == Gabinete::Combo ? 0.22f : 0.18f);
        for (int k = 0; k < 4; ++k)
            desenharKnob (g, v.knob, { cx.getX() + cx.getWidth() * (0.2f + 0.2f * (float) k), yk }, cx.getWidth() * 0.06f, 0.6f, v.corKnob);
        desenharLed (g, { cx.getRight() - cx.getWidth() * 0.13f, cx.getY() + cx.getHeight() * 0.08f }, 2.2f, ligado);
    }
    else
    {
        desenharGabinete (g, v, mini, {}, {}, {}, false);
        desenharLed (g, { mini.getCentreX(), mini.getY() + mini.getHeight() * 0.1f }, 2.2f, ligado);
        desenharKnob (g, v.knob, { mini.getX() + mini.getWidth() * 0.3f, mini.getY() + mini.getHeight() * 0.3f }, mini.getWidth() * 0.13f, 0.5f, v.corKnob);
        desenharKnob (g, v.knob, { mini.getRight() - mini.getWidth() * 0.3f, mini.getY() + mini.getHeight() * 0.3f }, mini.getWidth() * 0.13f, 0.7f, v.corKnob);
        desenharChave3pdt (g, { mini.getCentreX(), mini.getY() + mini.getHeight() * 0.78f }, mini.getWidth() * 0.12f, false);
    }

}

static juce::ComponentAnimator& animador() { return juce::Desktop::getInstance().getAnimator(); }

//==============================================================================
// Onde fica cada coisa no gabinete (frações da altura/largura), conforme o formato.
struct LayoutPedal
{
    juce::Rectangle<float> gab, nome, painel, caixaKnobs, linhaToggles;
    juce::Point<float> led;
    std::vector<juce::Point<float>> chaves;
    float raioChave = 10.0f;
};

static LayoutPedal calcularLayout (const Effect& fx, juce::Rectangle<float> corpo)
{
    const auto& v = visualDe (fx);
    LayoutPedal L;
    L.gab = areaGabinete (v, corpo);
    const auto r = L.gab;
    auto faixaY = [&r] (float a, float b) { return juce::Rectangle<float> (r.getX(), r.getY() + r.getHeight() * a, r.getWidth(), r.getHeight() * (b - a)); };

    int nToggles = 0;
    for (int i = 0; i < fx.numParams(); ++i) if (fx.paramInfo (i).escolhas != nullptr) ++nToggles;

    L.raioChave = juce::jmin (r.getWidth() * (v.gab == Gabinete::Mini ? 0.17f : 0.12f), r.getHeight() * 0.075f);
    switch (v.gab)
    {
        case Gabinete::Cabecote:
            L.painel = faixaY (0.05f, 0.67f).reduced (r.getWidth() * 0.05f, 0.0f);
            L.nome = faixaY (0.06f, 0.14f).reduced (r.getWidth() * 0.18f, 0.0f);
            L.caixaKnobs = faixaY (0.15f, nToggles > 0 ? 0.56f : 0.65f).reduced (r.getWidth() * 0.06f, 0.0f);
            L.linhaToggles = faixaY (0.56f, 0.65f).reduced (r.getWidth() * 0.1f, 0.0f);
            L.led = { r.getRight() - r.getWidth() * 0.12f, r.getY() + r.getHeight() * 0.10f };
            L.chaves = { { r.getCentreX(), r.getY() + r.getHeight() * 0.9f } };
            L.raioChave = juce::jmin (r.getWidth() * 0.08f, r.getHeight() * 0.055f);
            break;
        case Gabinete::Combo:
            L.painel = faixaY (0.035f, 0.40f).reduced (r.getWidth() * 0.045f, 0.0f);
            L.nome = faixaY (0.05f, 0.125f).reduced (r.getWidth() * 0.21f, 0.0f);
            L.caixaKnobs = faixaY (0.13f, 0.31f).reduced (r.getWidth() * 0.035f, 0.0f);
            L.linhaToggles = faixaY (0.31f, 0.39f).reduced (r.getWidth() * 0.1f, 0.0f);
            L.led = { r.getRight() - r.getWidth() * 0.15f, r.getY() + r.getHeight() * 0.09f };
            L.chaves = { { r.getCentreX(), r.getY() + r.getHeight() * 0.86f } };
            L.raioChave = juce::jmin (r.getWidth() * 0.08f, r.getHeight() * 0.055f);
            break;
        case Gabinete::Caixa:
            L.nome = faixaY (0.035f, 0.10f).reduced (r.getWidth() * 0.18f, 0.0f);
            L.caixaKnobs = faixaY (0.10f, 0.28f).reduced (r.getWidth() * 0.08f, 0.0f);
            L.linhaToggles = faixaY (0.28f, 0.35f).reduced (r.getWidth() * 0.2f, 0.0f);
            L.led = { r.getRight() - r.getWidth() * 0.1f, r.getY() + r.getHeight() * 0.075f };
            L.chaves = { { r.getCentreX(), r.getY() + r.getHeight() * 0.88f } };
            L.raioChave = juce::jmin (r.getWidth() * 0.08f, r.getHeight() * 0.055f);
            break;
        case Gabinete::Expressao:
            L.led = { r.getCentreX(), r.getBottom() - r.getHeight() * 0.035f };
            break;
        default:
        {
            const bool comToggle = nToggles > 0;
            L.led = { r.getCentreX(), r.getY() + r.getHeight() * 0.075f };
            L.caixaKnobs = faixaY (0.12f, comToggle ? 0.47f : 0.52f).reduced (r.getWidth() * 0.06f, 0.0f);
            if (comToggle) L.linhaToggles = faixaY (0.47f, 0.56f).reduced (r.getWidth() * 0.12f, 0.0f);
            L.nome = comToggle ? faixaY (0.57f, 0.66f) : faixaY (0.54f, 0.64f);
            L.nome = L.nome.reduced (r.getWidth() * 0.06f, 0.0f);
            if (! v.painel.isTransparent()) L.painel = faixaY (0.10f, comToggle ? 0.57f : 0.53f).reduced (r.getWidth() * 0.05f, 0.0f);
            const float yc = r.getY() + r.getHeight() * 0.81f;
            if (v.gab == Gabinete::Duplo)
                L.chaves = { { r.getX() + r.getWidth() * 0.28f, yc }, { r.getX() + r.getWidth() * 0.72f, yc } };
            else
                L.chaves = { { r.getCentreX(), yc } };
            if (v.boca) L.nome = faixaY (0.50f, 0.58f).reduced (r.getWidth() * 0.08f, 0.0f);
            break;
        }
    }
    return L;
}

juce::Rectangle<float> PedalTile::corpoDe (juce::Rectangle<float> espaco)
{
    // margem embaixo maior para a setinha de seleção
    return espaco.reduced (5.0f, 5.0f).withTrimmedBottom (7.0f);
}

juce::Rectangle<float> PedalTile::gabineteNoEspaco (const Effect& fx, juce::Rectangle<float> espaco)
{
    return areaGabinete (visualDe (fx), corpoDe (espaco));
}

//==============================================================================
PedalTile::PedalTile (Effect& e, int indicePedal) : fx (e), idx (indicePedal)
{
    ultimoLigado = fx.ligado.load();
    setRepaintsOnMouseActivity (false);
    setTitle (utf8 (fx.nome()));
}

juce::Rectangle<float> PedalTile::corpo() const { return corpoDe (getLocalBounds().toFloat()); }

int PedalTile::chaveEm (juce::Point<float> p) const
{
    const auto L = calcularLayout (fx, corpo());
    // caixa de som não tem chave de pisar: tocar na tela do alto-falante liga/desliga
    const auto& v = visualDe (fx);
    if (eCaixaDeSom (v))
        return L.gab.withTrimmedTop (L.gab.getHeight() * (v.gab == Gabinete::Combo ? 0.42f : 0.36f)).contains (p) ? 0 : -1;
    for (size_t i = 0; i < L.chaves.size(); ++i)
        if (L.chaves[i].getDistanceFrom (p) < juce::jmax (24.0f, L.raioChave * 1.9f)) return (int) i;
    return -1;
}

bool PedalTile::atualizarEstado()
{
    bool mudou = false;
    const bool on = fx.ligado.load();
    if (on != ultimoLigado) { ultimoLigado = on; mudou = true; }
    // compara cada parâmetro com o último desenhado (exato: preset, MIDI ou expressão sempre aparecem)
    const int np = std::min (fx.numParams(), (int) ultimosParams.size());
    for (int i = 0; i < np; ++i)
    {
        const float v = fx.getParam (i);
        if (v != ultimosParams[(size_t) i]) { ultimosParams[(size_t) i] = v; mudou = true; }
    }
    if (auto* lp = dynamic_cast<Looper*> (&fx))
    {
        const int sinal = (int) lp->getEstado() * 1000 + (int) std::floor (lp->progresso() * 24.0f);
        if (sinal != ultimoLooper) { ultimoLooper = sinal; mudou = true; }
    }
    if (auto* mt = dynamic_cast<ComPulso*> (&fx))
    {
        // LED pisca a cada batida (vermelho no acento)
        const int c = mt->contador.load();
        const double agora = juce::Time::getMillisecondCounterHiRes();
        if (c != ultimoContador) { ultimoContador = c; piscaAte = agora + 110.0; mudou = true; }
        else if (piscaAte > 0.0 && agora > piscaAte) { piscaAte = 0.0; mudou = true; }
    }
    if (mudou) invalidar();
    return mudou;
}

void PedalTile::resized() { fundo = {}; sujo = true; }

//==============================================================================
void PedalTile::desenharBalanco (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = visualDe (fx);
    const int k = indiceBalanco (fx);
    const float pos = k >= 0 ? (fx.getParam (k) - fx.paramInfo (k).min) / (fx.paramInfo (k).max - fx.paramInfo (k).min) : 0.5f;
    const float canto = r.getWidth() * 0.12f;

    // base
    g.setGradientFill (juce::ColourGradient (v.cor.brighter (0.25f), 0.0f, r.getY(), v.cor.darker (0.5f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, canto);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, canto, 1.4f);

    // plataforma de borracha em perspectiva (o "bico" desce quando a posição aumenta)
    auto plat = r.reduced (r.getWidth() * 0.09f, r.getHeight() * 0.05f).withTrimmedBottom (r.getHeight() * 0.04f);
    const float encolhe = plat.getWidth() * 0.05f * (pos - 0.5f) * 2.0f;
    const float sobe = (pos - 0.5f) * plat.getHeight() * 0.06f;
    juce::Path p;
    p.startNewSubPath (plat.getX() + encolhe, plat.getY() + sobe);
    p.lineTo (plat.getRight() - encolhe, plat.getY() + sobe);
    p.lineTo (plat.getRight(), plat.getBottom());
    p.lineTo (plat.getX(), plat.getBottom());
    p.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (p, juce::AffineTransform::translation (0.0f, 4.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2f35).brighter (0.3f * (1.0f - pos)), 0.0f, plat.getY(),
                                             juce::Colour (0xff111215), 0.0f, plat.getBottom(), false));
    g.fillPath (p);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (p);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        const float passo = juce::jmax (5.0f, plat.getHeight() * 0.04f);
        for (float y = plat.getY() + plat.getHeight() * 0.22f; y < plat.getBottom() - 4.0f; y += passo)
            g.fillRect (plat.getX(), y, plat.getWidth(), 1.6f);
    }

    // nome/alvo serigrafados na plataforma
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.setFont (juce::FontOptions (juce::jlimit (11.0f, 22.0f, r.getWidth() * 0.15f), juce::Font::bold));
    g.drawFittedText (rotuloPedal (fx), plat.withHeight (plat.getHeight() * 0.11f).translated (0.0f, plat.getHeight() * 0.03f).toNearestInt(),
                      juce::Justification::centred, 1, 0.7f);
    juce::String sub;
    if (std::string (fx.id()) == "expr")
    {
        const auto& info = fx.paramInfo (1);
        sub = utf8 (info.escolhas[juce::jlimit (0, (int) info.max, (int) std::lround (fx.getParam (1)))]);
    }
    else if (std::string (fx.id()) == "wah")
        sub = fx.getParam (0) > 0.5f ? "AUTO" : "";
    if (sub.isNotEmpty())
    {
        g.setColour (Paleta::acento);
        g.setFont (juce::FontOptions (juce::jlimit (10.0f, 15.0f, r.getWidth() * 0.10f), juce::Font::bold));
        g.drawFittedText (sub, plat.withTrimmedTop (plat.getHeight() * 0.14f).withHeight (plat.getHeight() * 0.09f).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }

    // barra de posição
    auto barra = juce::Rectangle<float> (juce::jmax (6.0f, r.getWidth() * 0.07f), plat.getHeight() * 0.48f)
                     .withCentre ({ plat.getCentreX(), plat.getY() + plat.getHeight() * 0.6f });
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (barra, barra.getWidth() * 0.5f);
    g.setColour (ajustando ? Paleta::acento : Paleta::acento.withAlpha (0.8f));
    g.fillRoundedRectangle (barra.withTrimmedTop (barra.getHeight() * (1.0f - pos)), barra.getWidth() * 0.5f);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (juce::jlimit (10.0f, 15.0f, r.getWidth() * 0.1f), juce::Font::bold));
    g.drawText (juce::String (juce::roundToInt (pos * 100.0f)) + "%",
                juce::Rectangle<float> (plat.getX(), barra.getBottom() + 2.0f, plat.getWidth(), 18.0f), juce::Justification::centred);
}

static float escalaTela()
{
    if (auto* tela = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) return (float) tela->scale;
    return 1.0f;
}

// O Android redesenha a janela inteira a cada atualização (medidores a 20 Hz): o pedal é guardado
// pronto numa imagem e só é refeito quando o estado dele muda (invalidar()).
void PedalTile::paint (juce::Graphics& g)
{
    if (sujo || imgTudo.isNull())
    {
        const float esc = escalaTela();
        const int w = juce::jmax (1, juce::roundToInt ((float) getWidth() * esc)), h = juce::jmax (1, juce::roundToInt ((float) getHeight() * esc));
        if (imgTudo.getWidth() != w || imgTudo.getHeight() != h) imgTudo = juce::Image (juce::Image::ARGB, w, h, true);
        else imgTudo.clear (imgTudo.getBounds());
        juce::Graphics gi (imgTudo);
        gi.addTransform (juce::AffineTransform::scale (esc));
        desenharTudo (gi);
        sujo = false;
    }
    desenharCache (g, imgTudo, getLocalBounds());
}

void PedalTile::invalidar() { sujo = true; repaint(); }

void PedalTile::desenharTudo (juce::Graphics& g)
{
    const auto& v = visualDe (fx);
    const auto L = calcularLayout (fx, corpo());
    const auto r = L.gab;
    const bool on = fx.ligado.load();
    const float canto = juce::jmin (r.getWidth(), r.getHeight()) * 0.08f;

    // sombra no deck (maior quando está sendo arrastado)
    g.setColour (juce::Colours::black.withAlpha (arrastando ? 0.6f : 0.45f));
    g.fillRoundedRectangle (r.translated (2.0f, arrastando ? 8.0f : 4.0f), canto);

    if (selecionado)
    {
        const float cx = r.getCentreX();
        g.setColour (Paleta::acento);
        g.drawRoundedRectangle (r.expanded (3.5f), canto + 3.0f, 3.0f);
        juce::Path seta;
        seta.addTriangle (cx - 8.0f, r.getBottom() + 5.0f, cx + 8.0f, r.getBottom() + 5.0f, cx, r.getBottom() + 11.0f);
        g.fillPath (seta);
    }

    // jacks laterais (entrada/saída), onde os cabos de patch encaixam
    {
        const float jy = r.getY() + r.getHeight() * alturaJack;
        const float jh = juce::jmax (8.0f, r.getHeight() * 0.06f);
        for (auto jx : { r.getX() - 5.0f, r.getRight() - 1.0f })
        {
            auto j = juce::Rectangle<float> (jx, jy - jh * 0.5f, 6.0f, jh);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9ccd2), 0.0f, j.getY(), juce::Colour (0xff50545b), 0.0f, j.getBottom(), false));
            g.fillRoundedRectangle (j, 1.5f);
        }
    }

    if (v.gab == Gabinete::Expressao)
    {
        desenharBalanco (g, r);
        desenharLed (g, L.led, juce::jmax (2.5f, r.getWidth() * 0.03f), on);
        return;
    }

    // gabinete pintado (cache em imagem na escala da tela); refaz se a variante visual mudou (modo do pedal)
    if (&v != visualCache) { fundo = {}; visualCache = &v; }
    if (fundo.isNull())
    {
        float escala = 1.0f;
        if (auto* tela = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) escala = (float) tela->scale;
        fundo = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * escala)),
                             juce::jmax (1, juce::roundToInt ((float) getHeight() * escala)), true);
        juce::Graphics gi (fundo);
        gi.addTransform (juce::AffineTransform::scale (escala));
        desenharGabinete (gi, v, r, rotuloPedal (fx), L.nome, L.painel);
    }
    desenharCache (g, fundo, getLocalBounds());

    // LED (looper: cor pelo estado)
    {
        juce::Colour corLed = Paleta::ledLigado;
        bool aceso = on;
        if (auto* mt = dynamic_cast<ComPulso*> (&fx))
        {
            aceso = on && piscaAte > 0.0;
            if (on) corLed = mt->batida.load() == 0 ? juce::Colour (0xffff3b30) : juce::Colour (0xff3bd16f);
        }
        if (auto* lp = dynamic_cast<Looper*> (&fx))
        {
            const auto e = lp->getEstado();
            aceso = e != Looper::Vazio;
            corLed = e == Looper::Gravando ? juce::Colour (0xffff3b30) : e == Looper::Sobrepondo ? juce::Colour (0xffffc23a)
                   : e == Looper::Tocando ? juce::Colour (0xff3bd16f) : juce::Colour (0xff9aa0a8);
        }
        desenharLed (g, L.led, juce::jlimit (2.5f, 6.0f, r.getWidth() * 0.035f), aceso, corLed);
    }

    // knobs (parâmetros contínuos) ou faders (EQ gráfico); guarda onde cada um ficou para o toque
    alvos.clear();
    std::vector<int> knobs, toggles;
    for (int i = 0; i < fx.numParams(); ++i)
        (fx.paramInfo (i).escolhas != nullptr ? toggles : knobs).push_back (i);
    auto v01 = [this] (int k) { const auto& in = fx.paramInfo (k); return (fx.getParam (k) - in.min) / juce::jmax (1.0e-6f, in.max - in.min); };
    const auto corRotulo = v.painel.isTransparent() ? v.corTexto : (v.painel.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff1a1a1a) : juce::Colours::white);

    const auto box = L.caixaKnobs;
    const int n = (int) knobs.size();
    if (n > 0 && ! box.isEmpty())
    {
        if (std::string (fx.id()) == "eq")
        {
            const float w = box.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
            {
                auto col = juce::Rectangle<float> (box.getX() + (float) i * w, box.getY(), w, box.getHeight());
                auto trilho = col.withSizeKeepingCentre (juce::jmax (2.0f, w * 0.14f), col.getHeight() * 0.9f);
                g.setColour (juce::Colours::black.withAlpha (0.7f));
                g.fillRoundedRectangle (trilho, 1.5f);
                const float y = trilho.getBottom() - trilho.getHeight() * v01 (knobs[(size_t) i]);
                auto cap = juce::Rectangle<float> (w * 0.62f, juce::jmax (4.0f, w * 0.32f)).withCentre ({ col.getCentreX(), y });
                alvos.push_back ({ knobs[(size_t) i], col, false });
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), 0.0f, cap.getY(), juce::Colour (0xff70757d), 0.0f, cap.getBottom(), false));
                g.fillRoundedRectangle (cap, 1.5f);
                g.setColour (juce::Colours::black);
                g.fillRect (cap.withSizeKeepingCentre (cap.getWidth(), 1.0f));
            }
        }
        else
        {
            const bool largo = v.gab != Gabinete::Padrao && v.gab != Gabinete::Mini;
            std::vector<int> linhas;
            if (v.gab == Gabinete::Combo && n <= 7)
            {
                // uma fileira (como num amp de verdade) ou duas, a que deixar o knob maior
                const float r1 = juce::jmin (box.getWidth() / (float) n * 0.36f, box.getHeight() * 0.34f);
                const float r2 = juce::jmin (box.getWidth() / (float) ((n + 1) / 2) * 0.36f, box.getHeight() * 0.5f * 0.34f);
                if (n >= 5 && r2 > r1 * 1.15f) linhas = { (n + 1) / 2, n / 2 };
                else linhas = { n };
            }
            else if (largo && n <= 4) linhas = { n };
            else switch (n)
            {
                case 1: linhas = { 1 }; break;
                case 2: linhas = { 2 }; break;
                case 3: linhas = { 2, 1 }; break;
                case 4: linhas = { 2, 2 }; break;
                case 5: linhas = { 3, 2 }; break;
                case 6: linhas = { 3, 3 }; break;
                case 7: linhas = { 4, 3 }; break;
                default: linhas = { (n + 1) / 2, n / 2 }; break;
            }
            const int maxCol = *std::max_element (linhas.begin(), linhas.end());
            const float lh = box.getHeight() / (float) linhas.size();
            float raio = juce::jmin (box.getWidth() / (float) maxCol * 0.36f, lh * 0.34f);
            if (n == 1) raio = juce::jmin (box.getWidth() * 0.2f, lh * 0.36f);
            const bool comRotulo = raio >= (v.gab == Gabinete::Combo ? 3.6f : 5.0f);   // amp: painel largo, nome cabe embaixo
            const float fs = juce::jlimit (5.5f, 13.0f, raio * 0.66f);
            if (comRotulo) raio *= 0.9f;
            int k = 0;
            for (size_t li = 0; li < linhas.size(); ++li)
            {
                const int nl = linhas[li];
                const float cw = box.getWidth() / (float) maxCol;
                const float x0 = box.getCentreX() - cw * (float) nl * 0.5f;
                const float cy = box.getY() + lh * ((float) li + 0.45f) - (comRotulo ? fs * 0.35f : 0.0f);
                for (int c = 0; c < nl && k < n; ++c, ++k)
                {
                    const juce::Point<float> cp (x0 + cw * ((float) c + 0.5f), cy);
                    desenharKnob (g, v.knob, cp, raio, v01 (knobs[(size_t) k]), v.corKnob);
                    alvos.push_back ({ knobs[(size_t) k], juce::Rectangle<float> (cw, raio * 2.0f + fs * 1.4f).withCentre (cp.translated (0.0f, fs * 0.6f)), false });
                    if (ajustando && paramAjuste == knobs[(size_t) k])
                    {
                        g.setColour (Paleta::acento);
                        g.drawEllipse (juce::Rectangle<float> (raio * 2.5f, raio * 2.5f).withCentre (cp), 2.0f);
                    }
                    if (comRotulo)
                    {
                        g.setColour (corRotulo.withAlpha (0.9f));
                        g.setFont (juce::FontOptions (fs, juce::Font::bold));
                        const juce::Font fr (juce::FontOptions (fs, juce::Font::bold));
                        const auto rot = rotuloKnob (utf8 (fx.paramInfo (knobs[(size_t) k]).nome).toUpperCase(), fr, cw * 0.94f);
                        g.drawFittedText (rot, juce::Rectangle<float> (cp.x - cw * 0.47f, cp.y + raio * 1.08f, cw * 0.94f, fs * 1.3f).toNearestInt(),
                                          juce::Justification::centredTop, 1, 0.7f);
                    }
                }
            }
        }
    }

    // mini chaves de modo, com a opção escolhida escrita ao lado
    if (! toggles.empty() && ! L.linhaToggles.isEmpty())
    {
        const int nt = juce::jmin (2, (int) toggles.size());
        const auto lt = L.linhaToggles;
        const float tw = lt.getWidth() / (float) nt;
        const float tam = juce::jmin (lt.getHeight() * 0.8f, tw * 0.25f);
        for (int i = 0; i < nt; ++i)
        {
            const int k = toggles[(size_t) i];
            const auto& in = fx.paramInfo (k);
            const int pos = juce::jlimit (0, (int) in.max, (int) std::lround (fx.getParam (k)));
            const juce::Point<float> c (lt.getX() + tw * (float) i + tam * 0.8f, lt.getCentreY());
            desenharToggle (g, c, tam, pos, (int) in.max + 1);
            alvos.push_back ({ k, juce::Rectangle<float> (lt.getX() + tw * (float) i, lt.getY() - 4.0f, tw, lt.getHeight() + 8.0f), true });
            g.setColour (corRotulo.withAlpha (0.92f));
            g.setFont (juce::FontOptions (juce::jlimit (7.0f, 13.0f, lt.getHeight() * 0.55f), juce::Font::bold));
            g.drawFittedText (utf8 (in.escolhas[pos]).toUpperCase(),
                              juce::Rectangle<float> (c.x + tam * 0.8f, lt.getY(), tw - tam * 1.7f, lt.getHeight()).toNearestInt(),
                              juce::Justification::centredLeft, 1, 0.5f);
        }
    }

    if (ajustando && paramAjuste >= 0 && indiceBalanco (fx) < 0)
    {
        const auto& in = fx.paramInfo (paramAjuste);
        const float val = fx.getParam (paramAjuste);
        const int casas = (in.max - in.min) <= 2.0f ? 2 : (in.max - in.min) <= 30.0f ? 1 : 0;
        const juce::String txt = utf8 (in.nome) + ": " + juce::String (val, casas) + " " + utf8 (in.unidade);
        auto balao = juce::Rectangle<float> (r.getWidth() * 0.96f, 22.0f).withCentre ({ r.getCentreX(), r.getY() + r.getHeight() * 0.64f });
        g.setColour (juce::Colour (0xee101114));
        g.fillRoundedRectangle (balao, 6.0f);
        g.setColour (Paleta::acento);
        g.drawRoundedRectangle (balao, 6.0f, 1.2f);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawFittedText (txt, balao.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }

    // chave(s) de pisar
    if (! eCaixaDeSom (v))
        for (size_t i = 0; i < L.chaves.size(); ++i)
            desenharChave3pdt (g, L.chaves[i], L.raioChave, apertado && chaveApertada == (int) i);

    // duplo: rótulos das chaves
    if (L.chaves.size() == 2)
    {
        const bool looper = dynamic_cast<Looper*> (&fx) != nullptr;
        const juce::String a = looper ? "REC/PLAY" : "ON/OFF", b = looper ? juce::String ("STOP") : utf8 ("LENTO/RÁPIDO");
        g.setColour (v.corTexto.withAlpha (0.85f));
        g.setFont (juce::FontOptions (juce::jlimit (7.0f, 12.0f, r.getWidth() * 0.05f), juce::Font::bold));
        for (size_t i = 0; i < 2; ++i)
            g.drawFittedText (i == 0 ? a : b,
                              juce::Rectangle<float> (L.chaves[i].x - r.getWidth() * 0.22f, L.chaves[i].y + L.raioChave * 1.15f, r.getWidth() * 0.44f, 14.0f).toNearestInt(),
                              juce::Justification::centredTop, 1, 0.5f);
        if (auto* lp = dynamic_cast<Looper*> (&fx))
        {
            // anel de progresso do loop em volta da chave REC/PLAY
            if (lp->getEstado() == Looper::Tocando || lp->getEstado() == Looper::Sobrepondo)
            {
                juce::Path arco;
                const float ra = L.raioChave * 1.45f;
                arco.addCentredArc (L.chaves[0].x, L.chaves[0].y, ra, ra, 0.0f, 0.0f, kTwoPi * lp->progresso(), true);
                g.setColour (lp->getEstado() == Looper::Sobrepondo ? juce::Colour (0xffffc23a) : juce::Colour (0xff3bd16f));
                g.strokePath (arco, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }
    }
}

void PedalTile::mouseDown (const juce::MouseEvent& e)
{
    apertado = true;
    arrastando = false;
    toqueLongo = false;
    if (e.mods.isPopupMenu())   // botão direito do mouse = toque longo
    {
        apertado = false;
        toqueLongo = true;
        naChave = false; chaveApertada = -1; alvoToque = -1; alvoEToggle = false;
        if (onMenu) onMenu (idx);
        return;
    }
    chaveApertada = chaveEm (e.position);
    naChave = chaveApertada >= 0;
    alvoToque = -1; alvoEToggle = false;
    if (! naChave)
        for (auto& a : alvos)
            if (a.area.contains (e.position)) { alvoToque = a.param; alvoEToggle = a.toggle; break; }
    posToque = e.getScreenPosition();
    startTimer (550);
    invalidar();
}

void PedalTile::timerCallback()
{
    stopTimer();
    // só é toque longo se o dedo continua parado no lugar (o arrasto pode chegar atrasado)
    auto fonte = juce::Desktop::getInstance().getMainMouseSource();
    if (! fonte.isDragging() || fonte.getScreenPosition().roundToInt().getDistanceFrom (posToque) > 10) return;
    if (apertado && ! arrastando && ! ajustando)
    {
        toqueLongo = true;
        apertado = false;
        invalidar();
        if (onMenu) onMenu (idx);
    }
}

void PedalTile::mouseDrag (const juce::MouseEvent& e)
{
    const int kb = indiceBalanco (fx);
    if (! arrastando)
    {
        const auto dd = e.getOffsetFromDragStart();
        const int alvo = kb >= 0 ? kb : (alvoEToggle ? -1 : alvoToque);
        if (alvo >= 0 && ! ajustando && ! toqueLongo && std::abs (dd.y) > 6 && std::abs (dd.y) > std::abs (dd.x))
        {
            ajustando = true;   // balanço: pisar; knob/fader: arrastar na vertical gira
            paramAjuste = alvo;
            posInicial = fx.getParam (alvo);
            stopTimer();
        }
        else if (! ajustando && e.getDistanceFromDragStart() > 12 && ! toqueLongo)
        {
            arrastando = true;
            stopTimer();
            invalidar();
        }
    }
    if (ajustando)
    {
        const auto& in = fx.paramInfo (paramAjuste);
        const float curso = kb >= 0 ? juce::jmax (40.0f, corpo().getHeight() * 0.8f) : 160.0f;   // knob: 160 px = curso todo
        fx.setParam (paramAjuste, posInicial - (float) e.getOffsetFromDragStart().y / curso * (in.max - in.min));
        atualizarEstado();
        invalidar();
        return;
    }
    if (arrastando && onArrastar)
        onArrastar (idx, e.getScreenPosition());
}

void PedalTile::mouseUp (const juce::MouseEvent& e)
{
    stopTimer();
    apertado = false;
    if (ajustando) { ajustando = false; invalidar(); return; }
    if (arrastando)
    {
        arrastando = false;
        invalidar();
        if (onSoltar) onSoltar (idx);
        return;
    }
    invalidar();
    if (toqueLongo || e.getDistanceFromDragStart() > 12) return;

    if (naChave)
    {
        if (chaveApertada == 1) { if (onChave2) onChave2 (idx); }
        else if (onAlternar) onAlternar (idx);
    }
    else if (alvoEToggle && alvoToque >= 0)
    {
        // mini chave: cada toque passa para a próxima posição
        const auto& in = fx.paramInfo (alvoToque);
        const int n = (int) in.max + 1;
        fx.setParam (alvoToque, (float) (((int) std::lround (fx.getParam (alvoToque)) + 1) % n));
        invalidar();
    }
    else if (onSelecionar) onSelecionar (idx);
}

//==============================================================================
bool CadeiaPedais::fecharGaveta()
{
    if (gaveta == nullptr || ! gaveta->isVisible()) return false;
    gaveta->setVisible (false);
    return true;
}

// Espaço vazio na case com "+": abre a lista de pedais da gaveta.
class CadeiaPedais::BotaoAdicionar : public juce::Component
{
public:
    std::function<void()> onClick;
    bool vazio = false;   // case sem nenhum pedal: mostra a dica

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (6.0f, 6.0f).withTrimmedBottom (6.0f);
        const float canto = r.getWidth() * 0.11f;
        g.setColour (juce::Colours::black.withAlpha (apertado ? 0.45f : 0.28f));
        g.fillRoundedRectangle (r, canto);

        juce::Path borda;
        borda.addRoundedRectangle (r, canto);
        juce::Path tracejado;
        const float tracos[] = { 8.0f, 6.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (tracejado, borda, tracos, 2);
        g.setColour (Paleta::acento.withAlpha (apertado ? 1.0f : 0.75f));
        g.fillPath (tracejado);

        // sinal de +
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.16f;
        const auto c = r.getCentre().translated (0.0f, -r.getHeight() * 0.08f);
        g.fillRoundedRectangle (juce::Rectangle<float> (s * 2.0f, s * 0.34f).withCentre (c), s * 0.17f);
        g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.34f, s * 2.0f).withCentre (c), s * 0.17f);

        g.setFont (juce::FontOptions (juce::jlimit (11.0f, 15.0f, r.getWidth() * 0.13f), juce::Font::bold));
        auto txt = r.withTop (c.y + s * 1.3f).reduced (4.0f, 0.0f).withHeight (r.getHeight() * 0.3f);
        g.drawFittedText (vazio ? utf8 ("Adicionar\npedal") : "Adicionar", txt.toNearestInt(), juce::Justification::centredTop, 2, 0.7f);
    }

    void mouseDown (const juce::MouseEvent&) override { apertado = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        apertado = false;
        repaint();
        if (e.mouseWasClicked() && onClick) onClick();
    }

private:
    bool apertado = false;
};

//==============================================================================
namespace
{
// Cabo de patch entre dois jacks (a = saída de um pedal, b = entrada do próximo).
void desenharCabo (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, float caida, juce::Colour cor)
{
    juce::Path p;
    p.startNewSubPath (a);
    const bool mesmaLinha = std::abs (a.y - b.y) < 4.0f;
    if (mesmaLinha)
    {
        const float dx = b.x - a.x;
        p.cubicTo (a.translated (dx * 0.35f, caida), b.translated (-dx * 0.35f, caida), b);
    }
    else
    {
        // troca de fileira: o cabo sai pela direita, passa por baixo dos pedais e entra pela esquerda
        p.cubicTo (a.translated (caida * 2.2f, (b.y - a.y) * 0.55f), b.translated (-caida * 2.2f, -(b.y - a.y) * 0.55f), b);
    }

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.strokePath (p, juce::PathStrokeType (6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::translation (0.0f, 3.0f));
    g.setColour (cor);
    g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.strokePath (p, juce::PathStrokeType (1.4f), juce::AffineTransform::translation (0.0f, -1.2f));
}

// Plugue P10 em ângulo, visto de cima.
void desenharPlugue (juce::Graphics& g, juce::Point<float> c, bool paraDireita)
{
    auto corpo = juce::Rectangle<float> (9.0f, 9.0f).withCentre (c.translated (paraDireita ? 4.5f : -4.5f, 0.0f));
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (corpo.translated (0.0f, 2.0f), 2.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdfe2e7), 0.0f, corpo.getY(),
                                             juce::Colour (0xff5b5f66), 0.0f, corpo.getBottom(), false));
    g.fillRoundedRectangle (corpo, 2.5f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (corpo.withWidth (1.2f).withX (corpo.getCentreX()));
}

const juce::Colour coresCabo[] = { juce::Colour (0xff1d1e22), juce::Colour (0xff2a1f1a), juce::Colour (0xff1a2230), juce::Colour (0xff23262b) };
}

//==============================================================================
CadeiaPedais::CadeiaPedais (PedalBoard& b) : board (b)
{
    for (int i = 0; i < board.size(); ++i)
    {
        auto* t = tiles.add (new PedalTile (board.pedal (i), i));
        t->onSelecionar = [this] (int idx) { if (onSelecionar) onSelecionar (idx); };
        t->onAlternar   = [this] (int idx) { alternar (idx); };
        t->onChave2     = [this] (int idx) { chave2 (idx); };
        t->onMenu       = [this] (int idx) { abrirMenuPedal (idx); };
        t->onArrastar   = [this] (int idx, juce::Point<int> p) { arrastar (idx, p); };
        t->onSoltar     = [this] (int idx) { soltar (idx); };
        addChildComponent (t);
    }
    addBtn = std::make_unique<BotaoAdicionar>();
    addBtn->onClick = [this] { abrirMenuAdicionar(); };
    addChildComponent (*addBtn);
    gaveta = std::make_unique<Gaveta> (*this);
    addChildComponent (*gaveta);
    ordemVisual = board.getMontados();
}

CadeiaPedais::~CadeiaPedais()
{
    for (auto* t : tiles) animador().cancelAnimation (t, false);
}

bool CadeiaPedais::haPedaisNaGaveta() const { return (int) ordemVisual.size() < board.size() && ! board.cheia(); }

void CadeiaPedais::calcularGrade()
{
    const int nSlots = (int) ordemVisual.size() + (haPedaisNaGaveta() ? 1 : 0);
    const auto d = areaDeck.reduced (4, 2);
    gapX = 26; gapY = 12;

    // escolhe o número de fileiras que deixa os pedais com a maior área (até 4 fileiras, como numa case
    // real). O gabinete pode alargar até quase quadrado para aproveitar a largura da tela.
    float melhor = -1.0f;
    int melhorLinhas = 1, melhorW = 50, melhorH = 70;
    for (int l = 1; l <= 4; ++l)
    {
        const int c = (juce::jmax (1, nSlots) + l - 1) / l;
        const float wL = ((float) d.getWidth() - (float) gapX * (float) (c - 1)) / (float) c;
        const float hL = ((float) d.getHeight() - (float) gapY * (float) (l - 1)) / (float) l;
        const float h = juce::jmin (hL, wL / PedalTile::proporcao, 360.0f);
        const float w = juce::jmin (wL, h * 0.92f);
        if (w * h > melhor * 1.04f) { melhor = w * h; melhorLinhas = l; melhorW = (int) w; melhorH = (int) h; }
    }
    linhas = melhorLinhas;
    colunas = (juce::jmax (1, nSlots) + linhas - 1) / linhas;
    tileW = juce::jmax (50, melhorW);
    tileH = juce::jmax (70, melhorH);
    const int totalW = colunas * tileW + (colunas - 1) * gapX;
    const int totalH = linhas * tileH + (linhas - 1) * gapY;
    origem = { d.getCentreX() - totalW / 2, d.getCentreY() - totalH / 2 };
}

juce::Rectangle<int> CadeiaPedais::slot (int posicao) const
{
    const int lin = posicao / juce::jmax (1, colunas), col = posicao % juce::jmax (1, colunas);
    return { origem.x + col * (tileW + gapX), origem.y + lin * (tileH + gapY), tileW, tileH };
}

void CadeiaPedais::resized()
{
    areaCase = getLocalBounds().reduced (2);
    const int moldura = 10;
    areaDeck = areaCase.reduced (moldura + 4, moldura).withTrimmedBottom (rodape.isNotEmpty() ? 8 : 0);
    fundo = {};
    calcularGrade();
    posicionar (ordemVisual, false);
    if (gaveta->isVisible()) gaveta->setBounds (getLocalBounds());
}

void CadeiaPedais::posicionar (const std::vector<int>& ordem, bool animar, int exceto)
{
    std::vector<bool> visivel ((size_t) tiles.size(), false);
    for (size_t i = 0; i < ordem.size(); ++i)
    {
        const int idx = ordem[i];
        if (idx < 0 || idx >= tiles.size()) continue;
        visivel[(size_t) idx] = true;
        if (idx == exceto) continue;
        auto* t = tiles[idx];
        const auto alvo = slot ((int) i);
        if (animar && t->isVisible()) animador().animateComponent (t, alvo, 1.0f, 140, false, 1.0, 1.0);
        else { animador().cancelAnimation (t, false); t->setBounds (alvo); }
    }
    for (int i = 0; i < tiles.size(); ++i)
        tiles[i]->setVisible (visivel[(size_t) i]);

    addBtn->vazio = ordemVisual.empty();
    addBtn->setVisible (haPedaisNaGaveta());
    addBtn->setBounds (slot ((int) ordemVisual.size()));
    repaint();
}

void CadeiaPedais::setRodape (const juce::String& texto, juce::Colour cor)
{
    if (texto == rodape && cor == corRodape) return;
    const bool mudouAltura = rodape.isEmpty() != texto.isEmpty();
    rodape = texto;
    corRodape = cor;
    if (mudouAltura) resized();
    repaint (getLocalBounds().removeFromBottom (24));
}

void CadeiaPedais::setSelecionado (int idx, bool)
{
    selecionado = idx;
    for (auto* t : tiles) t->setSelecionado (t->indice() == idx);
}

void CadeiaPedais::atualizarOrdem()
{
    if (idxArrasto >= 0) return;
    ordemVisual = board.getMontados();
    calcularGrade();
    posicionar (ordemVisual, false);
    for (auto* t : tiles) t->atualizarEstado();
}

void CadeiaPedais::atualizarEstados()
{
    bool mudou = false;
    for (auto* t : tiles) mudou = t->atualizarEstado() || mudou;
    juce::ignoreUnused (mudou);   // cada tile já se repinta (invalidar); a case por baixo vem junto
}

void CadeiaPedais::chave2 (int idx)
{
    auto& fx = board.pedal (idx);
    if (auto* lp = dynamic_cast<Looper*> (&fx)) lp->comandar (Looper::Parar);
    else if (std::string (fx.id()) == "rotary") fx.setParam (0, fx.getParam (0) > 0.5f ? 0.0f : 1.0f);
    tiles[idx]->atualizarEstado();
}

void CadeiaPedais::alternar (int idx)
{
    auto& fx = board.pedal (idx);
    if (auto* lp = dynamic_cast<Looper*> (&fx))
    {
        fx.ligado = true;               // o looper fica sempre ligado; a chave grava/toca/sobrepõe
        lp->comandar (Looper::Pisar);
        tiles[idx]->atualizarEstado();
        return;
    }
    fx.ligado = ! fx.ligado.load();
    tiles[idx]->atualizarEstado();
    if (onEstadoMudou) onEstadoMudou();
}

//==============================================================================
void CadeiaPedais::desenharFundo (juce::Graphics& g)
{
    const auto c = areaCase.toFloat();
    const auto d = areaDeck.toFloat();
    const float canto = 14.0f;

    // case: sombra, moldura de alumínio e cantoneiras
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (c.translated (0.0f, 3.0f), canto);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc3c7cd), 0.0f, c.getY(),
                                             juce::Colour (0xff5c6067), 0.0f, c.getBottom(), false));
    g.fillRoundedRectangle (c, canto);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (c.reduced (1.0f), canto, 1.0f);

    // tolex preto entre a moldura e o deck
    auto tolex = c.reduced (5.0f);
    g.setColour (juce::Colour (0xff151517));
    g.fillRoundedRectangle (tolex, canto - 3.0f);

    for (auto p : { c.getTopLeft(), c.getTopRight(), c.getBottomLeft(), c.getBottomRight() })
    {
        auto bola = juce::Rectangle<float> (18.0f, 18.0f).withCentre (p + juce::Point<float> (p.x < c.getCentreX() ? 9.0f : -9.0f,
                                                                                             p.y < c.getCentreY() ? 9.0f : -9.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f3), bola.getX(), bola.getY(),
                                                 juce::Colour (0xff4a4e55), bola.getRight(), bola.getBottom(), true));
        g.fillEllipse (bola);
    }

    // deck: trilhos com velcro e frestas entre eles
    g.setColour (juce::Colour (0xff09090b));
    g.fillRoundedRectangle (d, 6.0f);
    const int nTrilhos = juce::jmax (2, (int) (d.getHeight() / 34.0f));
    const float th = d.getHeight() / (float) nTrilhos;
    for (int i = 0; i < nTrilhos; ++i)
    {
        auto t = juce::Rectangle<float> (d.getX() + 2.0f, d.getY() + (float) i * th + 2.0f, d.getWidth() - 4.0f, th - 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff34363b), 0.0f, t.getY(),
                                                 juce::Colour (0xff222327), 0.0f, t.getBottom(), false));
        g.fillRoundedRectangle (t, 2.0f);
        // textura do velcro
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        for (float y = t.getY() + 3.0f; y < t.getBottom() - 1.0f; y += 3.0f)
            g.fillRect (t.getX() + 3.0f, y, t.getWidth() - 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (t.withHeight (1.0f));
    }

}

void CadeiaPedais::paint (juce::Graphics& g)
{
    const auto c = areaCase.toFloat();
    const auto d0 = areaDeck.toFloat();
    const auto d = d0;

    // moldura, tolex e trilhos não mudam: desenhados uma vez numa imagem (repintar a case toda
    // a cada LED/arrasto deixava a tela lenta no celular)
    if (fundo.isNull() || fundoTam != getLocalBounds())
    {
        fundoTam = getLocalBounds();
        float escala = 1.0f;
        if (auto* tela = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) escala = (float) tela->scale;
        fundo = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * escala)),
                             juce::jmax (1, juce::roundToInt ((float) getHeight() * escala)), true);
        juce::Graphics gi (fundo);
        gi.addTransform (juce::AffineTransform::scale (escala));
        desenharFundo (gi);
        composto = {};   // fundo novo: refaz também a imagem com os cabos
    }
    // chave do desenho dos cabos: ordem + caixa de cada pedal (o formato muda com o modo do pedal)
    const auto& ordemC = idxArrasto >= 0 ? ordemProvisoria : ordemVisual;
    juce::String chave;
    chave << getWidth() << "x" << getHeight() << ":";
    for (size_t i = 0; i < ordemC.size(); ++i)
        chave << ordemC[i] << "@" << PedalTile::gabineteNoEspaco (board.pedal (ordemC[i]), slot ((int) i).toFloat()).toString() << ";";
    if (chave != chaveCabos || composto.isNull())
    {
        chaveCabos = chave;
        composto = fundo.createCopy();
        juce::Graphics gc (composto);
        gc.addTransform (juce::AffineTransform::scale ((float) fundo.getWidth() / (float) juce::jmax (1, getWidth())));
        desenharCabos (gc);
    }
    desenharCache (g, composto, getLocalBounds());

    if (rodape.isNotEmpty())
    {
        auto faixa = juce::Rectangle<float> (d0.getX() + 30.0f, d0.getBottom() - 1.0f, d0.getWidth() - 60.0f, c.getBottom() - 4.0f - d0.getBottom() + 1.0f);
        g.setColour (corRodape);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ faixa.getX() + 4.0f, faixa.getCentreY() }));
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (juce::jlimit (9.0f, 13.0f, faixa.getHeight() * 0.85f)));
        g.drawFittedText (rodape, faixa.withTrimmedLeft (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

}

void CadeiaPedais::desenharCabos (juce::Graphics& g)
{
    const auto d = areaDeck.toFloat();
    // jacks da case: ENTRADA à esquerda, SAÍDA à direita
    const float yIn  = (float) slot (0).getY() + 5.0f + (float) (tileH - 17) * PedalTile::alturaJack + 2.0f;
    const int ultimo = juce::jmax (0, (int) ordemVisual.size() - 1);
    const float yOut = (float) slot (ultimo).getY() + 5.0f + (float) (tileH - 17) * PedalTile::alturaJack + 2.0f;
    const juce::Point<float> jackIn (d.getX() - 4.0f, yIn), jackOut (d.getRight() + 4.0f, yOut);
    for (auto j : { jackIn, jackOut })
    {
        auto r = juce::Rectangle<float> (14.0f, 14.0f).withCentre (j);
        g.setColour (juce::Colour (0xff8d9198));
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff0c0c0e));
        g.fillEllipse (r.reduced (4.0f));
    }
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("IN", juce::Rectangle<float> (jackIn.x + 2.0f, yIn - 24.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("OUT", juce::Rectangle<float> (jackOut.x - 32.0f, yOut - 24.0f, 30.0f, 12.0f), juce::Justification::centredRight);

    // cabos: entrada → pedais → saída (ficam por baixo dos pedais, que são desenhados depois)
    const auto& ordem = idxArrasto >= 0 ? ordemProvisoria : ordemVisual;
    if (ordem.empty()) return;

    auto jack = [this, &ordem] (int pos, bool saida)
    {
        const auto gab = PedalTile::gabineteNoEspaco (board.pedal (ordem[(size_t) pos]), slot (pos).toFloat());
        const float y = gab.getY() + gab.getHeight() * PedalTile::alturaJack;
        return juce::Point<float> (saida ? gab.getRight() + 1.0f : gab.getX() - 1.0f, y);
    };

    const float caida = juce::jlimit (8.0f, 22.0f, (float) gapX * 0.8f);
    std::vector<std::pair<juce::Point<float>, juce::Point<float>>> ligacoes;
    ligacoes.push_back ({ jackIn, jack (0, false) });
    for (int i = 0; i + 1 < (int) ordem.size(); ++i)
        ligacoes.push_back ({ jack (i, true), jack (i + 1, false) });
    ligacoes.push_back ({ jack ((int) ordem.size() - 1, true), jackOut });

    for (size_t i = 0; i < ligacoes.size(); ++i)
        desenharCabo (g, ligacoes[i].first, ligacoes[i].second, caida, coresCabo[i % 4]);
    for (size_t i = 0; i < ligacoes.size(); ++i)
    {
        if (i > 0) desenharPlugue (g, ligacoes[i].first, true);
        if (i + 1 < ligacoes.size()) desenharPlugue (g, ligacoes[i].second, false);
    }
}

//==============================================================================
void CadeiaPedais::arrastar (int idx, juce::Point<int> posTela)
{
    auto* t = tiles[idx];
    const auto p = getLocalPoint (nullptr, posTela);
    const int n = (int) ordemVisual.size();

    if (idxArrasto != idx)
    {
        idxArrasto = idx;
        offsetArrasto = p - t->getPosition();
        animador().cancelAnimation (t, false);
        t->toFront (false);
        ordemProvisoria = ordemVisual;
    }

    const auto pos = (p - offsetArrasto);
    const int x = juce::jlimit (areaDeck.getX() - tileW / 2, areaDeck.getRight() - tileW / 2, pos.x);
    const int y = juce::jlimit (areaDeck.getY() - tileH / 2, areaDeck.getBottom() - tileH / 2, pos.y);
    t->setTopLeftPosition (x, y);

    // espaço mais perto do centro do pedal arrastado: os outros abrem espaço
    const auto centro = t->getBounds().getCentre();
    int alvo = 0;
    int menor = std::numeric_limits<int>::max();
    for (int i = 0; i < n; ++i)
    {
        const int dist = slot (i).getCentre().getDistanceSquaredFrom (centro);
        if (dist < menor) { menor = dist; alvo = i; }
    }
    auto nova = ordemVisual;
    nova.erase (std::remove (nova.begin(), nova.end(), idx), nova.end());
    nova.insert (nova.begin() + juce::jlimit (0, (int) nova.size(), alvo), idx);
    if (nova != ordemProvisoria)
    {
        ordemProvisoria = nova;
        posicionar (nova, true, idx);
    }
}

void CadeiaPedais::soltar (int idx)
{
    if (idxArrasto != idx) return;
    idxArrasto = -1;
    if (ordemProvisoria.size() == ordemVisual.size())
        ordemVisual = ordemProvisoria;
    board.setMontados (ordemVisual);      // um único store atômico: o áudio nunca vê a cadeia "rasgada"
    ordemVisual = board.getMontados();
    posicionar (ordemVisual, true);
}

void CadeiaPedais::mover (int idx, int delta)
{
    auto ordem = ordemVisual;
    auto it = std::find (ordem.begin(), ordem.end(), idx);
    if (it == ordem.end()) return;
    const int pos = (int) std::distance (ordem.begin(), it);
    const int novo = juce::jlimit (0, (int) ordem.size() - 1, pos + delta);
    ordem.erase (ordem.begin() + pos);
    ordem.insert (ordem.begin() + novo, idx);
    board.setMontados (ordem);
    ordemVisual = board.getMontados();
    posicionar (ordemVisual, true);
}

//==============================================================================
void CadeiaPedais::abrirMenuAdicionar()
{
    gaveta->abrir();
}

void CadeiaPedais::montarPedal (int idx)
{
    if (! board.montar (idx)) return;
    board.pedal (idx).ligado = true;   // pedal novo já entra ligado
    atualizarOrdem();
    if (onMontagemMudou) onMontagemMudou (idx);
}

//==============================================================================
// Gaveta: os pedais que estão fora da case, em cartões por categoria. Tocar = montar.
CadeiaPedais::Gaveta::Gaveta (CadeiaPedais& o) : dono (o)
{
    fecharBtn.onClick = [this] { setVisible (false); };
    addAndMakeVisible (fecharBtn);
}

void CadeiaPedais::Gaveta::preencher()
{
    itens.clear();
    if (dono.board.cheia() || abas.empty()) return;
    const auto cat = abas[(size_t) juce::jlimit (0, (int) abas.size() - 1, abaAtual)];
    for (int i = 0; i < dono.board.size(); ++i)
        if (! dono.board.montado (i) && dono.board.pedal (i).categoria() == cat)
            itens.push_back ({ i, {} });
}

void CadeiaPedais::Gaveta::abrir()
{
    abas = { Category::Drive, Category::Modulacao, Category::Tempo, Category::Dinamica, Category::Filtro,
             Category::Pitch, Category::Amp, Category::Controle };
    // abre na primeira aba que tem pedal disponível
    preencher();
    for (int k = 0; itens.empty() && k < (int) abas.size(); ++k) { abaAtual = k; preencher(); }
    setBounds (dono.getLocalBounds());
    setVisible (true);
    toFront (false);
    resized();
    repaint();
}
void CadeiaPedais::Gaveta::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto topo = r.removeFromTop (46);
    fecharBtn.setBounds (topo.removeFromRight (120).withSizeKeepingCentre (120, 42));
    areaTitulo = topo.removeFromLeft (juce::jmin (300, topo.getWidth() - 10));
    // abas por família de pedal
    areasAba.clear();
    {
        const int na = (int) abas.size();
        const bool estreita = getWidth() < 700;           // retrato: abas em 2 linhas, cada uma com metade
        const int porLinha = estreita ? (na + 1) / 2 : na;
        const int nLinhas = porLinha > 0 ? (na + porLinha - 1) / porLinha : 0;
        for (int li = 0; li < nLinhas; ++li)
        {
            auto linha = r.removeFromTop (44);
            const int aw = linha.getWidth() / juce::jmax (1, porLinha);
            for (int c = 0; c < porLinha && li * porLinha + c < na; ++c)
                areasAba.push_back (juce::Rectangle<int> (linha.getX() + c * aw, linha.getY(), aw, linha.getHeight()).reduced (3, 3));
        }
    }
    r.removeFromTop (8);

    const int n = (int) itens.size();
    if (n == 0) return;
    const int gap = 10;
    float melhor = -1.0f;
    int colunas = 1;
    for (int c = 1; c <= n; ++c)
    {
        const int l = (n + c - 1) / c;
        const float w = ((float) r.getWidth() - (float) (gap * (c - 1))) / (float) c;
        const float h = ((float) r.getHeight() - (float) (gap * (l - 1))) / (float) l;
        const float nota = juce::jmin (w / 2.6f, h, 96.0f);   // cartão ~2,6:1
        if (nota > melhor + 0.5f) { melhor = nota; colunas = c; }
    }
    const int linhas = (n + colunas - 1) / colunas;
    const int ch = juce::jmin (100, (r.getHeight() - gap * (linhas - 1)) / linhas);
    const int cw = juce::jmin (300, (r.getWidth() - gap * (colunas - 1)) / colunas);
    const int x0 = r.getCentreX() - (colunas * cw + (colunas - 1) * gap) / 2;
    for (int i = 0; i < n; ++i)
        itens[(size_t) i].area = { x0 + (i % colunas) * (cw + gap), r.getY() + (i / colunas) * (ch + gap), cw, ch };
}

void CadeiaPedais::Gaveta::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xf20f1115));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 14.0f);
    g.setColour (Paleta::acento.withAlpha (0.6f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 14.0f, 2.0f);

    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawFittedText ("Escolha um pedal", areaTitulo.reduced (8, 0), juce::Justification::centredLeft, 1, 0.7f);

    for (size_t k = 0; k < areasAba.size() && k < abas.size(); ++k)
    {
        const auto a = areasAba[k].toFloat();
        const bool sel = (int) k == abaAtual;
        int livres = 0;
        for (int i = 0; i < dono.board.size(); ++i)
            if (! dono.board.montado (i) && dono.board.pedal (i).categoria() == abas[k]) ++livres;
        g.setColour (sel ? Paleta::acento : juce::Colour (0xff23262d));
        g.fillRoundedRectangle (a, 8.0f);
        g.setColour (sel ? juce::Colour (0xff17181b) : (livres > 0 ? Paleta::texto : Paleta::textoSec.withAlpha (0.5f)));
        g.setFont (juce::FontOptions (juce::jlimit (11.0f, 16.0f, a.getHeight() * 0.42f), juce::Font::bold));
        g.drawFittedText (nomeCategoria (abas[k]) + " (" + juce::String (livres) + ")", a.reduced (4.0f, 2.0f).toNearestInt(),
                          juce::Justification::centred, 2, 0.6f);
    }

    if (itens.empty())
    {
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (dono.board.cheia() ? utf8 ("A pedaleira está cheia (") + juce::String (PedalBoard::kMaxMontados)
                                                   + utf8 (" pedais). Tire um pedal para colocar outro.")
                                             : utf8 ("Todos os pedais desta família já estão na pedaleira."),
                          getLocalBounds().reduced (20), juce::Justification::centred, 3);
        return;
    }

    for (auto& it : itens)
    {
        auto& fx = dono.board.pedal (it.idx);
        const auto cor = juce::Colour (0xff2a2d34);
        auto r = it.area.toFloat();
        const bool tocando = it.idx == idxApertado;

        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (r.translated (0.0f, 3.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient ((tocando ? cor.brighter (0.4f) : cor.brighter (0.15f)), 0.0f, r.getY(),
                                                 cor.darker (0.35f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 1.2f);

        // miniatura do pedal à esquerda
        const auto& v = visualDe (fx);
        const float mh = r.getHeight() - 10.0f;
        auto mini = juce::Rectangle<float> (mh * 0.66f, mh).withPosition (r.getX() + 8.0f, r.getY() + 5.0f);
        desenharMiniatura (g, fx, mini, true);
        const float rc = mini.getWidth() * 0.5f - 6.0f;

        auto txt = r.withTrimmedLeft (rc * 2.0f + 22.0f).withTrimmedRight (26.0f).reduced (4.0f, 4.0f);
        const auto corTxt = cor.getPerceivedBrightness() > 0.62f ? juce::Colour (0xff17181b) : juce::Colours::white;
        g.setColour (corTxt);
        g.setFont (juce::FontOptions (juce::jlimit (14.0f, 19.0f, r.getHeight() * 0.3f), juce::Font::bold));
        g.drawFittedText (utf8 (fx.nome()), txt.removeFromTop (txt.getHeight() * 0.6f).toNearestInt(),
                          juce::Justification::bottomLeft, 1, 0.7f);
        g.setColour (corTxt.withAlpha (0.75f));
        g.setFont (juce::FontOptions (juce::jlimit (11.0f, 14.0f, r.getHeight() * 0.16f)));
        g.drawFittedText (descricaoPedal (fx), txt.toNearestInt(), juce::Justification::topLeft, 2, 0.8f);

        // "+" no canto
        g.setColour (corTxt.withAlpha (0.85f));
        const auto pm = juce::Point<float> (r.getRight() - 16.0f, r.getY() + 16.0f);
        g.fillRect (juce::Rectangle<float> (12.0f, 2.5f).withCentre (pm));
        g.fillRect (juce::Rectangle<float> (2.5f, 12.0f).withCentre (pm));
    }
}

int CadeiaPedais::Gaveta::itemEm (juce::Point<int> p) const
{
    for (auto& it : itens) if (it.area.contains (p)) return it.idx;
    return -1;
}

void CadeiaPedais::Gaveta::mouseDown (const juce::MouseEvent& e)
{
    abaApertada = -1;
    for (size_t k = 0; k < areasAba.size(); ++k)
        if (areasAba[k].contains (e.getPosition())) abaApertada = (int) k;
    idxApertado = abaApertada >= 0 ? -1 : itemEm (e.getPosition());
    repaint();
}

void CadeiaPedais::Gaveta::mouseUp (const juce::MouseEvent& e)
{
    if (abaApertada >= 0)
    {
        const int k = abaApertada;
        abaApertada = -1;
        if ((size_t) k < areasAba.size() && areasAba[(size_t) k].contains (e.getPosition()))
        {
            abaAtual = k;
            preencher();
            resized();
            repaint();
        }
        return;
    }
    const int idx = idxApertado;
    idxApertado = -1;
    repaint();
    if (idx < 0 || ! e.mouseWasClicked() || itemEm (e.getPosition()) != idx) return;
    setVisible (false);
    dono.montarPedal (idx);
}

juce::Rectangle<int> CadeiaPedais::areaGuia (const juce::String& id) const
{
    if (id == "adicionar") return addBtn != nullptr && addBtn->isVisible() ? addBtn->getBounds() : juce::Rectangle<int>();
    if (id == "case") return areaCase;
    if (id.startsWith ("pedal"))
    {
        const int i = id.substring (5).getIntValue();
        if (i >= 0 && i < tiles.size() && tiles[i]->isVisible()) return tiles[i]->getBounds();
    }
    return {};
}

void CadeiaPedais::abrirMenuPedal (int idx)
{
    auto& fx = board.pedal (idx);
    const auto pos = std::find (ordemVisual.begin(), ordemVisual.end(), idx) - ordemVisual.begin();
    juce::PopupMenu menu;
    menu.addSectionHeader (utf8 (fx.nome()));
    auto* looper = dynamic_cast<Looper*> (&fx);
    if (looper != nullptr)
    {
        menu.addItem (10, "Gravar / tocar / sobrepor");
        menu.addItem (11, "Parar", looper->getEstado() != Looper::Vazio);
        menu.addItem (12, "Desfazer camada", looper->getEstado() != Looper::Vazio);
        menu.addColouredItem (13, "Apagar loop", Paleta::perigo, looper->getEstado() != Looper::Vazio);
        menu.addSeparator();
    }
    else
        menu.addItem (1, fx.ligado.load() ? "Desligar" : "Ligar");
    menu.addItem (2, "Ajustar");
    menu.addItem (3, utf8 ("Mover para trás (antes)"), pos > 0);
    menu.addItem (4, utf8 ("Mover para frente (depois)"), pos + 1 < (juce::int64) ordemVisual.size());
    menu.addSeparator();
    menu.addColouredItem (5, "Tirar da pedaleira", Paleta::perigo);

    juce::Component::SafePointer<CadeiaPedais> seguro (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (tiles[idx]),
        [seguro, idx] (int r)
        {
            if (seguro == nullptr) return;
            switch (r)
            {
                case 1: case 10: seguro->alternar (idx); break;
                case 11: case 12: case 13:
                    if (auto* lp = dynamic_cast<Looper*> (&seguro->board.pedal (idx)))
                        lp->comandar (r == 11 ? Looper::Parar : r == 12 ? Looper::Desfazer : Looper::Limpar);
                    break;
                case 2: if (seguro->onSelecionar) seguro->onSelecionar (idx); break;
                case 3: seguro->mover (idx, -1); break;
                case 4: seguro->mover (idx, +1); break;
                case 5:
                    seguro->board.desmontar (idx);
                    seguro->atualizarOrdem();
                    if (seguro->onMontagemMudou) seguro->onMontagemMudou (-1);
                    break;
                default: break;
            }
        });
}
} // namespace ped
