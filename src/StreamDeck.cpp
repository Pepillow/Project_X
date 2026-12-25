#include "StreamDeck.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Platform.h"
#include "Red.h"
#include "terceros/stb_image_write.h"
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
struct Letra {
    stbtt_fontinfo f;
    bool hay = false;
    explicit Letra(const std::vector<uint8_t>& ttf) { hay = !ttf.empty() && stbtt_InitFont(&f, ttf.data(), stbtt_GetFontOffsetForIndex(ttf.data(), 0)) != 0; }
    static int Uno(const char*& p) {  // UTF-8
        const unsigned char c = (unsigned char)*p++;
        if (c < 0x80) return c;
        int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1, v = c & (0x3F >> n);
        while (n-- && (*p & 0xC0) == 0x80) v = v << 6 | (*p++ & 0x3F);
        return v;
    }
    float Ancho(const std::string& t, float pt) const {
        const float e = stbtt_ScaleForMappingEmToPixels(&f, pt);
        float x = 0;
        for (const char* p = t.c_str(); *p;) { int a, l; stbtt_GetCodepointHMetrics(&f, Uno(p), &a, &l); x += a * e; }
        return x;
    }
    void Pon(std::vector<uint8_t>& im, int px, const std::string& t, float x, float base, float pt, unsigned color) const {
        const float e = stbtt_ScaleForMappingEmToPixels(&f, pt);
        for (const char* p = t.c_str(); *p;) {
            const int c = Uno(p);
            int a, l, w, h, ox, oy;
            stbtt_GetCodepointHMetrics(&f, c, &a, &l);
            const float fx = x - std::floor(x);
            if (unsigned char* m = stbtt_GetCodepointBitmapSubpixel(&f, e, e, fx, 0, c, &w, &h, &ox, &oy)) {
                for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) {
                    const int X = (int)std::floor(x) + ox + i, Y = (int)std::lround(base) + oy + j;
                    if (X < 0 || Y < 0 || X >= px || Y >= px || !m[j * w + i]) continue;
                    uint8_t* q = &im[((size_t)Y * px + X) * 3];
                    for (int k = 0; k < 3; ++k) q[k] = (uint8_t)(q[k] + ((int)(color >> (16 - 8 * k) & 255) - q[k]) * m[j * w + i] / 255);
                }
                stbtt_FreeBitmap(m, nullptr);
            }
            x += a * e;
        }
    }
};
// Un punto dentro del dibujo; x e y, de −1 a 1
bool Dentro(Tecla::Dibujo d, float x, float y) {
    auto barra = [&](float a, float b) { return x >= a && x <= b && std::fabs(y) <= .8f; };
    auto flecha = [&](float a, float b, float al) { const float t = (x - a) / (b - a); return t >= 0 && t <= 1 && std::fabs(y) <= al * (1 - t); };  // de 'a' (ancha) a 'b' (punta)
    switch (d) {
        case Tecla::Rec: return x * x + y * y <= .81f;
        case Tecla::Reproducir: return flecha(-.6f, .85f, .9f);
        case Tecla::Pausa: return barra(-.62f, -.2f) || barra(.2f, .62f);
        case Tecla::CuadroAtras: return flecha(.75f, -.35f, .8f) || barra(-.72f, -.48f);
        case Tecla::CuadroAlante: return flecha(-.75f, .35f, .8f) || barra(.48f, .72f);
        case Tecla::MarcaAtras: return flecha(.9f, .0f, .7f) || flecha(.05f, -.85f, .7f);
        case Tecla::MarcaAlante: return flecha(-.9f, .0f, .7f) || flecha(-.05f, .85f, .7f);
        default: return false;
    }
}
}  // namespace

std::vector<uint8_t> StreamDeck::Pinta(const Tecla& t, int px, const std::vector<uint8_t>& ttf) {
    std::vector<uint8_t> im((size_t)px * px * 3);
    for (size_t i = 0; i < im.size(); ++i) im[i] = (uint8_t)(t.fondo >> (16 - 8 * (i % 3)) & 255);
    const float e = px / 72.f;
    const Letra l(ttf);
    std::vector<std::string> v;
    for (size_t p = 0; !t.a.empty() && p <= t.a.size();) { const size_t q = std::min(t.a.find('\n', p), t.a.size()); v.push_back(t.a.substr(p, q - p)); p = q + 1; }
    float pt = 15 * e, ptB = 11.5f * e;
    if (l.hay) {
        for (const auto& s : v) while (pt > 9 * e && l.Ancho(s, pt) > px - 8 * e) pt -= .5f;
        while (ptB > 8.5f * e && l.Ancho(t.b, ptB) > px - 6 * e) ptB -= .5f;
    }
    const float alto = pt * 1.16f, altoB = t.b.empty() ? 0 : ptB * 1.35f, dib = t.dibujo ? 25 * e : 0, todo = dib + alto * v.size() + altoB;
    float y = (px - todo) / 2;
    if (t.dibujo) {
        const float r = 11 * e, cx = px / 2.f, cy = y + 11 * e;
        for (int j = (int)(cy - r) - 1; j <= (int)(cy + r) + 1; ++j) for (int i = (int)(cx - r) - 1; i <= (int)(cx + r) + 1; ++i) {
            int n = 0;
            for (int s = 0; s < 16; ++s) n += Dentro(t.dibujo, (i + (s % 4 + .5f) / 4 - cx) / r, (j + (s / 4 + .5f) / 4 - cy) / r);
            if (!n || i < 0 || j < 0 || i >= px || j >= px) continue;
            uint8_t* q = &im[((size_t)j * px + i) * 3];
            for (int k = 0; k < 3; ++k) q[k] = (uint8_t)(q[k] + ((int)(t.color >> (16 - 8 * k) & 255) - q[k]) * n / 16);
        }
        y += dib;
    }
    if (!l.hay) return im;
    for (const auto& s : v) { l.Pon(im, px, s, (px - l.Ancho(s, pt)) / 2, y + pt * .93f, pt, t.color); y += alto; }
    if (!t.b.empty()) l.Pon(im, px, t.b, std::max(2.f, (px - l.Ancho(t.b, ptB)) / 2), y + ptB * 1.05f, ptB, t.color == 0xffffff || t.fondo != 0x2a2d30 ? t.color : 0xa7adb3);
    return im;
}


namespace {
std::string Base64(const std::vector<uint8_t>& d) {
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r;
    r.reserve(d.size() * 4 / 3 + 4);
    for (size_t i = 0; i < d.size(); i += 3) {
        const unsigned v = d[i] << 16 | (i + 1 < d.size() ? d[i + 1] << 8 : 0) | (i + 2 < d.size() ? d[i + 2] : 0);
        r += k[v >> 18];
        r += k[v >> 12 & 63];
        r += i + 1 < d.size() ? k[v >> 6 & 63] : '=';
        r += i + 2 < d.size() ? k[v & 63] : '=';
    }
    return r;
}
std::string Una(std::string s) { for (char& c : s) if (c == '\t' || c == '\n' || c == '\x1f') c = ' '; return s; }
}  // namespace

StreamDeck::StreamDeck(const std::string& fuente, int puerto) : puerto_(puerto) {
    if (FILE* f = plat::OpenFile(fuente, "rb")) {
        uint8_t b[16384];
        for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;) ttf_.insert(ttf_.end(), b, b + n);
        fclose(f);
    }
    hilo_ = std::thread([this] { Hilo(); });
}
StreamDeck::~StreamDeck() {
    fin_ = true;
    hilo_.join();
}
void StreamDeck::Lista(const std::vector<Opcion>& v) {
    std::string s = "lista";
    for (const auto& o : v) s += "\t" + Una(o.tipo) + "\x1f" + Una(o.titulo) + "\x1f" + Una(o.id) + "\x1f" + Una(o.nombre);
    std::lock_guard<std::mutex> l(mu_);
    lista_ = s;
}
void StreamDeck::Pon(const std::map<std::string, Tecla>& t) { std::lock_guard<std::mutex> l(mu_); teclas_ = t; }
void StreamDeck::No(const std::string& id) { std::lock_guard<std::mutex> l(mu_); no_.push_back(id); }
std::vector<std::string> StreamDeck::Pide() const { std::lock_guard<std::mutex> l(mu_); return pide_; }
std::vector<StreamDeck::Suceso> StreamDeck::Toma() { std::lock_guard<std::mutex> l(mu_); std::vector<Suceso> v; v.swap(cola_); return v; }
int StreamDeck::Version() const { std::lock_guard<std::mutex> l(mu_); return version_; }
std::string StreamDeck::Nota() const { std::lock_guard<std::mutex> l(mu_); return nota_; }
int StreamDeck::Puerto() const { std::lock_guard<std::mutex> l(mu_); return puerto_; }

void StreamDeck::Mensaje(const std::string& m) {
    std::vector<std::string> v;
    for (size_t p = 0; p <= m.size();) { const size_t e = std::min(m.find('\t', p), m.size()); v.push_back(m.substr(p, e - p)); p = e + 1; }
    std::lock_guard<std::mutex> l(mu_);
    if (v[0] == "hola") version_ = v.size() > 1 ? std::max(1, atoi(v[1].c_str())) : 1;
    else if (v[0] == "ver") { v.erase(v.begin()); v.erase(std::remove(v.begin(), v.end(), ""), v.end()); pide_ = v; }
    else if (v.size() > 1 && cola_.size() < 500) {
        if (v[0] == "pulsa") cola_.push_back({v[1], Suceso::Pulsa, 0});
        else if (v[0] == "suelta") cola_.push_back({v[1], Suceso::Suelta, 0});
        else if (v[0] == "gira" && v.size() > 2) cola_.push_back({v[1], Suceso::Gira, std::clamp(atoi(v[2].c_str()), -50, 50)});
    }
}

void StreamDeck::Hilo() {
    Tcp oye, el;
    while (!fin_) {
        if (!oye.Abierta()) {
            int p = Puerto();
            const bool bien = oye.Escucha(p);
            {
                std::lock_guard<std::mutex> l(mu_);
                nota_ = bien ? "" : "El puerto " + std::to_string(puerto_) + " lo está usando otro programa";
                if (bien) puerto_ = p;
            }
            if (!bien) { for (int i = 0; i < 20 && !fin_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100)); continue; }
        }
        if (!oye.Acepta(el, 200)) continue;
        std::string b, lista;                    // lo que va llegando, y la última lista enviada
        std::map<std::string, Tecla> visto;
        while (!fin_ && el.Abierta()) {
            char d[4096];
            const int n = el.Recibe(d, sizeof(d), 15);
            if (n < 0) break;
            b.append(d, (size_t)n);
            if (b.size() > 1 << 20) break;       // no es el plugin
            for (size_t p; (p = b.find('\n')) != std::string::npos;) { Mensaje(b.substr(0, p)); b.erase(0, p + 1); }
            std::map<std::string, Tecla> t;
            std::vector<std::string> no;
            std::string li;
            { std::lock_guard<std::mutex> l(mu_); t = teclas_; no.swap(no_); li = lista_; }
            std::string s;
            if (li != lista) { lista = li; s += li + "\n"; }
            for (const auto& x : t) {
                const auto i = visto.find(x.first);
                if (i != visto.end() && i->second == x.second) continue;
                const std::vector<uint8_t> im = Pinta(x.second, kLado, ttf_);
                std::vector<uint8_t> png;
                stbi_write_png_to_func([](void* c, void* q, int z) { auto* v = (std::vector<uint8_t>*)c; v->insert(v->end(), (uint8_t*)q, (uint8_t*)q + z); }, &png, kLado, kLado, 3, im.data(), kLado * 3);
                s += "tecla\t" + Una(x.first) + "\t" + Base64(png) + "\t" + Una(x.second.a) + "\t" + Una(x.second.b) + "\n";
            }
            visto = t;                           // lo que deja de verse se vuelve a mandar cuando vuelva
            for (const auto& x : no) s += "no\t" + Una(x) + "\n";
            if (!s.empty() && !el.Envia(s.data(), s.size())) break;
        }
        el.Cierra();
        std::lock_guard<std::mutex> l(mu_);
        if (!cola_.empty()) cola_.push_back({"", Suceso::Suelta, 0});
        pide_.clear();
        version_ = 0;
    }
}
