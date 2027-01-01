#define JUCE_CORE_INCLUDE_JNI_HELPERS 1   // UsbDireto.h
#include "AudioEngine.h"
#include "UsbDireto.h"
#include "BibliotecaIR.h"
#include "../dsp/AmpCab.h"

namespace ped
{
#if ! JUCE_ANDROID
class UsbDireto {};
#endif

AudioEngine::AudioEngine() { ultimoValorCC.fill (-1); }

AudioEngine::~AudioEngine()
{
    usb.reset();
   #if JUCE_WINDOWS
    // só grava o que o usuário mudou em Config: assim, sem escolha dele, o app segue a placa padrão do Windows,
    // e uma interface desligada hoje continua lembrada para a próxima vez
    if (deviceManager.getCurrentAudioDevice() != nullptr
        && (deviceManager.getCurrentAudioDeviceType() != tipoAberto || ! (deviceManager.getAudioDeviceSetup() == setupAberto)))
        if (auto xml = deviceManager.createStateXml())
        {
            arquivoAudio().getParentDirectory().createDirectory();
            xml->writeTo (arquivoAudio());
        }
   #endif
    deviceManager.removeMidiInputDeviceCallback ({}, this);
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
    pararGravacao();
    gravThread.stopThread (2000);
}

bool AudioEngine::iniciarGravacao (const juce::File& destino)
{
    pararGravacao();
    const double sr = taxaAmostragem.load();
    if (sr <= 0.0) return false;   // áudio ainda não abriu: não sabemos a taxa certa do arquivo
    destino.deleteFile();
    std::unique_ptr<juce::OutputStream> os (destino.createOutputStream());
    if (os == nullptr) return false;
    juce::WavAudioFormat wav;
    auto opcoes = juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24);
    auto writer = wav.createWriterFor (os, opcoes);
    if (writer == nullptr) return false;
    if (! gravThread.isThreadRunning()) gravThread.startThread();
    gravAmostras = 0; gravPerdidos = 0; taxaMudouGravando = false;
    gravTaxa = sr;
    auto novo = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), gravThread, (int) (sr * 4.0));
    novo->setFlushInterval ((int) (sr * 2.0));   // cabeçalho atualizado: sobrevive se o Android matar o app
    const juce::ScopedLock sl (gravLock);
    gravWriter = std::move (novo);
    gravAtivo = gravWriter.get();
    return true;
}

void AudioEngine::pararGravacao()
{
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> fim;
    {
        const juce::ScopedLock sl (gravLock);   // o áudio usa TryLock: nunca espera por aqui
        gravAtivo = nullptr;
        fim = std::move (gravWriter);
    }
    fim.reset();   // descarrega a fila e fecha o arquivo (fora da trava)
}

double AudioEngine::segundosGravados() const
{
    return (double) gravAmostras.load() / juce::jmax (1.0, gravTaxa.load());
}

#if JUCE_WINDOWS
juce::File AudioEngine::arquivoAudio()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Pedaleira").getChildFile ("audio.xml");
}

void AudioEngine::abrirPlacaWindows()
{
    auto abriu = [this] { return deviceManager.getCurrentAudioDevice() != nullptr; };

    // o que foi escolhido em Config da última vez
    if (const auto xml = juce::parseXML (arquivoAudio()))
        deviceManager.initialise (2, 2, xml.get(), false);

    // Senão: WASAPI de baixa latência na placa padrão (não toma a placa dos outros programas).
    // ASIO fica para o usuário escolher: drivers genéricos instalados por outros programas podem travar.
    // O tipo vai direto no XML: trocar de tipo com uma placa já aberta faz a JUCE parar a tela por 1,5 s.
    for (auto* tipo : { "Windows Audio (Low Latency Mode)", "Windows Audio", "DirectSound" })
    {
        if (abriu()) break;
        for (auto* t : deviceManager.getAvailableDeviceTypes())
        {
            if (t->getTypeName() != tipo) continue;
            const auto saidas = t->getDeviceNames (false), entradas = t->getDeviceNames (true);
            juce::XmlElement xml ("DEVICESETUP");
            xml.setAttribute ("deviceType", tipo);
            xml.setAttribute ("audioOutputDeviceName", saidas[t->getDefaultDeviceIndex (false)]);
            xml.setAttribute ("audioInputDeviceName", entradas[t->getDefaultDeviceIndex (true)]);
            deviceManager.initialise (2, 2, &xml, false);
            if (! abriu()) break;
            // menor buffer com folga contra estalos: 128 amostras ou o primeiro acima disso
            auto setup = deviceManager.getAudioDeviceSetup();
            for (int n : deviceManager.getCurrentAudioDevice()->getAvailableBufferSizes())
                if (n >= 128) { setup.bufferSize = n; break; }
            deviceManager.setAudioDeviceSetup (setup, true);
            break;
        }
    }
    if (! abriu()) deviceManager.initialise (2, 2, nullptr, true);

    setupAberto = deviceManager.getAudioDeviceSetup();
    tipoAberto = deviceManager.getCurrentAudioDeviceType();
}
#endif

void AudioEngine::iniciar()
{
    auto abrir = [this]
    {
       #if JUCE_WINDOWS
        abrirPlacaWindows();
       #else
        deviceManager.initialise (2, 2, nullptr, true);
        // pede o menor buffer possível: latência baixa é o que importa numa pedaleira
        auto setup = deviceManager.getAudioDeviceSetup();
        // Não escolher a interface USB pelo nome: no Xiaomi + Momix a entrada aberta assim (estéreo,
        // id explícito) não entregava o sinal. O padrão do sistema já roteia entrada e saída para a USB.
        // No Android a JUCE oferece múltiplos do "burst" nativo; o padrão dela é ~40 ms (alto demais
        // para tocar). Usamos 2 bursts (~10 ms): baixa latência com folga contra estalos.
        // O usuário pode mudar em Config.
        if (auto* dev = deviceManager.getCurrentAudioDevice())
        {
            const auto sizes = dev->getAvailableBufferSizes();
            setup.bufferSize = sizes.size() > 1 ? sizes[1] : (sizes.isEmpty() ? dev->getDefaultBufferSize() : sizes[0]);
            const auto erro = deviceManager.setAudioDeviceSetup (setup, true);
            if (erro.isNotEmpty()) DBG ("Audio: " << erro);
        }
       #endif
        deviceManager.addAudioCallback (this);
        deviceManager.addMidiInputDeviceCallback ({}, this);
        atualizarMidi();
       #if JUCE_ANDROID
        usbQuer = arquivoUsb().existsAsFile();
        usbPronto = true;
       #endif
    };

   #if JUCE_ANDROID || JUCE_IOS
    juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio,
        [abrir] (bool ok) { if (ok) abrir(); });
   #else
    abrir();
   #endif
}

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    preparar (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void AudioEngine::preparar (double sr, int bloco)
{
    // alguns aparelhos Android entregam blocos maiores que o anunciado: reserva folga
    const int maxBlock = std::max (bloco, 256) * 4;
    ultimoBlocoMax = maxBlock;
    mono.assign ((size_t) maxBlock, 0.0f);
    gravBuf.assign ((size_t) maxBlock, 0.0f);
    rampaTroca.assign ((size_t) maxBlock, 1.0f);
    pedalBoard.prepare (sr, maxBlock);
    tunerAnalyzer.prepare (sr);
    faixaFundo.prepare (sr, maxBlock);
    if (! emPlugin) cancelador.prepare (sr, maxBlock);
    inGain.prepare (sr); outGain.prepare (sr);
    inGain.snap (dbToGain (ganhoEntradaDb.load()));
    outGain.snap (0.0f);
    limSaida.prepare (sr); limGrav.prepare (sr);
    clickGuard = 0.0f;
    if (gravAtivo.load() != nullptr && std::abs (sr - gravTaxa.load()) > 1.0)
        taxaMudouGravando = true;   // a UI para a gravação (o WAV ficaria com a velocidade errada)
    taxaAmostragem = sr;
    tamanhoBuffer = bloco;
}

void AudioEngine::atualizarMidi()
{
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (! deviceManager.isMidiInputDeviceEnabled (d.identifier))
            deviceManager.setMidiInputDeviceEnabled (d.identifier, true);
}

std::vector<Mapeamento> AudioEngine::getMapa() const
{
    const juce::ScopedLock sl (mapaLock);
    return mapa;
}

void AudioEngine::setMapa (std::vector<Mapeamento> m)
{
    const juce::ScopedLock sl (mapaLock);
    mapa = std::move (m);
}

void AudioEngine::aplicarMapa (int gatilho, int valor, bool nota)
{
    // "pisada": nota apertada, ou CC que passou de < 64 para >= 64 (botão momentâneo manda 127 e depois 0)
    const int antes = nota ? -1 : ultimoValorCC[(size_t) gatilho];
    const bool pisou = nota ? valor > 0 : (valor >= 64 && antes < 64);
    const bool alto = valor >= 64;
    const float v01 = (float) valor / 127.0f;

    const juce::ScopedLock sl (mapaLock);
    for (int i = 0; i < (int) mapa.size(); ++i)
    {
        const auto& mp = mapa[(size_t) i];
        if (mp.gatilho != gatilho) continue;
        bool aplicou = false;
        const int ip = mp.pedal.isNotEmpty() ? pedalBoard.indexOf (mp.pedal.toStdString()) : -1;
        // liga/desliga: "alternar" muda a cada pisada; "seguir" acompanha o pedal (nota solta = desliga)
        const bool mudar = mp.seguir ? (nota || antes < 0 || alto != (antes >= 64)) : pisou;
        auto estadoNovo = [&] (bool atual) { return mp.seguir ? alto : ! atual; };
        switch (mp.acao)
        {
            case Mapeamento::Acao::PresetProx: if (pisou) { midiPassos += 1; aplicou = true; } break;
            case Mapeamento::Acao::PresetAnt:  if (pisou) { midiPassos -= 1; aplicou = true; } break;
            case Mapeamento::Acao::PresetPos:  if (pisou) { midiPrograma = mp.n; aplicou = true; } break;
            case Mapeamento::Acao::Pedal:
                if (ip >= 0 && mudar) { auto& p = pedalBoard.pedal (ip); p.ligado = estadoNovo (p.ligado.load()); aplicou = true; }
                break;
            case Mapeamento::Acao::Looper:
                if (ip >= 0 && pisou)
                    if (auto* lp = dynamic_cast<Looper*> (&pedalBoard.pedal (ip)))
                    { lp->ligado = true; lp->comandar ((Looper::Comando) juce::jlimit (1, 4, mp.n)); aplicou = true; }
                break;
            case Mapeamento::Acao::Param:
                if (ip >= 0)
                {
                    auto& p = pedalBoard.pedal (ip);
                    const int k = p.findParam (mp.param.toStdString());
                    if (k < 0) break;
                    const auto& in = p.paramInfo (k);
                    if (nota)
                    {
                        // botão (nota) num knob: cada pisada alterna entre o mínimo e o máximo
                        if (! pisou) break;
                        p.setParam (k, p.getParam (k) > 0.5f * (in.min + in.max) ? in.min : in.max);
                    }
                    else if (in.escolhas != nullptr)
                        p.setParam (k, (float) juce::roundToInt (v01 * in.max));
                    else
                    {
                        juce::NormalisableRange<float> faixa (in.min, in.max);
                        if (in.skewCentre > in.min && in.skewCentre < in.max) faixa.setSkewForCentre (in.skewCentre);
                        p.setParam (k, faixa.convertFrom0to1 (v01));
                    }
                    aplicou = true;
                }
                break;
            case Mapeamento::Acao::Entrada:
                ganhoEntradaDb = nota ? (pisou ? 0.0f : ganhoEntradaDb.load()) : juce::jmap (v01, -24.0f, 24.0f);
                aplicou = true;
                break;
            case Mapeamento::Acao::Saida:
                volumeSaidaDb = nota ? (pisou ? 0.0f : volumeSaidaDb.load()) : dbDeExpressao (v01, -60.0f, 6.0f);
                aplicou = true;
                break;
            case Mapeamento::Acao::FaixaVolume:
                faixaFundo.volumeDb = nota ? (pisou ? -6.0f : faixaFundo.volumeDb.load()) : dbDeExpressao (v01, -30.0f, 6.0f);
                aplicou = true;
                break;
            case Mapeamento::Acao::Mudo:
                if (mudar) { mudo = estadoNovo (mudo.load()); aplicou = true; }
                break;
            case Mapeamento::Acao::Afinador:
                if (mudar) { midiAfinador = mp.seguir ? (alto ? 1 : 0) : 2; aplicou = true; }
                break;
            case Mapeamento::Acao::FaixaTocar:
                if (mudar) { midiFaixa = mp.seguir ? (alto ? 1 : 0) : 2; aplicou = true; }
                break;
        }
        if (aplicou) { midiUltimaAcao = i; ++midiContAcao; midiRecebido = true; }
    }
}

void AudioEngine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    // aprender: o primeiro botão pisado / knob mexido vira o gatilho do mapeamento que a UI está montando
    if (midiAprendendo.load() && ((m.isController() && m.getControllerNumber() < 120) || m.isNoteOn()))
    {
        const int g = m.isController() ? m.getControllerNumber() : 128 + m.getNoteNumber();
        if (m.isController()) ultimoValorCC[(size_t) g] = m.getControllerValue();
        midiAprendendo = false;
        midiCapturado = g;
        midiRecebido = true;
        return;
    }
    // Program Change escolhe o preset pelo número (no repertório, se houver)
    if (m.isProgramChange()) { midiPrograma = m.getProgramChangeNumber(); midiRecebido = true; return; }
    if (m.isController() && m.getControllerNumber() < 120)
    {
        const int cc = m.getControllerNumber();
        aplicarMapa (cc, m.getControllerValue(), false);
        ultimoValorCC[(size_t) cc] = m.getControllerValue();
    }
    else if (m.isNoteOn())  aplicarMapa (128 + m.getNoteNumber(), juce::jmax (1, (int) m.getVelocity()), true);
    else if (m.isNoteOff()) aplicarMapa (128 + m.getNoteNumber(), 0, true);

    // pedal de expressão MIDI: o CC configurado no pedal "Expressão" move a posição dele
    if (! m.isController()) return;
    const int ie = pedalBoard.indexOf ("expr");
    if (ie < 0) return;
    if (auto* ex = dynamic_cast<Expression*> (&pedalBoard.pedal (ie)))
        if (m.getControllerNumber() == ex->ccMidi())
        {
            ex->setParam (ex->indicePosicao(), (float) m.getControllerValue() * (100.0f / 127.0f));
            midiRecebido = true;
        }
}

void AudioEngine::audioDeviceStopped() { pedalBoard.reset(); faixaFundo.release(); }

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const* in, int numIn,
                                                    float* const* out, int numOut, int n,
                                                    const juce::AudioIODeviceCallbackContext&)
{
    processar (in, numIn, out, numOut, n);
}

void AudioEngine::processar (const float* const* in, int numIn, float* const* out, int numOut, int n)
{
    if (ultimoBlocoMax <= 0) return;   // ainda não preparado
    juce::ScopedNoDenormals noDenormals;

    ultimoBlocoMs.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    int done = 0;
    while (done < n)
    {
        const int chunk = std::min (n - done, ultimoBlocoMax);
        float* m = mono.data();

        // entrada: canal escolhido (instrumento é mono)
        int ch = std::min (canalEntrada.load (std::memory_order_relaxed), numIn - 1);
        if (ch < 0 && numIn > 0)
        {
            // Automático: acompanha o nível de cada canal e usa o que tem instrumento
            // (interfaces estéreo como a Momix põem a guitarra em só um dos lados)
            for (int c = 0; c < std::min (numIn, 2); ++c)
            {
                float pk = 0.0f;
                if (in[c] != nullptr)
                    for (int i = 0; i < chunk; ++i) pk = std::max (pk, std::fabs (in[c][done + i]));
                nivelCanal[c] = std::max (pk, nivelCanal[c] * 0.995f);
            }
            if (numIn > 1 && nivelCanal[1 - canalAuto] > 2.0f * nivelCanal[canalAuto] + 1.0e-4f)
                canalAuto = 1 - canalAuto;
            ch = numIn > 1 ? canalAuto : 0;
        }
        if (ch >= 0 && in[ch] != nullptr) std::copy (in[ch] + done, in[ch] + done + chunk, m);
        else std::fill (m, m + chunk, 0.0f);

        // tira da entrada o som do próprio app que a interface devolveu (eco/microfonia)
        if (! emPlugin) cancelador.processarEntrada (m, chunk);

        inGain.setTarget (dbToGain (ganhoEntradaDb.load (std::memory_order_relaxed)));
        float pIn = 0.0f;
        for (int i = 0; i < chunk; ++i) { m[i] *= inGain.next(); pIn = std::max (pIn, std::fabs (m[i])); }

        if (afinadorAtivo.load (std::memory_order_relaxed))
            tunerAnalyzer.push (m, chunk);

        // troca de preset: desce em 6 ms, fica em silêncio enquanto a UI troca (e mais 10 ms para os filtros
        // assentarem) e volta em 15 ms. A rampa vale na entrada e na saída dos pedais: só na saída, o som entraria
        // de repente nos ecos e reverbs recém-ligados e o corte voltaria no eco. A faixa de fundo não é afetada.
        const bool trocando = trocasPedidas.load (std::memory_order_acquire) > 0;
        const bool comRampa = trocando || ganhoTroca < 1.0f;
        if (comRampa)
        {
            const float taxa = (float) taxaAmostragem.load (std::memory_order_relaxed);
            const float desce = 1.0f / (0.006f * taxa), sobe = 1.0f / (0.015f * taxa);
            if (trocando) esperaTroca = (int) (0.010f * taxa);
            for (int i = 0; i < chunk; ++i)
            {
                if (trocando) ganhoTroca = std::max (0.0f, ganhoTroca - desce);
                else if (esperaTroca > 0 && ganhoTroca <= 0.0f) --esperaTroca;
                else ganhoTroca = std::min (1.0f, ganhoTroca + sobe);
                rampaTroca[(size_t) i] = ganhoTroca;
                m[i] *= ganhoTroca;
            }
        }

        pedalBoard.process (m, chunk);

        if (comRampa)
        {
            for (int i = 0; i < chunk; ++i) m[i] *= rampaTroca[(size_t) i];
            if (trocando && ganhoTroca <= 0.0f) trocaEmSilencio.store (true, std::memory_order_release);
        }

        // faixa de fundo (estéreo, já com o volume dela); entra na saída e na gravação
        const bool comFaixa = faixaFundo.render (chunk);
        const float* fl = comFaixa ? faixaFundo.esquerda() : nullptr;
        const float* fr = comFaixa ? faixaFundo.direita() : nullptr;

        // gravador: som da pedaleira com o volume de saída, mas sem o mudo (dá para gravar com o app mudo)
        if (gravAtivo.load (std::memory_order_relaxed) != nullptr && chunk <= (int) gravBuf.size())
        {
            const juce::ScopedTryLock sl (gravLock);
            if (sl.isLocked())
                if (auto* w = gravAtivo.load())
                {
                    const float gv = dbToGain (volumeSaidaDb.load (std::memory_order_relaxed));
                    for (int i = 0; i < chunk; ++i)
                    {
                        const float s = (std::isfinite (m[i]) ? m[i] : 0.0f) + (comFaixa ? 0.5f * (fl[i] + fr[i]) : 0.0f);
                        const float y = s * gv;
                        gravBuf[(size_t) i] = clampf (y * limGrav.proximo (std::fabs (y)), -1.0f, 1.0f);
                    }
                    const float* canais[] = { gravBuf.data() };
                    if (w->write (canais, chunk)) gravAmostras.fetch_add (chunk, std::memory_order_relaxed);
                    else gravPerdidos.fetch_add (1, std::memory_order_relaxed);
                }
        }

        const bool silencio = mudo.load (std::memory_order_relaxed) || afinadorAtivo.load (std::memory_order_relaxed);
        outGain.setTarget (silencio ? 0.0f : dbToGain (volumeSaidaDb.load (std::memory_order_relaxed)));
        float pOut = 0.0f;
        float* oL = numOut > 0 ? out[0] : nullptr;
        float* oR = numOut > 1 ? out[1] : nullptr;
        for (int i = 0; i < chunk; ++i)
        {
            const float g = outGain.next();
            float x = std::isfinite (m[i]) ? m[i] : 0.0f;
            const float bl = (x + (comFaixa ? fl[i] : 0.0f)) * g;
            const float br = (x + (comFaixa ? fr[i] : 0.0f)) * g;
            const float pico = std::max (std::fabs (bl), std::fabs (br));
            const float gl = limSaida.proximo (pico);
            // proteção para os ouvidos: aconteça o que acontecer, nada passa de 0 dBFS
            const float yl = clampf (bl * gl, -1.0f, 1.0f);
            const float yr = clampf (br * gl, -1.0f, 1.0f);
            if (oL != nullptr) oL[done + i] = yl;
            if (oR != nullptr) oR[done + i] = yr;
            m[i] = yl;
            pOut = std::max (pOut, pico);
        }

        if (! emPlugin) cancelador.registrarSaida (m, chunk);   // m = o que foi para a saída (canal esquerdo)

        for (int c = 2; c < numOut; ++c)
            if (out[c] != nullptr) std::copy (m, m + chunk, out[c] + done);
        picoEntrada.store (std::max (pIn, picoEntrada.load (std::memory_order_relaxed)), std::memory_order_relaxed);
        picoSaida.store (std::max (pOut, picoSaida.load (std::memory_order_relaxed)), std::memory_order_relaxed);
        done += chunk;
    }
}

int AudioEngine::latenciaPedais() const
{
    int amostras = 0;
    for (int i : pedalBoard.getMontados())
        if (pedalBoard.pedal (i).ligado.load()) amostras += pedalBoard.pedal (i).latencySamples();
    return amostras;
}

double AudioEngine::latenciaTotalMs() const
{
    auto* dev = const_cast<juce::AudioDeviceManager&> (deviceManager).getCurrentAudioDevice();
    if (dev == nullptr) return 0.0;
    const double sr = dev->getCurrentSampleRate();
    // alguns aparelhos (e o emulador) não informam a latência ou devolvem valor inválido: -1 = desconhecida
    const int li = dev->getInputLatencyInSamples(), lo = dev->getOutputLatencyInSamples();
    if (li < 0 || lo < 0 || li + lo <= 0) return -1.0;
    int amostras = li + lo;
    for (int i = 0; i < pedalBoard.size(); ++i)
        if (pedalBoard.pedal (i).ligado.load()) amostras += pedalBoard.pedal (i).latencySamples();
    return sr > 0 ? 1000.0 * amostras / sr : 0.0;
}

#if JUCE_ANDROID
bool AudioEngine::usbTocando() const { return usb != nullptr && usb->tocando(); }

void AudioEngine::usarUsbDireto (bool sim)
{
    usbQuer = sim;
    usbPediu = false; usbErros = 0; usbProxima = 0; usbSituacao.clear();
    if (sim)
    {
        arquivoUsb().create();
        // o volume do Android deixa de valer: começa mudo e baixo para não assustar no fone
        mudo = true;
        volumeSaidaDb = juce::jmin (-10.0f, volumeSaidaDb.load());
    }
    else arquivoUsb().deleteFile();
    atualizarUsb();
}

void AudioEngine::atualizarUsb()
{
    if (! usbPronto) return;
    auto voltarAoSistema = [this]
    {
        if (usb == nullptr) return;
        usb.reset();
        cancelador.atrasoFixo = -1;
        pedalBoard.reset(); faixaFundo.release();
        deviceManager.restartLastAudioDevice();
    };
    if (! usbQuer) { voltarAoSistema(); return; }

    if (usb != nullptr)
    {
        if (usb->deuErro())
        {
            usbSituacao = usb->erro;
            ++usbErros;
            voltarAoSistema();
            usbPediu = false;
            usbProxima = juce::Time::getMillisecondCounter() + 3000;
            return;
        }
        usb->analisarLaco();
        if (usb->laco() >= 0) cancelador.atrasoFixo = usb->laco();
        return;
    }

    const auto agora = juce::Time::getMillisecondCounter();
    if (agora < usbProxima || usbErros >= 3) return;   // 3 falhas: fica no áudio do sistema até ligar de novo em Config
    usbProxima = agora + 1000;

    auto novo = std::make_unique<UsbDireto>();
    novo->processar = [this] (float* ent, float* l, float* r, int n)
    {
        const float* in[] = { ent };
        float* out[] = { l, r };
        processar (in, 1, out, 2, n);
    };
    // o áudio do sistema solta a interface antes de o app tomar conta dela
    if (novo->tentar (false, [this] { deviceManager.closeAudioDevice(); cancelador.atrasoFixo = 0; preparar (UsbDireto::kTaxa, UsbDireto::kBloco); }) == UsbDireto::Achado::Aberto)
    {
        usb = std::move (novo);
        usbSituacao.clear();
        return;
    }
    switch (novo->ultimo)
    {
        case UsbDireto::Achado::SemPermissao:
            usbSituacao = juce::String::fromUTF8 ("toque em OK para a Pedaleira usar a interface");
            if (! usbPediu) { usbPediu = true; novo->tentar (true, {}); }
            break;
        case UsbDireto::Achado::Erro:
            usbSituacao = novo->erro;
            ++usbErros;
            novo.reset();
            cancelador.atrasoFixo = -1;
            deviceManager.restartLastAudioDevice();
            break;
        default:
            usbSituacao = juce::String::fromUTF8 ("ligue a interface USB");
            usbPediu = false;
            break;
    }
}

juce::String AudioEngine::textoUsb() const
{
    if (! usbTocando()) return usbSituacao;
    const double laco = cancelador.atrasoMs();
    juce::String t = juce::String::fromUTF8 ("USB direto  ·  48 kHz  ·  ");
    t << (laco > 0.0 ? juce::String::fromUTF8 ("latência medida ") + juce::String (laco, 1)
                     : juce::String::fromUTF8 ("latência ~") + juce::String (juce::roundToInt (usb->latenciaNossaMs()))).replaceCharacter ('.', ',');
    t << (laco > 0.0 ? " ms" : " ms + interface");
    if (usb->cortes() > 0) t << juce::String::fromUTF8 ("  ·  cortes ") << usb->cortes();
    return t;
}
#else
bool AudioEngine::usbTocando() const { return false; }
void AudioEngine::usarUsbDireto (bool) {}
void AudioEngine::atualizarUsb() {}
juce::String AudioEngine::textoUsb() const { return {}; }
#endif

static Cabinet* caixaDe (PedalBoard& b)
{
    const int i = b.indexOf ("cab");
    return i >= 0 ? dynamic_cast<Cabinet*> (&b.pedal (i)) : nullptr;
}

bool AudioEngine::usarIR (const juce::String& nome)
{
    auto* cab = caixaDe (pedalBoard);
    BibliotecaIR::IR ir;
    if (cab == nullptr || ! BibliotecaIR::carregar (nome, ir)) return false;
    cab->carregarIR (std::move (ir.buf), ir.taxa, nome);
    return true;
}

void AudioEngine::usarModeloCaixa() { if (auto* cab = caixaDe (pedalBoard)) cab->usarModelo(); }

juce::String AudioEngine::irAtual() const
{
    auto* cab = caixaDe (const_cast<PedalBoard&> (pedalBoard));
    return cab != nullptr ? cab->getNomeIR() : juce::String();
}

juce::var AudioEngine::salvarEstado() const
{
    auto* raiz = new juce::DynamicObject();
    raiz->setProperty ("versao", 2);
    raiz->setProperty ("entradaDb", ganhoEntradaDb.load());
    raiz->setProperty ("saidaDb", volumeSaidaDb.load());

    juce::Array<juce::var> lista;
    auto ordem = pedalBoard.getMontados();
    for (int i = 0; i < pedalBoard.size(); ++i)
        if (std::find (ordem.begin(), ordem.end(), i) == ordem.end()) ordem.push_back (i);
    for (int idx : ordem)
    {
        const auto& p = pedalBoard.pedal (idx);
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", juce::String (p.id()));
        o->setProperty ("ligado", p.ligado.load());
        o->setProperty ("montado", pedalBoard.montado (idx));
        auto* params = new juce::DynamicObject();
        for (int k = 0; k < p.numParams(); ++k)
            params->setProperty (juce::Identifier (p.paramInfo (k).id), p.getParam (k));
        o->setProperty ("params", juce::var (params));
        if (std::string (p.id()) == "cab")
            if (const auto ir = irAtual(); ir.isNotEmpty()) o->setProperty ("ir", ir);   // nome na biblioteca de IRs
        lista.add (juce::var (o));
    }
    raiz->setProperty ("pedais", lista);
    return juce::var (raiz);
}

// Enquanto existe, o som da pedaleira fica em silêncio. Fora da thread de áudio; espera no máximo 80 ms
// e não espera nada se o áudio estiver parado.
struct AudioEngine::TrocaSuave
{
    explicit TrocaSuave (AudioEngine& e) : motor (e)
    {
        motor.trocaEmSilencio = false;
        ++motor.trocasPedidas;
        const auto ini = juce::Time::getMillisecondCounter();
        if (ini - motor.ultimoBlocoMs.load() > 200) return;
        while (! motor.trocaEmSilencio.load (std::memory_order_acquire) && juce::Time::getMillisecondCounter() - ini < 80)
            juce::Thread::sleep (1);
    }
    ~TrocaSuave() { --motor.trocasPedidas; }
    AudioEngine& motor;
};

void AudioEngine::carregarEstado (const juce::var& estado)
{
    if (! estado.isObject()) return;
    const TrocaSuave troca (*this);
    if (estado.hasProperty ("entradaDb")) ganhoEntradaDb = (float) estado["entradaDb"];
    if (estado.hasProperty ("saidaDb"))   volumeSaidaDb  = (float) estado["saidaDb"];

    if (auto* lista = estado["pedais"].getArray())
    {
        // Montados: o campo "montado" quando existe; o estado antigo (versão 1) listava todos os
        // pedais, então nele montamos só os ligados; presets de fábrica listam só os usados.
        const bool estadoAntigo = (int) estado.getProperty ("versao", 0) == 1;
        std::vector<int> montados;
        for (int i = 0; i < pedalBoard.size(); ++i) pedalBoard.pedal (i).ligado = false;
        for (auto& item : *lista)
        {
            const int idx = pedalBoard.indexOf (item["id"].toString().toStdString());
            if (idx < 0) continue;
            auto& p = pedalBoard.pedal (idx);
            for (int k = 0; k < p.numParams(); ++k) p.setParam (k, p.paramInfo (k).def); // padrão primeiro
            if (auto* params = item["params"].getDynamicObject())
                for (auto& prop : params->getProperties())
                {
                    const int k = p.findParam (prop.name.toString().toStdString());
                    if (k >= 0) p.setParam (k, (float) prop.value);
                }
            p.ligado = (bool) item["ligado"];
            if (std::string (p.id()) == "cab")
            {
                // o preset diz qual IR usar; sem IR (ou se ele foi apagado da biblioteca) volta ao modelo interno
                const auto ir = item["ir"].toString();
                if (ir.isEmpty() || ir != irAtual())
                    if (ir.isEmpty() || ! usarIR (ir)) usarModeloCaixa();
            }
            const bool m = item.hasProperty ("montado") ? (bool) item["montado"]
                                                        : (estadoAntigo ? (bool) item["ligado"] : true);
            if (m) montados.push_back (idx);
        }
        pedalBoard.setMontados (montados, true);
    }
}
} // namespace ped
