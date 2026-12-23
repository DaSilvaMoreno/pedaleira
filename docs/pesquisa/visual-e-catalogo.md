# Visual de pedais reais + catálogo completo de efeitos

Pesquisa para o app Pedaleira (JUCE, pedais desenhados em vetor com `juce::Graphics`).
**Regra:** todos os visuais são ORIGINAIS. Nada de nome de marca, logotipo, fonte proprietária ou "trade dress" (combinação icônica de cor + layout + tipografia de um fabricante). Os nomes de fabricantes/modelos abaixo aparecem só como referência de pesquisa, nunca no app.

---

## Parte 1 — Visual de pedais reais

### 1.1 Gabinetes: tamanhos e proporções

Medidas externas aproximadas (comprimento × largura × altura, mm). Os datasheets da Hammond variam alguns mm conforme incluem ou não a tampa; para desenho isso é irrelevante. No app, o pedal é visto de cima, então o que importa é **largura (horizontal) × comprimento (vertical)**, com o pé (chave) embaixo.

| Gabinete | Dimensões (mm) | Vista de cima L×A | Proporção A/L | Uso típico |
|---|---|---|---|---|
| 1590A ("mini") | 93 × 39 × 31 | 39 × 93 | 2,38 | 1 knob, booster, buffer, afinador mini |
| 1590B | 112 × 60 × 31 | 60 × 112 | 1,87 | 1–3 knobs pequenos; fuzz, boost, OD simples |
| 125B | 122 × 66 × 40 | 66 × 122 | 1,85 | O "padrão DIY": 3–4 knobs, jacks em cima ou nas laterais |
| 1590BB | 119 × 94 × 34 | 94 × 119 | 1,27 | 4–6 knobs, 1 ou 2 chaves; delay, reverb, fuzz grande |
| 1590DD | 188 × 120 × 34 | 188 × 120 (deitado) | 0,64 | Pedal duplo (2 chaves lado a lado), EQ, preamp de baixo |
| Compacto de fábrica c/ plataforma | ~73 × 129 × 59 | 73 × 129 | 1,77 | 3–4 knobs; metade inferior é uma "tampa-pedal" de pisar |
| Duplo compacto | ~170 × 135 × 60 | 170 × 135 | 0,80 | 2 chaves, 4–6 knobs, display opcional |
| Pedal de expressão / wah | ~100–115 × 250–290 × 60–80 | 105 × 270 | ~2,6 | Plataforma basculante com borracha antiderrapante |
| Pedal de volume | ~90 × 260 × 60 | 90 × 260 | ~2,9 | Igual ao expressão, mais estreito |
| Afinador de pedal | igual 1590B/125B | 60–66 × 112–122 | 1,85 | Display grande ocupa a metade de cima |

**Sugestão para o app:** definir 5 "formatos" base em unidades relativas (largura 1,0):
`Mini (1:2,4)`, `Padrao (1:1,85)`, `Compacto (1:1,77, com plataforma)`, `Largo (1:1,27)`, `Duplo (1,55:1)`, `Expressao (1:2,6)`. Raio de canto ≈ 6–8 % da largura (fundido tem canto arredondado; o compacto de fábrica tem chanfros e uma "rampa" na frente).

### 1.2 Anatomia e disposição

Vista de cima, de cima para baixo:

```
     [DC 9V]                  <- jack DC na borda superior (centro) ou atrás
 IN <-  ( )  ( )  ( )  -> OUT   <- atenção: na vida real ENTRADA à DIREITA, SAÍDA à ESQUERDA
        knobs (terço superior)
          o LED (vermelho/verde/azul)
        NOME DO PEDAL (serigrafia)
        [ chave de pisar ]     <- terço inferior, centralizada
```

- **Jacks:** entrada na lateral **direita**, saída na **esquerda** (o sinal corre da direita para a esquerda numa pedaleira). Desenhar como porca hexagonal/arruela cromada saindo da lateral, ~30–40 % da altura a partir do topo. Em 125B/1590B moderno é comum "top jacks" (jacks na borda superior), o que deixa encostar pedais lado a lado — boa opção para a grade do app.
- **DC:** borda superior, centro ou deslocado; pequeno retângulo preto com furo.
- **LED:** pequeno (3–5 mm reais ≈ 4–5 % da largura), com bezel cromado opcional; acima da chave ou entre os knobs. Aceso: círculo com gradiente radial + halo (glow) de cor com alfa ~0,35; apagado: cor escura dessaturada.
- **Chave 3PDT metálica** (pedais DIY/boutique): botão cromado ~12 mm de diâmetro sobre porca hexagonal ~18 mm. Desenho: hexágono (cinza médio) + círculo com gradiente radial (branco → cinza) + anel escuro.
- **Plataforma de borracha** (compacto de fábrica): metade inferior do pedal é uma tampa articulada com textura de borracha (faixas horizontais) e borda; parafuso de fixação visível embaixo. Toque em toda a área.
- **Pedal duplo:** duas chaves alinhadas embaixo (esquerda = bypass/efeito A, direita = tap/efeito B), 2 LEDs acima de cada uma.
- **Expressão:** plataforma longa inclinada; desenhar em perspectiva leve (trapézio) com lixa/borracha escura, base metálica, eixo lateral; o ângulo é mostrado mudando o trapézio e o brilho.

Layouts de knobs (vista de cima, posições relativas à largura W, Y relativo à altura H):

| Nº knobs | Layout recomendado | Posições aprox. (x/W, y/H) |
|---|---|---|
| 1 | centralizado grande | (0,50; 0,22) |
| 2 | lado a lado | (0,30; 0,22) (0,70; 0,22) |
| 3 | triângulo (2 em cima + 1 embaixo) ou fileira | triângulo: (0,28;0,18) (0,72;0,18) (0,50;0,34); fileira: 0,20/0,50/0,80 em y=0,22 |
| 4 | fileira de 4 pequenos (gab. largo) ou 2+2 | 2+2: (0,30;0,16) (0,70;0,16) (0,30;0,34) (0,70;0,34) |
| 5 | 3 em cima + 2 embaixo | linha 1: 0,20/0,50/0,80; linha 2: 0,35/0,65 |
| 6 | 3 + 3 (gab. largo/duplo) | duas linhas de 3 |
| 7+ (EQ) | sliders verticais lado a lado | faders em 70 % da altura superior |

Mini-chaves (toggle): alavanca cromada vista de cima = círculo (porca) + retângulo arredondado com sombra indicando posição (esquerda/centro/direita ou cima/baixo). Ficam entre os knobs ou abaixo deles, com rótulos minúsculos ("LO / HI", "1 2 3").

### 1.3 Estilos de knob (como desenhar)

| Estilo | Desenho vetorial | Combina com |
|---|---|---|
| Preto com saia e marcador branco | círculo de saia (raio r) com gradiente sutil + topo (0,75r) com gradiente radial deslocado (luz em cima-esquerda); traço branco do centro à borda; recartilhado = 24–36 riscos curtos na borda da saia | Drives, compressores, uso geral |
| "Chicken head" (bico) | forma de gota/lágrima preta ou creme apontando o valor; base circular pequena | Amps vintage, tremolo, reverb de mola |
| Creme vintage | círculo creme (#E8DCC0) com gradiente para bege, anel recartilhado, ponto preto | Fuzz, tape echo, visual vintage |
| Alumínio recartilhado | gradiente cônico/radial cinza claro, anel externo com riscos finos (40–60), tampa central escovada (linhas concêntricas com alfa baixo), marcador gravado preto | Boosts, delays digitais, "boutique" |
| "Davies" pequeno | cilindro preto com caneluras (estrias verticais = 12–16 faixas claras/escuras), topo com linha branca | Pedais com 4–6 knobs pequenos |
| Knob colorido de plástico | círculo de cor sólida brilhante com reflexo (elipse branca alfa 0,25) | Modulações, pedais "divertidos" |

Faixa de rotação padrão: 300° (de −150° a +150°, 0 = cima, ou 7h → 5h). Escala serigrafada opcional: 11 pontinhos ao redor.

### 1.4 Acabamentos de pintura e simulação em vetor

| Acabamento | Simulação com `juce::Graphics` |
|---|---|
| Liso (powder coat brilhante) | `ColourGradient` linear vertical, cor base +8 % de luz no topo → −10 % embaixo; reflexo especular = retângulo arredondado branco alfa 0,08–0,12 no terço superior |
| Fosco | gradiente bem fraco (±3 %), sem reflexo, ruído fino alfa 0,03 |
| Martelado (hammertone) | base escura + mosaico de "células" (círculos/Voronoi aproximado com 80–150 círculos de raios 3–8 % de W) em tons ±6 %; gerar 1× numa `juce::Image` cacheada por pedal (semente fixa) |
| Metálico | gradiente linear diagonal com 3–4 paradas (claro–escuro–claro) + ruído fino; cor saturada média |
| Sparkle/flake | cor base + 200–400 pontinhos (1 px) brancos/cor clara com alfa aleatório 0,2–0,8, cacheado em imagem |
| Anodizado escovado | gradiente horizontal + 100–200 linhas horizontais finas com alfa 0,03–0,06 de cinza claro/escuro alternado |
| Alumínio cru/fundido | cinza (#B8BCC0) com ruído granulado e gradiente radial |
| Relic/gasto | manchas da cor do alumínio nas bordas (alfa baixo) — opcional |

Dicas gerais:
- Sombra projetada do gabinete: `DropShadow` (preto alfa 0,5, raio 12–20 px, offset y +6).
- Bisel: contorno interno 1–2 px mais claro em cima e mais escuro embaixo.
- Cachear o fundo de cada pedal (`juce::Image` ou `CachedComponentImage`) — só knobs/LED/chave são redesenhados. Importante para FPS no celular.
- Parafusos (4 cantos, só no gabinete visto de baixo; de cima geralmente não aparecem — no compacto aparece 1 parafuso na plataforma).

### 1.5 Tipografia/serigrafia

- **Rótulos dos knobs**: CAIXA ALTA, pequenos (≈ 5–6 % da largura), acima ou abaixo de cada knob, cor de contraste (branco sobre escuro, preto sobre claro).
- **Nome do pedal**: entre knobs e chave (≈ 45–60 % da altura), fonte grande (10–14 % da largura), pode ser em negrito condensado, script, ou stencil; um subtítulo pequeno com a categoria ("OVERDRIVE", "ANALOG DELAY").
- **Marca do app**: só o logotipo próprio do app, pequeno, embaixo.
- Usar fontes livres (OFL) embarcadas: ex. *Oswald*, *Bebas Neue*, *Archivo Black*, *Righteous*, *Pacifico* (script), *Black Ops One* (stencil), *Orbitron* (digital). Todas em Google Fonts sob SIL Open Font License — permitem embutir no app.
- Molduras gráficas opcionais: faixa horizontal, ondas, linhas, "badge" retangular — dão identidade sem copiar ninguém.

### 1.6 Tabela de visuais ORIGINAIS por pedal

Cores dadas em hex sugerido; evitar: verde-claro "TS", laranja "Phase", amarelo "DS/Distortion+", azul/cinza do compacto japonês, roxo/vermelho do "Big Muff" (stencil vermelho em prata), azul-metálico do "RAT" etc.

| Pedal | Gabinete | Cor / acabamento | Knob | Layout |
|---|---|---|---|---|
| Noise Gate | Mini | grafite fosco #2E3138, letras ciano | Davies pequeno | 1 knob (Limiar) + LED |
| Compressor | Padrão | azul-petróleo metálico #1F5C6B | preto com saia | 4 em 2+2 |
| Limiter | Mini | cinza-chumbo #4A4E55 liso | alumínio | 2 lado a lado |
| Volume | Expressão (estreito) | preto fosco + base alumínio | — | plataforma |
| Wah (pedal) | Expressão | cromo + plataforma de borracha preta | — | plataforma + toggle de modo |
| Auto-wah / Envelope | Padrão | magenta-vinho #7A1F4F sparkle | creme vintage | 3 triângulo + toggle |
| Octaver | Padrão | bronze metálico #8C6A3E | davies | 3 em fileira (Sub, Oct+, Seco) |
| Pitch Shifter / Harmonizador | Largo | lilás fosco #8E7CC3 + display | alumínio | 4 em 2+2 + display |
| Boost | Mini | creme liso #E9E2CF, letras bordô | chicken head preto | 1 knob |
| Overdrive | Padrão | mostarda-escuro? NÃO (próximo do DS); usar **terracota** #B5532F martelado | preto com saia | 3 triângulo |
| Distorção | Padrão | preto brilhante com faixa vermelha-coral #E2533F | davies | 3 fileira |
| Fuzz | Largo | turquesa-hammertone #2F8F8A | creme vintage | 3 fileira + toggle |
| Lo-Fi | Padrão | bege-papel fosco #CFC4A8 com "manchas" | knobs coloridos | 3 triângulo |
| Amp (limpo/crunch/alto ganho/baixo) | Duplo (formato "cabeçote mini") | tolex preto texturizado + painel dourado escovado | chicken head / preto com saia | 5–6 em 1 fileira + toggle de canal |
| Caixa (IR) | Padrão | madeira escura (gradiente + veios) + tela de grade | alumínio | 2 (Mix, Graves) + seletor |
| EQ gráfico 7 bandas | Largo | prata anodizado escovado | faders | 7 sliders + Volume |
| EQ paramétrico | Largo | cinza-azulado #5B6B7A | davies | 6 (3 freq + 3 ganho) |
| Chorus | Padrão | azul-celeste perolado #8EC9E8 sparkle | alumínio | 3 triângulo |
| Flanger | Padrão | verde-garrafa metálico #1E4D3A (escuro, longe do verde-TS) | preto com saia | 4 em 2+2 |
| Phaser | Mini/Padrão | vermelho-vinho escuro #6E1A26 | knob grande alumínio | 1–2 knobs |
| Vibrato | Padrão | lavanda #B7A5D6 fosco | creme | 2 lado a lado + toggle |
| Uni-vibe | Largo | marrom chocolate #4A2E22 martelado | chicken head creme | 3 fileira |
| Rotativo | Duplo | madeira clara + grade prata | alumínio | 4 + 2 chaves (Lento/Rápido) |
| Tremolo | Padrão | creme vintage #EDE3C8 + letras marrom | chicken head preto | 3 fileira |
| Slicer | Padrão | preto + grade de LEDs pintada | davies | 3 + toggle de padrão |
| Ring Mod | Padrão | laranja-queimado escuro? (evitar) → **ciano elétrico #1AA6B7** | knobs coloridos | 3 triângulo |
| Delay digital | Padrão | branco perolado #F2F2F0 liso | alumínio | 4 em 2+2 + tap (2ª chave opcional) |
| Delay analógico | Padrão | verde-oliva fosco #5A6233 | preto com saia | 3 triângulo |
| Tape Echo | Largo | bege + janela com "fita" girando (desenho de 2 carretéis) | chicken head | 5 (3+2) |
| Reverse delay | Padrão | azul-noite #1C2541 com texto espelhado | alumínio | 3 |
| Reverb (sala/plate/hall) | Largo | azul-acinzentado escuro #2B3A55 sparkle prata | alumínio | 4 + seletor de tipo |
| Reverb de mola | Padrão | marrom-tolex + grade | chicken head creme | 3 |
| Shimmer | Largo | branco-gelo com gradiente para lilás | alumínio | 4 |
| Looper | Duplo | preto fosco + anel de LED | davies | 2 knobs + 2 chaves |
| Afinador | Padrão | preto fosco, display ocupando 55 % | — | display + chave (mute) |
| Pedal de expressão | Expressão | cinza-chumbo + borracha | — | plataforma + mini toggle "destino" |
| Preamp/DI baixo | Largo | preto + painel prata (estilo rack) | davies | 6 (Ganho, Graves, Médios, Freq, Agudos, Mix) |
| Simulador de violão | Padrão | madeira clara (abeto) com "boca" circular pintada | creme | 3 |
| Sintetizador de baixo | Largo | roxo-escuro #3B1F5C metálico | knobs coloridos | 5 + toggle de onda |
| Swell | Mini | cinza-nevoa #A8B0B8 | alumínio | 2 |
| Detune/Doubler | Padrão | prata metálico + faixa amarelo-limão fina | alumínio | 3 |
| Anti-microfonia | Mini | preto + letras âmbar | davies | 1–2 + botão "Busca" |

(Os textos "evitar" ficam aqui só como alerta de pesquisa; as cores finais são as em negrito/hex.)

---

## Parte 2 — Catálogo: o que FALTA no app

O app já tem: Noise Gate, Compressor, Volume, Wah, Octaver, Pitch Shifter, Boost, Overdrive, Distorção, Fuzz, Lo-Fi, Amp (4 tipos), Caixa IR, EQ gráfico 7 bandas, Chorus, Flanger, Phaser, Vibrato, Rotativo, Tremolo, Ring Mod, Delay (digital/analógico), Reverb, Expressão, Afinador.

Notação: `nome (faixa, unidade, padrão)`. Tudo mono, pensado para ARM a 48 kHz.

### Prioridade 1 (essenciais num app "completo")

**1. Looper**
O que faz: grava um trecho e repete; sobreposição (overdub), desfazer.
Parâmetros: Nível do loop (0–100 %, 80), Tempo máx. (fixo 60–120 s conforme memória), Modo (Gravar→Tocar / Gravar→Sobrepor), Desfazer (botão), Quantizar ao tap (liga/desliga).
DSP: buffer circular float mono pré-alocado (60 s × 48 k × 4 B ≈ 11,5 MB). Overdub: `buf[i] = buf[i]*feedback + in`. Undo: 2º buffer de cópia (ou guarda só a última camada). Crossfade de 5–10 ms no ponto de loop para não estalar. Posição no fim da cadeia (pós-reverb) ou selecionável.

**2. Limiter**
O que faz: teto de volume, evita clipar a saída/fone.
Parâmetros: Teto (−12–0 dBFS, −1), Liberação (10–500 ms, 100), Ganho de entrada (0–12 dB, 0).
DSP: detector de pico com lookahead curto (1–2 ms, delay line), ataque instantâneo, release exponencial; ganho = min(1, teto/pico). Também usar internamente como "segurança" no master.

**3. EQ paramétrico**
Parâmetros: Graves (shelf, 40–300 Hz, 100; ganho ±15 dB, 0), Médios 1 e 2 (pico, 200 Hz–5 kHz, 500/2 k; ±15 dB; Q 0,3–5, 1), Agudos (shelf, 2–12 kHz, 5 k; ±15 dB), Passa-altas (20–300 Hz, 20), Passa-baixas (2–20 kHz, 20 k).
DSP: biquads RBJ Audio EQ Cookbook em cascata (TDF-II), coeficientes recalculados com suavização.

**4. Reverb de mola (Spring)**
Parâmetros: Mistura (0–100 %, 30), Decaimento (0,5–4 s, 2), Tom (escuro–claro, 50 %), "Drip" (0–100 %, 50).
DSP barato: cadeia de 8–12 allpass de 1ª ordem em cascata (dispersão = "chirp"/boing) dentro de um loop de feedback com delay ~30–60 ms, passa-baixas ~4 kHz e passa-altas 200 Hz; dois "molas" com delays levemente diferentes somados. Referência: Välimäki, Parker, Abel "Parametric spring reverberation effect" (JAES 2010) e Parker "Efficient dispersion generation structures for spring reverb emulation" (EURASIP 2011).

**5. Tape Echo**
Parâmetros: Tempo (50–1000 ms, 350), Repetições (0–110 %, 40; acima de 100 auto-oscila), Mistura (0–100 %, 35), Wow/Flutter (0–100 %, 20), Saturação (0–100 %, 30), Idade da fita (tom, 50 %).
DSP: delay fracionário (interp. Hermite/cúbica) com tempo modulado por LFO lento (~0,5–1 Hz, wow) + LFO rápido/ruído filtrado (~6–10 Hz, flutter); no loop de feedback: `tanh` suave + passa-baixas 1-polo (2–5 kHz) + passa-altas 100 Hz. Mudança de tempo "desliza" (pitch bend) ao suavizar o tempo de delay.

**6. Harmonizador (pitch inteligente)**
Parâmetros: Tonalidade (Dó–Si), Escala (maior/menor), Intervalo (−oitava…+oitava em graus: 3ª, 5ª, 6ª…), Mistura (0–100 %, 50).
DSP: detector de altura (YIN ou autocorrelação em janela de 1024 a cada 256 amostras — já pode reaproveitar o do afinador) → escolhe semitom do grau da escala → pitch shifter granular/PSOLA existente com razão variável. Monofônico (notas simples); avisar que acordes soam "embolados".

**7. Shimmer (reverb + oitava)**
Parâmetros: Mistura (0–100 %, 40), Decaimento (1–10 s, 5), Shimmer (0–100 %, 50), Intervalo (+12 / +7 / +19 st, +12), Tom.
DSP: reverb FDN (4–8 linhas) com pitch shifter +12 st (granular 2 grãos de ~50 ms com janela Hann) dentro do loop de feedback, ganho do shift × parâmetro Shimmer; passa-baixas no loop evita acúmulo áspero.

**8. Preamp/DI de baixo**
Parâmetros: Ganho (0–100 %, 30), Drive/Grit (0–100 %, 0), Graves (±15 dB @ 80 Hz), Médios (±15 dB, freq 250 Hz–3 kHz, 800), Agudos (±15 dB @ 3 kHz), Mistura limpo/drive (0–100 %, 50), Nível (−20–+10 dB).
DSP: crossover — o caminho limpo passa inteiro; o drive recebe só acima de ~150 Hz (passa-altas 2ª ordem), `tanh`/assimétrico com 2× oversampling, depois passa-baixas 4–6 kHz (simula falante); soma com o limpo (graves sempre preservados). EQ por biquads.

**9. Simulador de violão (acoustic sim / para violão: "body/piezo fix")**
Dois usos: (a) guitarra → som de violão; (b) violão com piezo → corrigir som "quacky".
Parâmetros: Corpo (pequeno/dreadnought/jumbo), Graves (±12 dB), Brilho (±12 dB), Mistura (0–100 %, 100), Tipo de entrada (guitarra/piezo).
DSP: IR curta de corpo (convolução 256–1024 amostras, partições) ou, mais barato, EQ fixo: corte de médios ~400–600 Hz da guitarra, ressonâncias de corpo em ~100 e ~200 Hz (picos Q 4–8), shelf agudo +6 dB @ 5 kHz, compressor leve. Para piezo: notch ~1–2 kHz suave e shelf −3 dB agudos.
IRs de corpo: só com licença redistribuível (ex.: gerar próprias, ou CC0/CC-BY indicando autoria).

**10. Anti-microfonia (supressor de feedback / notch)**
Essencial para violão no palco.
Parâmetros: Notch 1–3 (freq 60 Hz–5 kHz, profundidade 0 a −24 dB, Q 5–30), Busca automática (liga/desliga), Passa-altas (20–200 Hz, 80), Inverter fase (liga/desliga — em mono é só ×−1).
DSP: detector — FFT 2048 a cada ~50 ms; um pico que fica > 15–20 dB acima da média e persiste > 300 ms vira candidato → instala biquad notch nele. Modo manual = notches fixos.

**11. Swell (volume automático)**
Parâmetros: Ataque (10 ms–2 s, 400), Sensibilidade (limiar −60…−20 dB, −40), Mistura (0–100 %, 100).
DSP: detector de envelope; ao detectar novo ataque (subida > X dB), zera o ganho e sobe por rampa (curva exponencial/cos) até 1 no tempo de Ataque.

**12. Reverse delay**
Parâmetros: Tempo (200–1500 ms, 600), Repetições (0–90 %, 30), Mistura (0–100 %, 50).
DSP: grava blocos de tamanho Tempo; toca o bloco anterior de trás para frente com janela (fade 10 ms nas pontas) ou 2 cabeças sobrepostas a 50 % com janela triangular para não estalar.

### Prioridade 2 (muito comuns)

**13. Uni-vibe (fase "óptica")**
Parâmetros: Velocidade (0,5–10 Hz, 3), Intensidade (0–100 %, 70), Modo (Chorus/Vibrato), Volume.
DSP: 4 allpass de 1ª ordem com frequências DIFERENTES entre si (ex. razões 1 : 1,8 : 5 : 10, centro ~100 Hz–2 kHz) modulados por LFO com forma assimétrica (seno "pinçado", simulando lâmpada + LDR: `lfo' = lfo^2` ou envelope lento de subida/descida). Modo Chorus = 50 % seco + molhado; Vibrato = só molhado. Referência: Electrosmash "Univibe analysis".

**14. Detune / Doubler**
Parâmetros: Desafinação (0–30 cents, 8), Atraso (0–40 ms, 15), Mistura (0–100 %, 50).
DSP: 1–2 vozes com pitch shift fixo de ±cents (delay com rampa dente-de-serra, 2 cabeças cruzadas) + atraso fixo. Em mono: soma seco + voz.

**15. Slicer / gate rítmico**
Parâmetros: Padrão (1–16 presets de 16 passos), Velocidade (BPM 40–240 ou tap, 120), Subdivisão (1/8, 1/16, tercina), Suavidade (0–100 %, 20), Profundidade.
DSP: sequenciador de 16 passos dirigindo ganho 0/1 com rampas (1–10 ms). Barato.

**16. Sintetizador de baixo / guitarra (synth)**
Parâmetros: Onda (dente-de-serra/quadrada/sub), Filtro (corte 100 Hz–5 kHz, 800), Ressonância (0–95 %), Envelope do filtro (0–100 %), Sensibilidade, Mistura seco/synth.
DSP barato (estilo analógico, monofônico): (a) "square up" — passar o sinal por comparador (sign) → onda quadrada que segue a altura; dividir por 2 via flip-flop para sub-oitava; (b) ou osciladores bandlimited (PolyBLEP) guiados pelo detector de altura; filtro ladder/SVF com cutoff = base + envelope × env-follower. Para baixo, manter limpo misturado.

**17. Envelope filter (auto-wah) separado do wah** — se o app só tiver "Wah auto" simples, vale um envelope filter dedicado com: Sensibilidade, Faixa, Ressonância, Direção (sobe/desce), Tipo de filtro (PB/PF/PA — SVF). Muito usado em baixo funk.

**18. Fuzz-octave / Octave up analógico** — retificação de onda completa (`abs(x)`) antes do fuzz gera oitava acima. Parâmetros: Volume, Fuzz, Oitava (mistura). Barato; precisa 2–4× oversampling.

**19. Pré/Pós "Buffer/Clean boost com EQ" (Tone shaper / Tilt EQ)** — 1 knob de "tilt" (±6 dB, pivô 800 Hz) + Nível. Muito útil para violão e baixo. DSP: 1 shelf baixo + 1 shelf alto opostos.

**20. Multi-head / Ping-pong delay → em mono: "Multi-tap delay"** — 3–4 cabeças em subdivisões (1/4, pontuada, tercina) com níveis individuais. DSP: 1 buffer, várias leituras.

**21. Freeze / Sustainer** — congela o som atual (infinito). Parâmetros: Mistura, Ataque do congelamento, Decaimento (opcional). DSP: grava ~200–500 ms, toca em loop com 2 grãos cruzados (janela Hann) com posições aleatórias leves; ou FDN com feedback = 1 e entrada fechada.

**22. Talk box / Formant filter ("vocal")** — 2–3 filtros passa-faixa em frequências de formantes (A, E, I, O, U), morfando por pedal de expressão ou LFO. Parâmetros: Vogal (A…U), Ressonância, Velocidade/Expressão.

**23. Bit crusher / sample-rate reducer** — se o Lo-Fi atual não tiver, separar: Bits (2–16, 8), Taxa (1–48 kHz, 8 k), Mistura. Trivial.

**24. Mixer/Blend (Dry/Wet paralelo)** — "loop paralelo": permitir que qualquer pedal tenha knob Mistura; para baixo é essencial (drive/synth/fuzz misturado ao limpo). Não é pedal, é recurso de cadeia.

### Prioridade 3 (extras / nicho)

| Efeito | O que faz | Parâmetros principais | DSP barato |
|---|---|---|---|
| Whammy/pitch bend por expressão | desliza o tom com o pedal | Intervalo máx (−24…+24 st), Modo | pitch shifter existente + expressão |
| Polyoctave (12 cordas) | oitava acima suave misturada | Oit+, Oit−, Seco | pitch shift granular ±12 |
| Auto-swell + reverb "ambient" | pads | Ataque, Decaimento, Mistura | swell → reverb longo |
| Harmonic tremolo | trêmulo com crossover (graves e agudos alternados) | Velocidade, Profundidade, Crossover (200–1500 Hz) | divide PB/PA 1ª ordem, LFOs em antifase |
| Bias tremolo / "pulsante" | trêmulo com saturação | Velocidade, Profundidade, Forma | LFO no ganho antes de `tanh` |
| Filtro sequenciado (step filter) | filtro rítmico | Passos, BPM, Ressonância | SVF + sequenciador |
| Gated reverb / Reverse reverb | anos 80 | Tempo do gate, Decaimento | reverb + gate por envelope |
| Granular / glitch | texturas | Tamanho do grão, Densidade, Pitch | buffer + grãos |
| Compressor óptico (para baixo/violão) | compressão suave | Pico de redução, Ganho, Mistura | detector RMS com release dependente do programa |
| De-esser / "string squeak" | reduz chiado de corda (violão) | Freq (3–8 kHz), Limiar | compressor em banda (side-chain PF) |
| Fuzz de baixo (bass fuzz) | fuzz com graves preservados | Fuzz, Graves limpos (crossover 80–250 Hz), Mistura | crossover + fuzz só nos agudos |
| Sub-harmônico / sub synth | oitava −2 | Sub1, Sub2, Seco | divisão por flip-flop do comparador |
| Metrônomo / bateria simples | prática | BPM, Compasso, Volume | sample/clique sintetizado |
| Tap tempo global / MIDI clock | sync de delay/LFOs | BPM | infra |
| Divisor A/B, Mute, Buffer | utilitários de pedaleira | — | roteamento |

Não incluídos (por ser mono): auto-pan, ping-pong estéreo, widener. Podem entrar se um dia houver saída estéreo.

### Ordem sugerida de implementação
1. Limiter (também no master) → 2. EQ paramétrico → 3. Looper → 4. Reverb de mola → 5. Tape echo → 6. Anti-microfonia → 7. Preamp/DI de baixo → 8. Simulador de violão → 9. Swell → 10. Shimmer → 11. Harmonizador → 12. Reverse delay → 13. Uni-vibe → 14. Detune → 15. Slicer → 16. Synth de baixo → 17. Envelope filter dedicado → resto.

---

## Fontes

- Hammond 1590BB (dimensões oficiais): https://www.hammfg.com/part/1590bb
- Hammond 1590A datasheet: https://www.mouser.com/datasheet/2/177/1590A-16437.pdf
- Hammond série 1590 (tabela): https://onlinecomponents.com/productfiles/mf-ham/39c-1590.pdf
- Hammond 1590BBS datasheet: https://www.mouser.com/datasheet/2/177/1590BBS-245350.pdf
- RBJ Audio EQ Cookbook (biquads): https://www.w3.org/TR/audio-eq-cookbook/
- Välimäki, Parker, Abel — Parametric Spring Reverberation Effect (JAES 2010): https://www.aes.org/e-lib/browse.cfm?elib=15582
- Electrosmash — Univibe analysis: https://www.electrosmash.com/univibe
- de Cheveigné & Kawahara — YIN pitch estimator (2002): https://doi.org/10.1121/1.1458024
- Google Fonts (SIL Open Font License, embutível): https://fonts.google.com/

Observação: medidas do "compacto de fábrica", duplo e pedal de expressão são aproximações típicas do mercado (±5 mm), suficientes para proporção visual.
