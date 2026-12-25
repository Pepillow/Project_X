#include "Importar.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "Guardado.h"

namespace {
std::string May(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
std::string Recorta(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::string Ext(const std::string& r) {
    const size_t p = r.find_last_of('.'), q = r.find_last_of("/\\");
    return p == std::string::npos || (q != std::string::npos && p < q) ? "" : May(r.substr(p + 1));
}
std::string Base(const std::string& r) { const size_t q = r.find_last_of("/\\"); return q == std::string::npos ? r : r.substr(q + 1); }
std::string Carpeta(const std::string& r) { const size_t q = r.find_last_of("/\\"); return q == std::string::npos ? "" : r.substr(0, q + 1); }
std::string SinVideo(const std::string& n0) {  // «A012C003.mxf» -> «A012C003»
    const std::string n = Recorta(n0), e = Ext(n);
    for (const char* x : {"MXF", "MOV", "MP4", "ARI", "ARX", "R3D", "BRAW", "DNG", "CRM", "MKV", "AVI", "DPX", "EXR", "TIF", "TIFF", "CINE", "NEV", "MTS"})
        if (e == x) return n.substr(0, n.size() - e.size() - 1);
    return n;
}
// Números con punto, sin depender del idioma del sistema
std::vector<double> Numeros(const std::string& t) {
    std::vector<double> v;
    const char *p = t.c_str(), *fin = p + t.size();
    while (p < fin) {
        const bool empieza = (*p >= '0' && *p <= '9') || ((*p == '.' || *p == '-' || *p == '+') && p + 1 < fin && ((p[1] >= '0' && p[1] <= '9') || p[1] == '.'));
        if (!empieza) { ++p; continue; }
        double s = 1, x = 0, k = 1;
        if (*p == '-' || *p == '+') s = *p++ == '-' ? -1 : 1;
        while (p < fin && *p >= '0' && *p <= '9') x = x * 10 + (*p++ - '0');
        if (p < fin && *p == '.') for (++p; p < fin && *p >= '0' && *p <= '9'; ++p) { x = x * 10 + (*p - '0'); k *= 10; }
        int e = 0, es = 1;
        if (p + 1 < fin && (*p == 'e' || *p == 'E') && ((p[1] >= '0' && p[1] <= '9') || ((p[1] == '-' || p[1] == '+') && p + 2 < fin && p[2] >= '0' && p[2] <= '9'))) {
            ++p;
            if (*p == '-' || *p == '+') es = *p++ == '-' ? -1 : 1;
            while (p < fin && *p >= '0' && *p <= '9') e = std::min(300, e * 10 + (*p++ - '0'));
        }
        v.push_back(s * x / k * std::pow(10.0, es * e));
    }
    return v;
}
bool Tres(const std::string& t, double d[3]) {
    const auto v = Numeros(t);
    if (v.size() < 3) return false;
    for (int i = 0; i < 3; ++i) d[i] = v[i];
    return true;
}
bool Sop(const std::string& t, Cdl& c) {
    const auto v = Numeros(t);
    if (v.size() != 9) return false;
    for (int i = 0; i < 3; ++i) { c.s[i] = v[i]; c.o[i] = v[3 + i]; c.p[i] = v[6 + i]; }
    return true;
}
bool Vale(const Cdl& c) {
    for (int i = 0; i < 3; ++i) if (!(c.s[i] >= 0 && c.s[i] < 1000 && std::fabs(c.o[i]) < 1000 && c.p[i] > 0 && c.p[i] <= 20)) return false;
    return c.sat >= 0 && c.sat < 1000;
}

// ---- XML: lo justo para CDL, AMF y CLF. Los nombres, sin prefijo.
struct Nx {
    std::string n, t;
    std::vector<std::pair<std::string, std::string>> a;
    std::vector<std::unique_ptr<Nx>> h;
    std::string A(const char* k) const { for (const auto& x : a) if (x.first == k) return x.second; return ""; }
    const Nx* Hijo(const char* k) const { for (const auto& x : h) if (x->n == k) return x.get(); return nullptr; }
    const Nx* Busca(const char* k) const { for (const auto& x : h) { if (x->n == k) return x.get(); if (const Nx* q = x->Busca(k)) return q; } return nullptr; }
    void Todos(const char* k, std::vector<const Nx*>& v) const { for (const auto& x : h) { if (x->n == k) v.push_back(x.get()); else x->Todos(k, v); } }
};
std::string Entidades(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') { r += s[i]; continue; }
        const size_t f = s.find(';', i);
        if (f == std::string::npos || f - i > 9) { r += '&'; continue; }
        const std::string e = s.substr(i + 1, f - i - 1);
        if (e == "amp") r += '&';
        else if (e == "lt") r += '<';
        else if (e == "gt") r += '>';
        else if (e == "quot") r += '"';
        else if (e == "apos") r += '\'';
        else if (e.size() > 1 && e[0] == '#') {
            const unsigned u = (unsigned)std::strtoul(e.c_str() + (e[1] == 'x' ? 2 : 1), nullptr, e[1] == 'x' ? 16 : 10);
            if (u < 0x80) r += (char)u;
            else if (u < 0x800) { r += (char)(0xC0 | u >> 6); r += (char)(0x80 | (u & 63)); }
            else { r += (char)(0xE0 | (u >> 12 & 15)); r += (char)(0x80 | (u >> 6 & 63)); r += (char)(0x80 | (u & 63)); }
        }
        i = f;
    }
    return r;
}
std::unique_ptr<Nx> LeeXml(const std::string& s) {
    auto raiz = std::make_unique<Nx>();
    std::vector<Nx*> pila = {raiz.get()};
    auto sinPrefijo = [](const std::string& n) { const size_t p = n.find(':'); return p == std::string::npos ? n : n.substr(p + 1); };
    for (size_t i = 0; i < s.size();) {
        const size_t m = s.find('<', i);
        if (m == std::string::npos) break;
        if (m > i && pila.size() > 1) pila.back()->t += s.substr(i, m - i);
        if (s.compare(m, 4, "<!--") == 0) { const size_t f = s.find("-->", m); if (f == std::string::npos) return nullptr; i = f + 3; continue; }
        if (s.compare(m, 9, "<![CDATA[") == 0) { const size_t f = s.find("]]>", m); if (f == std::string::npos) return nullptr; pila.back()->t += s.substr(m + 9, f - m - 9); i = f + 3; continue; }
        size_t f = m + 1;
        for (char q = 0; f < s.size() && (q || s[f] != '>'); ++f) { if (q) { if (s[f] == q) q = 0; } else if (s[f] == '"' || s[f] == '\'') q = s[f]; }
        if (f >= s.size()) return nullptr;  // cortado a medias
        i = f + 1;
        if (s[m + 1] == '?' || s[m + 1] == '!') continue;
        if (s[m + 1] == '/') {
            if (pila.size() < 2 || pila.back()->n != sinPrefijo(Recorta(s.substr(m + 2, f - m - 2)))) return nullptr;
            pila.back()->t = Entidades(pila.back()->t);
            pila.pop_back();
            continue;
        }
        const bool cierra = s[f - 1] == '/';
        const std::string d = s.substr(m + 1, f - m - 1 - (cierra ? 1 : 0));
        size_t p = d.find_first_of(" \t\r\n");
        auto x = std::make_unique<Nx>();
        x->n = sinPrefijo(d.substr(0, p));
        while (p != std::string::npos && p < d.size()) {
            const size_t a = d.find_first_not_of(" \t\r\n", p), e = d.find('=', p);
            if (a == std::string::npos || e == std::string::npos) break;
            const size_t c = d.find_first_of("\"'", e);
            if (c == std::string::npos) break;
            const size_t z = d.find(d[c], c + 1);
            if (z == std::string::npos) break;
            x->a.push_back({sinPrefijo(Recorta(d.substr(a, e - a))), Entidades(d.substr(c + 1, z - c - 1))});
            p = z + 1;
        }
        Nx* q = x.get();
        pila.back()->h.push_back(std::move(x));
        if (!cierra) pila.push_back(q);
        if (pila.size() > 64) return nullptr;
    }
    return pila.size() == 1 && !raiz->h.empty() ? std::move(raiz) : nullptr;
}
bool CdlDeXml(const Nx& x, Cdl& c) {  // vale para SOPNode y SatNode, y para ASC_SOP y ASC_SAT
    const Nx *s = x.Busca("Slope"), *o = x.Busca("Offset"), *p = x.Busca("Power"), *sat = x.Busca("Saturation");
    if (!s && !sat) return false;
    if (s && (!o || !p || !Tres(s->t, c.s) || !Tres(o->t, c.o) || !Tres(p->t, c.p))) return false;
    if (sat) { const auto v = Numeros(sat->t); if (v.empty()) return false; c.sat = v[0]; }
    return Vale(c);
}

// ---- identificadores de la Academia
constexpr const char *kV2 = "urn:ampas:aces:transformId:v2.0:", *kV1 = "urn:ampas:aces:transformId:v1.5:";
struct Ident { const char *nuestro, *v2, *v1; };
const Ident kIdtAmf[] = {
    {"ARRI LogC4", "CSC.Arri.LogC4_to_ACES.a2.v1", "IDT.ARRI.ARRI-LogC4.a1.v1"}, {"ARRI LogC3 (EI 800)", "CSC.Arri.LogC3_to_ACES.a2.v1", "IDT.ARRI.Alexa-v3-logC-EI800.a1.v2"},
    {"Sony S-Log3 · S-Gamut3.Cine", "CSC.Sony.SLog3_SGamut3Cine_to_ACES.a2.v1", "IDT.Sony.SLog3_SGamut3Cine.a1.v1"}, {"Sony S-Log3 · S-Gamut3", "CSC.Sony.SLog3_SGamut3_to_ACES.a2.v1", "IDT.Sony.SLog3_SGamut3.a1.v1"},
    {"Sony VENICE S-Log3 · S-Gamut3.Cine", "CSC.Sony.Venice_SLog3_SGamut3Cine_to_ACES.a2.v1", "IDT.Sony.Venice_SLog3_SGamut3Cine.a1.v1"},
    {"Sony VENICE S-Log3 · S-Gamut3", "CSC.Sony.Venice_SLog3_SGamut3_to_ACES.a2.v1", "IDT.Sony.Venice_SLog3_SGamut3.a1.v1"},
    {"RED Log3G10 · RWG", "CSC.Red.Log3G10_RWG_to_ACES.a2.v1", "ACEScsc.Academy.Log3G10_RWG_to_ACES.a1.1.0"}, {"Canon Log 2 · Cinema Gamut", "CSC.Canon.CLog2_CGamut_to_ACES.a2.v1", "ACEScsc.Academy.CLog2_CGamut_to_ACES.a1.1.0"},
    {"Canon Log 3 · Cinema Gamut", "CSC.Canon.CLog3_CGamut_to_ACES.a2.v1", "ACEScsc.Academy.CLog3_CGamut_to_ACES.a1.1.0"}, {"Panasonic V-Log · V-Gamut", "CSC.Panasonic.VLog_VGamut_to_ACES.a2.v1", "ACEScsc.Academy.VLog_VGamut_to_ACES.a1.1.0"},
    {"Blackmagic Film Gen 5", "CSC.Blackmagic.BMDFilm_WideGamut_Gen5_to_ACES.a2.v1", "IDT.BlackmagicDesign.BMDFilm_WideGamut_Gen5.a1.v1"},
    {"DJI D-Log · D-Gamut", "CSC.DJI.DLog_DGamut_to_ACES.a2.v1", nullptr}, {"Apple Log", "CSC.Apple.AppleLog_BT2020_to_ACES.a2.v1", nullptr}};
const Ident kOdtAmf[] = {
    {"2.0 · SDR 100 nits · Rec 709", "Output.Academy.Rec709-D65_100nit_in_Rec709-D65_BT1886.a2.v1", nullptr}, {"2.0 · HDR 500 nits · P3-D65", "Output.Academy.P3-D65_500nit_in_P3-D65_ST2084.a2.v1", nullptr},
    {"2.0 · HDR 1000 nits · P3-D65", "Output.Academy.P3-D65_1000nit_in_P3-D65_ST2084.a2.v1", nullptr}, {"2.0 · HDR 2000 nits · P3-D65", "Output.Academy.P3-D65_2000nit_in_P3-D65_ST2084.a2.v1", nullptr},
    {"2.0 · HDR 4000 nits · P3-D65", "Output.Academy.P3-D65_4000nit_in_P3-D65_ST2084.a2.v1", nullptr}, {"2.0 · HDR 1000 nits · Rec 2020", "Output.Academy.Rec2100-D65_1000nit_in_Rec2100-D65_ST2084.a2.v1", nullptr},
    {"2.0 · HDR 4000 nits · Rec 2020", "Output.Academy.Rec2100-D65_4000nit_in_Rec2100-D65_ST2084.a2.v1", nullptr}, {"2.0 · Cine HDR 108 nits · P3-D65", "Output.Academy.P3-D65_108nit_in_P3-D65_ST2084.a2.v1", nullptr},
    {"1.3 · SDR vídeo · Rec 709", nullptr, "ODT.Academy.Rec709_100nits_dim.a1.0.3"}, {"1.3 · SDR vídeo · P3 limitado", nullptr, "ODT.Academy.Rec2020_P3D65limited_100nits_dim.a1.1.0"},
    {"1.3 · SDR cine · P3-D65", nullptr, "ODT.Academy.P3D65_48nits.a1.1.0"}, {"1.3 · SDR cine · P3-DCI", nullptr, "ODT.Academy.P3DCI_48nits.a1.0.3"},
    {"1.3 · HDR 1000 nits · P3", nullptr, "RRTODT.Academy.P3D65_1000nits_15nits_ST2084.a1.1.0"}, {"1.3 · HDR 2000 nits · P3", nullptr, "RRTODT.Academy.P3D65_2000nits_15nits_ST2084.a1.1.0"},
    {"1.3 · HDR 4000 nits · P3", nullptr, "RRTODT.Academy.P3D65_4000nits_15nits_ST2084.a1.1.0"}, {"1.3 · HDR 1000 nits · Rec 2020", nullptr, "RRTODT.Academy.Rec2020_1000nits_15nits_ST2084.a1.1.0"},
    {"1.3 · Cine HDR 108 nits · P3", nullptr, "RRTODT.Academy.P3D65_108nits_7point2nits_ST2084.a1.1.0"}};
std::string Nucleo(const std::string& id) {  // sin la dirección ni la versión: «CSC.Arri.LogC4_to_ACES»
    std::string s = id;
    const size_t p = s.find_last_of(':');
    if (p != std::string::npos) s = s.substr(p + 1);
    for (const char* v : {".a2.", ".a1."}) { const size_t q = s.rfind(v); if (q != std::string::npos) return s.substr(0, q); }
    return s;
}
template <size_t N> std::string DeAmf(const Ident (&t)[N], const std::string& id) {
    const std::string n = Nucleo(id);
    if (!n.empty()) for (const auto& x : t) for (const char* v : {x.v2, x.v1}) if (v && Nucleo(v) == n) return x.nuestro;
    return "";
}
}  // namespace

const char* AmfDeOdt(const std::string& odt) { for (const auto& x : kOdtAmf) if (odt == x.nuestro) return x.v2 ? x.v2 : x.v1; return nullptr; }
std::string OdtDeAmf(const std::string& id) { return DeAmf(kOdtAmf, id); }
const char* const kGamaAmf = "LMT.Academy.ReferenceGamutCompress.a1.v1.0";
const char* AmfDeIdt(const std::string& idt, Pipe p) { for (const auto& x : kIdtAmf) if (idt == x.nuestro) return p == Pipe::Aces13 ? x.v1 : x.v2; return nullptr; }
std::string IdtDeAmf(const std::string& id) {
    const std::string r = DeAmf(kIdtAmf, id);
    if (!r.empty()) return r;
    static const std::map<std::string, std::string> otros = {  // las mismas, con los otros nombres que tuvieron en ACES 1.3
        {"ACEScsc.Academy.LogC4_to_ACES", "ARRI LogC4"}, {"ACEScsc.Academy.LogC_EI800_AWG_to_ACES", "ARRI LogC3 (EI 800)"}, {"ACEScsc.Academy.SLog3_SGamut3Cine_to_ACES", "Sony S-Log3 · S-Gamut3.Cine"},
        {"ACEScsc.Academy.SLog3_SGamut3_to_ACES", "Sony S-Log3 · S-Gamut3"}, {"ACEScsc.Academy.SLog3_Venice_SGamut3Cine_to_ACES", "Sony VENICE S-Log3 · S-Gamut3.Cine"}, {"ACEScsc.Academy.SLog3_Venice_SGamut3_to_ACES", "Sony VENICE S-Log3 · S-Gamut3"},
        {"IDT.RED.Log3G10_REDWideGamutRGB", "RED Log3G10 · RWG"}, {"IDT.Panasonic.VLog_VGamut", "Panasonic V-Log · V-Gamut"}, {"IDT.Canon.CanonLog2_CinemaGamut_D55", "Canon Log 2 · Cinema Gamut"},
        {"IDT.Canon.CanonLog3_CinemaGamut_D55", "Canon Log 3 · Cinema Gamut"}, {"ACEScsc.Academy.BMDFilm_WideGamut_Gen5_to_ACES", "Blackmagic Film Gen 5"}, {"ACEScsc.Academy.DaVinci_Intermediate_WideGamut_to_ACES", "DaVinci Intermediate"}};
    const auto i = otros.find(Nucleo(id));
    return i == otros.end() ? "" : i->second;
}

// ------------------------------------------------------------------ leer
bool EsColor(const std::string& r) {
    const std::string e = Ext(r);
    for (const char* x : {"CDL", "CC", "CCC", "ALE", "EDL", "AMF"}) if (e == x) return true;
    return false;
}
std::string TextoDe(const std::string& d) {
    auto pon = [](std::string& r, unsigned u) {
        if (u < 0x80) r += (char)u;
        else if (u < 0x800) { r += (char)(0xC0 | u >> 6); r += (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { r += (char)(0xE0 | u >> 12); r += (char)(0x80 | (u >> 6 & 63)); r += (char)(0x80 | (u & 63)); }
        else { r += (char)(0xF0 | u >> 18); r += (char)(0x80 | (u >> 12 & 63)); r += (char)(0x80 | (u >> 6 & 63)); r += (char)(0x80 | (u & 63)); }
    };
    auto b = [&](size_t i) { return (unsigned)(unsigned char)d[i]; };
    std::string r;
    if (d.size() >= 2 && ((b(0) == 0xFF && b(1) == 0xFE) || (b(0) == 0xFE && b(1) == 0xFF))) {
        const bool le = b(0) == 0xFF;
        auto u16 = [&](size_t i) { return le ? b(i) | b(i + 1) << 8 : b(i) << 8 | b(i + 1); };
        for (size_t i = 2; i + 1 < d.size(); i += 2) {
            unsigned u = u16(i);
            if (u >= 0xD800 && u < 0xDC00 && i + 3 < d.size()) { u = 0x10000 + ((u - 0xD800) << 10) + (u16(i + 2) - 0xDC00); i += 2; }
            pon(r, u);
        }
        return r;
    }
    const size_t a = d.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    bool utf8 = true;
    for (size_t i = a; i < d.size() && utf8;) {
        const unsigned c = b(i);
        const int n = c < 0x80 ? 0 : c >> 5 == 6 ? 1 : c >> 4 == 14 ? 2 : c >> 3 == 30 ? 3 : -1;
        if (n < 0 || i + n >= d.size() + (n == 0)) { utf8 = false; break; }
        for (int k = 1; k <= n; ++k) utf8 = utf8 && b(i + k) >> 6 == 2;
        i += n + 1;
    }
    if (utf8) return d.substr(a);
    for (size_t i = a; i < d.size(); ++i) pon(r, b(i));  // de un programa antiguo: Latin-1
    return r;
}
namespace {
std::vector<std::string> Lineas(const std::string& t) {
    std::vector<std::string> v;
    std::string l;
    for (size_t i = 0; i <= t.size(); ++i) {
        if (i == t.size() || t[i] == '\n' || t[i] == '\r') {
            if (i < t.size() && t[i] == '\r' && i + 1 < t.size() && t[i + 1] == '\n') ++i;
            v.push_back(l);
            l.clear();
        } else l += t[i];
    }
    return v;
}
std::vector<std::string> Parte(const std::string& l, char s) {
    std::vector<std::string> v(1);
    for (char c : l) { if (c == s) v.emplace_back(); else v.back() += c; }
    for (auto& x : v) x = Recorta(x);
    return v;
}
bool LeeAle(const std::string& t, std::vector<ColorLeido>& v, std::string& err) {
    std::vector<std::string> cab;
    std::string sec;
    int filas = 0;
    for (const auto& l : Lineas(t)) {
        const std::string r = Recorta(l);
        if (r == "Heading" || r == "Column" || r == "Data") { sec = r; continue; }
        if (r.empty()) continue;
        if (sec == "Column" && cab.empty()) cab = Parte(l, '\t');
        else if (sec == "Data" && !cab.empty()) {
            ++filas;
            const auto c = Parte(l, '\t');
            auto D = [&](const char* k) { for (size_t i = 0; i < cab.size() && i < c.size(); ++i) if (May(cab[i]) == May(k)) return c[i]; return std::string(); };
            ColorLeido x;
            if (!Sop(D("ASC_SOP"), x.cdl)) continue;
            const auto s = Numeros(D("ASC_SAT"));
            x.cdl.sat = s.size() == 1 ? s[0] : 1;
            if (!Vale(x.cdl)) continue;
            for (const char* k : {"Name", "Display Name", "Source File", "Source File Name", "Clip Name"}) if (!D(k).empty()) x.nombres.push_back(SinVideo(Base(D(k))));
            for (const char* k : {"Tape", "Camroll", "Reel Name", "Reel"}) if (x.rollo.empty()) x.rollo = SinVideo(D(k));
            x.tc = D("Start");
            v.push_back(x);
        }
    }
    if (cab.empty()) { err = "no parece un ALE"; return false; }
    if (v.empty()) { err = filas ? "sus clips no llevan CDL (la columna ASC_SOP)" : "no tiene ningún clip"; return false; }
    return true;
}
bool LeeEdl(const std::string& t, std::vector<ColorLeido>& v, std::string& err) {
    ColorLeido x;
    std::string num;
    bool hay = false;
    int eventos = 0;
    auto suelta = [&] { if (hay && Vale(x.cdl)) v.push_back(x); x = {}; hay = false; };
    for (const auto& l0 : Lineas(t)) {
        const std::string l = Recorta(l0), M = May(l);
        if (l.empty() || M.compare(0, 5, "TITLE") == 0 || M.compare(0, 3, "FCM") == 0) continue;
        if (l[0] == '*') {
            if (num.empty()) continue;
            const std::string r = Recorta(l.substr(1)), R = May(r);
            if (R.compare(0, 14, "FROM CLIP NAME") == 0) { const size_t p = r.find(':'); if (p != std::string::npos) x.nombres.insert(x.nombres.begin(), SinVideo(r.substr(p + 1))); }
            else if (R.compare(0, 11, "SOURCE FILE") == 0) { const size_t p = r.find(':'); if (p != std::string::npos) x.nombres.push_back(SinVideo(Base(r.substr(p + 1)))); }
            else if (R.compare(0, 7, "ASC_SOP") == 0) hay = Sop(r.substr(7), x.cdl);
            else if (R.compare(0, 7, "ASC_SAT") == 0) { const auto s = Numeros(r.substr(7)); if (s.size() == 1) x.cdl.sat = s[0]; }
            continue;
        }
        size_t k = 0;
        while (k < l.size() && l[k] >= '0' && l[k] <= '9') ++k;
        if (!k || k >= l.size() || l[k] != ' ') continue;
        std::vector<std::string> c;
        for (const auto& q : Parte(l, ' ')) if (!q.empty()) c.push_back(q);
        if (c.size() < 4 || c[0] == num) continue;  // la segunda línea de una transición
        suelta();
        num = c[0];
        ++eventos;
        if (May(c[1]) != "AX" && May(c[1]) != "BL") { x.rollo = SinVideo(c[1]); x.nombres.push_back(x.rollo); }
        for (const auto& q : c) if (q.size() == 11 && (q[2] == ':' || q[2] == ';')) { x.tc = q; break; }
    }
    suelta();
    if (v.empty()) { err = eventos ? "no lleva ningún CDL (las líneas ASC_SOP)" : "no parece un EDL"; return false; }
    return true;
}
bool LeeAmf(const Nx& r, const std::string& ruta, ColorLeido& x, std::string& err) {
    const Nx* id = r.Busca("clipId");
    if (id) for (const char* k : {"clipName", "file"}) if (const Nx* n = id->Hijo(k)) if (!Recorta(n->t).empty()) x.nombres.push_back(SinVideo(Base(Recorta(n->t))));
    x.amf = true;
    const Nx* p = r.Busca("pipeline");
    if (!p) { err = "el AMF no lleva ninguna cadena de color"; return false; }
    const Nx* mv = p->Busca("majorVersion");
    x.pipe = mv && atoi(mv->t.c_str()) == 1 ? Pipe::Aces13 : Pipe::Aces2;
    auto ident = [](const Nx* n) { const Nx* i = n ? n->Busca("transformId") : nullptr; return i ? Recorta(i->t) : std::string(); };
    const std::string in = ident(p->Hijo("inputTransform"));
    if (!in.empty() && (x.idt = IdtDeAmf(in)).empty()) x.nota = "no se conoce su IDT (" + Nucleo(in) + ")";
    const Nx* o = p->Hijo("outputTransform");
    std::vector<const Nx*> ids;
    if (o) o->Todos("transformId", ids);
    for (const Nx* i : ids) if (x.odt.empty()) x.odt = OdtDeAmf(Recorta(i->t));
    if (!ids.empty() && x.odt.empty()) x.nota += (x.nota.empty() ? "" : "; ") + std::string("no se conoce su ODT (") + Nucleo(Recorta(ids.back()->t)) + ")";
    for (const auto& l : p->h) {
        if (l->n != "lookTransform" || l->A("applied") == "true") continue;  // lo ya aplicado está dentro de la imagen
        Cdl c;
        if (CdlDeXml(*l, c)) {
            if (const Nx* w = l->Busca("cdlWorkingSpace")) {
                std::string e;
                std::vector<const Nx*> t;
                w->Todos("transformId", t);
                for (const Nx* q : t) e += q->t;
                if (!t.empty() && e.find("ACEScct") == std::string::npos) { x.nota += (x.nota.empty() ? "" : "; ") + std::string("su CDL no está en ACEScct"); continue; }
            }
            if (x.clf.empty()) x.cdl = Une(x.cdl, c);
            else x.nota += (x.nota.empty() ? "" : "; ") + std::string("lleva otro CDL detrás del CLF, que no se ha cargado");
        } else if (const Nx* f = l->Hijo("file")) x.clf.push_back(Carpeta(ruta) + Base(Recorta(f->t)));
        else if (Nucleo(ident(l.get())) == Nucleo(kGamaAmf)) x.gama = true;
        else x.nota += (x.nota.empty() ? "" : "; ") + std::string("lleva un look que no es ni CDL ni CLF");
    }
    return true;
}
}  // namespace

bool LeeColor(const std::string& ruta, std::vector<ColorLeido>& v, std::string& err) {
    const std::string e = Ext(ruta), t = TextoDe(LeeArchivo(ruta));
    std::vector<ColorLeido> r;
    err.clear();
    if (t.empty()) { err = "no se puede leer"; return false; }
    if (e == "ALE") { if (!LeeAle(t, r, err)) return false; }
    else if (e == "EDL") { if (!LeeEdl(t, r, err)) return false; }
    else {
        const auto x = LeeXml(t);
        if (!x) { err = "está cortado o no es un " + e; return false; }
        if (e == "AMF") { ColorLeido c; if (!LeeAmf(*x, ruta, c, err)) return false; r.push_back(c); }
        else {
            std::vector<const Nx*> cc;
            x->Todos("ColorCorrection", cc);
            const std::string b = Base(ruta), nombre = b.substr(0, b.size() - e.size() - 1);
            for (const Nx* q : cc) {
                ColorLeido c;
                if (!CdlDeXml(*q, c.cdl)) continue;
                if (!q->A("id").empty()) c.nombres.push_back(SinVideo(q->A("id")));
                if (const Nx* d = q->Busca("Description")) if (!Recorta(d->t).empty()) c.nombres.push_back(SinVideo(Recorta(d->t)));
                if (cc.size() == 1) c.nombres.push_back(SinVideo(nombre));  // un archivo por clip: muchas veces el nombre bueno es ese
                r.push_back(c);
            }
            if (r.empty()) { err = "no lleva ningún CDL que se entienda"; return false; }
        }
    }
    for (auto& c : r) { c.archivo = ruta; v.push_back(std::move(c)); }
    return true;
}

bool LeeClf(const std::string& ruta, Lut3D& l, std::string& err) {
    const std::string t = LeeArchivo(ruta);
    if (t.empty()) { err = "no está junto al AMF"; return false; }
    const auto x = LeeXml(t);
    const Nx* p = x ? x->Hijo("ProcessList") : nullptr;
    if (!p) { err = "está cortado o no es un CLF"; return false; }
    // Lo que se admite: ACES2065-1 a ACEScct, un LUT 3D y la vuelta. Es como los exporta DaVinci y como los hace este programa.
    std::vector<const Nx*> pasos;
    for (const auto& h : p->h) if (h->n == "Matrix" || h->n == "Log" || h->n == "LUT3D" || h->n == "LUT1D" || h->n == "Range" || h->n == "ASC_CDL" || h->n == "Exponent") pasos.push_back(h.get());
    auto acescct = [](const Nx* q, const char* estilo) {
        const Nx* a = q->Hijo("LogParams");
        const auto b = a ? Numeros(a->A("logSideSlope")) : std::vector<double>();
        return q->n == "Log" && q->A("style") == estilo && b.size() == 1 && std::fabs(b[0] - 1 / 17.52) < 1e-5;
    };
    if (pasos.size() != 5 || pasos[0]->n != "Matrix" || !acescct(pasos[1], "cameraLinToLog") || pasos[2]->n != "LUT3D" || !acescct(pasos[3], "cameraLogToLin") || pasos[4]->n != "Matrix") { err = "no es un LUT 3D en ACEScct"; return false; }
    const Nx* a = pasos[2]->Hijo("Array");
    const auto dim = a ? Numeros(a->A("dim")) : std::vector<double>();
    if (dim.size() != 4 || dim[0] < 2 || dim[0] > 129 || dim[1] != dim[0] || dim[2] != dim[0] || dim[3] != 3) { err = "el tamaño de su LUT no vale"; return false; }
    const int n = (int)dim[0];
    const auto v = Numeros(a->t);
    if (v.size() != (size_t)n * n * n * 3) { err = "a su LUT le faltan puntos"; return false; }
    double k = 1;
    const std::string bits = pasos[2]->A("outBitDepth");
    if (bits == "10i") k = 1023; else if (bits == "12i") k = 4095; else if (bits == "16i") k = 65535;
    l = Lut3D();
    l.size = n;
    l.title = p->A("name");
    l.rgb.resize(v.size());
    for (int r = 0; r < n; ++r) for (int g = 0; g < n; ++g) for (int b = 0; b < n; ++b) for (int c = 0; c < 3; ++c)  // en un CLF el azul va más rápido; en un .cube, el rojo
        l.rgb[((size_t)(b * n + g) * n + r) * 3 + c] = (float)(v[((size_t)(r * n + g) * n + b) * 3 + c] / k);
    return true;
}

// ------------------------------------------------------------------ de qué clip es cada uno
namespace {
bool ParteRollo(const std::string& s, char& cam, int& n) {  // «A012», «A_0012», «A012R1AB»
    if (s.size() < 2) return false;
    size_t i = s[1] == '_' ? 2 : 1;
    if (!((s[0] >= 'A' && s[0] <= 'Z')) || i >= s.size() || s[i] < '0' || s[i] > '9') return false;
    cam = s[0];
    n = atoi(s.c_str() + i);
    return true;
}
}  // namespace
bool MismoClip(const std::string& a, const std::string& b) {  // cámara, rollo y número, aunque uno lleve la cola larga y el otro no
    std::string ra, rb;
    int na, nb, ma, mb;
    char ca, cb;
    if (!ParteClip(a, ra, na) || !ParteClip(b, rb, nb) || na != nb || !ParteRollo(ra, ca, ma) || !ParteRollo(rb, cb, mb) || ca != cb || ma != mb) return false;
    auto cola = [](const std::string& s, const std::string& r) {
        size_t i = r.size();
        while (i < s.size() && (s[i] == '_' || s[i] == 'C')) ++i;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        return s.substr(i);
    };
    const std::string x = cola(a, ra), y = cola(b, rb);
    return x.empty() || y.empty() || x.compare(0, y.size(), y) == 0 || y.compare(0, x.size(), x) == 0;
}
std::vector<std::string> BuscaClip(const Proyecto& p, const std::vector<std::string>& entre, const ColorLeido& c, std::string& por, bool& seguro) {
    std::vector<const Clip*> v;
    for (const auto& k : p.clips) if (entre.empty() || std::find(entre.begin(), entre.end(), k.id) != entre.end()) v.push_back(&k);
    std::vector<std::string> r;
    seguro = true;
    for (const auto& n : c.nombres) {
        for (const Clip* k : v) if (May(k->id) == May(n)) r.push_back(k->id);
        if (!r.empty()) { por = c.amf ? "Nombre dentro del AMF" : "Nombre"; return r; }
    }
    bool conocido = false;  // el nombre dice cámara, rollo y número: si no hay ninguno así, no se busca por timecode
    for (const auto& n : c.nombres) {
        std::string ro;
        int x;
        conocido = conocido || ParteClip(May(n), ro, x);
        for (const Clip* k : v) if (MismoClip(May(n), May(k->id))) r.push_back(k->id);
        if (!r.empty()) { por = "Cámara, rollo y número"; return r; }
    }
    por.clear();
    if (conocido || c.tc.size() != 11) return r;
    char ca, cb;
    int na, nb;
    const bool rollo = ParteRollo(May(c.rollo), ca, na);
    for (const Clip* k : v) {
        const std::string tc = k->D("tc"), fin = k->D("tco");
        if (tc.size() != 11) continue;
        const long a = TcAFotogramas(tc, k->fpsTc), b = fin.size() == 11 ? TcAFotogramas(fin, k->fpsTc) : a + 1, x = TcAFotogramas(c.tc, k->fpsTc);
        if (x < a || x >= std::max(b, a + 1)) continue;
        std::string ro = k->D("reel");
        int num;
        if (ro.empty() && !ParteClip(k->id, ro, num)) continue;
        if (rollo && (!ParteRollo(May(ro), cb, nb) || ca != cb || na != nb)) continue;
        r.push_back(k->id);
    }
    seguro = rollo;
    if (!r.empty()) por = rollo ? "Rollo " + c.rollo + " y timecode" : "Solo timecode";
    return r;
}
bool IgualCdl(const Cdl& a, const Cdl& b, double tol) {
    bool ok = std::fabs(a.sat - b.sat) <= tol;
    for (int i = 0; i < 3; ++i) ok = ok && std::fabs(a.s[i] - b.s[i]) <= tol && std::fabs(a.o[i] - b.o[i]) <= tol && std::fabs(a.p[i] - b.p[i]) <= tol;
    return ok;
}
std::vector<Llegado> ReparteColor(const Proyecto& p, const std::vector<ColorLeido>& v, const std::vector<std::string>& entre, bool todo) {
    std::vector<Llegado> r;
    for (const auto& c : v) {
        Llegado l;
        l.c = c;
        bool seguro = true;
        l.posibles = BuscaClip(p, entre, c, l.por, seguro);
        if (l.posibles.empty()) l.estado = "No hay ningún clip así";
        else if (l.posibles.size() > 1) { l.estado = "Encaja con " + l.posibles[0] + " y con " + l.posibles[1]; if (l.posibles.size() > 2) l.estado = "Encaja con " + std::to_string(l.posibles.size()) + " clips"; }
        else if (!seguro) l.estado = "Solo coincide el timecode, y no dice de qué cámara es";
        else { l.clip = l.posibles[0]; l.que = Llegado::Aplicado; }
        r.push_back(l);
    }
    for (size_t i = 0; i < r.size(); ++i) {  // el mismo clip dos veces: iguales, basta con uno; distintos, que se elija
        if (r[i].clip.empty()) continue;
        for (size_t j = i + 1; j < r.size();) {
            if (r[j].clip != r[i].clip) { ++j; continue; }
            const bool igual = IgualCdl(r[i].c.cdl, r[j].c.cdl) && (r[i].c.clf == r[j].c.clf || !r[i].c.amf || !r[j].c.amf);
            if (igual && (r[i].c.amf || !r[j].c.amf)) { r.erase(r.begin() + j); continue; }
            if (igual) { r[i] = r[j]; r.erase(r.begin() + j); continue; }  // el AMF dice más
            for (auto* x : {&r[i], &r[j]}) { x->que = Llegado::Revisar; x->estado = "Llegan dos distintos"; }
            ++j;
        }
    }
    if (!todo) for (auto& l : r) if (l.que == Llegado::Aplicado) for (const auto& k : p.clips) if (k.id == l.clip && k.modificado) { l.que = Llegado::Revisar; l.estado = "Lo retocaste tú"; }
    return r;
}

// ------------------------------------------------------------------ ponerlo en el look
Mandos CdlAMandos(const Cdl& c) {  // al revés que MandosACdl, con los ajustes a cero
    Mandos g;
    for (int i = 0; i < 3; ++i) { g.lift[i] = c.o[i]; g.gain[i] = c.s[i] + c.o[i]; g.gamma[i] = 1 / c.p[i]; }
    g.sat = c.sat;
    return g;
}
void PonColor(Look& l, const ColorLeido& c, const std::vector<std::string>& luts) {
    if (c.amf) {
        if (l.p != c.pipe) PonPipeline(l, c.pipe);
        l.cdlEnAces = true;
        l.gama = c.gama;
        std::vector<NodoColor> v;
        for (const auto& n : l.nodos) if (n.t == Nodo::Idt) { v.push_back(n); break; }
        if (v.empty()) v.push_back(NodoNuevo(Nodo::Idt, kIdt[0]));
        if (!c.idt.empty()) v[0].nombre = c.idt;
        NodoColor k = NodoNuevo(Nodo::Cdl, "CDL 1");
        k.g = CdlAMandos(c.cdl);
        v.push_back(k);
        for (const auto& n : luts) v.push_back(NodoNuevo(Nodo::Lut, n));
        const bool misma = !c.odt.empty() && std::any_of(l.nodos.begin(), l.nodos.end(), [&](const NodoColor& n) { return n.EsSalida() && n.nombre == c.odt; });
        bool despues = false, puesta = misma || c.odt.empty();
        for (auto n : l.nodos) {
            if (n.EsSalida()) {
                despues = true;
                if (!puesta) { n.nombre = c.odt; puesta = true; }  // la primera salida es la del AMF, salvo que ya la tenga otra
                v.push_back(n);
            } else if (despues) v.push_back(n);  // detrás de la ODT solo va al vivo: el AMF no puede decir nada de eso
        }
        l.nodos = v;
        return;
    }
    // Solo un CDL: sustituye a los que se exportan como CDL y deja lo demás
    std::vector<bool> fuera(l.nodos.size());
    for (const auto& s : l.salidas) {
        const auto d = Destinos(l, s);
        for (size_t i = 0; i < l.nodos.size(); ++i) fuera[i] = fuera[i] || (l.nodos[i].t == Nodo::Cdl && d[i] == Destino::Cdl);
    }
    std::vector<NodoColor> v;
    bool puesto = false;
    for (size_t i = 0; i < l.nodos.size(); ++i) {
        if (!fuera[i]) { v.push_back(l.nodos[i]); continue; }
        if (puesto) continue;
        NodoColor n = l.nodos[i];
        n.g = CdlAMandos(c.cdl);
        n.salida.clear();
        v.push_back(n);
        puesto = true;
    }
    l.nodos = v;
    if (!puesto) l.nodos[AnadeNodo(l, Nodo::Cdl)].g = CdlAMandos(c.cdl);
}

// ------------------------------------------------------------------ guías de encuadre
namespace {
// JSON: lo justo para un FDL
struct Js {
    enum { Nada, Num, Txt, Lista, Objeto } que = Nada;
    double n = 0;
    std::string t;
    std::vector<std::pair<std::string, Js>> h;  // en una lista, sin nombre
    const Js* Hijo(const char* k) const { for (const auto& x : h) if (x.first == k) return &x.second; return nullptr; }
    double Numero(const char* k, double no = 0) const { const Js* x = Hijo(k); return x && x->que == Num ? x->n : no; }
    std::string Texto(const char* k) const { const Js* x = Hijo(k); return x && x->que == Txt ? x->t : ""; }
};
bool LeeJs(const std::string& s, size_t& i, Js& r, int nivel = 0) {
    auto blanco = [&] { while (i < s.size() && (unsigned char)s[i] <= ' ') ++i; };
    auto cadena = [&](std::string& o) {
        if (i >= s.size() || s[i] != '"') return false;
        for (++i; i < s.size() && s[i] != '"'; ++i) {
            if (s[i] != '\\') { o += s[i]; continue; }
            if (++i >= s.size()) return false;
            if (s[i] == 'u') {
                if (i + 4 >= s.size()) return false;
                const unsigned u = (unsigned)std::strtoul(s.substr(i + 1, 4).c_str(), nullptr, 16);
                i += 4;
                if (u < 0x80) o += (char)u;
                else if (u < 0x800) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); }
                else { o += (char)(0xE0 | u >> 12); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); }
            } else o += s[i] == 'n' ? '\n' : s[i] == 't' ? '\t' : s[i] == 'r' ? '\r' : s[i] == 'b' || s[i] == 'f' ? ' ' : s[i];
        }
        return i < s.size() && s[i++] == '"';
    };
    if (nivel > 32) return false;
    blanco();
    if (i >= s.size()) return false;
    if (s[i] == '"') { r.que = Js::Txt; return cadena(r.t); }
    if (s[i] == '{' || s[i] == '[') {
        const bool ob = s[i] == '{';
        const char fin = ob ? '}' : ']';
        r.que = ob ? Js::Objeto : Js::Lista;
        ++i;
        blanco();
        if (i < s.size() && s[i] == fin) { ++i; return true; }
        for (;;) {
            std::pair<std::string, Js> x;
            blanco();
            if (ob) { if (!cadena(x.first)) return false; blanco(); if (i >= s.size() || s[i++] != ':') return false; }
            if (!LeeJs(s, i, x.second, nivel + 1)) return false;
            r.h.push_back(std::move(x));
            blanco();
            if (i >= s.size()) return false;
            if (s[i] == fin) { ++i; return true; }
            if (s[i++] != ',') return false;
        }
    }
    for (const char* p : {"true", "false", "null"}) if (!s.compare(i, strlen(p), p)) { i += strlen(p); r.n = p[0] == 't'; return true; }
    char* f = nullptr;
    r.n = std::strtod(s.c_str() + i, &f);
    if (f == s.c_str() + i) return false;
    r.que = Js::Num;
    i = f - s.c_str();
    return true;
}
void Recuadro(std::vector<double>& v, double x, double y, double w, double h) {
    for (double n : {x, y, x + w, y, x, y + h, x + w, y + h, x, y, x, y + h, x + w, y, x + w, y + h}) v.push_back(n);
}
}  // namespace

bool LeeGuias(const std::string& ruta, std::vector<Guia>& v, std::string& err) {
    const std::string t = TextoDe(LeeArchivo(ruta)), nombre = [&] { const std::string b = Base(ruta); const size_t p = b.rfind('.'); return b.substr(0, p); }();
    std::vector<Guia> r;
    size_t i = 0;
    while (i < t.size() && (unsigned char)t[i] <= ' ') ++i;
    if (i >= t.size()) { err = "no se puede leer"; return false; }
    if (t[i] == '{') {  // FDL de la ASC: cada encuadre, en píxeles desde la esquina de su lienzo
        Js j;
        if (!LeeJs(t, i, j) || !j.Hijo("contexts")) { err = "está cortado o no es un FDL"; return false; }
        std::map<std::string, std::string> intencion;
        if (const Js* q = j.Hijo("framing_intents")) for (const auto& x : q->h) intencion[x.second.Texto("id")] = x.second.Texto("label");
        size_t lienzos = 0;
        for (const auto& c : j.Hijo("contexts")->h) if (const Js* q = c.second.Hijo("canvases")) lienzos += q->h.size();
        for (const auto& c : j.Hijo("contexts")->h) {
            const Js* q = c.second.Hijo("canvases");
            if (!q) continue;
            for (const auto& z : q->h) {
                const Js *d = z.second.Hijo("dimensions"), *e = z.second.Hijo("framing_decisions");
                const double w = d ? d->Numero("width") : 0, h = d ? d->Numero("height") : 0;
                if (!(w > 0) || !(h > 0) || !e) continue;
                for (const auto& f : e->h) {
                    const Js *a = f.second.Hijo("anchor_point"), *b = f.second.Hijo("dimensions");
                    if (!b || !(b->Numero("width") > 0) || !(b->Numero("height") > 0)) continue;
                    Guia g;
                    g.nombre = f.second.Texto("label");
                    if (g.nombre.empty()) g.nombre = intencion[f.second.Texto("framing_intent_id")];
                    if (g.nombre.empty()) g.nombre = nombre;
                    if (lienzos > 1 && !z.second.Texto("label").empty()) g.nombre += " · " + z.second.Texto("label");
                    g.lienzo = w * std::max(.1, z.second.Numero("anamorphic_squeeze", 1)) / h;
                    Recuadro(g.lineas, (a ? a->Numero("x") : 0) / w, (a ? a->Numero("y") : 0) / h, b->Numero("width") / w, b->Numero("height") / h);
                    r.push_back(g);
                }
            }
        }
        if (r.empty()) { err = "no lleva ningún encuadre"; return false; }
    } else {  // XML de ARRI: líneas sueltas, cada borde medido desde su lado de la imagen, de 0 a 1
        const auto x = LeeXml(t);
        const Nx* f = x ? x->Busca("framelines") : nullptr;
        if (!f) { err = x ? "no es un XML de guías de ARRI" : "está cortado o no es un XML"; return false; }
        std::vector<const Nx*> l;
        f->Todos("line", l);
        Guia g;
        g.nombre = nombre;
        for (const Nx* n : l) {
            double b[4];
            bool hay[4];
            const char* k[] = {"left", "top", "right", "bottom"};
            for (int q = 0; q < 4; ++q) {
                const Nx* h = n->Hijo(k[q]);
                const auto num = h ? Numeros(h->t) : std::vector<double>();
                hay[q] = !num.empty() && num[0] >= 0 && num[0] <= 1;
                b[q] = hay[q] ? num[0] : 0;
            }
            if (hay[0] && hay[2] && hay[1] != hay[3]) { const double y = hay[1] ? b[1] : 1 - b[3]; for (double q : {b[0], y, 1 - b[2], y}) g.lineas.push_back(q); }
            else if (hay[1] && hay[3] && hay[0] != hay[2]) { const double q0 = hay[0] ? b[0] : 1 - b[2]; for (double q : {q0, b[1], q0, 1 - b[3]}) g.lineas.push_back(q); }
        }
        if (g.lineas.empty()) { err = "no lleva ninguna línea que se entienda"; return false; }
        if (const Nx* c = f->Busca("camera")) {
            const Nx *w = c->Hijo("hres"), *h = c->Hijo("vres");
            const auto a = w ? Numeros(w->t) : std::vector<double>(), b = h ? Numeros(h->t) : std::vector<double>();
            if (!a.empty() && !b.empty() && a[0] > 0 && b[0] > 0) g.lienzo = a[0] / b[0];
        }
        r.push_back(g);
    }
    v = r;
    return true;
}
