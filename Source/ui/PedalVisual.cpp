#include "PedalVisual.h"
#include <map>

namespace ped
{
namespace
{
using G = Gabinete; using A = Acabamento; using K = EstiloKnob;

Visual vis (G g, juce::uint32 cor, A a, K k, juce::uint32 texto, const char* rotulo = nullptr)
{
    Visual v; v.gab = g; v.cor = juce::Colour (cor); v.acab = a; v.knob = k; v.corTexto = juce::Colour (texto); v.rotulo = rotulo;
    return v;
}

const std::map<std::string, Visual>& tabela()
{
    static const std::map<std::string, Visual> t = []
    {
        std::map<std::string, Visual> m;
        const juce::uint32 branco = 0xffffffff, escuro = 0xff26282d;

        m["expr"]      = vis (G::Expressao, 0xff4a4e55, A::Fosco, K::Saia, branco);
        m["volume"]    = vis (G::Expressao, 0xff202226, A::Fosco, K::Saia, branco);
        m["wah"]       = vis (G::Expressao, 0xff9aa0a8, A::Metalico, K::Saia, escuro);
        m["looper"]    = vis (G::Duplo, 0xff1e1f22, A::Fosco, K::Davies, 0xffe8e8e8);
        m["metronome"] = vis (G::Padrao, 0xffc4561f, A::Martelado, K::Creme, 0xfff6ead2, "Metro");
        m["drums"]     = vis (G::Largo, 0xff23262b, A::Sparkle, K::Colorido, 0xffffb340, "Drums");
        m["drums"].faixa = juce::Colour (0xff111214);
        m["gate"]      = vis (G::Mini, 0xff2e3138, A::Fosco, K::Davies, 0xff5fd3e6, "Gate");
        m["comp"]      = vis (G::Padrao, 0xff1f5c6b, A::Metalico, K::Saia, branco, "Comp");
        m["limiter"]   = vis (G::Mini, 0xff4a4e55, A::Liso, K::Aluminio, branco);
        m["swell"]     = vis (G::Mini, 0xffa8b0b8, A::Fosco, K::Aluminio, escuro);
        m["envfilter"] = vis (G::Padrao, 0xff7a1f4f, A::Sparkle, K::Creme, branco, "Envelope");
        m["octaver"]   = vis (G::Padrao, 0xff8c6a3e, A::Metalico, K::Davies, branco);
        m["pitch"]     = vis (G::Largo, 0xff8e7cc3, A::Fosco, K::Aluminio, branco, "Pitch");
        m["harmonizer"]= vis (G::Largo, 0xff5d4f99, A::Metalico, K::Aluminio, branco, "Harmony");
        m["detune"]    = vis (G::Padrao, 0xffb9bec6, A::Metalico, K::Aluminio, escuro);
        m["basssynth"] = vis (G::Largo, 0xff3b1f5c, A::Metalico, K::Colorido, branco, "Bass Synth");
        m["basssynth"].corKnob = juce::Colour (0xff4fd1c5);
        m["boost"]     = vis (G::Mini, 0xffe9e2cf, A::Liso, K::Bico, 0xff7a1f2b);
        m["overdrive"] = vis (G::Padrao, 0xffb5532f, A::Martelado, K::Saia, branco, "Drive");
        m["distortion"]= vis (G::Padrao, 0xff1b1b1e, A::Liso, K::Davies, 0xffe2533f, "Distorção");
        m["distortion"].faixa = juce::Colour (0xffe2533f);
        m["metal"]     = vis (G::Padrao, 0xff3a3d42, A::Escovado, K::Davies, 0xffff7a2f);
        m["fuzz"]      = vis (G::Largo, 0xff2f8f8a, A::Martelado, K::Creme, branco);
        m["octfuzz"]   = vis (G::Padrao, 0xffd9a21b, A::Sparkle, K::Creme, escuro, "Oct Fuzz");
        m["lofi"]      = vis (G::Padrao, 0xffcfc4a8, A::Fosco, K::Colorido, 0xff3a3228);
        m["amp"]       = vis (G::Cabecote, 0xff161616, A::Tolex, K::Bico, 0xff2a2216, "Amp");
        m["amp"].painel = juce::Colour (0xffc9a85c); m["amp"].corKnob = juce::Colour (0xff141414);
        m["cab"]       = vis (G::Caixa, 0xff5a3a22, A::Madeira, K::Aluminio, 0xffefe2c8, "Cab");
        m["basspreamp"]= vis (G::Largo, 0xff1a1b1e, A::Liso, K::Davies, escuro, "Bass DI");
        m["basspreamp"].painel = juce::Colour (0xffc0c4ca);
        m["acoustic"]  = vis (G::Padrao, 0xffd8b88a, A::Madeira, K::Creme, 0xff3b2a1a, "Acoustic");
        m["acoustic"].boca = true;
        m["acpreamp"]  = vis (G::Largo, 0xff2b2622, A::Liso, K::Davies, 0xffe6d3ad, "Acoustic Pre");
        m["acpreamp"].painel = juce::Colour (0xffd9c39a);
        m["eq"]        = vis (G::Largo, 0xffb8bdc4, A::Escovado, K::Davies, escuro, "Graphic EQ");
        m["parameq"]   = vis (G::Largo, 0xff5b6b7a, A::Liso, K::Davies, branco, "Para EQ");
        m["chorus"]    = vis (G::Padrao, 0xff8ec9e8, A::Sparkle, K::Aluminio, 0xff1b3a4b);
        m["flanger"]   = vis (G::Padrao, 0xff1e4d3a, A::Metalico, K::Saia, branco);
        m["phaser"]    = vis (G::Padrao, 0xff6e1a26, A::Liso, K::Aluminio, branco);
        m["univibe"]   = vis (G::Largo, 0xff4a2e22, A::Martelado, K::Bico, 0xffefe2c8, "Vibe");
        m["univibe"].corKnob = juce::Colour (0xffe8dcc0);
        m["vibrato"]   = vis (G::Padrao, 0xffb7a5d6, A::Fosco, K::Creme, 0xff2e2340);
        m["rotary"]    = vis (G::Duplo, 0xff8a5a32, A::Madeira, K::Aluminio, 0xffefe2c8, "Rotary");
        m["tremolo"]   = vis (G::Padrao, 0xffede3c8, A::Liso, K::Bico, 0xff5a3a22);
        m["tremolo"].corKnob = juce::Colour (0xff1a1a1a);
        m["slicer"]    = vis (G::Padrao, 0xff141416, A::Fosco, K::Davies, 0xff7cf27c);
        m["ring"]      = vis (G::Padrao, 0xff1aa6b7, A::Metalico, K::Colorido, branco, "Ring Mod");
        m["ring"].corKnob = juce::Colour (0xfff2c94c);
        m["delay"]     = vis (G::Padrao, 0xfff2f2f0, A::Liso, K::Aluminio, 0xff22252b);
        m["reverse"]   = vis (G::Padrao, 0xff1c2541, A::Metalico, K::Aluminio, 0xff9fb4ff, "Reverse");
        m["reverb"]    = vis (G::Largo, 0xff2b3a55, A::Sparkle, K::Aluminio, branco);
        m["spring"]    = vis (G::Padrao, 0xff3a2a20, A::Tolex, K::Bico, 0xffefe2c8, "Spring");
        m["spring"].corKnob = juce::Colour (0xffe8dcc0);
        m["shimmer"]   = vis (G::Largo, 0xffe8eef7, A::Metalico, K::Aluminio, 0xff3a3550);
        m["shimmer"].cor2 = juce::Colour (0xffc7b6ea);
        m["freeze"]    = vis (G::Mini, 0xff9fd4f0, A::Sparkle, K::Aluminio, 0xff123044);
        // variantes pelo modo (o mesmo pedal muda de "caixa" como pedais diferentes de verdade)
        m["delay#1"]   = vis (G::Padrao, 0xff5a6233, A::Martelado, K::Creme, 0xfff0e6c8, "Analog Delay");
        m["delay#2"]   = vis (G::Largo, 0xffcdbf9c, A::Fosco, K::Bico, 0xff3a2a1a, "Tape Echo");
        m["delay#2"].corKnob = juce::Colour (0xff1a1a1a); m["delay#2"].painel = juce::Colour (0xff2b2622);
        // cabeçotes: cada timbre com um visual próprio (cores genéricas, sem marcas)
        // amplificadores: desenhados como caixa de som (painel em cima, tela com falantes embaixo)
        auto cab = [&m] (const char* k, juce::uint32 tolex, A a, juce::uint32 painel, juce::uint32 texto, juce::uint32 knob,
                         juce::uint32 tela, int nf, const char* rot)
        {
            auto v = vis (G::Combo, tolex, a, K::Bico, texto, rot);
            v.painel = juce::Colour (painel); v.corKnob = juce::Colour (knob); v.tela = juce::Colour (tela); v.falantes = nf;
            m[k] = v;
        };
        cab ("amp#0", 0xff161616, A::Tolex,   0xffc8ccd2, 0xff1c1c1c, 0xff141414, 0xffbdbdb6, 2, "Amp Limpo");
        cab ("amp#1", 0xff161616, A::Tolex,   0xffc9a85c, 0xff2a2216, 0xff141414, 0xffc9b48a, 2, "Amp Crunch");
        cab ("amp#2", 0xff121212, A::Tolex,   0xff2b2d31, 0xffe2533f, 0xffd0d3d8, 0xff1a1a1a, 2, "Alto Ganho");
        cab ("amp#3", 0xff1a1a1a, A::Tolex,   0xff9aa0a8, 0xff16181c, 0xff141414, 0xff121212, 1, "Bass Amp");
        cab ("amp#4", 0xff3a1d17, A::Tolex,   0xffd8c9a8, 0xff3a1d17, 0xff1a1a1a, 0xff3a2a22, 2, "Brilhante");
        cab ("amp#5", 0xffc9b37e, A::Tolex,   0xff3b3228, 0xfff0e6c8, 0xffe8dcc0, 0xff6e4a32, 1, "Blues");
        cab ("amp#6", 0xff0e0e10, A::Tolex,   0xff4a4e55, 0xffff6a3d, 0xff101010, 0xff141414, 2, "Metal");
        cab ("amp#7", 0xff20242a, A::Tolex,   0xff1b1b1b, 0xff9fd0ff, 0xffc0c4ca, 0xff2a2a2a, 1, "Jazz");
        cab ("amp#8", 0xff2a2d33, A::Tolex,   0xff0f1012, 0xff5fd3e6, 0xffc0c4ca, 0xff2b2d31, 4, "Bass Pro");
        cab ("amp#9", 0xff6b4a2e, A::Madeira, 0xffe6d3ad, 0xff3b2a1a, 0xff3b2a1a, 0xff3a2a1a, 1, "Acústico");
        m["amp"] = m["amp#0"];

        // caixas: quantidade de falantes e acabamento por tipo
        auto cx = [&m] (const char* k, juce::uint32 cor, A a, juce::uint32 tela, int nf, const char* rot)
        {
            auto v = vis (G::Caixa, cor, a, K::Aluminio, 0xffefe2c8, rot);
            v.tela = juce::Colour (tela); v.falantes = nf;
            m[k] = v;
        };
        cx ("cab#0",  0xff5a3a22, A::Madeira, 0xff1d1b19, 1, "Cab 1x12");
        cx ("cab#1",  0xff161616, A::Tolex,   0xff1d1b19, 4, "Cab 4x12");
        cx ("cab#2",  0xff1a1a1a, A::Tolex,   0xff2b2d31, 4, "Bass 4x10");
        cx ("cab#3",  0xff1a1a1a, A::Tolex,   0xff121212, 1, "Bass 1x15");
        cx ("cab#4",  0xff161616, A::Tolex,   0xffbdbdb6, 2, "Cab 2x12");
        cx ("cab#5",  0xff2e5a4a, A::Tolex,   0xffd9c79b, 1, "Cab 1x10");
        cx ("cab#6",  0xff1c1a18, A::Tolex,   0xffc9b48a, 4, "Vintage 4x12");
        cx ("cab#7",  0xff121212, A::Tolex,   0xff1a1a1a, 2, "Cab 2x12");
        cx ("cab#8",  0xff141414, A::Tolex,   0xff26282c, 8, "Bass 8x10");
        cx ("cab#9",  0xff2a2d33, A::Tolex,   0xff1d1f23, 2, "Bass 2x10");
        cx ("cab#10", 0xff8a5a32, A::Madeira, 0xff3a2a1a, 1, "Acoustic");
        cx ("cab#11", 0xff3a3d42, A::Escovado, 0xff26282d, 0, "Direto");
        cx ("cab#12", 0xff1a1a1a, A::Tolex,   0xff2b2d31, 1, "Bass 1x12");
        cx ("cab#13", 0xff161616, A::Tolex,   0xff26282c, 4, "Bass 4x10 HF");

        // combos (amplificador + falante na mesma caixa)
        auto co = [&m] (const char* k, juce::uint32 tolex, A a, juce::uint32 painel, juce::uint32 texto, juce::uint32 knob,
                        juce::uint32 tela, int nf, const char* rot)
        {
            auto v = vis (G::Combo, tolex, a, K::Bico, texto, rot);
            v.painel = juce::Colour (painel); v.corKnob = juce::Colour (knob); v.tela = juce::Colour (tela); v.falantes = nf;
            m[k] = v;
        };
        co ("combo#0",  0xff161616, A::Tolex,   0xffc8ccd2, 0xff1c1c1c, 0xff141414, 0xffbdbdb6, 2, "Limpo 2x12");
        co ("combo#1",  0xff3a1d17, A::Tolex,   0xffd8c9a8, 0xff3a1d17, 0xff1a1a1a, 0xff3a2a22, 2, "Brilhante 2x12");
        co ("combo#2",  0xffc9b37e, A::Tolex,   0xff3b3228, 0xfff0e6c8, 0xffe8dcc0, 0xff6e4a32, 1, "Blues 1x12");
        co ("combo#3",  0xff161616, A::Tolex,   0xffc9a85c, 0xff2a2216, 0xff141414, 0xffc9b48a, 2, "Britânico 2x12");
        co ("combo#4",  0xff121212, A::Tolex,   0xff2b2d31, 0xffe2533f, 0xffd0d3d8, 0xff1a1a1a, 2, "Alto Ganho 2x12");
        co ("combo#5",  0xff0e0e10, A::Tolex,   0xff4a4e55, 0xffff6a3d, 0xff101010, 0xff141414, 2, "Metal 2x12");
        co ("combo#6",  0xff20242a, A::Tolex,   0xff1b1b1b, 0xff9fd0ff, 0xffc0c4ca, 0xff2a2a2a, 1, "Jazz 1x12");
        co ("combo#7",  0xff2e5a4a, A::Tolex,   0xffe9e2cf, 0xff2e5a4a, 0xff1a1a1a, 0xffd9c79b, 1, "Mini 1x10");
        co ("combo#8",  0xff1a1a1a, A::Tolex,   0xff9aa0a8, 0xff16181c, 0xff141414, 0xff121212, 1, "Baixo 1x15");
        co ("combo#9",  0xff2a2d33, A::Tolex,   0xff0f1012, 0xff5fd3e6, 0xffc0c4ca, 0xff2b2d31, 2, "Baixo 2x10");
        co ("combo#10", 0xff8a5a32, A::Madeira, 0xffe6d3ad, 0xff3b2a1a, 0xff3b2a1a, 0xff3a2a1a, 1, "Violão");
        m["combo"] = m["combo#2"];

        // cubos de guitarra (cores genéricas, sem marcas)
        co ("cuboguitarra#0", 0xff161616, A::Tolex,   0xffc8ccd2, 0xff1c1c1c, 0xff141414, 0xffbdbdb6, 2, "Limpo 2x12");
        co ("cuboguitarra#1", 0xff3a1d17, A::Tolex,   0xffd8c9a8, 0xff3a1d17, 0xff1a1a1a, 0xff3a2a22, 2, "Brilhante 2x12");
        co ("cuboguitarra#2", 0xffc9b37e, A::Tolex,   0xff3b3228, 0xfff0e6c8, 0xffe8dcc0, 0xff6e4a32, 1, "Blues 1x12");
        co ("cuboguitarra#3", 0xff7a1f1f, A::Tolex,   0xffe9e2cf, 0xff5a1414, 0xff1a1a1a, 0xffd9c79b, 1, "Crunch 1x12");
        co ("cuboguitarra#4", 0xff161616, A::Tolex,   0xffc9a85c, 0xff2a2216, 0xff141414, 0xffc9b48a, 2, "Britânico 2x12");
        co ("cuboguitarra#5", 0xff1c1a18, A::Tolex,   0xffc9a85c, 0xff2a2216, 0xff141414, 0xffc9b48a, 4, "Rock 4x12");
        co ("cuboguitarra#6", 0xff121212, A::Tolex,   0xff2b2d31, 0xffe2533f, 0xffd0d3d8, 0xff1a1a1a, 2, "Alto Ganho 2x12");
        co ("cuboguitarra#7", 0xff0e0e10, A::Tolex,   0xff4a4e55, 0xffff6a3d, 0xff101010, 0xff141414, 4, "Metal 4x12");
        co ("cuboguitarra#8", 0xff20242a, A::Tolex,   0xff1b1b1b, 0xff9fd0ff, 0xffc0c4ca, 0xff2a2a2a, 1, "Jazz 1x12");
        co ("cuboguitarra#9", 0xff2e5a4a, A::Tolex,   0xffe9e2cf, 0xff2e5a4a, 0xff1a1a1a, 0xffd9c79b, 1, "Mini 1x10");
        m["cuboguitarra"] = m["cuboguitarra#0"];

        // cubos de baixo (cores genéricas, sem marcas)
        co ("cubobaixo#0", 0xff1a1a1a, A::Tolex,    0xff9aa0a8, 0xff16181c, 0xff141414, 0xff121212, 1, "Valvulado 1x15");
        co ("cubobaixo#1", 0xff2a2d33, A::Tolex,    0xff0f1012, 0xff5fd3e6, 0xffc0c4ca, 0xff2b2d31, 4, "Moderno 4x10");
        co ("cubobaixo#2", 0xff2a2d33, A::Tolex,    0xff0f1012, 0xff5fd3e6, 0xffc0c4ca, 0xff2b2d31, 2, "Moderno 2x10");
        co ("cubobaixo#3", 0xffd9dadc, A::Escovado, 0xff1b1c1f, 0xfff2f3f5, 0xffc0c4ca, 0xff3a3d42, 2, "Hi-fi 2x10");
        co ("cubobaixo#4", 0xff121212, A::Tolex,    0xffc9a85c, 0xff2a2216, 0xff141414, 0xffc9b48a, 4, "Rock 4x10");
        co ("cubobaixo#5", 0xff3a1d17, A::Tolex,    0xff2b2d31, 0xffff6a3d, 0xff101010, 0xff1a1a1a, 1, "Drive 1x15");
        co ("cubobaixo#6", 0xff24435e, A::Tolex,    0xffe9e2cf, 0xff24435e, 0xff1a1a1a, 0xff1d1f23, 1, "Ensaio 1x12");
        co ("cubobaixo#7", 0xff0e0e10, A::Tolex,    0xff4a4e55, 0xfff0e6c8, 0xff101010, 0xff1a1a1a, 8, "Stack 8x10");
        m["cubobaixo"] = m["cubobaixo#0"];

        m["reverb#0"]  = vis (G::Largo, 0xff3b4a3a, A::Sparkle, K::Aluminio, branco, "Room");
        m["reverb#2"]  = vis (G::Largo, 0xffb9bec6, A::Escovado, K::Davies, 0xff22252b, "Plate");
        return m;
    }();
    return t;
}

juce::uint32 semente (const juce::String& s) { return (juce::uint32) s.hashCode(); }
} // namespace

const Visual& visualDe (const Effect& fx)
{
    static const Visual padrao;
    auto& t = tabela();
    // pedais com variante visual pelo 1º parâmetro de escolha (modo/tipo)
    const std::string id = fx.id();
    if (id == "delay" || id == "reverb" || id == "amp" || id == "cab" || id == "combo" || id == "cubobaixo" || id == "cuboguitarra")
    {
        for (int k = 0; k < fx.numParams(); ++k)
            if (fx.paramInfo (k).escolhas != nullptr)
            {
                auto iv = t.find (id + "#" + std::to_string ((int) std::lround (fx.getParam (k))));
                if (iv != t.end()) return iv->second;
                break;
            }
    }
    auto it = t.find (id);
    return it != t.end() ? it->second : padrao;
}

juce::Colour corPedal (const Effect& fx)
{
    auto& t = tabela();
    return t.count (fx.id()) ? visualDe (fx).cor : corCategoria (fx.categoria());
}

juce::String rotuloPedal (const Effect& fx)
{
    const auto& v = visualDe (fx);
    return utf8 (v.rotulo != nullptr ? v.rotulo : fx.nome());
}

juce::String descricaoPedal (const Effect& fx)
{
    static const std::map<std::string, const char*> d = {
        { "expr", "Controla outro pedal com o pé" }, { "metronome", "Clique no tempo, com acento e tap" }, { "looper", "Grava e repete trechos (60 s)" },
        { "gate", "Corta o chiado entre as notas" }, { "comp", "Iguala o volume, mais sustain" },
        { "limiter", "Segura os picos de volume" }, { "swell", "Ataque em volume, efeito de violino" },
        { "volume", "Pedal de volume" }, { "wah", "Wah de pedal ou automático" },
        { "envfilter", "Filtro que segue a palheta (funk)" }, { "octaver", "Oitava abaixo e acima" },
        { "pitch", "Muda o tom / whammy" }, { "harmonizer", "Vozes em intervalos (terças, quintas)" },
        { "detune", "Dobra levemente desafinada" }, { "basssynth", "Synth de baixo (sub e filtro)" },
        { "boost", "Mais volume e brilho, limpo" }, { "overdrive", "Saturação suave de válvula" },
        { "distortion", "Distorção rock" }, { "metal", "Alto ganho com médios cavados" },
        { "fuzz", "Fuzz clássico, grosso" }, { "octfuzz", "Fuzz com oitava acima" },
        { "lofi", "Bitcrusher e taxa reduzida" }, { "amp", "Simulador de amplificador" },
        { "cab", "Caixa / resposta de falante" }, { "combo", "Amplificador com falante: guitarra, baixo e violão" },
        { "cuboguitarra", "Cubo de guitarra: limpo ao metal, reverb e tremolo" },
        { "cubobaixo","Cubo de baixo: 1x15, 2x10, 4x10, 8x10, com compressor" }, { "basspreamp", "Pré de baixo com DI" },
        { "drums", "Bateria eletrônica: rock, funk, samba, bossa, baião..." },
        { "acoustic", "Faz a guitarra soar como violão" }, { "acpreamp", "Pré para violão (anti-microfonia)" },
        { "eq", "EQ gráfico de bandas" }, { "parameq", "EQ paramétrico de precisão" },
        { "chorus", "Dobra com modulação" }, { "flanger", "Jato / varredura metálica" },
        { "phaser", "Varredura de fase" }, { "univibe", "Pulsação líquida, anos 60" },
        { "vibrato", "Variação de afinação" }, { "rotary", "Caixa rotativa lenta/rápida" },
        { "tremolo", "Variação de volume" }, { "slicer", "Picota o som no ritmo" },
        { "ring", "Modulador em anel, metálico" }, { "delay", "Eco digital, analógico ou fita" },
        { "reverse", "Eco ao contrário" }, { "reverb", "Sala, hall ou placa" },
        { "spring", "Mola de amplificador" }, { "shimmer", "Reverb com oitava, etéreo" },
        { "freeze", "Congela o som num pad" } };
    auto it = d.find (fx.id());
    return it != d.end() ? utf8 (it->second) : nomeCategoria (fx.categoria());
}

int indiceBalanco (const Effect& fx)
{
    const std::string id = fx.id();
    if (id == "expr" || id == "volume") return 0;
    if (id == "wah") return 1;
    return -1;
}

juce::Rectangle<float> areaGabinete (const Visual& v, juce::Rectangle<float> e)
{
    float f = 0.82f;
    switch (v.gab)
    {
        case Gabinete::Mini:      f = 0.64f; break;
        case Gabinete::Padrao:    f = 0.80f; break;
        case Gabinete::Largo:     f = 0.97f; break;
        case Gabinete::Duplo:     f = 1.0f;  break;
        case Gabinete::Expressao: f = 0.76f; break;
        case Gabinete::Cabecote:  f = 1.0f;  break;
        case Gabinete::Caixa:     f = 0.97f; break;
        case Gabinete::Combo:     f = 1.0f;  break;
    }
    auto r = e.withSizeKeepingCentre (e.getWidth() * f, e.getHeight());
    if (v.gab == Gabinete::Mini) r = r.withTrimmedTop (e.getHeight() * 0.05f);   // mini é mais baixo também
    if (eCaixaDeSom (v))
    {
        // caixa de som: espaço para a alça em cima e os pés embaixo; não fica mais alta que 1,2x a largura
        r = r.withTrimmedTop (juce::jmax (12.0f, e.getHeight() * 0.07f)).withTrimmedBottom (e.getHeight() * 0.025f);
        if (r.getHeight() > r.getWidth() * 1.2f) r = r.withTrimmedTop (r.getHeight() - r.getWidth() * 1.2f);
    }
    return r;
}

bool eCaixaDeSom (const Visual& v) { return v.gab == Gabinete::Combo || v.gab == Gabinete::Caixa; }

// alça de couro em cima, cantoneiras de metal e pés de borracha (desenhados fora do retângulo da caixa)
static void desenharFerragensCaixa (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float k = juce::jmin (r.getWidth(), r.getHeight());

    // pés
    const float ph = juce::jmax (3.0f, r.getHeight() * 0.022f), pw = r.getWidth() * 0.13f;
    for (float x : { r.getX() + r.getWidth() * 0.06f, r.getRight() - r.getWidth() * 0.06f - pw })
    {
        g.setColour (juce::Colour (0xff0b0b0c));
        g.fillRoundedRectangle (x, r.getBottom() - 1.0f, pw, ph + 1.0f, ph * 0.45f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (x + 2.0f, r.getBottom(), pw - 4.0f, 1.0f);
    }

    // alça: presilhas metálicas e a tira arqueada
    const float aw = r.getWidth() * 0.40f, ah = juce::jmax (7.0f, r.getHeight() * 0.06f);
    const float ax = r.getCentreX() - aw * 0.5f, ay = r.getY();
    juce::Path tira;
    tira.startNewSubPath (ax + aw * 0.08f, ay + 1.0f);
    tira.cubicTo (ax + aw * 0.10f, ay - ah * 1.35f, ax + aw * 0.90f, ay - ah * 1.35f, ax + aw * 0.92f, ay + 1.0f);
    const juce::PathStrokeType grossa (ah * 0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path contorno;
    grossa.createStrokedPath (contorno, tira);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (contorno, juce::AffineTransform::translation (0.0f, 2.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a524a), 0.0f, ay - ah * 1.2f, juce::Colour (0xff221f1c), 0.0f, ay, false));
    g.fillPath (contorno);
    g.setColour (juce::Colours::white.withAlpha (0.30f));
    g.strokePath (contorno, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.18f));   // costura
    juce::Path costura;
    juce::PathStrokeType (1.0f).createDashedStroke (costura, tira, std::array<float, 2> { 3.0f, 3.0f }.data(), 2);
    g.fillPath (costura);
    for (float x : { ax, ax + aw * 0.84f })
    {
        auto pres = juce::Rectangle<float> (x, ay + 1.0f, aw * 0.16f, juce::jmax (4.0f, ah * 0.55f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe3e6ea), 0.0f, pres.getY(), juce::Colour (0xff6a6e75), 0.0f, pres.getBottom(), false));
        g.fillRoundedRectangle (pres, 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (pres, 1.5f, 0.8f);
    }

    // cantoneiras de metal nos 4 cantos, com rebite
    const float c = juce::jlimit (7.0f, 18.0f, k * 0.085f);
    for (int i = 0; i < 4; ++i)
    {
        const bool dir = (i & 1) != 0, baixo = (i & 2) != 0;
        const float x0 = dir ? r.getRight() : r.getX(), y0 = baixo ? r.getBottom() : r.getY();
        const float sx = dir ? -1.0f : 1.0f, sy = baixo ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath (x0, y0);
        p.lineTo (x0 + sx * c, y0);
        p.quadraticTo (x0 + sx * c * 0.55f, y0 + sy * c * 0.45f, x0 + sx * c * 0.45f, y0 + sy * c * 0.55f);
        p.quadraticTo (x0 + sx * c * 0.45f, y0 + sy * c * 0.55f, x0, y0 + sy * c);
        p.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillPath (p, juce::AffineTransform::translation (sx * 0.8f, 1.2f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f3), x0, y0, juce::Colour (0xff595d64), x0 + sx * c, y0 + sy * c, false));
        g.fillPath (p);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (p, juce::PathStrokeType (0.8f));
        g.setColour (juce::Colour (0xff3a3d42));
        g.fillEllipse (juce::Rectangle<float> (c * 0.2f, c * 0.2f).withCentre ({ x0 + sx * c * 0.3f, y0 + sy * c * 0.3f }));
    }
}

//==============================================================================
static void texturaPontos (juce::Graphics& g, juce::Rectangle<float> r, juce::Random& rnd, int n, float tamMin, float tamMax,
                           juce::Colour c1, juce::Colour c2, float aMin, float aMax)
{
    for (int i = 0; i < n; ++i)
    {
        const float s = tamMin + rnd.nextFloat() * (tamMax - tamMin);
        const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        g.setColour ((rnd.nextBool() ? c1 : c2).withAlpha (aMin + rnd.nextFloat() * (aMax - aMin)));
        g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
    }
}

static void pintarAcabamento (juce::Graphics& g, const Visual& v, juce::Rectangle<float> r, juce::Random& rnd)
{
    const auto c = v.cor;
    const auto c2 = v.cor2.isTransparent() ? c : v.cor2;
    switch (v.acab)
    {
        case Acabamento::Liso:
            g.setGradientFill (juce::ColourGradient (c.brighter (0.12f), 0.0f, r.getY(), c2.darker (0.18f), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            break;
        case Acabamento::Fosco:
            g.setGradientFill (juce::ColourGradient (c.brighter (0.04f), 0.0f, r.getY(), c2.darker (0.06f), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            texturaPontos (g, r, rnd, (int) (r.getWidth() * r.getHeight() / 40.0f), 0.8f, 1.4f, juce::Colours::white, juce::Colours::black, 0.02f, 0.05f);
            break;
        case Acabamento::Martelado:
        {
            g.setColour (c.darker (0.1f));
            g.fillRect (r);
            const float w = r.getWidth();
            for (int i = 0; i < 160; ++i)
            {
                const float s = w * (0.05f + rnd.nextFloat() * 0.09f);
                const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
                const auto t = rnd.nextBool() ? c.brighter (0.05f + rnd.nextFloat() * 0.15f) : c.darker (0.05f + rnd.nextFloat() * 0.15f);
                g.setGradientFill (juce::ColourGradient (t.withAlpha (0.7f), x - s * 0.2f, y - s * 0.2f, t.withAlpha (0.0f), x + s * 0.5f, y + s * 0.5f, true));
                g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
            }
            break;
        }
        case Acabamento::Metalico:
        {
            juce::ColourGradient gr (c.brighter (0.35f), r.getX(), r.getY(), c2.darker (0.25f), r.getRight(), r.getBottom(), false);
            gr.addColour (0.45, c.darker (0.12f));
            gr.addColour (0.7, c2.brighter (0.15f));
            g.setGradientFill (gr);
            g.fillRect (r);
            texturaPontos (g, r, rnd, (int) (r.getWidth() * r.getHeight() / 30.0f), 0.6f, 1.2f, juce::Colours::white, juce::Colours::black, 0.02f, 0.06f);
            break;
        }
        case Acabamento::Sparkle:
            g.setGradientFill (juce::ColourGradient (c.brighter (0.1f), 0.0f, r.getY(), c2.darker (0.2f), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            texturaPontos (g, r, rnd, (int) (r.getWidth() * r.getHeight() / 14.0f), 0.7f, 1.6f, juce::Colours::white, c.brighter (0.8f), 0.15f, 0.8f);
            break;
        case Acabamento::Escovado:
        {
            g.setGradientFill (juce::ColourGradient (c.brighter (0.15f), r.getX(), 0.0f, c.darker (0.1f), r.getRight(), 0.0f, false));
            g.fillRect (r);
            for (float y = r.getY(); y < r.getBottom(); y += 1.3f)
            {
                g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.02f + rnd.nextFloat() * 0.05f));
                g.fillRect (r.getX(), y, r.getWidth(), 0.7f);
            }
            break;
        }
        case Acabamento::Madeira:
        {
            g.setGradientFill (juce::ColourGradient (c.brighter (0.15f), r.getX(), 0.0f, c.darker (0.1f), r.getRight(), 0.0f, false));
            g.fillRect (r);
            // veios verticais ondulados
            for (int i = 0; i < 26; ++i)
            {
                juce::Path p;
                float x = r.getX() + rnd.nextFloat() * r.getWidth();
                const float amp = 1.0f + rnd.nextFloat() * 3.0f, per = 30.0f + rnd.nextFloat() * 60.0f, fase = rnd.nextFloat() * 6.0f;
                p.startNewSubPath (x, r.getY());
                for (float y = r.getY(); y <= r.getBottom(); y += 4.0f)
                    p.lineTo (x + amp * std::sin (fase + y / per * kTwoPi), y);
                g.setColour (c.darker (0.3f + rnd.nextFloat() * 0.4f).withAlpha (0.18f + rnd.nextFloat() * 0.2f));
                g.strokePath (p, juce::PathStrokeType (0.6f + rnd.nextFloat() * 1.4f));
            }
            break;
        }
        case Acabamento::Tolex:
        {
            g.setColour (c);
            g.fillRect (r);
            texturaPontos (g, r, rnd, (int) (r.getWidth() * r.getHeight() / 6.0f), 1.0f, 2.2f, juce::Colours::white, juce::Colours::black, 0.03f, 0.09f);
            break;
        }
    }
}

void desenharGabinete (juce::Graphics& g, const Visual& v, juce::Rectangle<float> r, const juce::String& rotulo,
                       juce::Rectangle<float> areaNome, juce::Rectangle<float> areaPainel, bool comNome)
{
    juce::Random rnd ((juce::int64) semente (rotulo) + 7);
    const float canto = juce::jmin (r.getWidth(), r.getHeight()) * (v.gab == Gabinete::Cabecote || v.gab == Gabinete::Combo ? 0.05f : 0.08f);
    juce::Path forma;
    forma.addRoundedRectangle (r, canto);

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (forma);
        pintarAcabamento (g, v, r, rnd);

        if (v.gab == Gabinete::Caixa || v.gab == Gabinete::Combo)
        {
            // tela de alto-falante (tecido trançado), com os cones aparecendo por trás
            auto tela = v.gab == Gabinete::Caixa
                          ? r.reduced (r.getWidth() * 0.08f).withTrimmedTop (r.getHeight() * 0.36f)
                          : r.reduced (r.getWidth() * 0.07f, 0.0f).withTrimmedTop (r.getHeight() * 0.42f).withTrimmedBottom (r.getHeight() * 0.045f);
            desenharTela (g, v, tela);
        }
        if (v.gab == Gabinete::Cabecote)
        {
            // grade embaixo do painel
            auto grade = r.reduced (r.getWidth() * 0.06f).withTrimmedTop (r.getHeight() * 0.70f).withTrimmedBottom (r.getHeight() * 0.21f);
            g.setColour (juce::Colour (0xff2a2620));
            g.fillRoundedRectangle (grade, 3.0f);
            g.setColour (juce::Colour (0xffc9a85c).withAlpha (0.25f));
            for (float y = grade.getY() + 2.0f; y < grade.getBottom(); y += 3.0f) g.fillRect (grade.getX(), y, grade.getWidth(), 1.2f);
            g.setColour (v.painel);
            g.drawRoundedRectangle (grade, 3.0f, 1.5f);
        }
        if (! v.painel.isTransparent() && ! areaPainel.isEmpty())
        {
            Visual vp = v; vp.cor = v.painel; vp.acab = Acabamento::Escovado; vp.cor2 = {};
            juce::Graphics::ScopedSaveState s2 (g);
            g.reduceClipRegion (areaPainel.toNearestInt());
            pintarAcabamento (g, vp, areaPainel, rnd);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawRect (areaPainel, 1.0f);
        }
        if (! v.faixa.isTransparent())
        {
            auto f = juce::Rectangle<float> (r.getX(), areaNome.getY() - r.getHeight() * 0.015f, r.getWidth(), areaNome.getHeight() + r.getHeight() * 0.03f);
            g.setColour (v.faixa);
            g.fillRect (f);
        }
        if (v.boca)
        {
            const float rb = r.getWidth() * 0.2f;
            const auto cb = juce::Point<float> (r.getCentreX(), areaNome.getBottom() + rb * 0.9f);
            auto bocaR = juce::Rectangle<float> (rb * 2.0f, rb * 2.0f).withCentre (cb);
            for (int k = 3; k >= 1; --k)
            {
                g.setColour (k % 2 ? juce::Colour (0xff3b2a1a) : juce::Colour (0xffe9d6b0));
                g.fillEllipse (bocaR.expanded (rb * 0.07f * (float) k));
            }
            g.setColour (juce::Colour (0xff120c08));
            g.fillEllipse (bocaR);
        }

        // reflexo especular no terço de cima e sombra nas bordas (volume)
        if (v.acab != Acabamento::Fosco && v.acab != Acabamento::Tolex)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), r.getX(), r.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.35f, false));
            g.fillRect (r.withHeight (r.getHeight() * 0.35f));
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), r.getCentreX(), r.getCentreY(),
                                                 juce::Colours::black.withAlpha (0.28f), r.getX(), r.getY(), true));
        g.fillRect (r);
    }

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (forma, juce::PathStrokeType (1.4f));
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.drawRoundedRectangle (r.reduced (1.5f), canto, 1.0f);

    if (eCaixaDeSom (v))
        desenharFerragensCaixa (g, r);
    // parafusos da tampa
    else if (v.gab != Gabinete::Expressao)
    {
        const float rp = juce::jlimit (1.8f, 4.0f, r.getWidth() * 0.028f);
        const float m = canto * 0.7f + rp;
        for (auto p : { r.getTopLeft() + juce::Point<float> (m, m), r.getTopRight() + juce::Point<float> (-m, m),
                        r.getBottomLeft() + juce::Point<float> (m, -m), r.getBottomRight() + juce::Point<float> (-m, -m) })
            desenharParafuso (g, p, rp);
    }

    // serigrafia do nome
    if (comNome && ! areaNome.isEmpty())
    {
        const float fs = juce::jlimit (9.0f, 30.0f, areaNome.getHeight() * 0.8f);
        g.setFont (juce::FontOptions (fs, juce::Font::bold).withKerningFactor (0.04f));
        // cor do que está por baixo do nome (faixa, painel ou o próprio gabinete); se o texto ficou parecido, troca
        auto base = v.cor;
        if (! v.faixa.isTransparent()) base = v.faixa;
        else if (! v.painel.isTransparent() && areaPainel.contains (areaNome.getCentre())) base = v.painel;
        auto corNome = v.corTexto;
        if (std::abs (corNome.getPerceivedBrightness() - base.getPerceivedBrightness()) < 0.25f)
            corNome = base.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff1c1c1c) : juce::Colour (0xffeee2c8);
        g.setColour (corNome.getPerceivedBrightness() > 0.5f ? juce::Colours::black.withAlpha (0.35f) : juce::Colours::white.withAlpha (0.18f));
        g.drawFittedText (rotulo, areaNome.translated (0.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
        g.setColour (corNome);
        g.drawFittedText (rotulo, areaNome.toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
}

//==============================================================================
void desenharTela (juce::Graphics& g, const Visual& v, juce::Rectangle<float> tela)
{
    const auto c = v.tela;
    const bool clara = c.getPerceivedBrightness() > 0.45f;
    g.setColour (c);
    g.fillRoundedRectangle (tela, 4.0f);

    // cones por trás do tecido (sombra + aro), em grade conforme a quantidade
    const int nf = v.falantes;
    if (nf > 0)
    {
        const int cols = nf == 1 ? 1 : 2;
        const int rows = juce::jmax (1, nf / cols);
        const float cw = tela.getWidth() / (float) cols, ch = tela.getHeight() / (float) rows;
        const float raio = juce::jmin (cw, ch) * 0.43f;
        for (int rr = 0; rr < rows; ++rr)
            for (int cc = 0; cc < cols; ++cc)
            {
                const juce::Point<float> ctr (tela.getX() + cw * ((float) cc + 0.5f), tela.getY() + ch * ((float) rr + 0.5f));
                auto cone = juce::Rectangle<float> (raio * 2.0f, raio * 2.0f).withCentre (ctr);
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (clara ? 0.30f : 0.55f), ctr.x, ctr.y,
                                                         juce::Colours::black.withAlpha (clara ? 0.10f : 0.20f), ctr.x + raio, ctr.y, true));
                g.fillEllipse (cone);
                g.setColour (clara ? juce::Colours::black.withAlpha (0.22f) : juce::Colours::white.withAlpha (0.13f));
                g.drawEllipse (cone, juce::jmax (1.0f, raio * 0.06f));
                g.drawEllipse (cone.reduced (raio * 0.12f), 0.8f);   // borda da suspensão
                g.setColour ((clara ? juce::Colours::black : juce::Colours::white).withAlpha (0.10f));
                g.fillEllipse (cone.withSizeKeepingCentre (raio * 0.55f, raio * 0.55f));   // calota
            }
    }

    // trama do tecido
    g.setColour ((clara ? juce::Colours::black : c.brighter (0.9f)).withAlpha (clara ? 0.10f : 0.16f));
    for (float x = tela.getX(); x < tela.getRight(); x += 3.0f) g.fillRect (x, tela.getY(), 1.0f, tela.getHeight());
    for (float y = tela.getY(); y < tela.getBottom(); y += 3.0f) g.fillRect (tela.getX(), y, tela.getWidth(), 1.0f);

    // friso em volta (cor do painel, ou creme)
    g.setColour (v.painel.isTransparent() ? juce::Colour (0xffd9c79b) : v.painel.withMultipliedBrightness (1.1f));
    g.drawRoundedRectangle (tela, 4.0f, 2.0f);
}

//==============================================================================
void desenharKnob (juce::Graphics& g, EstiloKnob e, juce::Point<float> c, float r, float v, juce::Colour corKnob)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    const float ang = juce::jmap (v, -2.45f, 2.45f);
    auto caixa = [c] (float rr) { return juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c); };
    const auto ponta = [c, ang] (float rr) { return c.getPointOnCircumference (rr, ang); };

    // sombra projetada
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (caixa (r * 1.02f).translated (r * 0.08f, r * 0.16f));

    switch (e)
    {
        case EstiloKnob::Saia:
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3d44), c.x - r, c.y - r, juce::Colour (0xff0e0f12), c.x + r, c.y + r, false));
            g.fillEllipse (caixa (r));
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            for (int i = 0; i < 28; ++i)
            {
                const float a = kTwoPi * (float) i / 28.0f;
                g.drawLine ({ c.getPointOnCircumference (r * 0.82f, a), c.getPointOnCircumference (r * 0.98f, a) }, 0.8f);
            }
            const float rt = r * 0.72f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4e57), c.x - rt * 0.5f, c.y - rt * 0.6f, juce::Colour (0xff15171b), c.x + rt, c.y + rt, true));
            g.fillEllipse (caixa (rt));
            g.setColour (juce::Colours::white);
            g.drawLine ({ c.getPointOnCircumference (rt * 0.25f, ang), ponta (r * 0.95f) }, juce::jmax (1.2f, r * 0.12f));
            break;
        }
        case EstiloKnob::Bico:
        {
            // base redonda pequena + "bico" apontando o valor
            juce::Path bico;
            const float rb = r * 0.55f;
            bico.addEllipse (caixa (rb));
            juce::Path seta;
            seta.startNewSubPath (c.getPointOnCircumference (rb * 0.9f, ang - 1.2f));
            seta.lineTo (ponta (r * 1.05f));
            seta.lineTo (c.getPointOnCircumference (rb * 0.9f, ang + 1.2f));
            seta.closeSubPath();
            bico.addPath (seta);
            g.setGradientFill (juce::ColourGradient (corKnob.brighter (0.4f), c.x - r, c.y - r, corKnob.darker (0.5f), c.x + r, c.y + r, false));
            g.fillPath (bico);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.strokePath (bico, juce::PathStrokeType (0.8f));
            g.setColour (corKnob.getPerceivedBrightness() > 0.5f ? juce::Colours::black : juce::Colours::white);
            g.drawLine ({ c, ponta (r * 0.92f) }, juce::jmax (1.0f, r * 0.08f));
            break;
        }
        case EstiloKnob::Creme:
        {
            const auto base = juce::Colour (0xffe8dcc0);
            g.setColour (base.darker (0.35f));
            g.fillEllipse (caixa (r));
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            for (int i = 0; i < 24; ++i)
            {
                const float a = kTwoPi * (float) i / 24.0f;
                g.drawLine ({ c.getPointOnCircumference (r * 0.8f, a), c.getPointOnCircumference (r * 0.99f, a) }, 1.0f);
            }
            g.setGradientFill (juce::ColourGradient (base.brighter (0.2f), c.x - r * 0.5f, c.y - r * 0.6f, base.darker (0.2f), c.x + r, c.y + r, true));
            g.fillEllipse (caixa (r * 0.78f));
            g.setColour (juce::Colour (0xff1a1a1a));
            g.fillEllipse (caixa (r * 0.11f).withCentre (ponta (r * 0.55f)));
            break;
        }
        case EstiloKnob::Aluminio:
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f3), c.x - r, c.y - r, juce::Colour (0xff6c7178), c.x + r, c.y + r, false));
            g.fillEllipse (caixa (r));
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            for (int i = 0; i < 44; ++i)
            {
                const float a = kTwoPi * (float) i / 44.0f;
                g.drawLine ({ c.getPointOnCircumference (r * 0.86f, a), c.getPointOnCircumference (r * 0.99f, a) }, 0.6f);
            }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f8fa), c.x - r * 0.4f, c.y - r * 0.5f, juce::Colour (0xff9da2aa), c.x + r * 0.6f, c.y + r * 0.6f, true));
            g.fillEllipse (caixa (r * 0.8f));
            g.setColour (juce::Colours::black.withAlpha (0.06f));
            for (float rr = r * 0.15f; rr < r * 0.8f; rr += r * 0.09f) g.drawEllipse (caixa (rr), 0.6f);
            g.setColour (juce::Colour (0xff1a1a1a));
            g.drawLine ({ c.getPointOnCircumference (r * 0.35f, ang), ponta (r * 0.78f) }, juce::jmax (1.2f, r * 0.11f));
            break;
        }
        case EstiloKnob::Davies:
        {
            g.setColour (juce::Colour (0xff101113));
            g.fillEllipse (caixa (r));
            for (int i = 0; i < 16; ++i)   // caneluras
            {
                const float a = kTwoPi * (float) i / 16.0f;
                g.setColour ((i % 2 ? juce::Colours::white : juce::Colours::black).withAlpha (i % 2 ? 0.12f : 0.3f));
                juce::Path f;
                f.addPieSegment (caixa (r), a, a + kTwoPi / 16.0f, 0.78f);
                g.fillPath (f);
            }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3c42), c.x - r * 0.4f, c.y - r * 0.5f, juce::Colour (0xff0c0d0f), c.x + r * 0.5f, c.y + r * 0.6f, true));
            g.fillEllipse (caixa (r * 0.76f));
            g.setColour (juce::Colours::white);
            g.drawLine ({ c.getPointOnCircumference (r * 0.3f, ang), ponta (r * 0.74f) }, juce::jmax (1.2f, r * 0.12f));
            break;
        }
        case EstiloKnob::Colorido:
        {
            g.setGradientFill (juce::ColourGradient (corKnob.brighter (0.35f), c.x - r * 0.5f, c.y - r * 0.6f, corKnob.darker (0.35f), c.x + r, c.y + r, true));
            g.fillEllipse (caixa (r));
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.fillEllipse (juce::Rectangle<float> (r * 0.9f, r * 0.45f).withCentre (c.translated (-r * 0.2f, -r * 0.45f)));
            g.setColour (corKnob.getPerceivedBrightness() > 0.55f ? juce::Colours::black : juce::Colours::white);
            g.drawLine ({ c.getPointOnCircumference (r * 0.3f, ang), ponta (r * 0.88f) }, juce::jmax (1.2f, r * 0.12f));
            break;
        }
    }
}

void desenharToggle (juce::Graphics& g, juce::Point<float> c, float t, int pos, int nPos)
{
    // porca sextavada + alavanca cromada inclinada conforme a posição
    juce::Path porca;
    porca.addPolygon (c, 6, t * 0.5f, 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9dce1), c.x - t * 0.5f, c.y - t * 0.5f, juce::Colour (0xff5d6168), c.x + t * 0.5f, c.y + t * 0.5f, false));
    g.fillPath (porca);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.strokePath (porca, juce::PathStrokeType (0.7f));
    const float frac = nPos <= 1 ? 0.5f : (float) pos / (float) (nPos - 1);
    const float ang = juce::jmap (frac, -0.75f, 0.75f);
    const auto ponta = c.getPointOnCircumference (t * 0.95f, ang);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawLine ({ c.translated (1.0f, 1.5f), ponta.translated (1.0f, 1.5f) }, t * 0.22f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x, c.y, juce::Colour (0xff80858d), ponta.x, ponta.y, false));
    g.drawLine ({ c, ponta }, t * 0.2f);
    g.fillEllipse (juce::Rectangle<float> (t * 0.3f, t * 0.3f).withCentre (ponta));
}

void desenharChave3pdt (juce::Graphics& g, juce::Point<float> c, float r, bool pisando)
{
    auto caixa = [c] (float rr) { return juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c); };
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (caixa (r * 1.05f).translated (0.0f, r * 0.15f));
    juce::Path porca;
    porca.addPolygon (c, 6, r * 1.02f, 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe3e5e9), c.x - r, c.y - r, juce::Colour (0xff5a5e65), c.x + r, c.y + r, false));
    g.fillPath (porca);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (porca, juce::PathStrokeType (0.8f));
    const float rc = r * (pisando ? 0.6f : 0.66f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (pisando ? 0xff8d9198 : 0xfff4f5f7), c.x - rc, c.y - rc,
                                             juce::Colour (pisando ? 0xffd0d3d8 : 0xff7d828a), c.x + rc, c.y + rc, false));
    g.fillEllipse (caixa (rc));
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawEllipse (caixa (rc * 0.7f).translated (-rc * 0.1f, -rc * 0.1f), 0.8f);
}

void desenharLed (juce::Graphics& g, juce::Point<float> c, float r, bool aceso, juce::Colour cor)
{
    auto caixa = [c] (float rr) { return juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c); };
    g.setColour (juce::Colour (0xff9a9ea5));
    g.fillEllipse (caixa (r * 1.35f));   // aro cromado
    if (aceso)
    {
        g.setColour (cor.withAlpha (0.28f));
        g.fillEllipse (caixa (r * 2.6f));
        g.setColour (cor);
        g.fillEllipse (caixa (r));
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.fillEllipse (caixa (r * 0.4f).translated (-r * 0.25f, -r * 0.25f));
    }
    else
    {
        g.setColour (cor.darker (2.5f));
        g.fillEllipse (caixa (r));
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.fillEllipse (caixa (r * 0.4f).translated (-r * 0.25f, -r * 0.25f));
    }
}
} // namespace ped
