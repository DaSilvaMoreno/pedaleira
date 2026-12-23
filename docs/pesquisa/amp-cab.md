# Simulador de amplificador (pré + tone stack + potência) e caixa por IR

Convenções: `fs = 48 kHz`, float (coeficientes de tone stack em double), mono. CPU relativa a um núcleo grande de celular médio (~1 GFLOP/s; 1 MFLOP/s ≈ 0,1 %; com NEON/vDSP o throughput real de FFT é bem maior).

## 1. Como um amplificador valvulado é estruturado (e o que modelar)

Cadeia típica de amp de guitarra:
1. **Pré-amplificador**: 1 a 4 estágios de triodo (12AX7), cada um com ganho ~30–35 dB, capacitor de acoplamento (passa-altas 20–150 Hz), capacitor de catodo (shelf de graves/"bright"), e saturação **assimétrica** (o triodo satura suave de um lado — corrente de grade — e corta mais duro do outro). Amps "high gain" encadeiam mais estágios, com filtros entre eles que apertam os graves antes da saturação.
2. **Tone stack** passivo (Graves/Médios/Agudos) — o circuito mais copiado da história do amp é o tone stack de 3 knobs do amp de baixo/guitarra americano de 1959, que aparece com outros valores em amps britânicos. Os controles **interagem** (não são ortogonais), e mesmo "tudo no 10" produz um vale de médios em ~400–800 Hz. É isso que dá o caráter de cada "escola" de amp.
3. **Amplificador de potência** push-pull: saturação mais **simétrica** (harmônicos ímpares), compressão e "sag" (queda da fonte com nota forte), realimentação negativa com controle de **Presença** (shelf de agudos) e **Ressonância/Profundidade** (shelf de graves).
4. **Caixa (falante + gabinete + microfone)**: é o filtro que mais define o som — corta acima de ~5–6 kHz (guitarra), tem ressonância de graves (~80–120 Hz) e picos/vales de médios-agudos. Modelada por **resposta ao impulso (IR)** via convolução.

Amp de baixo: pré com menos ganho, tone stack com graves mais baixos (ou EQ ativo), potência limpa com compressão leve; caixa de baixo com resposta até ~4–5 kHz (sem tweeter) ou com tweeter (até ~10 kHz).

## 2. Modelagem por blocos (whitebox simplificado / "gray box")

### 2.1 Estágio de triodo (pré)
```
x ─► PA acoplamento (fc 20–150 Hz) ─► shelf catodo (+0…+6 dB abaixo de fk) ─► ×G ─► waveshaper assimétrico ─► PB "Miller" (8–15 kHz) ─► PA DC 10 Hz ─►
```
Waveshaper assimétrico típico de triodo (barato e com boa resposta):
```
f(x) = x ≥ 0 ?  tanh(x)                       (lado da corrente de grade: suave)
             :  −(1 − exp(k·x))/k ·  limite     com k ≈ 1,5–3 (corte mais duro)
```
ou a forma contínua `f(x) = tanh(x + b) − tanh(b)` (b = 0,2–0,5). Ponto de atenção: o **bias se desloca** com sinal forte (o capacitor de catodo/acoplamento carrega) → "blocking distortion"; modelar opcionalmente com um detector de envelope que soma `−β·env` à entrada do waveshaper (dá o "sag/compressão" do pré).
Modelos físicos completos (Koren, equações nodais, WDF) são mais fiéis mas caros; para MVP, o gray box acima é o padrão da indústria em apps móveis.

### 2.2 Tone stack clássico de 3 knobs (Yeh & Smith, DAFx-06)
Componentes: R1 = pot de agudos, R2 = pot de graves, R3 = pot de médios, R4 = resistor fixo, C1–C3 capacitores. Posições `t, m, l ∈ [0,1]` (o pot de graves é logarítmico: usar `l = exp(3,4·(knob − 1))` com knob ∈ [0,1] (≈ 0,033 … 1) ou tabela log-audio; agudos/médios lineares).

Função de transferência analógica de 3ª ordem:
```
H(s) = (b1 s + b2 s² + b3 s³) / (a0 + a1 s + a2 s² + a3 s³)

b1 = t·C1R1 + m·C3R3 + l·(C1R2 + C2R2) + (C1R3 + C2R3)
b2 = t·(C1C2R1R4 + C1C3R1R4) − m²·(C1C3R3² + C2C3R3²) + m·(C1C3R1R3 + C1C3R3² + C2C3R3²)
     + l·(C1C2R1R2 + C1C2R2R4 + C1C3R2R4) + l·m·(C1C3R2R3 + C2C3R2R3)
     + (C1C2R1R3 + C1C2R3R4 + C1C3R3R4)
b3 = l·m·(C1C2C3R1R2R3 + C1C2C3R2R3R4) − m²·(C1C2C3R1R3² + C1C2C3R3²R4)
     + m·(C1C2C3R1R3² + C1C2C3R3²R4) + t·C1C2C3R1R3R4 − t·m·C1C2C3R1R3R4 + t·l·C1C2C3R1R2R4
a0 = 1
a1 = (C1R1 + C1R3 + C2R3 + C2R4 + C3R4) + m·C3R3 + l·(C1R2 + C2R2)
a2 = m·(C1C3R1R3 − C2C3R3R4 + C1C3R3² + C2C3R3²) + l·m·(C1C3R2R3 + C2C3R2R3)
     − m²·(C1C3R3² + C2C3R3²) + l·(C1C2R2R4 + C1C2R1R2 + C1C3R2R4 + C2C3R2R4)
     + (C1C2R1R4 + C1C3R1R4 + C1C2R3R4 + C1C2R1R3 + C1C3R3R4 + C2C3R3R4)
a3 = l·m·(C1C2C3R1R2R3 + C1C2C3R2R3R4) − m²·(C1C2C3R1R3² + C1C2C3R3²R4)
     + m·(C1C2C3R3²R4 + C1C2C3R1R3² − C1C2C3R1R3R4) + l·C1C2C3R1R2R4 + C1C2C3R1R3R4
```
(Conferido parcialmente: `b1` e `a1` coincidem com a implementação de referência da biblioteca Faust `tonestacks.lib`; conferir as demais linhas contra o artigo original antes de implementar — um teste simples é comparar a resposta com uma simulação SPICE/LTspice do circuito.)

Discretização por transformação bilinear (c = 2·fs; opcionalmente pré-distorcer em ~1 kHz):
```
B0 = −b1c − b2c² − b3c³        A0 = −a0 − a1c − a2c² − a3c³
B1 = −b1c + b2c² + 3b3c³       A1 = −3a0 − a1c + a2c² + 3a3c³
B2 =  b1c + b2c² − 3b3c³       A2 = −3a0 + a1c + a2c² − 3a3c³
B3 =  b1c − b2c² + b3c³        A3 = −a0 + a1c − a2c² + a3c³
y[n] = (B0x[n] + B1x[n−1] + B2x[n−2] + B3x[n−3] − A1y[n−1] − A2y[n−2] − A3y[n−3]) / A0
```
**Precisão**: os polos ficam muito perto de z = 1; em float a forma direta de 3ª ordem pode ficar instável/ruidosa. Calcular coeficientes em **double** e filtrar em double (custo irrelevante: 7 MACs), ou fatorar em biquad + 1ª ordem, ou usar integradores trapezoidais em forma de estado (é o que a biblioteca Faust faz por esse motivo).

Valores de componentes publicados (domínio público, circuito; nomes de modelos só como referência histórica):

| "Escola" (nome no app) | Referência histórica | R1 | R2 | R3 | R4 | C1 | C2 | C3 |
|---|---|---|---|---|---|---|---|---|
| Americano Clássico | amp tweed 4×10 de 1959 | 250k | 1M | 25k | 56k | 250 pF | 20 nF | 20 nF |
| Americano Limpo | combo 2×12 "reverb" de 1969 | 250k | 250k | 10k | 100k | 120 pF | 100 nF | 47 nF |
| Britânico | cabeçote 100 W "lead" anos 80 | 220k | 1M | 22k | 33k | 470 pF | 22 nF | 22 nF |
| Britânico Brilhante | combo classe A 2×12 de 1959 | 1M | 1M | 10k | 100k | 50 pF | 22 nF | 22 nF |
| Moderno High Gain | retificador duplo moderno | 250k | 1M | 25k | 47k | 600 pF | 20 nF | 20 nF |

Fonte dos valores: tabela de presets do plugin CAPS (código GPL — usar só os **valores de componentes**, que são fatos de circuitos públicos; não copiar código): https://sources.debian.org/src/caps/0.9.23-1/ToneStack.cc/

### 2.3 Potência
```
x ─► ×drive_pot ─► (+)◄── −β·PB(saída) [realimentação negativa: Presença = shelf de agudos, Ressonância = shelf de graves no laço]
                    └─► waveshaper simétrico suave (tanh ou x/(1+|x|)^(1/p)) ─► sag ─►
```
- Sag: envelope (ataque 10 ms, release 150 ms) do nível de saída reduz o ganho de entrada em até ~3–6 dB.
- Simplificação MVP: em vez do laço de realimentação real (tem atraso de 1 amostra), aplicar Presença como high-shelf 3–5 kHz e Ressonância como low-shelf/pico 80–120 Hz **antes** do waveshaper (com sinal invertido do efeito do laço) — resultado audível muito parecido e sem instabilidade.

### 2.4 Oversampling
Os waveshapers do pré e da potência rodam dentro de um único bloco oversampled 4× (IIR polifásico, `juce::dsp::Oversampling`) com ADAA de 1ª ordem; o tone stack e a caixa rodam em `fs` normal.

## 3. Caixa por IR (convolução)

### 3.1 Tamanho de IR
- Resposta de falante/microfone próximo: a informação essencial está nos primeiros **20–50 ms**. Para guitarra, **1024–2048 amostras a 48 kHz (21–43 ms)** soam praticamente idênticas à IR completa; 4096 (85 ms) inclui um pouco de "sala". Baixo: 2048–4096 (graves precisam de mais resolução, ressonância de caixa de baixo em 50–80 Hz).
- Truncar com janela meio-Hann nos últimos 10–20 % e normalizar (pico ou energia) ao carregar; reamostrar para `fs` do dispositivo ao carregar (IRs vêm em 44,1/48/96 kHz).
- Opcional: converter para **fase mínima** (cepstro) para remover o atraso inicial do microfone e permitir truncar mais curto.

### 3.2 Convolução particionada
- FIR direto de 2048 taps custa ~4 096 FLOPs/amostra ≈ 200 MFLOP/s (≈ 20 % de núcleo) — inviável. Usar FFT.
- **UPOLS** (uniformly partitioned overlap-save): partições de tamanho `B` = tamanho do bloco de áudio (64–256). IR de `L` amostras → `P = L/B` partições pré-transformadas (FFT 2B). Por bloco: 1 FFT, `P` multiplicações complexas acumuladas (com uma "linha de atraso no domínio da frequência" — FDL), 1 IFFT. **Latência zero adicional** além do próprio bloco.
- **Não uniforme** (cabeça pequena + cauda com partições maiores) para IRs longas (reverb).
- No JUCE: `juce::dsp::Convolution` com `Convolution::NonUniform{ headSizeInSamples }` (cabeça igual ao tamanho do bloco) — carrega a IR em thread de fundo, faz crossfade ao trocar de IR, reamostra e normaliza. Recomendado para o MVP; trocar por implementação própria UPOLS + `vDSP`/NEON só se o profiler indicar.
- Fontes: Gardner, "Efficient Convolution without Input-Output Delay", JAES 1995; Wefers, *Partitioned Convolution Algorithms for Real-Time Auralization*, tese RWTH Aachen 2014: https://publications.rwth-aachen.de/record/466561 ; JUCE: https://docs.juce.com/master/classjuce_1_1dsp_1_1Convolution.html

### 3.3 Fontes de IRs de caixa com licença que permite redistribuir no app

A pesquisa mostrou que a grande maioria dos pacotes "grátis" de IRs de caixa (os famosos pacotes gratuitos de fabricantes/sites de IR) são **freeware sem licença de redistribuição** — pode-se usar em gravações, mas **não** embutir no app. Na plataforma de compartilhamento de capturas mais popular, a licença padrão "T3K" proíbe expressamente republicar/distribuir o arquivo sem permissão do autor (ex.: https://www.tone3000.com/tones/bass-cab-sim-28863). Desenvolvedores do Guitarix já relatavam em 2012 não conhecer IRs de caixa sob GPL/licença livre, e que só domínio público ou licença explícita permitiria redistribuição: https://lists.linuxaudio.org/hyperkitty/list/linux-audio-user@lists.linuxaudio.org/message/MJB2KWKCXXKABJUFV4SEA5DI3Y5QL2HM

Opções seguras, em ordem de recomendação:
1. **IRs próprias sintéticas (recomendado para o MVP)** — gerar no próprio projeto, a partir de filtros desenhados (ressonância de graves, picos/vales de médios, corte de agudos) com variação de "posição de microfone", renderizadas como IR de fase mínima. O app é dono do conteúdo, sem risco de licença. Ver 3.4.
2. **Freesound — "Guitar Cabinet Impulse Response" (usuário mansardian)**: blend de duas caixas com 4 microfones, 48 kHz, 0,157 s, licença **CC BY 4.0** (redistribuição e uso comercial permitidos com **crédito ao autor** na tela "Créditos" do app). https://freesound.org/people/mansardian/sounds/648392/
3. **Importação pelo usuário**: o app permite carregar `.wav` de IR do próprio usuário (qualquer pacote que ele tenha) — o app não redistribui nada. Recurso essencial e de custo baixo.
4. **Capturar IRs próprias** com caixas reais (varredura senoidal exponencial de Farina + deconvolução) — o conteúdo é do projeto. Fonte do método: Farina, "Simultaneous measurement of impulse response and distortion with a swept-sine technique", AES 108th Convention, 2000.
5. Freesound com filtro de licença CC0 / CC BY: buscar "cabinet impulse response" e conferir a licença **em cada página** (licença é por arquivo). Itens CC0 encontrados até agora eram reverbs/salas, não caixas.
6. IRs de **sala/reverb** (se um dia usar reverb por convolução): biblioteca OpenAIR (licença Creative Commons por item, muitos CC BY 4.0): https://www.openair.hosted.york.ac.uk/

Nunca usar no app: pacotes "free" sem licença explícita, IRs extraídas de produtos comerciais, capturas da plataforma acima com licença T3K.

### 3.4 Receita de IR sintética de caixa (para gerar no projeto)
Construir a resposta em frequência desejada e renderizar 2048 amostras de fase mínima:
- Guitarra 1×12 "aberta": PA 2ª ordem 75 Hz (Q 1,2 → ressonância), pico +4 dB 120 Hz Q 1,5; vale −4 dB 400 Hz Q 1; pico +5 dB 2,5 kHz Q 2; pico +3 dB 4 kHz Q 3; PB 4ª ordem 5,5 kHz; vale −8 dB 7 kHz Q 4.
- Guitarra 4×12 "fechada": PA 2ª ordem 90 Hz Q 1,5 + pico +6 dB 110 Hz; vale −3 dB 600 Hz; pico +6 dB 3 kHz Q 2; PB 4ª ordem 5 kHz.
- Baixo 4×10 com tweeter: PA 2ª ordem 45 Hz Q 1; pico +3 dB 80 Hz; vale −3 dB 500 Hz; pico +4 dB 2 kHz; PB 3,5 kHz 2ª ordem somado a tweeter (PA 5 kHz, −10 dB, nível ajustável).
- Baixo 1×15: PA 2ª ordem 40 Hz Q 1,4; pico +4 dB 70 Hz; PB 4ª ordem 2,5 kHz.
- "Microfone": fora do eixo → high-shelf −3…−8 dB acima de 3 kHz; distância → atenuar pico de 2–4 kHz e somar uma reflexão de chão (atraso 1–3 ms, −10 dB) antes de truncar.
Gerar offline (script) e salvar como `.wav` 48 kHz em `Resources/irs/`. Alternativa em tempo real (sem IR): a mesma cascata de biquads custa menos que a convolução — pode ser o modo "econômico" para aparelhos fracos.

## Fontes
- Yeh & Smith, "Discretization of the '59 Fender Bassman Tone Stack", DAFx-06: https://dafx.de/paper-archive/details/bbvGpyU59H2nHvV3Iamezg ; página do autor: https://ccrma.stanford.edu/~dtyeh/tonestack
- Yeh, tese de doutorado (pré-amps e tone stacks): https://ccrma.stanford.edu/~dtyeh/papers/DavidYehThesisdoublesided.pdf
- Pakarinen & Yeh, "A Review of Digital Techniques for Modeling Vacuum-Tube Guitar Amplifiers", Computer Music Journal 33(2), 2009.
- Biblioteca Faust `tonestacks.lib` (LGPL; consulta de forma de implementação estável, não copiar código): https://github.com/grame-cncm/faustlibraries/blob/master/tonestacks.lib
- CAPS ToneStack (valores de componentes): https://sources.debian.org/src/caps/0.9.23-1/ToneStack.cc/
- Wefers 2014 (convolução particionada): https://publications.rwth-aachen.de/record/466561
- JUCE `dsp::Convolution`: https://docs.juce.com/master/classjuce_1_1dsp_1_1Convolution.html
- Licenças: Freesound CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), termos T3K na página de cada captura.

---

## Especificação para implementar

### Bloco "Amplificador"
| Parâmetro | Faixa | Unidade | Padrão guitarra | Padrão baixo |
|---|---|---|---|---|
| Modelo | Americano Limpo / Americano Clássico / Britânico / Britânico Brilhante / Moderno High Gain / Baixo Válvula / Baixo Moderno | — | Britânico | Baixo Válvula |
| Ganho | 0 … 10 | — | 5 | 3 |
| Graves | 0 … 10 | — | 5 | 6 |
| Médios | 0 … 10 | — | 5 | 5 |
| Agudos | 0 … 10 | — | 6 | 5 |
| Presença | 0 … 10 (high-shelf 4 kHz, −6 … +6 dB) | — | 5 | 4 |
| Ressonância | 0 … 10 (pico 100 Hz guitarra / 60 Hz baixo, 0 … +6 dB) | — | 3 | 4 |
| Volume da potência (saturação final) | 0 … 10 | — | 4 | 3 |
| Brilho | Ligado / Desligado (shelf +6 dB > 2 kHz no 1º estágio, efeito cai com ganho) | — | Desligado | Desligado |
| Sag | 0 … 10 | — | 3 | 2 |
| Nível de saída | −24 … +12 | dB | 0 | 0 |
| Blend limpo (só modelos de baixo) | 0 … 100 | % | — | 20 |

Mapeamento por modelo: nº de estágios de pré (Limpo 1, Clássico 2, Britânico 2–3, High Gain 4), PA de acoplamento entre estágios (Limpo 20 Hz … High Gain 150 Hz), ganho máximo total (25 / 40 / 50 / 70 dB), assimetria, valores do tone stack (tabela 2.2). Modelos de baixo: 2 estágios, PA 20 Hz, tone stack "Americano Clássico" com graves deslocados (C2 = C3 = 47 nF) ou EQ ativo de 3 bandas (40 Hz shelf / 500 Hz pico / 3 kHz shelf).

Diagrama:
```
x ─► PA entrada (20 Hz; baixo 15 Hz) ─► ↑4 ─► [triodo 1] ─► [triodo 2] ─► … ─► ↓4 ─► TONE STACK (3ª ordem, double) ─► Presença/Ressonância ─► ↑4 ─► potência (tanh simétrico + sag) ─► ↓4 ─► Nível ─► [Caixa]
                                                                                               (baixo: + blend seco alinhado pela latência do oversampling)
```
CPU: pré 4 estágios 4× (≈ 4 × 4 × 25 FLOPs) + oversampling (2 pares ≈ 80) + tone stack (14) + shelves (18) + potência 4× (≈ 60) ≈ 570 FLOPs/amostra ≈ 27 MFLOP/s ≈ **2,5–3 %** (high gain); modelos limpos ≈ **1–1,5 %**. Oversampling pré e potência podem ser compartilhados num único bloco 4× (tone stack também oversampled) para economizar um par de filtros.

### Bloco "Caixa (IR)"
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| IR | lista interna (sintéticas + CC BY) / Importar .wav do usuário | — | "1×12 Aberta" (guitarra) / "4×10 c/ tweeter" (baixo) |
| Comprimento máximo | 1024 / 2048 / 4096 | amostras | 2048 (baixo 4096) |
| Mistura entre duas IRs (A/B) | 0 … 100 | % | 0 (só A) |
| Corte de graves | 20 … 200 | Hz | 60 (baixo 25) |
| Corte de agudos | 2 … 20 | kHz | 10 (baixo 6) |
| Nível | −24 … +12 | dB | 0 |
| Modo econômico | Ligado (cascata de biquads) / Desligado (IR) | — | Desligado |

Diagrama:
```
x ─► [Convolução UPOLS, B = bloco do app, IR pré-transformada] ─► PA corte graves ─► PB corte agudos ─► Nível ─► y
      (troca de IR: carregar/reamostrar/normalizar em thread de fundo; crossfade 50 ms)
```
Fórmula do custo UPOLS por amostra (B = bloco, P = L/B): `≈ [2 · 5·(2B)·log2(2B)/2 + P · (B+1) · 8] / B` FLOPs.
- L = 2048, B = 128 → P = 16: ≈ (20 480 + 16 512)/128 ≈ **290 FLOPs/amostra ≈ 14 MFLOP/s ≈ 1,4 %** (menos com FFT NEON/vDSP).
- L = 4096 (baixo) → ≈ **2,4 %**; mistura A/B dobra o custo (2 convoluções) → oferecer apenas quando o aparelho aguentar.
- Memória: P partições × (B+1) complexos ≈ 2 × L floats ≈ 16–32 kB por IR.

Créditos obrigatórios (se usar a IR CC BY): na tela "Sobre/Créditos": "Guitar Cabinet Impulse Response — por mansardian (freesound.org/people/mansardian/sounds/648392), licença CC BY 4.0".
