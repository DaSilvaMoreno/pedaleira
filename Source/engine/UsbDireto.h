#pragma once
// USB direto (só Android): fala com a interface de som pelo usbfs, sem passar pelo áudio do sistema. No Xiaomi o caminho
// normal tem ~60 ms que o app não controla; aqui a fila é nossa. Não precisa de root: o Android pede a permissão ao usuário.
// Atende interfaces USB Audio 1.0 em full speed (1 pacote por ms) com 48 kHz e PCM de 16 ou 24 bits, como a Joyo Momix.
// O ritmo vem da entrada: cada transferência de entrada que chega vira um bloco processado e uma transferência de saída.
// Incluir só no AudioEngine.cpp, com JUCE_CORE_INCLUDE_JNI_HELPERS=1 antes do JuceHeader.h.
#include <JuceHeader.h>
#include <functional>

#if JUCE_ANDROID
#include <android/log.h>
#include <linux/usbdevice_fs.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#define USBD_LOG(...) __android_log_print (ANDROID_LOG_INFO, "PedaleiraUSB", __VA_ARGS__)

namespace ped
{
// ---- o que interessa dos descritores da interface ----
struct UsbAudio1
{
    struct Fluxo { int iface = -1, alt = 0, canais = 0, bytes = 0, ep = 0, pacote = 0; bool ajustaTaxa = false; bool ok() const { return iface >= 0; } };
    Fluxo entrada, saida;
    int controle = -1;                 // interface AudioControl
    std::vector<int> mudos;            // feature units com MUDO geral
    bool ok() const { return controle >= 0 && entrada.ok() && saida.ok(); }

    static UsbAudio1 ler (const juce::uint8* d, int n)
    {
        UsbAudio1 r;
        Fluxo f; int cls = 0, sub = 0, proto = 0; bool pcm = false, tem48 = false;
        auto guardar = [&]
        {
            if (cls == 1 && sub == 2 && proto == 0 && pcm && tem48 && f.ep != 0 && f.pacote >= 48 * f.canais * f.bytes)
            {
                auto& alvo = (f.ep & 0x80) != 0 ? r.entrada : r.saida;
                if (! alvo.ok() || f.bytes > alvo.bytes) alvo = f;
            }
        };
        for (int i = 0; i + 2 <= n && d[i] >= 2 && i + d[i] <= n; i += d[i])
        {
            const auto* p = d + i; const int len = p[0];
            if (p[1] == 0x04 && len >= 9)        // interface
            {
                guardar();
                f = {}; pcm = tem48 = false;
                f.iface = p[2]; f.alt = p[3]; cls = p[5]; sub = p[6]; proto = p[7];
                if (cls == 1 && sub == 1 && proto == 0) r.controle = p[2];
            }
            else if (p[1] == 0x24 && cls == 1 && sub == 1 && len >= 7 && p[2] == 0x06)
            {
                if (p[5] >= 1 && (p[6] & 1) != 0) r.mudos.push_back (p[3]);
            }
            else if (p[1] == 0x24 && cls == 1 && sub == 2)
            {
                if (p[2] == 0x01 && len >= 7) pcm = p[5] == 1 && p[6] == 0;
                if (p[2] == 0x02 && len >= 8 && p[3] == 1)
                {
                    f.canais = p[4]; f.bytes = p[5];
                    if (f.canais < 1 || f.canais > 8 || (f.bytes != 2 && f.bytes != 3)) pcm = false;
                    auto taxa = [p] (int k) { return p[k] | (p[k + 1] << 8) | (p[k + 2] << 16); };
                    if (p[7] == 0) tem48 = len >= 14 && taxa (8) <= 48000 && taxa (11) >= 48000;
                    else for (int k = 0; k < p[7] && 8 + 3 * k + 3 <= len; ++k) tem48 = tem48 || taxa (8 + 3 * k) == 48000;
                }
            }
            else if (p[1] == 0x05 && len >= 7 && cls == 1 && sub == 2 && (p[3] & 3) == 1 && (p[3] & 0x30) != 0x10)   // isócrono, sem ser o de feedback
            {
                if (p[6] == 1) { f.ep = p[2]; f.pacote = (p[4] | (p[5] << 8)) & 0x7ff; }
            }
            else if (p[1] == 0x25 && len >= 4 && cls == 1 && sub == 2) f.ajustaTaxa = (p[3] & 1) != 0;
        }
        guardar();
        return r;
    }
};

class UsbDireto : private juce::Thread
{
public:
    static constexpr double kTaxa = 48000.0;
    static constexpr int kPacotes = 2, kBloco = 48 * kPacotes;   // 2 ms por transferência

    UsbDireto() : juce::Thread ("USB direto") {}
    ~UsbDireto() override { parar(); }

    std::function<void (float* entrada, float* esq, float* dir, int n)> processar;   // thread de áudio

    bool tocando() const { return isThreadRunning() && ! falhou.load(); }
    bool deuErro() const { return falhou.load(); }
    juce::String nome, erro;
    int cortes() const { return contCortes.load(); }

    enum class Achado { Nenhum, SemPermissao, Aberto, Erro };

    // Thread da UI. Acha a interface; com permissão, abre e começa a tocar. 'pedir' mostra a pergunta do Android.
    // antesDeTomar: chamado quando a interface serve, logo antes de tirá-la do áudio do sistema.
    Achado ultimo = Achado::Nenhum;
    Achado tentar (bool pedir, std::function<void()> antesDeTomar)
    {
        antes = std::move (antesDeTomar);
        auto* env = juce::getEnv();
        env->PushLocalFrame (64);
        const auto r = ultimo = tentarJni (env, pedir);
        if (env->ExceptionCheck()) { env->ExceptionClear(); USBD_LOG ("excecao Java"); }
        env->PopLocalFrame (nullptr);
        return r;
    }

    void parar()
    {
        stopThread (3000);
        if (fd >= 0) devolver();
        fd = -1;
        if (conexao != nullptr)
        {
            auto* env = juce::getEnv();
            auto c = env->GetObjectClass (conexao);
            env->CallVoidMethod (conexao, env->GetMethodID (c, "close", "()V"));
            if (env->ExceptionCheck()) env->ExceptionClear();
            env->DeleteLocalRef (c);
            env->DeleteGlobalRef (conexao);
            conexao = nullptr;
        }
        falhou = false;
    }

    // ---- laço: a interface devolve pela entrada o som que recebe? ----
    // Ao abrir (com o app mudo) sai um chiado baixinho de 0,25 s. Se ele voltar, sabemos o atraso real, sem adivinhar.
    // Thread da UI; devolve true quando há medida nova. laco(): amostras, 0 = a interface não devolve o som.
    bool analisarLaco()
    {
        if (fase.load (std::memory_order_acquire) != 2) return false;
        const int nRuido = (int) ruido.size(), maxLag = (int) gravado.size() - nRuido;
        std::vector<double> r ((size_t) maxLag);
        double soma = 0.0;
        for (int L = 0; L < maxLag; ++L)
        {
            float s = 0.0f;
            for (int i = 0; i < nRuido; ++i) s += ruido[(size_t) i] * gravado[(size_t) (L + i)];
            r[(size_t) L] = s; soma += (double) s * s;
        }
        int melhor = 0;
        for (int L = 0; L < maxLag; ++L) if (std::abs (r[(size_t) L]) > std::abs (r[(size_t) melhor])) melhor = L;
        const double rms = std::sqrt (soma / maxLag), razao = rms > 0.0 ? std::abs (r[(size_t) melhor]) / rms : 0.0;
        double e = 0.0; for (float v : ruido) e += v * v;
        USBD_LOG ("laco: lag %d (%.1f ms) pico/rms %.1f ganho %.3f fila %d ms", melhor, melhor / 48.0, razao, r[(size_t) melhor] / e, filaNaMedida.load());
        medido = razao > 9.0 && melhor > 96 ? melhor : 0;
        fase = 3;
        return true;
    }
    int laco() const
    {
        if (medido <= 0) return medido;
        return medido + 48 * (filaMs.load() - filaNaMedida.load());   // a fila cresce se houver cortes
    }
    // Sem laço só sabemos a nossa parte: juntar o bloco de entrada + fila de saída (falta o que a interface gasta por dentro).
    double latenciaNossaMs() const { return (double) filaMs.load(); }

private:
    // ---- Java: achar, pedir permissão, abrir ----
    Achado tentarJni (JNIEnv* env, bool pedir)
    {
        auto ctx = juce::getAppContext();
        auto cCtx = env->GetObjectClass (ctx.get());
        auto gerente = env->CallObjectMethod (ctx.get(), env->GetMethodID (cCtx, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"), env->NewStringUTF ("usb"));
        if (gerente == nullptr || env->ExceptionCheck()) return Achado::Nenhum;
        auto cGer = env->GetObjectClass (gerente);
        auto mapa = env->CallObjectMethod (gerente, env->GetMethodID (cGer, "getDeviceList", "()Ljava/util/HashMap;"));
        if (mapa == nullptr || env->ExceptionCheck()) return Achado::Nenhum;
        auto valores = env->CallObjectMethod (mapa, env->GetMethodID (env->GetObjectClass (mapa), "values", "()Ljava/util/Collection;"));
        auto lista = (jobjectArray) env->CallObjectMethod (valores, env->GetMethodID (env->FindClass ("java/util/Collection"), "toArray", "()[Ljava/lang/Object;"));
        if (lista == nullptr || env->ExceptionCheck()) return Achado::Nenhum;

        jobject aparelho = nullptr;
        jclass cDev = nullptr;
        for (int i = 0; i < env->GetArrayLength (lista) && aparelho == nullptr; ++i)
        {
            auto dev = env->GetObjectArrayElement (lista, i);
            cDev = env->GetObjectClass (dev);
            const int ni = env->CallIntMethod (dev, env->GetMethodID (cDev, "getInterfaceCount", "()I"));
            for (int k = 0; k < ni && aparelho == nullptr; ++k)
            {
                auto itf = env->CallObjectMethod (dev, env->GetMethodID (cDev, "getInterface", "(I)Landroid/hardware/usb/UsbInterface;"), k);
                auto ci = env->GetObjectClass (itf);
                if (env->CallIntMethod (itf, env->GetMethodID (ci, "getInterfaceClass", "()I")) == 1
                    && env->CallIntMethod (itf, env->GetMethodID (ci, "getInterfaceSubclass", "()I")) == 2)
                    aparelho = dev;
                env->DeleteLocalRef (ci); env->DeleteLocalRef (itf);
            }
        }
        if (aparelho == nullptr || env->ExceptionCheck()) return Achado::Nenhum;
        if (auto s = (jstring) env->CallObjectMethod (aparelho, env->GetMethodID (cDev, "getProductName", "()Ljava/lang/String;")))
        {
            const char* c = env->GetStringUTFChars (s, nullptr);
            nome = juce::String::fromUTF8 (c).trim();
            env->ReleaseStringUTFChars (s, c);
        }
        if (! env->CallBooleanMethod (gerente, env->GetMethodID (cGer, "hasPermission", "(Landroid/hardware/usb/UsbDevice;)Z"), aparelho))
        {
            if (pedir)
            {
                // a resposta não é lida daqui: hasPermission() diz na próxima tentativa
                auto cInt = env->FindClass ("android/content/Intent");
                auto intent = env->NewObject (cInt, env->GetMethodID (cInt, "<init>", "(Ljava/lang/String;)V"), env->NewStringUTF ("com.moreno.pedaleira.USB"));
                auto pacote = env->CallObjectMethod (ctx.get(), env->GetMethodID (cCtx, "getPackageName", "()Ljava/lang/String;"));
                env->CallObjectMethod (intent, env->GetMethodID (cInt, "setPackage", "(Ljava/lang/String;)Landroid/content/Intent;"), pacote);
                auto cPend = env->FindClass ("android/app/PendingIntent");
                auto pend = env->CallStaticObjectMethod (cPend, env->GetStaticMethodID (cPend, "getBroadcast", "(Landroid/content/Context;ILandroid/content/Intent;I)Landroid/app/PendingIntent;"),
                                                         ctx.get(), 0, intent, (jint) 0x04000000 /* FLAG_IMMUTABLE */);
                env->CallVoidMethod (gerente, env->GetMethodID (cGer, "requestPermission", "(Landroid/hardware/usb/UsbDevice;Landroid/app/PendingIntent;)V"), aparelho, pend);
            }
            return Achado::SemPermissao;
        }

        auto con = env->CallObjectMethod (gerente, env->GetMethodID (cGer, "openDevice", "(Landroid/hardware/usb/UsbDevice;)Landroid/hardware/usb/UsbDeviceConnection;"), aparelho);
        if (con == nullptr || env->ExceptionCheck()) { erro = juce::String::fromUTF8 ("o Android não abriu a interface"); return Achado::Erro; }
        conexao = env->NewGlobalRef (con);
        auto cCon = env->GetObjectClass (con);
        fd = env->CallIntMethod (con, env->GetMethodID (cCon, "getFileDescriptor", "()I"));
        auto raw = (jbyteArray) env->CallObjectMethod (con, env->GetMethodID (cCon, "getRawDescriptors", "()[B"));
        std::vector<juce::uint8> desc ((size_t) (raw != nullptr ? env->GetArrayLength (raw) : 0));
        if (! desc.empty()) env->GetByteArrayRegion (raw, 0, (jsize) desc.size(), (jbyte*) desc.data());
        info = UsbAudio1::ler (desc.data(), (int) desc.size());
        if (fd < 0 || ! info.ok()) { erro = juce::String::fromUTF8 ("esta interface não é compatível com o modo direto"); fd = -1; return Achado::Erro; }
        if (antes) antes();
        if (! tomar()) { devolver(); fd = -1; return Achado::Erro; }

        prepararMedida();
        contCortes = 0; falhou = false;
        startThread (juce::Thread::Priority::highest);
        return Achado::Aberto;
    }

    // ---- usbfs ----
    bool falha (const char* oque) { USBD_LOG ("%s: errno %d", oque, errno); erro = juce::String ("USB: ") + oque + " (" + juce::String (errno) + ")"; return false; }

    bool driverDoSistema (int iface, bool ligar)
    {
        usbdevfs_ioctl c { iface, (int) (ligar ? USBDEVFS_CONNECT : USBDEVFS_DISCONNECT), nullptr };
        return ioctl (fd, USBDEVFS_IOCTL, &c) >= 0;
    }
    int controlar (int tipo, int pedido, int valor, int indice, void* dados, int n)
    {
        usbdevfs_ctrltransfer c {};
        c.bRequestType = (__u8) tipo; c.bRequest = (__u8) pedido; c.wValue = (__u16) valor; c.wIndex = (__u16) indice;
        c.wLength = (__u16) n; c.timeout = 300; c.data = dados;
        return ioctl (fd, USBDEVFS_CONTROL, &c);
    }
    bool tomar()
    {
        const int vel = ioctl (fd, USBDEVFS_GET_SPEED, nullptr);
        if (vel > 2) { erro = juce::String::fromUTF8 ("interface USB rápida: ainda não atendida no modo direto"); return false; }   // 3 = high speed (8 pacotes por ms)
        const int ifs[] = { info.controle, info.entrada.iface, info.saida.iface };
        for (int i : ifs) driverDoSistema (i, false);   // falha se não havia driver: tudo bem
        for (int i : ifs)
            if (ioctl (fd, USBDEVFS_CLAIMINTERFACE, &i) < 0) return falha ("reservar");
        for (auto* f : { &info.entrada, &info.saida })
        {
            usbdevfs_setinterface s { (unsigned) f->iface, (unsigned) f->alt };
            if (ioctl (fd, USBDEVFS_SETINTERFACE, &s) < 0) return falha ("formato");
            if (f->ajustaTaxa) { juce::uint8 t[3] = { 0x80, 0xbb, 0 }; controlar (0x22, 1, 0x0100, f->ep, t, 3); }
        }
        for (int u : info.mudos) { juce::uint8 z = 0; controlar (0x21, 1, 0x0100, (u << 8) | info.controle, &z, 1); }
        USBD_LOG ("aberta: vel %d, entrada ep %02x %dch %d bytes, saida ep %02x %dch %d bytes", vel, info.entrada.ep, info.entrada.canais, info.entrada.bytes, info.saida.ep, info.saida.canais, info.saida.bytes);
        return true;
    }
    void devolver()   // a interface volta para o áudio do Android
    {
        for (auto* f : { &info.entrada, &info.saida })
            if (f->ok()) { usbdevfs_setinterface s { (unsigned) f->iface, 0 }; ioctl (fd, USBDEVFS_SETINTERFACE, &s); }
        for (int i : { info.entrada.iface, info.saida.iface, info.controle })
            if (i >= 0) ioctl (fd, USBDEVFS_RELEASEINTERFACE, &i);
        if (info.controle >= 0 && ! driverDoSistema (info.controle, true)) USBD_LOG ("driver do sistema nao voltou: errno %d", errno);
    }

    // ---- transferências ----
    struct Transf
    {
        std::vector<juce::uint64> memUrb;   // usbdevfs_urb + descritores dos pacotes (tamanho variável)
        std::vector<juce::uint8> dados;
        bool emVoo = false, entrada = false;
        int frameEntrada = -1;              // quando chegou o som que esta saída leva
        usbdevfs_urb* urb() { return reinterpret_cast<usbdevfs_urb*> (memUrb.data()); }
    };
    static constexpr int kEntradas = 8, kSaidas = 16;
    std::array<Transf, kEntradas + kSaidas> tr;

    void montar (Transf& t, const UsbAudio1::Fluxo& f, bool ent)
    {
        t.memUrb.assign ((sizeof (usbdevfs_urb) + kPacotes * sizeof (usbdevfs_iso_packet_desc)) / 8 + 1, 0);
        t.dados.assign ((size_t) (f.pacote * kPacotes), 0);
        t.entrada = ent; t.emVoo = false;
        auto* u = t.urb();
        u->type = USBDEVFS_URB_TYPE_ISO; u->endpoint = (unsigned char) f.ep; u->flags = USBDEVFS_URB_ISO_ASAP;
        u->buffer = t.dados.data(); u->number_of_packets = kPacotes; u->usercontext = &t;
    }
    bool enviar (Transf& t, const int* quadros)   // quadros por pacote (saída); nullptr na entrada
    {
        auto* u = t.urb();
        const auto& f = t.entrada ? info.entrada : info.saida;
        int total = 0;
        for (int k = 0; k < kPacotes; ++k)
        {
            const int tam = quadros != nullptr ? quadros[k] * f.canais * f.bytes : f.pacote;
            u->iso_frame_desc[k].length = (unsigned) tam;
            u->iso_frame_desc[k].actual_length = 0; u->iso_frame_desc[k].status = 0;
            total += tam;
        }
        u->buffer_length = total; u->actual_length = 0; u->status = 0;
        if (ioctl (fd, USBDEVFS_SUBMITURB, u) < 0) return falha ("enviar");
        t.emVoo = true;
        if (! t.entrada) ++saindo;
        return true;
    }
    Transf* saidaLivre() { for (auto& t : tr) if (! t.entrada && ! t.emVoo) return &t; return nullptr; }
    bool enviarSilencio()
    {
        auto* t = saidaLivre();
        if (t == nullptr) return true;
        std::fill (t->dados.begin(), t->dados.end(), (juce::uint8) 0);
        t->frameEntrada = -1;
        int q[kPacotes]; std::fill (q, q + kPacotes, 48);
        return enviar (*t, q);
    }

    static float ler (const juce::uint8* p, int bytes)
    {
        return bytes == 2 ? (float) (juce::int16) (p[0] | (p[1] << 8)) / 32768.0f
                          : (float) ((juce::int32) (((juce::uint32) p[0] << 8) | ((juce::uint32) p[1] << 16) | ((juce::uint32) p[2] << 24)) >> 8) / 8388608.0f;
    }
    static void escrever (juce::uint8* p, int bytes, float x)
    {
        x = juce::jlimit (-1.0f, 1.0f, x);
        const int v = bytes == 2 ? (int) std::lround (x * 32767.0f) : (int) std::lround (x * 8388607.0f);
        for (int b = 0; b < bytes; ++b) p[b] = (juce::uint8) (v >> (8 * b));
    }

    // entrada que chegou -> processa -> saída com o mesmo número de amostras (assim os dois lados nunca se afastam)
    bool tratarEntrada (Transf& t)
    {
        auto* u = t.urb();
        const auto& fe = info.entrada; const auto& fs = info.saida;
        const int qe = fe.canais * fe.bytes, qs = fs.canais * fs.bytes;
        int quadros[kPacotes], n = 0;
        for (int k = 0; k < kPacotes; ++k)
        {
            const auto& d = u->iso_frame_desc[k];
            int q = d.status == 0 ? (int) d.actual_length / qe : 0;
            const bool vazio = q <= 0;
            if (vazio) { q = 48; ++vazios; }
            q = juce::jmin (q, fs.pacote / qs, kMaxQuadros);
            const auto* p = t.dados.data() + k * fe.pacote;
            for (int i = 0; i < q; ++i)
            {
                // interfaces estéreo põem a guitarra em um lado ou nos dois: usa o canal mais forte
                float x = 0.0f;
                if (! vazio)
                {
                    x = ler (p + i * qe + canal * fe.bytes, fe.bytes);
                    for (int c = 0; c < juce::jmin (2, fe.canais); ++c) pico[c] = juce::jmax (pico[c] * 0.9999f, std::abs (ler (p + i * qe + c * fe.bytes, fe.bytes)));
                }
                ent[n + i] = x;
            }
            quadros[k] = q; n += q;
        }
        if (fe.canais > 1 && pico[1 - canal] > 2.0f * pico[canal] + 1.0e-4f) canal = 1 - canal;

        const int f = fase.load (std::memory_order_acquire);
        if (f == 1) medir (n); else if (f == 2) { std::fill (esq, esq + n, 0.0f); std::fill (dir, dir + n, 0.0f); } else processar (ent, esq, dir, n);

        if (saindo >= alvo + 2) { ++descartados; return true; }   // depois de um engasgo: não deixa o atraso crescer
        auto* s = saidaLivre();
        if (s == nullptr) { ++descartados; return true; }
        auto* o = s->dados.data();
        for (int i = 0; i < n; ++i, o += qs)
            for (int c = 0; c < fs.canais; ++c) escrever (o + c * fs.bytes, fs.bytes, c == 0 ? esq[i] : c == 1 ? dir[i] : 0.0f);
        s->frameEntrada = u->start_frame;
        return enviar (*s, quadros);
    }

    void run() override
    {
        setpriority (PRIO_PROCESS, 0, -19);   // prioridade de áudio do Android
        juce::ScopedNoDenormals semDenormais;
        for (int i = 0; i < kEntradas + kSaidas; ++i) montar (tr[(size_t) i], i < kEntradas ? info.entrada : info.saida, i < kEntradas);
        saindo = 0; alvo = 3; canal = 0; pico[0] = pico[1] = 0.0f; vazios = descartados = 0;
        int cortesRecentes = 0, silencio = 0;
        auto marca = juce::Time::getMillisecondCounter(), marcaLog = marca;
        bool ok = true;
        for (int i = 0; ok && i < kEntradas; ++i) ok = enviar (tr[(size_t) i], nullptr);
        for (int i = 0; ok && i < alvo; ++i) ok = enviarSilencio();

        while (ok && ! threadShouldExit())
        {
            pollfd p { fd, POLLOUT, 0 };
            if (poll (&p, 1, 100) == 0) { if (++silencio >= 10) { errno = ETIMEDOUT; ok = falha ("sem resposta"); } continue; }
            silencio = 0;
            bool faltou = false;
            for (;;)
            {
                usbdevfs_urb* u = nullptr;
                if (ioctl (fd, USBDEVFS_REAPURBNDELAY, &u) < 0) { if (errno != EAGAIN && errno != EINTR) ok = falha ("receber"); break; }
                auto& t = *static_cast<Transf*> (u->usercontext);
                t.emVoo = false;
                if (u->status == -ENODEV || u->status == -ESHUTDOWN) { errno = ENODEV; ok = falha ("desconectada"); break; }
                if (t.entrada)
                {
                    ok = tratarEntrada (t) && enviar (t, nullptr);
                    if (! ok) break;
                }
                else
                {
                    if (--saindo == 0) faltou = true;
                    if (t.frameEntrada >= 0)
                    {
                        // ms entre a chegada do primeiro pacote e a saída dele, pelo relógio da própria USB
                        const int dif = (u->start_frame - t.frameEntrada) & 0x3ff;
                        if (dif > 0 && dif < 64) filaMs.store (dif, std::memory_order_relaxed);
                    }
                }
            }
            if (! ok) break;
            const auto agora = juce::Time::getMillisecondCounter();
            if (faltou)
            {
                contCortes.fetch_add (1);
                if (agora - marca > 5000) { marca = agora; cortesRecentes = 0; }
                if (++cortesRecentes >= 3 && alvo < 8) { ++alvo; cortesRecentes = 0; USBD_LOG ("fila aumentada para %d", alvo); }
                while (ok && saindo < alvo) ok = enviarSilencio();
            }
            if (agora - marcaLog > 5000)
            {
                marcaLog = agora;
                USBD_LOG ("fila %d ms (alvo %d x %d), cortes %d, vazios %d, descartados %d, canal %d, pico %.3f", filaMs.load(), alvo, kPacotes, contCortes.load(), vazios, descartados, canal, pico[canal]);
            }
        }
        // recolhe tudo antes de liberar a memória das transferências
        for (auto& t : tr) if (t.emVoo) ioctl (fd, USBDEVFS_DISCARDURB, t.urb());
        for (int k = 0; k < 100 && std::any_of (tr.begin(), tr.end(), [] (auto& t) { return t.emVoo; }); ++k)
        {
            usbdevfs_urb* u = nullptr;
            if (ioctl (fd, USBDEVFS_REAPURBNDELAY, &u) >= 0) static_cast<Transf*> (u->usercontext)->emVoo = false;
            else if (errno == ENODEV) break;
            else usleep (2000);
        }
        if (! ok) falhou = true;
    }

    // ---- medida do laço (thread de áudio) ----
    void prepararMedida()
    {
        ruido.resize (12000);
        gravado.assign (12000 + 4800, 0.0f);
        juce::Random r (4321);
        for (auto& v : ruido) v = r.nextBool() ? 0.006f : -0.006f;   // -44 dBFS
        posMedida = -9600;   // 0,2 s para a interface assentar
        medido = -1;
        filaMs = 2 * kPacotes;
        fase = 1;
    }
    void medir (int n)
    {
        for (int i = 0; i < n; ++i, ++posMedida)
        {
            const bool tocar = posMedida >= 0 && posMedida < (int) ruido.size();
            esq[i] = dir[i] = tocar ? ruido[(size_t) posMedida] : 0.0f;
            if (posMedida >= 0 && posMedida < (int) gravado.size()) gravado[(size_t) posMedida] = ent[i];
        }
        if (posMedida >= (int) gravado.size()) { filaNaMedida = filaMs.load(); fase.store (2, std::memory_order_release); }
    }

    static constexpr int kMaxQuadros = 64;
    float ent[kPacotes * kMaxQuadros] {}, esq[kPacotes * kMaxQuadros] {}, dir[kPacotes * kMaxQuadros] {};
    std::vector<float> ruido, gravado;
    std::atomic<int> fase { 0 }, filaMs { 0 }, filaNaMedida { 0 }, contCortes { 0 };   // fase: 1 medindo, 2 a analisar, 3 tocando
    std::atomic<bool> falhou { false };
    int posMedida = 0, medido = -1;
    int saindo = 0, alvo = 3, canal = 0, vazios = 0, descartados = 0;
    float pico[2] {};
    UsbAudio1 info;
    std::function<void()> antes;
    int fd = -1;
    jobject conexao = nullptr;
};
} // namespace ped
#endif
