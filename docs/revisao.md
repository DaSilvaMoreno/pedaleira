# Revisão de código — Pedaleira (JUCE 9.0.7)

Revisor: agente `pedal-revisor`. Escopo: `Source/dsp/*.h`, `Source/engine/*`, `Source/ui/MainComponent.*`, `Source/Main.cpp`.
Nenhum código foi alterado.

**Build:** não compilei. A máquina não tem compilador C++ (cl/clang/g++) nem Android NDK, e o projeto não tem
CMake para o host. Os erros de API abaixo vêm da leitura dos headers em `_sdk/JUCE/modules`.

---

## CRÍTICO

### C1. Uso de memória liberada ao carregar IR (o áudio pode travar ou corromper memória)
- `Source/dsp/AmpCab.h:148-155` (`Cabinet::carregarIR`) + `Source/ui/MainComponent.cpp:410-415` (`escolherIR`)
- O comentário diz "a JUCE copia antes de retornar", mas isso está errado. Em `juce_Convolution.cpp:875-886`,
  `loadImpulseResponse(const void*, size_t, ...)` só guarda o **ponteiro cru** num lambda (`callLater`).
  A leitura (`MemoryInputStream(sourceData, size, false)`, linha 833) acontece depois, na thread de fundo da Convolution.
  O header também avisa: *"Be sure that the original data remains constant throughout the lifetime of the Convolution object"*
  (`juce_Convolution.h:211-215`).
- Em `escolherIR`, `juce::MemoryBlock dados` é local ao lambda e é destruído logo após `carregarIR` retornar. A thread de
  fundo então lê memória já liberada, o que dá crash aleatório ou IR com lixo.
- **Correção:** decodifique o WAV na thread de mensagens com `AudioFormatManager` (`registerBasicFormats()`,
  `createReaderFor(std::make_unique<MemoryInputStream>(dados, true))`), leia para um `AudioBuffer<float>` mono e chame
  `conv.loadImpulseResponse(std::move(buffer), reader->sampleRate, Stereo::no, Trim::yes, Normalise::yes)`.
  Essa sobrecarga assume a posse do buffer. Outra opção é guardar o `MemoryBlock` num membro do `Cabinet` que viva tanto
  quanto a `Convolution`, mas aí não dá para substituí-lo enquanto um carregamento está pendente.

---

## MÉDIO

### M1. Literais não-ASCII passados direto para `juce::String` (assert em debug, texto quebrado em release)
- `Source/ui/MainComponent.h:39`: `saidaLbl { {}, "Saída" }`
- `Source/ui/MainComponent.cpp:110`: `" cents  ·  "`
- `Source/ui/MainComponent.cpp:361-362`: `" kHz  ·  buffer "`, `"  ·  latência ~"`
- `String(const char*)` trata o texto como ASCII e dispara `jassert` com bytes > 127 (`juce_String.cpp:294-312`).
  Em release aparece "SaÃ­da" / "Â·". O `statusLbl` é atualizado a 20 Hz, então em debug o assert dispara 20 vezes por segundo.
- **Correção:** use o helper `utf8(...)` (`CharPointer_UTF8`) que já existe, ou `juce::String::fromUTF8`. Ex.:
  `saidaLbl { {}, juce::String::fromUTF8 ("Saída") }`.

### M2. `carregarEstado` com o áudio rodando aplica estados intermediários
- `Source/engine/AudioEngine.cpp:149-165`
- A função desliga **todos** os pedais, depois grava cada parâmetro com o valor padrão e em seguida o valor do preset, e só no
  fim chama `setOrder`. A thread de áudio pode processar um bloco no meio disso:
  - um bloco com tudo desligado, seguido de `reset()` em `PedalBoard::process` (linha 89) quando o pedal religa. Isso corta as
    caudas de delay/reverb e gera estalo;
  - parâmetros "pulando" do padrão para o valor final (por exemplo, o ganho do amp vai de 50 para 70);
  - ordem antiga com parâmetros novos.
- **Correção (simples):** antes de aplicar, levar `outGain` a 0 com um flag `trocandoPreset`, esperar cerca de 30 ms com um
  `Timer`, aplicar e soltar o mudo. **Correção (melhor):** montar um "estado pendente" (parâmetros, ligado, ordem) num
  objeto pré-alocado e publicar com um atômico. O áudio aplica tudo no início do próximo bloco.

### M3. Corrida de dados em `Convolution::getLatency()` chamada pela UI
- `Source/dsp/AmpCab.h:144`, chamada por `AudioEngine::latenciaTotalMs` (`AudioEngine.cpp:111-112`) pelo timer da UI.
- `Convolution::Impl::getLatency()` lê `currentEngine` (`juce_Convolution.cpp:1080`), um `unique_ptr` que a thread de áudio troca
  quando um IR novo fica pronto. Ler isso na UI é corrida de dados e pode resultar em uso após liberação.
- **Correção:** com o construtor padrão (latência 0, uniforme), `getLatency()` sempre devolve 0. Retorne 0, ou guarde a latência
  num `std::atomic<int>` em `prepare()`.

### M4. Corridas em `prepare()` contra a UI (Tuner e Convolution)
- `Source/dsp/Tuner.h:15-24`: `prepare()` refaz `fifoBuf`, `analysis` e `yin` com `assign`, chama `fifo.reset()` e muda
  `sr`/`decim`. Ela roda em `audioDeviceAboutToStart`, enquanto `analisar()` roda no timer da UI. Quando o reinício do
  dispositivo não acontece na thread de mensagens (reconexão USB/Oboe, conforme o backend), há realocação de vetor durante a
  leitura, com risco de crash.
  **Correção:** aloque os três vetores no construtor (os tamanhos são constantes: `kFifo`, `kWindow`) e publique `sr`/`decim`
  por atômicos. O `fifo.reset()` deve ser pedido por flag e executado pelo leitor.
- `Source/dsp/AmpCab.h:139`: `conv.prepare` (thread do dispositivo) e `conv.loadImpulseResponse` (UI) mexem no mesmo
  `pendingCommand` interno (`juce_Convolution.cpp:921-929`) sem trava. A chance é baixa: só acontece se o usuário carregar um IR
  exatamente quando o dispositivo reinicia.

### M5. Colisão na chave de cache do tone stack do Amp
- `Source/dsp/AmpCab.h:101`: `key = model*1000 + bass*100 + mid*10 + treble + presence*0.1`
- Os knobs são contínuos, então combinações diferentes dão a mesma chave. Ex.: (mid=5.05, treble=5.0) e (mid=5.0, treble=5.5)
  dão 556. Nesse caso o EQ **não é recalculado** e o knob parece "não responder".
- **Correção:** guarde os 5 valores num `std::array<float,5>` e compare elemento a elemento.

### M6. Dry/wet do Drive fora de fase quando `mix < 100`
- `Source/dsp/Drive.h:47` e `:74`
- O sinal molhado passa por `preHp` (HP de 2ª ordem a 60–180 Hz), pelo oversampler (IIR de 6ª ordem nas duas direções, cerca de
  2 amostras mais a fase), por `tone` e por `postLp`. O seco é misturado sem compensação, o que causa cancelamento/comb na
  mistura. O preset "Baixo · Drive" usa `mix 50`, então o problema aparece de cara no baixo.
- **Correção:** atrase o seco por `os.latencySamples()` (linha de atraso curta). Para baixo, o ideal é a topologia clássica de
  blend: seco passa-baixa (~150 Hz) mais molhado passa-alta na mesma frequência (crossover Linkwitz-Riley, que soma em fase).

### M7. Oversampler 4x com filtros fracos (o aliasing continua audível com muito ganho)
- `Source/dsp/Oversampler.h:15-17`: Butterworth de 6ª ordem com fc = 0,45·fs.
- O que dobra para a faixa audível abaixo de 15 kHz vem de acima de cerca de 33 kHz (a 48 k). A ~33 kHz o filtro atenua só
  ~22 dB, a 40 kHz ~32 dB. Com Fuzz (+66 dB) ou com Distorção seguida do Amp "Alto ganho" (dois oversamplers em série) o
  aliasing fica audível em notas agudas e bends.
- As fórmulas estão certas: os Qs 0,5176 / 0,7071 / 1,9319 são exatamente os de um Butterworth de 6ª ordem, e o zero-stuffing
  com ganho 4 está correto.
- **Correção:** use `juce::dsp::Oversampling<float>` (2 estágios, `filterHalfBandPolyphaseIIR`, sem alocar no `process`) ou baixe
  o corte para ~0,3·fs (a caixa corta em 5–9 kHz de qualquer jeito) e suba a ordem (8ª/10ª).
- Também: `Amp::process` (`AmpCab.h:66`) não tem a proteção `if (n > maxBlockSize)` que o `Drive` tem. Hoje quem protege é o
  chunking do `AudioEngine`, mas um bloco maior estoura `buffer`.

### M8. `reset()` na thread de áudio e liga/desliga sem rampa
- `Source/engine/PedalBoard.h:89-91`
- `Delay::reset()` (`TimeFx.h:36`) zera a linha inteira: 131.072 floats a 48 kHz, 262.144 a 96 kHz (~1 MB). Isso é um pico de
  CPU no callback.
- Ligar ou desligar o pedal é instantâneo, então dá estalo, e desligar delay/reverb corta a cauda na hora.
- **Correção:** crossfade de bypass por pedal (5–10 ms, com `Smoothed`). Opcionalmente, "spillover": manter o delay/reverb
  processando com entrada zerada até a cauda morrer. Para o reset, limpar só a janela usada (tempo atual mais a modulação) ou
  fazer o reset de forma preguiçosa, espalhado em vários blocos.

### M9. Inicialização do áudio ignora erros e pode escolher um buffer pequeno demais
- `Source/engine/AudioEngine.cpp:17-28, 33`
- Os retornos de `initialise()` e `setAudioDeviceSetup()` (que são `String` de erro) são ignorados. Se o usuário negar a
  permissão, nada aparece na tela.
- O código escolhe o menor buffer ≥ 64. No Android/Oboe, abaixo do *burst* nativo vários aparelhos dão xruns (estalos).
- **Correção:** use `dev->getDefaultBufferSize()` (que no Oboe é o burst) ou um múltiplo dele, e mostre o erro ou a falta de
  permissão no `statusLbl`.

---

## SUGESTÕES

- **Biquads recalculados por bloco** (`Drive.h:51`, `Modulation.h:28`, `TimeFx.h:96`, `Pitch.h:67`) e quando o valor muda
  (`Filters.h:45-51`, `AmpCab.h:99-111`, `AmpCab.h:183-203`): são **seguros para tempo real** (só `sin/cos/pow`, sem alocação).
  Mas os coeficientes mudam de uma vez, o que dá zipper ao girar o knob. Suavize a frequência/ganho com `Smoothed` e recalcule
  a cada 16–32 amostras.
- `Filters.h:57`: a banda com ganho exatamente 0 é pulada, e ao voltar o filtro entra com estado velho (clique pequeno). Melhor
  processar sempre (o custo é pequeno) ou resetar a banda ao reativar.
- `Pitch.h:30`: o crossfade seno/cosseno é de potência constante, mas as duas leituras são do mesmo sinal (correlacionadas).
  Isso dá ondulação de até +3 dB na taxa dos grãos. Use janela Hann (`sin²` e `cos²`, cuja soma é 1).
- `Pitch.h:62`: `Octaver::latencySamples` informa só `sub1` (20 ms), mas `sub2` usa janela de 50 ms (25 ms). Para baixo, considere
  um oitavador estilo analógico (divisor flip-flop sobre o sinal filtrado) para sub-oitava, com latência quase zero.
- `Dynamics.h:73-80`: o compressor faz `log10` + `pow` por amostra e detecta sobre |x| instantâneo em dB. Com release curto isso
  causa ondulação (distorção) em notas graves de baixo. Use um detector de pico/RMS no domínio linear e converta para dB só
  depois. Isso também é mais barato.
- `Drive.h:99`: `pow` duas vezes por amostra a 4x (192 kHz) na Distorção é caro em celular. Uma alternativa é
  `x / sqrt(1 + x²)` ou um tanh por tabela/aproximação.
- `Tuner.h:27-38`: `prepareToWrite(1, ...)` por amostra. Agrupe por bloco (escreva n/decim amostras de uma vez).
- `Tuner.h:70-76`: YIN O(N·τ), cerca de 1,75 M multiplicações por chamada, rodando a 20 Hz (o comentário diz 15) na thread da UI.
  Funciona, mas pode ir para uma thread de fundo ou usar autocorrelação por FFT.
- `AudioEngine.cpp:99-100`: o padrão ler-max-gravar disputa com o `exchange(0)` da UI e pode perder um pico. É benigno; se
  quiser, use `compare_exchange`.
- `MainComponent.cpp:359`: `repaint(0, 0, w, 140)` pode não cobrir os medidores quando o inset de topo (notch) é grande: o medidor
  fica em y ≈ 135–145. Faça repaint dos retângulos exatos dos medidores.
- `MainComponent.cpp:301-302`: só os insets de topo e base são aplicados. Em paisagem (`androidScreenOrientation="unspecified"`),
  os insets laterais do notch são ignorados.
- `PedalBoard.h:20, 41`: são 16 pedais, exatamente o limite de 16×4 bits. Um 17º quebra a ordem em release (`jassert` só vale em
  debug). Use `static_assert` ou outro empacotamento.
- `PedalBoard.h:67-75` / `MainComponent.cpp:233`: o `setOrder` é atômico e correto (sem rasgo), mas a troca é abrupta e dá estalo.
  Faça uma rampa de saída/entrada.
- `AmpCab.h:156`: `usarModelo()` nunca é chamado pela UI. Depois de carregar um IR, não há como voltar aos modelos de caixa.
  A troca de `usandoIR` também é abrupta e a convolução volta com cauda velha. Faça crossfade e `conv.reset()` na troca.
- `MainComponent.cpp:415`: num `content://` do Android, `url.getFileName()` devolve o id codificado ("document%3A123"). Use
  `juce::AndroidDocument::fromDocument(url).getInfo().getName()`.
- `Main.cpp:16-19`: não há `resumed()`. Com `iosBackgroundAudio="1"` e no Android, o áudio continua com o app em segundo plano
  (bateria, indicador de microfone). Em interrupções do iOS (ligação, Siri), confira se o dispositivo volta. Decida se o app
  para ao suspender e reabre ao voltar.
- `AudioEngine.h:52`: `clickGuard` não é usado.

---

## Verificado e OK

- **API JUCE 9.0.7**:
  - `Displays::getPrimaryDisplay()` devolve `const Display*` (`juce_Displays.h:244`) e `Display::safeAreaInsets` é `BorderSize<int>` (`:110`).
  - `FontOptions(float, int)` não é explícito (`juce_FontOptions.h:65`) e `Font(FontOptions)` também não (`juce_Font.h:65`), então `g.setFont(FontOptions…)` e `Label::setFont(FontOptions…)` compilam.
  - `AlertWindow` + `ModalCallbackFunction` com `deleteWhenDismissed=true` é seguro: o callback roda antes de deletar.
  - Existem `FileChooser::getURLResult()` (`juce_FileChooser.h:270`), `URL::InputStreamOptions(ParameterHandling)` e `InputStream::readIntoMemoryBlock`.
  - A assinatura de `Convolution::loadImpulseResponse(const void*, size_t, Stereo, Trim, size_t, Normalise)` bate (`juce_Convolution.h:225`). O problema é só a vida útil dos dados (C1).
  - `AudioBlock<float>(float* const*, size_t, size_t)` aceita `float* chans[]`.
  - `AudioDeviceSelectorComponent` com 9 argumentos e `Viewport::ScrollOnDragMode::all` estão OK.
- **Tempo real**:
  - `juce::Reverb::setParameters` por bloco não aloca: só faz `SmoothedValue::setTargetValue` (`juce_Reverb.h:81-94`). `setSampleRate` (que aloca) está corretamente em `prepare`.
  - `juce::dsp::Convolution::process` é seguro para tempo real (troca de engine por fila sem trava e crossfade interno) e `reset()` é `noexcept`.
  - O callback não aloca. `mono` e os buffers dos efeitos são pré-alocados em `audioDeviceAboutToStart` com folga de 4x e o processamento é dividido em pedaços (chunking). `ScopedNoDenormals` está presente, há proteção contra NaN/inf e clamp de ±1 na saída.
- **DSP**:
  - As fórmulas RBJ (LP, HP, peak, low shelf, high shelf) estão corretas.
  - Os Qs do Butterworth de 6ª ordem estão corretos.
  - A interpolação Hermite de 4 pontos da `DelayLine` está correta. A leitura antes do `push` com `dt ≥ 2` é segura; o índice `i+2 == w` só acontece com fração 0, quando o peso é zero.
  - A matemática do `GrainShifter` está certa: a taxa de leitura é exatamente `ratio`, e a troca de grão acontece com ganho 0.
  - O YIN está correto: CMNDF, limiar 0,15, busca do mínimo local e interpolação parabólica. O alcance de 28 a 1200 Hz cobre o Si grave do baixo de 5 cordas.
  - O joelho suave do compressor está na forma correta.
  - O delay, o allpass do phaser e o flanger com realimentação de ±95% são estáveis.
- **Projeto**: permissão de microfone no Android e iOS, `JUCE_USE_ANDROID_OBOE=1`, C++20 e áudio em segundo plano no iOS estão configurados no `.jucer`.


## Revisão 3 — madrugada de 19/12 (gravador, bateria, cache de desenho)

Revisor: agente pedal-revisor. Nada crítico.

**Corrigido**

- Gravação em arquivo único por sessão. O REC fica bloqueado até a gravação ser salva ou descartada.
- A cópia para a pasta escolhida roda numa thread de fundo e é conferida pelo tamanho. O temporário só é apagado se a cópia deu certo; se falhar, aparece um aviso.
- O REC é recusado antes de o áudio abrir. Se a taxa de amostragem mudar no meio, a gravação para e o usuário é avisado.
- A gravação passa a usar o volume de saída (sem o mudo).
- A fila do disco tem 4 s, o cabeçalho é atualizado a cada 2 s e os blocos perdidos são contados.
- A imagem dos cabos é refeita junto com o fundo da case. A case não é mais repintada inteira a cada LED.
- Bateria:
  - fase do bumbo e da caixa zerada a cada batida;
  - passa-alta do chimbal e queda do tom calculados pela taxa de amostragem;
  - aro em seno (sem aliasing).
- Rótulo "CORTE GRAVE" corrigido.
- O nome do preset é esquecido quando o preset é apagado.
- O autoteste só entra no build de debug.

**Pendente (menor)**

- `chaveCabos` e `rotuloKnob` alocam a cada desenho.
- O Limiter agora aplica o volume antes do teto. Presets antigos com volume acima de 0 dB soam diferentes.