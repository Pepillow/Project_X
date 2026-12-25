#include "Curvas.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mutex>

bool CurvaDaVuelta(const std::string& id) { return id == "hh" || id == "hs" || id == "hl"; }
bool CurvaRgb(const std::string& id) { return id.size() == 1; }
double CurvaCero(const std::string& id, double x) { return CurvaRgb(id) ? x : 0; }

std::vector<double> CurvaDePartida(const std::string& id) {
    std::vector<double> r;
    const int n = CurvaDaVuelta(id) ? 6 : 5;
    for (int i = 0; i < n; ++i) { const double x = CurvaDaVuelta(id) ? i / 6.0 : i / 4.0; r.push_back(x); r.push_back(CurvaCero(id, x)); }
    return r;
}
bool CurvaNeutra(const std::string& id, const std::vector<double>& p) {
    for (size_t i = 0; i + 1 < p.size(); i += 2) if (std::fabs(p[i + 1] - CurvaCero(id, p[i])) > 1e-9) return false;
    return true;
}

// Cúbica monótona: suave y sin pasarse, así que lo que está plano entre dos puntos sigue plano
double CurvaValor(const std::string& id, const std::vector<double>& p, double x) {
    const int n = (int)p.size() / 2;
    if (!n) return CurvaCero(id, x);
    const bool vuelta = CurvaDaVuelta(id);
    if (n == 1) return CurvaRgb(id) ? std::clamp(x + p[1] - p[0], 0.0, 1.0) : p[1];
    auto X = [&](int i) { return vuelta ? p[((i % n + n) % n) * 2] + std::floor((double)i / n) : p[i * 2]; };
    auto Y = [&](int i) { return p[(vuelta ? (i % n + n) % n : i) * 2 + 1]; };
    if (vuelta) x -= std::floor(x);
    else {
        if (x <= X(0)) return Y(0);
        if (x >= X(n - 1)) return Y(n - 1);
    }
    int i = vuelta ? -1 : 0;
    while (i + 1 < n && X(i + 1) <= x) ++i;
    auto cuerda = [&](int k) { return (Y(k + 1) - Y(k)) / std::max(1e-6, X(k + 1) - X(k)); };
    auto pend = [&](int k) {
        if (!vuelta && k == 0) return cuerda(0);
        if (!vuelta && k == n - 1) return cuerda(n - 2);
        const double a = cuerda(k - 1), b = cuerda(k), ha = X(k) - X(k - 1), hb = X(k + 1) - X(k);
        if (a * b <= 0) return 0.0;
        return 3 * (ha + hb) / ((2 * hb + ha) / a + (hb + 2 * ha) / b);
    };
    const double h = std::max(1e-6, X(i + 1) - X(i)), t = (x - X(i)) / h, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * Y(i) + (t3 - 2 * t2 + t) * h * pend(i) + (3 * t2 - 2 * t3) * Y(i + 1) + (t3 - t2) * h * pend(i + 1);
}

std::vector<double> CurvaVieja(const std::string& id, const std::vector<double>& v) {
    if (v.size() < 2 || std::all_of(v.begin(), v.end(), [](double e) { return e == 0; })) return {};
    std::vector<double> r;
    const size_t n = v.size(), cuantos = CurvaDaVuelta(id) ? n - 1 : n;  // en las que dan la vuelta, el último era otra vez el primero
    for (size_t i = 0; i < cuantos; ++i) {
        const double x = (double)i / (n - 1);
        r.push_back(x);
        r.push_back(CurvaRgb(id) ? std::clamp(x + v[i] * 40 / 94, 0.0, 1.0) : v[i]);
    }
    return r;
}

namespace {
const std::vector<double>& De(const Curvas& c, const char* id) {
    static const std::vector<double> nada;
    auto i = c.find(id);
    return i == c.end() ? nada : i->second;
}
constexpr double kGiro = 3.14159265358979 / 3, kSubeLuz = 0.15;  // a tope: 60° de hue; en log, unos dos stops y medio de luz
double Ganancia(double y) { return std::max(0.0, 1 + y); }
constexpr float kLuma[3] = {0.2126f, 0.7152f, 0.0722f};
}  // namespace

// La tabla son dos filas de kTablaCurvas muestras de 4 valores:
//   RGB: la primera, r, g y b de salida (con la general ya dentro).
//   Hue: la primera va por hue (coseno y seno del giro, ganancia de saturación, luz); la segunda, por luz y por saturación.
bool PasoDeCurvas(const Curvas& c, bool hue, bool luz, PasoColor& p, double fuerza) {
    bool algo = false;
    std::string k = hue ? luz ? "H" : "h" : "c";
    for (const char* id : {"hh", "hs", "hl", "ls", "ss", "m", "r", "g", "b"}) {
        if (hue == CurvaRgb(id)) continue;
        const auto& v = De(c, id);
        if (CurvaNeutra(id, v)) continue;
        algo = true;
        k += std::string("|") + id;
        for (double x : v) { char b[24]; snprintf(b, sizeof(b), ",%.6g", x); k += b; }
    }
    if (!algo || fuerza <= 0) return false;
    if (fuerza < 1) k += "|" + std::to_string(std::lround(fuerza * 1000));
    auto parte = [&](double cero, double v) { return (float)(cero + (v - cero) * fuerza); };
    p = PasoColor();
    p.tipo = hue ? PasoColor::Hue : PasoColor::Rgb;
    p.id = k;
    p.escala = luz ? 1.f : .5f;  // en log, un color muy saturado se queda hacia la mitad
    // Se pide en cada cuadro y para cada clip de la biblioteca: la tabla de unos mismos puntos se hace una sola vez
    static std::mutex mu;
    static std::map<std::string, std::shared_ptr<const std::vector<float>>> hechas;
    std::lock_guard<std::mutex> cerrojo(mu);
    const auto ya = hechas.find(k);
    if (ya != hechas.end()) { p.tabla = ya->second; return true; }
    if (hechas.size() > 300) hechas.clear();
    const int n = kTablaCurvas;
    auto t = std::make_shared<std::vector<float>>((size_t)n * 8, 0.f);
    for (int i = 0; i < n; ++i) {
        float *a = &(*t)[(size_t)i * 4], *b = &(*t)[(size_t)(n + i) * 4];
        const double x = (double)i / (n - 1);
        if (!hue) {
            const double m = CurvaValor("m", De(c, "m"), x);
            a[0] = parte(x, CurvaValor("r", De(c, "r"), m)); a[1] = parte(x, CurvaValor("g", De(c, "g"), m)); a[2] = parte(x, CurvaValor("b", De(c, "b"), m));
            continue;
        }
        const double h = (double)i / n, g = CurvaValor("hh", De(c, "hh"), h) * kGiro * fuerza;
        a[0] = (float)std::cos(g); a[1] = (float)std::sin(g);
        a[2] = parte(1, Ganancia(CurvaValor("hs", De(c, "hs"), h)));
        a[3] = parte(0, CurvaValor("hl", De(c, "hl"), h) * kSubeLuz);
        b[0] = parte(1, Ganancia(CurvaValor("ls", De(c, "ls"), x)));
        b[1] = parte(1, Ganancia(CurvaValor("ss", De(c, "ss"), x)));
    }
    p.tabla = hechas[k] = t;
    return true;
}

void AplicaCurvas(const PasoColor& p, float v[3]) {
    if (!p.tabla) return;
    const int n = kTablaCurvas;
    const float* T = p.tabla->data();
    auto lee = [&](int fila, float x, bool vuelta, float o[4]) {
        const float q = vuelta ? x * n : std::clamp(x, 0.f, 1.f) * (n - 1);
        const int i = std::min((int)std::floor(q), n - 1), j = vuelta ? (i + 1) % n : std::min(i + 1, n - 1);
        const float f = q - i;
        for (int k = 0; k < 4; ++k) o[k] = T[(fila * n + i) * 4 + k] * (1 - f) + T[(fila * n + j) * 4 + k] * f;
    };
    float o[4];
    if (p.tipo == PasoColor::Rgb) {
        for (int k = 0; k < 3; ++k) { const float x = v[k], d = x - std::clamp(x, 0.f, 1.f); lee(0, x, false, o); v[k] = o[k] + d; }
        return;
    }
    const float Y = v[0] * kLuma[0] + v[1] * kLuma[1] + v[2] * kLuma[2], a = v[0] - (v[1] + v[2]) * .5f, b = (v[1] - v[2]) * .8660254f, c = std::sqrt(a * a + b * b);
    float h = c > 1e-7f ? std::atan2(b, a) / 6.2831853f : 0;
    h -= std::floor(h);
    if (h >= 1) h = 0;
    lee(0, h, true, o);
    float q[4], s[4];
    lee(1, Y, false, q);
    lee(1, c / p.escala, false, s);
    const float g = o[2] * q[0] * s[1], a1 = (a * o[0] - b * o[1]) * g, b1 = (a * o[1] + b * o[0]) * g;
    const float r[3] = {a1 * 2 / 3, -a1 / 3 + b1 * .57735027f, -a1 / 3 - b1 * .57735027f};
    const float sube = Y + o[3] * std::min(1.f, c / (p.escala * .2f)) - (r[0] * kLuma[0] + r[1] * kLuma[1] + r[2] * kLuma[2]);  // los grises no tienen hue: no se mueven
    for (int k = 0; k < 3; ++k) v[k] = r[k] + sube;
}
