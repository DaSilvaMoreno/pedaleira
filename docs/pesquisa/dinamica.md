# Dinâmica: noise gate e compressor

Convenções usadas em todos os documentos desta pasta: taxa de amostragem de referência `fs = 48 kHz`, blocos de 64–256 amostras, processamento em `float` (32 bits), mono (a guitarra/baixo entram em mono; só reverb/chorus podem abrir para estéreo). Estimativas de CPU são para um núcleo "grande" de celular médio (ARM Cortex-A76/A78 ou Apple série A), onde ~1 GFLOP/s sustentado é uma referência conservadora; 1 MFLOP/s ≈ 0,1 % de um núcleo.

---

## 1. Noise gate

### Por que existe em pedaleira
Com ganho alto (drive/amp), o ruído de captador (60 Hz da rede, chiado) é amplificado. O gate fecha o sinal quando a nota acaba. Em pedais clássicos de mercado o gate é colocado **antes** do drive (detecta sinal limpo, mais fácil) ou em configuração "loop": a **detecção** é feita no sinal limpo da entrada e a **atenuação** é aplicada **depois** do drive/amp — essa é a forma mais eficiente, porque o detector vê as dinâmicas reais da palhetada e o corte remove também o chiado gerado pelo próprio drive.

### Algoritmo
1. **Detector de envelope** em nível RMS ou de pico com retenção:
   - Pico: `env[n] = max(|x[n]|, env[n-1] * r)` com `r = exp(-1/(τ_rel·fs))`.
   - Para robustez, usar um filtro passa-altas de ~80 Hz (guitarra) / ~30 Hz (baixo) no sinal de detecção para ignorar zumbido de 50/60 Hz e "ronco" de cabo — no baixo o PA tem que ficar abaixo de B0 (30,87 Hz), então usar 20 Hz.
2. **Histerese**: abre quando `env > limiar_abre`, fecha quando `env < limiar_fecha = limiar_abre − histerese_dB`. Evita "chattering" (abre/fecha rápido em notas decaindo).
3. **Hold**: após cair abaixo do limiar de fechamento, espera `hold` ms antes de começar a fechar.
4. **Rampas de ganho** (ataque e release) suaves em dB ou linear com suavização de 1ª ordem:
   `g[n] = alvo + (g[n-1] − alvo)·c`, `c = exp(-1/(τ·fs))` (τ = ataque se abrindo, release se fechando).
5. **Profundidade (range)**: o ganho fechado não é zero, é `10^(−range/20)`. Range de 40–90 dB; 90 dB ≈ mudo.

Variação "redutor de ruído" (expansor descendente): em vez de liga/desliga, aplica razão de expansão 1:2 a 1:4 abaixo do limiar — soa mais natural em sons limpos. Pode ser um modo do mesmo bloco.

### Fontes
- Giannoulis, Massberg, Reiss, "Digital Dynamic Range Compressor Design — A Tutorial and Analysis", JAES 2012 (detectores de envelope e suavização; vale também para gate/expansor): https://www.eecs.qmul.ac.uk/~josh/documents/2012/GiannoulisMassbergReiss-dynamicrangecompression-JAES2012.pdf
- Zölzer (ed.), *DAFX — Digital Audio Effects*, 2ª ed., cap. 4 "Nonlinear processing / Dynamics processing" (Wiley, 2011).
- Referência histórica: pedais de supressão de ruído com detecção na entrada e atenuação no loop (ex.: famílias "NS"/"Decimator" de mercado) — apenas como conceito, sem nomes no app.

---

## 2. Compressor

### Referências de circuito (histórico)
- **Compressor de pedal com OTA** (ex.: o clássico de 1972 analisado pela ElectroSmash): um detector de envelope retificado controla a transcondutância de um OTA (CA3080). Características sonoras: ataque **rápido e fixo**, release relativamente longo, joelho duro, muito "squash" e sustain, leve perda de agudos ("tom de country/chicken picking"). Os controles são só *Sensibilidade* (quanto comprime) e *Saída*. https://www.electrosmash.com/mxr-dyna-comp-analysis
- **Compressor óptico** (LDR + LED, comum em pedais de baixo e "studio-style"): ataque ~10 ms, release dependente do programa (rápido primeiro, lento depois: duas constantes de tempo), joelho macio, soa transparente. Muito usado no baixo.
- **Compressor VCA "estúdio"** (feedforward, joelho ajustável, ataque/release independentes) — o modelo mais flexível e o mais simples de implementar digitalmente.
- **Baixo**: compressão costuma ser mais suave (razão 3:1–6:1), ataque um pouco mais lento (10–30 ms) para deixar passar o transiente do slap/palhetada, e é muito comum **blend (paralelo)** — "compressão New York". Também é comum o detector ignorar o grave profundo (sidechain com PA de ~60–100 Hz opcional) para que as notas graves (B0/E1) não "bombeiem" o compressor.

### Algoritmo (feedforward, domínio log — Giannoulis et al. 2012)
1. Nível de entrada em dB: `xG = 20·log10(|x| + 1e-9)`. (Para detecção RMS: média quadrática com janela ~5–10 ms antes do log.)
2. **Curva estática com joelho macio** (T = limiar, R = razão, W = largura do joelho):
   - se `2(xG−T) < −W`: `yG = xG`
   - se `|2(xG−T)| ≤ W`: `yG = xG + (1/R − 1)·(xG − T + W/2)² / (2W)`
   - se `2(xG−T) > W`: `yG = T + (xG − T)/R`
3. Redução de ganho: `xL = xG − yG` (≥ 0 dB).
4. **Detector suave "decoupled/smooth branching" de pico**:
   - se `xL > yL[n-1]`: `yL = αA·yL[n-1] + (1−αA)·xL`
   - senão: `yL = αR·yL[n-1] + (1−αR)·xL`
   - `αA = exp(−1/(τA·fs))`, `αR = exp(−1/(τR·fs))`.
5. Ganho: `g = 10^((M − yL)/20)`, M = ganho de compensação (make-up, manual ou automático `M ≈ −yG(0 dB)/2`).
6. Saída com mistura paralela: `y = mix·g·x + (1−mix)·x`.

Modo "pedal OTA": fixar `τA ≈ 2–5 ms`, `W = 0`, razão alta (∞:1 aproximado com 20:1), release 200–600 ms, e um passa-baixas de 1ª ordem em ~6–8 kHz após o VCA para imitar a perda de agudos.
Modo "óptico": release de duas etapas: `τR` = 60 ms para os primeiros ~3 dB de recuperação e 500 ms–2 s para o restante (implementar com dois detectores em paralelo e pegar o máximo), joelho macio de 10–12 dB.

Otimização: calcular `log10/pow` por amostra é caro em celular; usar aproximações rápidas de `log2/exp2` (polinômio de 3ª ordem, erro < 0,01 dB) ou calcular a curva estática a cada 4–8 amostras e interpolar o ganho linearmente.

### Fontes
- Giannoulis, Massberg, Reiss, JAES 2012 (link acima) — fórmulas do joelho e detectores.
- ElectroSmash, análise do compressor OTA clássico: https://www.electrosmash.com/mxr-dyna-comp-analysis
- Reiss & McPherson, *Audio Effects: Theory, Implementation and Application* (CRC, 2014), cap. 6 (compressores, óptico vs VCA).
- JUCE `juce::dsp::Compressor` e `juce::dsp::NoiseGate` (base de comparação; implementação própria recomendada para ter joelho e modos): https://docs.juce.com/master/classjuce_1_1dsp_1_1Compressor.html

---

## Especificação para implementar

### 2.1 Noise Gate ("Porta de Ruído")

| Parâmetro | Faixa | Unidade | Padrão guitarra | Padrão baixo |
|---|---|---|---|---|
| Limiar | −90 … −20 | dBFS | −55 | −60 |
| Histerese | 0 … 12 | dB | 4 | 4 |
| Ataque | 0,1 … 20 | ms | 1 | 2 |
| Hold | 0 … 500 | ms | 30 | 50 |
| Release | 5 … 1000 | ms | 120 | 200 |
| Profundidade | 20 … 90 | dB | 80 | 60 |
| Modo | Gate / Expansor (1:2, 1:4) | — | Gate | Expansor 1:4 |
| Detecção | Entrada / Local | — | Entrada | Entrada |

Diagrama:
```
entrada ─┬───────────────────────────── [drive/amp etc.] ──► (×g) ──► saída
         │                                                    ▲
         └─► PA 80 Hz (baixo: 20 Hz) ─► |x| ─► pico/hold ─► histerese ─► rampa A/R ─┘
                                                                   (g entre 10^(−prof/20) e 1)
```
O app deve permitir que o gate "Detecção = Entrada" leia o sinal antes da cadeia (tap no início) e aplique o ganho na posição onde o bloco estiver.

CPU: ~10–15 FLOPs/amostra (biquad do detector + comparações) → ≈ 0,7 MFLOP/s ≈ **< 0,1 % de um núcleo**.

### 2.2 Compressor

| Parâmetro | Faixa | Unidade | Padrão guitarra | Padrão baixo |
|---|---|---|---|---|
| Limiar | −60 … 0 | dBFS | −24 | −20 |
| Razão | 1 … 20 (20 = "limitador") | :1 | 4 | 4 |
| Joelho | 0 … 24 | dB | 6 | 10 |
| Ataque | 0,1 … 100 | ms | 5 | 15 |
| Release | 10 … 2000 | ms | 250 | 200 |
| Ganho de saída (make-up) | −12 … +24 | dB | +6 | +4 |
| Mistura (paralelo) | 0 … 100 | % | 100 | 70 |
| Filtro do detector (PA sidechain) | Desligado / 60 / 100 / 150 | Hz | Desligado | 100 |
| Caráter | Clássico (rápido, brilho reduzido) / Óptico / Estúdio | — | Clássico | Óptico |
| Medidor de redução | só leitura | dB | — | — |

Versão "simples" para a tela (como pedal): **Sustain** (mapeia limiar −10 → −45 dB e razão 2 → 10 juntos), **Ataque** (rápido/lento), **Nível**, **Mistura**. Os parâmetros completos ficam em "avançado".

Diagrama:
```
x ─┬────────────────────────────────────────────────► (×g) ─► [LP 7 kHz só no modo Clássico] ─┬─► mix ─► y
   │                                                   ▲                                         │
   └─► [PA sidechain] ─► nível dB (pico ou RMS 5 ms) ─► curva estática (T,R,W) ─► xL ─► suavização A/R ─► 10^((M−yL)/20)
   └──────────────────────────────── sinal seco ──────────────────────────────────────────────────┘
```

Fórmulas essenciais: joelho macio e detector das seções acima; `α = exp(−1/(τ·fs))`; mistura `y = mix·wet + (1−mix)·dry` (seco e molhado estão em fase, não há latência, então não há filtro-pente).

CPU: com log/exp aproximados por amostra ≈ 40–60 FLOPs/amostra → ≈ 2–3 MFLOP/s ≈ **0,2–0,3 % de um núcleo**. Com curva calculada a cada 4 amostras, menos da metade disso.

Cuidados:
- Fazer os coeficientes α recalcularem só quando o parâmetro muda (não por amostra).
- Suavizar mudanças de make-up/mistura com `juce::SmoothedValue` (20 ms) para evitar estalos.
- Denormais: ativar `juce::ScopedNoDenormals` no callback de áudio (envelopes decaindo para zero geram denormais em ARM sem FTZ).
