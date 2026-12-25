#include "Guias.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "Modelo.h"
#include "nucleo/Compositor.h"
#include "nucleo/Config.h"

const ColorGuia kColorGuia[6] = {{"Blanco", {1, 1, 1}}, {"Amarillo", {1, .85f, .2f}}, {"Rojo", {1, .25f, .2f}}, {"Verde", {.3f, .95f, .4f}}, {"Azul", {.35f, .65f, 1}}, {"Negro", {0, 0, 0}}};

namespace {
void Lienzo(double lienzo, double ia, double c[4]) {  // lo que graba la cámara, dentro de la imagen
    const double la = lienzo > 0 ? lienzo : ia;
    c[2] = std::min(1.0, la / ia);
    c[3] = std::min(1.0, ia / la);
    c[0] = (1 - c[2]) / 2;
    c[1] = (1 - c[3]) / 2;
}
// Un punto de las líneas de un archivo, con el tamaño y el desplazamiento de su guía
void Punto(const Guia& g, const double l[4], double x, double y, double& u, double& v) {
    u = l[0] + l[2] * (.5 + (x - .5) * g.escala / 100 + g.x / 100);
    v = l[1] + l[3] * (.5 + (y - .5) * g.escala / 100 + g.y / 100);
}
void ASalida(const LayerPlacement& pl, double u, double v, double& x, double& y) {
    const double s = (u - pl.crop[0]) / pl.crop[2], t = (v - pl.crop[1]) / pl.crop[3];
    x = s; y = t;
    if (pl.rotation == 90) { x = 1 - t; y = s; }
    else if (pl.rotation == 180) { x = 1 - s; y = 1 - t; }
    else if (pl.rotation == 270) { x = t; y = 1 - s; }
    x = pl.dest[0] + x * pl.dest[2];
    y = pl.dest[1] + y * pl.dest[3];
}
}  // namespace

void CajaDeGuia(const Guia& g, double ia, double c[4]) {
    double l[4];
    Lienzo(g.lienzo, ia, l);
    if (g.lineas.size() >= 4) {
        double x0 = 9, y0 = 9, x1 = -9, y1 = -9;
        for (size_t i = 0; i + 3 < g.lineas.size(); i += 4)
            for (int k = 0; k < 2; ++k) {
                double u, v;
                Punto(g, l, g.lineas[i + k * 2], g.lineas[i + k * 2 + 1], u, v);
                x0 = std::min(x0, u); x1 = std::max(x1, u); y0 = std::min(y0, v); y1 = std::max(y1, v);
            }
        c[0] = x0; c[1] = y0; c[2] = x1 - x0; c[3] = y1 - y0;
        return;
    }
    const double la = g.lienzo > 0 ? g.lienzo : ia, p = std::max(.05, g.prop), e = g.escala / 100;
    c[2] = std::min(1.0, p / la) * e * l[2];
    c[3] = std::min(1.0, la / p) * e * l[3];
    c[0] = l[0] + l[2] * (.5 + g.x / 100) - c[2] / 2;
    c[1] = l[1] + l[3] * (.5 + g.y / 100) - c[3] / 2;
}

std::vector<LayerDraw> DibujaGuias(const Guias& gs, const LayerPlacement& pl, int iw, int ih, int alto, bool hdr, double minimo) {
    std::vector<LayerDraw> r;
    if (iw <= 0 || ih <= 0) return r;
    const double ia = (double)iw / ih, grueso = std::max(std::max(1.0, std::ceil(minimo)), std::round(gs.grosor * alto / 1080.0));
    const float luz = hdr ? .58f : 1.f;  // en PQ, el blanco de 203 nits: una línea a tope deslumbraría
    // en píxeles de la salida, sin salirse de la imagen de la capa
    auto pinta = [&](double x0, double y0, double x1, double y1, const float* rgb, float a) {
        LayerDraw d = {};
        d.slot = -1;
        d.lut = d.fc = -1;
        d.scope.type = -1;
        const double ax = std::max<double>(std::round(std::min(x0, x1)), pl.dest[0]), bx = std::min<double>(std::round(std::max(x0, x1)), pl.dest[0] + pl.dest[2]);
        const double ay = std::max<double>(std::round(std::min(y0, y1)), pl.dest[1]), by = std::min<double>(std::round(std::max(y0, y1)), pl.dest[1] + pl.dest[3]);
        if (bx <= ax || by <= ay) return;
        d.dest[0] = (float)ax; d.dest[1] = (float)ay; d.dest[2] = (float)(bx - ax); d.dest[3] = (float)(by - ay);
        for (int k = 0; k < 3; ++k) d.relleno[k] = rgb[k] * luz;
        d.relleno[3] = a;
        r.push_back(d);
    };
    auto caja = [&](const double c[4], double b[4]) {  // de la imagen a la salida: x0 y0 x1 y1
        double p[4];
        ASalida(pl, c[0], c[1], p[0], p[1]);
        ASalida(pl, c[0] + c[2], c[1] + c[3], p[2], p[3]);
        b[0] = std::round(std::min(p[0], p[2])); b[1] = std::round(std::min(p[1], p[3]));
        b[2] = std::round(std::max(p[0], p[2])); b[3] = std::round(std::max(p[1], p[3]));
    };
    auto marco = [&](const double b[4], double g, const float* rgb, float a) {  // por dentro: así se ve también cuando es la imagen entera
        pinta(b[0], b[1], b[2], b[1] + g, rgb, a);
        pinta(b[0], b[3] - g, b[2], b[3], rgb, a);
        pinta(b[0], b[1] + g, b[0] + g, b[3] - g, rgb, a);
        pinta(b[2] - g, b[1] + g, b[2], b[3] - g, rgb, a);
    };
    const float negro[3] = {0, 0, 0};
    const Guia* primera = nullptr;
    for (const Guia& g : gs.v) if (g.on) { primera = &g; break; }
    if (primera && gs.sombra > 0) {
        double c[4], b[4];
        CajaDeGuia(*primera, ia, c);
        caja(c, b);
        const double X0 = pl.dest[0], Y0 = pl.dest[1], X1 = X0 + pl.dest[2], Y1 = Y0 + pl.dest[3];
        const double x0 = std::clamp(b[0], X0, X1), x1 = std::clamp(b[2], X0, X1), y0 = std::clamp(b[1], Y0, Y1), y1 = std::clamp(b[3], Y0, Y1);
        const float a = (float)gs.sombra;
        pinta(X0, Y0, X1, y0, negro, a);
        pinta(X0, y1, X1, Y1, negro, a);
        pinta(X0, y0, x0, y1, negro, a);
        pinta(x1, y0, X1, y1, negro, a);
    }
    for (const Guia& g : gs.v) {
        if (!g.on) continue;
        const float* rgb = kColorGuia[std::clamp(g.color, 0, 5)].rgb;
        double c[4], b[4];
        CajaDeGuia(g, ia, c);
        caja(c, b);
        if (g.lineas.empty()) marco(b, grueso, rgb, .9f);
        else {
            double l[4];
            Lienzo(g.lienzo, ia, l);
            for (size_t i = 0; i + 3 < g.lineas.size(); i += 4) {
                double u0, v0, u1, v1, x0, y0, x1, y1;
                Punto(g, l, g.lineas[i], g.lineas[i + 1], u0, v0);
                Punto(g, l, g.lineas[i + 2], g.lineas[i + 3], u1, v1);
                ASalida(pl, u0, v0, x0, y0);
                ASalida(pl, u1, v1, x1, y1);
                if (x0 > x1) std::swap(x0, x1);
                if (y0 > y1) std::swap(y0, y1);
                // cada línea, hacia dentro de la guía: así la del borde de la imagen también se ve
                if (y1 - y0 < x1 - x0) { const double t = y0 < (b[1] + b[3]) / 2 ? y0 : y0 - grueso; pinta(x0, t, x1, t + grueso, rgb, .9f); }
                else { const double t = x0 < (b[0] + b[2]) / 2 ? x0 : x0 - grueso; pinta(t, y0, t + grueso, y1, rgb, .9f); }
            }
        }
        if (g.segura > 0 && g.segura < 100) {
            const double k = (1 - g.segura / 100) / 2, s[4] = {c[0] + c[2] * k, c[1] + c[3] * k, c[2] * g.segura / 100, c[3] * g.segura / 100};
            caja(s, b);
            marco(b, std::max(std::max(1.0, std::ceil(minimo)), std::round(grueso / 2)), rgb, .5f);
        }
    }
    if (primera && gs.centro) {
        double c[4], b[4];
        CajaDeGuia(*primera, ia, c);
        caja(c, b);
        const double x = std::round((b[0] + b[2]) / 2), y = std::round((b[1] + b[3]) / 2), n = std::round(pl.dest[3] * .03), g = std::max(1.0, std::floor(grueso / 2));
        const float* rgb = kColorGuia[std::clamp(primera->color, 0, 5)].rgb;
        pinta(x - n, y - g, x + n, y + g, rgb, .9f);
        pinta(x - g, y - n, x + g, y - g, rgb, .9f);
        pinta(x - g, y + g, x + g, y + n, rgb, .9f);
    }
    return r;
}

Guias GuiasDeFabrica() { Guias g; g.v.resize(1); g.v[0].nombre = "2,39:1"; return g; }
double LeeProporcion(const std::string& t) {
    std::string s = t;
    for (char& c : s) if (c == ',') c = '.';
    const char* p = s.c_str();
    char* f = nullptr;
    const double a = std::strtod(p, &f);
    if (f == p || !(a > 0)) return 0;
    while (*f == ' ') ++f;
    double b = 1;
    if (*f == ':' || *f == '/' || *f == 'x' || *f == 'X') {
        const char* q = f + 1;
        b = std::strtod(q, &f);
        if (f == q || !(b > 0)) return 0;
    }
    while (*f == ' ') ++f;
    const double r = a / b;
    return *f || r < .1 || r > 10 ? 0 : r;
}
std::string TextoProporcion(double p) {
    const std::pair<const char*, double> v[] = {{"16:9", 16 / 9.}, {"4:3", 4 / 3.}, {"3:2", 1.5}, {"1:1", 1}, {"4:5", .8}, {"9:16", 9 / 16.}, {"2:1", 2}, {"6:5", 1.2}};
    for (const auto& x : v) if (std::fabs(p - x.second) < .002) return x.first;
    return ConComa(p, 2) + ":1";
}
