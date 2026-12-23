#pragma once
#include <JuceHeader.h>
#include "AudioEngine.h"

namespace ped
{
// Presets de fábrica (Guitarra/Baixo) + presets do usuário salvos em JSON.
class Presets
{
public:
    enum class Perfil { Guitarra, Baixo, Violao };
    static juce::String nomePerfil (Perfil p) { return p == Perfil::Baixo ? "Baixo" : p == Perfil::Violao ? juce::String (juce::CharPointer_UTF8 ("Viol\xc3\xa3o")) : "Guitarra"; }

    struct Item { juce::String nome; Perfil perfil; bool fabrica; juce::var estado; };

    explicit Presets (AudioEngine& e) : nomeAtual (e.nomePreset), engine (e) { recarregar(); carregarRepertorio(); }

    // ---- repertório: os presets do show, na ordem. Com ele, o pedal MIDI troca só entre eles. ----
    struct RefPreset { juce::String nome; bool fabrica = false; };
    juce::Array<RefPreset> repertorio;

    static juce::File arquivoRepertorio() { return pasta().getParentDirectory().getChildFile ("repertorio.json"); }

    void carregarRepertorio()
    {
        repertorio.clear();
        const auto v = juce::JSON::parse (arquivoRepertorio());
        if (auto* a = v["itens"].getArray())
            for (auto& it : *a)
                if (it["nome"].toString().isNotEmpty()) repertorio.add ({ it["nome"].toString(), (bool) it["fabrica"] });
    }

    void salvarRepertorio()
    {
        juce::Array<juce::var> a;
        for (auto& r : repertorio)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("nome", r.nome);
            o->setProperty ("fabrica", r.fabrica);
            a.add (juce::var (o));
        }
        auto* raiz = new juce::DynamicObject();
        raiz->setProperty ("itens", a);
        arquivoRepertorio().replaceWithText (juce::JSON::toString (juce::var (raiz)));
    }

    // índice em lista() do preset de uma posição do repertório (-1 se ele foi apagado)
    int indiceDe (const RefPreset& r) const
    {
        for (int i = 0; i < itens.size(); ++i)
            if (itens[i].fabrica == r.fabrica && itens[i].nome == r.nome) return i;
        return -1;
    }
    std::vector<int> indicesRepertorio() const
    {
        std::vector<int> v;
        for (auto& r : repertorio) if (const int i = indiceDe (r); i >= 0) v.push_back (i);
        return v;
    }
    void adicionarAoRepertorio (int i)
    {
        if (i < 0 || i >= itens.size()) return;
        repertorio.add ({ itens[i].nome, itens[i].fabrica });
        salvarRepertorio();
    }

    static juce::File pasta()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Pedaleira").getChildFile ("presets");
        dir.createDirectory();
        return dir;
    }
    static juce::File arquivoUltimo() { return pasta().getParentDirectory().getChildFile ("ultimo.json"); }

    const juce::Array<Item>& lista() const { return itens; }

    void recarregar()
    {
        itens.clear();
        adicionarFabrica();
        for (auto& f : pasta().findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            auto v = juce::JSON::parse (f);
            if (! v.isObject()) continue;
            itens.add ({ f.getFileNameWithoutExtension(),
                         v["perfil"].toString() == "baixo" ? Perfil::Baixo : v["perfil"].toString() == "violao" ? Perfil::Violao : Perfil::Guitarra,
                         false, v["estado"] });
        }
    }

    void aplicar (const Item& it) { engine.carregarEstado (it.estado); nomeAtual = it.nome; }
    juce::String& nomeAtual;   // (mora no motor: no VST3 a tela fecha e abre) último preset carregado/salvo (volta a aparecer ao reabrir o app)

    bool salvar (const juce::String& nome, Perfil perfil)
    {
        auto nomeLimpo = juce::File::createLegalFileName (nome.trim());
        if (nomeLimpo.isEmpty()) return false;
        auto* o = new juce::DynamicObject();
        o->setProperty ("perfil", perfil == Perfil::Baixo ? "baixo" : perfil == Perfil::Violao ? "violao" : "guitarra");
        o->setProperty ("estado", engine.salvarEstado());
        const bool ok = pasta().getChildFile (nomeLimpo + ".json").replaceWithText (juce::JSON::toString (juce::var (o)));
        if (ok) nomeAtual = nomeLimpo;
        recarregar();
        return ok;
    }

    bool apagar (const Item& it)
    {
        if (it.fabrica) return false;
        if (it.nome == nomeAtual) nomeAtual.clear();
        const bool ok = pasta().getChildFile (juce::File::createLegalFileName (it.nome) + ".json").deleteFile();
        recarregar();
        return ok;
    }

    // ---- compartilhar: um preset vira um arquivo .json que outra pessoa pode importar ----
    static juce::String textoPerfil (Perfil p) { return p == Perfil::Baixo ? "baixo" : p == Perfil::Violao ? "violao" : "guitarra"; }
    static juce::String extensaoExportada() { return ".json"; }

    juce::String exportar (const Item& it) const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("formato", "pedaleira-preset");
        o->setProperty ("versao", 1);
        o->setProperty ("nome", it.nome);
        o->setProperty ("perfil", textoPerfil (it.perfil));
        o->setProperty ("estado", it.estado);
        return juce::JSON::toString (juce::var (o));
    }

    // Salva como "meu preset" (sem apagar nenhum existente). Devolve o nome usado, ou vazio se não for um preset.
    juce::String importar (const juce::String& texto, const juce::String& nomeArquivo)
    {
        if (texto.length() > 2 * 1024 * 1024) return {};
        const auto v = juce::JSON::parse (texto);
        if (! v.isObject()) return {};
        const auto estado = v["estado"];
        if (! estado.isObject() || estado["pedais"].getArray() == nullptr) return {};

        auto nome = juce::File::createLegalFileName (v["nome"].toString().trim());
        if (nome.isEmpty()) nome = juce::File::createLegalFileName (nomeArquivo.upToLastOccurrenceOf (".", false, false).trim());
        if (nome.isEmpty()) nome = "Preset importado";
        auto existe = [this] (const juce::String& n)
        {
            for (auto& it : itens) if (it.nome.equalsIgnoreCase (n)) return true;
            return pasta().getChildFile (n + ".json").exists();
        };
        const auto base = nome;
        for (int k = 2; existe (nome); ++k) nome = base + " (" + juce::String (k) + ")";

        auto* o = new juce::DynamicObject();
        const auto perfil = v["perfil"].toString();
        o->setProperty ("perfil", perfil == "baixo" || perfil == "violao" ? perfil : juce::String ("guitarra"));
        o->setProperty ("estado", estado);
        if (! pasta().getChildFile (nome + ".json").replaceWithText (juce::JSON::toString (juce::var (o)))) return {};
        recarregar();
        return nome;
    }

    void salvarUltimo()
    {
        if (engine.emPlugin) return;   // no VST3 quem guarda é o projeto do DAW
        ultimoTexto = textoUltimo();
        arquivoUltimo().replaceWithText (ultimoTexto);
    }
    // salvamento automático: só grava no disco se algo mudou (o Android pode matar o app sem avisar)
    void salvarUltimoSeMudou()
    {
        if (engine.emPlugin) return;
        const auto txt = textoUltimo();
        if (txt != ultimoTexto) { ultimoTexto = txt; arquivoUltimo().replaceWithText (txt); }
    }
    bool carregarUltimo()
    {
        auto f = arquivoUltimo();
        if (! f.existsAsFile()) return false;
        const auto v = juce::JSON::parse (f);
        engine.carregarEstado (v);
        nomeAtual = v["presetNome"].toString();
        return true;
    }

private:
    juce::String textoUltimo()
    {
        auto v = engine.salvarEstado();
        if (auto* o = v.getDynamicObject()) o->setProperty ("presetNome", nomeAtual);
        return juce::JSON::toString (v);
    }

    void fabrica (const char* nome, Perfil perfil, const char* json)
    {
        itens.add ({ juce::String (juce::CharPointer_UTF8 (nome)), perfil, true, juce::JSON::parse (juce::String (juce::CharPointer_UTF8 (json))) });
    }

    void adicionarFabrica()
    {
        fabrica ("Guitarra · Limpo", Perfil::Guitarra, R"({"pedais":[
            {"id":"gate","ligado":true,"params":{"threshold":-70}},
            {"id":"comp","ligado":true,"params":{"threshold":-28,"ratio":3,"makeup":4}},
            {"id":"amp","ligado":true,"params":{"model":0,"gain":35,"bass":5,"mid":5,"treble":6}},
            {"id":"cab","ligado":true,"params":{"type":0}},
            {"id":"chorus","ligado":true,"params":{"rate":0.7,"depth":40,"mix":35}},
            {"id":"delay","ligado":false},
            {"id":"reverb","ligado":true,"params":{"size":45,"mix":20}}]})");

        fabrica ("Guitarra · Crunch", Perfil::Guitarra, R"({"pedais":[
            {"id":"gate","ligado":true,"params":{"threshold":-60}},
            {"id":"overdrive","ligado":true,"params":{"gain":40,"tone":55,"level":2}},
            {"id":"amp","ligado":true,"params":{"model":1,"gain":45,"bass":5,"mid":6,"treble":6}},
            {"id":"cab","ligado":true,"params":{"type":1}},
            {"id":"delay","ligado":true,"params":{"time":350,"feedback":25,"mix":20,"mode":1}},
            {"id":"reverb","ligado":true,"params":{"size":40,"mix":15}}]})");

        fabrica ("Guitarra · Pesado", Perfil::Guitarra, R"({"pedais":[
            {"id":"gate","ligado":true,"params":{"threshold":-50,"release":40}},
            {"id":"overdrive","ligado":true,"params":{"gain":10,"tone":60,"level":6}},
            {"id":"amp","ligado":true,"params":{"model":2,"gain":70,"bass":6,"mid":4,"treble":6,"presence":6}},
            {"id":"cab","ligado":true,"params":{"type":1,"mic":40}},
            {"id":"eq","ligado":true,"params":{"b62":-3,"b500":-2,"b2k":2}},
            {"id":"reverb","ligado":true,"params":{"size":30,"mix":10}}]})");

        fabrica ("Guitarra · Metal", Perfil::Guitarra, R"({"pedais":[
            {"id":"gate","ligado":true,"params":{"threshold":-48,"release":30}},
            {"id":"boost","ligado":true,"params":{"gain":4,"bass":-3,"treble":2}},
            {"id":"metal","ligado":true,"params":{"gain":60,"tone":55,"level":0}},
            {"id":"cab","ligado":true,"params":{"type":1,"mic":35}},
            {"id":"delay","ligado":false,"params":{"time":420,"feedback":20,"mix":15}},
            {"id":"reverb","ligado":true,"params":{"size":30,"mix":10,"type":2}}]})");

        fabrica ("Guitarra · Blues", Perfil::Guitarra, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-24,"ratio":2.5,"makeup":3}},
            {"id":"overdrive","ligado":true,"params":{"gain":35,"tone":50,"level":3}},
            {"id":"amp","ligado":true,"params":{"model":1,"gain":40,"bass":5,"mid":7,"treble":5}},
            {"id":"cab","ligado":true,"params":{"type":0}},
            {"id":"spring","ligado":true,"params":{"decay":50,"mix":25}}]})");

        fabrica ("Guitarra · Ambiente", Perfil::Guitarra, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":3,"makeup":4}},
            {"id":"amp","ligado":true,"params":{"model":0,"gain":30}},
            {"id":"cab","ligado":true,"params":{"type":0}},
            {"id":"chorus","ligado":true,"params":{"rate":0.5,"depth":35,"mix":30}},
            {"id":"delay","ligado":true,"params":{"time":480,"feedback":45,"mix":30,"mode":2}},
            {"id":"shimmer","ligado":true,"params":{"decay":80,"shimmer":55,"mix":40}},
            {"id":"looper","ligado":true}]})");

        fabrica ("Guitarra · Funk", Perfil::Guitarra, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-30,"ratio":5,"makeup":6}},
            {"id":"envfilter","ligado":true,"params":{"sens":65,"q":5,"range":70}},
            {"id":"amp","ligado":true,"params":{"model":0,"gain":25,"mid":6,"treble":7}},
            {"id":"cab","ligado":true,"params":{"type":0}},
            {"id":"phaser","ligado":false},
            {"id":"reverb","ligado":true,"params":{"size":30,"mix":12,"type":0}}]})");

        fabrica ("Baixo · Limpo", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":4,"attack":15,"release":200,"makeup":5}},
            {"id":"amp","ligado":true,"params":{"model":3,"gain":30,"bass":6,"mid":5,"treble":5}},
            {"id":"cab","ligado":true,"params":{"type":2}},
            {"id":"eq","ligado":true,"params":{"b62":2,"b250":-2,"b1k":1}}]})");

        fabrica ("Baixo · Drive", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-24,"ratio":4,"makeup":4}},
            {"id":"overdrive","ligado":true,"params":{"gain":55,"tone":45,"mix":50}},
            {"id":"amp","ligado":true,"params":{"model":3,"gain":40}},
            {"id":"cab","ligado":true,"params":{"type":2}}]})");

        fabrica ("Baixo · Oitavado", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":4,"makeup":4}},
            {"id":"octaver","ligado":true,"params":{"dry":80,"sub1":70,"tone":35}},
            {"id":"amp","ligado":true,"params":{"model":3,"gain":30}},
            {"id":"cab","ligado":true,"params":{"type":3}}]})");
        adicionarFabricaExtra();
    }

    void adicionarFabricaExtra()
    {
        // combos: amplificador + falante numa caixa só
        fabrica ("Combo · Blues 1x12", Perfil::Guitarra, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-24,"ratio":2.5,"makeup":3}},
            {"id":"overdrive","ligado":false,"params":{"gain":30,"tone":50,"level":3}},
            {"id":"combo","ligado":true,"params":{"model":2,"gain":45,"bass":5,"mid":6,"treble":5,"reverb":25}}]})");

        fabrica ("Combo · Limpo Brilhante", Perfil::Guitarra, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-28,"ratio":3,"makeup":4}},
            {"id":"combo","ligado":true,"params":{"model":1,"gain":35,"bass":5,"mid":5,"treble":6,"reverb":20}},
            {"id":"tremolo","ligado":false},
            {"id":"delay","ligado":false,"params":{"time":380,"feedback":30,"mix":20,"mode":2}}]})");

        fabrica ("Combo · Metal 2x12", Perfil::Guitarra, R"({"pedais":[
            {"id":"gate","ligado":true,"params":{"threshold":-48,"release":30}},
            {"id":"boost","ligado":true,"params":{"gain":4,"bass":-3,"treble":2}},
            {"id":"combo","ligado":true,"params":{"model":5,"gain":65,"bass":6,"mid":5,"treble":6,"reverb":8}}]})");

        fabrica ("Combo · Baixo 1x15", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":4,"attack":15,"release":200,"makeup":5}},
            {"id":"combo","ligado":true,"params":{"model":8,"gain":30,"bass":6,"mid":5,"treble":5,"reverb":0}}]})");

        fabrica ("Combo · Violão", Perfil::Violao, R"({"pedais":[
            {"id":"acpreamp","ligado":true,"params":{"low":-2,"mid":-1,"high":1,"notch":120,"depth":6}},
            {"id":"combo","ligado":true,"params":{"model":10,"gain":30,"bass":5,"mid":5,"treble":6,"reverb":25}}]})");
        fabrica ("Cubo · Limpo com Tremolo", Perfil::Guitarra, R"({"pedais":[
            {"id":"cuboguitarra","ligado":true,"params":{"model":0,"gain":25,"bass":5,"mid":5,"treble":6,"reverb":35,"trem":45}}]})");

        fabrica ("Cubo · Crunch 1x12", Perfil::Guitarra, R"({"pedais":[
            {"id":"cuboguitarra","ligado":true,"params":{"model":3,"gain":55,"bass":5,"mid":6,"treble":6,"reverb":15}},
            {"id":"delay","ligado":false,"params":{"time":350,"feedback":25,"mix":20,"mode":1}}]})");

        fabrica ("Cubo · Metal 4x12", Perfil::Guitarra, R"({"pedais":[
            {"id":"gate","ligado":true,"params":{"threshold":-48,"release":30}},
            {"id":"cuboguitarra","ligado":true,"params":{"model":7,"gain":70,"bass":6,"mid":4,"treble":6,"reverb":5}}]})");

        fabrica ("Cubo · Valvulado 1x15", Perfil::Baixo, R"({"pedais":[
            {"id":"cubobaixo","ligado":true,"params":{"model":0,"gain":35,"bass":6,"mid":6,"treble":4,"comp":30}}]})");

        fabrica ("Cubo · Slap 4x10", Perfil::Baixo, R"({"pedais":[
            {"id":"cubobaixo","ligado":true,"params":{"model":1,"gain":20,"bass":7,"mid":3,"treble":7,"comp":55}}]})");

        fabrica ("Cubo · Rock Drive", Perfil::Baixo, R"({"pedais":[
            {"id":"cubobaixo","ligado":true,"params":{"model":4,"gain":60,"bass":6,"mid":7,"treble":5,"comp":30}},
            {"id":"chorus","ligado":false}]})");

        fabrica ("Baixo · Pré DI", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-24,"ratio":4,"makeup":4}},
            {"id":"basspreamp","ligado":true,"params":{"drive":20,"blend":50,"low":3,"mid":-2,"high":2}},
            {"id":"parameq","ligado":false}]})");

        fabrica ("Baixo · Synth", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":4,"makeup":4}},
            {"id":"basssynth","ligado":true,"params":{"octave":1,"cutoff":500,"q":4,"env":70,"synth":75,"dry":30}},
            {"id":"basspreamp","ligado":true,"params":{"drive":10,"blend":60}}]})");

        fabrica ("Baixo · Fuzz", Perfil::Baixo, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-24,"ratio":4,"makeup":3}},
            {"id":"fuzz","ligado":true,"params":{"gain":60,"tone":45,"mix":55}},
            {"id":"basspreamp","ligado":true,"params":{"drive":0,"blend":40,"low":2}}]})");

        fabrica ("Violão · Palco", Perfil::Violao, R"({"pedais":[
            {"id":"acpreamp","ligado":true,"params":{"low":-2,"mid":-1,"high":2,"notch":120,"depth":9}},
            {"id":"comp","ligado":true,"params":{"threshold":-22,"ratio":2.5,"makeup":3}},
            {"id":"chorus","ligado":false,"params":{"rate":0.6,"depth":25,"mix":20}},
            {"id":"reverb","ligado":true,"params":{"size":40,"mix":18,"type":0}}]})");

        fabrica ("Violão · Nylon / MPB", Perfil::Violao, R"({"pedais":[
            {"id":"acpreamp","ligado":true,"params":{"low":-3,"mid":1,"high":0,"notch":110,"depth":6}},
            {"id":"comp","ligado":true,"params":{"threshold":-24,"ratio":2,"makeup":2}},
            {"id":"reverb","ligado":true,"params":{"size":55,"mix":22,"type":1}}]})");

        fabrica ("Guitarra → Violão", Perfil::Violao, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":3,"makeup":4}},
            {"id":"acoustic","ligado":true,"params":{"type":0,"body":65,"bright":55}},
            {"id":"acpreamp","ligado":true,"params":{"low":-1,"high":1}},
            {"id":"reverb","ligado":true,"params":{"size":40,"mix":18,"type":0}}]})");

        fabrica ("Guitarra → 12 cordas", Perfil::Violao, R"({"pedais":[
            {"id":"comp","ligado":true,"params":{"threshold":-26,"ratio":3,"makeup":4}},
            {"id":"acoustic","ligado":true,"params":{"type":2,"body":55,"bright":65}},
            {"id":"chorus","ligado":true,"params":{"rate":0.4,"depth":15,"mix":15}},
            {"id":"reverb","ligado":true,"params":{"size":45,"mix":20,"type":1}}]})");
    }

    AudioEngine& engine;
    juce::Array<Item> itens;
    juce::String ultimoTexto;
};
} // namespace ped
