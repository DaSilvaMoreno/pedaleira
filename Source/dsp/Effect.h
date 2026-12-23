#pragma once
// Base de todos os pedais. A UI escreve parâmetros (atômicos); a thread de áudio só lê.
#include "DspUtil.h"
#include <atomic>
#include <array>
#include <string>

namespace ped
{
enum class Category { Dinamica, Drive, Filtro, Modulacao, Tempo, Amp, Pitch, Controle };

struct ParamInfo
{
    const char* id;      // chave para salvar presets (não traduzir)
    const char* nome;    // texto mostrado na tela
    float min, max, def;
    const char* unidade; // "dB", "ms", "%", "Hz", "st", ""
    float skewCentre = 0.0f; // se > 0: valor que fica no meio do knob (escala logarítmica)
    const char* const* escolhas = nullptr; // se não nulo: parâmetro de seleção (índices 0..max)
};

class Effect
{
public:
    static constexpr int kMaxParams = 10;

    virtual ~Effect() = default;

    virtual const char* id() const = 0;
    virtual const char* nome() const = 0;
    virtual Category categoria() const = 0;

    // Chamado fora da thread de áudio (pode alocar).
    virtual void prepare (double sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    // Mono, in-place. Nunca aloca, nunca bloqueia.
    virtual void process (float* data, int n) = 0;
    // O que a pedaleira chama: processa e aplica o teto de saída. Como num pedal real, que não passa
    // da própria alimentação, reforços extremos saturam de leve em vez de explodir o volume.
    void processar (float* d, int n) { process (d, n); tetoSuave (d, n); }
    // Linear até 0 dBFS; acima disso curva suave até no máximo 2,0 (+6 dBFS).
    static void tetoSuave (float* d, int n)
    {
        constexpr float joelho = 1.0f, teto = 2.0f, faixa = teto - joelho;
        for (int i = 0; i < n; ++i)
        {
            const float a = std::fabs (d[i]);
            if (a > joelho) d[i] = std::copysign (joelho + faixa * std::tanh ((a - joelho) / faixa), d[i]);
        }
    }
    // Latência extra que o efeito adiciona (amostras).
    virtual int latencySamples() const { return 0; }

    int numParams() const { return nParams; }
    const ParamInfo& paramInfo (int i) const { return *infos[(size_t) i]; }
    float getParam (int i) const { return values[(size_t) i].load (std::memory_order_relaxed); }
    void  setParam (int i, float v)
    {
        const auto& p = paramInfo (i);
        values[(size_t) i].store (clampf (v, p.min, p.max), std::memory_order_relaxed);
    }
    int findParam (const std::string& pid) const
    {
        for (int i = 0; i < nParams; ++i) if (pid == infos[(size_t) i]->id) return i;
        return -1;
    }

    std::atomic<bool> ligado { false };

protected:
    void addParam (const ParamInfo& info)
    {
        infos[(size_t) nParams] = &info;
        values[(size_t) nParams].store (info.def);
        ++nParams;
    }
    float p (int i) const { return getParam (i); }

    double sr = 48000.0;
    int maxBlockSize = 512;

private:
    std::array<const ParamInfo*, kMaxParams> infos {};
    std::array<std::atomic<float>, kMaxParams> values {};
    int nParams = 0;
};
} // namespace ped
