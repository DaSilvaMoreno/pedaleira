# Layout da Pedaleira — decisões visuais

Tudo é desenhado em código (`juce::Graphics` + `PedalLookAndFeel`), vetorial, sem imagens nem marcas.

## Arquivos (`Source/ui/`)
| Arquivo | Conteúdo |
|---|---|
| `PedalLookAndFeel.h/.cpp` | Paleta, cor/nome por categoria, `formatarValor` (vírgula decimal + unidade), knob, fader, botões, combos, menus, acidentes ♯/♭ vetoriais |
| `PedalTile.h/.cpp` | `PedalTile` (mini pedal) e `CadeiaPedais` (régua com rolagem, cabo, mapa e reordenação) |
| `PedalPanel.h/.cpp` | `PainelPedal` (tela de parâmetros), `Seletor` (segmentado), `ControleParam` (knob/fader) |
| `TunerView.h/.cpp` | Afinador em tela cheia |
| `MainComponent.h/.cpp` | Barra superior, níveis, status, layout retrato/paisagem, painel de Config em tela cheia |

## Paleta
- Fundo `#111318`, barras `#1B1E25`, botões `#252932`, bordas `#3A3F4B`
- Texto `#EEF0F4`, texto secundário `#9BA2B0`
- Acento (seleção) âmbar `#FFB347`; perigo/mudo `#E5483E`; ok/afinado `#4CD07D`; alerta `#F2C94C`
- Categorias (tons próprios): Dinâmica azul `#3D7FD6` · Drive laranja `#E07A2E` · Equalização grafite `#8F96A3` · Modulação roxo `#8A5AD6` · Tempo verde-azulado `#23A58C` · Amp tijolo `#C04A34` · Pitch mostarda `#D6B23A`
- Pedal desligado = mesma cor dessaturada e escurecida; LED apagado.

## Tamanhos
- Todo alvo de toque ≥ 44 pt: botões da barra 48, seletores 46, itens de menu 52, chave do painel 44.
- Mini pedal: altura = altura da régua, largura 0,70 × altura (76–124 pt).
- Knobs: diâmetro até 130 pt; a grade escolhe o nº de colunas que deixa o knob maior.
- Texto: nome do pedal 22–26, valores 17 negrito, rótulos 13–15, afinador: nota ~40% da área.
- Margens = `safeAreaInsets` (todos os lados) + 10/6 pt.

## Telas
**Principal (retrato)**: linha 1 = preset + Salvar; linha 2 = Afinador | MUDO | Config; linha 3 = Entrada/Saída (o trilho do slider é também medidor de nível segmentado verde/amarelo/vermelho); status com bolinha colorida pela latência (<12 ms verde, <20 amarelo, senão vermelho); régua de pedais (~32% da altura); painel do pedal selecionado no resto.
**Paisagem**: tudo da barra numa linha; níveis + status na segunda; régua ~42%; painel com seletores numa coluna à esquerda e knobs à direita.

**Mini pedal**: gabinete com gradiente e parafusos, LED (com brilho quando ligado), 2 mini knobs que mostram a posição real dos 2 primeiros parâmetros, nome, chave de pisar metálica.
- Toque no corpo = seleciona (contorno âmbar + setinha).
- Toque na chave ou toque longo (550 ms) = liga/desliga.
- Arrastar para os lados = reordena (os outros pedais abrem espaço com animação; rolagem automática nas bordas; uma única chamada a `PedalBoard::setOrder` ao soltar).
- A rolagem da régua é pelo **mapa da cadeia** (faixa colorida embaixo): arrastar rola, tocar seleciona aquele pedal. Arrastar na régua não rola, para não conflitar com reordenar.

**Painel do pedal**: gabinete grande na cor da categoria, LED, nome e categoria, chave LIGADO/DESLIGADO; frente escura com seletores segmentados (modelos/modos) e knobs. EQ usa faders verticais com linha de 0 dB. Caixa: "Carregar IR..." e "Usar modelo" + nome do IR em uso.
Knob: arrasto vertical, duplo toque volta ao padrão, valor com unidade em vírgula ("3,5 dB", "380 ms", "4,0:1"); arco parte do zero em parâmetros bipolares. Caixa de valor só leitura (não abre teclado).

**Afinador** (tela cheia, saída muda): nota grande em português (Dó, Ré, Mi…), ♯/♭ desenhados em vetor, oitava pequena; mostrador semicircular ±50 cents com faixa verde ±3 e amarela ±15; dica "Abaixo: aperte a corda / Acima: afrouxe a corda / Afinado!"; cents e Hz; referência Lá 430–450 Hz.

**Config** (tela cheia): canal do instrumento (Entrada 1/2) e seletor de dispositivo/buffer da JUCE.

## Desempenho
Um único timer de 20 Hz: medidores (atômicos `picoEntrada/picoSaida`), status, LEDs/mini knobs (só repinta se mudou) e afinador. A UI só lê/escreve atômicos; nada trava o áudio.
