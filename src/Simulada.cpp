#include "Simulada.h"

#include "Http.h"
#include "Js.h"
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
#include "Platform.h"
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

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

// Un menú como el que saca una cámara en su imagen: arriba y abajo, con la etiqueta en gris y el valor en blanco
void PintaMenu(std::vector<uint8_t>& im, const CamaraSimulada& c) {
    static const std::vector<uint8_t> ttf = [] { std::vector<uint8_t> d; if (FILE* f = plat::OpenFile(plat::BundledPath("Inter-SemiBold.ttf"), "rb")) { fseek(f, 0, SEEK_END); d.resize((size_t)ftell(f)); fseek(f, 0, SEEK_SET); if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); fclose(f); } return d; }();
    stbtt_fontinfo fo;
    if (ttf.empty() || !stbtt_InitFont(&fo, ttf.data(), 0)) return;
    const int w = 1920, h = 1080, alto = 62;
    const float e = stbtt_ScaleForMappingEmToPixels(&fo, 38);
    for (int banda = 0; banda < 2; ++banda) {
        std::vector<uint16_t> y((size_t)w * alto), cb((size_t)w / 2 * alto, 512), cr = cb;
        for (int j = 0; j < alto; ++j) for (int x = 0; x < w; ++x) y[(size_t)j * w + x] = (uint16_t)(64 + x * 876 / 1919);
        auto pon = [&](float x, const std::string& t, int luz, bool rojo = false) {
            for (char q : t) {
                int a, l, bw, bh, ox, oy;
                stbtt_GetCodepointHMetrics(&fo, q, &a, &l);
                if (unsigned char* m = stbtt_GetCodepointBitmap(&fo, e, e, q, &bw, &bh, &ox, &oy)) {
                    for (int sombra = 1; sombra >= 0; --sombra) for (int j = 0; j < bh; ++j) for (int i = 0; i < bw; ++i) {
                        const int X = (int)x + ox + i + sombra * 2, Y = 44 + oy + j + sombra * 2, k = m[j * bw + i];
                        if (!k || X < 0 || X >= w || Y < 0 || Y >= alto) continue;
                        uint16_t& v = y[(size_t)Y * w + X];
                        v = (uint16_t)(v + ((sombra ? 64 : luz) - v) * k / 255);
                        if (!sombra && rojo) { cb[(size_t)Y * w / 2 + X / 2] = 410; cr[(size_t)Y * w / 2 + X / 2] = 860; }
                    }
                    stbtt_FreeBitmap(m, nullptr);
                }
                x += a * e;
            }
            return x;
        };
        auto dato = [&](float x, const char* n, const std::string& v) { pon(pon(x, n, 560) + 10, v, 900); };
        if (!banda) {
            dato(130, "FPS", "25.000");
            dato(430, "SHUTTER", "180.0");
            pon(910, c.rec ? "REC" : "STBY", c.rec ? 420 : 900, c.rec);
            dato(1130, "EI", std::to_string(c.ei));
            dato(1330, "ND", "0.6");
            dato(1530, "WB", "5600K +0.0");
        } else {
            pon(60, c.clip.substr(0, 6) + " " + c.clip.substr(6), 900);
            pon(1200, "LOG-C4", 900);
        }
        for (int j = 0; j < alto; ++j) PackV210Line(&y[(size_t)j * w], &cb[(size_t)j * w / 2], &cr[(size_t)j * w / 2], w, &im[(size_t)(j + (banda ? h - alto - 4 : 8)) * 5120]);
    }
}

struct Modo { int w, h; double fps; };
Modo DeClave(const std::string& k) { return {k.compare(0, 4, "2160") == 0 ? 3840 : 1920, k.compare(0, 4, "2160") == 0 ? 2160 : 1080, std::max(1.0, atof(k.c_str() + 5))}; }

class Entrada final : public ICapture {
public:
    explicit Entrada(std::string id) : id_(std::move(id)) { Rampa(); }
    void Rampa() {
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
                if (c.escribe != ve_.escribe || c.rec != ve_.rec || c.clip != ve_.clip || c.ei != ve_.ei) { if (c.escribe) PintaMenu(img_, c); else Rampa(); ve_ = c; }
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
    CamaraSimulada ve_;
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

// ------------------------------------------------------------------ cámaras por red
CamaraWeb::CamaraWeb(int marca) : marca_(marca) {
    if (marca == 2) v_ = {{"REC", 0}, {"Camera.Gain.ExposureIndex.Value", 800}, {"Camera.NDFilter.Value", 1}, {"Camera.Shutter.Angle.DisplayValue", 180}, {"Camera.WhiteBalance.ColorTemperature.Value", 5600}, {"Camera.WhiteBalance.ColorTemperature.Tint.Value", 0}, {"P.Clip.Mediabox.Video.Format.FrameRate", 25}};
    else if (marca) v_ = {{"RECORD_STATE", 0}, {"ISO", 800}, {"COLOR_TEMPERATURE", 5600}, {"SENSOR_FRAME_RATE", 25000}};
    else v_ = {{"MajorState", 7}, {"ExposureIndex", 7}, {"NDFilterPosition", 0}, {"ShutterNominal", 172.8}, {"FPSNominal", 25}, {"WBCurrentKelvin", 5600}, {"WBCurrentColorComp", 0}, {"CameraIndex", 2}};
    oye_.Escucha(puerto_);
    hilo_ = std::thread([this] { Corre(); });
}
CamaraWeb::~CamaraWeb() {
    fin_ = true;
    hilo_.join();
    for (auto& h : otros_) h.join();
}
void CamaraWeb::Pon(const std::string& k, double v) { std::lock_guard<std::mutex> l(m_); v_[k] = v; n_[k] = ++va_; }
double CamaraWeb::Vale(const std::string& k) { std::lock_guard<std::mutex> l(m_); return v_[k]; }
void CamaraWeb::Clip(const std::string& c) { std::lock_guard<std::mutex> l(m_); clip_ = c; n_["CLIP_NAME"] = ++va_; }
std::string CamaraWeb::Var(const std::string& k) {  // con 'm_'
    const bool lista = k == "MajorState" || k == "ExposureIndex" || k == "NDFilterPosition" || k == "CameraIndex";
    const int n = k == "MajorState" ? 9 : k == "ExposureIndex" ? 17 : k == "NDFilterPosition" ? 5 : 26;
    const double mi = lista ? 0 : k == "ShutterNominal" ? 5 : k == "FPSNominal" ? .75 : k == "WBCurrentKelvin" ? 2000 : -16, ma = lista ? n - 1 : k == "ShutterNominal" ? 356 : k == "FPSNominal" ? 120 : k == "WBCurrentKelvin" ? 11000 : 16;
    Js j = Js::Obj({{"value", v_[k]}, {"type", lista ? "enumint" : "float"}, {"min", mi}, {"max", ma}, {"readonly", k == "MajorState" ? 1 : 0}});
    if (lista) { std::vector<Js> p(n, Js(3)); j.Pon("properties", Js::Lis(p)); }
    return TextoJs(j);
}
void CamaraWeb::Atiende(Tcp* t) {
    std::unique_ptr<Tcp> c(t);
    std::string b;
    char d[8192];
    while (!fin_) {
        const int n = c->Recibe(d, sizeof(d), 50);
        if (n < 0) return;
        b.append(d, (size_t)n);
        const size_t f = b.find("\r\n\r\n");
        if (f == std::string::npos) continue;
        const size_t cl = b.find("Content-Length: "), largo = cl < f ? (size_t)atoi(b.c_str() + cl + 16) : 0;
        if (b.size() < f + 4 + largo) continue;
        const std::string pide = b.substr(0, b.find(" HTTP")), cuerpo = b.substr(f + 4, largo);
        b.erase(0, f + 4 + largo);
        std::string r;
        if (pide == "GET /all.cgi") {
            std::lock_guard<std::mutex> l(m_);
            const int id = (int)sesion_.size() % 4;
            sesion_[id] = va_;
            for (const auto& x : std::map<std::string, double>(v_)) r += (r.empty() ? "" : ",") + ("\"" + x.first + "\":") + Var(x.first);
            r = "{\"id\":" + std::to_string(id) + ",\"variables\":{" + r + ",\"ClipName\":{\"value\":\"" + clip_ + "\",\"type\":\"string\",\"readonly\":1}},\"commands\":{\"_a\":\"RecordingStart\",\"_b\":\"RecordingStop\"}}";
        } else if (pide.compare(0, 19, "GET /update.cgi?id=") == 0) {
            const int id = atoi(pide.c_str() + 19);
            for (int k = 0; k < 20 && !fin_ && r.empty(); ++k) {
                {
                    std::lock_guard<std::mutex> l(m_);
                    if (!sesion_.count(id)) r = "{\"ERROR\":\"Invalid id\"}";
                    else {
                        for (const auto& x : n_) if (x.second > sesion_[id]) r += (r.empty() ? "" : ",") + (x.first == "CLIP_NAME" ? "\"ClipName\":{\"value\":\"" + clip_ + "\"}" : "\"" + x.first + "\":" + Var(x.first));
                        if (!r.empty()) { r = "{\"id\":" + std::to_string(id) + ",\"variables\":{" + r + "}}"; sesion_[id] = va_; }
                    }
                }
                if (r.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            if (r.empty()) r = "{\"id\":" + std::to_string(id) + ",\"variables\":{}}";
        } else if (pide == "GET /js/all-dg.min.js") {
            r = "var c={};c.MajorState={name:\"MajorState\",value:\"X\",type:\"MajorState\"};c.ExposureIndex={name:\"ExposureIndex\",value:\"X\",type:\"ExposureIndex\"};c.NDFilterPosition={name:\"NDFilterPosition\",value:\"X\",type:\"NDFilter\"};"
                "var d={MajorState:\"_aiYR0OjXEeSdT43XlOyQBg _IyoSkOjXEeSdT43XlOyQBg\".split(\" \")};var e={MajorState:[\"DELETE_CLIP\",\"FORMAT\",\"IDLE\",\"PLAYBACK\",\"PRERECORD\",\"REC\",\"SHUTDOWN\",\"STBY\",\"UPDATE\"],"
                "ExposureIndex:\"EI_160 EI_200 EI_250 EI_320 EI_400 EI_500 EI_640 EI_800 EI_1000 EI_1280 EI_1600 EI_2000 EI_2560 EI_3200 EI_4000 EI_5120 EI_6400\".split(\" \"),NDFilter:[\"CLEAR\",\"ZERO_POINT_SIX\",\"ONE_POINT_TWO\",\"ONE_POINT_EIGHT\",\"TWO_POINT_FOUR\"]};"
                "var a={en:{}};a.en.ENUM_NDFilter_CLEAR=\"ND  -\";a.en.ENUM_NDFilter_ZERO_POINT_SIX=\"ND 0.6\";a.en.ENUM_NDFilter_ONE_POINT_TWO=\"ND 1.2\";a.en.ENUM_NDFilter_ONE_POINT_EIGHT=\"ND 1.8\";a.en.ENUM_NDFilter_TWO_POINT_FOUR=\"ND 2.4\";";
        } else if (pide == "POST /set.cgi") {
            Js j;
            if (LeeJs(cuerpo, j)) for (const auto& x : j.h) Pon(x.first, x.second.n);
            r = "{\"result\":1}";
        } else if (pide == "POST /call.cgi") { Rec(cuerpo.find("_a") != std::string::npos); r = "{\"result\":0}"; }
        const std::string s = (r.empty() ? "HTTP/1.1 404 No\r\nContent-Length: 0\r\n\r\n" : "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(r.size()) + "\r\n\r\n") + r;
        if (!c->Envia(s.data(), s.size())) return;
    }
}
void CamaraWeb::Venice() {  // una conexión; mientras dura, no entra nadie más
    WebSocket w;
    if (!w.Atiende(oye_, 50, "usuario:clave")) return;
    dentro = true;
    long visto;
    bool avisa = false;
    { std::lock_guard<std::mutex> l(m_); visto = va_; }
    auto prop = [&](const std::string& k) -> std::pair<std::string, Js> {  // con 'm_'
        if (k == "REC") return {"Storage.Media.Recording", Js::Obj({{"media.1", "NotRecording"}, {"media.5", v_[k] ? "Recording" : "NotRecording"}})};
        if (k == "CLIP_NAME") return {"P.Clip.Mediabox.ClipName", Js(clip_)};
        char b[32];
        snprintf(b, sizeof(b), k.find("ExposureIndex") != std::string::npos ? "%.0fEI" : "%g", v_[k]);
        return {k, k.find("NDFilter") != std::string::npos ? Js::Obj({{"cam", v_[k]}}) : Js(std::string(b))};
    };
    std::string b, t;
    while (!fin_) {
        const int q = w.Recibe(t, 20);
        if (q < 0) break;
        if (q > 0) b += t;
        size_t i = 0;
        Js j;
        while (i < b.size() && LeePack(b, i, j)) {
            if (j.que != Js::Lista || j.h.size() < 4) continue;
            const std::string que = j.En(2)->t;
            const Js* p = j.En(3)->En((size_t)0);
            Js r;
            if (que == "Alternate.Authentication.Basic" && (!p || p->Texto("username") != "usuario" || p->Texto("password") != "clave")) { std::string s; PonPack(s, Js::Lis({1, *j.En(1), Js::Lis({403, "no"}), Js()})); w.Manda(s, false); continue; }
            if (que == "Notify.Subscribe") avisa = true;
            if (que == "Property.GetValue" && p) { std::lock_guard<std::mutex> l(m_); r = Js::Obj({}); for (const auto& x : v_) { const auto y = prop(x.first); if (p->Hijo(y.first)) r.Pon(y.first, y.second); } if (p->Hijo("P.Clip.Mediabox.ClipName")) r.Pon("P.Clip.Mediabox.ClipName", Js(clip_)); }
            if (que == "Capability.GetValue") r = Js::Obj({{"Camera.Gain.ExposureIndex.Value", Js::Lis({Js::Bool(true), "", Js::Lis({"400EI", "800EI", "1600EI", "3200EI"})})}});
            if (que == "Property.SetValue" && p) for (const auto& x : p->h) if (x.first != "Camera.NDFilter.Mode" && x.second.Valor(-1) >= 0) Pon(x.first, x.second.Valor());
            if (que == "Button.SendKeys") Rec(!Vale("REC"));
            std::string s;
            PonPack(s, Js::Lis({1, *j.En(1), Js(), r}));
            w.Manda(s, false);
        }
        b.erase(0, i);
        std::string s;
        {
            std::lock_guard<std::mutex> l(m_);
            for (const auto& x : n_) if (avisa && x.second > visto && (x.first == "CLIP_NAME" || v_.count(x.first))) { const auto y = prop(x.first); PonPack(s, Js::Lis({2, "Notify.Property.Value.Changed", Js::Lis({Js::Obj({{y.first, y.second}})})})); }
            visto = va_;
        }
        if (!s.empty()) w.Manda(s, false);
    }
    dentro = false;
}
void CamaraWeb::Corre() {
    while (!fin_) {
        if (marca_ == 2) { Venice(); continue; }
        if (!marca_) {
            auto t = std::make_unique<Tcp>();
            if (oye_.Acepta(*t, 50)) otros_.emplace_back([this, p = t.release()] { Atiende(p); });
            continue;
        }
        WebSocket w;
        if (!w.Atiende(oye_, 50)) continue;
        long visto = 0;
        bool config = false, contesta = true;
        auto ping = std::chrono::steady_clock::now();
        for (std::string t; !fin_;) {
            const int q = w.Recibe(t, 20);
            if (q < 0) break;
            Js j;
            if (q > 0 && LeeJs(t, j)) {
                const std::string tipo = j.Texto("type");
                if (tipo == "rcp_config") config = true;
                if (tipo == "rcp_session") contesta = true;
                if (tipo == "rcp_set") Pon(j.Texto("id"), j.Numero("value"));
            }
            if (!config) continue;
            if (std::chrono::steady_clock::now() - ping > std::chrono::milliseconds(700)) {  // si no se le contesta, corta, como la de verdad
                if (!contesta) break;
                contesta = false;
                ping = std::chrono::steady_clock::now();
                w.Manda("{\"type\":\"rcp_session\",\"status\":\"open\",\"data\":7}", true);
            }
            std::vector<std::string> s;
            {
                std::lock_guard<std::mutex> l(m_);
                if (!visto) s.push_back("{\"type\":\"rcp_cur_cam_info\",\"id\":\"CAMERA_INFO\",\"camera_type\":{\"num\":51,\"str\":\"V-RAPTOR\"}}");
                for (const auto& x : v_) if (!visto || n_[x.first] > visto) s.push_back("{\"type\":\"rcp_cur_int\",\"id\":\"" + x.first + "\",\"cur\":{\"val\":" + std::to_string((long)x.second) + "}}");
                if (!visto || n_["CLIP_NAME"] > visto) s.push_back("{\"type\":\"rcp_cur_str\",\"id\":\"CLIP_NAME\",\"display\":{\"str\":\"" + clip_ + "\"}}");
                visto = va_;
            }
            for (const auto& x : s) w.Manda(x, true);
        }
    }
}

// ------------------------------------------------------------------ Sony por Camera Remote
SonySimulada::SonySimulada(bool fx3, int puerto) : fx3_(fx3), puerto_(puerto) {
    const std::vector<double> angulos = {5600, 11200, 22500, 45000, 90000, 144000, 172800, 180000, 270000, 360000};
    v_ = {{0xD00E, {6, 1, true, 180000, angulos, ""}}, {0xD010, {2, 1, true, 2, {1, 2}, ""}}, {0xD286, {2, 2, true, 8, {}, ""}}, {0xD20F, {4, 1, true, 5600, {}, "", 2000, 15000}},
          {0xE00B, {0xFFFF, 2, false, 0, {}, "A004C012"}}, {0xD0A0, {0x4004, 1, true, 0, {}, ""}}};
    if (fx3) {
        v_[0xD21D] = {2, 2, false, 0, {}, ""};
        v_[0xD022] = {4, 1, true, 800, {400, 800, 1600, 3200}, ""};
        v_[0xD21E] = {6, 0, true, 0, {}, ""};
        v_[0xD210] = {2, 1, true, 192, {}, "", 0x9C, 0xE4};
    } else {
        v_[0xE010] = {2, 2, false, 3, {}, ""};
        v_[0xD022] = {4, 0, true, 0, {}, ""};
        v_[0xD21E] = {6, 1, true, 800, {800, 1000, 1250, 1600, 2000}, ""};
        v_[0xD00D] = {1, 1, true, 0, {}, "", -99, 99};
        v_[0xD018] = {2, 1, true, 1, {1, 2}, ""};
        v_[0xD14F] = {4, 1, true, 60, {60, 90, 120, 150, 180, 210}, ""};
        v_[0xD011] = {2, 2, false, 3, {}, ""};
        v_[0xD051] = {2, 1, true, 1, {1, 2}, ""};
        v_[0xD052] = {4, 1, true, 60, {24, 25, 30, 48, 50, 60, 100, 120}, ""};
    }
    oye_.Escucha(puerto_);
    hilo_ = std::thread([this] { Corre(); });
}
SonySimulada::~SonySimulada() { fin_ = true; hilo_.join(); }
void SonySimulada::Pon(int d, double v) { std::lock_guard<std::mutex> l(m_); v_[d].v = v; n_[d] = ++va_; }
double SonySimulada::Vale(int d) { std::lock_guard<std::mutex> l(m_); return v_[d].v; }
namespace {
void Mete(std::string& s, long long v, int n) { for (int i = 0; i < n; ++i) s += (char)(v >> (8 * i) & 255); }
unsigned Saca(const std::string& s, size_t p, int n) { unsigned v = 0; for (int i = 0; i < n && p + i < s.size(); ++i) v |= (unsigned)(unsigned char)s[p + i] << (8 * i); return v; }
}
std::string SonySimulada::Datos(long desde) {  // con 'm_'
    std::string s;
    long cuantos = 0;
    for (const auto& x : v_) {
        const Valor& v = x.second;
        if (desde && n_[x.first] <= desde) continue;
        ++cuantos;
        Mete(s, x.first, 2); Mete(s, v.tipo, 2); Mete(s, v.cambia, 1); Mete(s, v.en, 1);
        if (v.tipo == 0xFFFF) { for (int k = 0; k < 2; ++k) { Mete(s, (long long)v.t.size() + 1, 1); for (char c : v.t) Mete(s, c, 2); Mete(s, 0, 2); } Mete(s, 0, 1); continue; }
        if (v.tipo & 0x4000) { Mete(s, 0, 4); Mete(s, 2, 4); Mete(s, 7, 2); Mete(s, 9, 2); Mete(s, 0, 1); continue; }
        const int n = v.tipo <= 2 ? 1 : v.tipo <= 4 ? 2 : v.tipo <= 6 ? 4 : 8;
        Mete(s, 0, n); Mete(s, (long long)v.v, n);
        Mete(s, v.max > v.min ? 1 : 2, 1);
        if (v.max > v.min) { Mete(s, (long long)v.min, n); Mete(s, (long long)v.max, n); Mete(s, 1, n); }
        else for (int k = 0; k < 2; ++k) { Mete(s, (long long)v.op.size(), 2); for (double o : v.op) Mete(s, (long long)o, n); }
    }
    std::string r;
    Mete(r, cuantos, 8);
    return r + s;
}
void SonySimulada::Una() {
    Tcp c[2];
    if (!oye_.Acepta(c[0], 50)) return;
    std::string b[2], lleva;
    auto manda = [&](int k, int tipo, const std::string& d) { std::string s; Mete(s, 8 + (long long)d.size(), 4); Mete(s, tipo, 4); s += d; c[k].Envia(s.data(), s.size()); };
    auto saca = [&](int k, int& tipo, std::string& d) { char x[8192]; const int n = c[k].Recibe(x, sizeof(x), 10); if (n > 0) b[k].append(x, (size_t)n); if (n < 0) return -1; const size_t z = Saca(b[k], 0, 4); if (b[k].size() < 8 || b[k].size() < z) return 0; tipo = (int)Saca(b[k], 4, 4); d = b[k].substr(8, z - 8); b[k].erase(0, z); return 1; };
    long visto = 0;
    int fases = 0;
    unsigned op = 0, orden = 0, p1 = 0;
    bool sesion = false, prioridad = false;
    while (!fin_) {
        int t = 0;
        std::string d;
        for (int k = 0; k < 2; ++k) {
            if (!c[k].Abierta()) continue;
            const int r = saca(k, t, d);
            if (r < 0) { dentro = false; return; }
            if (r) break;
            t = 0;
        }
        { Tcp otro; if (c[1].Abierta() && oye_.Acepta(otro, 0)) otro.Cierra(); }  // uno a la vez: al segundo se le cuelga
        if (t == 1) {
            while (pregunta && !fin_) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            std::string s;
            Mete(s, 77, 4); s += std::string(16, 'x'); Mete(s, 0, 2); Mete(s, 0x10000, 4);
            manda(0, 2, s);
            for (int i = 0; i < 100 && !fin_ && !c[1].Abierta(); ++i) oye_.Acepta(c[1], 50);
        }
        if (t == 3) manda(1, 4, "");
        if (t == 13) manda(0, 14, "");
        bool toca = false;
        if (t == 6) { op = Saca(d, 4, 2); orden = Saca(d, 6, 4); p1 = Saca(d, 10, 4); lleva.clear(); toca = Saca(d, 0, 4) == 1; }
        if (t == 12) { lleva = d.substr(4); toca = true; }
        if (toca) {
            unsigned r = 0x2001;
            std::string trae;
            if (op == 0x1002) { if (sesion) r = 0x201E; sesion = true; }
            if (op == 0x1003) sesion = false;
            if (op == 0x9201) { ++fases; Mete(trae, 0, 8); }
            if (op == 0x9202 && fases == 2) { Mete(trae, 300, 2); Mete(trae, 1, 4); Mete(trae, 0xD00E, 2); Mete(trae, fx3_ ? 1 : 2, 4); Mete(trae, 0xD2C8, 2); if (!fx3_) Mete(trae, 0xF001, 2); }
            if (op == 0x1001) { Mete(trae, 100, 2); Mete(trae, 17, 4); Mete(trae, 100, 2); Mete(trae, 0, 1); Mete(trae, 0, 2); for (int i = 0; i < 5; ++i) { Mete(trae, i, 4); for (int k = 0; k < i; ++k) Mete(trae, 0x1001, 2); }
                for (const std::string& x : {std::string("Sony Corporation"), std::string(fx3_ ? "ILME-FX3" : "ILME-FX6V"), std::string("6.00")}) { Mete(trae, (long long)x.size() + 1, 1); for (char q : x) Mete(trae, q, 2); Mete(trae, 0, 2); } }
            if (op == 0x9209) { if (fases < 3) r = 0x2002; std::lock_guard<std::mutex> l(m_); trae = Datos(p1 ? visto : 0); visto = va_; dentro = true; }
            if (op == 0x9205) {
                bool bien = false;
                { std::lock_guard<std::mutex> l(m_); const auto i = v_.find((int)p1); if (p1 == 0xD25A) prioridad = bien = true; else if (i != v_.end() && prioridad && i->second.cambia && i->second.en == 1) { const unsigned x = Saca(lleva, 0, 4); i->second.v = i->second.tipo == 1 ? (double)(int8_t)x : x; n_[i->first] = ++va_; bien = true; } }
                if (!bien) r = 0x2009;
            }
            if (op == 0x9207) { ++pulsadas; if (p1 == 0xD2C8) Rec(Saca(lleva, 0, 2) == 2); }
            if (!trae.empty()) {
                std::string s;
                Mete(s, orden, 4);
                std::string a = s;
                Mete(a, (long long)trae.size(), 8);
                manda(0, 9, a);
                for (size_t q = 0; q < trae.size(); q += 100) manda(0, 10, s + trae.substr(q, 100));  // en trozos, como la de verdad
                manda(0, 12, s);
            }
            std::string s;
            Mete(s, r, 2); Mete(s, orden, 4);
            manda(0, 7, s);
            if (op == 0x1003) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); dentro = false; return; }
        }
        bool nuevo;
        { std::lock_guard<std::mutex> l(m_); nuevo = dentro && va_ > avisado_; avisado_ = va_; }
        if (nuevo) { std::string s; Mete(s, 0xC203, 2); Mete(s, 0, 4); Mete(s, 0, 4); manda(1, 8, s); }
    }
    dentro = false;
}
void SonySimulada::Corre() { while (!fin_) Una(); }

// ------------------------------------------------------------------ router de vídeo
namespace {
const char* kEntra[8] = {"LUT box A", "LUT box B", "Tarjeta 1", "Tarjeta 2", "Camara A", "Camara B", "Grafismo", "Barras"};
const char* kSale[8] = {"Monitor DIT", "Monitor DOP", "Direccion", "Video A", "Video B", "Libre 6", "Libre 7", "Libre 8"};
}
RouterSimulado::RouterSimulado(bool kumo) : kumo_(kumo) { oye_.Escucha(puerto_); hilo_ = std::thread([this] { Corre(); }); }
RouterSimulado::~RouterSimulado() { fin_ = true; hilo_.join(); for (auto& h : otros_) h.join(); }
void RouterSimulado::Pon(int s, int e) { std::lock_guard<std::mutex> l(m_); ruta_[s] = e; va_[s] = ++n_; }
int RouterSimulado::Vale(int s) { std::lock_guard<std::mutex> l(m_); return ruta_[s]; }
void RouterSimulado::Kumo(Tcp* t) {
    std::unique_ptr<Tcp> c(t);
    std::string b;
    char d[4096];
    long visto = 0;
    while (!fin_) {
        const int n = c->Recibe(d, sizeof(d), 50);
        if (n < 0) return;
        b.append(d, (size_t)n);
        const size_t f = b.find("\r\n\r\n");
        if (f == std::string::npos) continue;
        const std::string p = b.substr(0, b.find(" HTTP"));
        b.erase(0, f + 4);
        std::string r = "{}";
        const size_t q = p.find("eParamID_");
        const std::string id = q == std::string::npos ? "" : p.substr(q, p.find('&', q) - q);
        const bool dest = id.find("Destination") != std::string::npos;
        const size_t z = id.find_first_of("0123456789");
        const int i = z == std::string::npos ? 0 : atoi(id.c_str() + z) - 1;
        if (p.find("action=connect") != std::string::npos) r = "{\"configid\":\"0\",\"connectionid\":\"77\"}";
        else if (p.find("action=get") != std::string::npos) {
            std::string v = id.find("NumberOf") != std::string::npos ? "8" : id.find("_Status") != std::string::npos ? std::to_string(Vale(i) + 1) : id.find("_Line_1") != std::string::npos ? (dest ? kSale : kEntra)[i] : id.find("_Locked") != std::string::npos ? "2" : "";
            r = "{\"paramid\":\"1\",\"name\":\"" + id + "\",\"value\":\"" + v + "\",\"value_name\":\"\"}";
        } else if (p.find("action=set") != std::string::npos) { ++ordenes; Pon(i, atoi(p.c_str() + p.rfind('=') + 1) - 1); }
        else if (p.find("wait_for_config_events") != std::string::npos) {
            r.clear();
            for (int k = 0; k < 40 && !fin_ && r.empty(); ++k) {
                { std::lock_guard<std::mutex> l(m_); for (int s = 0; s < 8; ++s) if (va_[s] > visto) r += (r.empty() ? "" : ",") + ("{\"param_id\":\"eParamID_XPT_Destination" + std::to_string(s + 1)) + "_Status\",\"param_type\":\"12\",\"int_value\":\"" + std::to_string(ruta_[s] + 1) + "\"}"; visto = n_; }
                if (r.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            r = "[" + r + "]";
        }
        const std::string s = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(r.size()) + "\r\n\r\n" + r;
        if (!c->Envia(s.data(), s.size())) return;
    }
}
void RouterSimulado::Corre() {
    while (!fin_) {
        auto c = std::make_unique<Tcp>();
        if (!oye_.Acepta(*c, 50)) continue;
        if (kumo_) { otros_.emplace_back([this, p = c.release()] { Kumo(p); }); continue; }
        std::string s = "PROTOCOL PREAMBLE:\nVersion: 2.8\n\nVIDEOHUB DEVICE:\nDevice present: true\nModel name: Smart Videohub 8x8\nVideo inputs: 8\nVideo outputs: 8\n\nINPUT LABELS:\n", b;
        for (int i = 0; i < 8; ++i) s += std::to_string(i) + " " + kEntra[i] + "\n";
        s += "\nOUTPUT LABELS:\n";
        for (int i = 0; i < 8; ++i) s += std::to_string(i) + " " + kSale[i] + "\n";
        s += "\nVIDEO OUTPUT LOCKS:\n";
        for (int i = 0; i < 8; ++i) s += std::to_string(i) + (i == 7 ? " L\n" : " U\n");
        s += "\nVIDEO OUTPUT ROUTING:\n";
        for (int i = 0; i < 8; ++i) s += std::to_string(i) + " " + std::to_string(Vale(i)) + "\n";
        s += "\nEND PRELUDE:\n\n";
        long visto;
        { std::lock_guard<std::mutex> l(m_); visto = n_; }
        c->Envia(s.data(), s.size());
        char d[4096];
        while (!fin_) {
            const int n = c->Recibe(d, sizeof(d), 50);
            if (n < 0) break;
            b.append(d, (size_t)n);
            for (size_t f; (f = b.find("\n\n")) != std::string::npos; b.erase(0, f + 2)) {
                bool bien = true;
                if (b.compare(0, 21, "VIDEO OUTPUT ROUTING:") == 0) {
                    ++ordenes;
                    for (size_t p = b.find('\n') + 1; p < f;) { const int sa = atoi(b.c_str() + p), en = atoi(b.c_str() + b.find(' ', p)); if (sa == 7) bien = false; else Pon(sa, en); p = b.find('\n', p) + 1; }
                }
                c->Envia(bien ? "ACK\n\n" : "NAK\n\n", 5);
            }
            std::string o;
            { std::lock_guard<std::mutex> l(m_); for (int i = 0; i < 8; ++i) if (va_[i] > visto) o += std::to_string(i) + " " + std::to_string(ruta_[i]) + "\n"; visto = n_; }
            if (!o.empty()) { o = "VIDEO OUTPUT ROUTING:\n" + o + "\n"; c->Envia(o.data(), o.size()); }
        }
    }
}

// ------------------------------------------------------------------ Stream Deck
bool PluginSimulado::Conecta(int puerto) { std::string e; b_.clear(); return c_.Conecta("127.0.0.1", puerto, 2000, e); }
void PluginSimulado::Di(const std::string& m) { const std::string s = m + "\n"; c_.Envia(s.data(), s.size()); }
void PluginSimulado::Escucha() {
    char d[65536];
    for (int n; (n = c_.Recibe(d, sizeof(d), 0)) > 0;) b_.append(d, (size_t)n);
    for (size_t p; (p = b_.find('\n')) != std::string::npos; b_.erase(0, p + 1)) {
        std::vector<std::string> v;
        for (size_t q = 0; q <= p;) { const size_t e = std::min(b_.find('\t', q), p); v.push_back(b_.substr(q, e - q)); q = e + 1; }
        if (v[0] == "lista") { lista.assign(v.begin() + 1, v.end()); ++listas; }
        else if (v[0] == "tecla" && v.size() == 5) { png[v[1]] = v[2]; texto[v[1]] = v[3] + "|" + v[4]; ++imagenes; }
        else if (v[0] == "no" && v.size() == 2) no.push_back(v[1]);
        else ++mal;
    }
}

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
