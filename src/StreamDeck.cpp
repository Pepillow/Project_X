#include "StreamDeck.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Platform.h"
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
constexpr int kElgato = 0x0FD9;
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
void P16(std::vector<uint8_t>& v, size_t p, int n) { v[p] = (uint8_t)(n & 255); v[p + 1] = (uint8_t)(n >> 8 & 255); }
}  // namespace

const std::vector<StreamDeck::Modelo>& StreamDeck::Modelos() {
    static const std::vector<Modelo> m = {
        {0x0080, "Stream Deck MK.2", 5, 3, 72, Modelo::Actual}, {0x006D, "Stream Deck", 5, 3, 72, Modelo::Actual}, {0x00A5, "Stream Deck MK.2", 5, 3, 72, Modelo::Actual}, {0x00B9, "Stream Deck, módulo de 15", 5, 3, 72, Modelo::Actual},
        {0x006C, "Stream Deck XL", 8, 4, 96, Modelo::Actual}, {0x008F, "Stream Deck XL", 8, 4, 96, Modelo::Actual}, {0x00BA, "Stream Deck, módulo de 32", 8, 4, 96, Modelo::Actual},
        {0x0084, "Stream Deck +", 4, 2, 120, Modelo::Derecho}, {0x009A, "Stream Deck Neo", 4, 2, 96, Modelo::Actual},
        {0x0060, "Stream Deck", 5, 3, 72, Modelo::Primero}, {0x0063, "Stream Deck Mini", 3, 2, 80, Modelo::Mini}, {0x0090, "Stream Deck Mini", 3, 2, 80, Modelo::Mini}, {0x00B3, "Stream Deck Mini", 3, 2, 80, Modelo::Mini}, {0x00B8, "Stream Deck, módulo de 6", 3, 2, 80, Modelo::Mini}};
    return m;
}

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

bool StreamDeck::Manda(IHid& h, const Modelo& m, int tecla, const Tecla& t) {
    const int n = m.px;
    const std::vector<uint8_t> im = Pinta(t, n, ttf_);
    std::vector<uint8_t> d;
    if (m.como == Modelo::Actual || m.como == Modelo::Derecho) {
        std::vector<uint8_t> g = im;
        if (m.como == Modelo::Actual) for (size_t i = 0, c = (size_t)n * n; i < c; ++i) std::memcpy(&g[i * 3], &im[(c - 1 - i) * 3], 3);  // la pantalla está puesta del revés
        stbi_write_jpg_to_func([](void* c, void* p, int z) { auto* v = (std::vector<uint8_t>*)c; v->insert(v->end(), (uint8_t*)p, (uint8_t*)p + z); }, &d, n, n, 3, g.data(), 95);
        for (size_t p = 0, parte = 0; p < d.size(); ++parte) {
            const size_t z = std::min<size_t>(1024 - 8, d.size() - p);
            std::vector<uint8_t> r(1024, 0);
            r[0] = 0x02;
            r[1] = 0x07;
            r[2] = (uint8_t)tecla;
            r[3] = p + z == d.size();
            P16(r, 4, (int)z);
            P16(r, 6, (int)parte);
            std::memcpy(&r[8], &d[p], z);
            if (!h.Escribe(r.data(), r.size())) return false;
            p += z;
        }
        return true;
    }
    // los antiguos: BMP de 24 bits, de abajo arriba
    d.assign(54 + (size_t)n * n * 3, 0);
    d[0] = 'B';
    d[1] = 'M';
    for (int k = 0; k < 4; ++k) { d[2 + k] = (uint8_t)(d.size() >> (8 * k)); d[34 + k] = (uint8_t)((d.size() - 54) >> (8 * k)); }
    d[10] = 54;
    d[14] = 40;
    d[18] = d[22] = (uint8_t)n;
    d[26] = 1;
    d[28] = 24;
    P16(d, 38, 3780);
    P16(d, 42, 3780);
    const bool mini = m.como == Modelo::Mini;
    for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
        const uint8_t* q = mini ? &im[((size_t)x * n + y) * 3] : &im[((size_t)(n - 1 - y) * n + (n - 1 - x)) * 3];  // el Mini, tumbada; el primero, del revés
        uint8_t* o = &d[54 + ((size_t)(n - 1 - y) * n + x) * 3];
        o[0] = q[2]; o[1] = q[1]; o[2] = q[0];
    }
    if (!mini) tecla = tecla - tecla % m.cols + (m.cols - 1 - tecla % m.cols);  // cuenta las teclas de derecha a izquierda
    const size_t largo = mini ? 1024 : 8191, cabe = mini ? 1024 - 16 : (d.size() + 1) / 2;
    for (size_t p = 0, parte = 0; p < d.size(); ++parte) {
        const size_t z = std::min(cabe, d.size() - p);
        std::vector<uint8_t> r(largo, 0);
        r[0] = 0x02;
        r[1] = 0x01;
        r[2] = (uint8_t)(mini ? parte : parte + 1);
        r[4] = p + z == d.size();
        r[5] = (uint8_t)(tecla + 1);
        std::memcpy(&r[16], &d[p], z);
        if (!h.Escribe(r.data(), r.size())) return false;
        p += z;
    }
    return true;
}

StreamDeck::StreamDeck(const std::string& fuente, Usb usb) : usb_(std::move(usb)) {
    if (!usb_.lista) usb_ = {[] { return hid::Lista(kElgato); }, hid::Abre, hid::ElgatoAbierto};
    if (FILE* f = plat::OpenFile(fuente, "rb")) {
        uint8_t b[65536];
        for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;) ttf_.insert(ttf_.end(), b, b + n);
        fclose(f);
    }
    hilo_ = std::thread([this] { Hilo(); });
}
StreamDeck::~StreamDeck() {
    { std::lock_guard<std::mutex> l(mu_); fin_ = true; }
    cv_.notify_all();
    hilo_.join();
}
void StreamDeck::Pon(const std::vector<Tecla>& t, int brillo) { std::lock_guard<std::mutex> l(mu_); teclas_ = t; brillo_ = brillo; }
std::vector<StreamDeck::Pulsa> StreamDeck::Toma() { std::lock_guard<std::mutex> l(mu_); std::vector<Pulsa> v; v.swap(cola_); return v; }
StreamDeck::Modelo StreamDeck::Cual() const { std::lock_guard<std::mutex> l(mu_); return cual_; }
std::string StreamDeck::Nota() const { std::lock_guard<std::mutex> l(mu_); return nota_; }

void StreamDeck::Hilo() {
    std::unique_ptr<IHid> h;
    Modelo m = {0, "", 0, 0, 0, Modelo::Actual};
    std::vector<Tecla> van;
    std::vector<bool> puesta, abajo;
    int luz = -1;
    auto mirado = std::chrono::steady_clock::now();
    const std::string ocupado = "El programa Stream Deck de Elgato está abierto. Ciérralo para usarlo aquí";
    auto antiguo = [&] { return m.como == Modelo::Primero || m.como == Modelo::Mini; };
    auto logo = [&] { uint8_t c[32] = {(uint8_t)(antiguo() ? 0x0B : 0x03), (uint8_t)(antiguo() ? 0x63 : 0x02)}; h->Caracteristica(c, antiguo() ? 17 : 32); };
    auto estado = [&](const std::string& nota) { std::lock_guard<std::mutex> l(mu_); cual_ = m; nota_ = nota; };
    for (;;) {
        std::vector<Tecla> t;
        int brillo;
        {
            std::unique_lock<std::mutex> l(mu_);
            if (fin_) break;
            t = teclas_;
            brillo = brillo_;
        }
        if (!h) {
            std::string nota;
            const HidInfo* q = nullptr;
            const auto v = usb_.lista();
            for (const auto& x : v) { for (const auto& k : Modelos()) if (k.pid == x.pid) { m = k; q = &x; break; } if (q) break; }
            if (q && usb_.elgato && usb_.elgato()) { nota = ocupado; q = nullptr; }
            if (q) { std::string err; h = usb_.abre(q->ruta, err); if (!h) nota = std::string(m.nombre) + ": " + err; }
            else if (nota.empty() && !v.empty()) nota = "Hay un Stream Deck que Project X no conoce";
            if (!h) {
                m = {0, "", 0, 0, 0, Modelo::Actual};
                estado(nota);
                std::unique_lock<std::mutex> l(mu_);
                cv_.wait_for(l, std::chrono::seconds(2), [this] { return fin_; });
                continue;
            }
            const size_t n = (size_t)m.cols * m.filas;
            van.assign(n, Tecla());
            puesta.assign(n, false);
            abajo.assign(n, false);
            luz = -1;
            logo();
            estado("");
        }
        if (usb_.elgato && std::chrono::steady_clock::now() - mirado > std::chrono::seconds(2)) {  // si se abre después, se le deja a él
            mirado = std::chrono::steady_clock::now();
            if (usb_.elgato()) { h.reset(); m = {0, "", 0, 0, 0, Modelo::Actual}; estado(ocupado); continue; }
        }
        bool bien = true;
        if (luz != brillo) {
            uint8_t c[32] = {0x03, 0x08, (uint8_t)brillo};
            if (antiguo()) { const uint8_t a[] = {0x05, 0x55, 0xAA, 0xD1, 0x01, (uint8_t)brillo}; std::memcpy(c, a, sizeof(a)); }
            bien = h->Caracteristica(c, antiguo() ? 17 : 32);
            luz = brillo;
        }
        auto lee = [&](int ms) {
            uint8_t b[1024];
            const int n = h->Lee(b, sizeof(b), ms);
            if (n < 0) return false;
            const int de = antiguo() ? 1 : 4;
            if (n <= de || b[0] != 0x01 || (!antiguo() && b[1] != 0x00)) return true;  // otra cosa: la pantalla táctil o los mandos del +
            for (int i = 0; i < (int)abajo.size() && de + i < n; ++i) {
                const int k = m.como == Modelo::Primero ? i - i % m.cols + (m.cols - 1 - i % m.cols) : i;
                const bool s = b[de + i] != 0;
                if (s == abajo[k]) continue;
                abajo[k] = s;
                std::lock_guard<std::mutex> l(mu_);
                cola_.push_back({k, s});
            }
            return true;
        };
        for (size_t i = 0; bien && i < van.size(); ++i) {
            const Tecla k = i < t.size() ? t[i] : Tecla{"", "", 0x000000};
            if (puesta[i] && k == van[i]) continue;
            bien = Manda(*h, m, (int)i, k) && lee(0);  // entre imagen e imagen se siguen oyendo las teclas
            van[i] = k;
            puesta[i] = true;
        }
        if (bien) bien = lee(10);
        if (!bien) {  // desenchufado
            h.reset();
            m = {0, "", 0, 0, 0, Modelo::Actual};
            for (size_t i = 0; i < abajo.size(); ++i) if (abajo[i]) { std::lock_guard<std::mutex> l(mu_); cola_.push_back({(int)i, false}); }
            estado("");
        }
    }
    if (h) logo();
}
