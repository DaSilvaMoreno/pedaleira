# Modulação: chorus, flanger, phaser, tremolo

Convenções: `fs = 48 kHz`, float. Entrada mono; chorus/flanger/phaser podem ter saída estéreo opcional. CPU relativa a um núcleo grande de celular médio (~1 GFLOP/s; 1 MFLOP/s ≈ 0,1 %).

## 1. Referências de circuito (histórico)

- **Chorus analógico de BBD** (o chorus compacto azul de 1979): o sinal passa por pré-ênfase, filtro anti-aliasing, uma linha de atraso analógica BBD (MN3007, 1024 estágios) com clock modulado por um LFO triangular, filtro de reconstrução e de-ênfase, e é somado com o seco 50/50. A resposta do caminho molhado fica entre ~48 Hz e ~6,6 kHz — o molhado é **escuro**, e é isso que deixa o chorus "quente". Controles: só *Rate* e *Depth*. Fonte: https://www.electrosmash.com/boss-ce-2-analysis
- **Chorus para baixo**: mesmo princípio, mas o caminho molhado tem **corte de graves** (os graves ficam secos/mono), senão a fundamental do baixo fica "balançando" e perde firmeza.
- **Flanger**: atraso mais curto (≈0,5–10 ms), com **realimentação** (feedback) que acentua os picos do filtro-pente → som "jato". Também baseado em BBD nos pedais.
- **Phaser de 4 estágios** (o laranja de 1974): 4 filtros passa-tudo de 1ª ordem com JFETs como resistores variáveis, LFO lento; somar com o seco gera **2 notches** que se movem. Versão posterior adiciona realimentação (mais "ressonante"). Fonte: https://www.electrosmash.com/mxr-phase90
- **Tremolo**: variação periódica da amplitude. Óptico (LDR + lâmpada/LED: forma de onda arredondada e assimétrica), ou "bias" de válvula. O "tremolo harmônico" divide em graves/agudos e modula cada banda com fase oposta (mais complexo, opcional).

## 2. Algoritmos

### 2.1 Linha de atraso fracionária (chorus/flanger)
- Buffer circular com tamanho potência de 2 (ex.: 2048 amostras = 42 ms a 48 kHz), índice com máscara.
- Leitura fracionária: **interpolação cúbica de Hermite (4 pontos)** para chorus (bom compromisso) — ou linear para economizar. Para flanger com atraso muito curto, Hermite evita o "abafamento" que a linear causa com modulação.
  Hermite: `c0 = x0; c1 = 0,5(x1 − x−1); c2 = x−1 − 2,5x0 + 2x1 − 0,5x2; c3 = 0,5(x2 − x−1) + 1,5(x0 − x1); y = ((c3·t + c2)·t + c1)·t + c0`.
- Atraso modulado: `d[n] = d0 + profundidade · lfo[n]` (em amostras), com `lfo ∈ [−1, 1]`.

### 2.2 LFO
- Fase acumulada `φ += f/fs`, `φ −= floor(φ)`.
- Formas: senoidal, triangular (`4|φ−0,5| − 1`), "triangular arredondada" (triangular passada por `sin(π/2·tri)`), quadrada suavizada (para tremolo: `tanh(k·sin)` com k = 1…10).
- Para estéreo: LFO do canal direito com defasagem de 90° (chorus) ou 180°.
- Opção de sincronizar com BPM (tap tempo global): `f = BPM/60 · divisão`.

### 2.3 Chorus
```
x ─┬─► pré-filtro molhado (PA 80 Hz guitarra / PA 150–250 Hz baixo; PB 6,5 kHz) ─► atraso(d0 + D·lfo) ─► "sabor BBD" (saturação leve + PB 6 kHz) ─► ×wet ─┐
   └──────────────────────────────────────────────────────────────────────────────────────────────────────────────────────►(+)─► y
```
- d0 ≈ 7–12 ms, profundidade ±1…±5 ms, rate 0,1–5 Hz.
- "Sabor BBD" opcional: `tanh(1,5·x)/1,5` leve + ruído de fundo desprezível (não adicionar ruído no MVP).
- Estéreo: canal E = seco + molhado(LFO 0°), canal D = seco + molhado(LFO 90°) ou seco − molhado (mais largo).
- Chorus de 2–3 vozes (opcional "Ensemble"): 3 linhas com LFOs defasados 120°, d0 diferentes.

### 2.4 Flanger
```
x ─►(+)─► atraso(d0 + D·lfo) ─┬─► ×wet ─►(+)─► y
     ▲                        │          ▲
     └──── ×fb (−0,95…+0,95) ◄┘   x ─► ×dry
```
- d0 ≈ 0,3–1 ms, varredura até ~8 ms; feedback positivo = picos em múltiplos de 1/d; negativo = picos em múltiplos ímpares de 1/(2d) (som mais "oco").
- Para estabilidade com feedback alto: PB de 1ª ordem (~8 kHz) e `tanh` suave dentro do laço.
- Modo "manual" (LFO parado, posição fixa) para efeito de pente estático.
- Fonte: Smith, *Physical Audio Signal Processing* (CCRMA), Flanging: https://ccrma.stanford.edu/~jos/pasp/Flanging.html

### 2.5 Phaser
- Passa-tudo de 1ª ordem: `H(z) = (a + z⁻¹)/(1 + a·z⁻¹)`, com `a = (tan(πfc/fs) − 1)/(tan(πfc/fs) + 1)`. Implementação: `y = a·x + s; s = x − a·y`.
- `fc` modulada exponencialmente (soa mais musical): `fc = fmin · (fmax/fmin)^((lfo+1)/2)`, fmin ≈ 200 Hz, fmax ≈ 2–4 kHz.
- Nº de estágios: 4 (2 notches) padrão; 2, 6, 8 opcionais. Cada 2 estágios = 1 notch.
- Realimentação: saída do último estágio × fb (0…0,9) somada à entrada.
- Mistura 50/50 com o seco (é a mistura que cria os notches).
- Calcular `a` (tan) a cada 16–32 amostras e interpolar, ou usar aproximação polinomial de tan.
- Fonte: Smith, PASP, Phasing: https://ccrma.stanford.edu/~jos/pasp/Phasing_First_Order_Allpass_Filters.html ; ElectroSmash (link acima).

### 2.6 Tremolo
- `y = x · (1 − profundidade · (1 − m)/2 )` com `m = forma(lfo) ∈ [−1, 1]` → ganho varia entre `1 − prof` e 1.
- Formas: senoidal, triangular, quadrada suavizada (k ajustável), "óptico" (envelope da lâmpada: subida rápida ~5 ms, descida lenta ~30 ms aplicada à quadrada).
- Modo "harmônico" (opcional): crossover LR2 em ~800 Hz; graves com `m`, agudos com `−m`.
- Modo "pan" (estéreo): ganho E = (1+m)/2, D = (1−m)/2 com lei de potência constante.

### Fontes gerais
- Zölzer, *DAFX*, 2ª ed., cap. 2–3 (filtros e efeitos de atraso modulado).
- Dattorro, "Effect Design Part 2: Delay-Line Modulation and Chorus", JAES 1997: https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf
- Reiss & McPherson, *Audio Effects*, cap. 2–5.
- JUCE `dsp::Chorus`, `dsp::Phaser`, `dsp::DelayLine` (interpolação Lagrange3rd): https://docs.juce.com/master/classjuce_1_1dsp_1_1DelayLine.html

---

## Especificação para implementar

### Chorus
| Parâmetro | Faixa | Unidade | Padrão guitarra | Padrão baixo |
|---|---|---|---|---|
| Velocidade | 0,05 … 5 | Hz | 0,8 | 0,6 |
| Profundidade | 0 … 100 (±0 … ±5 ms) | % | 50 | 40 |
| Atraso base | 3 … 20 | ms | 8 | 10 |
| Mistura | 0 … 100 | % | 50 | 50 |
| Tom do molhado (PB) | 2 … 12 | kHz | 6,5 | 5 |
| Corte de graves do molhado (PA) | 20 … 400 | Hz | 80 | 200 |
| Vozes | 1 / 2 / 3 | — | 1 | 1 |
| Estéreo | Mono / Estéreo | — | Estéreo | Mono |

CPU (1 voz, Hermite, 2 filtros, estéreo): ≈ 40 FLOPs/amostra ≈ 2 MFLOP/s ≈ **0,2 %**; 3 vozes ≈ 0,5 %. Memória: 2 × 4096 floats.

### Flanger
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Velocidade | 0,02 … 5 | Hz | 0,3 |
| Profundidade | 0 … 100 | % | 70 |
| Atraso mínimo ("Manual") | 0,1 … 5 | ms | 1 |
| Realimentação | −95 … +95 | % | 50 |
| Mistura | 0 … 100 | % | 50 |
| Corte de graves do molhado | 20 … 400 | Hz | 20 (baixo: 150) |

Diagrama: ver 2.4. CPU ≈ 35 FLOPs/amostra ≈ **0,2 %**.

### Phaser
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Velocidade | 0,05 … 8 | Hz | 0,5 |
| Profundidade | 0 … 100 (varredura fmin…fmax) | % | 80 |
| Estágios | 2 / 4 / 6 / 8 | — | 4 |
| Realimentação (ressonância) | 0 … 90 | % | 30 |
| Frequência central | 200 … 2000 | Hz | 700 |
| Mistura | 0 … 100 | % | 50 |
```
x ─┬─►(+)─► AP1 ─► AP2 ─► AP3 ─► AP4 ─┬─► ×0,5 ─►(+)─► y
   │   ▲                              │          ▲
   │   └──────── ×fb ◄────────────────┘          │
   └──────────────────────────────── ×0,5 ───────┘
        (coeficiente a de todos os AP vem de fc(LFO), atualizado a cada 16 amostras)
```
CPU (4 estágios) ≈ 25 FLOPs/amostra + tan a cada 16 ≈ **0,15 %**.

### Tremolo
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Velocidade | 0,5 … 15 (ou divisão do tempo) | Hz | 5 |
| Profundidade | 0 … 100 | % | 60 |
| Forma | Senoidal / Triangular / Quadrada / Óptico | — | Óptico |
| Suavidade (quadrada) | 0 … 100 | % | 50 |
| Modo | Amplitude / Harmônico / Pan (estéreo) | — | Amplitude |
| Sincronia com tempo | Desligado / 1/4 / 1/8 / 1/8 pontuada / 1/16 / tercina | — | Desligado |

```
LFO ─► forma ─► (envelope óptico) ─► g = 1 − prof·(1−m)/2 ─┐
x ──────────────────────────────────────────────────────── (×) ─► y
```
CPU ≈ 10 FLOPs/amostra ≈ **< 0,1 %** (harmônico ≈ 0,15 %).

### Requisitos comuns
- Fase do LFO reinicia ao ligar o efeito (opcional) e é compartilhável com o relógio global de tempo (tap tempo).
- Suavizar profundidade e atraso base (o atraso com rampa ≥ 50 ms para não causar "pitch bend" audível).
- Bypass com crossfade de 10–20 ms; ao desligar, o chorus/flanger esvaziam a cauda (não cortar).
