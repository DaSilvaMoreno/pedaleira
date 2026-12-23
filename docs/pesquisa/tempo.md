# Efeitos de tempo: delay (digital, "analógico", fita) e reverb

Convenções: `fs = 48 kHz`, float. Entrada mono, saída estéreo opcional. CPU relativa a um núcleo grande de celular médio (~1 GFLOP/s; 1 MFLOP/s ≈ 0,1 %).

## 1. Delay

### 1.1 Referências (histórico)
- **Delay digital** (pedais de 1983 em diante): repetições limpas e fiéis; até 800 ms–2 s; controles *Nível do efeito*, *Realimentação*, *Tempo* e modo.
- **Delay "analógico" de BBD**: tempo máximo curto (~300–600 ms), cada repetição fica **mais escura** (filtros anti-aliasing/reconstrução dentro do laço de realimentação limitam a banda a ~3–5 kHz) e **mais saturada** (compander e BBD distorcem); realimentação alta entra em auto-oscilação de forma "musical". Mudar o tempo com o knob gera o famoso efeito de "pitch" (o clock muda e o áudio no buffer é esticado). A ElectroSmash tem a análise de um delay reverso com a mesma arquitetura de BBD: https://www.electrosmash.com/posts/back-talk-analysis/
- **Eco de fita**: cabeças de gravação/reprodução, fita em loop → *wow & flutter* (variações lentas e rápidas de velocidade), perda de agudos **e** de graves, saturação magnética suave, várias cabeças (multi-tap).

### 1.2 Algoritmo
Buffer circular de 2,5 s (`120 000` amostras a 48 kHz, ~470 kB em float) por canal.
```
x ─►(+)─► [linha de atraso, leitura em d(t)] ─┬─► [filtros/saturação do caminho] ─► ×mix ─►(+)─► y
     ▲                                        │                                          ▲
     └─────────────── ×fb ◄── [filtros do laço: PA + PB + sat] ◄───┘            x ─► ×dry
```
- **Digital**: sem filtros no laço (ou só PB 12 kHz opcional), interpolação linear basta (tempo fixo). Ao mudar o tempo: **crossfade** entre duas cabeças de leitura (30–50 ms), sem efeito de pitch.
- **Analógico**: no laço, PB de 2ª ordem com `fc` 2–5 kHz (knob "Tom"), PA de 1ª ordem 80 Hz, `tanh` suave (`y = tanh(1,2·x)/1,2`); modulação lenta do tempo (LFO 0,3–1 Hz, ±0,1–0,5 ms) para o leve "chorus" característico. Mudança de tempo com **glide** (suavização exponencial do tempo de leitura em ~200 ms) → o pitch varia como no BBD. Interpolação Hermite (tempo é modulado).
- **Fita**: como o analógico, mais *wow* (LFO 0,5–1,5 Hz, ±0,3 ms) + *flutter* (5–12 Hz, ±0,05 ms, mais ruído filtrado de baixo nível na modulação), PA 120 Hz + PB 4–6 kHz no laço, saturação assimétrica leve. Opção de 2–3 cabeças (taps em 1×, 1,5×, 2× do tempo base) — só para versões futuras.
- **Ping-pong (estéreo)**: duas linhas cruzando a realimentação E→D→E.
- **Tap tempo / sincronia**: tempo = `60000/BPM × divisão` (1/4, 1/8, 1/8 pontuada = 0,75, tercina = 2/3).
- **Ducking** (opcional): reduz o molhado enquanto se toca (envelope do seco controla `mix`), útil em solo.
- **Cauda ("spillover")**: ao desligar o pedal, parar a escrita de entrada e deixar a realimentação esvaziar.
- Estabilidade: limitar `fb ≤ 1,1` (acima de 1 só com `tanh` no laço, para auto-oscilação controlada).

Baixo: PA no molhado em 100–200 Hz por padrão (repetições de grave embolam a mixagem).

## 2. Reverb

### 2.1 Opções algorítmicas para celular
1. **Freeverb** (Jezar, domínio público): 8 filtros pente com amortecimento (PB de 1ª ordem na realimentação) em paralelo + 4 passa-tudo em série, por canal. Comprimentos (a 44,1 kHz): pentes 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617; passa-tudo 556, 441, 341, 225 (g = 0,5); canal direito +23 amostras ("stereo spread"). Escalar por `fs/44100`. Simples e conhecido, mas soa um pouco "metálico" e tem ressonâncias. Fonte: Smith, PASP — https://ccrma.stanford.edu/~jos/pasp/Freeverb.html
2. **Plate de Dattorro** (1997): rede de difusores de entrada (4 passa-tudo) + "tanque" em laço de figura-8 com 2 passa-tudo modulados, amortecimento e decaimento; saída estéreo por múltiplos taps. Som denso, ótimo para guitarra, custo baixo. Constantes publicadas no artigo (definidas a 29 761 Hz; escalar para 48 kHz). Fonte: https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf
3. **FDN (Feedback Delay Network)** de 8 linhas com matriz Householder: `A = I − (2/N)·11ᵀ` (custo O(N): `y = x − (2/N)·Σx`), comprimentos mutuamente primos (ex.: 1031, 1327, 1523, 1801, 2053, 2311, 2633, 2897 amostras a 48 kHz para "sala"; ×1,6 para "hall"), um PB de amortecimento por linha, ganho por linha `g_i = 10^(−3·M_i/(T60·fs))`. Escala bem: tamanho e tempo de decaimento ajustáveis sem artefatos; modular levemente 2–4 linhas (±8 amostras, 0,5–1 Hz) elimina o "metálico". Fontes: Jot & Chaigne 1991; Smith, PASP — https://ccrma.stanford.edu/~jos/pasp/Feedback_Delay_Networks_FDN.html ; Välimäki et al., "Fifty Years of Artificial Reverberation", IEEE TASLP 2012: https://ieeexplore.ieee.org/document/6146427

**Recomendação para o MVP**: FDN-8 com Householder para "Sala" e "Hall", e Dattorro para "Plate". Freeverb serve como primeira implementação de referência (rápida de escrever). Reverb de mola (spring) fica para depois (precisa de cadeia de passa-tudo dispersivos; ver Välimäki, Parker, Abel, "Parametric Spring Reverberation Effect", JAES 2010).

**Reverb por convolução** (IRs de salas): possível com o mesmo motor de convolução do cab (ver amp-cab.md), mas IRs de 2–4 s em estéreo custam muito mais CPU no celular. Se usar, a biblioteca OpenAIR tem IRs com licenças Creative Commons por item (muitos CC BY 4.0; verificar cada um): https://www.openair.hosted.york.ac.uk/ — não recomendado no MVP.

### 2.2 Estrutura do FDN
```
          ┌──────────────── matriz Householder (A) ◄───────────────────┐
x ─► pré-delay ─► difusão (2–4 AP) ─►(+)─► z^−M1 ─► PB amort. ─► ×g1 ─┤─► taps de saída E/D
                                     (+)─► z^−M2 ─► PB amort. ─► ×g2 ─┤
                                      …          (8 linhas)            │
                                     (+)─► z^−M8 ─► PB amort. ─► ×g8 ─┘
saída: E = Σ c_i·s_i (sinais alternados), D = Σ c'_i·s_i ;  y = dry·x + wet·(PA_low_cut ∘ PB_tom)(E/D)
```
Amortecimento: PB de 1ª ordem por linha, `fc` do knob "Tom"; para decaimento dependente da frequência mais preciso, ajustar o ganho do PB de cada linha a T60(alto) — versão simples basta.

## Fontes gerais
- Zölzer, *DAFX*, 2ª ed., cap. 5–6 (delays, reverb).
- Dattorro, "Effect Design Part 1: Reverberator and Other Filters", JAES 1997: https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf
- Smith, *Physical Audio Signal Processing* (CCRMA, online): https://ccrma.stanford.edu/~jos/pasp/
- Välimäki, Parker, Savioja, Smith, Abel, "Fifty Years of Artificial Reverberation", IEEE TASLP 20(5), 2012.
- JUCE `dsp::Reverb` (é um Freeverb) — útil como base de comparação: https://docs.juce.com/master/classjuce_1_1dsp_1_1Reverb.html

---

## Especificação para implementar

### Delay
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Tipo | Digital / Analógico / Fita | — | Analógico |
| Tempo | 20 … 2000 (Analógico: 20 … 800) | ms | 380 |
| Sincronia | Livre / 1/4 / 1/8 / 1/8 pontuada / 1/16 / tercina | — | Livre |
| Realimentação | 0 … 110 | % | 35 |
| Mistura | 0 … 100 | % | 30 |
| Tom (PB do laço) | 1 … 12 | kHz | Digital 12 / Analógico 3,5 / Fita 5 |
| Corte de graves (PA do laço) | 20 … 400 | Hz | 60 (baixo: 150) |
| Modulação (profundidade) | 0 … 100 | % | Digital 0 / Analógico 15 / Fita 30 |
| Velocidade da modulação | 0,1 … 10 | Hz | 0,6 |
| Saturação | 0 … 100 | % | Analógico 30 / Fita 40 |
| Ping-pong | Desligado / Ligado | — | Desligado |
| Ducking | 0 … 100 | % | 0 |
| Cauda ao desligar | Sim / Não | — | Sim |

Diagrama: ver 1.2. CPU: leitura Hermite + 2 filtros + tanh ≈ 40 FLOPs/amostra/canal → mono ≈ 2 MFLOP/s (**0,2 %**), estéreo ping-pong ≈ **0,4 %**. Memória: 2 × 120 000 floats ≈ 1 MB.

### Reverb
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| Tipo | Sala / Hall / Plate | — | Sala |
| Decaimento (T60) | 0,2 … 10 | s | Sala 1,2 / Hall 2,8 / Plate 2,0 |
| Pré-delay | 0 … 200 | ms | 15 |
| Tamanho | 0 … 100 (escala os comprimentos 0,5× … 1,6×) | % | 50 |
| Tom (amortecimento, PB) | 1 … 16 | kHz | 6 |
| Corte de graves do molhado | 20 … 500 | Hz | 100 (baixo: 200) |
| Modulação | 0 … 100 | % | 20 |
| Mistura | 0 … 100 | % | 25 |
| Cauda ao desligar | Sim / Não | — | Sim |

Fórmulas: `g_i = 10^(−3·M_i/(T60·fs))`; Householder `s' = s − (2/N)·Σ s`; pré-delay = linha de atraso simples; difusão de entrada = 4 AP com g = 0,6–0,75 e comprimentos 142, 107, 379, 277 amostras (Dattorro, a 29,7 kHz → ×1,61 a 48 kHz).

CPU:
- FDN-8 + 4 AP de difusão + 8 PB + saída estéreo ≈ 8×(1 leitura + PB 3 + ganho 1) + Householder 16 + AP 4×4 + saída 16 ≈ 100 FLOPs/amostra ≈ 5 MFLOP/s ≈ **0,5 %**.
- Dattorro plate ≈ 70 FLOPs/amostra ≈ **0,35 %**.
- Freeverb estéreo (16 pentes + 8 AP) ≈ 100 FLOPs/amostra ≈ **0,5 %**.
- Memória: FDN hall com tamanho 1,6× ≈ 8 × 4700 floats ≈ 150 kB.

Requisitos: ao mudar "Tamanho", não realocar buffers no thread de áudio — alocar no tamanho máximo em `prepareToPlay` e só mudar os comprimentos de leitura (com crossfade/rampa). Evitar denormais nas caudas (`ScopedNoDenormals` + somar 1e-18 alternado se necessário).
