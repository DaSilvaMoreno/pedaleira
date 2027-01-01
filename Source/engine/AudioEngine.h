#pragma once
#include <JuceHeader.h>
#include "PedalBoard.h"
#include "../dsp/Tuner.h"
#include "../dsp/LimiterSaida.h"
#include "FaixaFundo.h"
#include "MapaMidi.h"
#include "CanceladorRetorno.h"

namespace ped
{
class UsbDireto;
// Liga a placa de som (iRig, M-VAVE via USB, microfone) à pedaleira.
class AudioEngine : public juce::AudioIODeviceCallback, private juce::MidiInputCallback
{
public:
    AudioEngine();
    ~AudioEngine() override;

    // Versão VST3: o som, a placa e o arquivo do projeto são do programa (DAW). Definir antes de usar.
    bool emPlugin = false;
    juce::String nomePreset;                      // último preset carregado/salvo
    std::atomic<bool> estadoTrocado { false };    // o DAW carregou outro estado: a UI precisa se refazer
    void preparar (double sr, int bloco);         // fora da thread de áudio
    void processar (const float* const* in, int numIn, float* const* out, int numOut, int n);   // thread de áudio
    void receberMidi (const juce::MidiMessage& m) { handleIncomingMidiMessage (nullptr, m); }
    int latenciaPedais() const;                   // amostras, só dos pedais montados e ligados

    // USB direto (Android): a interface fala com o app sem passar pelo áudio do sistema. Só a UI chama.
    void usarUsbDireto (bool sim);
    bool querUsbDireto() const { return usbQuer; }
    bool usbTocando() const;
    juce::String textoUsb() const;      // situação, para o rodapé
    void atualizarUsb();                // chamar sempre, no timer da tela
    static juce::File arquivoUsb() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Pedaleira").getChildFile ("usb-direto"); }

    void iniciar();   // abre o dispositivo padrão (pede permissão de microfone no celular)
    // Liga controladores MIDI USB conectados (pedal de expressão externo). Chamar de tempos em tempos.
    void atualizarMidi();
    std::atomic<bool> midiRecebido { false };   // UI mostra quando chega CC do pedal
    // Mapeamento MIDI (controladores e pedaleiras). Gatilho: 0..127 = CC, 128..255 = nota (128 + número).
    // A tabela é trocada pela UI e lida pela thread do MIDI (que não é a do áudio: pode usar trava).
    std::vector<Mapeamento> getMapa() const;
    void setMapa (std::vector<Mapeamento> m);
    std::atomic<bool> midiAprendendo { false }; // UI liga: o próximo botão/knob do controlador é capturado
    std::atomic<int> midiCapturado { -1 };      // gatilho capturado (a UI consome)
    // pedidos para a UI (o MIDI não mexe em telas): a UI consome
    std::atomic<int> midiPassos { 0 };          // trocar preset: soma ±1
    std::atomic<int> midiPrograma { -1 };       // ir para o preset nº (Program Change ou mapeamento)
    std::atomic<int> midiAfinador { -1 };       // 0 fecha, 1 abre, 2 alterna
    std::atomic<int> midiFaixa { -1 };          // 0 pausa, 1 toca, 2 alterna
    std::atomic<int> midiUltimaAcao { -1 };     // índice no mapa da última ação (aviso na tela)
    std::atomic<int> midiContAcao { 0 };        // muda a cada ação aplicada
   #if JUCE_DEBUG
    void injetarMidi (const juce::MidiMessage& m) { handleIncomingMidiMessage (nullptr, m); }   // testes sem pedal
   #endif
    static juce::String nomeGatilho (int g) { return g < 0 ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")) : g < 128 ? "CC " + juce::String (g) : "Nota " + juce::String (g - 128); }
    // valores dos volumes vindos de um knob/pedal de expressão (0..1)
    static float dbDeExpressao (float v01, float minimo, float maximo) { return v01 <= 0.0f ? minimo : juce::jmap (v01, juce::jmax (minimo, -40.0f), maximo); }

   #if JUCE_WINDOWS
    static juce::File arquivoAudio();   // placa, tipo de áudio e buffer escolhidos em Config
    void abrirPlacaWindows();
    juce::AudioDeviceManager::AudioDeviceSetup setupAberto;   // como o app abriu: só grava se o usuário mudar
    juce::String tipoAberto;
   #endif
    juce::AudioDeviceManager& devices() { return deviceManager; }
    PedalBoard& board() { return pedalBoard; }
    Tuner& tuner() { return tunerAnalyzer; }
    FaixaFundo& faixa() { return faixaFundo; }   // música para tocar junto (respeita o MUDO e entra na gravação)

    // Controles globais (UI escreve, áudio lê)
    std::atomic<float> ganhoEntradaDb { 0.0f };
    std::atomic<float> volumeSaidaDb  { 0.0f };
    std::atomic<bool>  mudo           { true };   // começa mudo: evita microfonia com o alto-falante do celular
    std::atomic<bool>  afinadorAtivo  { false };  // afinador ligado = saída muda
    std::atomic<int>   canalEntrada   { -1 };   // -1 = automático (canal com sinal)
    float nivelCanal[2] { 0.0f, 0.0f };          // só a thread de áudio usa
    int   canalAuto = 0;

    // Medidores (áudio escreve, UI lê)
    std::atomic<float> picoEntrada { 0.0f }, picoSaida { 0.0f };   // saída: antes do limiter (medidor cheio = ele está segurando)
    std::atomic<double> taxaAmostragem { 0.0 };
    std::atomic<int> tamanhoBuffer { 0 };

    double latenciaTotalMs() const;

    // Retorno da interface (eco do próprio som voltando pela entrada USB): detecta e cancela.
    CanceladorRetorno& retorno() { return cancelador; }

    // IR do pedal Caixa, pela biblioteca (BibliotecaIR). Só a UI chama.
    bool usarIR (const juce::String& nome);
    void usarModeloCaixa();
    juce::String irAtual() const;   // vazio = modelo interno

    // Gravador: salva o som que sai da pedaleira (antes do MUDO) num WAV mono de 24 bits.
    // O disco é escrito por uma thread de fundo; o áudio só copia para uma fila. Só a UI chama.
    bool iniciarGravacao (const juce::File& destino);
    void pararGravacao();
    bool gravando() const { return gravAtivo.load() != nullptr; }
    double segundosGravados() const;
    std::atomic<bool> taxaMudouGravando { false };   // o aparelho trocou de taxa no meio da gravação
    std::atomic<int> gravPerdidos { 0 };             // blocos que não couberam na fila do disco

    // Estado completo (pedais, parâmetros, ordem) em JSON — para presets e para lembrar ao reabrir.
    juce::var salvarEstado() const;
    void carregarEstado (const juce::var& estado);

    // juce::AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn,
                                           float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

private:
    std::unique_ptr<UsbDireto> usb;
    bool usbQuer = false, usbPediu = false, usbPronto = false;
    int usbErros = 0;
    juce::uint32 usbProxima = 0;
    juce::String usbSituacao;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void aplicarMapa (int gatilho, int valor, bool nota);   // thread do MIDI, com mapaLock

    juce::CriticalSection mapaLock;
    std::vector<Mapeamento> mapa;
    std::array<int, 128> ultimoValorCC;   // para achar a "pisada" (valor passou de < 64 para >= 64)

    juce::AudioDeviceManager deviceManager;
    PedalBoard pedalBoard;
    Tuner tunerAnalyzer;
    FaixaFundo faixaFundo;
    CanceladorRetorno cancelador;
    std::vector<float> mono;
    Smoothed inGain, outGain;
    LimiterSaida limSaida, limGrav;   // a gravação tem o seu: ela não segue o MUDO
    // troca de preset sem estalo: a UI pede silêncio, o áudio abaixa o som da pedaleira, a UI troca tudo e o som volta
    struct TrocaSuave;
    std::atomic<int> trocasPedidas { 0 };
    std::atomic<bool> trocaEmSilencio { false };
    std::atomic<juce::uint32> ultimoBlocoMs { 0 };
    float ganhoTroca = 1.0f;     // só a thread de áudio usa
    int esperaTroca = 0;
    std::vector<float> rampaTroca;
    float clickGuard = 0.0f;  // fade-in curto ao iniciar
    int ultimoBlocoMax = 0;

    juce::TimeSliceThread gravThread { "Gravador" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> gravWriter;
    juce::CriticalSection gravLock;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> gravAtivo { nullptr };
    std::atomic<juce::int64> gravAmostras { 0 };
    std::atomic<double> gravTaxa { 48000.0 };
    std::vector<float> gravBuf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace ped
