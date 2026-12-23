#include <JuceHeader.h>
#include "ui/MainComponent.h"
#include <clocale>

class PedaleiraApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return ProjectInfo::projectName; }
    const juce::String getApplicationVersion() override { return ProjectInfo::versionString; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
       #if JUCE_WINDOWS
        std::setlocale (LC_CTYPE, ".UTF-8");   // sem isso as maiúsculas perdem os acentos ("REPETIçõES")
       #endif
        traduzirJuce();
        mainWindow = std::make_unique<MainWindow> (getApplicationName());
    }

    // textos das telas prontas da JUCE (configuração de áudio) em português
    static void traduzirJuce()
    {
        static const char* const pares[][2] = {
            { "Output:", "Saída:" }, { "Input:", "Entrada:" }, { "Test", "Testar" },
            { "Active output channels:", "Canais de saída:" }, { "Active input channels:", "Canais de entrada:" },
            { "Sample rate:", "Taxa de amostragem:" }, { "Audio buffer size:", "Tamanho do buffer:" },
            { "Audio device type:", "Tipo de áudio:" }, { "Device:", "Dispositivo:" },
            { "Control Panel", "Painel de controle" }, { "Reset Device", "Reiniciar dispositivo" },
            { "Show advanced settings...", "Mostrar opções avançadas..." },
            { "Active MIDI inputs:", "Entradas MIDI:" }, { "MIDI Output:", "Saída MIDI:" },
            { "No MIDI inputs available", "Nenhuma entrada MIDI" }, { "Bluetooth MIDI", "MIDI Bluetooth" },
            { "Scan for bluetooth MIDI devices", "Procurar MIDI por Bluetooth" },
            { "Plays a test tone", "Toca um som de teste" },
            { "Opens the device's own control panel", "Abre o painel do próprio dispositivo" },
            { "Error when trying to open audio device!", "Erro ao abrir o dispositivo de áudio!" },
            { "(no audio input channels found)", "(nenhum canal de entrada)" },
            { "(no audio output channels found)", "(nenhum canal de saída)" },
            { "System Default (Input)", "Padrão do sistema" }, { "System Default (Output)", "Padrão do sistema" },
            { "none", "nenhum" }, { "OK", "OK" } };
        juce::String txt = "language: Portuguese\ncountries: br pt\n\n";
        for (auto& p : pares)
            txt << "\"" << juce::String (juce::CharPointer_UTF8 (p[0])) << "\" = \"" << juce::String (juce::CharPointer_UTF8 (p[1])) << "\"\n";
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (txt, false));
    }
    void shutdown() override { mainWindow = nullptr; }
    void systemRequestedQuit() override { quit(); }
    bool backButtonPressed() override { return mainWindow != nullptr && mainWindow->voltar(); }

    // celular: ao ir para segundo plano, salva o estado (o app pode ser encerrado pelo sistema)
    void suspended() override
    {
        if (mainWindow != nullptr) mainWindow->salvar();
    }

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, juce::Colour (0xff1b1d22), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (content = new ped::MainComponent(), true);
           #if JUCE_IOS || JUCE_ANDROID
            setFullScreen (true);
           #else
            // computador: janela deitada, do tamanho e no lugar em que foi deixada da última vez
            setResizable (true, true);
            setResizeLimits (760, 480, 10000, 10000);
            const auto salva = arquivoJanela().loadFileAsString();
            if (salva.isEmpty() || ! restoreWindowStateFromString (salva))
                centreWithSize (1280, 720);
           #endif
            setVisible (true);
        }
       #if JUCE_WINDOWS || JUCE_MAC || JUCE_LINUX
        ~MainWindow() override
        {
            if (juce::Desktop::getInstance().getKioskModeComponent() == this)
                juce::Desktop::getInstance().setKioskModeComponent (nullptr);
            arquivoJanela().getParentDirectory().createDirectory();
            arquivoJanela().replaceWithText (getWindowStateAsString());
        }
        static juce::File arquivoJanela()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Pedaleira").getChildFile ("janela.txt");
        }
        // Esc = botão voltar do celular; F11 = tela cheia
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey) { voltar(); return true; }
            if (k == juce::KeyPress::F11Key)    { auto& d = juce::Desktop::getInstance(); d.setKioskModeComponent (d.getKioskModeComponent() == nullptr ? this : nullptr, false); return true; }
            return DocumentWindow::keyPressed (k);
        }
       #endif
        void salvar() { if (content != nullptr) content->salvarEstado(); }
        bool voltar() { return content != nullptr && content->voltar(); }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    private:
        ped::MainComponent* content = nullptr;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (PedaleiraApplication)
