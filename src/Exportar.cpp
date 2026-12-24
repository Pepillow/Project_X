#include "Exportar.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <map>
#include <random>
#include <set>

#include "Platform.h"

std::string Numero(double v) {
    if (std::fabs(v) < 5e-7) v = 0;
    const bool neg = v < 0;
    const long long n = std::llround(std::fabs(v) * 1000000);
    char b[48];
    snprintf(b, sizeof(b), "%s%lld.%06lld", neg ? "-" : "", n / 1000000, n % 1000000);
    return b;
}

namespace {
std::string Xml(const std::string& s) {
    std::string r;
    for (char c : s) r += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
    return r;
}
std::string Tres(const double v[3]) { return Numero(v[0]) + " " + Numero(v[1]) + " " + Numero(v[2]); }
std::string Uuid() {
    static std::mt19937_64 g{std::random_device{}() ^ ((uint64_t)std::random_device{}() << 32)};
    uint64_t a = g(), b = g();
    a = (a & ~0xF000ULL) | 0x4000ULL;
    b = (b & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;
    char s[64];
    snprintf(s, sizeof(s), "urn:uuid:%08x-%04x-%04x-%04x-%012llx", (unsigned)(a >> 32), (unsigned)(a >> 16 & 0xFFFF), (unsigned)(a & 0xFFFF), (unsigned)(b >> 48),
             (unsigned long long)(b & 0xFFFFFFFFFFFFULL));
    return s;
}
std::string Rollo(const Clip& c) { std::string r; int n; return ParteClip(c.id, r, n) ? r : c.id.substr(0, 4); }
std::string Limpia(const std::string& v, const std::string& sep) {
    std::string r;
    for (size_t i = 0; i < v.size(); ++i) {
        const char c = v[i];
        if (std::string("\\/:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) continue;
        if (c == ' ') { if (sep == " " && !r.empty() && r.back() != ' ') r += ' '; continue; }
        r += c;
    }
    const std::string punto = "·";
    for (size_t k; (k = r.find(punto)) != std::string::npos;) r.replace(k, punto.size(), "-");
    while (!r.empty() && (r.back() == '.' || r.back() == ' ')) r.pop_back();
    return r;
}
}  // namespace

std::string ExtensionDe(const Clip& c) {
    const size_t d = c.archivo.find_last_of('.'), s = c.archivo.find_last_of("/\\");
    if (d == std::string::npos || (s != std::string::npos && d < s)) return ".mxf";
    return c.archivo.substr(d);
}

std::string NombreArchivo(const Proyecto& p, const Clip& c, const OpcionesExportar& o) {
    std::string r;
    for (const auto& x : o.piezas) {
        std::string v;
        if (x.first == "txt") v = x.second;
        else if (x.first == "p") v = c.look.p == Pipe::Aces2 ? "ACES2.0" : c.look.p == Pipe::Aces13 ? "ACES1.3" : "CDL";
        else if (x.first == "proy") v = p.nombre;
        else if (x.first == "fecha") {
            char b[16];
            const time_t t = time(nullptr);
            strftime(b, sizeof(b), "%Y%m%d", localtime(&t));
            v = b;
        } else v = p.Valor(c, x.first);
        if (v == "—" || (x.first == "et" && c.etiqueta < 0)) continue;
        v = Limpia(v, o.sep);
        if (!v.empty()) r += (r.empty() ? "" : o.sep) + v;
    }
    return r.empty() ? Limpia(c.id, o.sep) : r;
}

std::string TextoCdl(const std::vector<std::pair<std::string, Cdl>>& v, int tipo) {
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    auto cc = [&](const std::pair<std::string, Cdl>& x, const std::string& in, const std::string& ns) {
        s += in + "<ColorCorrection id=\"" + Xml(x.first) + "\"" + ns + ">\n" + in + "    <SOPNode>\n" + in + "        <Description>" + Xml(x.first) + "</Description>\n" +
             in + "        <Slope>" + Tres(x.second.s) + "</Slope>\n" + in + "        <Offset>" + Tres(x.second.o) + "</Offset>\n" + in + "        <Power>" +
             Tres(x.second.p) + "</Power>\n" + in + "    </SOPNode>\n" + in + "    <SatNode>\n" + in + "        <Saturation>" + Numero(x.second.sat) +
             "</Saturation>\n" + in + "    </SatNode>\n" + in + "</ColorCorrection>\n";
    };
    const std::string ns = " xmlns=\"urn:ASC:CDL:v1.01\"";
    if (tipo == 1) { for (const auto& x : v) cc(x, "", ns); return s; }
    if (tipo == 2) {
        s += "<ColorCorrectionCollection" + ns + ">\n";
        for (const auto& x : v) cc(x, "    ", "");
        return s + "</ColorCorrectionCollection>\n";
    }
    s += "<ColorDecisionList" + ns + ">\n    <ColorDecision>\n";
    for (const auto& x : v) cc(x, "        ", "");
    return s + "    </ColorDecision>\n</ColorDecisionList>\n";
}

std::string TextoEdl(const std::string& titulo, const std::vector<const Clip*>& v) {
    std::string s = "TITLE: " + titulo + "\r\nFCM: NON-DROP FRAME\r\n\r\n";
    int n = 0;
    std::map<int, long> rec;
    for (const Clip* c : v) {
        const int fps = c->fpsTc;
        if (!rec.count(fps)) rec[fps] = 3600L * fps;
        const long a = TcAFotogramas(c->D("tc"), fps), dur = std::max(1L, TcAFotogramas(c->D("tco"), fps) - a);
        const Cdl k = CdlDelClip(c->look, c->look.salidas[0]);
        char b[256];
        snprintf(b, sizeof(b), "%03d  %s V     C        %s %s %s %s  \r\n", ++n, c->id.c_str(), FotogramasATc(a, fps).c_str(), FotogramasATc(a + dur, fps).c_str(),
                 FotogramasATc(rec[fps], fps).c_str(), FotogramasATc(rec[fps] + dur, fps).c_str());
        s += b;
        s += "*ASC_SOP (" + Tres(k.s) + ")(" + Tres(k.o) + ")(" + Tres(k.p) + ")\r\n*ASC_SAT " + Numero(k.sat) + "\r\n* FROM CLIP NAME: " + c->id + ExtensionDe(*c) + "\r\n\r\n";
        rec[fps] += dur;
    }
    return s;
}

std::string TextoCsv(const Proyecto& p, const std::vector<const Clip*>& v) {
    std::string s = "File Name,Reel Name,Clip Color,Flags,Rating,Shoot Day,Scene,Shot,Take,Environment,Day / Night,Location,Unit Name,Series #,Episode #,Comments,Start TC,End TC,Production Name,Production Company,"
                    "Producer,Director,Assistant Director,DOP,Camera Operator,Focus Puller,Camera Assistant,Key Grip,Digital Technician,Data Wrangler,Sound Mixer,Script Supervisor,Colorist,"
                    "Look,LUT,ODT,Filtros,Etiqueta\r\n";
    auto celda = [](std::string x) {
        if (x == "—") x.clear();
        if (x.find_first_of(",\"\r\n") == std::string::npos) return x;
        std::string r = "\"";
        for (char c : x) r += c == '"' ? "\"\"" : std::string(1, c);
        return r + "\"";
    };
    for (const Clip* c : v) {
        std::vector<std::string> f = {c->id + ExtensionDe(*c), c->id, c->etiqueta >= 0 ? p.etiquetas[c->etiqueta].davinci : "", c->bandera ? "Red" : ""};
        for (const char* k : {"val", "d", "sc", "sh", "tk", "ie", "dn", "loc", "uni", "temp", "ep", "com"}) f.push_back(p.Valor(*c, k));
        f.push_back(c->D("tc"));
        f.push_back(c->D("tco"));
        f.push_back(p.nombre);
        for (const char* k : {"prod", "pror", "dir", "ayd", "dop", "ope", "foq", "aux", "maq", "dit", "dm", "son", "scr", "col", "look", "lut", "odt", "filt"}) f.push_back(p.Valor(*c, k));
        f.push_back(c->etiqueta >= 0 ? p.etiquetas[c->etiqueta].nombre : "");
        bool pri = true;
        for (const auto& x : f) { s += (pri ? "" : ",") + celda(x); pri = false; }
        s += "\r\n";
    }
    std::string r = "\xFF\xFE";  // UTF-16 little endian con BOM
    auto pon = [&](unsigned u) { r += (char)(u & 255); r += (char)(u >> 8); };
    for (size_t i = 0; i < s.size();) {
        const unsigned char a = (unsigned char)s[i];
        const int n = a < 0x80 ? 1 : a < 0xE0 ? 2 : a < 0xF0 ? 3 : 4;
        unsigned u = n == 1 ? a : a & (0xFF >> (n + 1));
        for (int k = 1; k < n && i + k < s.size(); ++k) u = u << 6 | ((unsigned char)s[i + k] & 63);
        i += n;
        if (u >= 0x10000) { u -= 0x10000; pon(0xD800 + (u >> 10)); pon(0xDC00 + (u & 1023)); }
        else pon(u);
    }
    return r;
}

std::string TextoAmf(const Clip& c, const std::string& salida, std::string& nota) {
    // Solo las que tienen identificador comprobado en la lista oficial de la Academia
    static const std::map<std::string, std::string> odt = {
        {"2.0 · SDR 100 nits · Rec 709", "Rec709-D65_100nit_in_Rec709-D65_BT1886"}, {"2.0 · HDR 500 nits · P3-D65", "P3-D65_500nit_in_P3-D65_ST2084"},
        {"2.0 · HDR 1000 nits · P3-D65", "P3-D65_1000nit_in_P3-D65_ST2084"}, {"2.0 · HDR 2000 nits · P3-D65", "P3-D65_2000nit_in_P3-D65_ST2084"},
        {"2.0 · HDR 4000 nits · P3-D65", "P3-D65_4000nit_in_P3-D65_ST2084"}, {"2.0 · HDR 1000 nits · Rec 2020", "Rec2100-D65_1000nit_in_Rec2100-D65_ST2084"},
        {"2.0 · HDR 4000 nits · Rec 2020", "Rec2100-D65_4000nit_in_Rec2100-D65_ST2084"}, {"2.0 · Cine HDR 108 nits · P3-D65", "P3-D65_108nit_in_P3-D65_ST2084"}};
    nota.clear();
    if (!c.look.Aces()) { nota = "sin ACES no lleva AMF"; return ""; }
    const NodoColor *o = NodoDeSalida(c.look, salida), *in = nullptr;
    for (const auto& n : c.look.nodos)
        if (n.t == Nodo::Idt) in = &n;
    if (!o || !odt.count(o->nombre)) { nota = "esa ODT aún no se puede llevar en un AMF"; return ""; }
    if (!in || in->nombre != "ARRI LogC4") { nota = "de momento solo hay AMF para ARRI LogC4"; return ""; }
    for (Destino d : Destinos(c.look, salida))
        if (d == Destino::Amf) { nota = "lleva curvas o LUT, que aún no se exportan como CLF"; return ""; }
    char fecha[32];
    const time_t t = time(nullptr);
    strftime(fecha, sizeof(fecha), "%Y-%m-%dT%H:%M:%SZ", gmtime(&t));
    const std::string f = fecha, T = "urn:ampas:aces:transformId:v2.0:", n = Xml(c.id);
    auto info = [&](const std::string& i) {
        return i + "<aces:dateTime>\n" + i + "  <aces:creationDateTime>" + f + "</aces:creationDateTime>\n" + i + "  <aces:modificationDateTime>" + f +
               "</aces:modificationDateTime>\n" + i + "</aces:dateTime>\n" + i + "<aces:uuid>" + Uuid() + "</aces:uuid>\n";
    };
    const Cdl k = CdlDelClip(c.look, salida);
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<aces:acesMetadataFile xmlns:aces=\"urn:ampas:aces:amf:v2.0\" xmlns:cdl=\"urn:ASC:CDL:v1.01\" version=\"2.0\">\n"
           "  <aces:amfInfo>\n    <aces:description>" + Xml(c.look.nombre) + "</aces:description>\n" + info("    ") + "  </aces:amfInfo>\n  <aces:clipId>\n    <aces:clipName>" + n +
           "</aces:clipName>\n    <aces:file>" + n + ExtensionDe(c) + "</aces:file>\n  </aces:clipId>\n  <aces:pipeline>\n    <aces:pipelineInfo>\n" + info("      ") +
           "      <aces:systemVersion>\n        <aces:majorVersion>2</aces:majorVersion>\n        <aces:minorVersion>0</aces:minorVersion>\n        <aces:patchVersion>0</aces:patchVersion>\n"
           "      </aces:systemVersion>\n    </aces:pipelineInfo>\n    <aces:inputTransform applied=\"false\">\n      <aces:transformId>" + T + "CSC.Arri.LogC4_to_ACES.a2.v1</aces:transformId>\n"
           "    </aces:inputTransform>\n    <aces:lookTransform applied=\"false\">\n      <aces:description>CDL</aces:description>\n      <aces:cdlWorkingSpace>\n        <aces:toCdlWorkingSpace>\n"
           "          <aces:transformId>" + T + "CSC.Academy.ACES_to_ACEScct.a2.v1</aces:transformId>\n        </aces:toCdlWorkingSpace>\n        <aces:fromCdlWorkingSpace>\n"
           "          <aces:transformId>" + T + "CSC.Academy.ACEScct_to_ACES.a2.v1</aces:transformId>\n        </aces:fromCdlWorkingSpace>\n      </aces:cdlWorkingSpace>\n"
           "      <cdl:ASC_SOP>\n        <cdl:Slope>" + Tres(k.s) + "</cdl:Slope>\n        <cdl:Offset>" + Tres(k.o) + "</cdl:Offset>\n        <cdl:Power>" + Tres(k.p) +
           "</cdl:Power>\n      </cdl:ASC_SOP>\n      <cdl:ASC_SAT>\n        <cdl:Saturation>" + Numero(k.sat) + "</cdl:Saturation>\n      </cdl:ASC_SAT>\n    </aces:lookTransform>\n"
           "    <aces:outputTransform applied=\"false\">\n      <aces:transformId>" + T + "Output.Academy." + odt.at(o->nombre) + ".a2.v1</aces:transformId>\n    </aces:outputTransform>\n"
           "  </aces:pipeline>\n</aces:acesMetadataFile>\n";
}

std::vector<Archivo> PreparaExportar(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesExportar& o, std::vector<std::string>& notas) {
    std::vector<Archivo> r;
    std::set<std::string> usados;
    auto pon = [&](const std::string& base, const std::string& ext, const std::string& d) {  // los repetidos se numeran
        std::string n = base + ext;
        for (int k = 2; !usados.insert(n).second; ++k) n = base + "_" + std::to_string(k) + ext;
        r.push_back({n, d});
    };
    std::vector<std::pair<std::string, Cdl>> todos;
    std::map<std::string, int> por;
    for (const Clip* c : v) {
        const std::string b = NombreArchivo(p, *c, o);
        const bool varios = c->look.salidas.size() > 1;
        if (o.cdl) {
            const int n = NumCdls(c->look);
            for (int i = 0; i < n; ++i) {
                const std::string s = c->look.salidas[i], suf = n > 1 ? "_" + Limpia(SalidaCorta(NodoDeSalida(c->look, s)), "_") : "";
                const std::pair<std::string, Cdl> x(c->id + suf, CdlDelClip(c->look, s));
                if (o.cdlTipo == 2) todos.push_back(x);
                else pon(b + suf, o.cdlTipo == 1 ? ".cc" : ".cdl", TextoCdl({x}, o.cdlTipo));
            }
        }
        if (o.amf)
            for (const auto& s : c->look.salidas) {
                std::string nota;
                const std::string t = TextoAmf(*c, s, nota);
                if (t.empty()) ++por[nota];
                else pon(b + (varios ? "_" + Limpia(SalidaCorta(NodoDeSalida(c->look, s)), "_") : ""), ".amf", t);
            }
    }
    const std::string base = Limpia(p.nombre, "_");
    if (!todos.empty()) pon(base, ".ccc", TextoCdl(todos, 2));
    if (o.edl) {
        std::map<std::string, std::vector<const Clip*>> g;
        for (const Clip* c : v) g[o.edlTipo ? base : c->D("reel").empty() ? Rollo(*c) : c->D("reel")].push_back(c);
        for (auto& x : g) {
            std::stable_sort(x.second.begin(), x.second.end(), [](const Clip* a, const Clip* b) { return a->D("tc") < b->D("tc"); });
            pon(x.first, ".edl", TextoEdl(x.first, x.second));
        }
    }
    if (o.csv) pon(base + "_metadatos", ".csv", TextoCsv(p, v));
    for (const auto& x : por) notas.push_back(std::to_string(x.second) + " AMF sin crear: " + x.first);
    return r;
}

bool EscribeExportar(const std::vector<Archivo>& v, const std::string& carpeta, std::string& err) {
    for (size_t i = 1; i <= carpeta.size(); ++i)  // crea las carpetas que falten
        if (i == carpeta.size() || carpeta[i] == '/' || carpeta[i] == '\\') plat::MakeDir(carpeta.substr(0, i));
    for (const auto& a : v) {
        FILE* f = plat::OpenFile(carpeta + "/" + a.nombre, "wb");
        if (!f) { err = "no se puede escribir en " + carpeta; return false; }
        const bool ok = fwrite(a.datos.data(), 1, a.datos.size(), f) == a.datos.size();
        if (fclose(f) != 0 || !ok) { err = "no se ha podido escribir " + a.nombre; return false; }
    }
    return true;
}
