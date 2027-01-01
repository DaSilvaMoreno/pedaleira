#include "MainComponent.h"
#include "../engine/AutoTeste.h"
#include "PedalTile.h"
#include "PedalPanel.h"
#include "TunerView.h"
#include "TelasExtras.h"
#include "Manual.h"

namespace ped
{
// Sugestão de onde salvar. No celular só o nome importa (o sistema pergunta a pasta).
static juce::File destinoSugerido (const juce::String& nome, juce::File::SpecialLocationType pasta)
{
   #if JUCE_WINDOWS || JUCE_MAC || JUCE_LINUX
    return juce::File::getSpecialLocation (pasta).getChildFile (nome);
   #else
    juce::ignoreUnused (pasta);
    return juce::File().getChildFile (nome);
   #endif
}

//==============================================================================
// Configurações de áudio em tela cheia (no celular, janelas de diálogo ficam ruins de usar).
class MainComponent::PainelConfig : public juce::Component
{
public:
    PainelConfig (AudioEngine& e)
        : engine (e)
    {
        setOpaque (true);
        if (! engine.emPlugin)   // no VST3 a placa é do DAW
        {
            // saída sempre estéreo: sem lista de canais ocupando a tela
            seletor = std::make_unique<juce::AudioDeviceSelectorComponent> (e.devices(), 1, 2, 2, 2, false, false, false, false);
            seletor->setItemHeight (36);
            vista.setViewedComponent (seletor.get(), false);
        }
        vista.setScrollBarsShown (true, false);
        addAndMakeVisible (vista);

        fecharBtn.onClick = [this] { if (onFechar) onFechar(); };
        addAndMakeVisible (fecharBtn);
        ajudaBtn.onClick = [this] { if (onComoLigar) onComoLigar(); };
        ajudaBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento);
        ajudaBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17181b));
        addChildComponent (ajudaBtn);
        ajudaBtn.setVisible (! engine.emPlugin);

        canalBox.addItem (juce::String::fromUTF8 ("Automático"), 3);
        canalBox.addItem ("Entrada 1", 1);
        canalBox.addItem ("Entrada 2", 2);
        canalBox.setSelectedId (engine.canalEntrada.load() < 0 ? 3 : engine.canalEntrada.load() + 1, juce::dontSendNotification);
        canalBox.onChange = [this] { const int id = canalBox.getSelectedId(); engine.canalEntrada = id == 3 ? -1 : id - 1; };
        addAndMakeVisible (canalBox);

        retornoBtn.setToggleState (engine.retorno().ligado.load(), juce::dontSendNotification);
        retornoBtn.onClick = [this] { engine.retorno().ligado = retornoBtn.getToggleState(); };
        addChildComponent (retornoBtn);
        retornoBtn.setVisible (! engine.emPlugin);

        usbBtn.setToggleState (engine.querUsbDireto(), juce::dontSendNotification);
        usbBtn.onClick = [this] { engine.usarUsbDireto (usbBtn.getToggleState()); mostrarSeletor(); };
        addChildComponent (usbBtn);
       #if JUCE_ANDROID
        usbBtn.setVisible (! engine.emPlugin);
       #endif
        mostrarSeletor();

        // pedaleiras e controladores MIDI: tela própria de mapeamento
        mapaBtn.onClick = [this] { if (onMapear) onMapear(); };
        addAndMakeVisible (mapaBtn);
    }

    std::function<void()> onFechar, onComoLigar, onMapear;
    juce::BorderSize<int> margens;

    juce::Rectangle<int> areaGuia (const juce::String& id) const   // manual
    {
        if (id == "canal")     return canalBox.getBounds().getUnion (areaCanal);
        if (id == "mapa")      return mapaBtn.getBounds().getUnion (areaMidi);
        if (id == "comoLigar") return ajudaBtn.getBounds();
        if (id == "audio")     return vista.getBounds();
        return {};
    }

    void mouseDown (const juce::MouseEvent&) override {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Paleta::fundo);
        // título e dica numa linha só (no celular deitado a altura é pouca)
        auto t = areaTitulo;
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        const int wTit = 70;
        g.drawText (utf8 ("Áudio"), t.removeFromLeft (wTit), juce::Justification::centredLeft);
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (engine.emPlugin ? utf8 ("A placa de som e o buffer são escolhidos no programa em que o plugin está aberto.")
                                           : utf8 ("Interface USB, iRig ou M-VAVE. Buffer menor = menos atraso."), t,
                          juce::Justification::centredLeft, 2, 0.8f);

        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawFittedText ("Canal do instrumento", areaCanal, juce::Justification::centredLeft, 2, 0.7f);
        g.drawFittedText (utf8 ("Controlador MIDI"), areaMidi, juce::Justification::centredLeft, 2, 0.7f);
        if (! areaMidiDica.isEmpty())
        {
            g.setColour (Paleta::textoSec);
            g.setFont (juce::FontOptions (13.0f));
            g.drawFittedText (utf8 ("Trocar preset, ligar e desligar pedais, knobs, volumes, MUDO e looper pelos botões do controlador (USB ou Bluetooth)."),
                              areaMidiDica, juce::Justification::topLeft, 2, 0.8f);
        }
    }

    void resized() override
    {
        auto r = margens.subtractedFrom (getLocalBounds()).reduced (12, 6);
        const bool deitado = getWidth() > getHeight();

        // topo fino: título + dica à esquerda, "Como ligar" e "Fechar" pequenos à direita
        auto topo = r.removeFromTop (40);
        fecharBtn.setBounds (topo.removeFromRight (90).withSizeKeepingCentre (90, 34));
        topo.removeFromRight (6);
        ajudaBtn.setBounds (topo.removeFromRight (110).withSizeKeepingCentre (110, 34));
        areaTitulo = topo.withTrimmedRight (8);
        r.removeFromTop (4);

        if (deitado)
        {
            // canal e MIDI lado a lado numa linha só; a dica do MIDI sai (está no manual)
            auto linha = r.removeFromTop (40);
            auto esq = linha.removeFromLeft (linha.getWidth() / 2).withTrimmedRight (10);
            auto dir = linha.withTrimmedLeft (10);
            canalBox.setBounds (esq.removeFromRight (juce::jmin (180, esq.getWidth() / 2)).reduced (0, 2));
            areaCanal = esq;
            mapaBtn.setBounds (dir.removeFromRight (juce::jmin (200, dir.getWidth() / 2)).reduced (0, 2));
            areaMidi = dir;
            areaMidiDica = {};
        }
        else
        {
            auto linha = r.removeFromTop (44);
            canalBox.setBounds (linha.removeFromRight (juce::jmin (200, linha.getWidth() / 2)).reduced (0, 2));
            areaCanal = linha;
            r.removeFromTop (6);
            auto m1 = r.removeFromTop (44);
            mapaBtn.setBounds (m1.removeFromRight (juce::jmin (220, m1.getWidth() / 2)).reduced (0, 2));
            areaMidi = m1;
            areaMidiDica = r.removeFromTop (36).withTrimmedTop (4);
        }
        r.removeFromTop (2);
        if (usbBtn.isVisible()) { usbBtn.setBounds (r.removeFromTop (32)); r.removeFromTop (2); }
        retornoBtn.setBounds (r.removeFromTop (32));
        r.removeFromTop (2);
        vista.setBounds (r);
        if (seletor != nullptr) seletor->setSize (r.getWidth() - vista.getScrollBarThickness(), juce::jmax (seletor->getHeight(), 100));
    }

    void visibilityChanged() override { if (isVisible()) mostrarSeletor(); }

private:
    // no modo direto a placa e o buffer do sistema não valem (e mexer neles reabriria o áudio do Android)
    void mostrarSeletor() { vista.setVisible (! engine.querUsbDireto()); }

    AudioEngine& engine;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> seletor;
    juce::Viewport vista;
    juce::TextButton fecharBtn { "Fechar" }, ajudaBtn { "Como ligar" };
    juce::ComboBox canalBox;
    juce::TextButton mapaBtn { "Mapeamento MIDI..." };
    juce::ToggleButton usbBtn { utf8 ("USB direto: menos atraso com interface USB (começa mudo; outros apps ficam sem som na interface)") };
    juce::ToggleButton retornoBtn { textoApp ("Cancelar retorno da interface (eco/microfonia quando a interface devolve o som do celular)") };
    juce::Rectangle<int> areaTitulo, areaCanal, areaMidi, areaMidiDica;
};

//==============================================================================
MainComponent::MainComponent (AudioEngine* externo)
    : motorProprio (externo == nullptr ? std::make_unique<AudioEngine>() : nullptr),
      engine (externo == nullptr ? *motorProprio : *externo)
{
    visual->entrar();
    setLookAndFeel (&visual->lnf);
    setOpaque (true);

    addAndMakeVisible (presetBox);
    presetBox.setTextWhenNothingSelected ("Escolha um preset");
    presetBox.onChange = [this]
    {
        const int i = presetBox.getSelectedId() - 1;
        if (i >= 0 && i < presets.lista().size()) { presets.aplicar (presets.lista()[i]); pedaisMudaram(); }
    };
    presetBox.onAbrir = [this] { abrirTelaPresets(); };
    atualizarPresets();

    for (auto* b : { &afinadorBtn, &mudoBtn, &configBtn, &gravarBtn, &focoBtn, &faixaBtn, &manualBtn }) addAndMakeVisible (b);
    if (engine.emPlugin) { gravarBtn.setVisible (false); faixaBtn.setVisible (false); }   // gravar e tocar músicas é com o DAW
    manualBtn.setTitle ("Manual do app");
    manualBtn.setTooltip ("Manual");
    manualBtn.setColour (juce::TextButton::buttonColourId, Paleta::acento.withAlpha (0.25f));
    manualBtn.setColour (juce::TextButton::textColourOffId, Paleta::acento);
    manualBtn.onClick = [this] { abrirManual(); };
    addChildComponent (salvarBtn);   // salvar agora fica na tela de presets ("Salvar atual")
    faixaBtn.setTitle (utf8 ("Faixa de fundo: tocar junto com uma música"));
    faixaBtn.setColour (juce::TextButton::buttonOnColourId, Paleta::acento);
    faixaBtn.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff17181b));
    faixaBtn.onClick = [this]
    {
        faixaAberta = ! faixaAberta;
        faixaBtn.setToggleState (faixaAberta, juce::dontSendNotification);
        if (faixaAberta) barraFaixa->atualizar();
        resized();
    };
    focoBtn.setTitle (utf8 ("Modo foco: um pedal grande por vez"));
    focoBtn.setColour (juce::TextButton::buttonOnColourId, Paleta::acento);
    focoBtn.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff17181b));
    focoBtn.onClick = [this] { alternarFoco(); };
    gravarBtn.setColour (juce::TextButton::buttonOnColourId, Paleta::perigo);
    gravarBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    gravarBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff6b5e));
    gravarBtn.onClick = [this] { alternarGravacao(); };
    salvarBtn.onClick = [this] { salvarPresetDialogo(); };
    configBtn.onClick = [this] { abrirConfiguracoes(); };

    // Mudo começa ligado (evita microfonia com o alto-falante do celular)
    mudoBtn.setClickingTogglesState (true);
    mudoBtn.setToggleState (engine.mudo.load(), juce::dontSendNotification);
    mudoBtn.setColour (juce::TextButton::buttonOnColourId, Paleta::perigo);
    mudoBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    mudoBtn.setColour (juce::TextButton::textColourOffId, Paleta::ok);
    mudoBtn.onClick = [this] { engine.mudo = mudoBtn.getToggleState(); atualizarMudo(); };
    atualizarMudo();

    afinadorBtn.setColour (juce::TextButton::buttonOnColourId, Paleta::ok.darker (0.3f));
    afinadorBtn.onClick = [this] { mostrarAfinador (! afinadorBtn.getToggleState()); };

    // ganho de entrada / volume de saída (o trilho é também o medidor)
    for (auto* s : { &entrada, &saida })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        s->setSliderSnapsToMousePosition (false);   // tocar não faz o volume pular
        s->setDoubleClickReturnValue (true, 0.0);
        s->setScrollWheelEnabled (true);
        addAndMakeVisible (s);
    }
    entrada.setRange (-24.0, 24.0, 0.5);
    saida.setRange (-60.0, 12.0, 0.5);
    entrada.setTitle ("Ganho de entrada");
    saida.setTitle (utf8 ("Volume de saída"));
    entrada.onValueChange = [this] { engine.ganhoEntradaDb = (float) entrada.getValue(); repaint (areaEntradaTxt); };
    saida.onValueChange   = [this] { engine.volumeSaidaDb  = (float) saida.getValue();   repaint (areaSaidaTxt); };

    cadeia = std::make_unique<CadeiaPedais> (engine.board());
    cadeia->onSelecionar = [this] (int idx) { selecionarPedal (idx); abrirPainel (true); };
    cadeia->onMontagemMudou = [this] (int idx)
    {
        if (idx >= 0) selecionarPedal (idx);   // pedal novo: já mostra os ajustes dele
        else          pedaisMudaram();         // removido: escolhe outro
    };
    addAndMakeVisible (*cadeia);

    foco = std::make_unique<ModoFoco> (engine.board(), *cadeia);
    foco->onSelecionar   = [this] (int idx) { selecionarPedal (idx); };
    foco->onAbrirAjustes = [this] (int idx) { selecionarPedal (idx); if (! paisagem) abrirPainel (true); };
    foco->onAdicionar    = [this] { alternarFoco(); cadeia->abrirGaveta(); };
    addChildComponent (*foco);

    telaPresets = std::make_unique<TelaPresets> (presets, engine.board());
    telaPresets->onFechar = [this] { telaPresets->setVisible (false); };
    telaPresets->onEscolher = [this] (int i) { telaPresets->setVisible (false); presetBox.setSelectedId (i + 1); };
    telaPresets->onSalvarAtual = [this] { salvarPresetDialogo(); };
    telaPresets->onAtualizar = [this] (int i) { atualizarPreset (i); };
    telaPresets->onApagar = [this] (int i) { apagarPreset (i); };
    telaPresets->onExportar = [this] (int i) { exportarPreset (i); };
    telaPresets->onImportar = [this] { importarPreset(); };
    telaPresets->onMapearMidi = [this] { abrirMapa(); };
    addChildComponent (*telaPresets);

    barraFaixa = std::make_unique<BarraFaixa> (engine.faixa());
    barraFaixa->onEscolher = [this] { escolherFaixa(); };
    addChildComponent (*barraFaixa);
    if (! engine.emPlugin) carregarFaixaSalva();

    avisoPreset.setJustificationType (juce::Justification::centred);
    avisoPreset.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    avisoPreset.setColour (juce::Label::backgroundColourId, juce::Colour (0xee17181b));
    avisoPreset.setColour (juce::Label::outlineColourId, Paleta::acento);
    avisoPreset.setColour (juce::Label::textColourId, Paleta::texto);
    avisoPreset.setInterceptsMouseClicks (false, false);
    addChildComponent (avisoPreset);
    carregarMidi();

    tunerView = std::make_unique<TunerView>();
    tunerView->onFechar = [this] { mostrarAfinador (false); };
    addChildComponent (*tunerView);

    if (! engine.emPlugin && ! presets.carregarUltimo())
        presets.aplicar (presets.lista()[0]);
    engine.estadoTrocado = false;
    mostrarNomePreset();   // mostra de novo o nome do último preset
    entrada.setValue (engine.ganhoEntradaDb.load(), juce::dontSendNotification);
    saida.setValue (engine.volumeSaidaDb.load(), juce::dontSendNotification);

    pedaisMudaram();
    if (! engine.emPlugin)
    {
   #if JUCE_WINDOWS
    // a janela aparece primeiro: abrir um fone Bluetooth, por exemplo, leva uns 5 s
    abrindoAudio = true;
    juce::Component::SafePointer<MainComponent> seguro (this);
    juce::Timer::callAfterDelay (400, [seguro]
    {
        if (seguro == nullptr) return;
        seguro->engine.iniciar();
        seguro->abrindoAudio = false;
    });
   #else
    engine.iniciar();
   #endif
    }
   #if JUCE_DEBUG
    AutoTeste::talvezRodar();   // só se o arquivo-sinal existir (desenvolvimento)
   #endif
    startTimerHz (20);   // medidores, LEDs e afinador: 20 Hz basta
    setSize (420, 800);
}

MainComponent::~MainComponent()
{
    stopTimer();
    presets.salvarUltimo();
    if (engine.emPlugin)
    {
        // o motor continua vivo depois que a janela fecha: não pode ficar mudo no afinador nem com os exemplos do manual
        engine.afinadorAtivo = false;
        if (guia != nullptr && guia->isVisible())
        {
            engine.carregarEstado (antesManual.estado);
            presets.nomeAtual = antesManual.nome;
        }
    }
    painel = nullptr;
    foco = nullptr;
    telaPresets = nullptr;
    barraFaixa = nullptr;
    comoLigar = nullptr;
    telaIRs = nullptr;
    telaMapa = nullptr;
    guia = nullptr;
    telaManual = nullptr;
    cadeia = nullptr;
    tunerView = nullptr;
    config = nullptr;
    setLookAndFeel (nullptr);
    visual->sair();
}

void MainComponent::mostrarNomePreset()
{
    int id = 0;
    for (int i = 0; i < presets.lista().size(); ++i)
        if (presets.nomeAtual.isNotEmpty() && presets.lista()[i].nome == presets.nomeAtual) { id = i + 1; break; }
    presetBox.setSelectedId (id, juce::dontSendNotification);
}

//==============================================================================
void MainComponent::abrirMenuPresets()
{
    juce::PopupMenu menu;
    const int atual = presetBox.getSelectedId();
    bool primeira = true;
    for (auto perfil : { Presets::Perfil::Guitarra, Presets::Perfil::Baixo, Presets::Perfil::Violao })
    {
        if (! primeira) menu.addColumnBreak();
        primeira = false;
        menu.addSectionHeader (Presets::nomePerfil (perfil));
        int naColuna = 0;
        for (int i = 0; i < presets.lista().size(); ++i)
        {
            const auto& p = presets.lista()[i];
            if (! p.fabrica || p.perfil != perfil) continue;
            if (naColuna == 5) { menu.addColumnBreak(); menu.addSectionHeader (" "); naColuna = 0; }   // cabe sem rolar
            ++naColuna;
                menu.addItem (i + 1, p.nome.fromFirstOccurrenceOf (utf8 (" · "), false, false).isNotEmpty()
                                         ? p.nome.fromFirstOccurrenceOf (utf8 (" · "), false, false) : p.nome, true, i + 1 == atual);
        }
    }
    bool temUsuario = false;
    for (auto& p : presets.lista()) temUsuario |= ! p.fabrica;
    if (temUsuario)
    {
        menu.addColumnBreak();
        menu.addSectionHeader ("Meus presets");
        for (int i = 0; i < presets.lista().size(); ++i)
            if (! presets.lista()[i].fabrica) menu.addItem (i + 1, presets.lista()[i].nome, true, i + 1 == atual);
    }
    juce::Component::SafePointer<MainComponent> seguro (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBox).withStandardItemHeight (36),
                        [seguro] (int r)
                        {
                            if (seguro != nullptr && r > 0) seguro->presetBox.setSelectedId (r);   // dispara onChange
                        });
}

void MainComponent::atualizarPresets()
{
    presetBox.clear (juce::dontSendNotification);
    // fábrica agrupada por instrumento; depois os do usuário
    for (auto perfil : { Presets::Perfil::Guitarra, Presets::Perfil::Baixo, Presets::Perfil::Violao })
    {
        bool cab = false;
        for (int i = 0; i < presets.lista().size(); ++i)
        {
            const auto& p = presets.lista()[i];
            if (! p.fabrica || p.perfil != perfil) continue;
            if (! cab) { presetBox.addSectionHeading (Presets::nomePerfil (perfil) + utf8 (" · fábrica")); cab = true; }
            presetBox.addItem (p.nome, i + 1);
        }
    }
    bool usu = false;
    for (int i = 0; i < presets.lista().size(); ++i)
    {
        const auto& p = presets.lista()[i];
        if (p.fabrica) continue;
        if (! usu) { presetBox.addSectionHeading ("Meus presets"); usu = true; }
        presetBox.addItem (p.nome + "  (" + Presets::nomePerfil (p.perfil) + ")", i + 1);
    }
}

void MainComponent::atualizarMudo()
{
    const bool m = engine.mudo.load();
    mudoBtn.setToggleState (m, juce::dontSendNotification);
    mudoBtn.setButtonText (m ? "MUDO" : "Som ligado");
}

void MainComponent::mostrarAfinador (bool on)
{
    engine.afinadorAtivo = on;
    afinadorBtn.setToggleState (on, juce::dontSendNotification);
    tunerView->setVisible (on);
    if (on) tunerView->toFront (true);
}

void MainComponent::alternarFoco()
{
    modoFoco = ! modoFoco;
    focoBtn.setToggleState (modoFoco, juce::dontSendNotification);
    focoBtn.setButtonText (modoFoco ? "Case" : "Foco");
    if (modoFoco) { foco->atualizarOrdem(); foco->setSelecionado (selecionado); }
    painelAberto = false;
    resized();
}

//==============================================================================
static void avisar (const juce::String& titulo, const juce::String& texto);   // (definida mais abaixo)

void MainComponent::exportarPreset (int i)
{
    if (i < 0 || i >= presets.lista().size()) return;
    const auto texto = presets.exportar (presets.lista()[i]);
    const auto nome = juce::File::createLegalFileName (presets.lista()[i].nome) + Presets::extensaoExportada();
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Salvar preset para enviar"), destinoSugerido (nome, juce::File::userDocumentsDirectory), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
        [texto] (const juce::FileChooser& fc)
        {
            auto url = fc.getURLResult();
            if (url.isEmpty()) return;
            bool ok = false;
            {
                auto os = url.isLocalFile() ? std::unique_ptr<juce::OutputStream> (url.getLocalFile().createOutputStream())
                                            : url.createOutputStream();
                if (os != nullptr)
                {
                    if (auto* fos = dynamic_cast<juce::FileOutputStream*> (os.get())) { fos->setPosition (0); fos->truncate(); }
                    ok = os->writeText (texto, false, false, nullptr);
                    os->flush();
                    if (auto* fos = dynamic_cast<juce::FileOutputStream*> (os.get())) ok = ok && fos->getStatus().wasOk();
                }
            }
            if (ok) avisar ("Preset salvo", utf8 ("Agora é só mandar o arquivo (WhatsApp, e-mail, Drive...). Quem receber abre em Presets → Meus presets → Importar preset."));
            else    avisar ("Preset", utf8 ("Não deu para salvar o arquivo."));
        });
}

void MainComponent::importarPreset()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Escolha o arquivo do preset"), juce::File(), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto url = fc.getURLResult();
            if (url.isEmpty()) return;
            juce::String nomeArquivo = url.getFileName();
           #if JUCE_ANDROID
            if (! url.isLocalFile())
                if (const auto n = juce::AndroidDocument::fromDocument (url).getInfo().getName(); n.isNotEmpty()) nomeArquivo = n;
           #endif
            juce::String texto;
            {
                auto in = url.isLocalFile() ? std::unique_ptr<juce::InputStream> (url.getLocalFile().createInputStream())
                                            : url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress));
                if (in != nullptr && in->getTotalLength() < 2 * 1024 * 1024) texto = in->readEntireStreamAsString();
            }
            const auto nome = presets.importar (texto, juce::URL::removeEscapeChars (nomeArquivo));
            if (nome.isEmpty())
            {
                avisar ("Importar preset", utf8 ("Esse arquivo não é um preset da Pedaleira."));
                return;
            }
            atualizarPresets();
            if (telaPresets != nullptr) telaPresets->recarregar();
            avisar ("Preset importado", utf8 ("\"") + nome + utf8 ("\" está em Meus presets."));
        });
}

std::vector<int> MainComponent::presetsDoInstrumento() const
{
    // com repertório montado, o pedal passa só por ele (na ordem do show)
    if (auto rep = presets.indicesRepertorio(); ! rep.empty()) return rep;
    // sem repertório: mesma ordem da lista, fábrica do instrumento atual, depois os do usuário desse instrumento
    const int atual = presetBox.getSelectedId() - 1;
    const auto perfil = atual >= 0 && atual < presets.lista().size() ? presets.lista()[atual].perfil : Presets::Perfil::Guitarra;
    std::vector<int> v;
    for (bool fab : { true, false })
        for (int i = 0; i < presets.lista().size(); ++i)
            if (presets.lista()[i].fabrica == fab && presets.lista()[i].perfil == perfil) v.push_back (i);
    return v;
}

void MainComponent::trocarPresetMidi (int passos)
{
    const auto v = presetsDoInstrumento();
    if (v.empty()) return;
    const int atual = presetBox.getSelectedId() - 1;
    // preset atual fora da lista (ex.: repertório): "próximo" vai para o primeiro, "anterior" para o último
    int pos = passos > 0 ? -1 : 0;
    for (int k = 0; k < (int) v.size(); ++k) if (v[(size_t) k] == atual) { pos = k; break; }
    const int n = (int) v.size();
    pos = ((pos + passos) % n + n) % n;
    presetBox.setSelectedId (v[(size_t) pos] + 1);   // dispara onChange: aplica
    mostrarAvisoPreset (pos, n);
}

void MainComponent::presetPorPrograma (int n)
{
    const auto v = presetsDoInstrumento();
    if (n < 0 || n >= (int) v.size()) return;
    presetBox.setSelectedId (v[(size_t) n] + 1);
    mostrarAvisoPreset (n, (int) v.size());
}

void MainComponent::mostrarAvisoPreset (int pos, int total)
{
    // nome grande no meio da tela: dá para ler de pé, olhando para baixo
    const int i = presetBox.getSelectedId() - 1;
    if (i < 0 || i >= presets.lista().size()) return;
    const bool comRepertorio = ! presets.indicesRepertorio().empty();
    const auto prefixo = comRepertorio && pos >= 0 ? juce::String (pos + 1) + "/" + juce::String (total) + "  " : juce::String();
    mostrarAviso (prefixo + presets.lista()[i].nome, 30.0f, 30);   // 1,5 s
}

void MainComponent::mostrarAviso (const juce::String& texto, float fonte, int ticks)
{
    avisoPreset.setFont (juce::FontOptions (fonte, juce::Font::bold));
    avisoPreset.setText (texto, juce::dontSendNotification);
    const int w = juce::jmin (getWidth() - 40, 600);
    avisoPreset.setBounds (juce::Rectangle<int> (w, fonte > 26.0f ? 90 : 70).withCentre (getLocalBounds().getCentre()));
    avisoPreset.setVisible (true);
    avisoPreset.toFront (false);
    avisoConta = ticks;
}

juce::File MainComponent::arquivoMidi() { return Presets::arquivoUltimo().getSiblingFile ("midi-mapa.json"); }

void MainComponent::carregarMidi()
{
    std::vector<Mapeamento> mapa;
    const auto v = juce::JSON::parse (arquivoMidi());
    if (auto* a = v["mapa"].getArray())
    {
        for (auto& item : *a)
            if (Mapeamento m; Mapeamento::deVar (item, m)) mapa.push_back (m);
    }
    else
    {
        // versão anterior: só "próximo" e "anterior" em midi.txt
        const auto antigo = Presets::arquivoUltimo().getSiblingFile ("midi.txt");
        const auto partes = juce::StringArray::fromTokens (antigo.loadFileAsString(), " ", "");
        for (int k = 0; k < juce::jmin (2, partes.size()); ++k)
            if (const int g = partes[k].getIntValue(); g >= 0 && g <= 255)
            {
                Mapeamento m;
                m.gatilho = g;
                m.acao = k == 0 ? Mapeamento::Acao::PresetProx : Mapeamento::Acao::PresetAnt;
                mapa.push_back (m);
            }
        if (! mapa.empty()) { engine.setMapa (mapa); salvarMidi(); antigo.deleteFile(); }
    }
    engine.setMapa (std::move (mapa));
}

void MainComponent::salvarMidi()
{
    juce::Array<juce::var> a;
    for (auto& m : engine.getMapa()) a.add (m.paraVar());
    auto* raiz = new juce::DynamicObject();
    raiz->setProperty ("versao", 1);
    raiz->setProperty ("mapa", a);
    arquivoMidi().replaceWithText (juce::JSON::toString (juce::var (raiz)));
}

void MainComponent::abrirMapa()
{
    if (telaMapa == nullptr)
    {
        telaMapa = std::make_unique<TelaMapa> (engine, presets);
        telaMapa->onFechar = [this] { telaMapa->setVisible (false); };
        telaMapa->onMudou = [this] { salvarMidi(); };
        addChildComponent (*telaMapa);
    }
    telaMapa->abrir();
    telaMapa->setVisible (true);
    telaMapa->toFront (true);
    resized();
}

void MainComponent::mapearPedal (int idx)
{
    abrirMapa();
    telaMapa->menuDoPedal (idx);
}

void MainComponent::abrirTelaPresets()
{
    telaPresets->abrir();
    telaPresets->setVisible (true);
    telaPresets->toFront (true);
    resized();
}

void MainComponent::atualizarPreset (int i)
{
    if (i < 0 || i >= presets.lista().size()) return;
    const auto item = presets.lista()[i];
    juce::Component::SafePointer<MainComponent> seguro (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon).withTitle ("Atualizar preset")
                                      .withMessage (utf8 ("Gravar a pedaleira de agora por cima de \"") + item.nome + "\"?")
                                      .withButton ("Atualizar", 1).withButton ("Cancelar", 0),
        [seguro, item] (int r)
        {
            if (seguro == nullptr || r != 1) return;
            seguro->presets.salvar (item.nome, item.perfil);
            seguro->atualizarPresets();
            seguro->telaPresets->recarregar();
        });
}

void MainComponent::apagarPreset (int i)
{
    if (i < 0 || i >= presets.lista().size()) return;
    const auto item = presets.lista()[i];
    juce::Component::SafePointer<MainComponent> seguro (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon).withTitle ("Apagar preset")
                                      .withMessage (utf8 ("Apagar \"") + item.nome + utf8 ("\"? Não dá para desfazer."))
                                      .withButton ("Apagar", 1).withButton ("Cancelar", 0),
        [seguro, item] (int r)
        {
            if (seguro == nullptr || r != 1) return;
            seguro->presets.apagar (item);
            seguro->atualizarPresets();
            seguro->telaPresets->recarregar();
        });
}

void MainComponent::pedaisMudaram()
{
    cadeia->atualizarOrdem();
    if (foco != nullptr) foco->atualizarOrdem();
    const auto montados = engine.board().getMontados();
    if (std::find (montados.begin(), montados.end(), selecionado) == montados.end())
    {
        selecionado = montados.empty() ? -1 : montados.front();
        painelAberto = false;
    }
    selecionarPedal (selecionado);
}

void MainComponent::selecionarPedal (int idx)
{
    if (idx >= engine.board().size()) return;
    selecionado = idx;
    cadeia->setSelecionado (idx);
    if (foco != nullptr && idx >= 0) foco->setSelecionado (idx);
    montarParametros();
}

bool MainComponent::voltar()
{
    // 1) menus e avisos (são modais)
    if (auto* mm = juce::ModalComponentManager::getInstance(); mm != nullptr && mm->getNumModalComponents() > 0)
    {
        if (auto* topo = mm->getModalComponent (0)) { topo->exitModalState (0); return true; }
    }
    // 2) telas por cima da case, da mais "alta" para a mais baixa
    if (guia != nullptr && guia->ativo()) { guia->sair(); return true; }
    if (telaManual != nullptr && telaManual->isVisible()) { telaManual->setVisible (false); return true; }
    if (cadeia != nullptr && cadeia->fecharGaveta()) return true;
    if (comoLigar != nullptr && comoLigar->isVisible()) { comoLigar->setVisible (false); return true; }
    if (telaMapa != nullptr && telaMapa->isVisible())
    {
        if (telaMapa->aprendendo()) telaMapa->cancelarAprender();
        else telaMapa->setVisible (false);
        return true;
    }
    if (telaIRs != nullptr && telaIRs->isVisible()) { telaIRs->setVisible (false); return true; }
    if (telaPresets != nullptr && telaPresets->isVisible()) { telaPresets->setVisible (false); return true; }
    if (config != nullptr && config->isVisible()) { config->setVisible (false); resized(); return true; }
    if (tunerView != nullptr && tunerView->isVisible())
    {
        mostrarAfinador (false);
        afinadorBtn.setToggleState (false, juce::dontSendNotification);
        return true;
    }
    if (painelAberto) { abrirPainel (false); return true; }
    return false;   // nada aberto: o Android faz o padrão (sai do app)
}

void MainComponent::abrirPainel (bool abrir)
{
    painelAberto = abrir && selecionado >= 0;
    resized();
}

void MainComponent::moverPedal (int idx, int delta)
{
    auto ordem = engine.board().getMontados();
    auto it = std::find (ordem.begin(), ordem.end(), idx);
    if (it == ordem.end()) return;
    const auto pos = (int) std::distance (ordem.begin(), it);
    const int novo = juce::jlimit (0, (int) ordem.size() - 1, pos + delta);
    ordem.erase (ordem.begin() + pos);
    ordem.insert (ordem.begin() + novo, idx);
    engine.board().setMontados (ordem);
    cadeia->atualizarOrdem();
}

void MainComponent::montarParametros()
{
    painel = nullptr;
    if (selecionado < 0) { resized(); repaint(); return; }
    painel = std::make_unique<PainelPedal> (engine.board().pedal (selecionado), [this] { escolherIR(); });
    painel->setOnFechar ([this] { abrirPainel (false); });
    painel->setOnMidi ([this] { mapearPedal (selecionado); });
    // acima da case, abaixo do afinador/config
    addChildComponent (*painel, juce::jmax (getIndexOfChildComponent (cadeia.get()), getIndexOfChildComponent (foco.get())) + 1);
    resized();
}

//==============================================================================
juce::BorderSize<int> MainComponent::margensSeguras() const
{
    juce::BorderSize<int> b;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        b = d->safeAreaInsets;
    return b;
}

void MainComponent::resized()
{
    if (cadeia == nullptr) return;

    const auto total = getLocalBounds();
    const auto m = margensSeguras();
    tunerView->setBounds (total);
    tunerView->setMargens (m);
    if (config != nullptr) { config->margens = m; config->setBounds (total); config->resized(); }
    if (comoLigar != nullptr) { comoLigar->margens = m; comoLigar->setBounds (total); comoLigar->resized(); }
    if (telaIRs != nullptr) { telaIRs->margens = m; telaIRs->setBounds (total); telaIRs->resized(); }
    if (telaMapa != nullptr) { telaMapa->margens = m; telaMapa->setBounds (total); telaMapa->resized(); }
    if (telaManual != nullptr) { telaManual->margens = m; telaManual->setBounds (total); telaManual->resized(); }
    if (guia != nullptr) guia->setBounds (total);
    telaPresets->margens = m;
    telaPresets->setBounds (total);
    telaPresets->resized();

    auto r = m.subtractedFrom (total).reduced (8, 4);
    paisagem = getWidth() > getHeight();
    const int bh = 38, gap = 6;

    // nível: rótulo pequeno em cima (14) e o trilho/medidor embaixo
    auto nivel = [] (juce::Rectangle<int> a, juce::Rectangle<int>& txt, juce::Slider& s)
    {
        txt = a.removeFromTop (14);
        s.setBounds (a);
    };

    if (! paisagem)
    {
        auto l1 = r.removeFromTop (bh);
        manualBtn.setBounds (l1.removeFromRight (40)); l1.removeFromRight (gap);
        configBtn.setBounds (l1.removeFromRight (68)); l1.removeFromRight (gap);
        if (! engine.emPlugin) { faixaBtn.setBounds (l1.removeFromRight (62));  l1.removeFromRight (gap); }
        focoBtn.setBounds (l1.removeFromRight (62));   l1.removeFromRight (gap);
        presetBox.setBounds (l1);
        r.removeFromTop (gap);

        auto l2 = r.removeFromTop (bh);
        afinadorBtn.setBounds (l2.removeFromLeft (84)); l2.removeFromLeft (gap);
        mudoBtn.setBounds (l2.removeFromLeft (86));     l2.removeFromLeft (gap);
        if (! engine.emPlugin) { gravarBtn.setBounds (l2.removeFromLeft (56));   l2.removeFromLeft (gap + 2); }
        auto e = l2.removeFromLeft ((l2.getWidth() - 8) / 2);
        l2.removeFromLeft (8);
        nivel (e, areaEntradaTxt, entrada);
        nivel (l2, areaSaidaTxt, saida);
    }
    else
    {
        auto l1 = r.removeFromTop (bh);
        const int nivelW = juce::jlimit (100, 190, l1.getWidth() / 8);
        auto s = l1.removeFromRight (nivelW); l1.removeFromRight (10);
        auto e = l1.removeFromRight (nivelW); l1.removeFromRight (10);
        nivel (e, areaEntradaTxt, entrada);
        nivel (s, areaSaidaTxt, saida);
        manualBtn.setBounds (l1.removeFromRight (42));    l1.removeFromRight (gap);
        configBtn.setBounds (l1.removeFromRight (70));    l1.removeFromRight (gap);
        focoBtn.setBounds (l1.removeFromRight (66));      l1.removeFromRight (gap);
        if (! engine.emPlugin)
        {
            faixaBtn.setBounds (l1.removeFromRight (66));     l1.removeFromRight (gap);
            gravarBtn.setBounds (l1.removeFromRight (62));    l1.removeFromRight (gap);
        }
        mudoBtn.setBounds (l1.removeFromRight (92));      l1.removeFromRight (gap);
        afinadorBtn.setBounds (l1.removeFromRight (84));  l1.removeFromRight (gap);
        presetBox.setBounds (l1);
    }
    areaStatus = {};
    areaTopo = { total.getX(), 0, total.getWidth(), r.getY() + 3 };
    r.removeFromTop (5);

    // faixa de fundo: barra embaixo (duas linhas em pé, uma deitado)
    barraFaixa->setVisible (faixaAberta);
    if (faixaAberta) barraFaixa->setBounds (r.removeFromBottom (paisagem ? 60 : 132));

    // a case ocupa o resto da tela; os ajustes do pedal abrem por cima dela
    cadeia->setBounds (r);
    foco->setBounds (r);
    cadeia->setVisible (! modoFoco);
    foco->setVisible (modoFoco);
    areaVazia = r;
    const bool focoComPainel = modoFoco && paisagem;
    foco->setComPainel (focoComPainel);
    if (painel != nullptr)
    {
        if (focoComPainel)
        {
            // modo foco deitado: ajustes sempre à vista ao lado do pedal grande
            painel->setBounds (foco->getAreaPainel() + foco->getPosition());
            painel->mostrarFechar (false);
            painel->setVisible (true);
        }
        else
        {
            painel->setBounds (r);
            painel->mostrarFechar (true);
            painel->setVisible (painelAberto);
        }
    }
}
//==============================================================================
void MainComponent::desenharNivel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& nome, float db)
{
    const auto valor = (db > 0.05f ? "+" : "") + juce::String (db, 1).replaceCharacter ('.', ',') + " dB";
    if (area.getHeight() >= 36)
    {
        // paisagem: nome em cima, valor embaixo
        g.setColour (Paleta::textoSec);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawFittedText (nome.toUpperCase(), area.removeFromTop (area.getHeight() / 2), juce::Justification::bottomLeft, 1);
        g.setColour (Paleta::texto);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawFittedText (valor, area, juce::Justification::topLeft, 1);
        return;
    }
    const float fs = area.getHeight() < 20 ? 11.0f : 13.0f;
    g.setColour (Paleta::textoSec);
    g.setFont (juce::FontOptions (fs, juce::Font::bold));
    // pouco espaço (retrato): nome curto para não encavalar no valor
    const auto rot = juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (fs, juce::Font::bold)), nome.toUpperCase() + "  -00,0 dB")
                         > (float) area.getWidth() ? (nome.startsWithIgnoreCase ("E") ? juce::String ("IN") : juce::String ("OUT"))
                                                   : nome.toUpperCase();
    g.drawFittedText (rot, area, juce::Justification::centredLeft, 1);
    g.setColour (Paleta::texto);
    g.setFont (juce::FontOptions (fs + 1.0f, juce::Font::bold));
    g.drawFittedText (valor, area, juce::Justification::centredRight, 1);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Paleta::fundo);

    // faixa superior um pouco mais clara, separando os controles globais da pedaleira
    auto topo = areaTopo;
    g.setColour (Paleta::painel);
    g.fillRect (topo);
    g.setColour (Paleta::borda.withAlpha (0.6f));
    g.fillRect (topo.removeFromBottom (1));

    desenharNivel (g, areaEntradaTxt, "Entrada", (float) entrada.getValue());
    desenharNivel (g, areaSaidaTxt, utf8 ("Saída"), (float) saida.getValue());

}

static void avisar (const juce::String& titulo, const juce::String& texto)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon).withTitle (titulo).withMessage (texto).withButton ("OK", 0), nullptr);
}

void MainComponent::timerCallback()
{
    engine.atualizarUsb();
    if (engine.estadoTrocado.exchange (false))   // o DAW abriu um projeto ou desfez algo
    {
        pedaisMudaram();
        mostrarNomePreset();
        entrada.setValue (engine.ganhoEntradaDb.load(), juce::dontSendNotification);
        saida.setValue (engine.volumeSaidaDb.load(), juce::dontSendNotification);
        repaint();
    }

    // medidores com queda suave (só leitura de atômicos: a UI nunca bloqueia o áudio)
    medEntrada = std::max (engine.picoEntrada.exchange (0.0f), medEntrada * 0.8f);
    medSaida   = std::max (engine.picoSaida.exchange (0.0f),   medSaida * 0.8f);
    entrada.getProperties().set ("nivel", medEntrada);
    saida.getProperties().set ("nivel", medSaida);
    entrada.repaint();
    saida.repaint();

    juce::String txt;
    juce::Colour cor;
    const double sr = engine.taxaAmostragem.load();
    if (engine.emPlugin)
    {
        const double ms = sr > 0.0 ? 1000.0 * engine.latenciaPedais() / sr : 0.0;
        txt = sr > 0.0 ? "VST3  " + utf8 ("·  ") + juce::String (sr / 1000.0, 1).replaceCharacter ('.', ',') + utf8 (" kHz  ·  buffer ")
                             + juce::String (engine.tamanhoBuffer.load()) + utf8 ("  ·  atraso dos pedais ") + juce::String (ms, 1).replaceCharacter ('.', ',') + " ms"
                       : utf8 ("VST3  ·  esperando o áudio do programa");
        cor = sr > 0.0 ? Paleta::ok : Paleta::textoSec;
    }
    else if (engine.usbTocando())
    {
        txt = engine.textoUsb();
        cor = Paleta::ok;
    }
    else if (abrindoAudio)
    {
        txt = utf8 ("Iniciando áudio...");
        cor = Paleta::textoSec;
    }
    else if (engine.devices().getCurrentAudioDevice() == nullptr)
    {
        txt = textoApp ("Sem áudio: toque em Config");
        cor = Paleta::perigo;
    }
    else if (sr <= 0.0)
    {
        txt = utf8 ("Iniciando áudio...");
        cor = Paleta::textoSec;
    }
    else
    {
        // com retorno da interface detectado, o atraso do laço é a latência REAL medida (o Android informa menos)
        const double real = engine.retorno().atrasoMs();
        const double lat = real > 0.0 ? real : engine.latenciaTotalMs();
        txt = juce::String (sr / 1000.0, 1).replaceCharacter ('.', ',') + utf8 (" kHz  ·  buffer ")
              + juce::String (engine.tamanhoBuffer.load())
              + (lat < 0.0 ? utf8 ("  ·  latência ?")
                           : utf8 (real > 0.0 ? "  ·  latência medida " : "  ·  latência ~")
                                 + juce::String (lat, 1).replaceCharacter ('.', ',') + " ms");
        if (real > 0.0)
            txt << (engine.retorno().ligado.load()
                        ? utf8 ("  ·  retorno da interface cancelado (−") + juce::String (juce::roundToInt (juce::jmax (0.0f, engine.retorno().reducaoDb.load()))) + " dB)"
                        : utf8 ("  ·  retorno da interface NÃO cancelado"));
        cor = lat < 0.0 ? Paleta::textoSec : lat < 12.0 ? Paleta::ok : lat < 20.0 ? Paleta::alerta : Paleta::perigo;
    }
    if (engine.querUsbDireto() && ! engine.usbTocando() && engine.textoUsb().isNotEmpty())
        txt = "USB direto: " + engine.textoUsb();
    if (txt != textoStatus || cor != corStatus)
    {
        textoStatus = txt;
        corStatus = cor;
        cadeia->setRodape (textoStatus, corStatus);   // status fica na borda de baixo da case
    }

    if (engine.gravando() && engine.taxaMudouGravando.exchange (false))
    {
        alternarGravacao();   // para e oferece salvar o que já foi gravado
        avisar (utf8 ("Gravação parada"), utf8 ("A interface de áudio mudou (taxa de amostragem). A gravação foi parada para não sair com a velocidade errada."));
    }
    if (engine.gravando())
    {
        const int s = (int) engine.segundosGravados();
        gravarBtn.setButtonText (juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2));
        gravarBtn.setToggleState ((juce::Time::getMillisecondCounter() / 500) % 2 == 0, juce::dontSendNotification);   // pisca
        if (s >= 30 * 60) alternarGravacao();   // limite de 30 min
    }

    // controladores MIDI conectados depois de abrir o app (a cada ~2 s)
    if (++contMidi >= 40) { contMidi = 0; if (! engine.emPlugin) engine.atualizarMidi(); }
   #if JUCE_DEBUG
    // teste sem pedal: linhas "cc N V", "nota N" ou "pc N" no arquivo midi-injetar
    if (contMidi == 0)
    {
        const auto inj = arquivoMidi().getSiblingFile ("midi-injetar");
        if (inj.existsAsFile())
        {
            juce::StringArray linhas;
            linhas.addLines (inj.loadFileAsString());
            inj.deleteFile();
            for (auto& l : linhas)
            {
                const auto p = juce::StringArray::fromTokens (l, " ", "");
                if (p.size() >= 3 && p[0] == "cc")   engine.injetarMidi (juce::MidiMessage::controllerEvent (1, p[1].getIntValue(), p[2].getIntValue()));
                if (p.size() >= 2 && p[0] == "nota") engine.injetarMidi (juce::MidiMessage::noteOn (1, p[1].getIntValue(), (juce::uint8) 100));
                if (p.size() >= 2 && p[0] == "notaoff") engine.injetarMidi (juce::MidiMessage::noteOff (1, p[1].getIntValue()));
                if (p.size() >= 2 && p[0] == "pc")  engine.injetarMidi (juce::MidiMessage::programChange (1, p[1].getIntValue()));
            }
        }
    }
   #endif
    processarMidi();
    if (avisoConta > 0 && --avisoConta == 0) avisoPreset.setVisible (false);
    if (++contSalvar >= 200) { contSalvar = 0; presets.salvarUltimoSeMudou(); }   // a cada ~10 s

    if (modoFoco) foco->atualizarEstados();
    else          cadeia->atualizarEstados();
    if (painel != nullptr) painel->atualizarEstado();
    if (tunerView->isVisible()) tunerView->analisar (engine.tuner());
}

void MainComponent::processarMidi()
{
    // pedidos que vieram do controlador MIDI (a thread do MIDI não mexe na tela)
    if (const int g = engine.midiCapturado.exchange (-1); g >= 0 && telaMapa != nullptr) telaMapa->capturou (g);
    if (contMidi == 0 && telaMapa != nullptr && telaMapa->isVisible()) telaMapa->atualizarDispositivos();

    if (const int p = engine.midiPassos.exchange (0); p != 0) trocarPresetMidi (p);
    if (const int pc = engine.midiPrograma.exchange (-1); pc >= 0) presetPorPrograma (pc);
    if (const int a = engine.midiAfinador.exchange (-1); a >= 0)
        mostrarAfinador (a == 2 ? ! afinadorBtn.getToggleState() : a == 1);
    if (const int fx = engine.midiFaixa.exchange (-1); fx >= 0 && engine.faixa().temFaixa())
    {
        const bool tocar = fx == 2 ? ! engine.faixa().tocando() : fx == 1;
        if (tocar) engine.faixa().tocar(); else engine.faixa().pausar();
        barraFaixa->atualizar();
    }
    // botões e volumes que o MIDI mudou direto no motor
    if (mudoBtn.getToggleState() != engine.mudo.load()) atualizarMudo();
    if (std::abs (entrada.getValue() - engine.ganhoEntradaDb.load()) > 0.3)
    { entrada.setValue (engine.ganhoEntradaDb.load(), juce::dontSendNotification); repaint (areaEntradaTxt); }
    if (std::abs (saida.getValue() - engine.volumeSaidaDb.load()) > 0.3)
    { saida.setValue (engine.volumeSaidaDb.load(), juce::dontSendNotification); repaint (areaSaidaTxt); }

    // aviso na tela do que o controlador fez ("Delay: LIGADO", "Wah · Posição 40%")
    if (const int c = engine.midiContAcao.load(); c != ultimoContAcao)
    {
        ultimoContAcao = c;
        const auto mapa = engine.getMapa();
        const int i = engine.midiUltimaAcao.load();
        if (i >= 0 && i < (int) mapa.size())
        {
            const auto& m = mapa[(size_t) i];
            const bool ePreset = m.acao == Mapeamento::Acao::PresetProx || m.acao == Mapeamento::Acao::PresetAnt || m.acao == Mapeamento::Acao::PresetPos;
            const bool eTela = m.acao == Mapeamento::Acao::Afinador;
            if (! ePreset && ! eTela && ! (telaMapa != nullptr && telaMapa->isVisible()))
            {
                auto t = descreverMapeamento (m, engine, presets).upToFirstOccurrenceOf (utf8 (" · liga/desliga"), false, false)
                                                                 .upToFirstOccurrenceOf (utf8 (" (som liga/desliga)"), false, false);
                if (const auto e = estadoMapeamento (m, engine); e.isNotEmpty()) t << ":  " << e;
                mostrarAviso (t, 24.0f, m.continua() ? 16 : 24);
            }
        }
    }
}

//==============================================================================
void MainComponent::abrirConfiguracoes()
{
    if (config == nullptr)
    {
        config = std::make_unique<PainelConfig> (engine);
        config->onFechar = [this] { config->setVisible (false); };
        config->onComoLigar = [this] { abrirComoLigar(); };
        config->onMapear = [this] { abrirMapa(); };
        addChildComponent (*config);
    }
    config->setVisible (true);
    config->toFront (true);
    resized();
}

void MainComponent::abrirComoLigar()
{
    if (comoLigar == nullptr)
    {
        comoLigar = std::make_unique<TelaComoLigar>();
        comoLigar->onFechar = [this] { comoLigar->setVisible (false); };
        addChildComponent (*comoLigar);
    }
    comoLigar->setVisible (true);
    comoLigar->toFront (true);
    resized();
}

void MainComponent::salvarPresetDialogo()
{
    auto* w = new juce::AlertWindow ("Salvar preset", "Nome do preset:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("nome", {});
    if (auto* ed = w->getTextEditor ("nome")) ed->setFont (juce::FontOptions (20.0f));
    w->addComboBox ("perfil", { "Guitarra", "Baixo", utf8 ("Violão") });
    w->addButton ("Salvar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r != 1) return;
        const int ip = w->getComboBoxComponent ("perfil")->getSelectedItemIndex();
        const auto perfil = ip == 1 ? Presets::Perfil::Baixo : ip == 2 ? Presets::Perfil::Violao : Presets::Perfil::Guitarra;
        const auto nome = juce::File::createLegalFileName (w->getTextEditorContents ("nome").trim());
        if (! presets.salvar (nome, perfil)) return;
        atualizarPresets();
        if (telaPresets->isVisible()) telaPresets->recarregar();
        for (int i = 0; i < presets.lista().size(); ++i)
            if (! presets.lista()[i].fabrica && presets.lista()[i].nome == nome)
                presetBox.setSelectedId (i + 1, juce::dontSendNotification);
    }), true);
}

juce::File MainComponent::arquivoGravacao()
{
    // um arquivo por gravação: uma nova nunca apaga a anterior que ainda não foi salva
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Pedaleira").getChildFile ("gravacao-" + juce::String (juce::Time::currentTimeMillis()) + ".wav");
}

void MainComponent::alternarGravacao()
{
    if (! engine.gravando())
    {
        gravArquivo = arquivoGravacao();
        gravArquivo.getParentDirectory().createDirectory();
        if (! engine.iniciarGravacao (gravArquivo))
        {
            avisar (utf8 ("Gravação"), utf8 ("Não foi possível começar a gravar (o áudio já está ligado?)."));
            gravarBtn.setToggleState (false, juce::dontSendNotification);
            return;
        }
        gravarBtn.setButtonText ("0:00");
        return;
    }
    const double seg = engine.segundosGravados();
    engine.pararGravacao();
    gravarBtn.setButtonText ("REC");
    gravarBtn.setToggleState (false, juce::dontSendNotification);
    gravarBtn.setEnabled (false);   // volta quando a gravação for salva ou descartada
    oferecerGravacao (gravArquivo, seg);
}

void MainComponent::oferecerGravacao (const juce::File& arquivo, double segundos)
{
    const int s = (int) segundos;
    const auto dur = juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    juce::Component::SafePointer<MainComponent> seguro (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon)
                                      .withTitle (utf8 ("Gravação pronta (") + dur + ")")
                                      .withMessage (textoApp ("Salvar o áudio (WAV) no celular? Você escolhe a pasta; depois dá para ouvir e compartilhar."))
                                      .withButton ("Salvar", 1)
                                      .withButton ("Descartar", 0),
        [seguro, arquivo, segundos] (int r)
        {
            if (seguro == nullptr) return;
            if (r != 1) { arquivo.deleteFile(); seguro->gravarBtn.setEnabled (true); return; }
            const auto nome = "Pedaleira " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M") + ".wav";
            seguro->chooser = std::make_unique<juce::FileChooser> (utf8 ("Salvar gravação"), destinoSugerido (nome, juce::File::userMusicDirectory), "*.wav");
            seguro->chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                              | juce::FileBrowserComponent::warnAboutOverwriting,
                [seguro, arquivo, segundos] (const juce::FileChooser& fc)
                {
                    if (seguro == nullptr) return;
                    auto url = fc.getURLResult();
                    if (url.isEmpty()) { seguro->oferecerGravacao (arquivo, segundos); return; }   // cancelou: pergunta de novo
                    seguro->gravarBtn.setButtonText (utf8 ("..."));
                    // cópia numa thread de fundo: arquivos longos travariam a tela (o Android acusa "não responde")
                    juce::Thread::launch ([seguro, arquivo, url]
                    {
                        bool ok = false;
                        {
                            auto os = url.isLocalFile() ? std::unique_ptr<juce::OutputStream> (url.getLocalFile().createOutputStream())
                                                        : url.createOutputStream();
                            juce::FileInputStream in (arquivo);
                            if (os != nullptr && in.openedOk())
                            {
                                if (auto* fos = dynamic_cast<juce::FileOutputStream*> (os.get())) { fos->setPosition (0); fos->truncate(); }
                                const auto copiados = os->writeFromInputStream (in, -1);
                                os->flush();
                                ok = copiados == arquivo.getSize();
                                if (auto* fos = dynamic_cast<juce::FileOutputStream*> (os.get())) ok = ok && fos->getStatus().wasOk();
                            }
                        }
                        if (ok) arquivo.deleteFile();   // só apaga a cópia temporária se deu tudo certo
                        juce::MessageManager::callAsync ([seguro, ok, arquivo]
                        {
                            if (seguro == nullptr) return;
                            seguro->gravarBtn.setButtonText ("REC");
                            seguro->gravarBtn.setEnabled (true);
                            if (ok) avisar (utf8 ("Gravação salva"), utf8 ("Pronto! O arquivo está na pasta que você escolheu."));
                            else    avisar (utf8 ("Gravação"), utf8 ("Não deu para salvar (sem espaço ou pasta sem permissão). A gravação continua guardada no app."));
                        });
                    });
                });
        });
}
juce::File MainComponent::pastaFaixa()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Pedaleira").getChildFile ("faixa");
}

void MainComponent::carregarFaixaSalva()
{
    // a última música escolhida fica guardada no app: reabre pronta para tocar (parada).
    // Decodifica em segundo plano (MP3 longo leva alguns segundos).
    juce::File arquivo;
    for (auto& f : pastaFaixa().findChildFiles (juce::File::findFiles, false))
        if (! f.getFileName().startsWith (".")) { arquivo = f; break; }
    if (arquivo == juce::File()) { barraFaixa->atualizar(); return; }
    barraFaixa->setCarregando (true);
    juce::Component::SafePointer<MainComponent> seguro (this);
    juce::Thread::launch ([seguro, arquivo]
    {
        std::shared_ptr<ped::FaixaFundo::Dados> dados (ped::FaixaFundo::decodificar (arquivo).release());
        juce::MessageManager::callAsync ([seguro, arquivo, dados]() mutable
        {
            if (seguro == nullptr) return;
            if (dados != nullptr) seguro->engine.faixa().instalar (std::make_unique<ped::FaixaFundo::Dados> (std::move (*dados)), arquivo);
            seguro->barraFaixa->setCarregando (false);
        });
    });
}

void MainComponent::escolherFaixa()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Escolha uma música"), juce::File(), "*.mp3;*.wav;*.ogg;*.flac;*.aif;*.aiff;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto url = fc.getURLResult();
            if (url.isEmpty()) return;
            juce::String nome = url.getFileName();
           #if JUCE_ANDROID
            // content:// não traz o nome do arquivo na URL: pergunta ao Android
            if (! url.isLocalFile())
            {
                const auto n = juce::AndroidDocument::fromDocument (url).getInfo().getName();
                if (n.isNotEmpty()) nome = n;
            }
           #endif
            nome = juce::File::createLegalFileName (juce::URL::removeEscapeChars (nome));
            if (nome.isEmpty() || nome.startsWith (".")) nome = "musica" + nome;
            barraFaixa->setCarregando (true);
            juce::Component::SafePointer<MainComponent> seguro (this);
            // cópia para dentro do app e decodificação numa thread de fundo (música grande travaria a tela)
            juce::Thread::launch ([seguro, url, nome]
            {
                const auto pasta = pastaFaixa();
                pasta.createDirectory();
                const auto tmp = pasta.getChildFile (".copiando");
                tmp.deleteFile();
                bool ok = false;
                {
                    auto in = url.isLocalFile() ? std::unique_ptr<juce::InputStream> (url.getLocalFile().createInputStream())
                                                : url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress));
                    juce::FileOutputStream os (tmp);
                    if (in != nullptr && os.openedOk())
                    {
                        os.writeFromInputStream (*in, -1);
                        os.flush();
                        ok = os.getStatus().wasOk() && tmp.getSize() > 0;
                    }
                }
                // o leitor descobre o formato pelo conteúdo, mesmo se o nome vier sem extensão
                std::shared_ptr<ped::FaixaFundo::Dados> dados;
                if (ok) dados.reset (ped::FaixaFundo::decodificar (tmp).release());
                juce::MessageManager::callAsync ([seguro, ok, tmp, nome, dados]() mutable
                {
                    if (seguro == nullptr) { tmp.deleteFile(); return; }
                    if (dados != nullptr)
                    {
                        // a antiga só sai depois que a nova abriu (arquivo ruim não apaga a música que já estava)
                        const auto destino = pastaFaixa().getChildFile (nome);
                        for (auto& velho : pastaFaixa().findChildFiles (juce::File::findFiles, false))
                            if (velho != tmp) velho.deleteFile();
                        tmp.moveFileTo (destino);
                        seguro->engine.faixa().instalar (std::make_unique<ped::FaixaFundo::Dados> (std::move (*dados)), destino);
                    }
                    tmp.deleteFile();
                    seguro->barraFaixa->setCarregando (false);
                    if (! ok)                  avisar (utf8 ("Faixa de fundo"), utf8 ("Não deu para abrir o arquivo."));
                    else if (dados == nullptr) avisar (utf8 ("Faixa de fundo"), utf8 ("Formato não suportado ou música longa demais (máx. 15 min). Use MP3, WAV, OGG ou FLAC."));
                });
            });
        });
}

void MainComponent::escolherIR()
{
    // biblioteca de IRs: escolher, importar e apagar
    if (telaIRs == nullptr)
    {
        telaIRs = std::make_unique<TelaIRs> (engine);
        telaIRs->onFechar = [this] { telaIRs->setVisible (false); };
        telaIRs->onImportar = [this] { importarIRs(); };
        telaIRs->onApagar = [this] (const juce::String& nome) { apagarIR (nome); };
        telaIRs->onMudou = [this] { if (painel != nullptr) painel->atualizarEstado(); };
        addChildComponent (*telaIRs);
    }
    telaIRs->recarregar();
    telaIRs->setVisible (true);
    telaIRs->toFront (true);
    resized();
}

void MainComponent::importarIRs()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Escolha IRs (.wav) ou um .zip"), juce::File(), "*.wav;*.zip;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
        [this] (const juce::FileChooser& fc)
        {
            const auto urls = fc.getURLResults();
            if (urls.isEmpty()) return;
            // nomes de verdade (no Android a URL content:// não traz o nome)
            juce::StringArray nomes;
            for (auto& url : urls)
            {
                juce::String nome = url.getFileName();
               #if JUCE_ANDROID
                if (! url.isLocalFile())
                    if (const auto n = juce::AndroidDocument::fromDocument (url).getInfo().getName(); n.isNotEmpty()) nome = n;
               #endif
                nomes.add (juce::URL::removeEscapeChars (nome));
            }
            if (telaIRs != nullptr) telaIRs->setImportando (true);
            juce::Component::SafePointer<MainComponent> seguro (this);
            // cópia e leitura em segundo plano (um .zip grande travaria a tela)
            juce::Thread::launch ([seguro, urls, nomes]
            {
                juce::StringArray guardados;
                int falhas = 0;
                const auto tmp = BibliotecaIR::pasta().getParentDirectory().getChildFile (".importando-ir");
                for (int i = 0; i < urls.size(); ++i)
                {
                    const auto& url = urls.getReference (i);
                    tmp.deleteFile();
                    bool ok = false;
                    {
                        auto in = url.isLocalFile() ? std::unique_ptr<juce::InputStream> (url.getLocalFile().createInputStream())
                                                    : url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress));
                        juce::FileOutputStream os (tmp);
                        if (in != nullptr && os.openedOk())
                        {
                            os.writeFromInputStream (*in, 200 * 1024 * 1024);
                            os.flush();
                            ok = os.getStatus().wasOk();
                        }
                    }
                    const auto novos = ok ? BibliotecaIR::importar (tmp, nomes[i]) : juce::StringArray();
                    if (novos.isEmpty()) ++falhas;
                    guardados.addArray (novos);
                }
                tmp.deleteFile();
                juce::MessageManager::callAsync ([seguro, guardados, falhas]
                {
                    if (seguro == nullptr) return;
                    if (seguro->telaIRs != nullptr) { seguro->telaIRs->setImportando (false); seguro->telaIRs->recarregar(); }
                    if (guardados.size() == 1 && seguro->engine.usarIR (guardados[0]))   // um só: já passa a usar
                    {
                        if (seguro->telaIRs != nullptr) seguro->telaIRs->repaint();
                        if (seguro->painel != nullptr) seguro->painel->atualizarEstado();
                    }
                    if (guardados.isEmpty())
                        avisar ("IRs", utf8 ("Nenhum IR válido nesses arquivos. Use arquivos .wav de IR (ou um .zip com eles)."));
                    else if (falhas > 0)
                        avisar ("IRs", juce::String (guardados.size()) + utf8 (" IR(s) importado(s). ") + juce::String (falhas)
                                           + utf8 (" arquivo(s) não eram IR válidos e foram ignorados."));
                    else if (guardados.size() > 1)
                        avisar ("IRs", juce::String (guardados.size()) + textoApp (" IRs importados. Toque num deles para usar."));
                });
            });
        });
}

void MainComponent::apagarIR (const juce::String& nome)
{
    juce::Component::SafePointer<MainComponent> seguro (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon)
                                      .withTitle (utf8 ("Apagar IR"))
                                      .withMessage (utf8 ("Apagar \"") + nome + utf8 ("\" da biblioteca? Presets que usam esse IR voltam para o modelo interno de caixa."))
                                      .withButton ("Apagar", 1)
                                      .withButton ("Cancelar", 0),
        [seguro, nome] (int r)
        {
            if (seguro == nullptr || r != 1) return;
            if (seguro->engine.irAtual() == nome) seguro->engine.usarModeloCaixa();
            BibliotecaIR::apagar (nome);
            if (seguro->telaIRs != nullptr) seguro->telaIRs->recarregar();
            if (seguro->painel != nullptr) seguro->painel->atualizarEstado();
        });
}//==============================================================================
// Manual: índice, passo a passo e o conteúdo de cada capítulo.
juce::Rectangle<int> MainComponent::areaDe (juce::Component* c) const
{
    return c != nullptr && c->isShowing() ? getLocalArea (c, c->getLocalBounds()) : juce::Rectangle<int>();
}

juce::Rectangle<int> MainComponent::areaDe (juce::Component* c, juce::Rectangle<int> r) const
{
    return c != nullptr && c->isShowing() && ! r.isEmpty() ? getLocalArea (c, r) : juce::Rectangle<int>();
}

juce::Rectangle<int> MainComponent::areaConfig (const juce::String& id) const
{
    return config != nullptr ? areaDe (config.get(), config->areaGuia (id)) : juce::Rectangle<int>();
}

int MainComponent::pedalDeExemplo()
{
    // um pedal "comum" da case, com knobs (drive, modulação, delay...): fica mais fácil de mostrar
    const auto montados = engine.board().getMontados();
    for (auto cat : { Category::Drive, Category::Modulacao, Category::Tempo, Category::Filtro, Category::Pitch, Category::Dinamica })
        for (int i : montados)
        {
            auto& fx = engine.board().pedal (i);
            if (fx.categoria() == cat && fx.numParams() >= 2 && fx.paramInfo (0).escolhas == nullptr) return i;
        }
    return montados.empty() ? -1 : montados.front();
}

void MainComponent::abrirManual()
{
    if (telaManual == nullptr)
    {
        telaManual = std::make_unique<TelaManual>();
        telaManual->onFechar = [this] { telaManual->setVisible (false); };
        telaManual->onVerNaTela = [this] (int c) { comecarManual (c); };
        addChildComponent (*telaManual);
        guia = std::make_unique<GuiaManual>();
        guia->onSair = [this] { terminarManual(); };
        addChildComponent (*guia);
    }
    telaManual->setCapitulos (capitulosManual());
    telaManual->setVisible (true);
    telaManual->toFront (true);
    resized();
}

void MainComponent::comecarManual (int capitulo)
{
    auto caps = capitulosManual();
    if (capitulo < 0 || capitulo >= (int) caps.size()) return;
    // guarda como a pedaleira está: o manual liga pedais, gira knobs e abre telas, e no fim desfaz tudo
    antesManual = { engine.salvarEstado(), presets.nomeAtual, presetBox.getSelectedId(), selecionado, modoFoco, faixaAberta, painelAberto };
    telaManual->setVisible (false);
    guia->setBounds (getLocalBounds());
    guia->iniciar (caps[(size_t) capitulo].nome, std::move (caps[(size_t) capitulo].passos));
}

void MainComponent::terminarManual()
{
    // fecha o que o manual abriu
    cadeia->fecharGaveta();
    for (juce::Component* c : { (juce::Component*) telaPresets.get(), (juce::Component*) config.get(), (juce::Component*) telaMapa.get(),
                                (juce::Component*) telaIRs.get(), (juce::Component*) comoLigar.get() })
        if (c != nullptr) c->setVisible (false);
    if (tunerView->isVisible()) mostrarAfinador (false);
    if (modoFoco != antesManual.foco) alternarFoco();
    if (faixaAberta != antesManual.faixa)
    {
        faixaAberta = antesManual.faixa;
        faixaBtn.setToggleState (faixaAberta, juce::dontSendNotification);
    }
    // e devolve a pedaleira como estava
    engine.carregarEstado (antesManual.estado);
    presets.nomeAtual = antesManual.nome;
    presetBox.setSelectedId (antesManual.presetId, juce::dontSendNotification);
    pedaisMudaram();
    if (antesManual.selecionado >= 0) selecionarPedal (antesManual.selecionado);
    painelAberto = antesManual.painel && selecionado >= 0;
    resized();
    // volta para o índice do manual
    telaManual->setVisible (true);
    telaManual->toFront (true);
}

std::vector<CapituloManual> MainComponent::capitulosManual()
{
    auto passo = [] (const char* titulo, const char* texto)
    {
        PassoManual p;
        p.titulo = textoApp (titulo);
        p.texto = textoApp (texto);
        return p;
    };
    auto& board = engine.board();
    const int ex = pedalDeExemplo();
    const juce::String nomeEx = ex >= 0 ? utf8 (board.pedal (ex).nome()) : juce::String ("pedal");
    auto abrirAjustesEx = [this, ex] { if (ex >= 0) { if (modoFoco) alternarFoco(); selecionarPedal (ex); abrirPainel (true); } };
    auto fecharAjustes = [this] { abrirPainel (false); };
    auto areaPainel = [this] (const char* id) { return painel != nullptr ? areaDe (painel.get(), painel->areaGuia (id)) : juce::Rectangle<int>(); };
    auto areaCase = [this] (const juce::String& id) { return areaDe (cadeia.get(), cadeia->areaGuia (id)); };
    auto areaPresets = [this] (const char* id) { return areaDe (telaPresets.get(), telaPresets->areaGuia (id)); };
    // coloca um pedal na case só para mostrar; o fim do manual devolve a case como estava
    auto mostrarNaCase = [this] (int idx, bool ligar = true)
    {
        if (idx < 0) return;
        if (modoFoco) alternarFoco();
        abrirPainel (false);
        if (! engine.board().montado (idx) && engine.board().montar (idx))
        {
            engine.board().pedal (idx).ligado = ligar;
            cadeia->atualizarOrdem();
        }
    };

    std::vector<CapituloManual> caps;

    //------------------------------------------------------------------ 1
    {
        CapituloManual c;
        c.nome = utf8 ("A tela principal");
        c.resumo = utf8 ("Para que serve cada botão do topo e como o som passa pela pedaleira.");
        auto p = passo ("Bem-vindo!", "Este manual mostra o app de verdade: a parte explicada fica acesa e o resto escurece. "
                        "Use Próximo e Voltar para andar. Nada muda de vez: no fim, a pedaleira volta como estava.");
        c.passos.push_back (p);
        p = passo ("Preset", "Mostra o som que está carregado (o conjunto de pedais e ajustes). Toque aqui para abrir a tela de presets: "
                   "lá você escolhe sons prontos de guitarra, baixo e violão, salva os seus e monta o repertório do show.");
        p.alvo = [this] { return areaDe (&presetBox); };
        c.passos.push_back (p);
        p = passo ("Afinador", "Abre o afinador em tela cheia. Toque a corda solta: a nota aparece grande e o ponteiro mostra se está "
                   "baixo (esquerda) ou alto (direita). Verde = afinado.");
        p.alvo = [this] { return areaDe (&afinadorBtn); };
        c.passos.push_back (p);
        p = passo ("MUDO", "Corta todo o som de saída. O app abre sempre no MUDO para não dar microfonia com o alto-falante do celular. "
                   "Toque para liberar o som (fica \"Som ligado\", em verde) depois de ligar o fone ou a interface.");
        p.alvo = [this] { return areaDe (&mudoBtn); };
        c.passos.push_back (p);
        p = passo ("REC (gravar)", "Grava o que você toca, já com os efeitos. Toque para começar (o botão mostra o tempo) e toque de novo para parar: "
                   "o app pergunta se quer salvar o áudio (WAV) para ouvir e compartilhar.");
        p.alvo = [this] { return areaDe (&gravarBtn); };
        c.passos.push_back (p);
        p = passo ("Faixa", "Abre a barra da faixa de fundo: escolha uma música do celular para tocar junto, com volume, velocidade e repetição de trecho.");
        p.alvo = [this] { return areaDe (&faixaBtn); };
        c.passos.push_back (p);
        p = passo ("Foco", "Troca a case cheia por um pedal grande de cada vez, mais fácil de ajustar e de pisar no palco. Toque de novo (\"Case\") para voltar.");
        p.alvo = [this] { return areaDe (&focoBtn); };
        c.passos.push_back (p);
        p = passo ("Config", "Configurações de áudio (interface USB, entrada 1 ou 2, buffer/latência), o guia \"Como ligar\" e o Mapeamento MIDI da sua pedaleira.");
        p.alvo = [this] { return areaDe (&configBtn); };
        c.passos.push_back (p);
        p = passo ("Entrada", "Ganho do sinal que chega do instrumento (de -24 a +24 dB). O trilho também é um medidor: se acender o vermelho, baixe a entrada. "
                   "Toque duas vezes para voltar a 0 dB.");
        p.alvo = [this] { return areaDe (&entrada).getUnion (areaEntradaTxt); };
        c.passos.push_back (p);
        p = passo ("Saída", "Volume final que vai para o fone ou o amplificador. Também mostra o nível. Toque duas vezes para voltar a 0 dB.");
        p.alvo = [this] { return areaDe (&saida).getUnion (areaSaidaTxt); };
        c.passos.push_back (p);
        p = passo ("A case de pedais", "O som entra pelo IN (esquerda), passa pelos pedais na ordem dos cabos e sai pelo OUT. "
                   "LED vermelho aceso = pedal ligado. Pedais desligados deixam o som passar direto.");
        p.alvo = [this] { return areaDe (modoFoco ? (juce::Component*) foco.get() : (juce::Component*) cadeia.get()); };
        c.passos.push_back (p);
        p = passo ("Manual", "Este botão \"?\" abre o manual a qualquer momento.");
        p.alvo = [this] { return areaDe (&manualBtn); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 2
    {
        CapituloManual c;
        c.nome = utf8 ("Pedais: ligar, ajustar e organizar");
        c.resumo = utf8 ("Ligar e desligar, girar os knobs, adicionar pedais novos, mudar a ordem e tirar da case.");
        auto p = passo ("Um pedal na case", "Cada pedal funciona como um de verdade. Tocar na chave de pisar (o botão redondo de metal embaixo) liga e desliga. "
                        "Tocar no corpo do pedal abre os ajustes dele.");
        p.acao = [this] { if (modoFoco) alternarFoco(); abrirPainel (false); };
        p.alvo = [areaCase, ex] { return areaCase ("pedal" + juce::String (ex)); };
        c.passos.push_back (p);
        p = passo ("Veja: ligando e desligando", "");
        p.texto = utf8 ("Olhe o LED do ") + nomeEx + utf8 (": o app está pisando na chave para você. Aceso = ligado, apagado = desligado. "
                        "No palco é só pisar (ou tocar) na chave.");
        if (ex >= 0)
        {
            const bool ligadoAntes = board.pedal (ex).ligado.load();
            p.animacao = [&board, ex, ligadoAntes] (float t) { board.pedal (ex).ligado = t < 0.5f ? ! ligadoAntes : ligadoAntes; };
            p.aoSair = [&board, ex, ligadoAntes] { board.pedal (ex).ligado = ligadoAntes; };
        }
        p.alvo = [areaCase, ex] { return areaCase ("pedal" + juce::String (ex)); };
        c.passos.push_back (p);
        p = passo ("Ajustes do pedal", "Tocando no corpo do pedal abre esta tela, com o nome, a categoria e todos os controles grandes.");
        p.acao = abrirAjustesEx;
        p.alvo = [this] { return areaDe (painel.get()); };
        c.passos.push_back (p);
        p = passo ("Girando um knob", "Arraste o dedo para cima/direita para aumentar e para baixo/esquerda para diminuir. "
                   "O valor aparece embaixo, com a unidade (%, dB, ms, Hz). Veja o app girando este knob.");
        p.acao = abrirAjustesEx;
        if (ex >= 0 && board.pedal (ex).numParams() > 0)
        {
            const auto& in = board.pedal (ex).paramInfo (0);
            const float antes = board.pedal (ex).getParam (0), mn = in.min, mx = in.max;
            p.animacao = [&board, ex, mn, mx] (float t) { const float tri = t < 0.5f ? t * 2.0f : 2.0f - t * 2.0f; board.pedal (ex).setParam (0, mn + (mx - mn) * tri); };
            p.aoSair = [&board, ex, antes] { board.pedal (ex).setParam (0, antes); };
            p.duracao = 3.0f;
        }
        p.alvo = [areaPainel] { return areaPainel ("knob0"); };
        c.passos.push_back (p);
        p = passo ("Ligar pela tela de ajustes", "Este botão também liga e desliga o pedal (LIGADO / DESLIGADO), igual à chave de pisar.");
        p.acao = abrirAjustesEx;
        p.alvo = [areaPainel] { return areaPainel ("chave"); };
        c.passos.push_back (p);
        p = passo ("MIDI do pedal", "Liga este pedal ou um knob dele a um botão da sua pedaleira MIDI. Tem um capítulo só sobre isso.");
        p.acao = abrirAjustesEx;
        p.alvo = [areaPainel] { return areaPainel ("midi"); };
        c.passos.push_back (p);
        p = passo ("Voltar para a case", "Fecha os ajustes e mostra a case de novo. No Android, o botão voltar do celular faz o mesmo.");
        p.acao = abrirAjustesEx;
        p.alvo = [areaPainel] { return areaPainel ("voltar"); };
        c.passos.push_back (p);
        p = passo ("Adicionar pedal", "O espaço tracejado \"+\" abre a gaveta com todos os pedais que ainda não estão na case.");
        p.acao = fecharAjustes;
        p.alvo = [areaCase] { return areaCase ("adicionar"); };
        c.passos.push_back (p);
        p = passo ("A gaveta de pedais", "Os pedais ficam separados por tipo nas abas (Drive, Modulação, Tempo, Dinâmica, Filtro, Pitch, Amp, Controle). "
                   "Toque num pedal para colocá-lo no fim da case; ele já abre os ajustes. \"Fechar\" sai sem adicionar.");
        p.acao = [this] { abrirPainel (false); cadeia->abrirGaveta(); };
        p.aoSair = [this] { cadeia->fecharGaveta(); };
        p.alvo = [this] { return areaDe (cadeia.get()); };
        c.passos.push_back (p);
        p = passo ("Mudar a ordem e tirar", "Arraste um pedal para outro lugar para mudar a ordem (os cabos se refazem sozinhos). "
                   "Segurar o dedo no pedal abre o menu: Ligar/Desligar, Ajustar, Mover para trás/frente e Tirar da pedaleira.");
        p.acao = fecharAjustes;
        p.alvo = [areaCase, ex] { return areaCase ("pedal" + juce::String (ex)); };
        c.passos.push_back (p);
        p = passo ("Dica de ordem", "Ordem comum: afinador/gate e compressor → drives → amplificador e caixa → modulação (chorus, phaser) → delay → reverb. "
                   "Mas vale experimentar: a ordem muda o som.");
        p.alvo = [this] { return areaDe (cadeia.get()); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 3
    {
        CapituloManual c;
        c.nome = utf8 ("Presets e repertório");
        c.resumo = utf8 ("Escolher sons prontos, salvar os seus, enviar para outra pessoa e montar a lista do show para o pedal MIDI.");
        auto abrirAba = [this] (int a) { return [this, a] { if (! telaPresets->isVisible()) abrirTelaPresets(); telaPresets->mostrarAba (a); telaPresets->toFront (false); }; };
        auto p = passo ("Tela de presets", "Abre ao tocar no nome do preset. As abas separam os sons de fábrica de Guitarra, Baixo e Violão, "
                        "os seus (Meus presets) e o Repertório.");
        p.acao = abrirAba (0);
        p.alvo = [areaPresets] { return areaPresets ("abas"); };
        c.passos.push_back (p);
        p = passo ("Cartão do preset", "Cada cartão mostra o nome e os pedais do som (LED aceso = ligado). Toque no cartão para carregar. "
                   "O que está tocando fica com borda laranja e \"EM USO\".");
        p.acao = abrirAba (0);
        p.alvo = [areaPresets] { return areaPresets ("cartao0"); };
        c.passos.push_back (p);
        p = passo ("Salvar atual", "Gostou do que montou? \"Salvar atual\" grava a pedaleira de agora com um nome e o instrumento. Ele aparece em Meus presets.");
        p.acao = abrirAba (0);
        p.alvo = [areaPresets] { return areaPresets ("salvar"); };
        c.passos.push_back (p);
        p = passo ("Meus presets", "Aqui ficam os seus sons. Em cada cartão: \"Atualizar\" grava a pedaleira de agora por cima, \"Enviar\" salva o preset num "
                   "arquivo para mandar por WhatsApp ou e-mail, e \"Apagar\" remove (pede confirmação). \"Importar preset\" lê um arquivo recebido.");
        p.acao = abrirAba (3);
        p.alvo = [areaPresets] { return areaPresets ("aba3"); };
        c.passos.push_back (p);
        p = passo ("Repertório", "A lista do show, na ordem das músicas. Com presets aqui, o pedal MIDI (próximo/anterior) passa só por eles, "
                   "e aparece \"2/5 Nome\" grande na tela a cada troca.");
        p.acao = abrirAba (4);
        p.alvo = [areaPresets] { return areaPresets ("aba4"); };
        c.passos.push_back (p);
        p = passo ("Montar o repertório", "\"Adicionar preset\": escolha o grupo e depois o preset (pode repetir o mesmo). "
                   "Nas linhas, ▲ e ▼ mudam a ordem, \"Tirar\" remove, e tocar na linha carrega o preset.");
        p.acao = abrirAba (4);
        p.alvo = [areaPresets] { return areaPresets ("adicionarRep"); };
        c.passos.push_back (p);
        p = passo ("Pedal MIDI do repertório", "Leva direto para o Mapeamento MIDI, para escolher quais botões da pedaleira passam para o próximo e o anterior.");
        p.acao = abrirAba (4);
        p.alvo = [areaPresets] { return areaPresets ("pedalMidi"); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 4
    {
        CapituloManual c;
        c.nome = utf8 ("Afinador");
        c.resumo = utf8 ("Afinar guitarra, baixo ou violão pelo próprio app.");
        auto p = passo ("Afinador aberto", "Toque uma corda solta e deixe soar. A nota aparece grande no meio. O ponteiro à esquerda = corda baixa (aperte a tarraxa), "
                        "à direita = alta (afrouxe). No centro e verde, está afinada. Funciona com o MUDO ligado.");
        p.acao = [this] { mostrarAfinador (true); };
        p.aoSair = [this] { mostrarAfinador (false); };
        p.alvo = [this] { return areaDe (tunerView.get()); };
        c.passos.push_back (p);
        p = passo ("Fechar", "Toque em Fechar (ou no botão voltar do celular) para sair do afinador.");
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 5
    {
        CapituloManual c;
        c.nome = utf8 ("Gravar e tocar junto");
        c.resumo = textoApp ("Gravar o que você toca (REC) e tocar em cima de uma música do celular (Faixa).");
        auto p = passo ("Gravar (REC)", "Toque em REC para começar: o botão fica vermelho contando o tempo. Toque de novo para parar e escolha Salvar "
                        "(arquivo WAV, você escolhe a pasta) ou Descartar. A gravação já sai com todos os efeitos e com a faixa de fundo, se estiver tocando.");
        p.alvo = [this] { return areaDe (&gravarBtn); };
        c.passos.push_back (p);
        p = passo ("Faixa de fundo", "Esta barra toca uma música do celular junto com você. Toque em \"Escolher música\" (MP3, WAV...). "
                   "Depois: tocar/pausar, arrastar a posição, volume da música, velocidade (100% → 90% → ... → 50%, sem mudar o tom) "
                   "e A–B para repetir um trecho difícil.");
        p.acao = [this] { if (! faixaAberta) { faixaAberta = true; faixaBtn.setToggleState (true, juce::dontSendNotification); barraFaixa->atualizar(); resized(); } };
        p.alvo = [this] { return areaDe (barraFaixa.get()); };
        c.passos.push_back (p);
        p = passo ("Repetir um trecho (A–B)", "Toque em A–B no começo do trecho, depois toque de novo no fim: o trecho fica marcado e repete sem parar. "
                   "Toque mais uma vez para desligar a repetição.");
        p.alvo = [this] { return areaDe (barraFaixa.get()); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 6
    {
        CapituloManual c;
        c.nome = utf8 ("Modo foco");
        c.resumo = utf8 ("Um pedal grande de cada vez, para ajustar com o dedo e pisar com facilidade.");
        auto p = passo ("Modo foco", "Aqui aparece um pedal grande. Deslize para os lados (ou use as setas) para passar de pedal; "
                        "a chave liga/desliga e os knobs ficam maiores. Deitado, os ajustes ficam sempre ao lado.");
        p.acao = [this] { if (! modoFoco) alternarFoco(); };
        p.alvo = [this] { return areaDe (foco.get()); };
        c.passos.push_back (p);
        p = passo ("Voltar para a case", "O botão do topo agora se chama \"Case\": toque nele para voltar a ver todos os pedais.");
        p.acao = [this] { if (! modoFoco) alternarFoco(); };
        p.alvo = [this] { return areaDe (&focoBtn); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 7
    {
        CapituloManual c;
        c.nome = utf8 ("Looper e bateria");
        c.resumo = utf8 ("Gravar bases em camadas e tocar com uma bateria eletrônica.");
        const int lp = board.indexOf ("looper"), dr = board.indexOf ("drums");
        auto p = passo ("Looper", "O pedal Looper fica na gaveta, aba Controle (aqui o manual já o colocou na case). 1º toque na chave REC/PLAY: grava. "
                        "2º toque: fecha o loop e ele toca repetindo. Próximos toques: grava por cima (sobrepor) e volta a tocar. STOP para. "
                        "Segurando o dedo no pedal: Desfazer camada e Apagar loop.");
        p.acao = [mostrarNaCase, lp] { mostrarNaCase (lp); };
        p.alvo = [areaCase, lp] { return lp >= 0 ? areaCase ("pedal" + juce::String (lp)) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        p = passo ("Volume do loop", "Nos ajustes do Looper, \"Volume do loop\" deixa a base mais baixa (ou mais alta) que o que você toca por cima.");
        p.acao = [this, mostrarNaCase, lp] { mostrarNaCase (lp); if (lp >= 0 && engine.board().montado (lp)) { selecionarPedal (lp); abrirPainel (true); } };
        p.alvo = [areaPainel] { return areaPainel ("knob0"); };
        c.passos.push_back (p);
        p = passo ("Bateria", "O pedal Bateria (gaveta → Controle) toca ritmos prontos: Rock, Pop, Funk, Balada, Shuffle, Metal, Disco, Reggae, Bossa nova, Samba e Baião. "
                   "Ajuste Andamento (BPM), Volume, Brilho e a Virada. A chave liga e desliga o ritmo.");
        p.acao = [mostrarNaCase, dr] { mostrarNaCase (dr, false); };   // a bateria entra desligada: sem som
        p.alvo = [areaCase, dr] { return dr >= 0 ? areaCase ("pedal" + juce::String (dr)) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 8
    {
        CapituloManual c;
        c.nome = utf8 ("Caixa e IRs");
        c.resumo = utf8 ("Trocar o som da caixa do amplificador por IRs (arquivos de resposta de caixa reais).");
        const int cb = board.indexOf ("cab");
        auto abrirCab = [this, cb, mostrarNaCase] { mostrarNaCase (cb); if (cb >= 0 && engine.board().montado (cb)) { selecionarPedal (cb); abrirPainel (true); } };
        auto p = passo ("O pedal Caixa", "A Caixa simula o alto-falante do amplificador e vem logo depois do Amp. Sem ela, o drive soa áspero.");
        p.acao = [mostrarNaCase, cb] { mostrarNaCase (cb); };
        p.alvo = [areaCase, cb] { return cb >= 0 ? areaCase ("pedal" + juce::String (cb)) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        p = passo ("Escolher IR", "Nos ajustes da Caixa, \"Escolher IR...\" abre a biblioteca. Os knobs Corte grave e Corte agudo limpam o embolado e o chiado.");
        p.acao = abrirCab;
        p.alvo = [areaPainel] { return areaPainel ("ir"); };
        c.passos.push_back (p);
        p = passo ("Biblioteca de IRs", "\"Importar\" aceita .wav, .aif, .flac ou um .zip com vários IRs (pacotes baixados da internet). Toque num IR para usar; "
                   "\"Modelo interno\" volta para a caixa do app; \"Apagar\" remove. O IR escolhido fica salvo no preset.");
        p.acao = [this, abrirCab] { abrirCab(); escolherIR(); };
        p.aoSair = [this] { if (telaIRs != nullptr) telaIRs->setVisible (false); };
        p.alvo = [this] { return areaDe (telaIRs.get()); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 9
    {
        CapituloManual c;
        c.nome = utf8 ("Pedaleira MIDI (mapeamento)");
        c.resumo = utf8 ("Usar uma pedaleira ou controlador MIDI para trocar preset, ligar pedais, mexer em knobs e volumes.");
        auto abrir = [this] { abrirMapa(); };
        auto p = passo ("Ligar o controlador", "Conecte a pedaleira MIDI pelo cabo USB (com adaptador OTG no celular) ou pelo Bluetooth. "
                        "Quando o app a reconhece, o nome aparece em verde: \"Conectado: ...\".");
        p.acao = abrir;
        p.alvo = [this] { return telaMapa != nullptr ? areaDe (telaMapa.get(), telaMapa->areaGuia ("dica")) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        p = passo ("Adicionar um mapeamento", "Toque em Adicionar e escolha o que controlar: Trocar preset, Volumes/MUDO/afinador/faixa, um pedal da case "
                   "ou um pedal por categoria. Depois aparece \"Pise no botão ou mexa no knob\": pise no botão da pedaleira e pronto, ela aprendeu.");
        p.acao = abrir;
        p.alvo = [this] { return telaMapa != nullptr ? areaDe (telaMapa.get(), telaMapa->areaGuia ("adicionar")) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        p = passo ("A lista", "Cada linha mostra o botão (CC 20, Nota 60...) e o que ele faz. Liga/desliga tem o modo \"Alternar\" (cada pisada muda) "
                   "ou \"Seguir\" (apertado = ligado). Tocar na linha reaprende o botão; \"Apagar\" remove. Um mesmo botão pode fazer várias coisas.");
        p.acao = abrir;
        p.alvo = [this] { return telaMapa != nullptr ? areaDe (telaMapa.get(), telaMapa->areaGuia ("lista")) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        p = passo ("Pedal de expressão", "Mapeie o pedal de expressão (ou um knob do controlador) num knob: Wah, volume de saída, mistura do delay... "
                   "o valor acompanha o pé. Um botão num knob alterna entre o mínimo e o máximo.");
        p.acao = abrir;
        c.passos.push_back (p);
        p = passo ("Bluetooth", "Para controladores sem fio: toque aqui, permita o Bluetooth e escolha o aparelho na lista.");
        p.acao = abrir;
        p.alvo = [this] { return telaMapa != nullptr ? areaDe (telaMapa.get(), telaMapa->areaGuia ("bluetooth")) : juce::Rectangle<int>(); };
        c.passos.push_back (p);
        p = passo ("Aviso na tela", "Cada vez que a pedaleira MIDI faz algo, aparece um aviso rápido no meio da tela, por exemplo "
                   "\"Delay: LIGADO\" ou \"2/5 Guitarra · Crunch\". Assim você confere de longe, em pé.");
        p.aoSair = [this] { if (telaMapa != nullptr) telaMapa->setVisible (false); };
        p.acao = [this] { if (telaMapa != nullptr) telaMapa->setVisible (false); mostrarAviso (utf8 ("Delay:  LIGADO"), 24.0f, 60); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }

    //------------------------------------------------------------------ 10
    {
        CapituloManual c;
        c.nome = textoApp ("Ligar no celular (áudio)");
        c.resumo = utf8 ("Interface de áudio, canal de entrada, latência e o guia ilustrado \"Como ligar\".");
        auto abrir = [this] { abrirConfiguracoes(); };
        auto p = passo ("Configurações", "Em Config ficam as opções de áudio. Use uma interface de áudio USB (iRig, M-VAVE e outras) para ligar a guitarra; "
                        "pelo microfone do celular também funciona, mas com mais atraso e ruído.");
        p.acao = abrir;
        p.alvo = [this] { return areaDe (config.get()); };
        c.passos.push_back (p);
        p = passo ("Canal do instrumento", "Se a interface tem duas entradas, escolha em qual o instrumento está ligado (Entrada 1 ou 2).");
        p.acao = abrir;
        p.alvo = [this] { return areaConfig ("canal"); };
        c.passos.push_back (p);
        p = passo ("Dispositivos e buffer", "Escolha a saída e a entrada (a interface USB aparece aqui) e o tamanho do buffer: menor = menos atraso entre tocar e ouvir, "
                   "mas se o som picotar, aumente um pouco. A latência aparece no rodapé da case.");
        p.acao = abrir;
        p.alvo = [this] { return areaConfig ("audio"); };
        c.passos.push_back (p);
        p = passo ("Como ligar", "Mostra desenhos de como ligar instrumento, interface, fone e amplificador.");
        p.acao = abrir;
        p.alvo = [this] { return areaConfig ("comoLigar"); };
        c.passos.push_back (p);
        p = passo ("Mapeamento MIDI", "Atalho para a tela de mapeamento da sua pedaleira MIDI (veja o capítulo \"Pedaleira MIDI\").");
        p.acao = abrir;
        p.alvo = [this] { return areaConfig ("mapa"); };
        c.passos.push_back (p);
        caps.push_back (std::move (c));
    }
    if (engine.emPlugin)
    {
        // no VST3 não há REC, faixa de fundo, MUDO ao abrir nem escolha de placa
        const auto naoTem = [] (const CapituloManual& c) { return c.nome == utf8 ("Gravar e tocar junto") || c.nome == textoApp ("Ligar no celular (áudio)"); };
        caps.erase (std::remove_if (caps.begin(), caps.end(), naoTem), caps.end());
        auto& p1 = caps.front().passos;
        p1.erase (std::remove_if (p1.begin(), p1.end(), [] (const PassoManual& p) { return p.titulo.startsWith ("REC") || p.titulo == "Faixa" || p.titulo == "MUDO" || p.titulo == "Config"; }), p1.end());
    }
    return caps;
}

} // namespace ped
