#pragma once
// Biblioteca de IRs (resposta de impulso de caixa): os arquivos escolhidos pelo usuário são lidos,
// conferidos e guardados dentro do app como WAV mono 24 bits (até 1 s). Assim continuam lá depois de
// fechar o app, entram nos presets e podem ser escolhidos numa lista.
#include <JuceHeader.h>

namespace ped
{
struct BibliotecaIR
{
    static constexpr double kMaxSeg = 1.0;   // IR de caixa: 1 s sobra (o normal é 100–500 ms)

    struct IR { juce::AudioBuffer<float> buf; double taxa = 0.0; };
    struct Info { juce::String nome; double taxa = 0.0, ms = 0.0; };

    static juce::File pasta()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                     .getChildFile ("Pedaleira").getChildFile ("irs");
        d.createDirectory();
        return d;
    }
    static juce::File arquivo (const juce::String& nome) { return pasta().getChildFile (nome + ".wav"); }
    static bool existe (const juce::String& nome) { return nome.isNotEmpty() && arquivo (nome).existsAsFile(); }

    static std::vector<Info> listar()
    {
        std::vector<Info> v;
        juce::WavAudioFormat wav;
        auto arquivos = pasta().findChildFiles (juce::File::findFiles, false, "*.wav");
        arquivos.sort();
        for (auto& f : arquivos)
        {
            Info i { f.getFileNameWithoutExtension() };
            if (std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (f), true)); rd != nullptr)
            {
                i.taxa = rd->sampleRate;
                i.ms = rd->sampleRate > 0 ? 1000.0 * (double) rd->lengthInSamples / rd->sampleRate : 0.0;
            }
            v.push_back (i);
        }
        return v;
    }

    // Lê qualquer WAV/AIFF/FLAC (canal 1, até 1 s). Falso se não for áudio ou se for só silêncio.
    static bool ler (std::unique_ptr<juce::InputStream> in, IR& out)
    {
        if (in == nullptr) return false;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (std::move (in)));
        if (rd == nullptr || rd->sampleRate < 8000.0 || rd->lengthInSamples <= 0) return false;
        const int len = (int) juce::jmin (rd->lengthInSamples, (juce::int64) (kMaxSeg * rd->sampleRate));
        out.buf.setSize (1, len);
        out.buf.clear();
        if (! rd->read (&out.buf, 0, len, 0, true, false)) return false;
        out.taxa = rd->sampleRate;
        return out.buf.getMagnitude (0, 0, len) > 1.0e-5f;
    }

    static bool carregar (const juce::String& nome, IR& out)
    {
        return existe (nome) && ler (std::make_unique<juce::FileInputStream> (arquivo (nome)), out);
    }

    // Guarda na biblioteca com um nome livre (não substitui outro). Devolve o nome usado ou vazio.
    static juce::String guardar (const IR& ir, const juce::String& nomeDesejado)
    {
        auto base = juce::File::createLegalFileName (nomeDesejado.trim());
        if (base.isEmpty() || base.startsWith (".")) base = "IR";
        auto nome = base;
        for (int k = 2; arquivo (nome).exists(); ++k) nome = base + " (" + juce::String (k) + ")";
        const auto f = arquivo (nome);
        {
            std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
            if (os == nullptr) return {};
            juce::WavAudioFormat wav;
            auto opcoes = juce::AudioFormatWriterOptions().withSampleRate (ir.taxa).withNumChannels (1).withBitsPerSample (24);
            auto writer = wav.createWriterFor (os, opcoes);
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (ir.buf, 0, ir.buf.getNumSamples()))
            {
                writer.reset();
                f.deleteFile();
                return {};
            }
        }
        return nome;
    }

    static bool apagar (const juce::String& nome) { return existe (nome) && arquivo (nome).deleteFile(); }

    static bool ehZip (const juce::File& f)
    {
        juce::FileInputStream in (f);
        return in.openedOk() && in.readByte() == 'P' && in.readByte() == 'K';
    }

    // Importa um arquivo (WAV/AIFF/FLAC ou .zip com vários). Devolve os nomes guardados.
    static juce::StringArray importar (const juce::File& f, const juce::String& nomeOriginal)
    {
        juce::StringArray nomes;
        if (ehZip (f))
        {
            juce::ZipFile zip (f);
            for (int i = 0; i < zip.getNumEntries() && nomes.size() < 500; ++i)
            {
                const auto* e = zip.getEntry (i);
                const auto caminho = e->filename.replaceCharacter ('\\', '/');
                const auto nomeEntrada = caminho.fromLastOccurrenceOf ("/", false, false);
                const auto ext = nomeEntrada.fromLastOccurrenceOf (".", true, false).toLowerCase();
                if (caminho.startsWith ("__MACOSX") || nomeEntrada.startsWith (".") || e->uncompressedSize > 20 * 1024 * 1024
                    || ! (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac"))
                    continue;
                IR ir;
                if (ler (std::unique_ptr<juce::InputStream> (zip.createStreamForEntry (i)), ir))
                    if (const auto n = guardar (ir, nomeEntrada.upToLastOccurrenceOf (".", false, false)); n.isNotEmpty())
                        nomes.add (n);
            }
            return nomes;
        }
        IR ir;
        if (ler (std::make_unique<juce::FileInputStream> (f), ir))
        {
            auto nome = nomeOriginal.upToLastOccurrenceOf (".", false, false);
            if (nome.isEmpty()) nome = nomeOriginal;
            if (const auto n = guardar (ir, nome); n.isNotEmpty()) nomes.add (n);
        }
        return nomes;
    }
};
} // namespace ped
