#include "Simulada.h"

#include "Red.h"

#include <cstring>

#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <map>
#include <mutex>
#include <thread>

#include "nucleo/Compositor.h"
#include "nucleo/FileInput.h"

namespace {
std::atomic<bool> hayCable{true};
std::mutex mUlt;
std::map<std::string, SalidaSimulada> ult;
std::map<std::string, CamaraSimulada> camaras;
struct Paso { uint64_t ini = 0, fin = 0; std::string tc; bool rec = false; };
std::map<std::string, Paso> pasos;

// Un paquete como lo entrega el extractor de AJA
void Gump(std::vector<uint8_t>& s, bool hanc, bool y, int linea, uint8_t did, uint8_t sdid, const std::vector<uint8_t>& d) {
    s.push_back(0xFF);
    s.push_back((uint8_t)(0x80 | (y ? 0x20 : 0) | (hanc ? 0x10 : 0) | (linea >> 7 & 15)));
    s.push_back((uint8_t)(0x80 | (linea & 0x7F)));
    unsigned suma = did + sdid + (unsigned)d.size();
    s.push_back(did); s.push_back(sdid); s.push_back((uint8_t)d.size());
    for (uint8_t x : d) { s.push_back(x); suma += x; }
    s.push_back((uint8_t)suma);
}
void Datos(const CamaraSimulada& c, uint64_t n, std::vector<uint8_t>& s) {
    const int ff = (int)(n % 25), ss = (int)(n / 25 % 60);
    uint8_t g[8] = {}, t[16];
    if (c.marca == 2) {  // letra, rollo, día y mes en un bloque; el clip y el comodín en el otro
        const int mi = (int)(n & 1), rollo = atoi(c.clip.c_str() + 1), clip = atoi(c.clip.c_str() + 6), num = mi ? clip : rollo, w = 'Z' - 'A' + 10;
        g[0] = c.rec ? 8 : 0;
        g[1] = num % 10; g[2] = num / 10 % 10; g[3] = num / 100 % 10;
        g[4] = (uint8_t)mi;
        if (mi) { g[5] = (uint8_t)((10 >> 4) << 2 | w >> 4); g[7] = 10; g[6] = w & 15; } else { g[5] = 12; g[6] = 24 & 15; g[4] |= 4; g[7] = (uint8_t)(c.clip[0] - 'A'); }
    }
    const uint8_t dig[8] = {(uint8_t)(ff % 10), (uint8_t)(ff / 10), (uint8_t)(ss % 10), (uint8_t)(ss / 10), 0, 0, 1, 1};
    for (int i = 0; i < 8; ++i) { t[i * 2] = (uint8_t)(dig[i] << 4); t[i * 2 + 1] = (uint8_t)(g[i] << 4); }
    Gump(s, true, false, 10, 0x60, 0x60, std::vector<uint8_t>(t, t + 16));
    if (c.marca != 1) return;
    std::vector<uint8_t> r(11, 0);
    if (c.rec) r[10] = 2;
    Gump(s, true, true, 9, 0x52, 0x4D, r);
    std::vector<uint8_t> b = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x0D, 0x0E, 0x17, 0, 0, 0, 0x11, 0x01, 0x01, 0x83, 0x00, 0x10, 0x00};
    b.resize(20 + 4096 + 24);
    auto u = [&](size_t o, uint32_t v) { for (int i = 0; i < 4; ++i) b[20 + o + i] = (uint8_t)(v >> (8 * i)); };
    auto tx = [&](size_t o, const std::string& v) { for (size_t i = 0; i < v.size(); ++i) b[20 + o + i] = (uint8_t)v[i]; };
    u(0x14, 1920); u(0x5C, 5600); u(0x60, 0); u(0x74, (uint32_t)c.ei); u(0xC4, 0x3F800000); u(0x170, 10001); u(0x190, 1728); u(0x1A0, 24000); u(0x1A4, 2);
    u(0x374, 1); u(0x378, 2350); u(0x37C, 32000); u(0x384, 4000); b[20 + 0x388] = 2; b[20 + 0x38A] = 600 & 255; b[20 + 0x38B] = 600 >> 8;
    tx(0xCC, "Default.ALF4"); tx(0x178, c.clip.substr(0, 1)); tx(0x2E0, "1.3.0"); tx(0x2F8, "Alexa 35"); tx(0x398, "Signature Prime 32"); tx(0x6B0, c.clip.substr(0, 6)); tx(0x6BB, c.clip);
    for (int k = 0; k < 18; ++k) {
        std::vector<uint8_t> q = {1, 0, (uint8_t)(k + 1)};
        q.insert(q.end(), b.begin() + k * 230, b.begin() + (k + 1) * 230);
        Gump(s, false, true, 9 + k / 7, 0x44, 0x04, q);
    }
}

struct Modo { int w, h; double fps; };
Modo DeClave(const std::string& k) { return {k.compare(0, 4, "2160") == 0 ? 3840 : 1920, k.compare(0, 4, "2160") == 0 ? 2160 : 1080, std::max(1.0, atof(k.c_str() + 5))}; }

class Entrada final : public ICapture {
public:
    explicit Entrada(std::string id) : id_(std::move(id)) {
        std::vector<uint16_t> y(1920), c(960, 512);
        img_.resize((size_t)5120 * 1080);
        for (int x = 0; x < 1920; ++x) y[x] = (uint16_t)(64 + x * 876 / 1919);
        for (int i = 0; i < 1080; ++i) PackV210Line(y.data(), c.data(), c.data(), 1920, &img_[(size_t)i * 5120]);
    }
    ~Entrada() override { Para(); }
    bool Start(std::string&) override { sigue_ = true; hilo_ = std::thread([this] { Corre(); }); return true; }
    void Stop() override { Para(); }
    CaptureStatus GetStatus() override {
        std::lock_guard<std::mutex> l(m_);
        CaptureStatus s;
        s.signal = hayCable;
        s.modeName = s.modeKey = "1080p25";
        s.fps = 25;
        s.timecode = tc_;
        s.callbacks = s.frames = n_;
        return s;
    }
    uint64_t WithLatestFrame(uint64_t visto, const FrameFn& f) override {
        std::lock_guard<std::mutex> l(m_);
        if (!hayCable || n_ <= visto) return visto;
        f(img_.data(), 1920, 1080, 5120, false, 1);
        return n_;
    }
    bool TenBit() const override { return true; }
    AncReader* Anc() override { return &anc_; }
    void Retain() override { ++r_; }
    void Drop() override { if (--r_ == 0) delete this; }

private:
    void Para() { sigue_ = false; if (hilo_.joinable()) hilo_.join(); }
    void Corre() {
        const auto t0 = std::chrono::steady_clock::now();
        for (uint64_t n = 1; sigue_; ++n) {
            std::this_thread::sleep_until(t0 + std::chrono::milliseconds(40 * n));
            CamaraSimulada c;
            { std::lock_guard<std::mutex> l(mUlt); auto i = camaras.find(id_); if (i != camaras.end()) c = i->second; }
            if (!hayCable) { anc_.Reset(); continue; }
            if (c.marca) {
                std::vector<uint8_t> b(3, 0);  // con algo de relleno delante
                Datos(c, n, b);
                b.resize(8192);
                std::vector<AncPacket> v;
                AncFromGump(b.data(), b.size(), v);
                anc_.Frame(v, 25);
            }
            std::string tc = anc_.Data().timecode;
            if (tc.empty()) tc = "10:00:00:00";
            {
                std::lock_guard<std::mutex> l(mUlt);
                Paso& p = pasos[id_];
                if (c.rec && !p.rec) { p.ini = n; p.tc = tc; }
                if (!c.rec && p.rec) p.fin = n;
                p.rec = c.rec;
            }
            {   // arriba a la izquierda, un cuadro de gris que dice qué número de cuadro es
                std::lock_guard<std::mutex> l(m_);
                std::vector<uint16_t> y(66, (uint16_t)(100 + n % 100 * 8)), k(33, 512);
                for (int i = 0; i < 64; ++i) PackV210Line(y.data(), k.data(), k.data(), 66, &img_[(size_t)i * 5120]);
                n_ = n;
                tc_ = tc;
            }
            CapturedFrame f;
            f.data = img_.data();  // solo lo cambia este hilo
            f.w = 1920; f.h = 1080; f.rowBytes = 5120;
            f.index = (int64_t)n;
            f.rec = anc_.RecAhora();
            f.timecode = &tc;
            f.anc = &anc_;
            Tap(f);
        }
    }
    std::string id_, tc_ = "--:--:--:--";
    AncReader anc_;
    std::mutex m_;
    uint64_t n_ = 0;
    std::atomic<bool> sigue_{false};
    std::thread hilo_;
    std::atomic<int> r_{1};
    std::vector<uint8_t> img_;
};

class Sale final : public IPlayout {
public:
    explicit Sale(std::string id) : id_(std::move(id)) {}
    ~Sale() override { Stop(); }
    bool Start(const std::string& k, int, bool, RenderFn render, std::string&) override {
        const Modo m = DeClave(k);
        w_ = m.w; h_ = m.h; nombre_ = k;
        sigue_ = true;
        hilo_ = std::thread([this, render, m] {
            SalidaSimulada s;
            s.w = m.w; s.h = m.h; s.fila = Compositor::V210RowBytes(m.w);
            s.datos.resize((size_t)s.fila * m.h);
            while (sigue_) {
                const auto t = std::chrono::steady_clock::now();
                render(s.datos.data(), s.fila);
                ++s.cuadros;
                { std::lock_guard<std::mutex> l(mUlt); ult[id_] = s; }
                std::this_thread::sleep_until(t + std::chrono::duration<double>(1 / m.fps));
            }
        });
        return true;
    }
    void Stop() override { sigue_ = false; if (hilo_.joinable()) hilo_.join(); }
    int Width() const override { return w_; }
    int Height() const override { return h_; }
    std::string ModeName() const override { return nombre_; }
    uint64_t Late() const override { return 0; }
    uint64_t Dropped() const override { return 0; }
    double LastRenderMs() const override { return 0; }
    void Retain() override { ++r_; }
    void Drop() override { if (--r_ == 0) delete this; }

private:
    std::string id_, nombre_;
    int w_ = 0, h_ = 0;
    std::atomic<int> r_{1};
    std::atomic<bool> sigue_{false};
    std::thread hilo_;
};

class Toma final : public IConnector {
public:
    Toma(std::string id, std::string n) : id_(std::move(id)), n_(std::move(n)) {}
    std::string Id() const override { return id_; }
    DeviceInfo Query() override {
        DeviceInfo d;
        d.vendor = "Simulada";
        d.name = n_;
        d.hasInput = d.hasOutput = d.active = true;
        d.duplex = "half duplex";
        return d;
    }
    ICapture* CreateCapture(int, const std::string&, bool) override { return new Entrada(id_); }
    IPlayout* CreatePlayout() override { return new Sale(id_); }
    bool OutputMode(const std::string& k, VideoMode& m) override {
        const Modo x = DeClave(k);
        m.key = m.name = k;
        m.w = x.w; m.h = x.h; m.fps = x.fps;
        return true;
    }

private:
    std::string id_, n_;
};
}  // namespace

std::unique_ptr<IConnector> TomaSimulada(const std::string& id, const std::string& n) { return std::make_unique<Toma>(id, n); }
void SenalSimulada(bool hay) { hayCable = hay; }
void SimulaCamara(const std::string& id, const CamaraSimulada& c) { std::lock_guard<std::mutex> l(mUlt); camaras[id] = c; }
SalidaSimulada UltimoCuadro(const std::string& id) { std::lock_guard<std::mutex> l(mUlt); return ult[id]; }
void RecSimulado(const std::string& id, uint64_t& ini, uint64_t& fin, std::string& tc) { std::lock_guard<std::mutex> l(mUlt); const Paso& p = pasos[id]; ini = p.ini; fin = p.fin; tc = p.tc; }
int NumeroDeCuadro(const uint8_t* p) {
    int s = 0;
    for (int k = 0; k < 8; ++k) { const uint8_t* q = p + 5120 * (16 + k) + 32; s += (q[4] | q[5] << 8) & 1023; }  // la luminancia de un píxel de dentro
    return (int)std::lround((s / 8.0 - 100) / 8);
}

// ------------------------------------------------------------------ Stream Deck
namespace {
std::mutex mDeck;
int deckPid = 0;
bool deckElgato = false;
DeckVisto deckVe;
std::map<int, std::vector<uint8_t>> deckMedias;  // lo que va llegando de cada imagen
std::vector<bool> deckTeclas(32);
bool deckCambia = false;
class DeckFalso : public IHid {
public:
    explicit DeckFalso(int pid) : pid_(pid) {}
    bool Escribe(const uint8_t* d, size_t n) override {
        std::lock_guard<std::mutex> l(mDeck);
        if (deckPid != pid_) return false;
        const bool v2 = d[1] == 0x07, primero = pid_ == 0x0060, viejo = primero || pid_ == 0x0063;
        const int tecla = v2 ? d[2] : d[5] - 1;
        const size_t cab = v2 ? 8 : 16, parte = v2 ? (size_t)(d[6] | d[7] << 8) : (size_t)d[2] - (primero ? 1 : 0);
        auto& m = deckMedias[tecla];
        if (n != (primero ? 8191u : 1024u) || d[0] != 0x02 || v2 == viejo || (parte == 0) != m.empty()) ++deckVe.mal;
        const size_t z = v2 ? (size_t)(d[4] | d[5] << 8) : primero ? (54 + 72 * 72 * 3) / 2 : n - cab;  // el primero, en dos mitades
        m.insert(m.end(), d + cab, d + cab + z);
        if (d[v2 ? 3 : 4]) {
            if (!v2) m.resize((size_t)(m[2] | m[3] << 8));  // el BMP dice lo que mide
            deckVe.imagen[tecla] = m;
            ++deckVe.imagenes;
            m.clear();
        }
        return true;
    }
    bool Caracteristica(const uint8_t* d, size_t) override {
        std::lock_guard<std::mutex> l(mDeck);
        if (deckPid != pid_) return false;
        if ((d[0] == 0x03 && d[1] == 0x02) || (d[0] == 0x0B && d[1] == 0x63)) deckVe.logo = true;
        else if (d[0] == 0x03 && d[1] == 0x08) deckVe.brillo = d[2];
        else if (d[0] == 0x05 && d[1] == 0x55 && d[2] == 0xAA && d[3] == 0xD1 && d[4] == 0x01) deckVe.brillo = d[5];
        else ++deckVe.mal;
        return true;
    }
    int Lee(uint8_t* d, size_t n, int ms) override {
        {
            std::lock_guard<std::mutex> l(mDeck);
            if (deckPid != pid_) return -1;
            if (deckCambia) {
                deckCambia = false;
                const bool viejo = pid_ == 0x0060 || pid_ == 0x0063;
                std::memset(d, 0, n);
                d[0] = 0x01;
                if (!viejo) d[2] = 15;
                for (size_t i = 0; i < 32; ++i) d[(viejo ? 1 : 4) + i] = deckTeclas[i];
                return viejo ? 17 : 512;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
        return 0;
    }

private:
    int pid_;
};
}  // namespace
StreamDeck::Usb DeckSimulado() {
    return {[] { std::lock_guard<std::mutex> l(mDeck); std::vector<HidInfo> v; if (deckPid) { HidInfo i; i.ruta = "x"; i.pid = deckPid; v.push_back(i); } return v; },
            [](const std::string&, std::string&) -> std::unique_ptr<IHid> { std::lock_guard<std::mutex> l(mDeck); return std::make_unique<DeckFalso>(deckPid); },
            [] { std::lock_guard<std::mutex> l(mDeck); return deckElgato; }};
}
void EnchufaDeck(int pid) { std::lock_guard<std::mutex> l(mDeck); deckPid = pid; deckVe = DeckVisto(); deckMedias.clear(); std::fill(deckTeclas.begin(), deckTeclas.end(), false); }
void AbreElgato(bool si) { std::lock_guard<std::mutex> l(mDeck); deckElgato = si; }
void PulsaDeck(int t, bool abajo) { std::lock_guard<std::mutex> l(mDeck); deckTeclas[(size_t)t] = abajo; deckCambia = true; }
DeckVisto VeDeck() { std::lock_guard<std::mutex> l(mDeck); return deckVe; }

// ------------------------------------------------------------------ Tangent Hub
namespace {
void H32(std::string& s, uint32_t v) { for (int i = 24; i >= 0; i -= 8) s += (char)(v >> i & 255); }
uint32_t L32(const std::string& s, size_t p) { return p + 4 > s.size() ? 0 : (uint32_t)(uint8_t)s[p] << 24 | (uint32_t)(uint8_t)s[p + 1] << 16 | (uint32_t)(uint8_t)s[p + 2] << 8 | (uint32_t)(uint8_t)s[p + 3]; }
std::string LTexto(const std::string& s, size_t& p) { const uint32_t n = L32(s, p); p += 4; const std::string t = s.substr(std::min(p, s.size()), n); p += n; return t; }
}
HubSimulado::HubSimulado() : oye_(new Tcp), con_(new Tcp) { oye_->Escucha(puerto_); }
HubSimulado::~HubSimulado() { delete con_; delete oye_; }
void HubSimulado::Manda(const std::string& m) { std::string s; H32(s, (uint32_t)m.size()); s += m; con_->Envia(s.data(), s.size()); }
bool HubSimulado::Mensaje(std::string& m, int ms) {
    const auto fin = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    for (;;) {
        if (llega_.size() >= 4 && llega_.size() >= 4 + (size_t)L32(llega_, 0)) { const size_t n = L32(llega_, 0); m = llega_.substr(4, n); llega_.erase(0, 4 + n); return true; }
        const int queda = (int)std::chrono::duration_cast<std::chrono::milliseconds>(fin - std::chrono::steady_clock::now()).count();
        if (queda <= 0) return false;
        char b[2048];
        const int n = con_->Recibe(b, sizeof(b), queda);
        if (n < 0) return false;
        llega_.append(b, (size_t)n);
    }
}
bool HubSimulado::Conecta(std::string& programa, std::string& carpeta, unsigned& modo) {
    llega_.clear();
    if (!oye_->Acepta(*con_, 5000)) return false;
    std::string s, m;
    for (uint32_t v : {0x01u, 4u, 1u, 0x11u, 0x00110001u}) H32(s, v);  // hola: versión 4, una mesa, una Ripple
    Manda(s);
    if (!Mensaje(m, 3000) || L32(m, 0) != 0x81) return false;
    size_t p = 4;
    programa = LTexto(m, p);
    carpeta = LTexto(m, p);
    if (!Mensaje(m, 3000) || L32(m, 0) != 0x85) return false;
    modo = L32(m, 4);
    return true;
}
void HubSimulado::Mueve(unsigned id, float c) { std::string s; uint32_t v; std::memcpy(&v, &c, 4); H32(s, 0x02); H32(s, id); H32(s, v); Manda(s); }
void HubSimulado::Orden(int cual, unsigned id) { std::string s; H32(s, (uint32_t)cual); H32(s, id); Manda(s); }
void HubSimulado::Oye(int ms) {
    std::string m;
    while (Mensaje(m, ms)) {
        if (L32(m, 0) == 0x82) { const uint32_t v = L32(m, 8); float f; std::memcpy(&f, &v, 4); valores[L32(m, 4)] = {f, L32(m, 12) != 0}; }
        if (L32(m, 0) == 0x86) { textos.clear(); size_t p = 8; for (uint32_t i = 0; i < L32(m, 4); ++i) { textos.push_back(LTexto(m, p)); p += 4; } }
    }
}
