# Drive: overdrive, distorção e fuzz (guitarra e baixo)

Convenções: `fs = 48 kHz`, float, mono. CPU em relação a um núcleo grande de celular médio (~1 GFLOP/s conservador; 1 MFLOP/s ≈ 0,1 %).

## 1. Como os circuitos clássicos soam e por quê (referência histórica)

### 1.1 Overdrive de clipping suave no laço de realimentação (o "overdrive verde" de 1979)
- Topologia: amp-op não inversor com **dois diodos de silício em antiparalelo na realimentação**. O ganho é `1 + (51k + R_drive)/4,7k` → de ~12× (21 dB) a ~118× (41 dB). Como os diodos estão em paralelo com a realimentação, o sinal limpo **sempre soma** ao clipado (a saída nunca fica abaixo de ~1× a entrada): por isso o clipping é "suave" e responde ao toque.
- Na perna de ganho há um capacitor de 47 nF com 4,7 kΩ → **passa-altas em ~720 Hz** no ganho: os graves recebem ganho ~1× e quase não distorcem; só médios/agudos saturam. Esse é o motivo do famoso "mid hump" e do grave "apertado".
- Capacitor de 51 pF na realimentação → passa-baixas que desce com o drive (~5–6 kHz no máximo), amaciando os agudos.
- Depois: passa-baixas passivo em ~720 Hz + controle de tom ativo (shelf de agudos) e volume.
- Variação assimétrica (mods comuns): 2 diodos num sentido e 1 no outro → harmônicos pares, som mais "valvulado".
- Fonte: ElectroSmash — https://www.electrosmash.com/tube-screamer-analysis

### 1.2 Distorção de clipping duro para o terra (o "rato" de 1978 e pedais de distorção laranja)
- Amp-op com ganho muito alto (até ~67 dB), **diodos para o terra depois** do amp-op → clipping duro, simétrico, compressão forte.
- O amp-op antigo (LM308) tem slew-rate baixo (0,3 V/µs), o que suaviza/arredonda as bordas com ganho alto e cria parte do caráter.
- Ganho dependente da frequência: o laço de realimentação tem dois RC que cortam graves (~60 Hz e ~1,5 kHz de "joelho"), resultando em um pico de médios perto de 1 kHz.
- Filtro de tom: passa-baixas de 1ª ordem variável (~475 Hz a ~32 kHz).
- Fontes: https://www.electrosmash.com/proco-rat e https://www.electrosmash.com/posts/boss-ds1-distortion-anaysis/ e https://www.electrosmash.com/mxr-distortion-plus-analysis

### 1.3 Fuzz
- **Fuzz de 2 transistores com realimentação (germânio/silício, 1966)**: impedância de entrada baixa, clipping **assimétrico** (o transistor de saída satura de um lado e corta do outro), "limpa" quando se baixa o volume da guitarra, com bias baixo causa "sputter"/gate (o som corta e engasga no decaimento). Fonte: https://www.electrosmash.com/fuzz-face
- **Fuzz/sustainer de 4 estágios (1969)**: dois estágios de clipping em cascata (clipping suave por diodos em cada estágio, acumulando muito ganho e sustain) e um **tone stack passivo** que mistura um passa-baixas (~400 Hz) com um passa-altas (~1,2 kHz) → **vale de médios** em ~1 kHz no centro do knob. Fonte: https://www.electrosmash.com/posts/big-muff-pi-analysis/
- **Booster de agudos de 1 transistor** (germânio): https://www.electrosmash.com/posts/dallas-rangemaster-analysis/

### 1.4 Baixo
- Distorção no baixo perde peso nos graves: a solução clássica é **blend limpo** (mistura do sinal seco) ou, melhor, **divisão de bandas**: graves abaixo de ~100–250 Hz passam limpos, só a banda de cima é distorcida, e as duas são somadas. Também é comum ter um controle "presença/rosnado" de médios-agudos.
- Pedais de baixo modernos de "pré-amp/drive" (ex.: famílias de pré-amps SansAmp-like, overdrives com blend) usam exatamente isso.

## 2. Algoritmo de DSP

### 2.1 Estrutura geral (um único bloco "Drive" com modelos)
```
x ─► [PA de entrada] ─► [pré-ênfase (EQ antes do clip)] ─► [ganho] ─► ↑N ─► [waveshaper] ─► ↓N ─► [pós-filtro/tom] ─► [nível] ─► y
```
Cada modelo (Overdrive, Distorção, Fuzz, Fuzz-muff) muda: pré-ênfase, função não linear, pós-filtro.

### 2.2 Funções não lineares (waveshapers)
- Suave simétrica: `f(x) = tanh(x)`; alternativa barata `f(x) = x / (1 + |x|)` ou aproximação racional de tanh (Padé 3/2): `x·(27 + x²)/(27 + 9x²)`, saturando em ±1 para |x|>3.
- **Clipping de diodo em realimentação (overdrive)**: aproximação do "sempre soma o limpo":
  `y = x_lin + tanh(g·x_hp)` com `x_lin` = parte de baixa frequência (ganho 1) e `x_hp` = parte passa-altas 720 Hz com ganho `g`. Na prática: `y = x + tanh(g·HP720(x))/g_norm` — preserva graves limpos e satura só médios/agudos.
- Assimétrica (harmônicos pares): `f(x) = tanh(k·(x + b)) − tanh(k·b)` com `b` = 0,1–0,4 (o termo subtraído remove o deslocamento DC). Sempre colocar um PA de DC (~10 Hz) depois.
- Dura (distorção): `f(x) = clamp(x, −1, 1)` com cantos arredondados: `f(x) = x − x³/3` para |x|≤1 e ±2/3 fora (clipping cúbico) — ou diodo exponencial `sign(x)·(1 − e^(−|x|))`.
- Fuzz de transistor: assimetria forte + "gate" dependente do bias: `f(x) = tanh(k·(x + b))` com `b` controlado por "Bias"; quando `b` fica negativo e o nível cai, o sinal corta (sputter). Implementar gate suave: multiplicar por `smoothstep(env, e0, e1)` controlado pelo bias.
- Fuzz de 2 estágios: dois waveshapers suaves em cascata com filtros entre eles (PA 100 Hz, PB 5 kHz) e tone stack "muff" ao final.

### 2.3 Aliasing: oversampling + ADAA
- Um waveshaper gera harmônicos acima de fs/2 que dobram (aliasing) — soa áspero, principalmente em notas agudas com ganho alto.
- **Oversampling** com `juce::dsp::Oversampling<float>` usando filtros **IIR polifásicos half-band** (`filterHalfBandPolyphaseIIR`): latência de poucas amostras (bom para tempo real) e custo baixo. Fatores: 2× para overdrive suave, 4× para distorção/fuzz. 8× não vale o custo no celular.
- **ADAA (anti-aliasing por antiderivada, 1ª ordem)**: `y[n] = (F(x[n]) − F(x[n−1])) / (x[n] − x[n−1])`, com `F` = antiderivada de `f`; se `|x[n] − x[n−1]| < 1e-5`, usar `f((x[n]+x[n−1])/2)`. Para `tanh`: `F(x) = log(cosh(x))` (usar `|x| + log1p(exp(−2|x|)) − log 2` para estabilidade). Para clipping duro: `F(x) = x²/2` se |x|≤1, senão `|x| − 1/2`. ADAA + 2× oversampling ≈ qualidade de 8× sem ADAA. ADAA introduz meio sample de atraso (irrelevante).
- Fontes: Parker, Zavalishin, Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution", DAFx-16: https://dafx.de/paper-archive/details/vem_XXF5qBbfiWOH2RVVAA ; tutorial prático de Jatin Chowdhury: https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html ; Vicanek, "Alias-suppressed distortion": https://www.vicanek.de/articles/AADistortion.pdf

### 2.4 Tom
- Overdrive: PB fixo 720 Hz (1ª ordem) em paralelo com caminho de agudos controlado → equivale a um shelf de agudos: implementar como **high-shelf de 1ª ordem**, frequência 1 kHz, ganho −15 … +6 dB, mapeado do knob "Tom".
- Distorção: PB de 1ª ordem variável, `fc = 20 kHz · (475/20000)^tom` (mapeamento logarítmico 475 Hz–20 kHz; tom=0 escuro).
- Fuzz-muff: `y = (1−t)·PB_408Hz(x) + t·PA_1,2kHz(x)` (filtros de 1ª ordem); com t=0,5 aparece o vale de médios. Opção "Médios" para preencher o vale (peak +0…+8 dB em 800 Hz).

### 2.5 Versão para baixo: blend limpo e divisão de bandas
- **Crossover Linkwitz-Riley de 4ª ordem (LR4)** em `f_x` (80–300 Hz): `low = LP_LR4(x)`, `high = HP_LR4(x)`; a soma `low + high` é passa-tudo (amplitude plana), então ao misturar não há buraco de fase.
- Saída: `y = nível_grave·low + drive(high)·nível_drive + blend_seco·x_alinhado`.
- **Alinhamento de fase** do blend seco: o oversampling IIR adiciona atraso de grupo de poucas amostras e fase não linear. Para o blend direto `seco + distorcido` sem filtro-pente, (a) usar oversampling **FIR de fase linear** e atrasar o seco pela latência reportada (`getLatencyInSamples()`), ou (b) preferir a divisão por bandas — o grave passa limpo e o caminho distorcido só tem conteúdo acima de f_x, onde o desalinhamento de poucas amostras não causa cancelamento audível. Recomendação: (b) como padrão; opção (a) só se houver "blend total".
- Fontes: Linkwitz-Riley — https://www.linkwitzlab.com/filters.htm ; JUCE `dsp::LinkwitzRileyFilter`: https://docs.juce.com/master/classjuce_1_1dsp_1_1LinkwitzRileyFilter.html

### 2.6 Normalização de volume
Aplicar compensação automática aproximada `−0,5·ganho_dB` ao lado do knob "Nível" para que girar o "Drive" não estoure o volume. Saída final com soft-limit (`tanh`) para nunca passar de 0 dBFS.

## Fontes gerais
- Yeh, D. T., *Digital Implementation of Musical Distortion Circuits by Analysis and Simulation*, tese Stanford 2009: https://ccrma.stanford.edu/~dtyeh/papers/DavidYehThesisdoublesided.pdf
- Zölzer, *DAFX*, 2ª ed., cap. 4 (distortion, overdrive, fuzz).
- Pakarinen & Yeh, "A Review of Digital Techniques for Modeling Vacuum-Tube Guitar Amplifiers", Computer Music Journal 33(2), 2009.
- JUCE `dsp::Oversampling`: https://docs.juce.com/master/classjuce_1_1dsp_1_1Oversampling.html

---

## Especificação para implementar

Quatro efeitos no app (nomes genéricos): **Overdrive**, **Distorção**, **Fuzz**, **Drive de Baixo**. Internamente, uma classe `DriveProcessor` com modelo selecionável.

### Overdrive
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Drive | 0 … 10 (mapeia ganho 0 … +40 dB, curva log) | — | 5 |
| Tom | 0 … 10 (high-shelf 1 kHz, −15 … +6 dB) | — | 5 |
| Nível | −24 … +12 | dB | 0 |
| Assimetria | 0 … 100 (b = 0 … 0,4) | % | 20 |
| Grave limpo (frequência do PA do ganho) | 300 … 1000 | Hz | 720 |
```
x ─► PA 20 Hz ─┬─────────────────────────────────────────────┐
               └─► PA(f_grave) ─► ×G ─► ↑2 ─► tanh assim. (ADAA) ─► ↓2 ─► PB(5–12 kHz, cai c/ drive) ─► (+) ─► PA DC 10 Hz ─► high-shelf Tom ─► Nível ─► y
```
Oversampling 2× IIR + ADAA. CPU: ≈ 60–80 FLOPs/amostra base + oversampling (~40) → ≈ 5–6 MFLOP/s ≈ **0,5 %** de um núcleo.

### Distorção
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Ganho | 0 … 10 (0 … +60 dB) | — | 6 |
| Tom (filtro) | 0 … 10 (PB 475 Hz … 20 kHz, log) | — | 6 |
| Nível | −24 … +12 | dB | 0 |
| Clipping | Silício / LED (mais aberto) / Sem diodo (só amp-op) | — | Silício |
```
x ─► PA 60 Hz ─► peak +4 dB @ 1 kHz (Q 0,7) ─► ×G ─► PB slew (~10 kHz, cai c/ ganho) ─► ↑4 ─► clip duro arredondado (ADAA) ─► ↓4 ─► PB Tom ─► PA DC ─► Nível ─► y
```
"LED" = limiar de clip 1,7× maior; "Sem diodo" = só soft-clip tanh (saturação do amp-op). CPU ≈ 8–10 MFLOP/s ≈ **1 %**.

### Fuzz
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Fuzz | 0 … 10 (0 … +50 dB) | — | 7 |
| Tom | 0 … 10 (mistura PB 408 Hz / PA 1,2 kHz) | — | 5 |
| Médios | 0 … 10 (peak 800 Hz, 0 … +8 dB) | — | 0 |
| Bias | 0 … 10 (5 = normal; < 3 gera "engasgo") | — | 5 |
| Modo | Dois transistores (assimétrico, responde ao volume da guitarra) / Sustain (2 estágios em cascata, vale de médios) | — | Sustain |
| Nível | −24 … +12 | dB | 0 |
```
Sustain:  x ─► PA 100 Hz ─► ×G1 ─► ↑4 ─► tanh ─► PB 5 kHz ─► PA 100 Hz ─► ×G2 ─► tanh ─► ↓4 ─► tone stack (PB408 / PA1k2) ─► Médios ─► Nível ─► y
Dois trans.: x ─► PA 50 Hz ─► ×G ─► ↑4 ─► tanh(k(x+b(Bias))) − tanh(kb) ─► gate suave(Bias) ─► ↓4 ─► PB 6 kHz ─► PA DC ─► Tom ─► Nível ─► y
```
CPU ≈ 10–14 MFLOP/s ≈ **1–1,5 %**.

### Drive de Baixo
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Drive | 0 … 10 (0 … +45 dB) | — | 5 |
| Corte de graves (crossover) | 60 … 300 | Hz | 150 |
| Graves limpos (nível) | −inf … +6 | dB | 0 |
| Blend (sinal seco inteiro) | 0 … 100 | % | 0 |
| Rosnado (peak 1,5 kHz) | −6 … +12 | dB | +3 |
| Tom | 0 … 10 (PB 1,5 … 12 kHz) | — | 6 |
| Nível | −24 … +12 | dB | 0 |
| Modelo | Overdrive / Distorção / Fuzz (reusa os modelos acima no caminho de agudos) | — | Overdrive |
```
x ─► PA 20 Hz ─┬─► LR4 PB(fx) ───────────────────────────────────────────► ×Graves ──┐
               ├─► LR4 PA(fx) ─► ×G ─► ↑4 ─► waveshaper ─► ↓4 ─► Rosnado ─► Tom ─────►(+) ─► Nível ─► y
               └─► atraso = latência do oversampling (só se Blend > 0) ─► ×Blend ─────┘
```
Regra: o PA de entrada nunca acima de 25 Hz (preservar B0 = 30,87 Hz). CPU ≈ 12–15 MFLOP/s ≈ **1,5 %**.

### Requisitos comuns
- Todos os parâmetros suavizados (`SmoothedValue`, 20–50 ms); recalcular coeficientes de filtro no máximo uma vez por bloco.
- Reportar latência total ao host/cadeia (somatório do oversampling) — com IIR half-band 4× fica em ~2–4 amostras a 48 kHz.
- Limite de saída `tanh` suave a −0,3 dBFS.
- Teste objetivo: seno 1 kHz e 3 kHz com ganho máximo; medir componentes aliasadas < −60 dB em relação à fundamental.
