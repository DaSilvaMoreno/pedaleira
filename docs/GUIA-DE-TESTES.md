# Pedaleira: guia rápido e roteiro de testes

Versão de 19/12/2026, depois do trabalho da madrugada.

## Como usar

- **Case**: os pedais montados aparecem na case, ligados por cabos, na ordem do sinal (IN → OUT).
  - **Adicionar**: abre a gaveta com os pedais separados por categoria.
  - **Pisar no footswitch**: liga ou desliga o pedal.
  - **Arrastar um knob na vertical**: muda o valor e mostra um balão com o valor.
  - **Tocar numa mini chave**: troca o modo (ex.: Delay Digital/Analógico/Fita).
  - **Tocar no corpo do pedal**: abre o painel completo de ajustes.
  - **Arrastar pelo corpo do pedal**: muda a ordem na case.
  - **Segurar o pedal**: abre o menu (mover, remover; no Looper também gravar, parar, desfazer e apagar).
- **Barra de cima**:
  - **Presets**: menu em colunas (Guitarra / Baixo / Violão / Meus presets).
  - **Salvar**: salva o preset atual.
  - **Afinador**.
  - **MUDO**: o app abre mudo para evitar microfonia.
  - **REC**: grava o que sai da pedaleira num WAV.
  - **Config**.
  - **Níveis**: entrada e saída.
- **Nome do preset**: o app lembra o último preset e o estado de tudo, com salvamento automático a cada ~10 s.

## Pedais (45)

| Categoria | Pedais |
|---|---|
| Drive | Boost, Overdrive, Distorção, Metal, Fuzz, Fuzz Oitava, Lo-Fi |
| Modulação | Chorus, Flanger, Phaser, Uni-Vibe, Vibrato, Rotativo, Tremolo, Slicer, Ring Mod |
| Tempo | Delay (Digital/Analógico/Fita), Delay Reverso, Reverb (Sala/Hall/Placa), Reverb de Mola, Shimmer, Freeze |
| Dinâmica | Noise Gate, Compressor, Limiter, Swell, Volume |
| Filtro e EQ | Wah, Filtro Envelope, Equalizador gráfico, EQ Paramétrico |
| Pitch | Oitavador, Pitch Shifter, Harmonizador, Detune, Synth de Baixo |
| Amp | Amplificador, Caixa (com IR próprio), Preamp de Baixo, Simulador de Violão, Preamp de Violão |
| Controle | Expressão, Looper, Metrônomo, **Bateria (novo)** |

### Pedais especiais

- **Looper**: tem dois footswitches.
  - REC/PLAY: grava, toca e faz overdub.
  - STOP: para.
  - O anel em volta mostra a posição no loop.
  - O menu e o painel têm Desfazer camada e Apagar.
- **Metrônomo**: compasso 2/4, 3/4, 4/4 ou 6/8, com três sons. O LED pisca no tempo (vermelho no 1).
- **Bateria** (novo):
  - 11 ritmos: Rock, Pop, Funk, Balada, Shuffle, Metal, Disco, Reggae, Bossa nova, Samba e Baião.
  - Virada a cada 4 ou 8 compassos.
  - Knobs: BPM, Volume e Brilho.
  - O LED pisca no tempo.
- **TAP tempo**: aparece no painel de todo pedal que tem tempo ou BPM (Delay, Metrônomo, Bateria).
- **Rotativo**: o segundo footswitch alterna entre lento e rápido.
- **Expressão**: move um parâmetro de outro pedal. Também aceita CC de um controlador MIDI USB.

## Gravação (REC)

1. Toque em **REC**. O botão fica vermelho, pisca e mostra o tempo.
2. Toque de novo para parar. Aparece "Gravação pronta". Toque em **Salvar**, escolha a pasta (ex.: Downloads) e toque em SALVAR.
3. O arquivo é um WAV mono de 24 bits, com o som **depois** dos pedais e **antes** do MUDO e do volume de saída. Dá para gravar com o app mudo.
4. O limite é de 30 minutos.

## O que foi testado no celular (Xiaomi, paisagem)

- [x] Pedais com cara de pedal de verdade.
  - [x] Rótulos dos knobs abreviados quando não cabem.
  - [x] Nome do pedal sempre legível.
- [x] Girar knob arrastando no pedal: o valor muda e aparece o balão.
- [x] Mini chave: Delay Fita → Digital (o pedal troca de cor).
- [x] Arrastar para reordenar: o pedal segue o dedo na hora. A tela estava travando antes da otimização de desenho.
- [x] Menu de presets em colunas.
- [x] Carregar presets de Violão e de Baixo.
- [x] O nome do preset volta depois de fechar e reabrir o app.
- [x] Gaveta com abas e miniaturas.
- [x] Bateria adicionada pela gaveta: o LED pisca no tempo.
- [x] A gravação contém o ritmo (picos regulares a 96 BPM).
- [x] REC → Salvar → arquivo criado em Downloads. O arquivo de teste foi apagado depois.
- [x] Looper (feito antes): gravar, tocar, overdub, desfazer.
- [x] Metrônomo e TAP.
- [x] Afinador abre e fecha.
- [x] **Autoteste de estresse**: os 45 pedais × 7 combinações de parâmetros (padrão, mínimo, máximo e 4 sorteadas).
  - Resultado: **nenhum NaN ou travamento, e nenhuma realimentação que dispare**.
  - Picos altos só aparecem com tudo no máximo (ex.: EQ com todas as bandas em +15 dB).
  - A saída geral limita em ±1 para proteger os ouvidos.

## O que você precisa testar de manhã (o que eu não consigo testar daqui)

1. **Som de verdade** com a guitarra ou o baixo no iRig ou no M-VAVE. Tire o MUDO e use fone.
   - Ouça principalmente os pedais novos: Bateria, Shimmer, Uni-Vibe, Synth de Baixo, Simulador de Violão e Preamps.
2. **Bateria**: veja se os ritmos estão no lugar e se o volume está bom perto da guitarra.
   - Os padrões estão em `Source/dsp/Extras3.h`, na tabela `estilo()`, e são fáceis de ajustar.
3. **Latência** com a interface USB. O valor aparece no rodapé da case.
4. **Gravação longa** (alguns minutos), ouvindo o arquivo depois.
5. **Pedal de expressão por MIDI**, se tiver um controlador.
6. **Limite de 16 pedais** na case.
7. **iPhone**: o projeto ainda não foi compilado no Mac.

## Autoteste (para desenvolvimento)

```
adb shell run-as com.moreno.pedaleira touch Pedaleira/autoteste
# abra o app; o resultado sai no logcat:
adb logcat -d | findstr AUTOTESTE
```


## Caixas amplificadas (combos) — adicionado em 19/12

- **Pedal novo "Combo"** (aba Amp): amplificador, alto-falante e reverb numa caixa só. São 11 modelos, trocados tocando na chavinha:
  - Limpo 2x12, Brilhante 2x12, Blues 1x12, Britânico 2x12, Alto Ganho 2x12, Metal 2x12, Jazz 1x12, Mini 1x10;
  - Baixo 1x15, Baixo 2x10;
  - Violão.
  - Cada modelo tem visual próprio (tolex, painel, tela e número de falantes) e som próprio (timbre do amp + resposta da caixa).
- **Amplificador (cabeçote)**: agora tem 10 timbres, cada um com visual próprio. Os 4 originais (Limpo, Crunch, Alto ganho, Baixo) continuam com o mesmo som; os novos são Brilhante, Blues, Metal, Jazz, Baixo moderno e Violão.
- **Caixa**: agora tem 12 tipos, desenhados com os falantes certos. Os novos são 2x12 aberta, 1x10, 4x12 vintage, 2x12 fechada, Baixo 8x10, Baixo 2x10, Violão (faixa larga) e Direto (sem caixa).
- **Presets novos**: Combo Blues 1x12, Combo Limpo Brilhante e Combo Metal 2x12 (Guitarra), Combo Baixo 1x15 (Baixo) e Combo Violão (Violão).
- **Para testar**: ouvir cada modelo de combo com o instrumento certo e ajustar o Ganho e o Reverb.
## Cubo de baixo e amplificadores como caixa de som
- Gaveta > Amp > "Cubo de baixo": 8 modelos (Valvulado 1x15, Moderno 4x10, Moderno 2x10, Hi-fi 2x10, Rock 4x10, Drive 1x15, Ensaio 1x12, Stack 8x10). Toque no seletor de modelo e confira que o visual (cor e falantes) muda.
- Knob COMP: com o baixo, palhetadas fortes e fracas devem ficar com volume mais parecido conforme sobe.
- Amplificador, Combo, Cubo e Caixa aparecem como caixa de som (alça, cantoneiras, pés), sem chave de pisar: tocar na tela do falante liga/desliga.
- Presets de fábrica: "Cubo · Valvulado 1x15", "Cubo · Slap 4x10", "Cubo · Rock Drive" (perfil Baixo).
## Cubo de guitarra
- Gaveta > Amp > "Cubo de guitarra": 10 modelos (Limpo 2x12, Brilhante 2x12, Blues 1x12, Crunch 1x12, Britânico 2x12, Rock 4x12, Alto ganho 2x12, Metal 4x12, Jazz 1x12, Mini 1x10). Visual muda com o modelo.
- Knobs: ganho, graves, médios, agudos, reverb (mola), tremolo (5,5 Hz) e volume.
- Presets: "Cubo · Limpo com Tremolo", "Cubo · Crunch 1x12", "Cubo · Metal 4x12".

## Modo foco e presets em cartões
- Botão **Foco** (barra de cima): troca o case pela faixa de miniaturas + um pedal grande. O botão vira **Case** para voltar.
  - Faixa: toque escolhe o pedal; arrastar de lado rola; pedais desligados aparecem escurecidos; **+** no fim abre a gaveta de pedais.
  - ◀ ▶ passam para o pedal anterior/próximo. Pisar na chave liga/desliga; tocar no corpo abre os ajustes (em pé).
  - Deitado: os ajustes completos ficam sempre à vista ao lado do pedal grande.
- Tocar no nome do preset abre a **tela de presets**: abas Guitarra / Baixo / Violão / Meus presets, cartões com as miniaturas da cadeia.
  - O preset em uso tem borda laranja e "EM USO". Tocar num cartão aplica e fecha.
  - **Salvar atual** abre o diálogo de salvar; nos seus presets há **Atualizar** (grava por cima, pede confirmação) e **Apagar** (pede confirmação).
  - O botão voltar do Android fecha a tela.

## Faixa de fundo e "Como ligar"
- Botão **Faixa** (barra de cima) abre o tocador embaixo da tela. O botão **Salvar** saiu da barra: agora fica em Presets → "Salvar atual".
  - **Escolher música**: MP3, WAV, OGG ou FLAC (no iPhone também M4A). A música é copiada para dentro do app e volta sozinha ao reabrir.
  - ▶/❚❚ toca e pausa; o botão de setas em círculo liga/desliga **repetir**; tocar ou arrastar na barra laranja pula para o ponto; o controle ao lado do alto-falante é o volume só da faixa.
  - A faixa respeita o **MUDO** e o afinador (fica muda junto) e entra na gravação do **REC** (gravar você tocando por cima).
  - Arquivo que não é áudio: aparece "Formato não suportado" e a música anterior continua.
- **Config → Como ligar**: desenhos de 3 jeitos de ligar (interface USB, adaptador analógico, amplificador de bolso com USB) e dicas (fone com fio, MUDO e microfonia, buffer/latência, nível de entrada).

## Faixa lenta, trecho A–B, pedal MIDI, enviar/importar preset, teto de volume
- **Faixa de fundo**
  - Botão **100%** (velocidade): cada toque desce 10% (até 50%) e volta a 100%. O tom continua o mesmo.
  - Botão **A–B**: toque no começo do trecho (vira "Marcar B"), toque no fim → o trecho fica marcado na barra e repete. Toque de novo para desligar.
  - Em pé a barra tem 3 linhas (nome/tempo · posição · controles).
  - A música agora é lida inteira para a memória ao abrir (máx. 15 min); MP3 longo leva alguns segundos ("Abrindo...").
- **Pedal MIDI**: substituído pelo **Mapeamento MIDI** (veja a seção mais abaixo). Os botões de próximo/anterior aprendidos na versão anterior são convertidos sozinhos.
  - Troca só entre os presets do instrumento atual (fábrica + meus), dando a volta no fim. O nome aparece grande no meio da tela.
  - Program Change N escolhe o preset N da lista do instrumento (0 = primeiro).
  - Pedais que mandam CC 127 ao pisar e 0 ao soltar funcionam; pedal "liga/desliga" (alterna 127/0) troca a cada duas pisadas.
- **Enviar/Importar preset**: em Presets → Meus presets, "Enviar" salva o preset como .json (depois manda por WhatsApp/e-mail); "Importar preset" lê o arquivo e cria um novo (não apaga nenhum).
- **Teto de volume**: todo pedal passa por um limite suave em +6 dB; knobs no máximo não estouram mais (autoteste: 0 problemas).
- Rodapé: se o aparelho não informa a latência, aparece "latência ?" (antes podia mostrar número negativo).

## IRs de caixa (biblioteca) — adicionado em 19/12

- **Onde fica**: no painel do pedal **Caixa**, toque em **Escolher IR...** para abrir a tela "IRs de caixa".
- **Importar IRs**:
  - Aceita .wav, .aif, .aiff, .flac ou um **.zip** com vários arquivos (pacotes de IR baixados da internet).
  - Dá para escolher vários arquivos de uma vez: segure o primeiro e toque nos outros.
  - Os IRs ficam guardados no app. Arquivos inválidos são ignorados e o app avisa quantos foram.
  - Aceita IRs de 8 a 192 kHz, mono ou estéreo. Usa o canal esquerdo e até 1 segundo.
- **Usar**: toque num IR da lista. A linha em uso fica marcada como "EM USO".
  - **Modelo interno (sem IR)** volta para a caixa simulada do app.
- **Apagar**: remove o IR da biblioteca, com confirmação. Se estava em uso, a Caixa volta para o modelo interno.
- **Presets**: o IR escolhido é salvo no preset e no estado do app. Ao abrir o app, ele volta sozinho.
- **Corte grave / Corte agudo**: knobs novos na Caixa (20–400 Hz e 2–20 kHz) para limpar o grave embolado ou o chiado do IR.
- **Para testar no celular**:
  - Baixe um pacote de IR grátis (.zip) no celular, importe e compare alguns com o modelo interno tocando.
  - Confira que trocar de IR não dá estalo forte e que o volume fica parecido entre IRs (o app normaliza).
- **Autoteste**: agora também confere a convolução, com um IR de "eco" de 250 ms carregado antes e depois do áudio começar.

## Repertório e Mapeamento MIDI — adicionado em 19/12

- **Repertório** (Presets → aba **Repertório**)
  - "Adicionar preset": escolha o grupo (Guitarra, Baixo, Violão, Meus presets) e depois o preset. Pode repetir o mesmo preset.
  - ▲ ▼ mudam a ordem; "Tirar" remove da lista; tocar na linha carrega o preset. O que está tocando fica com borda laranja.
  - Com repertório montado, **próximo/anterior do pedal MIDI passam só por ele**, na ordem, e o aviso mostra "2/5 Nome".
  - Program Change 0 = primeiro do repertório. Sem repertório, vale a lista do instrumento atual (como antes).
  - Preset apagado continua na lista em cinza ("será pulado").
- **Mapeamento MIDI** (Config → "Mapeamento MIDI...", ou o botão **MIDI** no painel de cada pedal, ou "Pedal MIDI..." no Repertório)
  - "Adicionar" → escolha o que controlar → pise no botão ou mexa no knob do controlador. O botão aparece na lista (ex.: "CC 20", "Nota 60").
  - Dá para mapear: próximo/anterior preset, ir direto para o preset nº, MUDO, afinador, volume de entrada e de saída,
    faixa de fundo (tocar/pausar e volume), **liga/desliga de qualquer pedal**, **qualquer knob ou seletor** e os comandos do Looper.
  - Liga/desliga tem dois modos: **Alternar** (cada pisada muda) e **Seguir** (pedal apertado = ligado; para chaves que mandam 127/0).
  - Knob mapeado num botão (nota) alterna entre mínimo e máximo; num knob/pedal de expressão, acompanha o movimento.
  - Um botão pode comandar várias coisas (ex.: desligar o Drive e ligar o Delay). Tocar numa linha reaprende o botão; "Apagar" remove.
  - Cada ação mostra um aviso rápido na tela ("Delay: LIGADO", "Volume de saída: −6,0 dB").
  - **Bluetooth...**: pareia controladores MIDI sem fio (pede a permissão de Bluetooth). Pelo cabo USB (OTG) funciona direto.
  - Tudo fica salvo em `midi-mapa.json` e volta ao abrir o app.
- **Testado no emulador** (MIDI simulado): aprender CC; próximo preset pelo repertório (1/3, 2/3, 3/3); Program Change;
  liga/desliga do Compressor; knob Ganho do Overdrive seguindo o CC (0–100%); volume de saída; MUDO por nota; telas deitado e em pé.
- **Para testar no celular**: ligar uma pedaleira/controlador MIDI de verdade (USB com OTG ou Bluetooth) e conferir
  se aparece em "Conectado:" na tela de Mapeamento, se aprende os botões e se o pedal de expressão move o knob sem saltos.

## Manual com passo a passo na tela — adicionado em 19/12

- [ ] Botão **?** no topo (ao lado de Config), em pé e deitado: abre o Manual com 10 capítulos.
- [ ] Toque em **Ver na tela** num capítulo: a tela escurece, a parte explicada fica acesa com borda laranja piscando e um balão explica.
- [ ] **Próximo / Voltar / Sair** funcionam; no último passo aparece **Concluir**.
- [ ] Capítulo "Pedais": o LED do pedal de exemplo liga e desliga sozinho; nos ajustes, o primeiro knob gira sozinho e o valor muda; a gaveta abre.
- [ ] Capítulo "Presets": abre a tela de presets e troca as abas sozinho (Guitarra → Meus presets → Repertório).
- [ ] Capítulo "Looper e bateria": se não estiverem na case, o manual coloca os dois só para mostrar (a Bateria entra desligada, sem som).
- [ ] Ao sair (Sair, Concluir ou voltar do Android): a pedaleira volta exatamente como estava (pedais, knobs, ordem, preset), telas fechadas, MUDO como estava.
- [ ] O manual nunca tira o MUDO e nunca aperta REC.