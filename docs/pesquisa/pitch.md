# Pitch: oitavador, pitch shifter de baixa latência e afinador

Convenções: `fs = 48 kHz`, float, mono. CPU relativa a um núcleo grande de celular médio (~1 GFLOP/s; 1 MFLOP/s ≈ 0,1 %).

Frequências de referência (A4 = 440 Hz, `f = 440·2^((n−69)/12)`):

| Instrumento | Cordas (afinação padrão) |
|---|---|
| Guitarra 6 | E2 82,41 · A2 110,00 · D3 146,83 · G3 196,00 · B3 246,94 · E4 329,63 Hz |
| Guitarra 7 | + B1 61,74 Hz |
| Baixo 4 | E1 41,20 · A1 55,00 · D2 73,42 · G2 98,00 Hz |
| Baixo 5 | **B0 30,87** · E1 41,20 · A1 55,00 · D2 73,42 · G2 98,00 Hz |
| Baixo 6 | + C3 130,81 Hz |

Faixa útil de fundamentais: ~27 Hz (B0 afinado meio tom abaixo = A#0 29,14 Hz, com folga) até ~1,4 kHz (E6, casa 24 da corda Mi aguda = 1318,5 Hz).

## 1. Oitavador

### 1.1 Referências (histórico)
- **Oitava abaixo analógica (monofônica)**, anos 70–80: o sinal é filtrado (passa-baixas forte para isolar a fundamental), transformado em onda quadrada (comparador/Schmitt trigger) e dividido por 2 num **flip-flop** → quadrada em f/2 (e f/4 para "duas oitavas abaixo"), cuja amplitude é controlada pelo envelope da entrada (e muitas vezes multiplicada pelo sinal filtrado, deixando o timbre menos "sintético"). Só funciona com **uma nota por vez**; acordes geram "glitch". Latência praticamente zero, som "gordo" e característico. Ver também: Esqueda, Lähdeoja, Välimäki, "Real-Time Guitar Synthesizer/Sub-octave Generator", SMC 2018 (erros de oitava e latência dos rastreadores analógicos): https://acris.aalto.fi/ws/portalfiles/portal/30348260/Esqueda2018_Guitar_synth_SMC18.pdf
- **Oitava acima analógica**: retificação de onda completa (`|x|` dobra a frequência da fundamental), comum em fuzz "octavia". Funciona melhor nas casas altas, com o captador do braço.
- **Oitavadores polifônicos digitais** (anos 2000+): banco de filtros ou FFT, cada banda processada independentemente → acordes funcionam.

### 1.2 Oitavador polifônico simples por banco de filtros (recomendado para o MVP)
Ideia (dissertação de Aalto orientada por V. Välimäki, "Real-time polyphonic octave doubling for the guitar": https://aaltodoc.aalto.fi/items/6fd2cfc9-db61-4b0a-b11f-ea8c2925509f): dividir o sinal em sub-bandas estreitas; em cada banda há (aproximadamente) um só parcial, então dá para dobrar/dividir a **fase instantânea** da banda sem estimar pitch.

1. Banco de `K` filtros passa-faixa **complexos** (geram sinal analítico `z_k = a_k·e^{jφ_k}` direto): passa-baixas protótipo de 2ª ordem modulado para `f_k`. Espaçamento logarítmico, 3–4 bandas por oitava (guitarra 80 Hz–5 kHz ≈ 6 oitavas → 20–24 bandas; baixo 30 Hz–2 kHz ≈ 6 oitavas). Filtro complexo de 1 polo por banda: `z_k[n] = (1−r)·x[n] + r·e^{jω_k}·z_k[n−1]` (barato; 2–3 em cascata para mais seletividade).
2. **Oitava acima** por banda: `u_k = z_k² / max(|z_k|, ε)` → mesma amplitude, fase `2φ_k` (frequência dobrada). Não precisa de desembrulhar fase.
3. **Oitava abaixo** por banda: `d_k = |z_k|·e^{j·φ_k/2}` com `φ_k` **desembrulhado** (acumular a diferença de fase entre amostras: `Δφ = arg(z_k[n]·conj(z_k[n−1]))`, `ψ_k += Δφ/2`, `d_k = |z_k|·e^{jψ_k}`). Ambiguidade de sinal da raiz não importa porque o ψ é acumulado continuamente.
4. Saída: `y = seco·x + sub·Re(Σ d_k)·c_d + cima·Re(Σ u_k)·c_u`, com `c` normalizando o ganho do banco. Passa-baixas de 1–2 kHz no sinal de oitava abaixo (fica mais "orgânico"), passa-altas no de cima.
- Latência: só o atraso de grupo dos filtros (alguns ms nas bandas graves; ~10 ms na banda de 30 Hz) — muito menor que pitch shift por FFT.
- Artefatos: batimentos quando dois parciais caem na mesma banda (aumentar bandas reduz), leve "chorus" nas transições.
- Alternativa mais barata com mesma ideia: banco real + transformada de Hilbert por banda (par de passa-tudo de 90°).

### 1.3 Oitavador monofônico "clássico" (modo vintage)
```
x ─► PB 2ª ordem (guitarra 400 Hz / baixo 200 Hz) ─► Schmitt trigger (histerese 5 % do envelope) ─► flip-flop ÷2 (e ÷4) ─► quadrada ±1
                                                                                                         │
x ─► envelope (ataque 2 ms, release 50 ms) ──────────────────────────────────────────────────────────► (×) ─► PB 1 kHz ─► ×nível ─► soma
```
- Opção "senoidal": multiplicar a quadrada ÷2 pelo sinal PB (em vez do envelope) → oitava abaixo com timbre próximo do original.
- Oitava acima vintage: `|x_hp|` − média (PA DC) após um PA de 200 Hz.

### 1.4 Por pitch shift
Para intervalos diferentes de oitava ou quando se quer timbre mais natural (formantes mais preservados), usar o pitch shifter da seção 2 com razão 0,5 ou 2. Custa mais latência (ver abaixo) — por isso o oitavador por banco é o padrão.

## 2. Pitch shifter de baixa latência

### 2.1 Opções
| Método | Polifônico | Latência típica | Qualidade | CPU |
|---|---|---|---|---|
| Granular no tempo ("cabeça rotativa": 2 leituras de uma linha de atraso com velocidade `1−ρ` e crossfade) | sim | metade da janela: 10–25 ms | "trêmulo"/chorus de grão, ok para ±5 semitons | muito baixo |
| PSOLA (síncrono ao pitch, precisa detectar pitch) | não (mono) | ~2 períodos: guitarra 5–25 ms, baixo grave até ~65 ms | ótima em notas isoladas | baixo/médio |
| Phase vocoder (FFT 2048–4096, com bloqueio de fase) | sim | 45–90 ms | boa, "fásica" sem cuidados | alto |
| Banco de filtros com fase instantânea (só razões inteiras/oitavas) | sim | 2–10 ms | boa para oitavas | médio |

Para "pedal" (whammy/harmonizer) a latência abaixo de ~10–15 ms é crítica. Recomendação MVP: **granular no tempo com janela adaptativa** (polifônico, simples), com modo PSOLA para notas isoladas no futuro.

### 2.2 Granular no tempo (delay-line com duas cabeças)
- Linha de atraso; duas cabeças de leitura com atraso `d_i(t)` que varia como dente-de-serra: `d(t) = W·frac(φ)`, `φ += (1 − ρ)/(W·fs)` por amostra (ρ = razão de pitch = `2^(semitons/12)`; ρ > 1 → atraso diminui).
- Cabeça 2 defasada de meio ciclo; ganhos por janela `w(φ) = sin²(πφ)` (soma constante 1).
- Janela `W`: 20–50 ms. Para baixo, janela ≥ 2 períodos da nota mais grave (B0: 32 ms → W ≈ 60 ms) para não modular a fundamental — por isso, no baixo, preferir o oitavador por banco para oitava abaixo.
- Melhoria: escolher o ponto de crossfade por **correlação** (alinhar a nova cabeça com a fase da antiga, buscando o máximo de correlação numa faixa ±período) — reduz bastante o "flutter". Ver Zölzer, *DAFX*, cap. 6 (pitch shifting por delay-line e por PSOLA), e Dattorro, "Effect Design Part 2" (seção de pitch shift): https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf
- Latência efetiva ≈ W/2 em média.

### 2.3 Harmonizador (futuro)
Pitch shift por intervalo inteligente (escala/tom) precisa do detector de pitch abaixo + PSOLA: fora do MVP.

## 3. Afinador

### 3.1 YIN (de Cheveigné & Kawahara, 2002)
1. Função diferença: `d(τ) = Σ_{j=0}^{W−1} (x_j − x_{j+τ})²`.
2. Diferença normalizada pela média cumulativa: `d'(0) = 1`, `d'(τ) = d(τ) / [(1/τ)·Σ_{j=1}^{τ} d(j)]`.
3. Limiar absoluto: menor τ com `d'(τ) < θ` (θ = 0,10–0,15), seguir até o mínimo local; se nenhum, pegar o mínimo global (e marcar baixa confiança).
4. Interpolação parabólica em torno de τ: `τ* = τ + (d'(τ−1) − d'(τ+1)) / (2·(d'(τ−1) − 2d'(τ) + d'(τ+1)))`.
5. `f0 = fs/τ*`; confiança = `1 − d'(τ)`.
Fonte: https://audition.ens.fr/adc/pdf/2002_JASA_YIN.pdf

### 3.2 MPM — McLeod Pitch Method (2005)
- NSDF: `n(τ) = 2·r(τ) / m(τ)`, `r(τ) = Σ x_j x_{j+τ}`, `m(τ) = Σ (x_j² + x_{j+τ}²)`.
- Encontrar os "picos-chave" (máximo entre cada cruzamento positivo de zero); escolher o primeiro pico ≥ `k·n_max` (k = 0,9–0,93); interpolação parabólica.
- Mais robusto que YIN contra erros de oitava em sinais com fundamental fraca e responde mais rápido (precisa de menos períodos). Fonte: McLeod & Wyvill, "A Smarter Way to Find Pitch", ICMC 2005: https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/A_Smarter_Way_to_Find_Pitch.pdf ; implementação de referência (MIT) em TypeScript: https://github.com/ianprime0509/pitchy

**Recomendação**: MPM como principal (melhor com o B0 do baixo, cuja fundamental é fraca — o 2º harmônico costuma ser mais forte e YIN com limiar mal ajustado pode dar uma oitava acima); YIN como alternativa de teste.

### 3.3 Dimensionamento para B0 = 30,87 Hz
- Período de B0: 32,4 ms. Para margem até 25 Hz: `τ_max = 40 ms`. Janela de integração ≥ 2 períodos → `W ≈ 64–80 ms`. Buffer de análise ≈ `W + τ_max` ≈ 110–120 ms.
- **Decimar** antes: PB anti-aliasing (biquad 2× em cascata, fc 1,5 kHz) e decimar por 4 → `fs' = 12 kHz` (cobre até ~1,5 kHz de fundamental, que é suficiente). Em 12 kHz: `τ_max = 480`, `W = 1024`, buffer = 2048 amostras (~170 ms com sobreposição). Resolução: interpolação parabólica dá erro < 1 cent mesmo em 12 kHz para τ grande; para notas agudas (τ pequeno, ~10 amostras a 1,3 kHz), usar `fs'` = 24 kHz no modo guitarra ou refinar com interpolação de 2ª ordem no NSDF calculado em 48 kHz numa janela curta ao redor do candidato.
- Calcular `r(τ)` por **FFT** (autocorrelação via FFT de 4096 em 12 kHz) a cada **~20–25 ms** (hop) — atualização de tela a 40–50 Hz é suficiente.
- Rodar o afinador **fora do thread de áudio** de preferência: o callback copia amostras decimadas num FIFO lock-free (`juce::AbstractFifo`), e uma thread de análise (ou timer de UI) calcula o pitch.
- Suavização: mediana de 3–5 estimativas + média exponencial dos cents; ignorar quadros com nível RMS < −50 dBFS ou confiança < 0,8.
- Modo "mudo" (o afinador corta a saída enquanto aberto) ou "monitor".

### 3.4 Conversão para nota e cents
```
n      = 69 + 12·log2(f0 / A_ref)        (A_ref = 440 Hz por padrão, ajustável 430–450)
nota   = round(n)                         nome = ["Dó","Dó#","Ré","Ré#","Mi","Fá","Fá#","Sol","Sol#","Lá","Lá#","Si"][nota mod 12], oitava = floor(nota/12) − 1
cents  = 100·(n − nota)
```
(Nomes em português, conforme o padrão do usuário; opção de exibir letras C–B.) Indicador "afinado" quando |cents| < 2 por ≥ 300 ms. Modo "corda": no preset Baixo 5, travar o alvo na corda mais próxima da tabela do topo.

## Fontes
- de Cheveigné & Kawahara, "YIN, a fundamental frequency estimator for speech and music", JASA 111(4), 2002: https://audition.ens.fr/adc/pdf/2002_JASA_YIN.pdf
- McLeod & Wyvill, "A Smarter Way to Find Pitch", ICMC 2005: https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/A_Smarter_Way_to_Find_Pitch.pdf ; tese de McLeod: https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/Philip_McLeod_PhD.pdf
- "Real-time polyphonic octave doubling for the guitar", dissertação, Aalto University: https://aaltodoc.aalto.fi/items/6fd2cfc9-db61-4b0a-b11f-ea8c2925509f
- Esqueda, Lähdeoja, Välimäki, SMC 2018 (sub-oitava em tempo real): https://acris.aalto.fi/ws/portalfiles/portal/30348260/Esqueda2018_Guitar_synth_SMC18.pdf
- Zölzer, *DAFX*, 2ª ed., cap. 6–7 (time-segment processing, pitch shifting, PSOLA, phase vocoder).
- Dattorro, "Effect Design Part 2", JAES 1997: https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf

---

## Especificação para implementar

### Oitavador
| Parâmetro | Faixa | Unidade | Padrão guitarra | Padrão baixo |
|---|---|---|---|---|
| Modo | Polifônico / Vintage (mono) | — | Polifônico | Polifônico |
| Oitava abaixo (nível) | −inf … +6 | dB | −3 | 0 |
| Duas oitavas abaixo (só Vintage) | −inf … +6 | dB | −inf | −inf |
| Oitava acima (nível) | −inf … +6 | dB | −inf | −inf |
| Seco (nível) | −inf … +6 | dB | 0 | 0 |
| Tom do sub (PB) | 200 … 4000 | Hz | 1500 | 800 |
| Faixa de entrada | Guitarra (80 Hz–5 kHz) / Baixo (30 Hz–2 kHz) | — | Guitarra | Baixo |

Diagrama (polifônico):
```
         ┌─► banda 1 (filtro complexo f1) ─► z1 ─┬─► |z|·e^{jψ/2} (desembrulhado) ─┐
x ──┬────┼─► banda 2 …                           ├─► z²/|z| ───────────────────────┤ Σ Re ─► PB tom ─► ×sub ──┐
    │    └─► banda K (K ≈ 20–24)                 │                                                    ×cima ──┤
    └──────────────────────────────────────────────────────────── atraso de alinhamento (opcional, ~2 ms) ×seco ─(+)─► y
```
Fórmulas: filtro complexo `z[n] = (1−r)x[n] + r·e^{jω_k}z[n−1]` (r de largura de banda ≈ 1/4 oitava), `Δφ = atan2(Im(z·z̄_prev), Re(z·z̄_prev))`, `ψ += Δφ/2`.
CPU: por banda ≈ 3 filtros complexos em cascata (≈ 3×8 FLOPs) + magnitude/atan2/sincos aproximados (≈ 30) ≈ 55 FLOPs; 24 bandas ≈ 1 300 FLOPs/amostra ≈ 63 MFLOP/s ≈ **6 %** de um núcleo. É o bloco mais caro do MVP — otimizar com NEON (4 bandas por vez) e aproximações polinomiais de atan2/sincos, ou rodar o banco a 24 kHz (decimar ×2; sub-oitava não precisa de agudos) → ≈ **3 %**. Modo Vintage ≈ 25 FLOPs/amostra ≈ **< 0,2 %**.

### Pitch Shifter
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Intervalo | −24 … +24 | semitons | −12 |
| Ajuste fino | −50 … +50 | cents | 0 |
| Janela (latência) | 10 … 60 | ms | 30 (baixo 50) |
| Seco | −inf … +6 | dB | 0 |
| Efeito | −inf … +6 | dB | 0 |
| Alinhamento por correlação | Ligado / Desligado | — | Ligado |

```
x ─► linha de atraso (≥ 120 ms) ─┬─► cabeça A: atraso dA(φ) ─► ×sin²(πφ) ──────┐
                                 └─► cabeça B: atraso dB(φ+½) ─► ×sin²(π(φ+½)) ─(+)─► ×efeito ─┐
x ─────────────────────────────────────────────────────────────────────────────────── ×seco ──(+)─► y
φ += (1 − ρ)/(W·fs),  ρ = 2^((semitons + cents/100)/12),  d = W·frac(φ) (+ deslocamento por correlação no reinício)
```
CPU: 2 leituras Hermite + janelas ≈ 40 FLOPs/amostra; correlação no reinício de cada cabeça (busca ±5 ms em 4 ms de janela, decimada) ≈ +30 FLOPs/amostra médios → ≈ **0,4 %**.

### Afinador
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Referência (Lá4) | 430 … 450 | Hz | 440 |
| Instrumento | Guitarra 6 / Guitarra 7 / Baixo 4 / Baixo 5 / Baixo 6 / Cromático | — | Cromático |
| Saída durante afinação | Mudo / Passar sinal | — | Mudo |
| Notação | Dó-Ré-Mi / C-D-E | — | Dó-Ré-Mi |
| Faixa de detecção | 25 … 1400 | Hz | fixa |
| Limiar de sinal | −60 … −30 | dBFS | −50 |
| Precisão exibida | 0,1 | cent | — |

```
áudio (thread RT) ─► PB 1,5 kHz (2 biquads) ─► ↓4 (12 kHz) ─► FIFO lock-free ─► [thread de análise a cada 20 ms]
     ─► janela 2048 ─► NSDF via FFT 4096 (MPM) ─► picos-chave, k = 0,93 ─► parabólica ─► f0 ─► mediana(5) ─► nota/cents ─► UI (40–50 Hz)
```
CPU: FFT 4096 direta + inversa a cada 20 ms (~2 × 250 k FLOPs) ≈ 25 MFLOP/s na thread de análise ≈ **2–2,5 %** quando o afinador está aberto; **0 %** fechado (decimação só roda com afinador ativo). Com hop de 40 ms, metade.

Testes obrigatórios: senos e dente-de-serra sintéticos em B0 (30,87 Hz) com fundamental atenuada −20 dB em relação ao 2º harmônico → deve reportar B0 (não B1); E4 e E6; erro < 1 cent em regime; tempo até primeira leitura estável < 250 ms para B0.
