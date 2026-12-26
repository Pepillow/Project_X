#include "Exportar.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <map>
#include <random>
#include <set>

#include "Carpeta.h"
#include "Guardado.h"
#include "Importar.h"
#include "Platform.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "terceros/stb_image_write.h"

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
std::string Rollo(const Clip& c) { std::string r; int n; return ParteClip(c.Nombre(), r, n) ? r : c.D("reel").empty() ? c.Nombre().substr(0, 4) : c.D("reel"); }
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
    return r.empty() ? Limpia(c.Nombre(), o.sep) : r;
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
        snprintf(b, sizeof(b), "%03d  %s V     C        %s %s %s %s  \r\n", ++n, c->Nombre().c_str(), FotogramasATc(a, fps).c_str(), FotogramasATc(a + dur, fps).c_str(),
                 FotogramasATc(rec[fps], fps).c_str(), FotogramasATc(rec[fps] + dur, fps).c_str());
        s += b;
        s += "*ASC_SOP (" + Tres(k.s) + ")(" + Tres(k.o) + ")(" + Tres(k.p) + ")\r\n*ASC_SAT " + Numero(k.sat) + "\r\n* FROM CLIP NAME: " + c->Nombre() + ExtensionDe(*c) + "\r\n\r\n";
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
        std::vector<std::string> f = {c->Nombre() + ExtensionDe(*c), c->Nombre(), c->etiqueta >= 0 ? p.etiquetas[c->etiqueta].davinci : "", c->bandera ? "Red" : ""};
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

bool PideClf(const Look& l, const std::string& salida) {
    for (Destino d : Destinos(l, salida)) if (d == Destino::Amf) return true;
    return false;
}
std::vector<PasoColor> PasosClf(const Look& l, const std::string& salida, const std::function<int(const std::string&)>& id) {
    Look q = l;
    q.nodos.clear();
    const auto d = Destinos(l, salida);
    for (int i : Secuencia(l, salida)) if (d[i] == Destino::Amf) q.nodos.push_back(l.nodos[i]);
    return PasosDe(q, salida, 0, id);
}
std::string PuedeAmf(const Clip& c, const std::string& salida) {
    if (!c.look.Aces()) return "sin ACES no lleva AMF";
    const NodoColor *o = NodoDeSalida(c.look, salida), *in = nullptr;
    for (const auto& n : c.look.nodos) if (n.t == Nodo::Idt) in = &n;
    if (!o || !AmfDeOdt(o->nombre)) return "la ODT " + (o ? o->nombre : std::string()) + " no está en la lista de la Academia";
    if (!in || !AmfDeIdt(in->nombre, c.look.p)) return "la IDT " + (in ? in->nombre : std::string()) + " no está en la lista de la Academia";
    return "";
}
std::string TextoAmf(const Clip& c, const std::string& salida, std::string& nota, const std::string& clf, const Original* original) {
    nota = PuedeAmf(c, salida);
    if (nota.empty() && clf.empty() && PideClf(c.look, salida)) nota = "lleva curvas o LUT, y hace falta su CLF";
    if (!nota.empty()) return "";
    const NodoColor *o = NodoDeSalida(c.look, salida), *in = nullptr;
    for (const auto& n : c.look.nodos)
        if (n.t == Nodo::Idt) in = &n;
    char fecha[32];
    const time_t t = time(nullptr);
    strftime(fecha, sizeof(fecha), "%Y-%m-%dT%H:%M:%SZ", gmtime(&t));
    const bool v1 = c.look.p == Pipe::Aces13;
    const std::string f = fecha, T = v1 ? "urn:ampas:aces:transformId:v1.5:" : "urn:ampas:aces:transformId:v2.0:", n = Xml(original ? original->nombre : c.Nombre());
    const std::string cct[2] = {v1 ? "ACEScsc.Academy.ACES_to_ACEScct.a1.0.3" : "CSC.Academy.ACES_to_ACEScct.a2.v1", v1 ? "ACEScsc.Academy.ACEScct_to_ACES.a1.0.3" : "CSC.Academy.ACEScct_to_ACES.a2.v1"};
    auto info = [&](const std::string& i) {
        return i + "<aces:dateTime>\n" + i + "  <aces:creationDateTime>" + f + "</aces:creationDateTime>\n" + i + "  <aces:modificationDateTime>" + f +
               "</aces:modificationDateTime>\n" + i + "</aces:dateTime>\n" + i + "<aces:uuid>" + Uuid() + "</aces:uuid>\n";
    };
    const Cdl k = CdlDelClip(c.look, salida);
    const std::string odt = AmfDeOdt(o->nombre);
    // En ACES 1.3, las ODT de SDR van detrás de la RRT; las de HDR ya la llevan dentro
    const std::string sal = odt.compare(0, 4, "ODT.") ? "      <aces:transformId>" + T + odt + "</aces:transformId>\n"
        : "      <aces:referenceRenderingTransform>\n        <aces:transformId>" + T + "RRT.a1.0.3</aces:transformId>\n      </aces:referenceRenderingTransform>\n"
          "      <aces:outputDeviceTransform>\n        <aces:transformId>" + T + odt + "</aces:transformId>\n      </aces:outputDeviceTransform>\n";
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<aces:acesMetadataFile xmlns:aces=\"urn:ampas:aces:amf:v2.0\" xmlns:cdl=\"urn:ASC:CDL:v1.01\" version=\"2.0\">\n"
           "  <aces:amfInfo>\n    <aces:description>" + Xml(c.look.nombre) + "</aces:description>\n" + info("    ") + "  </aces:amfInfo>\n  <aces:clipId>\n    <aces:clipName>" + n +
           "</aces:clipName>\n    <aces:file>" + n + (original ? Xml(original->ext) : ExtensionDe(c)) + "</aces:file>\n  </aces:clipId>\n  <aces:pipeline>\n    <aces:pipelineInfo>\n" + info("      ") +
           "      <aces:systemVersion>\n        <aces:majorVersion>" + (v1 ? "1" : "2") + "</aces:majorVersion>\n        <aces:minorVersion>" + (v1 ? "3" : "0") + "</aces:minorVersion>\n        <aces:patchVersion>0</aces:patchVersion>\n"
           "      </aces:systemVersion>\n    </aces:pipelineInfo>\n    <aces:inputTransform applied=\"false\">\n      <aces:transformId>" + T + AmfDeIdt(in->nombre, c.look.p) + "</aces:transformId>\n"
           "    </aces:inputTransform>\n" +
           (c.look.Comprime() ? "    <aces:lookTransform applied=\"false\">\n      <aces:description>Reference Gamut Compression</aces:description>\n      <aces:transformId>" + T + kGamaAmf + "</aces:transformId>\n    </aces:lookTransform>\n" : std::string()) +
           "    <aces:lookTransform applied=\"false\">\n      <aces:description>CDL</aces:description>\n      <aces:cdlWorkingSpace>\n        <aces:toCdlWorkingSpace>\n"
           "          <aces:transformId>" + T + cct[0] + "</aces:transformId>\n        </aces:toCdlWorkingSpace>\n        <aces:fromCdlWorkingSpace>\n"
           "          <aces:transformId>" + T + cct[1] + "</aces:transformId>\n        </aces:fromCdlWorkingSpace>\n      </aces:cdlWorkingSpace>\n"
           "      <cdl:ASC_SOP>\n        <cdl:Slope>" + Tres(k.s) + "</cdl:Slope>\n        <cdl:Offset>" + Tres(k.o) + "</cdl:Offset>\n        <cdl:Power>" + Tres(k.p) +
           "</cdl:Power>\n      </cdl:ASC_SOP>\n      <cdl:ASC_SAT>\n        <cdl:Saturation>" + Numero(k.sat) + "</cdl:Saturation>\n      </cdl:ASC_SAT>\n    </aces:lookTransform>\n" +
           (clf.empty() ? std::string() : "    <aces:lookTransform applied=\"false\">\n      <aces:description>LUT</aces:description>\n      <aces:file>" + Xml(clf) + "</aces:file>\n    </aces:lookTransform>\n") +
           "    <aces:outputTransform applied=\"false\">\n" + sal + "    </aces:outputTransform>\n"
           "  </aces:pipeline>\n</aces:acesMetadataFile>\n";
}
std::string TextoClf(const Lut3D& l, const std::string& nombre) {  // la misma forma que se probó con DaVinci
    const std::string log = "<LogParams base=\"2\" linSideSlope=\"1\" linSideOffset=\"0\" logSideSlope=\"0.0570776255707763\" logSideOffset=\"0.554794520547945\" linSideBreak=\"0.0078125\" />";
    const std::string bits = " inBitDepth=\"32f\" outBitDepth=\"32f\"";
    const int n = l.size;
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<ProcessList compCLFversion=\"3\" xmlns=\"urn:AMPAS:CLF:v3.0\" id=\"" + Uuid().substr(9) + "\" name=\"" + Xml(nombre) + "\">\n"
        "    <Description>Look en ACEScct, " + std::to_string(n) + " puntos</Description>\n    <InputDescriptor>ACES2065-1</InputDescriptor>\n    <OutputDescriptor>ACES2065-1</OutputDescriptor>\n"
        "    <Matrix" + bits + ">\n        <Array dim=\"3 3\">\n1.45143931614567 -0.23651074689374 -0.214928569251925\n-0.0765537733960206 1.17622969983357 -0.0996759264375522\n0.00831614842569772 -0.00603244979102103 0.997716301365323\n        </Array>\n    </Matrix>\n"
        "    <Log" + bits + " style=\"cameraLinToLog\">\n        " + log + "\n    </Log>\n    <LUT3D" + bits + " interpolation=\"tetrahedral\">\n        <Array dim=\"" + std::to_string(n) + " " + std::to_string(n) + " " + std::to_string(n) + " 3\">\n";
    s.reserve(s.size() + l.rgb.size() * 10 + 2000);
    char b[64];
    for (int r = 0; r < n; ++r) for (int g = 0; g < n; ++g) for (int z = 0; z < n; ++z) for (int c = 0; c < 3; ++c) {  // en un CLF el azul va más rápido; en un .cube, el rojo
        const double x = l.rgb[((size_t)(z * n + g) * n + r) * 3 + c];
        const long long k = std::llround(std::fabs(x) * 1e7);
        snprintf(b, sizeof(b), "%s%lld.%07lld%c", x < 0 && k ? "-" : "", k / 10000000, k % 10000000, c < 2 ? ' ' : '\n');
        s += b;
    }
    return s + "        </Array>\n    </LUT3D>\n    <Log" + bits + " style=\"cameraLogToLin\">\n        " + log + "\n    </Log>\n    <Matrix" + bits + ">\n        <Array dim=\"3 3\">\n"
        "0.695452241357452 0.140678696470294 0.163869062172254\n0.0447945633720377 0.859671118456422 0.0955343181715404\n-0.00552588255811354 0.00402521030597866 1.00150067225213\n        </Array>\n    </Matrix>\n</ProcessList>\n";
}
std::string TextoAle(const Proyecto& p, const std::vector<const Clip*>& v, int fps) {
    const std::pair<const char*, const char*> col[] = {{"Scene", "sc"}, {"Shot", "sh"}, {"Take", "tk"}, {"Camera", "cam"}, {"Shoot Day", "d"}, {"Location", "loc"}, {"Comments", "com"}, {"ISO", "ei"}, {"White Point", "wb"}, {"Lens", "lens"}, {"T-Stop", "stop"}, {"Filter", "filt"}, {"Look", "look"}, {"LUT", "lut"}, {"ODT", "odt"}};
    std::string s = "Heading\r\nFIELD_DELIM\tTABS\r\nVIDEO_FORMAT\t1080\r\nAUDIO_FORMAT\t48khz\r\nFPS\t" + std::to_string(fps) + "\r\n\r\nColumn\r\nName\tTracks\tStart\tEnd\tTape\tSource File\tASC_SOP\tASC_SAT";
    for (const auto& c : col) s += std::string("\t") + c.first;
    s += "\r\n\r\nData\r\n";
    for (const Clip* c : v) {
        const Cdl k = CdlDelClip(c->look, c->look.salidas[0]);
        s += c->Nombre() + "\tV\t" + c->D("tc") + "\t" + c->D("tco") + "\t" + c->Nombre() + "\t" + c->Nombre() + ExtensionDe(*c) + "\t(" + Tres(k.s) + ")(" + Tres(k.o) + ")(" + Tres(k.p) + ")\t" + Numero(k.sat);
        for (const auto& x : col) {
            std::string t = p.Valor(*c, x.second);
            if (t == "—") t.clear();
            for (char& q : t) if (q == '\t' || q == '\r' || q == '\n') q = ' ';
            s += "\t" + t;
        }
        s += "\r\n";
    }
    return s;
}
std::string Jpg(const Imagen8& im, int calidad) {
    std::string r;
    stbi_write_jpg_to_func([](void* c, void* d, int n) { ((std::string*)c)->append((const char*)d, n); }, &r, im.w, im.h, 3, im.rgb.data(), calidad);
    return r;
}

std::string Png(const Imagen8& im) {
    std::string r;
    stbi_write_png_to_func([](void* c, void* d, int n) { ((std::string*)c)->append((const char*)d, n); }, &r, im.w, im.h, 3, im.rgb.data(), im.w * 3);
    return r;
}
std::string Tiff16(const ImagenF& im) {  // RGB de 16 bits, sin comprimir
    std::string r = "II";
    auto p2 = [&](unsigned v) { r += (char)(v & 255); r += (char)(v >> 8 & 255); };
    auto p4 = [&](unsigned v) { p2(v & 0xFFFF); p2(v >> 16); };
    const unsigned bytes = (unsigned)im.w * im.h * 6, tras = 8 + bytes;
    p2(42);
    p4(tras + 6);
    r.reserve(tras + 200);
    for (float x : im.rgb) p2((unsigned)std::lround(std::clamp(x, 0.f, 1.f) * 65535));
    p2(16); p2(16); p2(16);
    auto t = [&](unsigned id, unsigned tipo, unsigned n, unsigned v) { p2(id); p2(tipo); p4(n); if (tipo == 3 && n == 1) { p2(v); p2(0); } else p4(v); };
    p2(11);
    t(256, 4, 1, im.w); t(257, 4, 1, im.h); t(258, 3, 3, tras); t(259, 3, 1, 1); t(262, 3, 1, 2); t(273, 4, 1, 8); t(274, 3, 1, 1); t(277, 3, 1, 3); t(278, 4, 1, im.h); t(279, 4, 1, bytes); t(284, 3, 1, 1);
    p4(0);
    return r;
}
void Recorta(ImagenF& im, const Zona& z) {
    if (!z.Hay() || im.w < 4 || im.h < 4) return;
    const int x = std::clamp((int)std::lround(z.x * im.w), 0, im.w - 2), y = std::clamp((int)std::lround(z.y * im.h), 0, im.h - 2);
    const int w = std::clamp((int)std::lround(z.w * im.w) & ~1, 2, im.w - x), h = std::clamp((int)std::lround(z.h * im.h) & ~1, 2, im.h - y);
    std::vector<float> r;
    r.reserve((size_t)w * h * 3);
    for (int j = y; j < y + h; ++j) r.insert(r.end(), im.rgb.begin() + ((size_t)j * im.w + x) * 3, im.rgb.begin() + ((size_t)j * im.w + x + w) * 3);
    im = {w, h, std::move(r)};
}
Imagen8 A8(const ImagenF& im) {
    Imagen8 r;
    r.w = im.w; r.h = im.h;
    r.rgb.resize(im.rgb.size());
    for (size_t i = 0; i < im.rgb.size(); ++i) r.rgb[i] = (unsigned char)std::lround(std::clamp(im.rgb[i], 0.f, 1.f) * 255);
    return r;
}

std::vector<std::pair<const Clip*, Marca>> MarcasDe(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesMarcas& o) {
    auto numero = [](const Clip& c) { const std::string t = c.D("tk"); return !t.empty() && t.find_first_not_of("0123456789") == std::string::npos ? atoi(t.c_str()) : -1; };
    std::vector<std::pair<const Clip*, Marca>> r;
    for (const Clip* c : v) {
        if (o.clips == 1) {  // la última toma de su plano y su cámara, aunque no esté entre los elegidos
            const int n = numero(*c);
            bool ultima = n >= 0 && !c->falso && !c->ensayo;
            for (const auto& q : p.clips) {
                if (!ultima) break;
                if (&q == c || q.falso || q.ensayo || q.Cam() != c->Cam() || numero(q) <= n) continue;
                bool mismo = true;
                for (const char* k : {"d", "sc", "sh"}) mismo = mismo && q.D(k) == c->D(k);
                ultima = !mismo;
            }
            if (!ultima) continue;
        }
        if (o.clips == 2 && !c->bandera) continue;
        if (o.clips > 2 && c->etiqueta != o.clips - 3) continue;
        for (const auto& m : c->marcas) {
            if (o.marcas == 1 ? m.et >= 0 : o.marcas > 1 && m.et != o.marcas - 2) continue;
            r.push_back({c, m});
        }
    }
    return r;
}
std::vector<Archivo> PreparaMarcas(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesMarcas& o, const Cocina* k) {
    std::vector<Archivo> r;
    std::set<std::string> usados;
    const char* ext[] = {".jpg", ".png", ".tif"};
    for (const auto& x : MarcasDe(p, v, o)) {
        const Clip* c = x.first;
        const double t = x.second.t;
        std::string tc = TcMas(c->D("tc"), std::lround(t * c->fpsTc), c->fpsTc), base = Limpia(c->Nombre(), "_");
        if (tc.size() == 11) { tc[2] = 'h'; tc[5] = 'm'; tc[8] = 's'; base += "_" + tc; }
        if (o.nombre == 1) {
            std::string a;
            for (const char* q : {"sc", "sh", "tk"}) { const std::string s = p.Valor(*c, q), l = s == "—" ? "" : Limpia(s, "_"); if (!l.empty()) a += l + "_"; }
            base = a + base;
        }
        for (int log = 0; log < 2; ++log) {
            if (o.imagen != 2 && o.imagen != log) continue;
            const std::string b = base + (log ? "_log" : "");
            std::string n = b + ext[o.formato];
            for (int i = 2; !usados.insert(n).second; ++i) n = b + "_" + std::to_string(i) + ext[o.formato];
            r.push_back({n, "", [k, c, t, log, menu = o.menu, f = o.formato](std::string& d, std::string& err) {
                ImagenF im;
                if (!k->foto(*c, t, log == 1, menu ? Zona() : c->zona, im, err)) return false;
                d = f == 0 ? Jpg(A8(im), 95) : f == 1 ? Png(A8(im)) : Tiff16(im);
                return true;
            }, ""});
        }
    }
    return r;
}

namespace {
double Azar(const std::string& id) { std::mt19937 g((unsigned)std::hash<std::string>{}(id)); return .1 + .8 * (g() / 4294967296.0); }  // del mismo clip, siempre el mismo cuadro
double Momento(const Clip& c, int cual) {  // segundo del clip
    const double a = std::max(0.0, c.desde), b = c.hasta > a ? c.hasta : std::max(a, c.Dur());
    return cual == 1 ? a : a + (b - a) * (cual == 2 ? Azar(c.id) : .5);
}
const char* kSalidaDe(const Look& l, bool hdr) {  // la primera salida SDR (o HDR), y si no hay, la primera
    for (const auto& s : l.salidas) if ((SalidaCorta(NodoDeSalida(l, s)).find("HDR") != std::string::npos) == hdr) return s.c_str();
    return l.salidas[0].c_str();
}
}  // namespace

std::vector<Archivo> PreparaExportar(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesExportar& pedido, std::vector<std::string>& notas, const Cocina* k, bool nombres) {
    std::vector<Archivo> r;
    std::vector<const Clip*> conOriginal;  // un ensayo no tiene original de cámara: no va en lo que se casa con ellos
    for (const Clip* c : v) if (!c->ensayo) conOriginal.push_back(c);
    if (conOriginal.size() < v.size() && (pedido.cdl || pedido.amf || pedido.edl || pedido.csv || pedido.ale || pedido.davinci)) notas.push_back(std::to_string(v.size() - conOriginal.size()) + (v.size() - conOriginal.size() == 1 ? " ensayo se queda fuera: no tiene original de cámara" : " ensayos se quedan fuera: no tienen original de cámara"));
    std::set<std::string> usados;
    auto pon = [&](const std::string& base, const std::string& ext, std::string d, std::function<bool(std::string&, std::string&)> haz = nullptr) {  // los repetidos se numeran
        std::string n = base + ext;
        for (int i = 2; !usados.insert(n).second; ++i) n = base + "_" + std::to_string(i) + ext;
        r.push_back({n, std::move(d), std::move(haz), ""});
        return n;
    };
    std::vector<std::pair<std::string, Cdl>> todos;
    std::map<std::string, int> por, van;
    std::map<std::string, std::string> clfs;  // los que hacen lo mismo comparten CLF
    auto clave = [](const std::vector<PasoColor>& ps) {
        std::string s;
        for (const auto& x : ps) {
            s += std::to_string((int)x.tipo) + "," + std::to_string(x.lut) + "," + Num(x.escala);
            for (int i = 0; i < 3; ++i) s += "," + Num(x.cdl.s[i]) + "," + Num(x.cdl.o[i]) + "," + Num(x.cdl.p[i]);
            s += "," + Num(x.cdl.sat);
            if (x.tabla) for (float f : *x.tabla) s.append((const char*)&f, sizeof(f));
        }
        return s;
    };
    auto hazClf = [k](const Look& l, const std::string& s, const std::string& nombre) {
        return [k, l, s, nombre](std::string& d, std::string& err) {
            const auto ps = PasosClf(l, s, k->id);
            Lut3D x;
            if (ps.size() == 1 && ps[0].tipo == PasoColor::Lut) {  // un LUT solo: sus puntos, sin pasarlo por ningún sitio
                for (const auto& n : l.nodos) if (n.t == Nodo::Lut && k->id(n.nombre) == ps[0].lut && k->cargado(n.nombre, x)) break;
                bool cubo = x.size > 1;
                for (int i = 0; i < 3; ++i) cubo = cubo && x.domainMin[i] == 0 && x.domainMax[i] == 1;
                if (!cubo) x = Lut3D();
            }
            if (!x.size) {
                Lut3D g;
                if (!k->lut(ps, 33, x, err) || !k->lut(ps, 65, g, err)) return false;
                double mx = 0, sm = 0;  // ¿bastan 33 puntos? Se mira lo que se equivocan donde el de 65 tiene los suyos
                size_t cu = 0;
                for (int b = 1; b < 65; b += 6) for (int gg = 1; gg < 65; gg += 6) for (int rr = 1; rr < 65; rr += 6) {
                    const float in[3] = {rr / 64.f, gg / 64.f, b / 64.f};
                    float sal[3];
                    ApplyLut(x, in, sal);
                    for (int c = 0; c < 3; ++c, ++cu) { const double e = std::fabs(sal[c] - g.rgb[((size_t)(b * 65 + gg) * 65 + rr) * 3 + c]) * 1023; mx = std::max(mx, e); sm += e; }
                }
                if (mx > 2 || sm / cu > .25) x = std::move(g);
            }
            d = TextoClf(x, nombre);
            return true;
        };
    };
    for (const Clip* c : v) {
        OpcionesExportar o = pedido;
        if (c->ensayo) o.cdl = o.amf = o.davinci = false;
        const std::string b = NombreArchivo(p, *c, o);
        const bool varios = c->look.salidas.size() > 1;
        auto cola = [&](const std::string& s) { return varios ? "_" + Limpia(SalidaCorta(NodoDeSalida(c->look, s)), "_") : std::string(); };
        if (o.cdl) {
            const int n = NumCdls(c->look);
            for (int i = 0; i < n; ++i) {
                const std::string s = c->look.salidas[i], suf = n > 1 ? cola(s) : "";
                const std::pair<std::string, Cdl> x(c->Nombre() + suf, CdlDelClip(c->look, s));
                if (o.cdlTipo == 2) todos.push_back(x);
                else pon(b + suf, o.cdlTipo == 1 ? ".cc" : ".cdl", nombres ? "" : TextoCdl({x}, o.cdlTipo));
            }
        }
        if (o.amf)
            for (const auto& s : c->look.salidas) {
                std::string nota = PuedeAmf(*c, s), clf;
                if (nota.empty() && PideClf(c->look, s)) {
                    if (!k) nota = "lleva curvas o LUT";
                    else {
                        const auto ps = PasosClf(c->look, s, k->id);
                        const std::string cl = clave(ps);
                        if (!clfs.count(cl)) {
                            std::string n = Limpia(ps.size() == 1 && ps[0].tipo == PasoColor::Lut ? p.Valor(*c, "lut") : c->look.nombre, "_");
                            if (n.empty()) n = b;
                            const size_t i = r.size();
                            clfs[cl] = pon(n, ".clf", "", nullptr);
                            r[i].haz = hazClf(c->look, s, n);
                        }
                        clf = clfs[cl];
                    }
                }
                if (!nota.empty()) { ++por[nota]; continue; }
                pon(b + cola(s), ".amf", nombres ? "" : TextoAmf(*c, s, nota, clf));
            }
        if (o.lut)
            for (const auto& s : c->look.salidas) {
                const int n = o.lutTipo == 0 ? 65 : o.lutTipo == 1 ? 33 : 17;
                if (!k) continue;
                const std::string nom = b + cola(s);
                pon(nom, ".cube", "", [k, l = c->look, s, n, nom](std::string& d, std::string& err) {
                    Lut3D x;
                    if (!k->lut(PasosDe(l, s, 0, k->id), n, x, err)) return false;
                    d = CubeText(x, nom);
                    return true;
                });
            }
        if (o.imagen && k) {
            if (c->archivo.empty()) ++van["sin vídeo: se quedan sin imagen de referencia"];
            else pon(b, ".jpg", "", [k, c, t = Momento(*c, o.imagenTipo)](std::string& d, std::string& err) {
                Imagen8 im;
                if (!k->cuadro(*c, t, 1920, false, im, err)) return false;
                d = Jpg(im);
                return true;
            });
        }
        if (o.davinci && k) {
            const auto i = k->originales.find(c->id);
            const std::string s = kSalidaDe(c->look, k->davinciSalida == 1), nota = PuedeAmf(*c, s);
            if (i == k->originales.end()) ++van["sin encontrar su original"];
            else if (!nota.empty()) ++por[nota];
            else {
                const Original& q = i->second;
                const std::string ruta = q.dir + "/" + q.nombre, clf = PideClf(c->look, s) ? q.nombre + ".clf" : "";
                if (!clf.empty()) r.push_back({ruta + ".clf", "", hazClf(c->look, s, q.nombre), c->id});
                std::string nada;
                r.push_back({ruta + ".amf", nombres ? "" : TextoAmf(*c, s, nada, clf, &q), nullptr, c->id});
            }
        }
    }
    const OpcionesExportar& o = pedido;
    const std::string base = Limpia(p.nombre, "_");
    if (!todos.empty()) pon(base, ".ccc", nombres ? "" : TextoCdl(todos, 2));
    if (o.edl) {
        std::map<std::string, std::vector<const Clip*>> g;
        for (const Clip* c : conOriginal) g[o.edlTipo ? base : c->D("reel").empty() ? Rollo(*c) : c->D("reel")].push_back(c);
        for (auto& x : g) {
            std::stable_sort(x.second.begin(), x.second.end(), [](const Clip* a, const Clip* b) { return a->D("tc") < b->D("tc"); });
            pon(x.first, ".edl", nombres ? "" : TextoEdl(x.first, x.second));
        }
    }
    if (o.ale) {  // un ALE lleva una sola base de tiempo
        std::map<int, std::vector<const Clip*>> g;
        for (const Clip* c : conOriginal) g[c->fpsTc].push_back(c);
        for (const auto& x : g) pon(base + (g.size() > 1 ? "_" + std::to_string(x.first) + "fps" : ""), ".ale", nombres ? "" : TextoAle(p, x.second, x.first));
    }
    if (o.csv && !conOriginal.empty()) pon(base + "_metadatos", ".csv", nombres ? "" : TextoCsv(p, conOriginal));
    if (o.informe && k && !v.empty()) pon(base + "_informe", ".pdf", "", [&p, v, k](std::string& d, std::string&) { d = InformePdf(p, v, k); return true; });
    for (const auto& x : por) notas.push_back(std::to_string(x.second) + " AMF sin crear: " + x.first);
    for (const auto& x : van) notas.push_back(std::to_string(x.second) + (x.second == 1 ? " clip " : " clips ") + x.first);
    return r;
}

bool EscribeUno(const Archivo& a, const std::string& carpeta, std::string& err) {
    std::string d;
    if (a.haz && !a.haz(d, err)) { err = a.nombre + ": " + (err.empty() ? "no se ha podido hacer" : err); return false; }
    if (!a.haz) d = a.datos;
    const std::string ruta = a.clip.empty() ? carpeta + "/" + a.nombre : a.nombre;
    if (LeeArchivo(ruta) == d) return true;  // ya está, igual
    FILE* f = plat::OpenFile(ruta, "wb");
    if (!f) { err = "no se puede escribir " + ruta; return false; }
    const bool ok = fwrite(d.data(), 1, d.size(), f) == d.size();
    if (fclose(f) != 0 || !ok) { err = "no se ha podido escribir " + ruta; return false; }
    return true;
}
bool EscribeExportar(const std::vector<Archivo>& v, const std::string& carpeta, std::string& err) {
    carpeta::CreaTodas(carpeta);
    for (const auto& a : v) if (!EscribeUno(a, carpeta, err)) return false;
    return true;
}
