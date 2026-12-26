// Informe del rodaje en PDF: cabecera con la ficha, un bloque por día y una fila por clip, con su miniatura, sus datos y su color.
// El PDF se escribe aquí mismo, con las letras que todo lector de PDF ya lleva (Helvetica) y las imágenes en JPG.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "Exportar.h"

namespace {
const int kAnchos[95] = {278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,
    1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,
    333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584};

std::string Win(const std::string& s) {  // de UTF-8 a la codificación de Windows, que es la que entiende la letra
    std::string r;
    for (size_t i = 0; i < s.size();) {
        const unsigned char a = (unsigned char)s[i];
        const int n = a < 0x80 ? 1 : a < 0xE0 ? 2 : a < 0xF0 ? 3 : 4;
        unsigned u = n == 1 ? a : a & (0xFF >> (n + 1));
        for (int k = 1; k < n && i + k < s.size(); ++k) u = u << 6 | ((unsigned char)s[i + k] & 63);
        i += n;
        if (u < 0x80 || (u >= 0xA0 && u < 0x100)) r += (char)u;
        else r += u == 0x2014 ? (char)0x97 : u == 0x2013 ? (char)0x96 : u == 0x2026 ? (char)0x85 : u == 0x20AC ? (char)0x80 : u == 0x2019 ? (char)0x92 : u == 0x2212 ? '-' : u == 0x2192 ? '>' : u == 0x203A ? (char)0x9B : u == 0x2605 ? '*' : '?';
    }
    return r;
}
double Ancho(const std::string& w, double pt) {  // ya en Win. Una letra con acento mide lo mismo que sin él, sobre poco más o menos
    static const char* base = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo-ouuuuypy";
    double t = 0;
    for (char c : w) {
        unsigned char u = (unsigned char)c;
        if (u >= 0xC0) u = (unsigned char)base[u - 0xC0];
        t += u >= 32 && u < 127 ? kAnchos[u - 32] : u == 0x97 || u == 0x85 ? 1000 : u == 0xB7 ? 278 : 556;
    }
    return t * pt / 1000;
}
struct Pdf {
    std::vector<std::string> obj;   // el 1, el catálogo; el 2, las páginas; 3 y 4, las letras
    std::vector<int> pags;
    std::string c;                  // lo de la página
    std::string im;                 // sus imágenes
    double W = 841.89, H = 595.28;  // A4 apaisado; la y, desde arriba
    Pdf() : obj(4) {
        obj[2] = "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>";
        obj[3] = "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>";
    }
    static std::string N(double v) { char b[32]; const long long k = std::llround(std::fabs(v) * 100); snprintf(b, sizeof(b), "%s%lld.%02lld", v < 0 && k ? "-" : "", k / 100, k % 100); return b; }
    static std::string Rgb(unsigned x) { return N((x >> 16 & 255) / 255.0) + " " + N((x >> 8 & 255) / 255.0) + " " + N((x & 255) / 255.0); }
    void Texto(double x, double y, const std::string& s, double pt, unsigned color = 0x202428, bool neg = false, double max = 0) {
        std::string w = Win(s);
        if (max > 0 && Ancho(w, pt) > max) { while (!w.empty() && Ancho(w, pt) + pt > max) w.pop_back(); w += (char)0x85; }
        std::string e;
        for (char q : w) { if (q == '(' || q == ')' || q == '\\') e += '\\'; e += q; }
        c += "BT /" + std::string(neg ? "B" : "R") + " " + N(pt) + " Tf " + Rgb(color) + " rg " + N(x) + " " + N(H - y) + " Td (" + e + ") Tj ET\n";
    }
    void Caja(double x, double y, double w, double h, unsigned color) { c += Rgb(color) + " rg " + N(x) + " " + N(H - y - h) + " " + N(w) + " " + N(h) + " re f\n"; }
    void Imagen(double x, double y, double w, double h, const Imagen8& i, int calidad) {
        const std::string j = Jpg(i, calidad);
        obj.push_back("<< /Type /XObject /Subtype /Image /Width " + std::to_string(i.w) + " /Height " + std::to_string(i.h) + " /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length " + std::to_string(j.size()) + " >>\nstream\n" + j + "\nendstream");
        const std::string n = std::to_string(obj.size());
        im += "/I" + n + " " + n + " 0 R ";
        c += "q " + N(w) + " 0 0 " + N(h) + " " + N(x) + " " + N(H - y - h) + " cm /I" + n + " Do Q\n";
    }
    void Pagina() {  // cierra la que hay
        obj.push_back("<< /Length " + std::to_string(c.size()) + " >>\nstream\n" + c + "endstream");
        obj.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + N(W) + " " + N(H) + "] /Resources << /Font << /R 3 0 R /B 4 0 R >> /XObject << " + im + ">> >> /Contents " + std::to_string(obj.size()) + " 0 R >>");
        pags.push_back((int)obj.size());
        c.clear();
        im.clear();
    }
    std::string Fin(const std::string& titulo) {
        obj[0] = "<< /Type /Catalog /Pages 2 0 R >>";
        std::string k;
        for (int p : pags) k += std::to_string(p) + " 0 R ";
        obj[1] = "<< /Type /Pages /Count " + std::to_string(pags.size()) + " /Kids [ " + k + "] >>";
        std::string t;
        for (char q : Win(titulo)) { if (q == '(' || q == ')' || q == '\\') t += '\\'; t += q; }
        obj.push_back("<< /Title (" + t + ") /Producer (Project X) >>");
        std::string r = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
        std::vector<size_t> en;
        for (size_t i = 0; i < obj.size(); ++i) { en.push_back(r.size()); r += std::to_string(i + 1) + " 0 obj\n" + obj[i] + "\nendobj\n"; }
        const size_t x = r.size();
        r += "xref\n0 " + std::to_string(obj.size() + 1) + "\n0000000000 65535 f \n";
        char b[32];
        for (size_t p : en) { snprintf(b, sizeof(b), "%010llu 00000 n \n", (unsigned long long)p); r += b; }
        return r + "trailer\n<< /Size " + std::to_string(obj.size() + 1) + " /Root 1 0 R /Info " + std::to_string(obj.size()) + " 0 R >>\nstartxref\n" + std::to_string(x) + "\n%%EOF\n";
    }
};
std::string Tiempo(double s) {
    char b[32];
    const int t = (int)std::lround(s);
    if (t >= 3600) snprintf(b, sizeof(b), "%d h %02d min", t / 3600, t / 60 % 60);
    else if (t >= 60) snprintf(b, sizeof(b), "%d min %02d s", t / 60, t % 60);
    else snprintf(b, sizeof(b), "%d s", t);
    return b;
}
}  // namespace

std::string InformePdf(const Proyecto& p, const std::vector<const Clip*>& v0, const Cocina* k) {
    std::vector<const Clip*> v = v0;
    std::stable_sort(v.begin(), v.end(), [&](const Clip* a, const Clip* b) {
        const std::string x = p.Valor(*a, "d"), y = p.Valor(*b, "d");
        return x != y ? MenorNatural(x, y) : a->D("tc") < b->D("tc");
    });
    Pdf d;
    constexpr double M = 34, kFila = 58, kPie = 565;
    const unsigned gris = 0x7a8086, linea = 0xdfe2e5;
    auto val = [&](const Clip* c, const char* q) { const std::string s = p.Valor(*c, q); return s == "—" ? std::string() : s; };
    auto ficha = [&](const char* q) { auto i = p.claqueta.find(q); return i == p.claqueta.end() ? std::string() : i->second; };
    char hoy[32];
    const time_t t = time(nullptr);
    strftime(hoy, sizeof(hoy), "%d/%m/%Y", localtime(&t));
    double y = M;
    // cabecera: el rodaje, con su logo a la derecha
    Imagen8 lo;
    double wl = 0;
    if (k && k->logo && k->logo(lo) && lo.w > 0 && lo.h > 0) {
        const double e = std::min(130.0 / lo.w, 52.0 / lo.h);
        wl = lo.w * e;
        d.Imagen(d.W - M - wl, y, wl, lo.h * e, lo, 95);
    }
    d.Texto(M, y + 18, p.nombre, 20, 0x15181b, true, d.W - 2 * M - wl - 20);
    std::string sub = ficha("prod");
    for (const char* q : {"uni"}) if (!ficha(q).empty()) sub += (sub.empty() ? "" : " · ") + std::string("Unidad ") + ficha(q);
    if (!ficha("temp").empty()) sub += (sub.empty() ? "" : " · ") + std::string("Temporada ") + ficha("temp");
    if (!ficha("ep").empty()) sub += (sub.empty() ? "" : " · ") + std::string("Episodio ") + ficha("ep");
    d.Texto(M, y + 34, sub, 10, gris, false, d.W - 2 * M - wl - 20);
    double x = M;
    y += 56;
    for (const auto& q : p.equipo) {
        if (ficha(q.c_str()).empty()) continue;
        const Campo* c = BuscaCampo(q);
        const double w = std::max({110.0, Ancho(Win(ficha(q.c_str())), 9.5) + 18, Ancho(Win(c ? c->nombre : q), 7.5) + 18});
        if (x + w > d.W - M) { x = M; y += 28; }
        d.Texto(x, y, c ? c->nombre : q, 7.5, gris);
        d.Texto(x, y + 12, ficha(q.c_str()), 9.5);
        x += w;
    }
    if (x > M) y += 26;
    double total = 0;
    std::map<char, int> cam;
    for (const Clip* c : v) { total += c->Dur(); ++cam[c->Cam()]; }
    std::string res = std::to_string(v.size()) + (v.size() == 1 ? " clip" : " clips") + " · " + Tiempo(total);
    for (const auto& c : cam) res += std::string(" · Cámara ") + c.first + ": " + std::to_string(c.second);
    d.Texto(M, y + 4, res, 9.5, 0x202428, true);
    y += 18;
    const struct { const char* n; double x; } col[] = {{"", M}, {"Clip", M + 104}, {"Escena · plano · toma", M + 204}, {"Timecode", M + 306}, {"Cámara", M + 392}, {"Color", M + 506}, {"Notas", M + 658}};
    const double fin = d.W - M;
    auto pie = [&] { d.Texto(M, 582, p.nombre + " · " + hoy, 7.5, gris); };
    auto cabeza = [&](const std::string& dia, const std::vector<const Clip*>& dl) {
        double s = 0;
        for (const Clip* c : dl) s += c->Dur();
        d.Caja(M, y, fin - M, 20, 0xeceef0);
        d.Texto(M + 8, y + 13.5, dia, 10, 0x15181b, true);
        d.Texto(M + 104, y + 13.5, std::to_string(dl.size()) + (dl.size() == 1 ? " clip · " : " clips · ") + Tiempo(s), 9, gris);
        for (int i = 2; i < 7; ++i) d.Texto(col[i].x, y + 13.5, col[i].n, 7.5, gris);
        y += 24;
    };
    for (size_t i = 0; i < v.size();) {
        const std::string dia = p.Valor(*v[i], "d");
        std::vector<const Clip*> dl;
        for (; i < v.size() && p.Valor(*v[i], "d") == dia; ++i) dl.push_back(v[i]);
        const std::string nd = dia == "—" || dia.empty() ? "Sin día" : "Día " + dia;
        if (y + 24 + kFila > kPie) { pie(); d.Pagina(); y = M; }
        cabeza(nd, dl);
        for (const Clip* c : dl) {
            if (y + kFila > kPie) { pie(); d.Pagina(); y = M; cabeza(nd + " (sigue)", dl); }
            Imagen8 im;
            std::string e;
            const double a = std::max(0.0, c->desde), b = c->hasta > a ? c->hasta : std::max(a, c->Dur());
            if (k && k->cuadro && k->cuadro(*c, (a + b) / 2, 384, true, im, e)) {
                const double s = std::min(92.0 / im.w, 51.75 / im.h);
                d.Caja(M, y, 92, 51.75, 0x101214);
                d.Imagen(M + (92 - im.w * s) / 2, y + (51.75 - im.h * s) / 2, im.w * s, im.h * s, im, 85);
            } else { d.Caja(M, y, 92, 51.75, 0xe4e7ea); d.Texto(M + 28, y + 28, "Sin imagen", 7.5, gris); }
            auto linea3 = [&](int n, const std::string& s1, const std::string& s2, const std::string& s3, bool neg = false, double pt = 8) {
                const double max = (n < 6 ? col[n + 1].x : fin) - col[n].x - 8;
                d.Texto(col[n].x, y + 11, s1, neg ? 9.5 : pt, 0x202428, neg, max);
                d.Texto(col[n].x, y + 23, s2, pt, 0x4a5056, false, max);
                d.Texto(col[n].x, y + 35, s3, pt, 0x4a5056, false, max);
            };
            std::string marca = c->falso ? "Clip falso" : c->etiqueta >= 0 && c->etiqueta < (int)p.etiquetas.size() ? p.etiquetas[c->etiqueta].nombre : "";
            if (c->bandera) marca += (marca.empty() ? "" : " · ") + std::string("Bandera");
            linea3(1, c->Nombre(), val(c, "mod"), marca, true);
            std::string lugar = val(c, "ie");
            for (const char* q : {"dn", "loc"}) if (!val(c, q).empty()) lugar += (lugar.empty() ? "" : " · ") + val(c, q);
            auto o = [](const std::string& s) { return s.empty() ? std::string("—") : s; };
            linea3(2, o(val(c, "sc")) + " · " + o(val(c, "sh")) + " · " + o(val(c, "tk")), lugar, val(c, "val").empty() ? "" : val(c, "val") + " de 5", true);
            linea3(3, val(c, "tc"), val(c, "tco"), Tiempo(c->Dur()));
            std::string op = val(c, "lens"), ei = val(c, "ei").empty() ? "" : "EI " + val(c, "ei");
            if (!val(c, "stop").empty()) op += " · " + val(c, "stop");
            if (!val(c, "wb").empty()) ei += (ei.empty() ? "" : " · ") + val(c, "wb");
            if (!val(c, "fps").empty()) ei += (ei.empty() ? "" : " · ") + val(c, "fps") + " fps";
            linea3(4, op, ei, val(c, "filt"));
            const Cdl q = CdlDelClip(c->look, c->look.salidas[0]);
            auto tres = [](const char* n, const double z[3]) { std::string s = n; for (int j = 0; j < 3; ++j) s += " " + ConComa(z[j], 3); return s; };
            linea3(5, c->look.nombre, std::string(PipeNombre(c->look.p)) + (val(c, "odt").empty() ? "" : " · " + val(c, "odt")), val(c, "lut").empty() ? "" : "LUT " + val(c, "lut"));
            d.Texto(col[5].x, y + 44, tres("S", q.s) + "  " + tres("O", q.o), 6, gris);
            d.Texto(col[5].x, y + 51.5, tres("P", q.p) + "  Sat " + ConComa(q.sat, 3), 6, gris);
            // las notas, en las líneas que hagan falta
            std::string resto = val(c, "com"), l;
            double yl = y + 11;
            const double an = fin - col[6].x;
            for (size_t z = 0; z <= resto.size() && yl < y + 52; ++z) {
                if (z < resto.size() && resto[z] != ' ' && resto[z] != '\n') { l += resto[z]; continue; }
                size_t f = z + 1;
                while (f < resto.size() && resto[f] != ' ' && resto[f] != '\n') ++f;
                const std::string mas = z < resto.size() ? l + " " + resto.substr(z + 1, f - z - 1) : l;
                if (z >= resto.size() || resto[z] == '\n' || Ancho(Win(mas), 8) > an) { d.Texto(col[6].x, yl, l, 8, 0x202428, false, an); yl += 10; l.clear(); }
                else l += ' ';
            }
            y += kFila;
            d.Caja(M, y - 3.5, fin - M, .5, linea);
        }
        y += 8;
    }
    pie();
    d.Pagina();
    return d.Fin(p.nombre);
}
