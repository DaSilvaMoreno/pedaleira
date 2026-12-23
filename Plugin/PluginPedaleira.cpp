// Versão VST3 da Pedaleira: o mesmo motor e a mesma tela do app, dentro de um DAW.
#include <JuceHeader.h>
#include "../Source/ui/MainComponent.h"
#include <clocale>

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

// Parâmetro do DAW que lê e escreve direto no motor. A tela e os presets mudam o motor sem avisar o DAW:
// quem avisa é avisarSeMudou(), chamado por um timer.
class ParamMotor : public juce::AudioProcessorParameterWithID
{
public:
    ParamMotor (const juce::String& id, const juce::String& nome) : AudioProcessorParameterWithID (juce::ParameterID (id, 1), nome) {}

    void avisarSeMudou()
    {
        const float v = getValue();
        if (std::abs (v - avisado.load()) < 1.0e-5f) return;
        avisado = v;
        beginChangeGesture();
        sendValueChangedMessageToListeners (v);
        endChangeGesture();
    }

    void setValue (float v) override
    {
        if (std::abs (v - getValue()) > 1.0e-6f) escrever (v);   // eco do próprio valor não mexe no knob
        avisado = getValue();
    }
    virtual void escrever (float v01) = 0;

protected:
    std::atomic<float> avisado { -1.0f };
};

class ParamPedal : public ParamMotor
{
public:
    ParamPedal (ped::Effect& e, int indice)
        : ParamMotor (juce::String (e.id()) + "." + e.paramInfo (indice).id, u8 (e.nome()) + ": " + u8 (e.paramInfo (indice).nome)),
          fx (e), k (indice), info (e.paramInfo (indice)), faixa (info.min, info.max)
    {
        if (info.skewCentre > info.min && info.skewCentre < info.max) faixa.setSkewForCentre (info.skewCentre);
    }
    float getValue() const override { return norm (fx.getParam (k)); }
    float getDefaultValue() const override { return norm (info.def); }
    void escrever (float v) override { fx.setParam (k, real (v)); }
    bool isDiscrete() const override { return info.escolhas != nullptr; }
    int getNumSteps() const override { return isDiscrete() ? juce::roundToInt (info.max) + 1 : AudioProcessorParameter::getNumSteps(); }
    juce::String getLabel() const override { return u8 (info.unidade); }
    juce::String getText (float v, int) const override
    {
        const float r = real (v);
        return isDiscrete() ? u8 (info.escolhas[juce::roundToInt (r)]) : juce::String (r, 2);
    }
    float getValueForText (const juce::String& t) const override
    {
        if (isDiscrete())
            for (int i = 0; i < getNumSteps(); ++i)
                if (t.trim().equalsIgnoreCase (u8 (info.escolhas[i]))) return norm ((float) i);
        return norm (t.replaceCharacter (',', '.').getFloatValue());
    }

private:
    float norm (float r) const { return faixa.convertTo0to1 (juce::jlimit (info.min, info.max, r)); }
    float real (float v) const
    {
        const float r = faixa.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, v));
        return info.escolhas != nullptr ? (float) juce::roundToInt (r) : r;
    }
    ped::Effect& fx;
    const int k;
    const ped::ParamInfo& info;
    juce::NormalisableRange<float> faixa;
};

class ParamLigado : public ParamMotor
{
public:
    explicit ParamLigado (ped::Effect& e) : ParamMotor (juce::String (e.id()) + ".ligado", u8 (e.nome()) + ": Ligado"), fx (e) {}
    float getValue() const override { return fx.ligado.load() ? 1.0f : 0.0f; }
    float getDefaultValue() const override { return 0.0f; }
    void escrever (float v) override { fx.ligado = v >= 0.5f; }
    bool isDiscrete() const override { return true; }
    bool isBoolean() const override { return true; }
    int getNumSteps() const override { return 2; }
    juce::String getText (float v, int) const override { return v >= 0.5f ? "Ligado" : "Desligado"; }
    float getValueForText (const juce::String& t) const override { return t.trim().equalsIgnoreCase ("Ligado") || t.getIntValue() > 0 ? 1.0f : 0.0f; }

private:
    ped::Effect& fx;
};

class ParamNivel : public ParamMotor
{
public:
    ParamNivel (const char* id, const juce::String& nome, std::atomic<float>& v, float minimo, float maximo)
        : ParamMotor (id, nome), valor (v), a (minimo), b (maximo) {}
    float getValue() const override { return juce::jlimit (0.0f, 1.0f, (valor.load() - a) / (b - a)); }
    float getDefaultValue() const override { return -a / (b - a); }   // 0 dB
    void escrever (float v) override { valor = a + juce::jlimit (0.0f, 1.0f, v) * (b - a); }
    juce::String getLabel() const override { return "dB"; }
    juce::String getText (float v, int) const override { return juce::String (a + v * (b - a), 1); }
    float getValueForText (const juce::String& t) const override { return juce::jlimit (0.0f, 1.0f, (t.replaceCharacter (',', '.').getFloatValue() - a) / (b - a)); }

private:
    std::atomic<float>& valor;
    const float a, b;
};
} // namespace

class PedaleiraPlugin : public juce::AudioProcessor, private juce::Timer
{
public:
    PedaleiraPlugin()
        : AudioProcessor (BusesProperties().withInput ("Entrada", juce::AudioChannelSet::stereo())
                                           .withOutput (u8 ("Saída"), juce::AudioChannelSet::stereo()))
    {
       #if JUCE_WINDOWS
        std::setlocale (LC_CTYPE, ".UTF-8");   // maiúsculas com acento (o runtime é só deste plugin: não afeta o DAW)
       #endif
        motor.emPlugin = true;
        motor.mudo = false;
        ped::Presets p (motor);
        p.aplicar (p.lista()[0]);
        carregarMapaMidi();

        add (new ParamNivel ("entrada", "Entrada", motor.ganhoEntradaDb, -24.0f, 24.0f));
        add (new ParamNivel ("saida", u8 ("Saída"), motor.volumeSaidaDb, -60.0f, 12.0f));
        auto& b = motor.board();
        for (int i = 0; i < b.size(); ++i)
        {
            auto& fx = b.pedal (i);
            auto grupo = std::make_unique<juce::AudioProcessorParameterGroup> (fx.id(), u8 (fx.nome()), "|");
            auto por = [&] (ParamMotor* q) { params.push_back (q); grupo->addChild (std::unique_ptr<juce::AudioProcessorParameter> (q)); };
            por (new ParamLigado (fx));
            for (int k = 0; k < fx.numParams(); ++k) por (new ParamPedal (fx, k));
            addParameterGroup (std::move (grupo));
        }
        setLatencySamples (motor.latenciaPedais());
        startTimerHz (30);
    }
    ~PedaleiraPlugin() override { stopTimer(); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }   // delays e reverbs
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Pedaleira"; }
    void changeProgramName (int, const juce::String&) override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        auto serve = [] (const juce::AudioChannelSet& c) { return c == juce::AudioChannelSet::mono() || c == juce::AudioChannelSet::stereo(); };
        return serve (l.getMainInputChannelSet()) && serve (l.getMainOutputChannelSet());
    }

    void prepareToPlay (double sr, int bloco) override
    {
        motor.preparar (sr, bloco);
        setLatencySamples (motor.latenciaPedais());
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) override
    {
        for (const auto m : midi) motor.receberMidi (m.getMessage());
        midi.clear();
        motor.processar (buf.getArrayOfReadPointers(), getTotalNumInputChannels(),
                         buf.getArrayOfWritePointers(), getTotalNumOutputChannels(), buf.getNumSamples());
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation (juce::MemoryBlock& destino) override
    {
        auto v = motor.salvarEstado();
        if (auto* o = v.getDynamicObject())
        {
            o->setProperty ("presetNome", motor.nomePreset);
            o->setProperty ("canal", motor.canalEntrada.load());
            o->setProperty ("larguraJanela", largura.load());
            o->setProperty ("alturaJanela", altura.load());
        }
        const auto txt = juce::JSON::toString (v, true);
        destino.replaceAll (txt.toRawUTF8(), txt.getNumBytesAsUTF8());
    }

    void setStateInformation (const void* dados, int tam) override
    {
        const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (dados), tam));
        if (! v.isObject() || v["pedais"].getArray() == nullptr) return;
        motor.carregarEstado (v);
        motor.nomePreset = v["presetNome"].toString();
        motor.canalEntrada = juce::jlimit (-1, 1, (int) v.getProperty ("canal", -1));
        largura = juce::jlimit (760, 3000, (int) v.getProperty ("larguraJanela", 1180));
        altura = juce::jlimit (480, 2000, (int) v.getProperty ("alturaJanela", 680));
        motor.estadoTrocado = true;
    }

    std::atomic<int> largura { 1180 }, altura { 680 };
    ped::AudioEngine motor;

private:
    void add (ParamMotor* q) { params.push_back (q); addParameter (q); }

    void timerCallback() override
    {
        for (auto* q : params) q->avisarSeMudou();
        if (const int l = motor.latenciaPedais(); l != getLatencySamples()) setLatencySamples (l);
    }

    // o mapeamento feito no app (ou em outra pista) já vale antes de a janela abrir
    void carregarMapaMidi()
    {
        std::vector<ped::Mapeamento> mapa;
        const auto v = juce::JSON::parse (ped::Presets::arquivoUltimo().getSiblingFile ("midi-mapa.json"));
        if (auto* a = v["mapa"].getArray())
            for (auto& item : *a)
                if (ped::Mapeamento m; ped::Mapeamento::deVar (item, m)) mapa.push_back (m);
        motor.setMapa (std::move (mapa));
    }

    std::vector<ParamMotor*> params;   // os donos são o AudioProcessor e os grupos
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedaleiraPlugin)
};

class PedaleiraEditor : public juce::AudioProcessorEditor
{
public:
    explicit PedaleiraEditor (PedaleiraPlugin& p) : AudioProcessorEditor (p), plugin (p), tela (&p.motor)
    {
        addAndMakeVisible (tela);
        setResizable (true, true);
        setResizeLimits (760, 480, 3000, 2000);
        setSize (plugin.largura.load(), plugin.altura.load());
        pronto = true;
    }
    void resized() override
    {
        tela.setBounds (getLocalBounds());
        if (pronto) { plugin.largura = getWidth(); plugin.altura = getHeight(); }
    }

private:
    PedaleiraPlugin& plugin;
    ped::MainComponent tela;
    bool pronto = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedaleiraEditor)
};

juce::AudioProcessorEditor* PedaleiraPlugin::createEditor() { return new PedaleiraEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PedaleiraPlugin(); }
