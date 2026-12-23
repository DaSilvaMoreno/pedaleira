#include "Manual.h"
#include "TelasExtras.h"
#include "PedalVisual.h"

namespace ped
{
static float escalaDaTela()
{
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) return (float) d->scale;
    return 1.0f;
}

static juce::Image novaImagem (int w, int h, float esc)
{
    return juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) w * esc)), juce::jmax (1, juce::roundToInt ((float) h * esc)), true);
}

//==============================================================================
ModoFoco::ModoFoco (PedalBoard& b, CadeiaPedais& c) : board (b), cadeia (c)
{
    for (auto* bt : { &antBtn, &proxBtn }) addAndMakeVisible (bt);
    antBtn.setTitle ("Pedal anterior");
    proxBtn.setTitle (utf8 ("Próximo pedal"));
    antBtn.onClick  = [this] { irPara (-1); };
    proxBtn.onClick = [this] { irPara (1); };
    atualizarOrdem();
}

ModoFoco::~ModoFoco() = default;

void ModoFoco::atualizarOrdem()
{
    ordem = board.getMontados();
    ligados.assign (ordem.size(), false);
    for (size_t i = 0; i < ordem.size(); ++i) ligados[i] = board.pedal (ordem[i]).ligado.load();
    if (std::find (ordem.begin(), ordem.end(), sel) == ordem.end()) sel = ordem.empty() ? -1 : ordem.front();
    montarGrande();
    faixaSuja = true;
    garantirVisivel();
    repaint();
}

void ModoFoco::setSelecionado (int idx)
{
    if (idx == sel && grande != nullptr) return;
    if (std::find (ordem.begin(), ordem.end(), idx) == ordem.end()) return;
    sel = idx;
    montarGrande();
    faixaSuja = true;
    garantirVisivel();
    repaint();
}

void ModoFoco::irPara (int delta)
{
    if (ordem.empty()) return;
    auto it = std::find (ordem.begin(), ordem.end(), sel);
    const int pos = it == ordem.end() ? 0 : (int) std::distance (ordem.begin(), it);
    const int novo = juce::jlimit (0, (int) ordem.size() - 1, pos + delta);
    if (onSelecionar) onSelecionar (ordem[(size_t) novo]);
    else setSelecionado (ordem[(size_t) novo]);
}

void ModoFoco::montarGrande()
{
    grande = nullptr;
    if (sel < 0) { resized(); return; }
    grande = std::make_unique<PedalTile> (board.pedal (sel), sel);
    const int idx = sel;
    grande->onAlternar = [this, idx] (int) { cadeia.alternar (idx); if (grande) grande->atualizarEstado(); };
    grande->onChave2   = [this, idx] (int) { cadeia.chave2 (idx);   if (grande) grande->atualizarEstado(); };
    grande->onSelecionar = [this, idx] (int) { if (onAbrirAjustes) onAbrirAjustes (idx); };
    addAndMakeVisible (*grande);
    resized();
}

void ModoFoco::atualizarEstados()
{
    if (grande != nullptr) grande->atualizarEstado();
    bool mudou = false;
    for (size_t i = 0; i < ordem.size(); ++i)
    {
        const bool l = board.pedal (ordem[i]).ligado.load();
        if (l != ligados[i]) { ligados[i] = l; mudou = true; }
    }
    if (mudou) { faixaSuja = true; repaint (areaFaixa); }
}

float ModoFoco::larguraConteudo() const { return larguraItem * (float) (ordem.size() + 1) + 40.0f; }

juce::Rectangle<float> ModoFoco::areaItem (int pos) const
{
    return { 20.0f + larguraItem * (float) pos - rolagem, 0.0f, larguraItem, (float) areaFaixa.getHeight() };
}

int ModoFoco::itemEm (juce::Point<float> p) const
{
    if (! areaFaixa.toFloat().contains (p)) return -1;
    p -= areaFaixa.getPosition().toFloat();
    for (int i = 0; i <= (int) ordem.size(); ++i)
        if (areaItem (i).contains (p)) return i;
    return -1;
}

void ModoFoco::garantirVisivel()
{
    if (areaFaixa.isEmpty()) return;
    auto it = std::find (ordem.begin(), ordem.end(), sel);
    const float maxRol = juce::jmax (0.0f, larguraConteudo() - (float) areaFaixa.getWidth());
    if (it != ordem.end())
    {
        const auto a = areaItem ((int) std::distance (ordem.begin(), it));
        if (a.getX() < 0.0f) rolagem += a.getX() - 10.0f;
        else if (a.getRight() > (float) areaFaixa.getWidth()) rolagem += a.getRight() - (float) areaFaixa.getWidth() + 10.0f;
    }
    rolagem = juce::jlimit (0.0f, maxRol, rolagem);
}

void ModoFoco::resized()
{
    auto r = getLocalBounds();
    const int hf = juce::jlimit (92, 150, r.getHeight() / 4);
    areaFaixa = r.removeFromTop (hf);
    areaPalco = r;
    larguraItem = (float) hf * 0.78f;
    faixaSuja = true;
    imgPalco = {};
    garantirVisivel();

    auto p = areaPalco.reduced (8, 10);
    areaPainel = {};
    if (comPainel)
    {
        // coluna do pedal (com as setas) à esquerda; o resto fica para o painel de ajustes
        const int col = juce::jlimit (220, p.getWidth() / 2, juce::roundToInt ((float) p.getHeight() * 0.68f) + 120);
        areaPainel = p.withTrimmedLeft (col + 8);
        p = p.withWidth (col);
        areaDica = {};
    }
    else
        areaDica = p.removeFromBottom (22);
    const int bw = comPainel ? 46 : juce::jlimit (44, 70, p.getWidth() / 9);
    antBtn.setBounds (p.removeFromLeft (bw).withSizeKeepingCentre (bw, juce::jmin (120, p.getHeight())));
    proxBtn.setBounds (p.removeFromRight (bw).withSizeKeepingCentre (bw, juce::jmin (120, p.getHeight())));
    antBtn.setVisible (ordem.size() > 1);
    proxBtn.setVisible (ordem.size() > 1);
    p.reduce (8, 0);

    if (grande != nullptr)
    {
        // proporção do pedal: caixa de som mais larga; pedal comum em pé (0,68)
        const auto& v = visualDe (grande->efeito());
        const float prop = eCaixaDeSom (v) ? 1.0f : (v.gab == Gabinete::Duplo || v.gab == Gabinete::Largo ? 0.8f : PedalTile::proporcao);
        float h = (float) p.getHeight(), w = h * prop;
        if (w > (float) p.getWidth()) { w = (float) p.getWidth(); h = w / prop; }
        grande->setBounds (juce::Rectangle<float> (w, h).withCentre (p.toFloat().getCentre()).toNearestInt());
    }
    repaint();
}

void ModoFoco::refazerFaixa()
{
    const float esc = escalaDaTela();
    imgFaixa = novaImagem (areaFaixa.getWidth(), areaFaixa.getHeight(), esc);
    juce::Graphics g (imgFaixa);
    g.addTransform (juce::AffineTransform::scale (esc));
    const auto f = juce::Rectangle<float> (0.0f, 0.0f, (float) areaFaixa.getWidth(), (float) areaFaixa.getHeight());

    // fundo: chapa escura com furinhos (grade de amplificador)
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23262d), 0.0f, 0.0f, juce::Colour (0xff15171b), 0.0f, f.getBottom(), false));
    g.fillRect (f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    for (float y = 5.0f; y < f.getBottom(); y += 9.0f)
        for (float x = (std::fmod (y, 18.0f) < 9.0f ? 4.0f : 8.5f); x < f.getRight(); x += 9.0f)
            g.fillEllipse (x, y, 3.0f, 3.0f);
    g.setColour (Paleta::borda);
    g.fillRect (f.withTop (f.getBottom() - 1.0f));

    const float nomeH = juce::jlimit (14.0f, 20.0f, f.getHeight() * 0.16f);
    const float yLinha = nomeH + (f.getHeight() - nomeH) * 0.5f;

    // linha do sinal (IN → ... → OUT) com setas entre os pedais
    const float x0 = 20.0f - rolagem, x1 = 20.0f + larguraItem * (float) ordem.size() - rolagem;
    g.setColour (Paleta::acento.withAlpha (0.9f));
    g.fillRect (juce::jmax (0.0f, x0 - 20.0f), yLinha - 1.5f, juce::jmin (f.getWidth(), x1 + 10.0f) - juce::jmax (0.0f, x0 - 20.0f), 3.0f);
    for (int i = 0; i <= (int) ordem.size(); ++i)
    {
        const float xa = 20.0f + larguraItem * (float) i - rolagem + 2.0f;
        juce::Path seta;
        seta.addTriangle (xa - 7.0f, yLinha - 6.0f, xa - 7.0f, yLinha + 6.0f, xa + 3.0f, yLinha);
        g.fillPath (seta);
    }

    for (size_t i = 0; i < ordem.size(); ++i)
    {
        const auto a = areaItem ((int) i);
        if (a.getRight() < 0.0f || a.getX() > f.getWidth()) continue;
        auto& fx = board.pedal (ordem[i]);
        const bool on = ligados[i];
        auto corpo = a.reduced (larguraItem * 0.13f, 0.0f).withTrimmedTop (nomeH + 4.0f).withTrimmedBottom (6.0f);
        auto mini = juce::Rectangle<float> (juce::jmin (corpo.getWidth(), corpo.getHeight() * 0.66f), corpo.getHeight()).withCentre (corpo.getCentre());
        if (ordem[i] == sel)
        {
            g.setColour (Paleta::acento.withAlpha (0.18f));
            g.fillRoundedRectangle (a.reduced (3.0f, 1.0f), 8.0f);
            g.setColour (Paleta::acento);
            g.drawRoundedRectangle (a.reduced (3.0f, 1.0f), 8.0f, 2.0f);
        }
        desenharMiniatura (g, fx, mini, on);
        if (! on)
        {
            g.setColour (juce::Colours::black.withAlpha (0.42f));
            g.fillRoundedRectangle (mini.expanded (2.0f), 4.0f);
        }
        g.setColour (ordem[i] == sel ? Paleta::acento : (on ? Paleta::texto : Paleta::textoSec));
        g.setFont (juce::FontOptions (juce::jlimit (10.0f, 14.0f, nomeH * 0.78f), juce::Font::bold));
        g.drawFittedText (rotuloPedal (fx), a.withHeight (nomeH).reduced (2.0f, 0.0f).translated (0.0f, 2.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }

    // "+" no fim
    const auto a = areaItem ((int) ordem.size()).reduced (larguraItem * 0.2f, 0.0f).withTrimmedTop (nomeH + 8.0f).withTrimmedBottom (10.0f);
    g.setColour (Paleta::fundo.withAlpha (0.85f));
    g.fillRoundedRectangle (a, 8.0f);
    g.setColour (Paleta::acento);
    const float dash[] = { 5.0f, 4.0f };
    juce::Path borda; borda.addRoundedRectangle (a, 8.0f);
    juce::Path tracejada; juce::PathStrokeType (1.6f).createDashedStroke (tracejada, borda, dash, 2);
    g.fillPath (tracejada);
    const float c = juce::jmin (a.getWidth(), a.getHeight()) * 0.32f;
    g.fillRect (juce::Rectangle<float> (c, c * 0.2f).withCentre (a.getCentre()));
    g.fillRect (juce::Rectangle<float> (c * 0.2f, c).withCentre (a.getCentre()));
    faixaSuja = false;
}

void ModoFoco::paint (juce::Graphics& g)
{
    if (imgPalco.isNull())
    {
        // palco: fundo escuro com luz de cima (cache: os pedais repintam por cima dele o tempo todo)
        const float esc = escalaDaTela();
        imgPalco = novaImagem (areaPalco.getWidth(), areaPalco.getHeight(), esc);
        juce::Graphics gp (imgPalco);
        gp.addTransform (juce::AffineTransform::scale (esc));
        const auto p = juce::Rectangle<float> (0.0f, 0.0f, (float) areaPalco.getWidth(), (float) areaPalco.getHeight());
        gp.setColour (juce::Colour (0xff0d0e11));
        gp.fillRect (p);
        gp.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2f38).withAlpha (0.85f), p.getCentreX(), 0.0f,
                                                  juce::Colour (0x000d0e11), p.getCentreX(), p.getHeight() * 0.95f, true));
        gp.fillRect (p);
        gp.setColour (juce::Colours::black.withAlpha (0.35f));
        for (float y = 6.0f; y < p.getBottom(); y += 12.0f)
            for (float x = (std::fmod (y, 24.0f) < 12.0f ? 6.0f : 12.0f); x < p.getRight(); x += 12.0f)
                gp.fillEllipse (x, y, 3.0f, 3.0f);
    }
    desenharCache (g, imgPalco, areaPalco);
    if (faixaSuja || imgFaixa.isNull()) refazerFaixa();
    desenharCache (g, imgFaixa, areaFaixa);

    if (ordem.empty())
    {
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (18.0f));
        g.drawFittedText (textoApp ("Nenhum pedal na pedaleira. Toque no + para adicionar."), areaPalco.reduced (20), juce::Justification::centred, 3);
        return;
    }
    if (areaDica.isEmpty()) return;
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (13.0f));
    g.drawFittedText (textoApp ("Toque no pedal para ver todos os ajustes  ·  pise na chave para ligar/desligar"),
                      areaDica, juce::Justification::centred, 1, 0.7f);
}

void ModoFoco::mouseDown (const juce::MouseEvent& e)
{
    tocouFaixa = areaFaixa.contains (e.getPosition());
    rolando = false;
    rolagemInicio = rolagem;
}

void ModoFoco::mouseDrag (const juce::MouseEvent& e)
{
    if (! tocouFaixa) return;
    if (! rolando && std::abs (e.getDistanceFromDragStartX()) > 10) rolando = true;
    if (! rolando) return;
    const float maxRol = juce::jmax (0.0f, larguraConteudo() - (float) areaFaixa.getWidth());
    rolagem = juce::jlimit (0.0f, maxRol, rolagemInicio - (float) e.getDistanceFromDragStartX());
    faixaSuja = true;
    repaint (areaFaixa);
}

void ModoFoco::mouseUp (const juce::MouseEvent& e)
{
    if (! tocouFaixa || rolando) return;
    const int pos = itemEm (e.position);
    if (pos < 0) return;
    if (pos == (int) ordem.size()) { if (onAdicionar) onAdicionar(); return; }
    if (onSelecionar) onSelecionar (ordem[(size_t) pos]);
    else setSelecionado (ordem[(size_t) pos]);
}

//==============================================================================
TelaPresets::TelaPresets (Presets& p, PedalBoard& b) : presets (p), board (b)
{
    setOpaque (true);
    addAndMakeVisible (fecharBtn);
    addAndMakeVisible (salvarBtn);
    salvarBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento);
    salvarBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
    fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
    salvarBtn.onClick = [this] { if (onSalvarAtual) onSalvarAtual(); };
    addChildComponent (importarBtn);
    importarBtn.setTitle (utf8 ("Importar um preset recebido (arquivo .json)"));
    importarBtn.onClick = [this] { if (onImportar) onImportar(); };
    addChildComponent (addRepBtn);
    addRepBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento);
    addRepBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
    addRepBtn.onClick = [this] { menuAdicionarRepertorio(); };
    addChildComponent (mapearRepBtn);
    mapearRepBtn.setTitle (utf8 ("Escolher os botões do pedal MIDI que trocam de preset"));
    mapearRepBtn.onClick = [this] { if (onMapearMidi) onMapearMidi(); };
}

void TelaPresets::mostrarAba (int a)
{
    aba = juce::jlimit (0, kAbaRepertorio, a);
    rolagem = 0.0f;
    recarregar();
}

juce::Rectangle<int> TelaPresets::areaGuia (const juce::String& id) const
{
    auto se = [] (const juce::Component& c) { return c.isVisible() ? c.getBounds() : juce::Rectangle<int>(); };
    if (id == "abas" && ! areasAba.empty()) return areasAba.front().getUnion (areasAba.back());
    if (id.startsWith ("aba"))
    {
        const int k = id.substring (3).getIntValue();
        return k >= 0 && k < (int) areasAba.size() ? areasAba[(size_t) k] : juce::Rectangle<int>();
    }
    if (id == "cartao0")
    {
        if (! cartoes.empty()) return (cartoes.front().area + areaLista.getPosition()).getIntersection (areaLista);
        if (! linhasRep.empty()) return (linhasRep.front().area + areaLista.getPosition()).getIntersection (areaLista);
        return areaLista;
    }
    if (id == "salvar")       return se (salvarBtn);
    if (id == "fechar")       return se (fecharBtn);
    if (id == "importar")     return se (importarBtn);
    if (id == "adicionarRep") return se (addRepBtn);
    if (id == "pedalMidi")    return se (mapearRepBtn);
    return {};
}

void TelaPresets::abrirRepertorio()
{
    aba = kAbaRepertorio;
    rolagem = 0.0f;
    recarregar();
}

// Menu em etapas para toque: submenus do JUCE só abrem segurando o dedo, então cada escolha abre o próximo menu.
static void mostrarMenuToque (juce::PopupMenu& menu, juce::Component* alvo, std::function<void (int)> aoEscolher)
{
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (alvo).withStandardItemHeight (44)
                            .withMinimumWidth (alvo != nullptr ? juce::jmax (220, alvo->getWidth()) : 220),
                        [f = std::move (aoEscolher)] (int r) { if (r > 0) f (r); });
}

void TelaPresets::menuAdicionarRepertorio()
{
    // 1º toque: o grupo; 2º: o preset. Os que já estão no repertório aparecem marcados (dá para repetir).
    juce::PopupMenu grupos;
    grupos.addSectionHeader (utf8 ("Adicionar ao repertório"));
    grupos.addItem (1, "Guitarra");
    grupos.addItem (2, "Baixo");
    grupos.addItem (3, utf8 ("Violão"));
    bool temMeus = false;
    for (auto& it : presets.lista()) temMeus = temMeus || ! it.fabrica;
    grupos.addItem (4, "Meus presets", temMeus);
    juce::Component::SafePointer<TelaPresets> seguro (this);
    mostrarMenuToque (grupos, &addRepBtn, [seguro] (int g)
    {
        if (seguro == nullptr) return;
        auto& ps = seguro->presets;
        const auto dentro = ps.indicesRepertorio();
        static const Presets::Perfil perfis[] = { Presets::Perfil::Guitarra, Presets::Perfil::Baixo, Presets::Perfil::Violao };
        juce::PopupMenu menu;
        for (int i = 0; i < ps.lista().size(); ++i)
        {
            const auto& it = ps.lista()[i];
            const bool doGrupo = g == 4 ? ! it.fabrica : (it.fabrica && it.perfil == perfis[g - 1]);
            if (doGrupo) menu.addItem (i + 1, it.nome, true, std::find (dentro.begin(), dentro.end(), i) != dentro.end());
        }
        mostrarMenuToque (menu, &seguro->addRepBtn, [seguro] (int r)
                        {
                            if (seguro == nullptr) return;
                            seguro->presets.adicionarAoRepertorio (r - 1);
                            seguro->recarregar();
                            // rola até o fim: o preset novo entra no final da lista
                            seguro->rolagem = juce::jmax (0.0f, seguro->alturaConteudo - (float) seguro->areaLista.getHeight());
                            seguro->repaint();
                        });
    });
}

void TelaPresets::montarRepertorio()
{
    linhasRep.clear();
    auto cheia = areaListaCheia;
    auto topo = cheia.removeFromTop (54).withTrimmedBottom (10);
    addRepBtn.setBounds (topo.removeFromLeft (juce::jmin (200, topo.getWidth() / 2)));
    topo.removeFromLeft (8);
    mapearRepBtn.setBounds (topo.removeFromLeft (juce::jmin (160, topo.getWidth())));
    areaDicaRep = cheia.removeFromTop (40);
    areaLista = cheia;
    const int lh = 64, gap = 8;
    const int w = juce::jmin (areaLista.getWidth(), 900);
    for (int k = 0; k < presets.repertorio.size(); ++k)
    {
        LinhaRep l;
        l.pos = k;
        l.i = presets.indiceDe (presets.repertorio[k]);
        l.area = { 0, k * (lh + gap), w, lh };
        auto b = l.area.reduced (10, 10);
        const int bw = w < 520 ? 46 : 56;
        l.btnTirar = b.removeFromRight (w < 520 ? 64 : 80);
        b.removeFromRight (6);
        l.btnDesce = b.removeFromRight (bw);
        b.removeFromRight (6);
        l.btnSobe = b.removeFromRight (bw);
        linhasRep.push_back (l);
    }
    alturaConteudo = (float) (presets.repertorio.size() * (lh + gap));
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagem);
}

void TelaPresets::paintRepertorio (juce::Graphics& g)
{
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText (utf8 ("Os presets do show, na ordem. Com presets aqui, o pedal MIDI (próximo/anterior) passa só por eles, "
                            "e o Program Change 0 é o primeiro da lista."),
                      areaDicaRep, juce::Justification::topLeft, 2, 0.8f);

    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (areaLista);
    if (linhasRep.empty())
    {
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (textoApp ("Repertório vazio. Toque em \"Adicionar preset\" e monte a ordem das músicas. "
                                "Sem repertório, o pedal MIDI passa pelos presets do instrumento atual."),
                          areaLista.reduced (20), juce::Justification::centredTop, 3);
        return;
    }
    const auto origem = areaLista.getPosition().toFloat() - juce::Point<float> (0.0f, rolagem);
    for (auto& l : linhasRep)
    {
        const auto a = l.area.toFloat() + origem;
        if (a.getBottom() < (float) areaLista.getY() || a.getY() > (float) areaLista.getBottom()) continue;
        const bool existe = l.i >= 0;
        const bool atual = existe && presets.lista()[l.i].nome == presets.nomeAtual;
        g.setColour (apertado == 100000 + l.pos ? Paleta::painel2.brighter (0.15f) : Paleta::painel2);
        g.fillRoundedRectangle (a, 10.0f);
        g.setColour (atual ? Paleta::acento : Paleta::borda);
        g.drawRoundedRectangle (a.reduced (1.0f), 10.0f, atual ? 2.5f : 1.0f);

        auto in = a.reduced (12.0f, 8.0f);
        in.setRight ((float) l.btnSobe.getX() + origem.x - 8.0f);
        auto num = in.removeFromLeft (44.0f);
        g.setColour (atual ? Paleta::acento : Paleta::textoSec);
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawText (juce::String (l.pos + 1), num, juce::Justification::centredLeft);
        if (atual && in.getWidth() > 260.0f)   // em pé a borda laranja já mostra qual está em uso
        {
            g.setColour (Paleta::acento);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (utf8 ("EM USO"), in.removeFromRight (56.0f), juce::Justification::centredRight);
        }
        g.setColour (existe ? Paleta::texto : Paleta::textoSec);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawFittedText (presets.repertorio[l.pos].nome, in.removeFromTop (in.getHeight() * 0.58f).toNearestInt(), juce::Justification::bottomLeft, 1, 0.7f);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (existe ? Presets::nomePerfil (presets.lista()[l.i].perfil) + utf8 (presets.lista()[l.i].fabrica ? "  ·  fábrica" : "  ·  meu preset")
                                 : utf8 ("preset apagado: será pulado"),
                          in.toNearestInt(), juce::Justification::topLeft, 1, 0.8f);

        const bool primeiro = l.pos == 0, ultimo = l.pos == presets.repertorio.size() - 1;
        for (auto [b, txt, ativo, cor] : { std::tuple { l.btnSobe, utf8 ("\xe2\x96\xb2"), ! primeiro, Paleta::texto },
                                           std::tuple { l.btnDesce, utf8 ("\xe2\x96\xbc"), ! ultimo, Paleta::texto },
                                           std::tuple { l.btnTirar, utf8 ("Tirar"), true, juce::Colour (0xffff6b5e) } })
        {
            const auto bb = b.toFloat() + origem;
            g.setColour (Paleta::fundo.withAlpha (0.7f));
            g.fillRoundedRectangle (bb, 8.0f);
            g.setColour (Paleta::borda);
            g.drawRoundedRectangle (bb, 8.0f, 1.0f);
            g.setColour (ativo ? cor : cor.withAlpha (0.25f));
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText (txt, bb, juce::Justification::centred);
        }
    }
}

void TelaPresets::abrir()
{
    aba = 0;
    for (auto& it : presets.lista())
        if (it.nome == presets.nomeAtual)
            aba = ! it.fabrica ? 3 : it.perfil == Presets::Perfil::Baixo ? 1 : it.perfil == Presets::Perfil::Violao ? 2 : 0;
    rolagem = 0.0f;
    minis.clear();   // os pedais podem ter mudado de modelo (visual)
    recarregar();
}

void TelaPresets::recarregar()
{
    montarCartoes();
    repaint();
}

const juce::Image& TelaPresets::mini (int idxPedal, bool ligado)
{
    const int chave = idxPedal * 2 + (ligado ? 1 : 0);
    auto it = minis.find (chave);
    if (it != minis.end()) return it->second;
    const float esc = escalaDaTela();
    auto img = novaImagem (30, 46, esc);
    {
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (esc));
        desenharMiniatura (g, board.pedal (idxPedal), { 1.0f, 2.0f, 28.0f, 42.0f }, ligado);
        if (! ligado) { g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (0.0f, 0.0f, 30.0f, 46.0f, 4.0f); }
    }
    return minis[chave] = img;
}

void TelaPresets::montarCartoes()
{
    cartoes.clear();
    addRepBtn.setVisible (aba == kAbaRepertorio);
    mapearRepBtn.setVisible (aba == kAbaRepertorio);
    if (aba == kAbaRepertorio) { importarBtn.setVisible (false); montarRepertorio(); return; }
    linhasRep.clear();
    // aba "Meus presets": uma linha em cima com o botão de importar
    auto cheia = areaListaCheia;
    importarBtn.setVisible (aba == 3);
    if (aba == 3) importarBtn.setBounds (cheia.removeFromTop (54).removeFromLeft (juce::jmin (240, cheia.getWidth())).withTrimmedBottom (10));
    areaLista = cheia;
    if (areaLista.isEmpty()) return;
    const int colunas = juce::jmax (1, areaLista.getWidth() / 330);
    const int gap = 12, ch = 128;
    const int cw = (areaLista.getWidth() - gap * (colunas - 1)) / colunas;
    int n = 0;
    for (int i = 0; i < presets.lista().size(); ++i)
    {
        const auto& p = presets.lista()[i];
        const bool entra = aba == 3 ? ! p.fabrica
                                    : p.fabrica && (int) p.perfil == (aba == 0 ? (int) Presets::Perfil::Guitarra : aba == 1 ? (int) Presets::Perfil::Baixo : (int) Presets::Perfil::Violao);
        if (! entra) continue;
        Cartao c;
        c.i = i;
        c.area = { (n % colunas) * (cw + gap), (n / colunas) * (ch + gap), cw, ch };
        if (! p.fabrica)
        {
            auto b = c.area.reduced (10).removeFromBottom (34);
            c.btnApagar = b.removeFromRight (80);
            b.removeFromRight (6);
            c.btnEnviar = b.removeFromRight (76);
            b.removeFromRight (6);
            c.btnAtualizar = b.removeFromRight (96);
        }
        if (auto* lista = p.estado["pedais"].getArray())
            for (auto& item : *lista)
            {
                const int idx = board.indexOf (item["id"].toString().toStdString());
                const bool montado = item.hasProperty ("montado") ? (bool) item["montado"] : true;
                if (idx >= 0 && montado) c.pedais.push_back ({ idx, (bool) item["ligado"] });
            }
        cartoes.push_back (c);
        ++n;
    }
    alturaConteudo = (float) (((n + colunas - 1) / colunas) * (ch + gap));
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagem);
}

void TelaPresets::resized()
{
    auto r = margens.subtractedFrom (getLocalBounds()).reduced (14, 10);
    auto topo = r.removeFromTop (56);
    fecharBtn.setBounds (topo.removeFromRight (110).withSizeKeepingCentre (110, 46));
    topo.removeFromRight (8);
    salvarBtn.setBounds (topo.removeFromRight (150).withSizeKeepingCentre (150, 46));
    areaTitulo = topo;
    r.removeFromTop (6);
    auto abasR = r.removeFromTop (46);
    areasAba.clear();
    const int aw = abasR.getWidth() / 5;
    for (int k = 0; k < 5; ++k) areasAba.push_back (abasR.removeFromLeft (aw).reduced (3, 2));
    r.removeFromTop (10);
    areaListaCheia = r;
    montarCartoes();
}

void TelaPresets::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawFittedText ("Presets", areaTitulo, juce::Justification::centredLeft, 1);

    static const char* const nomesAba[] = { "Guitarra", "Baixo", "Violão", "Meus presets", "Repertório" };
    const bool estreito = ! areasAba.empty() && areasAba[0].getWidth() < 110;
    for (int k = 0; k < (int) areasAba.size(); ++k)
    {
        const auto a = areasAba[(size_t) k].toFloat();
        g.setColour (k == aba ? Paleta::acento : Paleta::painel2);
        g.fillRoundedRectangle (a, 10.0f);
        g.setColour (k == aba ? juce::Colour (0xff17181b) : Paleta::texto);
        g.setFont (juce::FontOptions (estreito ? 14.0f : 17.0f, juce::Font::bold));
        // em pé, "Meus presets" quebra em duas linhas
        g.drawFittedText (utf8 (nomesAba[k]), a.toNearestInt().reduced (3, 0), juce::Justification::centred, estreito ? 2 : 1, 0.7f);
    }
    if (aba == kAbaRepertorio) { paintRepertorio (g); return; }

    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (areaLista);
    if (cartoes.empty())
    {
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (aba == 3 ? textoApp ("Você ainda não salvou nenhum preset. Monte a pedaleira do seu jeito e toque em \"Salvar atual\", ou importe um preset que alguém te mandou.")
                                   : utf8 ("Nenhum preset aqui."),
                          areaLista.reduced (20), juce::Justification::centredTop, 3);
        return;
    }
    const auto origem = areaLista.getPosition().toFloat() - juce::Point<float> (0.0f, rolagem);
    for (auto& c : cartoes)
    {
        const auto a = c.area.toFloat() + origem;
        if (a.getBottom() < (float) areaLista.getY() || a.getY() > (float) areaLista.getBottom()) continue;
        const auto& p = presets.lista()[c.i];
        const bool atual = p.nome == presets.nomeAtual;
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (a.translated (0.0f, 3.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient ((c.i == apertado ? Paleta::painel2.brighter (0.2f) : Paleta::painel2), 0.0f, a.getY(),
                                                 Paleta::painel, 0.0f, a.getBottom(), false));
        g.fillRoundedRectangle (a, 12.0f);
        g.setColour (atual ? Paleta::acento : Paleta::borda);
        g.drawRoundedRectangle (a.reduced (1.0f), 12.0f, atual ? 2.5f : 1.0f);

        auto in = a.reduced (12.0f, 10.0f);
        auto linhaNome = in.removeFromTop (26.0f);
        const auto nome = p.nome.fromFirstOccurrenceOf (utf8 (" · "), false, false).isNotEmpty() ? p.nome.fromFirstOccurrenceOf (utf8 (" · "), false, false) : p.nome;
        if (atual && in.getWidth() > 260.0f)   // em pé a borda laranja já mostra qual está em uso
        {
            g.setColour (Paleta::acento);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (utf8 ("EM USO"), linhaNome.removeFromRight (60.0f), juce::Justification::centredRight);
        }
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
        g.drawFittedText (nome, linhaNome.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (Presets::nomePerfil (p.perfil) + utf8 (p.fabrica ? "  ·  fábrica" : "  ·  meu preset") + "  ·  "
                              + juce::String ((int) c.pedais.size()) + " pedais",
                          in.removeFromTop (18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        in.removeFromTop (4.0f);

        // cadeia do preset em miniatura (apagados = desligados no preset)
        auto faixa = in.removeFromTop (48.0f);
        float x = faixa.getX();
        const float limite = ! p.fabrica ? (float) c.btnAtualizar.getX() + origem.x - 6.0f : faixa.getRight();
        for (size_t k = 0; k < c.pedais.size(); ++k)
        {
            if (x + 30.0f > limite)
            {
                g.setColour (Paleta::textoSec);
                g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                g.drawText ("+" + juce::String ((int) (c.pedais.size() - k)), juce::Rectangle<float> (x, faixa.getY(), 34.0f, 46.0f), juce::Justification::centredLeft);
                break;
            }
            desenharCache (g, mini (c.pedais[k].first, c.pedais[k].second), juce::Rectangle<float> (x, faixa.getY(), 30.0f, 46.0f).toNearestInt());
            x += 33.0f;
        }

        if (! p.fabrica)
        {
            for (auto [b, txt, cor] : { std::tuple { c.btnAtualizar, utf8 ("Atualizar"), Paleta::texto },
                                        std::tuple { c.btnEnviar, utf8 ("Enviar"), Paleta::acento },
                                        std::tuple { c.btnApagar, utf8 ("Apagar"), juce::Colour (0xffff6b5e) } })
            {
                const auto bb = b.toFloat() + origem;
                g.setColour (Paleta::fundo.withAlpha (0.7f));
                g.fillRoundedRectangle (bb, 8.0f);
                g.setColour (Paleta::borda);
                g.drawRoundedRectangle (bb, 8.0f, 1.0f);
                g.setColour (cor);
                g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
                g.drawText (txt, bb, juce::Justification::centred);
            }
        }
    }
}

void TelaPresets::mouseDown (const juce::MouseEvent& e)
{
    rolando = false;
    rolagemInicio = rolagem;
    apertado = -1;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    if (areaLista.contains (e.getPosition()))
    {
        for (auto& c : cartoes)
            if (c.area.contains (p)) { apertado = c.i; repaint (areaLista); break; }
        for (auto& l : linhasRep)
            if (l.area.contains (p)) { apertado = 100000 + l.pos; repaint (areaLista); break; }
    }
}

void TelaPresets::mouseDrag (const juce::MouseEvent& e)
{
    if (! rolando && std::abs (e.getDistanceFromDragStartY()) > 10) { rolando = true; apertado = -1; }
    if (! rolando) return;
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagemInicio - (float) e.getDistanceFromDragStartY());
    repaint (areaLista);
}

void TelaPresets::mouseUp (const juce::MouseEvent& e)
{
    const int estava = apertado;
    apertado = -1;
    repaint (areaLista);
    if (rolando) return;

    for (int k = 0; k < (int) areasAba.size(); ++k)
        if (areasAba[(size_t) k].contains (e.getPosition())) { aba = k; rolagem = 0.0f; recarregar(); return; }

    if (! areaLista.contains (e.getPosition())) return;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    for (auto& l : linhasRep)
    {
        if (! l.area.contains (p) || 100000 + l.pos != estava) continue;
        auto& rep = presets.repertorio;
        if (l.btnSobe.contains (p))       { if (l.pos > 0) rep.swap (l.pos, l.pos - 1); }
        else if (l.btnDesce.contains (p)) { if (l.pos < rep.size() - 1) rep.swap (l.pos, l.pos + 1); }
        else if (l.btnTirar.contains (p)) rep.remove (l.pos);
        else { if (l.i >= 0 && onEscolher) onEscolher (l.i); return; }
        presets.salvarRepertorio();
        recarregar();
        return;
    }
    for (auto& c : cartoes)
    {
        if (! c.area.contains (p) || c.i != estava) continue;
        if (c.btnAtualizar.contains (p)) { if (onAtualizar) onAtualizar (c.i); return; }
        if (c.btnApagar.contains (p))    { if (onApagar) onApagar (c.i); return; }
        if (c.btnEnviar.contains (p))    { if (onExportar) onExportar (c.i); return; }
        if (onEscolher) onEscolher (c.i);
        return;
    }
}
//==============================================================================
static juce::String tempoTexto (double s)
{
    const int t = juce::jmax (0, (int) s);
    return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
}

void BarraFaixa::Icone::paintButton (juce::Graphics& g, bool sobre, bool apertado)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    if (! isEnabled()) g.beginTransparencyLayer (0.35f);   // sem música: apagado
    struct Fim { juce::Graphics& g; bool ativo; ~Fim() { if (ativo) g.endTransparencyLayer(); } } fim { g, ! isEnabled() };
    g.setColour (apertado ? Paleta::acento.darker (0.3f) : (tipo == Play ? Paleta::acento : (on ? Paleta::acento.withAlpha (0.25f) : Paleta::painel2)));
    if (tipo == Play) g.fillEllipse (r); else g.fillRoundedRectangle (r, 8.0f);
    if (sobre && ! apertado) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillEllipse (r); }
    const auto c = r.getCentre();
    const float k = juce::jmin (r.getWidth(), r.getHeight()) * 0.22f;
    if (tipo == Play)
    {
        g.setColour (juce::Colour (0xff17181b));
        if (pausa)
        {
            g.fillRoundedRectangle (c.x - k * 0.95f, c.y - k, k * 0.65f, k * 2.0f, 1.5f);
            g.fillRoundedRectangle (c.x + k * 0.30f, c.y - k, k * 0.65f, k * 2.0f, 1.5f);
        }
        else
        {
            juce::Path p;
            p.addTriangle (c.x - k * 0.7f, c.y - k * 1.1f, c.x - k * 0.7f, c.y + k * 1.1f, c.x + k * 1.2f, c.y);
            g.fillPath (p);
        }
        return;
    }
    // repetir: duas setas em volta
    g.setColour (on ? Paleta::acento : Paleta::textoSec);
    juce::Path p;
    p.addCentredArc (c.x, c.y, k * 1.25f, k * 1.25f, 0.0f, 0.35f, juce::MathConstants<float>::twoPi - 0.35f, true);
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const auto ponta = p.getCurrentPosition();
    juce::Path seta;
    seta.addTriangle (ponta.x - k * 0.55f, ponta.y - k * 0.2f, ponta.x + k * 0.45f, ponta.y - k * 0.45f, ponta.x + k * 0.05f, ponta.y + k * 0.5f);
    g.fillPath (seta);
}

BarraFaixa::BarraFaixa (FaixaFundo& f) : faixa (f)
{
    setOpaque (true);
    addAndMakeVisible (playBtn);
    addAndMakeVisible (repetirBtn);
    addAndMakeVisible (escolherBtn);
    addAndMakeVisible (volume);
    addAndMakeVisible (velBtn);
    addAndMakeVisible (abBtn);
    velBtn.setTitle ("Velocidade (sem mudar o tom)");
    abBtn.setTitle ("Repetir um trecho: marque A e depois B");
    velBtn.onClick = [this]
    {
        // 100 → 90 → 80 → 70 → 60 → 50 → 100 %: estudar um trecho mais devagar sem mudar o tom
        const int atual = juce::roundToInt (faixa.getVelocidade() * 100.0f);
        faixa.setVelocidade ((atual <= 50 ? 100 : (atual - 10) / 10 * 10) * 0.01f);
        atualizarAB();
    };
    abBtn.onClick = [this]
    {
        if (faixa.temAB()) { faixa.limparAB(); marcaA = -1.0; }
        else if (marcaA < 0.0) marcaA = faixa.posicao();
        else
        {
            const double b = faixa.posicao();
            if (std::abs (b - marcaA) >= 0.5)
            {
                faixa.setAB (juce::jmin (marcaA, b), juce::jmax (marcaA, b));
                faixa.irPara (juce::jmin (marcaA, b));
            }
            marcaA = -1.0;
        }
        atualizarAB();
    };
    playBtn.setTitle ("Tocar / pausar a faixa");
    repetirBtn.setTitle ("Repetir a faixa");
    repetirBtn.setClickingTogglesState (true);
    repetirBtn.setToggleState (faixa.repetindo(), juce::dontSendNotification);
    playBtn.onClick = [this]
    {
        if (faixa.tocando()) faixa.pausar(); else faixa.tocar();
        atualizar();
    };
    repetirBtn.onClick = [this] { faixa.setRepetir (repetirBtn.getToggleState()); };
    escolherBtn.onClick = [this] { if (onEscolher) onEscolher(); };
    volume.setRange (-30.0, 6.0, 0.5);
    volume.setDoubleClickReturnValue (true, -6.0);
    volume.setValue (faixa.volumeDb.load(), juce::dontSendNotification);
    volume.setTitle ("Volume da faixa");
    volume.onValueChange = [this] { faixa.volumeDb = (float) volume.getValue(); repaint (areaVol.withY (0).withHeight (getHeight())); };
    startTimerHz (8);
    atualizar();
}

void BarraFaixa::atualizar()
{
    const bool tem = faixa.temFaixa();
    playBtn.setEnabled (tem && ! carregando);
    playBtn.pausa = faixa.tocando();
    playBtn.repaint();
    repetirBtn.setEnabled (tem);
    volume.setEnabled (tem);
    velBtn.setEnabled (tem);
    abBtn.setEnabled (tem);
    atualizarAB();
    escolherBtn.setButtonText (carregando ? utf8 ("Abrindo...") : (tem ? utf8 ("Trocar") : utf8 ("Escolher música")));
    escolherBtn.setEnabled (! carregando);
    resized();
    repaint();
}

void BarraFaixa::atualizarAB()
{
    const int v = juce::roundToInt (faixa.getVelocidade() * 100.0f);
    velBtn.setButtonText (juce::String (v) + "%");
    velBtn.setToggleState (v != 100, juce::dontSendNotification);
    abBtn.setButtonText (faixa.temAB() ? utf8 ("A–B ✓") : (marcaA >= 0.0 ? utf8 ("Marcar B") : utf8 ("A–B")));
    abBtn.setToggleState (faixa.temAB() || marcaA >= 0.0, juce::dontSendNotification);
    repaint();
}

void BarraFaixa::timerCallback()
{
    if (! isShowing()) return;
    const double p = faixa.posicao();
    if (playBtn.pausa != faixa.tocando()) { playBtn.pausa = faixa.tocando(); playBtn.repaint(); }
    if (std::abs (p - ultimaPos) > 0.05) { ultimaPos = p; repaint (areaTexto.getUnion (areaBarra)); }
}

void BarraFaixa::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    const bool tem = faixa.temFaixa();
    const bool estreita = r.getWidth() < 560;
    const int bh = estreita ? juce::jmin (44, r.getHeight() / 2 - 2) : juce::jmin (48, r.getHeight());

    playBtn.setBounds (r.removeFromLeft (bh).withSizeKeepingCentre (bh, bh));
    r.removeFromLeft (8);
    if (! tem)
    {
        // sem música: um botão grande e uma explicação
        escolherBtn.setBounds (r.removeFromRight (juce::jmin (180, r.getWidth() / 2)).withSizeKeepingCentre (juce::jmin (180, r.getWidth() / 2), juce::jmin (44, r.getHeight())));
        repetirBtn.setBounds ({}); volume.setBounds ({}); velBtn.setBounds ({}); abBtn.setBounds ({});
        areaTexto = r; areaBarra = {}; areaVol = {};
        return;
    }
    if (estreita)
    {
        // em pé: 1) nome + tempo + Trocar  2) barra de posição  3) repetir, velocidade, A–B, volume
        const int lh = r.getHeight() / 3;
        auto l1 = r.removeFromTop (lh);
        escolherBtn.setBounds (l1.removeFromRight (78).reduced (0, 3));
        l1.removeFromRight (6);
        areaTexto = l1;
        areaBarra = r.removeFromTop (lh).withSizeKeepingCentre (r.getWidth(), 22);
        auto l3 = r;
        const int ch = juce::jmin (36, l3.getHeight() - 2);
        repetirBtn.setBounds (l3.removeFromLeft (40).withSizeKeepingCentre (40, ch));
        l3.removeFromLeft (6);
        velBtn.setBounds (l3.removeFromLeft (58).withSizeKeepingCentre (58, ch));
        l3.removeFromLeft (6);
        abBtn.setBounds (l3.removeFromLeft (76).withSizeKeepingCentre (76, ch));
        l3.removeFromLeft (10);
        areaVol = l3;
    }
    else
    {
        escolherBtn.setBounds (r.removeFromRight (90).withSizeKeepingCentre (90, juce::jmin (40, r.getHeight())));
        r.removeFromRight (10);
        areaVol = r.removeFromRight (170);
        r.removeFromRight (10);
        repetirBtn.setBounds (r.removeFromLeft (44).withSizeKeepingCentre (44, juce::jmin (40, r.getHeight())));
        r.removeFromLeft (6);
        velBtn.setBounds (r.removeFromLeft (58).withSizeKeepingCentre (58, juce::jmin (36, r.getHeight())));
        r.removeFromLeft (6);
        abBtn.setBounds (r.removeFromLeft (80).withSizeKeepingCentre (80, juce::jmin (36, r.getHeight())));
        r.removeFromLeft (10);
        areaTexto = r.removeFromTop (r.getHeight() / 2);
        areaBarra = r.withSizeKeepingCentre (r.getWidth(), 20);
    }
    auto v = areaVol;
    v.removeFromLeft (28);   // ícone do alto-falante
    volume.setBounds (v.withSizeKeepingCentre (v.getWidth(), 30));
}

void BarraFaixa::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::painel);
    g.setColour (Paleta::borda);
    g.fillRect (0, 0, getWidth(), 1);

    if (! faixa.temFaixa())
    {
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        auto t = areaTexto;
        g.drawFittedText (utf8 ("Faixa de fundo"), t.removeFromTop (t.getHeight() / 2), juce::Justification::bottomLeft, 1);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (utf8 ("Toque junto com uma música (MP3, WAV, OGG, FLAC). Dá para deixar mais lenta e repetir um trecho."), t, juce::Justification::topLeft, 2, 0.8f);
        return;
    }

    const double pos = faixa.posicao(), dur = faixa.duracao();
    auto t = areaTexto;
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (13.0f));
    const auto tempo = tempoTexto (pos) + " / " + tempoTexto (dur);
    g.drawText (tempo, t.removeFromRight (90), juce::Justification::centredRight);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawFittedText (faixa.nome(), t, juce::Justification::centredLeft, 1, 0.7f);

    // barra de posição (toque/arraste para pular)
    const auto b = areaBarra.toFloat().withSizeKeepingCentre ((float) areaBarra.getWidth(), 6.0f);
    g.setColour (Paleta::painel2.brighter (0.1f));
    g.fillRoundedRectangle (b, 3.0f);
    const float frac = dur > 0.0 ? (float) juce::jlimit (0.0, 1.0, pos / dur) : 0.0f;
    auto xDe = [&] (double s) { return b.getX() + b.getWidth() * (float) juce::jlimit (0.0, 1.0, dur > 0.0 ? s / dur : 0.0); };
    if (faixa.temAB())
    {
        // trecho que repete: faixa clara com as marcas A e B
        const float xa = xDe (faixa.pontoA()), xb = xDe (faixa.pontoB());
        g.setColour (Paleta::acento.withAlpha (0.28f));
        g.fillRect (juce::Rectangle<float> (xa, b.getY() - 5.0f, xb - xa, b.getHeight() + 10.0f));
        g.setColour (Paleta::texto);
        g.fillRect (xa - 1.0f, b.getY() - 7.0f, 2.0f, b.getHeight() + 14.0f);
        g.fillRect (xb - 1.0f, b.getY() - 7.0f, 2.0f, b.getHeight() + 14.0f);
    }
    else if (marcaA >= 0.0)
    {
        g.setColour (Paleta::texto);
        g.fillRect (xDe (marcaA) - 1.0f, b.getY() - 7.0f, 2.0f, b.getHeight() + 14.0f);
    }
    g.setColour (Paleta::acento);
    g.fillRoundedRectangle (b.withWidth (b.getWidth() * frac), 3.0f);
    g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ b.getX() + b.getWidth() * frac, b.getCentreY() }));

    // alto-falante + volume
    if (! areaVol.isEmpty())
    {
        const auto c = juce::Point<float> ((float) areaVol.getX() + 11.0f, (float) volume.getBounds().getCentreY());
        juce::Path p;
        p.startNewSubPath (c.x - 8, c.y - 3); p.lineTo (c.x - 4, c.y - 3); p.lineTo (c.x + 2, c.y - 8);
        p.lineTo (c.x + 2, c.y + 8); p.lineTo (c.x - 4, c.y + 3); p.lineTo (c.x - 8, c.y + 3); p.closeSubPath();
        g.setColour (Paleta::textoSec);
        g.fillPath (p);
        juce::Path onda;
        onda.addCentredArc (c.x + 3, c.y, 7, 7, 0.0f, 0.6f, 2.55f, true);
        g.strokePath (onda, juce::PathStrokeType (1.6f));
    }
}

void BarraFaixa::buscar (float x)
{
    if (areaBarra.isEmpty() || faixa.duracao() <= 0.0) return;
    const double frac = juce::jlimit (0.0, 1.0, (double) (x - (float) areaBarra.getX()) / (double) juce::jmax (1, areaBarra.getWidth()));
    faixa.irPara (frac * faixa.duracao());
    ultimaPos = -1.0;
    repaint();
}

void BarraFaixa::mouseDown (const juce::MouseEvent& e)
{
    if (areaBarra.expanded (0, 14).contains (e.getPosition())) buscar (e.position.x);
    else if (! faixa.temFaixa() && onEscolher) onEscolher();
}

void BarraFaixa::mouseDrag (const juce::MouseEvent& e)
{
    if (areaBarra.expanded (0, 14).contains (e.getMouseDownPosition())) buscar (e.position.x);
}
//==============================================================================
static void desenharPeca (juce::Graphics& g, TelaComoLigar::Peca p, juce::Rectangle<float> r)
{
    using P = TelaComoLigar::Peca;
    const auto c = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    const auto claro = juce::Colour (0xffd9dce3), medio = juce::Colour (0xff8a909c), escuro = juce::Colour (0xff2a2d34);
    switch (p)
    {
        case P::Guitarra:
        {
            // corpo de duas curvas + braço (silhueta genérica)
            juce::Path corpo;
            corpo.addEllipse (c.x - s * 0.30f, c.y - s * 0.02f, s * 0.42f, s * 0.36f);
            corpo.addEllipse (c.x - s * 0.22f, c.y - s * 0.20f, s * 0.30f, s * 0.26f);
            g.setColour (Paleta::acento.darker (0.2f));
            g.fillPath (corpo);
            g.setColour (escuro);
            g.fillEllipse (c.x - s * 0.12f, c.y + s * 0.06f, s * 0.11f, s * 0.11f);
            juce::Path braco;
            braco.addRoundedRectangle (-s * 0.035f, -s * 0.46f, s * 0.07f, s * 0.42f, 2.0f);
            braco.applyTransform (juce::AffineTransform::rotation (0.55f).translated (c.x + s * 0.02f, c.y - s * 0.02f));
            g.setColour (juce::Colour (0xff6b4a2b));
            g.fillPath (braco);
            break;
        }
        case P::Interface:
        {
            auto b = juce::Rectangle<float> (s * 0.80f, s * 0.42f).withCentre (c);
            g.setColour (escuro.brighter (0.25f)); g.fillRoundedRectangle (b, 6.0f);
            g.setColour (medio); g.drawRoundedRectangle (b, 6.0f, 1.5f);
            for (int k = 0; k < 2; ++k)
            {
                const auto kc = juce::Point<float> (b.getX() + b.getWidth() * (0.28f + 0.30f * (float) k), b.getCentreY() - 2.0f);
                g.setColour (claro); g.fillEllipse (juce::Rectangle<float> (s * 0.13f, s * 0.13f).withCentre (kc));
                g.setColour (escuro); g.drawLine (kc.x, kc.y, kc.x, kc.y - s * 0.06f, 2.0f);
            }
            g.setColour (juce::Colours::limegreen); g.fillEllipse (b.getRight() - 12.0f, b.getY() + 6.0f, 5.0f, 5.0f);
            break;
        }
        case P::Adaptador:
        {
            auto b = juce::Rectangle<float> (s * 0.62f, s * 0.20f).withCentre (c);
            g.setColour (claro); g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (escuro); g.fillRoundedRectangle (b.removeFromLeft (b.getWidth() * 0.35f), b.getHeight() * 0.5f);
            break;
        }
        case P::Celular:
        {
            auto b = juce::Rectangle<float> (s * 0.42f, s * 0.80f).withCentre (c);
            g.setColour (escuro.brighter (0.15f)); g.fillRoundedRectangle (b, 8.0f);
            g.setColour (medio); g.drawRoundedRectangle (b, 8.0f, 1.5f);
            auto tela = b.reduced (4.0f, 9.0f);
            g.setColour (juce::Colour (0xff15171b)); g.fillRoundedRectangle (tela, 3.0f);
            // mini pedais na tela
            for (int k = 0; k < 2; ++k)
            {
                g.setColour (k == 0 ? Paleta::acento : juce::Colour (0xff3f8f9a));
                g.fillRoundedRectangle (tela.getX() + 3.0f + (float) k * tela.getWidth() * 0.5f, tela.getCentreY() - tela.getHeight() * 0.18f,
                                        tela.getWidth() * 0.5f - 6.0f, tela.getHeight() * 0.36f, 2.0f);
            }
            break;
        }
        case P::Computador:
        {
            // notebook: tela com mini pedais e base
            auto b = juce::Rectangle<float> (s * 0.74f, s * 0.50f).withCentre ({ c.x, c.y - s * 0.07f });
            g.setColour (escuro.brighter (0.15f)); g.fillRoundedRectangle (b, 5.0f);
            g.setColour (medio); g.drawRoundedRectangle (b, 5.0f, 1.5f);
            auto tela = b.reduced (5.0f);
            g.setColour (juce::Colour (0xff15171b)); g.fillRect (tela);
            for (int k = 0; k < 3; ++k)
            {
                g.setColour (k == 0 ? Paleta::acento : k == 1 ? juce::Colour (0xff3f8f9a) : medio);
                g.fillRoundedRectangle (tela.getX() + 3.0f + (float) k * tela.getWidth() / 3.0f, tela.getCentreY() - tela.getHeight() * 0.28f,
                                        tela.getWidth() / 3.0f - 6.0f, tela.getHeight() * 0.56f, 2.0f);
            }
            g.setColour (claro); g.fillRoundedRectangle (c.x - s * 0.46f, b.getBottom() + 1.0f, s * 0.92f, s * 0.07f, 3.0f);
            break;
        }
        case P::Fone:
        {
            juce::Path arco;
            arco.addCentredArc (c.x, c.y + s * 0.05f, s * 0.30f, s * 0.30f, 0.0f, -1.9f, 1.9f, true);
            g.setColour (claro); g.strokePath (arco, juce::PathStrokeType (s * 0.06f));
            g.setColour (escuro.brighter (0.3f));
            g.fillRoundedRectangle (c.x - s * 0.36f, c.y, s * 0.16f, s * 0.26f, 5.0f);
            g.fillRoundedRectangle (c.x + s * 0.20f, c.y, s * 0.16f, s * 0.26f, 5.0f);
            break;
        }
        case P::Ampli:
        {
            auto b = juce::Rectangle<float> (s * 0.70f, s * 0.56f).withCentre (c);
            g.setColour (escuro.brighter (0.2f)); g.fillRoundedRectangle (b, 5.0f);
            auto painel = b.removeFromTop (b.getHeight() * 0.3f).reduced (4.0f, 3.0f);
            g.setColour (claro.darker (0.2f)); g.fillRoundedRectangle (painel, 2.0f);
            g.setColour (juce::Colour (0xff3b3e45)); g.fillRoundedRectangle (b.reduced (5.0f), 3.0f);
            g.setColour (medio.withAlpha (0.6f)); g.drawEllipse (juce::Rectangle<float> (b.getHeight() * 0.62f, b.getHeight() * 0.62f).withCentre (b.getCentre()), 1.5f);
            break;
        }
    }
}

TelaComoLigar::TelaComoLigar()
{
    setOpaque (true);
    using P = Peca;
   #if JUCE_WINDOWS
    conteudo.cartoes = {
        { utf8 ("1. Interface de áudio USB (melhor opção)"),
          utf8 ("Ligue a guitarra ou o baixo na interface e a interface numa porta USB do computador. O fone ou as caixas vão na saída da interface. "
                "Instale o driver do fabricante e, em Config, escolha o tipo de áudio \"ASIO\": é o menor atraso. Escolha também \"Entrada 1\" ou \"Entrada 2\" conforme o plugue usado."),
          { P::Guitarra, P::Interface, P::Computador, P::Fone }, { "P10", "USB", "P2" } },
        { utf8 ("2. Amplificador de bolso ou mesa com USB (ex.: M-VAVE Pocket Amp)"),
          utf8 ("Se o aparelho funciona como placa de som pelo USB, ligue-o ao computador e escolha-o em Config na entrada e na saída. "
                "Desligue os efeitos internos dele para não somar com os do app."),
          { P::Guitarra, P::Ampli, P::Computador, P::Fone }, { "plugue", "USB", "P2" } },
        { utf8 ("3. Entrada de microfone do computador (quebra-galho)"),
          utf8 ("Com um adaptador de P10 para P2 dá para usar a entrada rosa ou azul da placa-mãe. Funciona para testar, mas o som sai mais fraco, "
                "com mais ruído e mais atraso do que numa interface."),
          { P::Guitarra, P::Adaptador, P::Computador, P::Fone }, { "P10", "P2", "P2" } },
        { utf8 ("Dicas importantes"),
          utf8 ("- Sem ASIO? Use \"Windows Audio (Low Latency Mode)\", com a mesma placa na entrada e na saída.\n"
                "- Não aparece som na entrada? No Windows, abra Configurações > Privacidade e segurança > Microfone e permita os aplicativos da área de trabalho.\n"
                "- Use fone com fio. Fone Bluetooth atrasa o som em 150 a 300 ms: impossível tocar junto.\n"
                "- O app abre com MUDO ligado. Caixa de som + microfone = microfonia (apito). Só desligue o MUDO com fone ou interface.\n"
                "- Som atrasado? Em Config, diminua o \"tamanho do buffer\". Som picotando ou estalando? Aumente um pouco.\n"
                "- Sinal fraco ou distorcendo antes dos pedais? Ajuste a ENTRADA na barra de cima: o medidor deve ficar no verde, raramente no amarelo.\n"
                "- Teclas: Esc volta ou fecha a tela aberta; F11 liga e desliga a tela cheia."),
          {}, {} } };
   #else
    conteudo.cartoes = {
        { utf8 ("1. Interface de áudio USB (melhor opção)"),
          textoApp ("Ligue a guitarra ou o baixo na interface e a interface no celular pelo cabo USB-C (no iPhone, use o adaptador da Apple para Lightning ou USB-C). "
                "O fone vai na saída da interface. É o som mais limpo e a menor latência. Em Config, escolha \"Entrada 1\" ou \"Entrada 2\" conforme o plugue usado."),
          { P::Guitarra, P::Interface, P::Celular, P::Fone }, { "P10", "USB-C", utf8 ("P2") } },
        { utf8 ("2. Adaptador analógico (tipo iRig)"),
          textoApp ("Cabo da guitarra no adaptador e o adaptador na entrada de fone do celular (ou num adaptador USB-C para P2 com microfone). "
                "O fone vai no próprio adaptador. Funciona em quase todo celular, mas a latência costuma ser um pouco maior."),
          { P::Guitarra, P::Adaptador, P::Celular, P::Fone }, { "P10", "P2 (4 polos)", "P2" } },
        { utf8 ("3. Amplificador de bolso com USB (ex.: M-VAVE Pocket Amp)"),
          textoApp ("Se o seu amplificador de bolso funciona como placa de som pelo USB, ligue-o ao celular com um cabo USB-C para USB-C. "
                "Ele aparece em Config como dispositivo de áudio. Desligue os efeitos internos dele para não somar com os do app."),
          { P::Guitarra, P::Ampli, P::Celular, P::Fone }, { "plugue", "USB-C", "P2" } },
        { utf8 ("Dicas importantes"),
          utf8 ("- Use fone com fio. Fone Bluetooth atrasa o som em 150 a 300 ms: impossível tocar junto.\n"
                "- O app abre com MUDO ligado. Alto-falante do celular + microfone = microfonia (apito). Só desligue o MUDO com fone ou interface.\n"
                "- Som atrasado? Em Config, diminua o \"tamanho do buffer\". Som picotando ou estalando? Aumente um pouco.\n"
                "- Sinal fraco ou distorcendo antes dos pedais? Ajuste a ENTRADA na barra de cima: o medidor deve ficar no verde, raramente no amarelo.\n"
                "- A faixa de fundo e o REC funcionam juntos: dá para gravar você tocando por cima da música."),
          {}, {} } };
   #endif

    vista.setViewedComponent (&conteudo, false);
    vista.setScrollBarsShown (true, false);
    vista.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::all);
    addAndMakeVisible (vista);
    addAndMakeVisible (fecharBtn);
    fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
}

static juce::TextLayout layoutTexto (const juce::String& txt, float largura)
{
    juce::AttributedString a;
    a.append (txt, juce::FontOptions (15.5f), Paleta::textoSec);
    a.setLineSpacing (3.0f);
    juce::TextLayout l;
    l.createLayout (a, largura);
    return l;
}

// tamanho de cada peça do desenho e altura total do desenho (peças + nome embaixo)
static float ladoPeca (float largura, int n) { return juce::jmin (86.0f, (largura - 32.0f) / (float) juce::jmax (1, n) * 0.62f); }
static float alturaDiagrama (float largura, int n) { return n == 0 ? 0.0f : std::ceil (ladoPeca (largura, n) + 40.0f); }

int TelaComoLigar::Conteudo::medir (int largura)
{
    int y = 0;
    for (auto& c : cartoes)
    {
        const int diag = (int) alturaDiagrama ((float) largura, (int) c.pecas.size());
        y += 16 + 30 + diag + (int) std::ceil (layoutTexto (c.texto, (float) largura - 32.0f).getHeight()) + 18 + 14;
    }
    return y + 10;
}

void TelaComoLigar::Conteudo::paint (juce::Graphics& g)
{
    const float w = (float) getWidth();
    float y = 0.0f;
    for (auto& c : cartoes)
    {
        const float diag = alturaDiagrama (w, (int) c.pecas.size());
        auto texto = layoutTexto (c.texto, w - 32.0f);
        const float h = 16.0f + 30.0f + diag + std::ceil (texto.getHeight()) + 18.0f;
        auto card = juce::Rectangle<float> (0.0f, y, w, h);
        g.setColour (Paleta::painel2);
        g.fillRoundedRectangle (card, 12.0f);
        g.setColour (Paleta::borda);
        g.drawRoundedRectangle (card.reduced (0.5f), 12.0f, 1.0f);

        auto in = card.reduced (16.0f, 0.0f).withTrimmedTop (14.0f);
        g.setColour (c.pecas.empty() ? Paleta::acento : Paleta::texto);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawFittedText (c.titulo, in.removeFromTop (30.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        if (! c.pecas.empty())
        {
            // desenho: peças em linha ligadas por cabos com o nome do plugue
            auto d = in.removeFromTop (diag).reduced (0.0f, 6.0f);
            const int n = (int) c.pecas.size();
            const float passo = d.getWidth() / (float) n;
            const float lado = ladoPeca (w, n);
            std::vector<juce::Rectangle<float>> caixas;
            for (int k = 0; k < n; ++k)
                caixas.push_back (juce::Rectangle<float> (lado, lado).withCentre ({ d.getX() + passo * ((float) k + 0.5f), d.getY() + lado * 0.5f + 2.0f }));
            for (int k = 0; k + 1 < n; ++k)
            {
                const float x0 = caixas[(size_t) k].getRight() - 4.0f, x1 = caixas[(size_t) k + 1].getX() + 4.0f, yc = caixas[(size_t) k].getCentreY();
                juce::Path cabo;
                cabo.startNewSubPath (x0, yc);
                cabo.cubicTo (x0 + (x1 - x0) * 0.4f, yc + 16.0f, x1 - (x1 - x0) * 0.4f, yc + 16.0f, x1, yc);
                g.setColour (juce::Colour (0xff111215));
                g.strokePath (cabo, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (Paleta::acento.withAlpha (0.85f));
                g.fillEllipse (x0 - 3.0f, yc - 3.0f, 6.0f, 6.0f);
                g.fillEllipse (x1 - 3.0f, yc - 3.0f, 6.0f, 6.0f);
                if (k < (int) c.cabos.size())
                {
                    g.setColour (Paleta::textoSec);
                    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
                    g.drawFittedText (c.cabos[(size_t) k], juce::Rectangle<float> (x0 - 10.0f, yc - 26.0f, x1 - x0 + 20.0f, 16.0f).toNearestInt(),
                                      juce::Justification::centred, 1, 0.6f);
                }
            }
            static const char* const nomes[] = { "Instrumento", "Interface", "Adaptador", "Celular", "Fone", "Ampli USB", "Computador" };
            for (int k = 0; k < n; ++k)
            {
                desenharPeca (g, c.pecas[(size_t) k], caixas[(size_t) k]);
                g.setColour (Paleta::texto);
                g.setFont (juce::FontOptions (12.5f));
                g.drawFittedText (nomes[(int) c.pecas[(size_t) k]], caixas[(size_t) k].withY (caixas[(size_t) k].getBottom()).withHeight (16.0f).expanded (12.0f, 0.0f).toNearestInt(),
                                  juce::Justification::centred, 1, 0.6f);
            }
        }
        texto.draw (g, in.withHeight (std::ceil (texto.getHeight()) + 4.0f));
        y += h + 14.0f;
    }
}

void TelaComoLigar::resized()
{
    auto r = margens.subtractedFrom (getLocalBounds()).reduced (14, 10);
    auto topo = r.removeFromTop (58);
    fecharBtn.setBounds (topo.removeFromRight (120).withSizeKeepingCentre (120, 48));
    areaTitulo = topo;
    r.removeFromTop (8);
    // em telas largas, o texto não estica demais
    if (r.getWidth() > 900) r = r.withSizeKeepingCentre (900, r.getHeight());
    vista.setBounds (r);
    const int w = r.getWidth() - (vista.isVerticalScrollBarShown() ? vista.getScrollBarThickness() : 0) - 2;
    conteudo.setSize (w, conteudo.medir (w));
}

void TelaComoLigar::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawFittedText ("Como ligar", areaTitulo, juce::Justification::centredLeft, 1);
}
//==============================================================================
TelaIRs::TelaIRs (AudioEngine& e) : engine (e)
{
    setOpaque (true);
    addAndMakeVisible (fecharBtn);
    addAndMakeVisible (importarBtn);
    importarBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento);
    importarBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
    fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
    importarBtn.onClick = [this] { if (onImportar) onImportar(); };
    recarregar();
}

void TelaIRs::recarregar()
{
    infos = BibliotecaIR::listar();
    montar();
    repaint();
}

void TelaIRs::montar()
{
    linhas.clear();
    if (areaLista.isEmpty()) return;
    const int lh = 62, gap = 8;
    int y = 0;
    auto adicionar = [&] (Linha l)
    {
        l.area = { 0, y, areaLista.getWidth(), lh };
        if (! l.modelo) l.btnApagar = l.area.reduced (10, 12).removeFromRight (86);
        linhas.push_back (l);
        y += lh + gap;
    };
    adicionar ({ utf8 ("Modelo interno (sem IR)"), utf8 ("Usa o seletor \"Caixa\" e o knob Microfone do pedal"), true });
    for (auto& i : infos)
    {
        Linha l { i.nome, {} };
        if (i.taxa > 0.0)
            l.info = juce::String (i.taxa / 1000.0, 1).replaceCharacter ('.', ',') + " kHz  " + utf8 ("·") + "  "
                     + juce::String (juce::roundToInt (i.ms)) + " ms";
        adicionar (l);
    }
    alturaConteudo = (float) y;
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagem);
}

void TelaIRs::resized()
{
    auto r = margens.subtractedFrom (getLocalBounds()).reduced (14, 10);
    auto topo = r.removeFromTop (56);
    const bool estreito = topo.getWidth() < 460;   // em pé: botões menores para o título respirar
    const int wF = estreito ? 92 : 110, wI = estreito ? 132 : 160;
    fecharBtn.setBounds (topo.removeFromRight (wF).withSizeKeepingCentre (wF, 46));
    topo.removeFromRight (8);
    importarBtn.setBounds (topo.removeFromRight (wI).withSizeKeepingCentre (wI, 46));
    topo.removeFromRight (10);
    areaTitulo = topo;
    r.removeFromTop (4);
    r.removeFromTop (44);   // explicação
    r.removeFromTop (8);
    if (r.getWidth() > 900) r = r.withSizeKeepingCentre (900, r.getHeight());
    areaLista = r;
    montar();
}

void TelaIRs::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawFittedText (utf8 ("IRs de caixa"), areaTitulo, juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (14.0f));
    auto expl = margens.subtractedFrom (getLocalBounds()).reduced (14, 10).withTrimmedTop (60).removeFromTop (44);
    g.drawFittedText (utf8 ("Importe arquivos .wav (ou um .zip com vários). Eles ficam guardados no app e entram nos presets. "
                            "Toque num IR para usar no pedal Caixa."), expl, juce::Justification::topLeft, 2, 0.8f);

    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (areaLista);
    const auto atual = engine.irAtual();
    const auto origem = areaLista.getPosition().toFloat() - juce::Point<float> (0.0f, rolagem);
    for (int k = 0; k < (int) linhas.size(); ++k)
    {
        const auto& l = linhas[(size_t) k];
        const auto a = l.area.toFloat() + origem;
        if (a.getBottom() < (float) areaLista.getY() || a.getY() > (float) areaLista.getBottom()) continue;
        const bool emUso = l.modelo ? atual.isEmpty() : l.nome == atual;
        g.setColour (k == apertado ? Paleta::painel2.brighter (0.15f) : Paleta::painel2);
        g.fillRoundedRectangle (a, 10.0f);
        g.setColour (emUso ? Paleta::acento : Paleta::borda);
        g.drawRoundedRectangle (a.reduced (1.0f), 10.0f, emUso ? 2.5f : 1.0f);

        auto in = a.reduced (14.0f, 8.0f);
        if (! l.btnApagar.isEmpty()) in.removeFromRight ((float) l.btnApagar.getWidth() + 10.0f);
        if (emUso)
        {
            g.setColour (Paleta::acento);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (utf8 ("EM USO"), in.removeFromRight (62.0f), juce::Justification::centredRight);
        }
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawFittedText (l.nome, in.removeFromTop (in.getHeight() * 0.55f).toNearestInt(), juce::Justification::bottomLeft, 1, 0.7f);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (l.info, in.toNearestInt(), juce::Justification::topLeft, 1, 0.8f);

        if (! l.btnApagar.isEmpty())
        {
            const auto b = l.btnApagar.toFloat() + origem;
            g.setColour (Paleta::fundo.withAlpha (0.7f));
            g.fillRoundedRectangle (b, 8.0f);
            g.setColour (Paleta::borda);
            g.drawRoundedRectangle (b, 8.0f, 1.0f);
            g.setColour (juce::Colour (0xffff6b5e));
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText ("Apagar", b, juce::Justification::centred);
        }
    }
    if (infos.empty())
    {
        auto r = areaLista.withTrimmedTop (80);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (16.0f));
        g.drawFittedText (textoApp ("Nenhum IR ainda. Toque em \"Importar IRs\" e escolha os arquivos. Muitos sites e fabricantes "
                                "oferecem pacotes de IR de caixa grátis para baixar."),
                          r.reduced (10, 0).removeFromTop (80), juce::Justification::centredTop, 3);
    }
}

void TelaIRs::mouseDown (const juce::MouseEvent& e)
{
    rolando = false;
    rolagemInicio = rolagem;
    apertado = -1;
    if (! areaLista.contains (e.getPosition())) return;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    for (int k = 0; k < (int) linhas.size(); ++k)
        if (linhas[(size_t) k].area.contains (p)) { apertado = k; repaint (areaLista); break; }
}

void TelaIRs::mouseDrag (const juce::MouseEvent& e)
{
    if (! rolando && std::abs (e.getDistanceFromDragStartY()) > 10) { rolando = true; apertado = -1; }
    if (! rolando) return;
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagemInicio - (float) e.getDistanceFromDragStartY());
    repaint (areaLista);
}

void TelaIRs::mouseUp (const juce::MouseEvent& e)
{
    const int estava = apertado;
    apertado = -1;
    repaint (areaLista);
    if (rolando || estava < 0 || estava >= (int) linhas.size() || ! areaLista.contains (e.getPosition())) return;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    const auto l = linhas[(size_t) estava];
    if (! l.area.contains (p)) return;
    if (l.btnApagar.contains (p)) { if (onApagar) onApagar (l.nome); return; }
    if (l.modelo) engine.usarModeloCaixa();
    else if (! engine.usarIR (l.nome)) { recarregar(); return; }   // arquivo sumiu: atualiza a lista
    repaint();
    if (onMudou) onMudou();
}

//==============================================================================
static const char* nomeComandoLooper (int n)
{
    switch (n)
    {
        case Looper::Pisar:    return "Gravar / tocar";
        case Looper::Parar:    return "Parar";
        case Looper::Limpar:   return "Apagar";
        case Looper::Desfazer: return "Desfazer";
        default:               return "";
    }
}

juce::String descreverMapeamento (const Mapeamento& m, AudioEngine& e, const Presets& p)
{
    auto& b = e.board();
    const int ip = m.pedal.isNotEmpty() ? b.indexOf (m.pedal.toStdString()) : -1;
    const auto nomePedal = ip >= 0 ? utf8 (b.pedal (ip).nome()) : m.pedal;
    using A = Mapeamento::Acao;
    switch (m.acao)
    {
        case A::PresetProx:  return utf8 ("Próximo preset");
        case A::PresetAnt:   return utf8 ("Preset anterior");
        case A::PresetPos:
        {
            auto t = utf8 ("Preset nº ") + juce::String (m.n + 1);
            if (m.n < p.repertorio.size()) t << "  (" << p.repertorio[m.n].nome << ")";
            return t;
        }
        case A::Pedal:       return nomePedal + utf8 (" · liga/desliga");
        case A::Looper:      return nomePedal + utf8 (" · ") + utf8 (nomeComandoLooper (m.n));
        case A::Param:
        {
            if (ip >= 0)
                if (const int k = b.pedal (ip).findParam (m.param.toStdString()); k >= 0)
                    return nomePedal + utf8 (" · ") + utf8 (b.pedal (ip).paramInfo (k).nome);
            return nomePedal + utf8 (" · ") + m.param;
        }
        case A::Entrada:     return utf8 ("Volume de entrada");
        case A::Saida:       return utf8 ("Volume de saída");
        case A::Mudo:        return utf8 ("MUDO (som liga/desliga)");
        case A::Afinador:    return utf8 ("Afinador (abre/fecha)");
        case A::FaixaTocar:  return utf8 ("Faixa de fundo · tocar/pausar");
        case A::FaixaVolume: return utf8 ("Faixa de fundo · volume");
    }
    return {};
}

juce::String estadoMapeamento (const Mapeamento& m, AudioEngine& e)
{
    auto& b = e.board();
    const int ip = m.pedal.isNotEmpty() ? b.indexOf (m.pedal.toStdString()) : -1;
    auto db = [] (float v) { return (v > 0.05f ? "+" : "") + juce::String (v, 1).replaceCharacter ('.', ',') + " dB"; };
    using A = Mapeamento::Acao;
    switch (m.acao)
    {
        case A::Pedal:
            if (ip < 0) return {};
            if (! b.montado (ip)) return utf8 ("não está na case");
            return b.pedal (ip).ligado.load() ? "LIGADO" : "DESLIGADO";
        case A::Param:
            if (ip >= 0)
                if (const int k = b.pedal (ip).findParam (m.param.toStdString()); k >= 0)
                {
                    const auto& in = b.pedal (ip).paramInfo (k);
                    const float v = b.pedal (ip).getParam (k);
                    if (in.escolhas != nullptr) return utf8 (in.escolhas[juce::jlimit (0, (int) in.max, juce::roundToInt (v))]);
                    return formatarValor (v, in);
                }
            return {};
        case A::Entrada:     return db (e.ganhoEntradaDb.load());
        case A::Saida:       return db (e.volumeSaidaDb.load());
        case A::FaixaVolume: return db (e.faixa().volumeDb.load());
        case A::Mudo:        return e.mudo.load() ? "MUDO" : "Som ligado";
        default:             return {};
    }
}

TelaMapa::TelaMapa (AudioEngine& e, Presets& p) : engine (e), presets (p)
{
    setOpaque (true);
    for (auto* b : { &fecharBtn, &adicionarBtn, &bluetoothBtn }) addAndMakeVisible (b);
    bluetoothBtn.setVisible (! engine.emPlugin);
    addChildComponent (cancelarBtn);
    adicionarBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento);
    adicionarBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
    fecharBtn.onClick = [this] { cancelarAprender(); if (onFechar) onFechar(); };
    adicionarBtn.onClick = [this] { menuAdicionar(); };
    cancelarBtn.onClick = [this] { cancelarAprender(); };
    bluetoothBtn.setTitle (utf8 ("Parear um controlador MIDI por Bluetooth"));
    bluetoothBtn.onClick = []
    {
        auto avisarBt = [] (const juce::String& t)
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon)
                                              .withTitle ("Bluetooth MIDI").withMessage (t).withButton ("OK", 0), nullptr);
        };
        if (! juce::BluetoothMidiDevicePairingDialogue::isAvailable())
        {
            avisarBt (textoApp ("Este aparelho não tem MIDI por Bluetooth. Use o controlador pelo cabo USB (com adaptador OTG)."));
            return;
        }
        juce::RuntimePermissions::request (juce::RuntimePermissions::bluetoothMidi, [avisarBt] (bool ok)
        {
            if (ok) juce::BluetoothMidiDevicePairingDialogue::open();
            else    avisarBt (utf8 ("Sem a permissão de Bluetooth o app não encontra o controlador. Libere em Configurações → Apps → Pedaleira → Permissões."));
        });
    };
}

void TelaMapa::abrir()
{
    mapa = engine.getMapa();
    cancelarAprender();
    rolagem = 0.0f;
    atualizarDispositivos();
    resized();
    repaint();
}

void TelaMapa::atualizarDispositivos()
{
    juce::StringArray nomes;
    for (auto& d : juce::MidiInput::getAvailableDevices()) nomes.addIfNotAlreadyThere (d.name);
    const auto t = engine.emPlugin ? utf8 ("No VST3 os comandos MIDI vêm do programa: mande o controlador para a pista do plugin.")
                 : nomes.isEmpty() ? textoApp ("Nenhum controlador MIDI conectado. Ligue pelo USB (adaptador OTG) ou pareie por Bluetooth.")
                                   : utf8 ("Conectado: ") + nomes.joinIntoString (", ");
    if (t != textoDispositivos) { textoDispositivos = t; repaint(); }
}

juce::Rectangle<int> TelaMapa::areaGuia (const juce::String& id) const
{
    if (id == "adicionar") return adicionarBtn.getBounds();
    if (id == "bluetooth") return bluetoothBtn.getBounds();
    if (id == "fechar")    return fecharBtn.getBounds();
    if (id == "dica")      return areaDica;
    if (id == "lista")     return areaLista;
    return {};
}

juce::String TelaMapa::descrever (const Mapeamento& m) const { return descreverMapeamento (m, engine, presets); }

void TelaMapa::opcoesDoPedal (juce::PopupMenu& menu, int idxPedal, std::vector<Mapeamento>& opcoes)
{
    auto& fx = engine.board().pedal (idxPedal);
    auto item = [&] (const juce::String& txt, Mapeamento m) { m.pedal = fx.id(); opcoes.push_back (m); menu.addItem ((int) opcoes.size(), txt); };
    Mapeamento m;
    m.acao = Mapeamento::Acao::Pedal;
    item (utf8 ("Liga / desliga"), m);
    if (dynamic_cast<Looper*> (&fx) != nullptr)
        for (int c : { (int) Looper::Pisar, (int) Looper::Parar, (int) Looper::Desfazer, (int) Looper::Limpar })
        {
            Mapeamento l;
            l.acao = Mapeamento::Acao::Looper;
            l.n = c;
            item (utf8 ("Looper: ") + utf8 (nomeComandoLooper (c)), l);
        }
    if (fx.numParams() > 0) menu.addSeparator();
    for (int k = 0; k < fx.numParams(); ++k)
    {
        const auto& in = fx.paramInfo (k);
        if (std::string (in.id) == "cc") continue;   // o CC do pedal de expressão não se controla por MIDI
        Mapeamento pm;
        pm.acao = Mapeamento::Acao::Param;
        pm.param = in.id;
        item ((in.escolhas != nullptr ? utf8 ("Seletor: ") : utf8 ("Knob: ")) + utf8 (in.nome), pm);
    }
}

void TelaMapa::mostrarMenu (juce::PopupMenu& menu, std::vector<Mapeamento> opcoes)
{
    juce::Component::SafePointer<TelaMapa> seguro (this);
    mostrarMenuToque (menu, &adicionarBtn, [seguro, opcoes] (int r)
    {
        if (seguro != nullptr && r <= (int) opcoes.size()) seguro->aprender (opcoes[(size_t) r - 1]);
    });
}

void TelaMapa::menuAdicionar()
{
    // 1º menu: o grupo. Os pedais da case aparecem direto (o mais comum); os outros, por categoria.
    using A = Mapeamento::Acao;
    auto& b = engine.board();
    const auto montados = b.getMontados();
    static const Category cats[] = { Category::Drive, Category::Modulacao, Category::Tempo, Category::Dinamica, Category::Filtro,
                                     Category::Pitch, Category::Amp, Category::Controle };
    juce::PopupMenu grupos;
    grupos.addItem (1, utf8 ("Trocar preset..."));
    grupos.addItem (2, utf8 ("Volumes, MUDO, afinador, faixa..."));
    if (! montados.empty())
    {
        grupos.addSectionHeader (utf8 ("Pedais na case"));
        for (int k = 0; k < (int) montados.size(); ++k) grupos.addItem (100 + montados[(size_t) k], utf8 (b.pedal (montados[(size_t) k]).nome()) + "...");
    }
    grupos.addSectionHeader (utf8 ("Outros pedais"));
    for (int c = 0; c < 8; ++c) grupos.addItem (10 + c, nomeCategoria (cats[c]) + "...");

    juce::Component::SafePointer<TelaMapa> seguro (this);
    mostrarMenuToque (grupos, &adicionarBtn, [seguro] (int g)
    {
        if (seguro == nullptr) return;
        auto& self = *seguro;
        std::vector<Mapeamento> op;
        auto item = [&op] (juce::PopupMenu& m, const juce::String& txt, A a, int n = 0)
        {
            Mapeamento mp;
            mp.acao = a;
            mp.n = n;
            op.push_back (mp);
            m.addItem ((int) op.size(), txt);
        };
        juce::PopupMenu menu;
        if (g == 1)
        {
            item (menu, utf8 ("Próximo preset"), A::PresetProx);
            item (menu, utf8 ("Preset anterior"), A::PresetAnt);
            menu.addSectionHeader (self.presets.repertorio.isEmpty() ? utf8 ("Ir direto para o nº (presets do instrumento)")
                                                                     : utf8 ("Ir direto para o nº do repertório"));
            const int nPos = juce::jlimit (8, 32, self.presets.repertorio.size());
            for (int k = 0; k < nPos; ++k)
                item (menu, utf8 ("Nº ") + juce::String (k + 1)
                                + (k < self.presets.repertorio.size() ? utf8 ("  ·  ") + self.presets.repertorio[k].nome : juce::String()),
                      A::PresetPos, k);
        }
        else if (g == 2)
        {
            item (menu, utf8 ("MUDO (som liga/desliga)"), A::Mudo);
            item (menu, utf8 ("Afinador (abre/fecha)"), A::Afinador);
            item (menu, utf8 ("Volume de entrada"), A::Entrada);
            item (menu, utf8 ("Volume de saída"), A::Saida);
            item (menu, utf8 ("Faixa de fundo: tocar/pausar"), A::FaixaTocar);
            item (menu, utf8 ("Faixa de fundo: volume"), A::FaixaVolume);
        }
        else if (g >= 100) { self.menuDoPedal (g - 100); return; }
        else
        {
            // categoria: escolher o pedal, depois o que mapear dele
            auto& bd = self.engine.board();
            juce::PopupMenu pedais;
            for (int i = 0; i < bd.size(); ++i)
                if (bd.pedal (i).categoria() == cats[g - 10]) pedais.addItem (i + 1, utf8 (bd.pedal (i).nome()) + "...");
            mostrarMenuToque (pedais, &self.adicionarBtn, [seguro] (int r) { if (seguro != nullptr) seguro->menuDoPedal (r - 1); });
            return;
        }
        self.mostrarMenu (menu, std::move (op));
    });
}
void TelaMapa::menuDoPedal (int idxPedal)
{
    if (idxPedal < 0 || idxPedal >= engine.board().size()) return;
    std::vector<Mapeamento> op;
    juce::PopupMenu menu;
    menu.addSectionHeader (utf8 ("Mapear ") + utf8 (engine.board().pedal (idxPedal).nome()));
    opcoesDoPedal (menu, idxPedal, op);
    mostrarMenu (menu, std::move (op));
}

void TelaMapa::aprender (const Mapeamento& m)
{
    pendente = m;
    esperando = true;
    engine.midiCapturado = -1;
    engine.midiAprendendo = true;
    cancelarBtn.setVisible (true);
    resized();
    repaint();
}

void TelaMapa::cancelarAprender()
{
    esperando = false;
    engine.midiAprendendo = false;
    cancelarBtn.setVisible (false);
    resized();
    repaint();
}

void TelaMapa::capturou (int gatilho)
{
    if (! esperando) return;
    esperando = false;
    cancelarBtn.setVisible (false);
    pendente.gatilho = gatilho;
    // reaprender a mesma ação troca o botão; o mesmo botão pode comandar várias ações
    mapa.erase (std::remove_if (mapa.begin(), mapa.end(), [this] (const Mapeamento& x) { return x.mesmaAcao (pendente); }), mapa.end());
    mapa.push_back (pendente);
    salvarNoMotor();
    resized();
    rolagem = juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight());   // mostra o novo (fica no fim)
    repaint();
}

void TelaMapa::salvarNoMotor()
{
    engine.setMapa (mapa);
    if (onMudou) onMudou();
}

void TelaMapa::montar()
{
    linhas.clear();
    const int lh = 66, gap = 8;
    const int w = areaLista.getWidth();
    for (int i = 0; i < (int) mapa.size(); ++i)
    {
        Linha l;
        l.i = i;
        l.area = { 0, i * (lh + gap), w, lh };
        auto b = l.area.reduced (10, 11);
        const bool estreito = w < 520;
        l.btnApagar = b.removeFromRight (estreito ? 70 : 90);
        b.removeFromRight (6);
        if (mapa[(size_t) i].liga()) l.btnModo = b.removeFromRight (estreito ? 78 : 104);
        linhas.push_back (l);
    }
    alturaConteudo = (float) (mapa.size() * (size_t) (lh + gap));
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagem);
}

void TelaMapa::resized()
{
    auto r = margens.subtractedFrom (getLocalBounds()).reduced (14, 10);
    auto topo = r.removeFromTop (56);
    const bool estreito = topo.getWidth() < 460;
    const int wF = estreito ? 92 : 110, wA = estreito ? 116 : 150;
    fecharBtn.setBounds (topo.removeFromRight (wF).withSizeKeepingCentre (wF, 46));
    topo.removeFromRight (8);
    adicionarBtn.setBounds (topo.removeFromRight (wA).withSizeKeepingCentre (wA, 46));
    topo.removeFromRight (10);
    areaTitulo = topo;
    r.removeFromTop (4);
    auto dica = r.removeFromTop (estreito ? 116 : 62);
    bluetoothBtn.setBounds (dica.removeFromRight (estreito ? 118 : 140).withSizeKeepingCentre (estreito ? 118 : 140, 42));
    dica.removeFromRight (10);
    areaDica = dica;
    r.removeFromTop (6);
    areaAprender = {};
    if (esperando)
    {
        areaAprender = r.removeFromTop (estreito ? 110 : 84);
        auto a = areaAprender.reduced (12, 0);
        cancelarBtn.setBounds (a.removeFromRight (110).withSizeKeepingCentre (110, 44));
        r.removeFromTop (8);
    }
    if (r.getWidth() > 900) r = r.withSizeKeepingCentre (900, r.getHeight());
    areaLista = r;
    montar();
}

void TelaMapa::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawFittedText (utf8 ("Mapeamento MIDI"), areaTitulo, juce::Justification::centredLeft, 1, 0.6f);

    auto d = areaDica;
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText (textoApp ("Toque em Adicionar, escolha o que controlar e pise no botão (ou mexa no knob) do controlador. "
                            "Um botão pode comandar várias coisas. Toque numa linha para trocar o botão."),
                      d.removeFromTop (d.getHeight() * 6 / 10), juce::Justification::topLeft, 3, 0.8f);
    const bool conectado = textoDispositivos.startsWith ("Conectado");
    g.setColour (conectado ? Paleta::ok : Paleta::alerta);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawFittedText (textoDispositivos, d, juce::Justification::centredLeft, 2, 0.8f);

    if (esperando)
    {
        const auto a = areaAprender.toFloat();
        g.setColour (Paleta::acento.withAlpha (0.15f));
        g.fillRoundedRectangle (a, 12.0f);
        g.setColour (Paleta::acento);
        g.drawRoundedRectangle (a.reduced (1.0f), 12.0f, 2.5f);
        auto t = areaAprender.reduced (14, 8).withTrimmedRight (cancelarBtn.getWidth() + 12);
        g.setFont (juce::FontOptions (15.0f));
        g.drawFittedText (utf8 ("Pise no botão ou mexa no knob do controlador para:"), t.removeFromTop (t.getHeight() / 2), juce::Justification::bottomLeft, 2, 0.8f);
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
        g.drawFittedText (descrever (pendente), t, juce::Justification::topLeft, 2, 0.7f);
    }

    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (areaLista);
    if (linhas.empty())
    {
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (utf8 ("Nenhum mapeamento ainda. Exemplos: um botão para o próximo preset, outro para ligar o Delay, "
                                "o pedal de expressão no volume de saída ou no Wah."),
                          areaLista.reduced (20), juce::Justification::centredTop, 3);
        return;
    }
    const auto origem = areaLista.getPosition().toFloat() - juce::Point<float> (0.0f, rolagem);
    for (auto& l : linhas)
    {
        const auto a = l.area.toFloat() + origem;
        if (a.getBottom() < (float) areaLista.getY() || a.getY() > (float) areaLista.getBottom()) continue;
        const auto& m = mapa[(size_t) l.i];
        g.setColour (l.i == apertado ? Paleta::painel2.brighter (0.15f) : Paleta::painel2);
        g.fillRoundedRectangle (a, 10.0f);
        g.setColour (Paleta::borda);
        g.drawRoundedRectangle (a.reduced (1.0f), 10.0f, 1.0f);

        auto in = a.reduced (10.0f, 10.0f);
        const float direita = (float) (l.btnModo.isEmpty() ? l.btnApagar.getX() : l.btnModo.getX()) + origem.x - 8.0f;
        in.setRight (direita);
        // etiqueta com o botão/knob do controlador
        const bool estreito = areaLista.getWidth() < 520;
        auto chip = in.removeFromLeft (estreito ? 66.0f : 84.0f).reduced (0.0f, 6.0f);
        g.setColour (Paleta::acento.withAlpha (0.2f));
        g.fillRoundedRectangle (chip, 8.0f);
        g.setColour (Paleta::acento);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawFittedText (AudioEngine::nomeGatilho (m.gatilho), chip.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        in.removeFromLeft (estreito ? 8.0f : 10.0f);
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (estreito ? 15.0f : 17.0f, juce::Font::bold));
        g.drawFittedText (descrever (m), in.removeFromTop (in.getHeight() * 0.56f).toNearestInt(), juce::Justification::bottomLeft, 1, 0.85f);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (13.0f));
        const auto sub = m.liga() ? (m.seguir ? utf8 ("segue o pedal: apertado = ligado") : utf8 ("cada pisada alterna"))
                       : m.continua() ? utf8 ("acompanha o knob / pedal de expressão")
                                      : utf8 ("na pisada");
        g.drawFittedText (sub, in.toNearestInt(), juce::Justification::topLeft, 1, 0.8f);

        auto botao = [&] (juce::Rectangle<int> b, const juce::String& txt, juce::Colour cor)
        {
            if (b.isEmpty()) return;
            const auto bb = b.toFloat() + origem;
            g.setColour (Paleta::fundo.withAlpha (0.7f));
            g.fillRoundedRectangle (bb, 8.0f);
            g.setColour (Paleta::borda);
            g.drawRoundedRectangle (bb, 8.0f, 1.0f);
            g.setColour (cor);
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawFittedText (txt, bb.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
        };
        botao (l.btnModo, m.seguir ? utf8 ("Seguir") : utf8 ("Alternar"), Paleta::texto);
        botao (l.btnApagar, utf8 ("Apagar"), juce::Colour (0xffff6b5e));
    }
}

void TelaMapa::mouseDown (const juce::MouseEvent& e)
{
    rolando = false;
    rolagemInicio = rolagem;
    apertado = -1;
    if (! areaLista.contains (e.getPosition())) return;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    for (auto& l : linhas)
        if (l.area.contains (p)) { apertado = l.i; repaint (areaLista); break; }
}

void TelaMapa::mouseDrag (const juce::MouseEvent& e)
{
    if (! rolando && std::abs (e.getDistanceFromDragStartY()) > 10) { rolando = true; apertado = -1; }
    if (! rolando) return;
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagemInicio - (float) e.getDistanceFromDragStartY());
    repaint (areaLista);
}

void TelaMapa::mouseUp (const juce::MouseEvent& e)
{
    const int estava = apertado;
    apertado = -1;
    repaint (areaLista);
    if (rolando || ! areaLista.contains (e.getPosition())) return;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    for (auto& l : linhas)
    {
        if (! l.area.contains (p) || l.i != estava) continue;
        auto& m = mapa[(size_t) l.i];
        if (l.btnApagar.contains (p))
        {
            mapa.erase (mapa.begin() + l.i);
            salvarNoMotor();
            resized();
            repaint();
        }
        else if (l.btnModo.contains (p))
        {
            m.seguir = ! m.seguir;
            salvarNoMotor();
            repaint();
        }
        else aprender (m);   // trocar o botão desta ação
        return;
    }
}
} // namespace ped

// ===== Manual (Manual.h) =====

namespace ped
{
//==============================================================================
GuiaManual::GuiaManual()
{
    setInterceptsMouseClicks (true, true);
    for (auto* b : { &sairBtn, &antBtn, &proxBtn }) addAndMakeVisible (b);
    antBtn.setButtonText (utf8 ("\xe2\x97\x80 Voltar"));
    proxBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento);
    proxBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
    sairBtn.onClick = [this] { sair(); };
    antBtn.onClick  = [this] { irPara (atual - 1); };
    proxBtn.onClick = [this] { if (atual + 1 >= (int) passos.size()) sair(); else irPara (atual + 1); };
}

void GuiaManual::iniciar (const juce::String& capitulo, std::vector<PassoManual> p)
{
    nomeCapitulo = capitulo;
    passos = std::move (p);
    atual = -1;
    setVisible (true);
    toFront (true);
    startTimerHz (30);
    irPara (0);
}

void GuiaManual::sair()
{
    if (atual >= 0 && atual < (int) passos.size() && passos[(size_t) atual].aoSair) passos[(size_t) atual].aoSair();
    atual = -1;
    stopTimer();
    setVisible (false);
    passos.clear();
    if (onSair) onSair();
}

void GuiaManual::irPara (int i)
{
    if (i < 0 || i >= (int) passos.size()) return;
    if (atual >= 0 && atual < (int) passos.size() && passos[(size_t) atual].aoSair) passos[(size_t) atual].aoSair();
    atual = i;
    inicioPasso = juce::Time::getMillisecondCounterHiRes();
    auto& p = passos[(size_t) i];
    if (p.acao) p.acao();
    toFront (false);   // a ação pode ter aberto uma tela por cima

    antBtn.setEnabled (i > 0);
    proxBtn.setButtonText (i + 1 >= (int) passos.size() ? utf8 ("Concluir \xe2\x9c\x93") : utf8 ("Próximo \xe2\x96\xb6"));
    posicionar();
    repaint();
}

juce::Rectangle<int> GuiaManual::alvoAtual() const
{
    if (atual < 0 || atual >= (int) passos.size() || ! passos[(size_t) atual].alvo) return {};
    auto r = passos[(size_t) atual].alvo();
    if (getParentComponent() != nullptr) r = getLocalArea (getParentComponent(), r);
    return r.getIntersection (getLocalBounds());
}

void GuiaManual::posicionar()
{
    if (atual < 0 || atual >= (int) passos.size()) return;
    const auto& p = passos[(size_t) atual];
    alvo = alvoAtual();
    if (! alvo.isEmpty()) alvo = alvo.expanded (6).getIntersection (getLocalBounds().reduced (2));

    // texto do balão: título + explicação; a altura sai da medida do texto
    juce::AttributedString as;
    as.append (nomeCapitulo.toUpperCase() + "  ·  " + juce::String (atual + 1) + "/" + juce::String ((int) passos.size()) + "\n",
               juce::Font (juce::FontOptions (13.0f, juce::Font::bold)), Paleta::acento);
    as.append (p.titulo + "\n", juce::Font (juce::FontOptions (21.0f, juce::Font::bold)), Paleta::texto);
    as.append (p.texto, juce::Font (juce::FontOptions (16.5f)), Paleta::texto.withAlpha (0.92f));
    as.setLineSpacing (3.0f);
    auto altura = [this, &as] (int largura)
    {
        layout.createLayout (as, (float) (largura - 36));
        return juce::jmin (getHeight() - 24, (int) std::ceil (layout.getHeight()) + 52 + 40);
    };

    // balão abaixo do destaque se couber; senão acima; senão ao lado; senão por cima, embaixo da tela
    int w = juce::jmin (getWidth() - 24, 600);
    int h = altura (w);
    juce::Rectangle<int> b (w, h);
    const int cx = alvo.isEmpty() ? getWidth() / 2 : alvo.getCentreX();
    b.setX (juce::jlimit (12, getWidth() - w - 12, cx - w / 2));
    const int dir = getWidth() - alvo.getRight() - 26, esq = alvo.getX() - 26;
    if (alvo.isEmpty())
        b.setY ((getHeight() - h) / 2);
    else if (alvo.getBottom() + 14 + h <= getHeight() - 8)
        b.setY (alvo.getBottom() + 14);
    else if (alvo.getY() - 14 - h >= 8)
        b.setY (alvo.getY() - 14 - h);
    else if (juce::jmax (dir, esq) >= 340)
    {
        w = juce::jmin (600, juce::jmax (dir, esq));
        h = altura (w);
        b = { dir >= esq ? alvo.getRight() + 14 : alvo.getX() - 14 - w,
              juce::jlimit (12, juce::jmax (12, getHeight() - h - 12), alvo.getCentreY() - h / 2), w, h };
    }
    else
        b.setY (getHeight() - h - 12);
    balao = b;

    auto in = balao.reduced (18, 14);
    auto linha = in.removeFromBottom (46);
    areaTexto = in;
    sairBtn.setBounds (linha.removeFromLeft (84));
    proxBtn.setBounds (linha.removeFromRight (juce::jmin (170, linha.getWidth() / 2)));
    linha.removeFromRight (8);
    antBtn.setBounds (linha.removeFromRight (juce::jmin (130, linha.getWidth() - 8)));
}

void GuiaManual::timerCallback()
{
    if (atual < 0 || atual >= (int) passos.size()) return;
    const double seg = (juce::Time::getMillisecondCounterHiRes() - inicioPasso) / 1000.0;
    pulso = 0.5f + 0.5f * std::sin ((float) seg * 5.0f);
    auto& p = passos[(size_t) atual];
    if (p.animacao)
    {
        const double d = juce::jmax (0.3, (double) p.duracao);
        // espera meio segundo antes de começar, para dar tempo de ler o título
        p.animacao (seg < 0.5 ? 0.0f : (float) std::fmod ((seg - 0.5) / d, 1.0));
    }
    // a tela embaixo pode ter mudado (abriu um painel, rolou): o destaque acompanha
    auto novo = alvoAtual();
    if (! novo.isEmpty()) novo = novo.expanded (6).getIntersection (getLocalBounds().reduced (2));
    if (novo != alvo) posicionar();
    repaint();
}

void GuiaManual::paint (juce::Graphics& g)
{
    // escurece tudo, menos o "buraco" em volta do que está sendo explicado
    juce::Path sombra;
    sombra.addRectangle (getLocalBounds().toFloat());
    if (! alvo.isEmpty())
    {
        sombra.addRoundedRectangle (alvo.toFloat(), 12.0f);
        sombra.setUsingNonZeroWinding (false);
    }
    g.setColour (juce::Colours::black.withAlpha (0.62f));
    g.fillPath (sombra);

    if (! alvo.isEmpty())
    {
        g.setColour (Paleta::acento.withAlpha (0.55f + 0.45f * pulso));
        g.drawRoundedRectangle (alvo.toFloat().expanded (1.0f + 3.0f * pulso), 13.0f, 3.5f);
        // seta do balão apontando para o destaque
        juce::Path seta;
        const float x = (float) juce::jlimit (balao.getX() + 24, balao.getRight() - 24, alvo.getCentreX());
        if (balao.getY() >= alvo.getBottom())
            seta.addTriangle (x - 12.0f, (float) balao.getY() + 1.0f, x + 12.0f, (float) balao.getY() + 1.0f, x, (float) balao.getY() - 12.0f);
        else if (balao.getBottom() <= alvo.getY())
            seta.addTriangle (x - 12.0f, (float) balao.getBottom() - 1.0f, x + 12.0f, (float) balao.getBottom() - 1.0f, x, (float) balao.getBottom() + 12.0f);
        g.setColour (Paleta::painel2);
        g.fillPath (seta);
    }

    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (balao.toFloat().translated (0.0f, 4.0f), 16.0f);
    g.setColour (Paleta::painel2);
    g.fillRoundedRectangle (balao.toFloat(), 16.0f);
    g.setColour (Paleta::acento);
    g.drawRoundedRectangle (balao.toFloat().reduced (1.0f), 16.0f, 2.0f);
    layout.draw (g, areaTexto.toFloat());
}

//==============================================================================
TelaManual::TelaManual()
{
    setOpaque (true);
    addAndMakeVisible (fecharBtn);
    fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
}

static juce::TextLayout textoCartao (const CapituloManual& c, int indice, float largura)
{
    juce::AttributedString as;
    as.append (juce::String (indice + 1) + ". " + c.nome + "\n", juce::Font (juce::FontOptions (21.0f, juce::Font::bold)), Paleta::texto);
    as.append (c.resumo + "\n", juce::Font (juce::FontOptions (15.5f)), Paleta::textoSec);
    juce::String passos;
    for (size_t k = 0; k < c.passos.size(); ++k)
        passos << (k == 0 ? "" : "   ") << juce::String ((int) k + 1) << ") " << c.passos[k].titulo;
    as.append (passos, juce::Font (juce::FontOptions (14.0f)), Paleta::texto.withAlpha (0.8f));
    as.setLineSpacing (3.0f);
    juce::TextLayout l;
    l.createLayout (as, largura);
    return l;
}

void TelaManual::resized()
{
    auto r = margens.subtractedFrom (getLocalBounds()).reduced (14, 10);
    auto topo = r.removeFromTop (58);
    fecharBtn.setBounds (topo.removeFromRight (110).withSizeKeepingCentre (110, 48));
    areaTitulo = topo.withTrimmedRight (8);
    r.removeFromTop (8);
    if (r.getWidth() > 900) r = r.withSizeKeepingCentre (900, r.getHeight());
    areaLista = r;

    cartoes.clear();
    int y = 0;
    const int w = areaLista.getWidth();
    const bool lado = w >= 700;   // largo: botão ao lado do texto
    for (size_t i = 0; i < capitulos.size(); ++i)
    {
        Cartao c;
        c.lado = lado;
        if (lado)
        {
            const auto l = textoCartao (capitulos[i], (int) i, (float) (w - 36 - 236));
            const int h = juce::jmax ((int) std::ceil (l.getHeight()) + 28, 46 + 28);
            c.area = { 0, y, w, h };
            c.botao = c.area.reduced (16, 14).removeFromRight (220).withSizeKeepingCentre (220, 46);
        }
        else
        {
            const auto l = textoCartao (capitulos[i], (int) i, (float) (w - 36));
            const int h = (int) std::ceil (l.getHeight()) + 28 + 58;
            c.area = { 0, y, w, h };
            c.botao = c.area.reduced (16, 14).removeFromBottom (46).removeFromRight (juce::jmin (220, w / 2));
        }
        cartoes.push_back (c);
        y += c.area.getHeight() + 12;
    }
    alturaConteudo = (float) y;
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagem);
}

void TelaManual::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);
    auto t = areaTitulo;
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawFittedText ("Manual", t.removeFromTop (t.getHeight() * 6 / 10), juce::Justification::bottomLeft, 1);
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText (textoApp ("Escolha um assunto e toque em \"Ver na tela\": o app mostra cada passo e faz o exemplo. "
                            "No fim, tudo volta como estava."),
                      t, juce::Justification::topLeft, 2, 0.8f);

    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (areaLista);
    const auto origem = areaLista.getPosition().toFloat() - juce::Point<float> (0.0f, rolagem);
    for (size_t i = 0; i < cartoes.size(); ++i)
    {
        const auto a = cartoes[i].area.toFloat() + origem;
        if (a.getBottom() < (float) areaLista.getY() || a.getY() > (float) areaLista.getBottom()) continue;
        g.setColour (Paleta::painel2);
        g.fillRoundedRectangle (a, 12.0f);
        g.setColour (Paleta::borda);
        g.drawRoundedRectangle (a.reduced (1.0f), 12.0f, 1.0f);
        const bool lado = cartoes[i].lado;
        const auto l = textoCartao (capitulos[i], (int) i, a.getWidth() - 36.0f - (lado ? 236.0f : 0.0f));
        l.draw (g, lado ? a.reduced (18.0f, 14.0f).withTrimmedRight (236.0f) : a.reduced (18.0f, 14.0f).withTrimmedBottom (58.0f));

        const auto b = cartoes[i].botao.toFloat() + origem;
        g.setColour ((int) i == apertado ? Paleta::acento.brighter (0.2f) : Paleta::acento);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (juce::Colour (0xff17181b));
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (utf8 ("Ver na tela \xe2\x96\xb6"), b, juce::Justification::centred);
    }
}

void TelaManual::mouseDown (const juce::MouseEvent& e)
{
    rolando = false;
    rolagemInicio = rolagem;
    apertado = -1;
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    for (size_t i = 0; i < cartoes.size(); ++i)
        if (areaLista.contains (e.getPosition()) && cartoes[i].area.contains (p)) { apertado = (int) i; repaint(); }
}

void TelaManual::mouseDrag (const juce::MouseEvent& e)
{
    if (! rolando && std::abs (e.getDistanceFromDragStartY()) > 10) { rolando = true; apertado = -1; }
    if (! rolando) return;
    rolagem = juce::jlimit (0.0f, juce::jmax (0.0f, alturaConteudo - (float) areaLista.getHeight()), rolagemInicio - (float) e.getDistanceFromDragStartY());
    repaint();
}

void TelaManual::mouseUp (const juce::MouseEvent& e)
{
    const int estava = apertado;
    apertado = -1;
    repaint();
    if (rolando || estava < 0 || ! areaLista.contains (e.getPosition())) return;
    // o cartão inteiro abre o passo a passo (o botão é só o convite)
    const auto p = e.getPosition() - areaLista.getPosition() + juce::Point<int> (0, juce::roundToInt (rolagem));
    if (cartoes[(size_t) estava].area.contains (p) && onVerNaTela) onVerNaTela (estava);
}
} // namespace ped
