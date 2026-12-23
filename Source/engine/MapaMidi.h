#pragma once
// Mapeamento MIDI: um botão ou knob do controlador (pedaleira MIDI, teclado, controlador USB/Bluetooth)
// passa a comandar uma ação do app: trocar preset, ligar/desligar um pedal, mexer num knob, volumes...
#include <JuceHeader.h>

namespace ped
{
struct Mapeamento
{
    enum class Acao { PresetProx, PresetAnt, PresetPos, Pedal, Param, Looper,
                      Entrada, Saida, Mudo, Afinador, FaixaTocar, FaixaVolume };

    int gatilho = -1;          // 0..127 = CC; 128..255 = nota (128 + número)
    Acao acao = Acao::PresetProx;
    juce::String pedal, param; // Pedal / Param / Looper: id do pedal; Param: id do parâmetro
    int n = 0;                 // PresetPos: posição (0 = primeira); Looper: comando (Looper::Comando)
    bool seguir = false;       // liga/desliga: false = cada pisada alterna; true = segue o pedal (>= 64 liga)

    // ações que acompanham o valor do knob/pedal de expressão (0..127)
    bool continua() const { return acao == Acao::Param || acao == Acao::Entrada || acao == Acao::Saida || acao == Acao::FaixaVolume; }
    // ações de liga/desliga (têm o modo "alternar" ou "seguir")
    bool liga() const { return acao == Acao::Pedal || acao == Acao::Mudo || acao == Acao::Afinador || acao == Acao::FaixaTocar; }
    // mesma ação (para reaprender trocando o botão)
    bool mesmaAcao (const Mapeamento& o) const { return acao == o.acao && pedal == o.pedal && param == o.param && n == o.n; }

    static const char* textoAcao (Acao a)
    {
        switch (a)
        {
            case Acao::PresetProx:  return "prox";
            case Acao::PresetAnt:   return "ant";
            case Acao::PresetPos:   return "pos";
            case Acao::Pedal:       return "pedal";
            case Acao::Param:       return "param";
            case Acao::Looper:      return "looper";
            case Acao::Entrada:     return "entrada";
            case Acao::Saida:       return "saida";
            case Acao::Mudo:        return "mudo";
            case Acao::Afinador:    return "afinador";
            case Acao::FaixaTocar:  return "faixa";
            case Acao::FaixaVolume: return "faixavol";
        }
        return "prox";
    }

    juce::var paraVar() const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("gatilho", gatilho);
        o->setProperty ("acao", juce::String (textoAcao (acao)));
        if (pedal.isNotEmpty()) o->setProperty ("pedal", pedal);
        if (param.isNotEmpty()) o->setProperty ("param", param);
        if (n != 0) o->setProperty ("n", n);
        if (seguir) o->setProperty ("seguir", true);
        return juce::var (o);
    }

    static bool deVar (const juce::var& v, Mapeamento& m)
    {
        if (! v.isObject()) return false;
        m.gatilho = (int) v.getProperty ("gatilho", -1);
        if (m.gatilho < 0 || m.gatilho > 255) return false;
        const auto a = v["acao"].toString();
        bool achou = false;
        for (int k = 0; k <= (int) Acao::FaixaVolume; ++k)
            if (a == textoAcao ((Acao) k)) { m.acao = (Acao) k; achou = true; break; }
        if (! achou) return false;
        m.pedal = v["pedal"].toString();
        m.param = v["param"].toString();
        m.n = (int) v.getProperty ("n", 0);
        m.seguir = (bool) v.getProperty ("seguir", false);
        return true;
    }
};
} // namespace ped
