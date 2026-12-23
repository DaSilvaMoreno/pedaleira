#include "PedalPanel.h"
#include "PedalVisual.h"
#include "../dsp/Extras2.h"
#include "../dsp/AmpCab.h"

namespace ped
{
static juce::Colour textoSobre (juce::Colour fundo)
{
    return fundo.getPerceivedBrightness() > 0.62f ? juce::Colour (0xff17181b) : juce::Colours::white;
}

static juce::Colour corDesligada (juce::Colour c) { return c.withMultipliedSaturation (0.35f).darker (0.6f); }

//==============================================================================
Seletor::Seletor (Effect& e, int param, juce::Colour c) : fx (e), k (param), cor (c)
{
    const auto& info = fx.paramInfo (k);
    for (int i = 0; i <= (int) info.max; ++i)
        opcoes.add (utf8 (info.escolhas[i]));
    setTitle (utf8 (info.nome));
}

int Seletor::opcaoEm (float x) const
{
    const int n = juce::jmax (1, opcoes.size());
    return juce::jlimit (0, n - 1, (int) (x / ((float) getWidth() / (float) n)));
}

void Seletor::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff0c0d10));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Paleta::borda);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    const int n = opcoes.size();
    if (n == 0) return;
    const int sel = (int) std::lround (fx.getParam (k));
    if (n > 4)
    {
        // muitas opções: mostra a escolhida e abre uma lista ao tocar
        auto seg = r.reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (cor.brighter (0.15f), 0.0f, seg.getY(), cor.darker (0.2f), 0.0f, seg.getBottom(), false));
        g.fillRoundedRectangle (seg, 8.0f);
        g.setColour (textoSobre (cor));
        g.setFont (juce::FontOptions (juce::jlimit (13.0f, 17.0f, r.getHeight() * 0.38f), juce::Font::bold));
        g.drawFittedText (opcoes[juce::jlimit (0, n - 1, sel)], seg.toNearestInt().reduced (12, 2).withTrimmedRight (20),
                          juce::Justification::centredLeft, 1, 0.7f);
        juce::Path seta;
        const float sx = seg.getRight() - 18.0f, sy = seg.getCentreY();
        seta.addTriangle (sx - 6.0f, sy - 3.0f, sx + 6.0f, sy - 3.0f, sx, sy + 4.0f);
        g.fillPath (seta);
        return;
    }
    const float sw = r.getWidth() / (float) n;
    g.setFont (juce::FontOptions (juce::jlimit (13.0f, 17.0f, r.getHeight() * 0.38f), juce::Font::bold));
    for (int i = 0; i < n; ++i)
    {
        auto seg = juce::Rectangle<float> (r.getX() + (float) i * sw, r.getY(), sw, r.getHeight()).reduced (3.0f);
        if (i == sel)
        {
            g.setGradientFill (juce::ColourGradient (cor.brighter (0.15f), 0.0f, seg.getY(), cor.darker (0.2f), 0.0f, seg.getBottom(), false));
            g.fillRoundedRectangle (seg, 8.0f);
            g.setColour (textoSobre (cor));
        }
        else
        {
            if (i > 0 && i - 1 != sel)
            {
                g.setColour (Paleta::borda.withAlpha (0.6f));
                g.fillRect (juce::Rectangle<float> (seg.getX() - 3.0f, seg.getY() + 8.0f, 1.0f, seg.getHeight() - 16.0f));
            }
            g.setColour (Paleta::textoSec);
        }
        g.drawFittedText (opcoes[i], seg.toNearestInt().reduced (4, 2), juce::Justification::centred, 2, 0.7f);
    }
}

void Seletor::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked()) return;
    if (opcoes.size() > 4)
    {
        juce::PopupMenu menu;
        const int sel = (int) std::lround (fx.getParam (k));
        for (int i = 0; i < opcoes.size(); ++i) menu.addItem (i + 1, opcoes[i], true, i == sel);
        juce::Component::SafePointer<Seletor> seguro (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [seguro] (int r) { if (seguro != nullptr && r > 0) { seguro->fx.setParam (seguro->k, (float) (r - 1)); seguro->repaint(); } });
        return;
    }
    fx.setParam (k, (float) opcaoEm (e.position.x));
    repaint();
}

//==============================================================================
ControleParam::ControleParam (Effect& e, int param, juce::Colour cor, bool f) : fx (e), k (param), fader (f)
{
    const ParamInfo* info = &fx.paramInfo (k);
    slider.setSliderStyle (fader ? juce::Slider::LinearVertical : juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 90, 26);   // só leitura: não abre teclado
    slider.setColour (juce::Slider::rotarySliderFillColourId, cor);
    slider.setRange (info->min, info->max, 0.0);
    if (info->skewCentre > 0.0f) slider.setSkewFactorFromMidPoint (info->skewCentre);
    slider.textFromValueFunction = [info] (double v) { return formatarValor ((float) v, *info); };
    slider.setDoubleClickReturnValue (true, info->def);               // duplo toque volta ao padrão
    slider.setMouseDragSensitivity (240);
    slider.setScrollWheelEnabled (true);
    slider.setValue (fx.getParam (k), juce::dontSendNotification);
    slider.updateText();
    slider.onValueChange = [this] { fx.setParam (k, (float) slider.getValue()); };
    slider.setTitle (utf8 (info->nome));
    addAndMakeVisible (slider);
}

void ControleParam::sincronizar()
{
    if (! slider.isMouseButtonDown())
        slider.setValue (fx.getParam (k), juce::dontSendNotification);
}

void ControleParam::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (22);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, r.getWidth(), 26);
    slider.setBounds (r);
}

void ControleParam::paint (juce::Graphics& g)
{
    auto nome = utf8 (fx.paramInfo (k).nome);
    if (fader && nome.isNotEmpty() && juce::CharacterFunctions::isDigit (nome[0])) nome << " Hz";
    g.setColour (Paleta::texto.withAlpha (0.85f));
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawFittedText (nome, getLocalBounds().removeFromTop (22), juce::Justification::centred, 1, 0.7f);
}

//==============================================================================
PainelPedal::PainelPedal (Effect& e, std::function<void()> carregarIR)
    : fx (e), cab (dynamic_cast<Cabinet*> (&e)), cor (corPedal (e))
{
    chaveBtn.setClickingTogglesState (true);
    chaveBtn.setColour (juce::TextButton::buttonOnColourId, cor);
    chaveBtn.setColour (juce::TextButton::textColourOnId, textoSobre (cor));
    chaveBtn.setColour (juce::TextButton::buttonColourId, Paleta::painel2);
    chaveBtn.setColour (juce::TextButton::textColourOffId, Paleta::textoSec);
    chaveBtn.onClick = [this]
    {
        fx.ligado = chaveBtn.getToggleState();
        ultimoLigado = fx.ligado.load();
        atualizarChave();
    };
    addAndMakeVisible (chaveBtn);

    const bool eq = std::string (fx.id()) == "eq";
    for (int k = 0; k < fx.numParams(); ++k)
    {
        const auto& info = fx.paramInfo (k);
        if (info.escolhas != nullptr)
        {
            addAndMakeVisible (seletores.add (new Seletor (fx, k, cor)));
            nomesSeletores.add (utf8 (info.nome));
        }
        else
            addAndMakeVisible (controles.add (new ControleParam (fx, k, cor, eq)));
    }

    if (cab != nullptr)
    {
        irBtn.onClick = [carregarIR] { if (carregarIR) carregarIR(); };
        modeloBtn.onClick = [this] { cab->usarModelo(); ultimoIR = textoIR(); repaint(); };
        addAndMakeVisible (irBtn);
        addAndMakeVisible (modeloBtn);
        ultimoIR = textoIR();
    }

    // ações: looper (gravar/parar/desfazer/apagar) e tap tempo nos pedais de tempo
    if (auto* lp = dynamic_cast<Looper*> (&fx))
    {
        legendaAcoes = "Looper";
        const std::pair<const char*, Looper::Comando> cmds[] = { { "Gravar / tocar", Looper::Pisar }, { "Parar", Looper::Parar },
                                                                 { "Desfazer", Looper::Desfazer }, { "Apagar", Looper::Limpar } };
        for (auto& c : cmds)
        {
            auto* b = acoes.add (new juce::TextButton (utf8 (c.first)));
            const auto cmd = c.second;
            b->onClick = [lp, cmd] { lp->ligado = true; lp->comandar (cmd); };
            addAndMakeVisible (b);
        }
    }
    else
    {
        for (int k = 0; k < fx.numParams(); ++k)
        {
            const std::string id = fx.paramInfo (k).id;
            if (id == "time" || id == "bpm") { paramTempo = k; break; }
        }
        if (paramTempo >= 0)
        {
            legendaAcoes = utf8 ("Tap tempo (toque no ritmo)");
            auto* b = acoes.add (new juce::TextButton ("TAP"));
            b->setColour (juce::TextButton::buttonColourId, Paleta::acento);
            b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
            b->onClick = [this] { tap(); };
            addAndMakeVisible (b);
        }
    }

    ultimoLigado = fx.ligado.load();
    atualizarChave();
}

void PainelPedal::tap()
{
    const double agora = juce::Time::getMillisecondCounterHiRes();
    if (! taps.empty() && agora - taps.back() > 2000.0) taps.clear();
    taps.push_back (agora);
    if (taps.size() > 5) taps.erase (taps.begin());
    if (taps.size() < 2 || paramTempo < 0) return;
    const double ms = (taps.back() - taps.front()) / (double) (taps.size() - 1);
    const auto& in = fx.paramInfo (paramTempo);
    const float v = std::string (in.id) == "bpm" ? (float) (60000.0 / ms) : (float) ms;
    fx.setParam (paramTempo, juce::jlimit (in.min, in.max, v));
    for (auto* c : controles) c->sincronizar();
}

void PainelPedal::setOnFechar (std::function<void()> f)
{
    onFechar = std::move (f);
    fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
    addChildComponent (fecharBtn);
}

juce::Rectangle<int> PainelPedal::areaGuia (const juce::String& id) const
{
    auto se = [] (const juce::Component& c) { return c.isVisible() ? c.getBounds() : juce::Rectangle<int>(); };
    if (id == "chave")  return se (chaveBtn);
    if (id == "midi")   return se (midiBtn);
    if (id == "voltar") return se (fecharBtn);
    if (id == "ir")     return se (irBtn);
    if (id == "knobs")  return areaFace;
    if (id == "knob0")  return controles.isEmpty() ? juce::Rectangle<int>() : controles[0]->getBounds();
    return {};
}

void PainelPedal::setOnMidi (std::function<void()> f)
{
    onMidi = std::move (f);
    midiBtn.setTitle (utf8 ("Mapear este pedal num controlador MIDI"));
    midiBtn.onClick = [this] { if (onMidi) onMidi(); };
    addAndMakeVisible (midiBtn);
    resized();
}

void PainelPedal::mostrarFechar (bool v)
{
    if (fecharBtn.isVisible() == v) return;
    fecharBtn.setVisible (v);
    resized();
    repaint();
}

juce::String PainelPedal::textoIR() const
{
    if (cab == nullptr) return {};
    const auto nome = cab->getNomeIR();
    if (nome.isEmpty()) return utf8 ("Usando o modelo interno de caixa");
    return "IR: " + nome + (cab->irPronto() ? juce::String() : utf8 (" (carregando...)"));
}

void PainelPedal::atualizarChave()
{
    const bool on = fx.ligado.load();
    chaveBtn.setToggleState (on, juce::dontSendNotification);
    chaveBtn.setButtonText (on ? "LIGADO" : "DESLIGADO");
    repaint();
}

void PainelPedal::atualizarEstado()
{
    for (auto* c : controles) c->sincronizar();   // ex.: pedal de expressão movendo um knob
    if (fx.ligado.load() != ultimoLigado)
    {
        ultimoLigado = fx.ligado.load();
        atualizarChave();
    }
    if (auto* lp = dynamic_cast<Looper*> (&fx))
    {
        const int e = (int) lp->getEstado() * 10000 + (int) (lp->duracaoSeg() * 10.0f);
        if (e != ultimoEstadoLooper) { ultimoEstadoLooper = e; repaint (areaLegAcoes); }
    }
    if (cab != nullptr && textoIR() != ultimoIR)
    {
        ultimoIR = textoIR();
        repaint();
    }
}

void PainelPedal::resized()
{
    auto r = getLocalBounds().reduced (8);
    const bool compacto = getHeight() < 260;
    cabecalhoLateral = compacto && getWidth() > getHeight() * 2;
    if (cabecalhoLateral)
    {
        // pouca altura: o cabeçalho vira coluna e a face dos knobs usa a altura toda
        areaCabecalho = r.removeFromLeft (juce::jlimit (150, 210, getWidth() / 6));
        auto c = areaCabecalho;
        chaveBtn.setBounds (c.removeFromBottom (52).reduced (4));
        if (fecharBtn.isVisible()) fecharBtn.setBounds (c.removeFromTop (52).reduced (4));
        if (midiBtn.isVisible()) midiBtn.setBounds (c.removeFromBottom (46).reduced (4));
        r.removeFromLeft (6);
    }
    else
    {
        areaCabecalho = r.removeFromTop (compacto ? 46 : 58);
        auto c = areaCabecalho;
        // tela estreita (retrato): botões menores para o nome do pedal caber inteiro
        const int w = c.getWidth() < 520 ? juce::jlimit (92, 170, c.getWidth() / 4) : juce::jlimit (120, 170, c.getWidth() * 2 / 5);
        chaveBtn.setBounds (c.removeFromRight (w).withSizeKeepingCentre (w, 44).reduced (4, 0));
        if (fecharBtn.isVisible()) fecharBtn.setBounds (c.removeFromRight (w).withSizeKeepingCentre (w, 44).reduced (4, 0));
        if (midiBtn.isVisible())
        {
            const int wm = c.getWidth() < 300 ? 58 : 76;
            midiBtn.setBounds (c.removeFromRight (wm).withSizeKeepingCentre (wm, 44).reduced (4, 0));
        }
        r.removeFromTop (4);
    }
    areaFace = r;
    auto f = r.reduced (10, compacto ? 4 : 8);

    // seletores e linha do IR: em cima (retrato) ou numa coluna à esquerda (paisagem)
    legendas.clear();
    const int nLinhas = seletores.size() + (cab != nullptr ? 1 : 0) + (acoes.isEmpty() ? 0 : 1);
    const bool largo = nLinhas > 0 && controles.size() > 0 && f.getWidth() > f.getHeight() * 3 / 2;
    juce::Rectangle<int> coluna = largo ? f.removeFromLeft (juce::jlimit (180, 320, f.getWidth() / 3)) : juce::Rectangle<int>();
    auto& alvo = largo ? coluna : f;
    const int legH = 20, ctrlH = 46, gap = compacto ? 4 : 8;

    for (auto* s : seletores)
    {
        legendas.push_back (alvo.removeFromTop (legH));
        s->setBounds (alvo.removeFromTop (ctrlH));
        alvo.removeFromTop (gap);
    }
    if (cab != nullptr)
    {
        legendas.push_back (alvo.removeFromTop (legH));
        auto linha = alvo.removeFromTop (ctrlH);
        irBtn.setBounds (linha.removeFromLeft (linha.getWidth() / 2 - 4));
        linha.removeFromLeft (8);
        modeloBtn.setBounds (linha);
        alvo.removeFromTop (gap);
    }
    areaLegAcoes = {};
    if (! acoes.isEmpty())
    {
        areaLegAcoes = alvo.removeFromTop (legH);
        auto linha = alvo.removeFromTop (acoes.size() > 2 ? ctrlH * 2 + 6 : ctrlH);
        const int porLinha = acoes.size() > 2 ? 2 : acoes.size();
        const int bw = linha.getWidth() / porLinha;
        const int bh = acoes.size() > 2 ? ctrlH : linha.getHeight();
        for (int i = 0; i < acoes.size(); ++i)
            acoes[i]->setBounds (juce::Rectangle<int> (linha.getX() + (i % porLinha) * bw, linha.getY() + (i / porLinha) * (bh + 6), bw, bh).reduced (3, 0));
        alvo.removeFromTop (gap);
    }
    if (largo) f.removeFromLeft (12);

    // grade de knobs: escolhe o número de colunas que deixa o knob maior
    const int n = controles.size();
    if (n == 0 || f.isEmpty()) return;
    const int nomeH = 22, valorH = 26;
    int colunas = 1;
    if (controles[0]->eFader())
    {
        colunas = (f.getWidth() / n >= 40) ? n : (n + 1) / 2;
    }
    else
    {
        float melhor = -1.0f;
        for (int c = 1; c <= n; ++c)
        {
            const int linhas = (n + c - 1) / c;
            const float d = juce::jmin ((float) f.getWidth() / (float) c - 10.0f,
                                        (float) f.getHeight() / (float) linhas - (float) (nomeH + valorH + 6));
            if (d > melhor + 0.5f) { melhor = d; colunas = c; }
        }
    }
    const int linhas = (n + colunas - 1) / colunas;
    int cw = f.getWidth() / colunas, ch = f.getHeight() / linhas;
    if (! controles[0]->eFader())
    {
        const int d = juce::jmin (130, juce::jmin (cw - 10, ch - nomeH - valorH - 6));
        cw = juce::jmin (cw, d + 44);
        ch = juce::jmin (ch, d + nomeH + valorH + 14);
    }
    else
    {
        ch = juce::jmin (ch, 300);
    }

    const int y0 = f.getCentreY() - linhas * ch / 2;
    for (int i = 0; i < n; ++i)
    {
        const int lin = i / colunas, col = i % colunas;
        const int naLinha = (lin == linhas - 1) ? n - lin * colunas : colunas;
        const int x0 = f.getCentreX() - naLinha * cw / 2;
        controles[i]->setBounds (juce::Rectangle<int> (x0 + col * cw, y0 + lin * ch, cw, ch).reduced (2));
    }
}

void PainelPedal::paint (juce::Graphics& g)
{
    const bool on = fx.ligado.load();
    const auto c = on ? cor : corDesligada (cor);
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const float canto = 16.0f;

    // gabinete do pedal
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f), canto);
    g.setGradientFill (juce::ColourGradient (c.brighter (0.18f), 0.0f, r.getY(), c.darker (0.45f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, canto);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawRoundedRectangle (r.reduced (1.0f), canto, 1.5f);
    for (auto p : { r.getTopLeft() + juce::Point<float> (11.0f, 11.0f), r.getTopRight() + juce::Point<float> (-11.0f, 11.0f),
                    r.getBottomLeft() + juce::Point<float> (11.0f, -11.0f), r.getBottomRight() + juce::Point<float> (-11.0f, -11.0f) })
        desenharParafuso (g, p, 4.0f);

    // cabeçalho: LED + nome + categoria
    auto h = areaCabecalho.toFloat();
    if (cabecalhoLateral)
    {
        h.setBottom ((float) (midiBtn.isVisible() ? midiBtn.getY() : chaveBtn.getY()) - 4.0f);
        if (fecharBtn.isVisible()) h.setTop ((float) fecharBtn.getBottom() + 2.0f);
    }
    else
        h.setRight ((float) (midiBtn.isVisible() ? midiBtn.getX() : fecharBtn.isVisible() ? fecharBtn.getX() : chaveBtn.getX()) - 6.0f);
    h.removeFromLeft (14.0f);
    const float rl = 8.0f;
    auto led = juce::Rectangle<float> (rl * 2.0f, rl * 2.0f).withCentre ({ h.getX() + rl, h.getCentreY() });
    if (on)
    {
        g.setColour (Paleta::ledLigado.withAlpha (0.3f));
        g.fillEllipse (led.expanded (rl));
        g.setColour (Paleta::ledLigado);
        g.fillEllipse (led);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillEllipse (led.reduced (rl * 0.55f).translated (-2.0f, -2.0f));
    }
    else
    {
        g.setColour (Paleta::ledApagado);
        g.fillEllipse (led);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (led, 1.0f);
    }
    h.removeFromLeft (rl * 2.0f + 12.0f);

    const auto corTexto = on ? textoSobre (c) : juce::Colours::white.withAlpha (0.7f);
    const bool compacto = getHeight() < 260 && ! cabecalhoLateral;
    auto linhaNome = compacto ? h : h.removeFromTop (h.getHeight() * 0.62f);
    g.setColour (corTexto);
    g.setFont (juce::FontOptions (compacto ? 22.0f : 24.0f, juce::Font::bold));
    g.drawFittedText (utf8 (fx.nome()), linhaNome.toNearestInt(), compacto ? juce::Justification::centredLeft
                                                                         : juce::Justification::bottomLeft,
                      cabecalhoLateral ? 2 : 1, 0.7f);
    if (! compacto)
    {
        g.setColour (corTexto.withAlpha (0.75f));
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawFittedText (nomeCategoria (fx.categoria()).toUpperCase(), h.toNearestInt(), juce::Justification::topLeft, 1);
    }

    // painel frontal escuro onde ficam os controles
    auto face = areaFace.toFloat();
    g.setColour (juce::Colour (0xf0121418));
    g.fillRoundedRectangle (face, 12.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (face, 12.0f, 1.5f);
    g.setColour (c.withAlpha (0.5f));
    g.fillRoundedRectangle (face.withHeight (3.0f).reduced (14.0f, 0.0f), 1.5f);

    // legendas dos seletores e do IR
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    for (size_t i = 0; i < legendas.size(); ++i)
    {
        const bool eIR = (int) i >= seletores.size();
        g.setColour (eIR ? Paleta::acento : Paleta::textoSec);
        g.drawFittedText (eIR ? textoIR() : nomesSeletores[(int) i], legendas[i].reduced (2, 0),
                          juce::Justification::bottomLeft, 1, 0.7f);
    }
    if (! areaLegAcoes.isEmpty())
    {
        juce::String txt = legendaAcoes;
        if (auto* lp = dynamic_cast<Looper*> (&fx))
        {
            const char* est[] = { "vazio", "gravando", "tocando", "sobrepondo", "parado" };
            txt << " - " << est[juce::jlimit (0, 4, (int) lp->getEstado())];
            if (lp->duracaoSeg() > 0.0f) txt << " - " << juce::String (lp->duracaoSeg(), 1) << " s";
        }
        g.setColour (Paleta::acento);
        g.drawFittedText (txt, areaLegAcoes.reduced (2, 0), juce::Justification::bottomLeft, 1, 0.7f);
    }
}
} // namespace ped
