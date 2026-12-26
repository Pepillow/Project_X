#include "Grabadora.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <ctime>
#include <thread>

#include "Carpeta.h"
#include "Escritor.h"

namespace {
constexpr size_t kGuarda = 12;                       // cuadros que se tienen siempre, y los últimos que no se escriben hasta saber si sobran
constexpr size_t kMaxGuarda = (size_t)700 << 20;     // para empezar antes, si el REC llega por red
constexpr size_t kMaxCola = (size_t)2 << 30;         // 2 GB: si el disco no da abasto, se pierden cuadros antes que quedarse sin memoria
struct Cuadro {
    std::vector<uint8_t> d;
    int w = 0, h = 0, fila = 0, fmt = 1, rec = -1;
    double fps = 25;
    int64_t n = 0;                                   // el número que le pone la tarjeta
    std::chrono::steady_clock::time_point t;
    std::string tc;
};
using Pc = std::shared_ptr<Cuadro>;
}  // namespace

struct Grabacion {
    std::mutex m;
    std::condition_variable cv;
    std::deque<Pc> cola;
    size_t bytes = 0;
    bool cierra = false, trigger = false;
    int perfil = 2, cont = 0;
    int64_t n0 = -1, nUlt = 0;                       // el primero y el último que han entrado
    double fps = 25;
    std::chrono::steady_clock::time_point t0;
    SignalData va;
    Grabadora::Estado e;
    std::thread hilo;
    ~Grabacion() {
        { std::lock_guard<std::mutex> l(m); cierra = true; }
        cv.notify_one();
        if (hilo.joinable()) hilo.join();
    }
    void Mete(const Pc& c) {
        std::lock_guard<std::mutex> l(m);
        if (cierra) return;
        if (bytes + c->d.size() > kMaxCola) return;  // queda el hueco: el siguiente lleva su número
        cola.push_back(c);
        bytes += c->d.size();
        if (n0 < 0) { n0 = c->n; t0 = c->t; fps = c->fps; }
        nUlt = std::max(nUlt, c->n);
        e.dura = std::max<int64_t>(1, nUlt - n0 + 1) / fps;
        cv.notify_one();
    }
    void Cuenta(const AncReader* a, int rec) {  // lo de hace medio segundo: al arrancar y al parar, el nombre del clip puede ser el de otro
        if (!a || rec == 0 || cont++ % 12) return;
        const SignalData d = a->Data();
        std::lock_guard<std::mutex> l(m);
        e.datos = va.clip.empty() && va.d.empty() ? d : va;
        va = d;
    }
    void Para() {
        {
            std::lock_guard<std::mutex> l(m);
            if (trigger) while (cola.size() > 1 && cola.back()->rec == 0) { bytes -= cola.back()->d.size(); cola.pop_back(); }  // los de después del REC
            if (!cola.empty()) { nUlt = cola.back()->n; e.dura = std::max<int64_t>(1, nUlt - n0 + 1) / fps; }
            cierra = e.parada = true;
        }
        cv.notify_one();
    }
    void Corre();
};
Grabadora::Estado Ver(const Grabacion& g) {
    std::lock_guard<std::mutex> l(const_cast<Grabacion&>(g).m);
    Grabadora::Estado e = g.e;
    if (g.n0 >= 0) e.hace = std::chrono::duration<double>(std::chrono::steady_clock::now() - g.t0).count();
    return e;
}
void Espera(Grabacion& g) { if (g.hilo.joinable()) g.hilo.join(); }

void Grabacion::Corre() {
    std::unique_ptr<IEscritor> es;
    Pc pri;
    int64_t van = 0, desfase = 0, ult = 0;
    std::string err;
    std::vector<uint8_t> negro;
    for (;;) {
        Pc c;
        {
            std::unique_lock<std::mutex> l(m);
            cv.wait(l, [this] { return cierra || cola.size() > kGuarda; });  // los últimos esperan: puede que haya que tirarlos
            if (cola.empty()) break;
            c = cola.front();
            cola.pop_front();
            bytes -= c->d.size();
        }
        if (!err.empty()) continue;
        if (!pri) {
            pri = c;
            desfase = c->n;
            es = CreaEscritor();
            if (!es) err = "faltan las librerías de FFmpeg junto al programa";
            else es->Abre(e.ruta, c->w, c->h, c->fps, c->fmt >= 2, perfil, c->tc.find_first_of("0123456789") == std::string::npos ? "" : c->tc, err);
            std::lock_guard<std::mutex> l(m);
            e.fps = c->fps;
            e.tc = c->tc;
        } else if (c->w != pri->w || c->h != pri->h || c->fmt != pri->fmt || std::abs(c->fps - pri->fps) > .01) err = "la señal ha cambiado de formato mientras se grababa";
        if (!err.empty()) continue;
        int64_t n = c->n - desfase;
        if (van && (n <= ult || n > ult + (int64_t)(c->fps * 600))) { desfase = c->n - ult - 1; n = ult + 1; }  // la toma se ha vuelto a abrir y cuenta desde cero
        const int64_t faltan = van ? n - ult - 1 : 0;
        if (faltan > 5) {  // se fue la señal: negro, no el último cuadro congelado
            negro.resize(c->d.size());
            if (c->fmt == 1) { const uint32_t v[4] = {512u | 64u << 10 | 512u << 20, 64u | 512u << 10 | 64u << 20, 512u | 64u << 10 | 512u << 20, 64u | 512u << 10 | 64u << 20}; for (size_t i = 0; i + 16 <= negro.size(); i += 16) memcpy(&negro[i], v, 16); }
            else if (c->fmt == 0) for (size_t i = 0; i + 1 < negro.size(); i += 2) { negro[i] = 128; negro[i + 1] = 16; }
            else { const uint32_t p = 64u << 20 | 64u << 10 | 64u, q = c->fmt == 3 ? p << 2 : p; for (size_t i = 0; i + 4 <= negro.size(); i += 4) for (int k = 0; k < 4; ++k) negro[i + k] = (uint8_t)(q >> (24 - 8 * k)); }
            es->Cuadro(negro.data(), c->fila, c->fmt, ult + 1, err);
        }
        if (err.empty() && !es->Cuadro(c->d.data(), c->fila, c->fmt, n, err) && err.empty()) err = "no se ha podido escribir";
        if (!err.empty()) continue;
        ult = n;
        ++van;
        std::lock_guard<std::mutex> l(m);
        e.cuadros = n + 1;
        e.perdidos += faltan;
    }
    if (es) { std::string z; if (!es->Cierra(z) && err.empty()) err = z.empty() ? "no se ha podido cerrar el archivo" : z; }
    if (!van && err.empty()) err = "no ha llegado ningún cuadro";
    std::lock_guard<std::mutex> l(m);
    e.error = err;
    e.fin = true;
}

// El recuadro, en 24 × 12 casillas con su luz y su color medios
static std::vector<uint8_t> Muestra(const CapturedFrame& f, const Ojo& o) {
    constexpr int kX = 24, kY = 12;
    const int x0 = std::clamp((int)(o.x * f.w), 0, f.w - 2), x1 = std::clamp((int)std::ceil((o.x + o.w) * f.w), x0 + 2, f.w), y0 = std::clamp((int)(o.y * f.h), 0, f.h - 1), y1 = std::clamp((int)std::ceil((o.y + o.h) * f.h), y0 + 1, f.h);
    std::vector<uint8_t> r((size_t)kX * kY * 3);
    std::vector<uint16_t> y(f.w + 6), b(f.w + 6), c(f.w + 6);
    for (int j = 0; j < kY; ++j) {
        const uint8_t* s = f.data + (size_t)(y0 + (y1 - y0) * (2 * j + 1) / (2 * kY)) * f.rowBytes;
        const bool medio = f.fmt < 2;  // 4:2:2: el color, a la mitad
        if (f.fmt == 1) PlanosV210(s, f.w, y.data(), b.data(), c.data());
        else if (f.fmt == 0) PlanosUyvy(s, f.w, y.data(), b.data(), c.data());
        else PlanosRgb(s, f.w, f.fmt == 3, y.data(), b.data(), c.data());
        for (int i = 0; i < kX; ++i) {
            const int a = x0 + (x1 - x0) * i / kX, z = std::max(a + 1, x0 + (x1 - x0) * (i + 1) / kX);
            unsigned sy = 0, sb = 0, sc = 0;
            for (int x = a; x < z; ++x) { sy += y[x]; sb += b[medio ? x / 2 : x]; sc += c[medio ? x / 2 : x]; }
            uint8_t* q = &r[(size_t)(j * kX + i) * 3];
            q[0] = (uint8_t)(sy / (z - a) >> 2); q[1] = (uint8_t)(sb / (z - a) >> 2); q[2] = (uint8_t)(sc / (z - a) >> 2);
        }
    }
    return r;
}
double Distancia(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.empty() || a.size() != b.size()) return -1;
    double s = 0;
    for (size_t i = 0; i < a.size(); ++i) s += std::abs(a[i] - b[i]) * (i % 3 ? 2 : 1);
    return s / (a.size() / 3);
}

struct Grabadora::Oido {
    mutable std::mutex m;
    std::deque<Pc> anillo;                           // los últimos cuadros
    std::vector<Pc> monton;                          // para no pedir memoria a cada cuadro
    std::shared_ptr<Grabacion> g;                    // la que está en marcha
    std::deque<std::shared_ptr<Grabacion>> solas;    // las que han arrancado solas y nadie ha recogido
    bool armado = false;
    std::string dir, nombre;
    int perfil = 2, visto = -1, estable = -1;
    double guarda = 0;
    Ojo ojo;
    std::vector<uint8_t> ojoVe;
    int ojoDice = -1;
    std::chrono::steady_clock::time_point tOjo;

    void Mira(const CapturedFrame& f) {  // con 'm'. Si no se parece a ninguna de las dos, vale lo último durante un rato: el REC puede parpadear
        ojoVe = Muestra(f, ojo);
        const double d = Distancia(ojo.espera, ojo.graba), e = Distancia(ojoVe, ojo.espera), g = Distancia(ojoVe, ojo.graba);
        const auto t = std::chrono::steady_clock::now();
        if (d > 3 && std::min(e, g) < .4 * d) { ojoDice = g < e; tOjo = t; }
        else if (t - tOjo > std::chrono::seconds(3)) ojoDice = -1;
    }

    std::shared_ptr<Grabacion> Nueva(const std::string& d, const std::string& nom, int per, bool trigger, double antes = 0) {  // con 'm'
        auto x = std::make_shared<Grabacion>();
        x->perfil = per;
        x->trigger = trigger;
        carpeta::CreaTodas(d);
        char h[32];
        const time_t t = std::time(nullptr);
        strftime(h, sizeof(h), "%Y-%m-%d %H.%M.%S", localtime(&t));
        x->e.ruta = carpeta::Libre(d, nom + " " + h, ".mov");
        size_t i = anillo.empty() ? 0 : anillo.size() - 1;
        if (trigger) while (i > 0 && anillo[i - 1]->rec == 1) --i;  // desde el primero en REC
        if (trigger && i == 0 && anillo.size() >= kGuarda) i = anillo.size() - 1;  // ya estaba grabando cuando se armó: desde ahora
        if (antes > 0) { const auto q = std::chrono::steady_clock::now() - std::chrono::duration<double>(antes); while (i > 0 && anillo[i - 1]->t >= q) --i; }
        for (size_t k = i; k < anillo.size(); ++k) x->Mete(anillo[k]);
        x->hilo = std::thread([p = x.get()] { p->Corre(); });
        return x;
    }
    void Llega(const CapturedFrame& f) {
        Pc c;
        {
            std::lock_guard<std::mutex> l(m);
            for (auto& x : monton) if (x.use_count() == 1) { c = x; break; }
            if (!c) { c = std::make_shared<Cuadro>(); monton.push_back(c); }
        }
        c->w = f.w; c->h = f.h; c->fila = f.rowBytes; c->fmt = f.fmt; c->rec = f.rec; c->fps = f.fps > 1 ? f.fps : 25; c->n = f.index; c->tc = f.timecode ? *f.timecode : "";
        c->t = std::chrono::steady_clock::now();
        c->d.resize((size_t)f.rowBytes * f.h);
        memcpy(c->d.data(), f.data, c->d.size());
        std::lock_guard<std::mutex> l(m);
        int rec = f.rec;
        if (ojo.on) { Mira(f); if (rec < 0) c->rec = rec = ojoDice; }
        if (!anillo.empty() && (anillo.back()->w != c->w || anillo.back()->h != c->h || anillo.back()->fmt != c->fmt || c->n <= anillo.back()->n)) anillo.clear();
        anillo.push_back(c);
        while (anillo.size() > kGuarda && (c->t - anillo.front()->t > std::chrono::duration<double>(guarda) || anillo.size() * c->d.size() > kMaxGuarda)) anillo.pop_front();
        if (g) g->Mete(c);
        if (rec == visto && rec != estable && rec >= 0) {  // dos cuadros seguidos diciendo lo mismo
            const bool entra = rec == 1 && estable == 0;
            estable = rec;
            if (entra && armado && !g) { g = Nueva(dir, nombre, perfil, true); solas.push_back(g); }
            else if (!rec && g && g->trigger) { g->Para(); g.reset(); }
        }
        visto = rec;
        if (g) g->Cuenta(f.anc, rec);
        if (monton.size() > anillo.size() + 2 * kGuarda && !g) monton.erase(std::remove_if(monton.begin(), monton.end(), [](const Pc& x) { return x.use_count() == 1; }), monton.end());
    }
};
Grabadora::Grabadora() : o_(std::make_shared<Oido>()) {}
Grabadora::~Grabadora() { Arma(false); Para(false); }
void Grabadora::Escucha(ICapture* c) {
    { std::lock_guard<std::mutex> l(o_->m); o_->anillo.clear(); }
    c->SetTap([o = o_](const CapturedFrame& f) { o->Llega(f); });
}
void Grabadora::Arma(bool si, const std::string& dir, const std::string& nombre, int perfil) {
    std::lock_guard<std::mutex> l(o_->m);
    o_->armado = si;
    o_->dir = dir;
    o_->nombre = nombre;
    o_->perfil = perfil;
}
bool Grabadora::HayPendiente() const { std::lock_guard<std::mutex> l(o_->m); return !o_->solas.empty(); }
void Grabadora::Guarda(double seg) { std::lock_guard<std::mutex> l(o_->m); o_->guarda = seg; }
void Grabadora::Mira(const Ojo& o) { std::lock_guard<std::mutex> l(o_->m); if (!(o_->ojo == o)) { o_->ojo = o; o_->ojoDice = -1; } }
bool Grabadora::Foto(const Caja& c, ImagenBgr& im) const {
    Pc q;
    { std::lock_guard<std::mutex> l(o_->m); if (!o_->anillo.empty()) q = o_->anillo.back(); }  // se queda cogido: nadie lo reutiliza mientras se copia
    if (!q || q->w < 16 || q->h < 16) return false;
    const int x0 = std::clamp((int)(c.x * q->w), 0, q->w - 2), y0 = std::clamp((int)(c.y * q->h), 0, q->h - 2);
    im.w = std::clamp((int)std::ceil(c.w * q->w), 2, q->w - x0);
    im.h = std::clamp((int)std::ceil(c.h * q->h), 2, q->h - y0);
    im.d.resize((size_t)im.w * im.h * 3);
    std::vector<uint16_t> y(q->w + 6), b(q->w + 6), r(q->w + 6);
    const bool medio = q->fmt < 2;
    for (int j = 0; j < im.h; ++j) {
        const uint8_t* s = q->d.data() + (size_t)(y0 + j) * q->fila;
        if (q->fmt == 1) PlanosV210(s, q->w, y.data(), b.data(), r.data());
        else if (q->fmt == 0) PlanosUyvy(s, q->w, y.data(), b.data(), r.data());
        else PlanosRgb(s, q->w, q->fmt == 3, y.data(), b.data(), r.data());
        uint8_t* d = &im.d[(size_t)j * im.w * 3];
        for (int i = 0; i < im.w; ++i, d += 3) {
            const int x = x0 + i, k = medio ? x / 2 : x;
            const float l = (y[x] - 64) / 876.f * 255, cb = (b[k] - 512) / 896.f * 255, cr = (r[k] - 512) / 896.f * 255;
            d[0] = (uint8_t)std::clamp(l + 1.8556f * cb, 0.f, 255.f); d[1] = (uint8_t)std::clamp(l - .1873f * cb - .4681f * cr, 0.f, 255.f); d[2] = (uint8_t)std::clamp(l + 1.5748f * cr, 0.f, 255.f);
        }
    }
    return true;
}
std::vector<uint8_t> Grabadora::OjoAhora() const { std::lock_guard<std::mutex> l(o_->m); return o_->ojoVe; }
int Grabadora::OjoDice() const { std::lock_guard<std::mutex> l(o_->m); return o_->ojo.on ? o_->ojoDice : -1; }
std::shared_ptr<Grabacion> Grabadora::Empieza(const std::string& dir, const std::string& nombre, int perfil, bool trigger, double antes) {
    std::lock_guard<std::mutex> l(o_->m);
    if (!o_->solas.empty()) { auto g = o_->solas.front(); o_->solas.pop_front(); return g; }
    if (!o_->g) o_->g = o_->Nueva(dir, nombre, perfil, trigger, antes);
    return o_->g;
}
void Grabadora::ParaConLaCamara() { std::lock_guard<std::mutex> l(o_->m); if (o_->g) { std::lock_guard<std::mutex> k(o_->g->m); o_->g->trigger = true; } }
void Grabadora::Para(bool trigger) {
    std::shared_ptr<Grabacion> g;
    {
        std::lock_guard<std::mutex> l(o_->m);
        g = o_->g;
        o_->g.reset();
    }
    if (!g) return;
    { std::lock_guard<std::mutex> l(g->m); g->trigger = trigger; }
    g->Para();
}
