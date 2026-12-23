# Equalizador: gráfico de pedal (guitarra e baixo) e paramétrico

Convenções: `fs = 48 kHz`, float, mono. CPU relativa a um núcleo grande de celular médio (~1 GFLOP/s; 1 MFLOP/s ≈ 0,1 %).

## 1. Referências

### 1.1 EQ gráfico de pedal para guitarra (7 bandas)
O padrão de mercado desde os anos 80 é um gráfico de 7 bandas em oitavas, ±15 dB, com controle de nível:
**100, 200, 400, 800 Hz, 1,6, 3,2, 6,4 kHz**. Usado para "empurrar" médios antes do amp (800 Hz–1,6 kHz deixam a guitarra na frente da mixagem) ou como "scoop" (cortar 400–800 Hz). Os circuitos usam giradores (indutores simulados) com amp-op; as bandas têm **Q proporcional**: estreitas com ganho alto, largas com pouco ganho (comportamento típico de EQ gráfico analógico de pedal).

### 1.2 EQ gráfico de pedal para baixo (7 bandas)
O padrão clássico de pedal para baixo usa bandas espaçadas de forma irregular, cobrindo grave profundo e "estalo" de agudos:
**50, 120, 400, 500, 800 Hz, 4,5 kHz, 10 kHz**, ±15 dB, nível. (Fonte: manuais de EQs gráficos de baixo de 7 bandas; a seleção irregular concentra três bandas na região de "corpo/definição" 400–800 Hz.) Para baixo de 5 cordas, 50 Hz cuida do "peso"; uma faixa de 30–40 Hz seria útil, mas no celular/fones pequenos é melhor oferecer um **passa-altas ajustável** (20–60 Hz) para limpar sub-graves que só gastam headroom.

### 1.3 EQ paramétrico
Pré-amps de baixo e pedais "studio" usam 3–4 bandas semi-paramétricas: grave (shelf), médio-grave e médio-agudo (peak com frequência variável), agudo (shelf), mais PA/PB. É mais útil que o gráfico para quem conhece EQ; no app, oferecer ambos.

## 2. Algoritmo

### 2.1 Filtros biquad (RBJ Audio EQ Cookbook)
Para cada banda de pico:
```
A  = 10^(G/40)
w0 = 2π f0 / fs
α  = sin(w0) / (2Q)
b0 = 1 + α·A    b1 = −2cos(w0)    b2 = 1 − α·A
a0 = 1 + α/A    a1 = −2cos(w0)    a2 = 1 − α/A     (normalizar tudo por a0)
```
Shelves (S = 1 ou Q = 0,707):
```
low-shelf:  b0 = A[(A+1) − (A−1)cos w0 + 2√A α]
            b1 = 2A[(A−1) − (A+1)cos w0]
            b2 = A[(A+1) − (A−1)cos w0 − 2√A α]
            a0 = (A+1) + (A−1)cos w0 + 2√A α
            a1 = −2[(A−1) + (A+1)cos w0]
            a2 = (A+1) + (A−1)cos w0 − 2√A α
high-shelf: trocar os sinais de (A−1)cos w0 conforme o cookbook.
```
Fonte: RBJ Audio EQ Cookbook (W3C): https://www.w3.org/TR/audio-eq-cookbook/

Estrutura: **Transposed Direct Form II** em float (boa estabilidade); para bandas abaixo de ~60 Hz a 48 kHz, TDF-II em float ainda é aceitável, mas se aparecer ruído/erro numérico usar a forma SVF (Simper/"Cytomic"), que também permite modular frequência sem estalos:
- SVF (Andrew Simper, "Linear trapezoidal integrated SVF"): `g = tan(π f0/fs)`, `k = 1/Q`, `a1 = 1/(1 + g(g + k))`, `a2 = g·a1`, `a3 = g·a2`; por amostra: `v3 = x − ic2; v1 = a1·ic1 + a2·v3; v2 = ic2 + a2·ic1 + a3·v3; ic1 = 2v1 − ic1; ic2 = 2v2 − ic2`; pico: `y = x + (A²−1)·k·v1` (com `k = 1/(Q·A)` para o bell). Fonte: https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf

### 2.2 Q proporcional (comportamento de EQ gráfico analógico)
Para gráfico em oitavas: `Q(G) = Q_min + (Q_max − Q_min)·|G|/15`, com `Q_min = 0,9` e `Q_max = 2,0` (banda de 1 oitava ≈ Q 1,41 no meio). Resultado: com ganhos pequenos as bandas vizinhas se somam de forma suave; com ganho alto a banda fica focada. A interação entre bandas vizinhas faz a curva real diferir do desenho dos sliders — aceitável (é o que pedais fazem); opcionalmente desenhar na tela a **resposta real** calculada por `|H(e^{jω})|` (somatório dos dB de cada biquad em ~200 pontos log, a cada mudança).

### 2.3 Pré-cálculo e suavização
- Recalcular coeficientes só quando o slider muda, e suavizar o **ganho em dB** (não os coeficientes) com rampa de 20–30 ms, recalculando a cada 16–32 amostras durante a rampa.
- Nível de saída e uma proteção `tanh` suave contra saturação (boost de +15 dB em várias bandas pode estourar).

## Fontes
- RBJ Audio EQ Cookbook: https://www.w3.org/TR/audio-eq-cookbook/
- Simper, SVF trapezoidal: https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf
- Välimäki & Reiss, "All About Audio Equalization: Solutions and Frontiers", Applied Sciences 2016 (Q proporcional, EQ gráfico): https://www.mdpi.com/2076-3417/6/5/129
- JUCE `dsp::IIR::Coefficients::makePeakFilter/makeLowShelf/makeHighShelf`: https://docs.juce.com/master/structjuce_1_1dsp_1_1IIR_1_1Coefficients.html

---

## Especificação para implementar

### EQ Gráfico — Guitarra (7 bandas)
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| 100 Hz, 200 Hz, 400 Hz, 800 Hz, 1,6 kHz, 3,2 kHz, 6,4 kHz | −15 … +15 (passo 0,5) | dB | 0 |
| Nível | −15 … +15 | dB | 0 |
| Q proporcional | Ligado / Desligado (Q fixo 1,41) | — | Ligado |

### EQ Gráfico — Baixo (7 bandas)
| Parâmetro | Faixa | Unidade | Padrão |
|---|---|---|---|
| 50 Hz (low-shelf, Q 0,707) | −15 … +15 | dB | 0 |
| 120 Hz, 400 Hz, 500 Hz, 800 Hz (pico) | −15 … +15 | dB | 0 |
| 4,5 kHz (pico) | −15 … +15 | dB | 0 |
| 10 kHz (high-shelf) | −15 … +15 | dB | 0 |
| Passa-altas | Desligado / 20 / 30 / 40 / 60 | Hz | 20 (nunca acima de 25 Hz por padrão, para preservar B0 30,87 Hz) |
| Nível | −15 … +15 | dB | 0 |

Observação: 400 e 500 Hz ficam muito próximas; usar Q fixo maior (2,5) nessas duas para que tenham efeito distinto.

### EQ Paramétrico (4 bandas + filtros) — guitarra e baixo
| Parâmetro | Faixa | Unidade | Padrão guitarra | Padrão baixo |
|---|---|---|---|---|
| Passa-altas | 20 … 300 (12 dB/oit) | Hz | 70 | 25 |
| Graves (low-shelf) ganho / freq. | −15…+15 dB / 40…400 Hz | dB / Hz | 0 / 120 | 0 / 80 |
| Médio 1 ganho / freq. / Q | −15…+15 dB / 100…2000 Hz / 0,3…5 | dB / Hz / — | 0 / 400 / 1 | 0 / 250 / 1 |
| Médio 2 ganho / freq. / Q | −15…+15 dB / 500…8000 Hz / 0,3…5 | dB / Hz / — | 0 / 1600 / 1 | 0 / 800 / 1 |
| Agudos (high-shelf) ganho / freq. | −15…+15 dB / 1…12 kHz | dB / kHz | 0 / 4 | 0 / 3 |
| Passa-baixas | 2 … 20 kHz (12 dB/oit) | kHz | 12 | 8 |
| Nível | −15 … +15 | dB | 0 | 0 |

### Diagrama
```
x ─► [PA] ─► [banda 1] ─► [banda 2] ─► … ─► [banda N] ─► [PB] ─► ×Nível ─► soft-limit ─► y
      (cada banda = biquad TDF-II ou SVF; bandas com ganho 0 dB são puladas)
```

### CPU
Biquad = 5 mult + 4 somas ≈ 9 FLOPs/amostra. Gráfico 7 bandas (+ PA) ≈ 8 × 9 = 72 FLOPs/amostra ≈ 3,5 MFLOP/s ≈ **0,35 %** de um núcleo. Paramétrico ≈ 6 biquads ≈ **0,25 %**. Pular bandas em 0 dB reduz ainda mais.

### Testes
- Varredura de seno: ganho de cada banda isolada no centro deve ser ±15 dB (±0,3 dB).
- Todas as bandas em 0 dB → resposta plana (±0,05 dB) e bit-transparente se o bloco detectar "tudo em 0" (bypass interno).
