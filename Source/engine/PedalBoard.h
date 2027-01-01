#pragma once
// A pedaleira: todos os pedais existem sempre (criados no início, nada é alocado no áudio).
// Só os MONTADOS na case processam, na ordem da case. A cadeia fica em 8 "slots" pré-alocados:
// a UI escreve a cadeia nova num slot livre e publica o índice dele com um único store atômico
// (o áudio lê o índice uma vez por bloco). Sem travas, sem alocação e sem "rasgar" a ordem.
#include "../dsp/Dynamics.h"
#include "../dsp/Drive.h"
#include "../dsp/Filters.h"
#include "../dsp/Modulation.h"
#include "../dsp/TimeFx.h"
#include "../dsp/AmpCab.h"
#include "../dsp/Pitch.h"
#include "../dsp/Extras.h"
#include "../dsp/Extras2.h"
#include "../dsp/Extras3.h"
#include <memory>
#include <vector>

namespace ped
{
class PedalBoard
{
public:
    static constexpr int kMaxPedals = 64;     // tipos de pedal
    static constexpr int kMaxMontados = 16;   // cabem na case ao mesmo tempo

    PedalBoard()
    {
        // ordem da lista = ordem sugerida numa pedaleira
        add<Expression>();
        add<Looper>();
        add<Metronome>();
        add<DrumMachine>();
        add<NoiseGate>();
        add<Compressor>();
        add<Limiter>();
        add<Swell>();
        add<VolumePedal>();
        add<Wah>();
        add<EnvFilter>();
        add<Octaver>();
        add<PitchShifter>();
        add<Harmonizer>();
        add<Detune>();
        add<BassSynth>();
        add<Boost>();
        pedals.push_back (std::make_unique<Drive> (Drive::Tipo::Overdrive));
        pedals.push_back (std::make_unique<Drive> (Drive::Tipo::Distorcao));
        pedals.push_back (std::make_unique<Drive> (Drive::Tipo::Metal));
        pedals.push_back (std::make_unique<Drive> (Drive::Tipo::Fuzz));
        pedals.push_back (std::make_unique<Drive> (Drive::Tipo::FuzzOitava));
        add<LoFi>();
        add<Amp>();
        add<Cabinet>();
        add<Combo>();
        add<CuboGuitarra>();
        add<CuboBaixo>();
        add<BassPreamp>();
        add<AcousticSim>();
        add<AcousticPreamp>();
        add<GraphicEq>();
        add<ParamEq>();
        add<Chorus>();
        add<Flanger>();
        add<Phaser>();
        add<UniVibe>();
        add<Vibrato>();
        add<Rotary>();
        add<Tremolo>();
        add<Slicer>();
        add<RingMod>();
        add<Delay>();
        add<ReverseDelay>();
        add<Reverb>();
        add<SpringReverb>();
        add<Shimmer>();
        add<Freeze>();
        if ((int) pedals.size() > kMaxPedals) pedals.resize ((size_t) kMaxPedals);

        // pedal de expressão: aponta para os parâmetros que ele pode mover
        if (auto* ex = dynamic_cast<Expression*> (pedals[0].get()))
            for (int a = 0; a < Expression::kAlvos; ++a)
            {
                const int i = indexOf (Expression::alvos()[a].pedal);
                if (i >= 0) ex->setDestino (a, &pedal (i), pedal (i).findParam (Expression::alvos()[a].param));
            }
    }

    int size() const { return (int) pedals.size(); }
    Effect& pedal (int i) { return *pedals[(size_t) i]; }
    const Effect& pedal (int i) const { return *pedals[(size_t) i]; }

    int indexOf (const std::string& pid) const
    {
        for (int i = 0; i < size(); ++i) if (pid == pedals[(size_t) i]->id()) return i;
        return -1;
    }

    // ---- pedais montados na case ----
    std::vector<int> getMontados() const
    {
        const auto& c = slots[(size_t) atual.load (std::memory_order_acquire)];
        std::vector<int> v;
        const int q = c.qtd.load (std::memory_order_relaxed);
        for (int k = 0; k < q; ++k) v.push_back (c.idx[(size_t) k].load (std::memory_order_relaxed));
        return v;
    }

    bool montado (int i) const
    {
        for (int idx : getMontados()) if (idx == i) return true;
        return false;
    }

    bool cheia() const { return (int) getMontados().size() >= kMaxMontados; }

    // Troca a cadeia inteira (ordem nova, montar, desmontar). Índices inválidos/repetidos são ignorados.
    // Só a thread da UI chama.
    // trocaDePreset: os pedais de timbre que continuam ligados começam limpos. Sem isso o resto do som antigo (a caixa
    // ressoando, por exemplo) entra de repente nos ecos novos. Ecos, reverbs e looper não são tocados.
    void setMontados (const std::vector<int>& v, bool trocaDePreset = false)
    {
        // próximo slot livre: nem o publicado nem o que a thread de áudio está lendo agora
        int prox = (atual.load() + 1) % kSlots;
        while (prox == atual.load() || prox == emUso.load()) prox = (prox + 1) % kSlots;
        auto& c = slots[(size_t) prox];
        uint64_t usados = 0;
        int k = 0;
        for (int idx : v)
        {
            if (idx < 0 || idx >= size() || (usados & (1ull << idx)) != 0 || k >= kMaxMontados) continue;
            usados |= 1ull << idx;
            c.idx[(size_t) k++].store (idx, std::memory_order_relaxed);
        }
        c.qtd.store (k, std::memory_order_relaxed);
        c.limpar.store (trocaDePreset, std::memory_order_relaxed);
        atual.store (prox, std::memory_order_release);
    }

    bool montar (int idx)
    {
        auto m = getMontados();
        if (idx < 0 || idx >= size() || (int) m.size() >= kMaxMontados) return false;
        if (std::find (m.begin(), m.end(), idx) != m.end()) return true;
        m.push_back (idx);
        setMontados (m);
        return true;
    }

    void desmontar (int idx)
    {
        auto m = getMontados();
        m.erase (std::remove (m.begin(), m.end(), idx), m.end());
        setMontados (m);
    }
    void prepare (double sr, int maxBlock)
    {
        for (auto& p : pedals) p->prepare (sr, maxBlock);
        seco.assign ((size_t) std::max (1, maxBlock), 0.0f);
    }
    void reset() { for (auto& p : pedals) p->reset(); }

    // Thread de áudio.
    void process (float* d, int n)
    {
        int s;
        do { s = atual.load (std::memory_order_acquire); emUso.store (s); } while (s != atual.load (std::memory_order_acquire));
        auto& c = slots[(size_t) s];
        const bool limpar = c.limpar.exchange (false, std::memory_order_relaxed);
        const int qtd = c.qtd.load (std::memory_order_relaxed);
        uint64_t processados = 0;
        for (int k = 0; k < qtd; ++k)
        {
            const int idx = c.idx[(size_t) k].load (std::memory_order_relaxed);
            if (idx < 0 || idx >= size()) continue;
            auto& p = *pedals[(size_t) idx];
            const bool on = p.ligado.load (std::memory_order_relaxed);
            const bool antes = wasOn[(size_t) idx];
            wasOn[(size_t) idx] = on;
            processados |= 1ull << idx;
            if (limpar && on && antes)
            {
                const auto cat = p.categoria();
                if (cat == Category::Dinamica || cat == Category::Drive || cat == Category::Filtro || cat == Category::Amp) p.reset();
            }
            if (on != antes && n <= (int) seco.size())
            {
                // ligou ou desligou: um bloco de transição suave entre o som seco e o processado (sem clique)
                if (on) p.reset();   // limpa caudas antigas ao religar/montar
                std::copy (d, d + n, seco.data());
                p.processar (d, n);
                const float passo = 1.0f / (float) n;
                for (int i = 0; i < n; ++i)
                {
                    const float t = (float) (i + 1) * passo;
                    const float mix = on ? t : 1.0f - t;
                    d[i] = seco[(size_t) i] + (d[i] - seco[(size_t) i]) * mix;
                }
            }
            else if (on)
            {
                if (! antes) p.reset();
                p.processar (d, n);
            }
        }
        for (int i = 0; i < size(); ++i)
            if ((processados & (1ull << i)) == 0) wasOn[(size_t) i] = false;
    }

private:
    static constexpr int kSlots = 8;
    struct Cadeia
    {
        std::array<std::atomic<int>, kMaxMontados> idx {};
        std::atomic<int> qtd { 0 };
        std::atomic<bool> limpar { false };
    };
    template <typename T> void add() { pedals.push_back (std::make_unique<T>()); }
    std::vector<std::unique_ptr<Effect>> pedals;
    std::array<Cadeia, kSlots> slots;
    std::atomic<int> atual { 0 }, emUso { 0 };
    std::array<bool, kMaxPedals> wasOn {};
    std::vector<float> seco;   // cópia do sinal seco para a transição liga/desliga
};
} // namespace ped
