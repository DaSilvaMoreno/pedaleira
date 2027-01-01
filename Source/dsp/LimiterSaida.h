#pragma once
// Limiter da saída geral: segura os picos abaixo do teto sem cortar a onda (o corte seco soa muito mal no PA).
// Não olha adiante, então não acrescenta atraso: o ganho cai na hora do pico, fica preso por um tempo maior
// que meio ciclo da nota mais grave do baixo e depois volta devagar. Abaixo do teto o som passa intacto.
#include "DspUtil.h"

namespace ped
{
class LimiterSaida
{
public:
    static constexpr float kTeto = 0.891f;   // -1 dBFS

    void prepare (double sr)
    {
        segurar = (int) (0.020 * sr);        // meio ciclo de 31 Hz (Si grave do baixo de 5 cordas) = 16 ms
        volta = 1.0f - timeCoef (150.0f, sr);
        reset();
    }
    void reset() { ganho = 1.0f; espera = 0; }

    // Recebe o pico da amostra (o maior dos dois lados, para não mexer no estéreo) e devolve o ganho dela.
    inline float proximo (float pico)
    {
        if (pico > kTeto && pico * ganho >= kTeto * 0.999f)   // folga: o arredondamento não pode soltar uma nota sustentada
        {
            ganho = std::min (ganho, kTeto / pico);   // só desce: aqui não pode acompanhar a onda na descida
            espera = segurar;
        }
        else if (espera > 0) --espera;
        else if (ganho < 1.0f)
        {
            ganho += (1.0f - ganho) * volta;
            if (ganho > 0.999f) ganho = 1.0f;   // 0,009 dB: perto de 1 o float para de andar
            if (pico * ganho > kTeto) ganho = kTeto / pico;
        }
        return ganho;
    }

private:
    float ganho = 1.0f, volta = 0.0f;
    int segurar = 960, espera = 0;
};
} // namespace ped
