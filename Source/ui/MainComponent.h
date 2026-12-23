#pragma once
#include <JuceHeader.h>
#include "../engine/AudioEngine.h"
#include "../engine/Presets.h"
#include "PedalLookAndFeel.h"

namespace ped
{
class CadeiaPedais;
class PainelPedal;
class TunerView;
class ModoFoco;
class TelaPresets;
class BarraFaixa;
class TelaComoLigar;
class TelaIRs;
class TelaMapa;
class TelaManual;
class GuiaManual;
struct CapituloManual;

class MainComponent : public juce::Component, private juce::Timer
{
public:
    explicit MainComponent (AudioEngine* externo = nullptr);   // externo: versão VST3 (o motor é do plugin)
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override { resized(); }

    void selecionarPedal (int idx);
    void moverPedal (int idx, int delta);   // move delta posições na cadeia (usa PedalBoard::setOrder)
    void pedaisMudaram();                   // preset trocado: ordem, estados e parâmetros
    void salvarEstado() { presets.salvarUltimo(); }
    bool voltar();                          // botão voltar do Android: fecha o que estiver aberto

private:
    class PainelConfig;

    void timerCallback() override;
    void montarParametros();
    void abrirPainel (bool);   // paisagem: ajustes do pedal por cima da case
    void atualizarPresets();
    void abrirConfiguracoes();
    void salvarPresetDialogo();
    void escolherIR();
    void mostrarAfinador (bool);
    void atualizarMudo();
    juce::BorderSize<int> margensSeguras() const;
    void desenharNivel (juce::Graphics&, juce::Rectangle<int> area, const juce::String& nome, float db);

    // um só para todas as janelas (várias cópias do VST3 no mesmo projeto)
    struct Visual
    {
        PedalLookAndFeel lnf;
        int usos = 0;
        void entrar() { if (++usos == 1) juce::LookAndFeel::setDefaultLookAndFeel (&lnf); }
        // chamar com a tela ainda inteira: a troca faz a janela se redesenhar na hora
        void sair()   { if (--usos == 0) juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }
    };
    juce::SharedResourcePointer<Visual> visual;   // primeiro membro: vive mais que todos os componentes

    std::unique_ptr<AudioEngine> motorProprio;
    AudioEngine& engine;
    void mostrarNomePreset();
    Presets presets { engine };

    // ComboBox de presets com menu próprio em colunas (lista longa não rola bem no celular)
    struct CaixaPresets : public juce::ComboBox
    {
        std::function<void()> onAbrir;
        void showPopup() override { if (onAbrir) { onAbrir(); hidePopup(); } else juce::ComboBox::showPopup(); }  // hidePopup: senão o ComboBox acha que o menu segue aberto e ignora o próximo toque
    };
    CaixaPresets presetBox;
    void abrirMenuPresets();
    juce::TextButton focoBtn { "Foco" }, faixaBtn { "Faixa" };
    std::unique_ptr<BarraFaixa> barraFaixa;
    std::unique_ptr<TelaComoLigar> comoLigar;
    void abrirComoLigar();
    std::unique_ptr<TelaIRs> telaIRs;
    void importarIRs();
    void apagarIR (const juce::String& nome);
    bool faixaAberta = false;
    void escolherFaixa();
    void carregarFaixaSalva();
    static juce::File pastaFaixa();
    void alternarFoco();
    void abrirTelaPresets();
    void atualizarPreset (int i);
    void apagarPreset (int i);
    void exportarPreset (int i);
    void importarPreset();
    // pedal MIDI
    std::vector<int> presetsDoInstrumento() const;   // índices em presets.lista(), na ordem da lista
    void trocarPresetMidi (int passos);
    void presetPorPrograma (int n);
    void mostrarAvisoPreset (int pos = -1, int total = 0);
    void mostrarAviso (const juce::String& texto, float fonte, int ticks);
    static juce::File arquivoMidi();
    void carregarMidi();
    void salvarMidi();
    void processarMidi();   // timer: pedidos e avisos do controlador MIDI
    // mapeamento MIDI (controladores/pedaleiras)
    std::unique_ptr<TelaMapa> telaMapa;
    void abrirMapa();
    void mapearPedal (int idx);
    int ultimoContAcao = 0;
    // manual: índice de capítulos + passo a passo que faz os exemplos na tela
    juce::TextButton manualBtn { "?" };
    std::unique_ptr<TelaManual> telaManual;
    std::unique_ptr<GuiaManual> guia;
    void abrirManual();
    void comecarManual (int capitulo);
    void terminarManual();
    std::vector<CapituloManual> capitulosManual();
    int pedalDeExemplo();
    juce::Rectangle<int> areaDe (juce::Component* c) const;                           // componente inteiro, na tela principal
    juce::Rectangle<int> areaDe (juce::Component* c, juce::Rectangle<int> r) const;   // pedaço dele (vazio = nada)
    juce::Rectangle<int> areaConfig (const juce::String& id) const;
    struct AntesDoManual { juce::var estado; juce::String nome; int presetId = 0, selecionado = -1; bool foco = false, faixa = false, painel = false; };
    AntesDoManual antesManual;
    juce::Label avisoPreset;
    int avisoConta = 0;
    juce::TextButton salvarBtn { "Salvar" }, afinadorBtn { "Afinador" }, mudoBtn { "MUDO" }, configBtn { "Config" }, gravarBtn { "REC" };
    void alternarGravacao();
    void oferecerGravacao (const juce::File& arquivo, double segundos);
    static juce::File arquivoGravacao();
    juce::File gravArquivo;
    juce::Slider entrada, saida;
    juce::Rectangle<int> areaEntradaTxt, areaSaidaTxt, areaStatus, areaTopo;
    juce::String textoStatus;
    juce::Colour corStatus;

    std::unique_ptr<CadeiaPedais> cadeia;
    std::unique_ptr<PainelPedal> painel;
    std::unique_ptr<TunerView> tunerView;
    std::unique_ptr<PainelConfig> config;
    std::unique_ptr<ModoFoco> foco;
    std::unique_ptr<TelaPresets> telaPresets;
    bool modoFoco = false;
    bool abrindoAudio = false;   // Windows: a placa abre depois da janela
    std::unique_ptr<juce::FileChooser> chooser;

    int selecionado = -1, contMidi = 0, contSalvar = 0;
    float medEntrada = 0.0f, medSaida = 0.0f;
    bool paisagem = false, painelAberto = false;
    juce::Rectangle<int> areaVazia;   // retrato sem pedais: dica no lugar do painel

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace ped
