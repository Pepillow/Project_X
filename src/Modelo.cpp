#include "Modelo.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

const char* kLutArri = "ARRI LogC4 → Rec 709";
const std::vector<std::string> kIdt = {"ARRI LogC4", "ARRI LogC3 (EI 800)", "Sony S-Log3 · S-Gamut3.Cine", "Sony S-Log3 · S-Gamut3",
    "Sony VENICE S-Log3 · S-Gamut3.Cine", "Sony VENICE S-Log3 · S-Gamut3", "RED Log3G10 · RWG", "Canon Log 2 · Cinema Gamut",
    "Canon Log 3 · Cinema Gamut", "Panasonic V-Log · V-Gamut", "Blackmagic Film Gen 5", "DaVinci Intermediate", "DJI D-Log · D-Gamut", "Apple Log"};
const std::vector<std::string> kOdt2 = {"2.0 · SDR 100 nits · Rec 709", "2.0 · SDR 100 nits · P3-D65", "2.0 · HDR 500 nits · P3-D65",
    "2.0 · HDR 1000 nits · P3-D65", "2.0 · HDR 2000 nits · P3-D65", "2.0 · HDR 4000 nits · P3-D65", "2.0 · HDR 1000 nits · Rec 2020",
    "2.0 · HDR 4000 nits · Rec 2020", "2.0 · Cine HDR 108 nits · P3-D65"};
const std::vector<std::string> kOdt1 = {"1.3 · SDR vídeo · Rec 709", "1.3 · SDR vídeo · P3 limitado", "1.3 · SDR cine · P3-D65",
    "1.3 · SDR cine · P3-DCI", "1.3 · HDR 1000 nits · P3", "1.3 · HDR 2000 nits · P3", "1.3 · HDR 4000 nits · P3",
    "1.3 · HDR 1000 nits · Rec 2020", "1.3 · Cine HDR 108 nits · P3"};

namespace {
const std::map<std::string, std::vector<double>>& Hue0() {
    static const std::vector<double> z(6, 0.0);
    static const std::map<std::string, std::vector<double>> m = {{"hh", z}, {"hs", z}, {"hl", z}, {"ls", z}, {"ss", z}};
    return m;
}
const std::map<std::string, std::vector<double>>& Curva0() {
    static const std::vector<double> z(5, 0.0);
    static const std::map<std::string, std::vector<double>> m = {{"m", z}, {"r", z}, {"g", z}, {"b", z}};
    return m;
}
bool Hdr(const std::string& s) { return s.find("HDR") != std::string::npos; }
}  // namespace

bool Mandos::Cero() const {
    const Mandos z;
    bool ok = exp == 0 && con == 1 && temp == 0 && tinte == 0 && sat == 1;
    for (int i = 0; i < 3; ++i) ok = ok && gain[i] == z.gain[i] && lift[i] == z.lift[i] && gamma[i] == z.gamma[i];
    return ok;
}

const char* PipeNombre(Pipe p) { return p == Pipe::Aces2 ? "ACES 2.0" : p == Pipe::Aces13 ? "ACES 1.3" : "Sin ACES"; }

NodoColor NodoNuevo(Nodo t, const std::string& nombre) {
    NodoColor n;
    n.t = t;
    n.nombre = nombre;
    if (t == Nodo::Hue) n.c = Hue0();
    if (t == Nodo::Curvas) n.c = Curva0();
    return n;
}

std::vector<int> Secuencia(const Look& l, const std::string& sal) {
    std::vector<int> r;
    for (int i = 0; i < (int)l.nodos.size(); ++i)
        if (l.nodos[i].salida.empty() || l.nodos[i].salida == sal) r.push_back(i);
    return r;
}

// El CDL del clip junta los nodos CDL hasta la primera curva o LUT
std::vector<Destino> Destinos(const Look& l, const std::string& sal) {
    std::vector<Destino> r(l.nodos.size(), Destino::Nada);
    bool cadena = true, antes = true;
    for (int i : Secuencia(l, sal)) {
        const NodoColor& n = l.nodos[i];
        if (n.t == Nodo::Idt) continue;
        if (n.EsSalida()) { antes = false; continue; }
        if (n.t != Nodo::Cdl) cadena = false;
        r[i] = n.t == Nodo::Cdl && cadena && antes ? Destino::Cdl : antes && l.Aces() ? Destino::Amf : Destino::SoloLut;
    }
    return r;
}

// Los ajustes son x·a + b antes del LGG: slope = a·(gain − lift), offset = b·(gain − lift) + lift, power = 1/gamma
Cdl MandosACdl(const Mandos& g, bool aces) {
    const double paso = aces ? 1 / 17.52 : 928.0 / 1023 / 14, piv = aces ? 0.4136 : 0.2784;
    const double wb[3] = {0.05 * g.temp, -0.05 * g.tinte, -0.05 * g.temp};
    Cdl c;
    for (int i = 0; i < 3; ++i) {
        const double b = piv * (1 - g.con) + g.exp * paso + wb[i], s = g.gain[i] - g.lift[i];
        c.s[i] = s * g.con;
        c.o[i] = s * b + g.lift[i];
        c.p[i] = 1 / std::max(0.05, g.gamma[i]);
    }
    c.sat = g.sat;
    return c;
}

// Decidido en el diseño: S = S·s, O = O·s + o, P = P·p, Sat = Sat·sat. La imagen se calcula con el CDL ya unido.
Cdl Une(const Cdl& a, const Cdl& b) {
    Cdl r;
    for (int i = 0; i < 3; ++i) {
        r.s[i] = a.s[i] * b.s[i];
        r.o[i] = a.o[i] * b.s[i] + b.o[i];
        r.p[i] = a.p[i] * b.p[i];
    }
    r.sat = a.sat * b.sat;
    return r;
}

Cdl CdlDelClip(const Look& l, const std::string& sal) {
    const auto d = Destinos(l, sal);
    Cdl r;
    for (int i : Secuencia(l, sal))
        if (d[i] == Destino::Cdl) r = Une(r, MandosACdl(l.nodos[i].g, l.Aces()));
    return r;
}

int NumCdls(const Look& l) {
    std::set<std::string> v;
    for (const auto& s : l.salidas) {
        const auto d = Destinos(l, s);
        std::string k;
        for (size_t i = 0; i < d.size(); ++i)
            if (d[i] == Destino::Cdl) k += std::to_string(i) + ",";
        v.insert(k);
    }
    return v.size() > 1 ? (int)l.salidas.size() : 1;
}

const NodoColor* NodoDeSalida(const Look& l, const std::string& sal) {
    for (const auto& n : l.nodos)
        if (n.EsSalida() && n.salida == sal) return &n;
    return nullptr;
}

std::string SalidaCorta(const NodoColor* n) {
    if (!n) return "";
    if (n->t == Nodo::Lut) return Hdr(n->nombre) ? "HDR" : "SDR";
    std::string r = Hdr(n->nombre) ? "HDR" : "SDR";
    const size_t k = n->nombre.find(" nits");
    if (Hdr(n->nombre) && k != std::string::npos) r += n->nombre.substr(n->nombre.rfind(' ', k - 1), k - n->nombre.rfind(' ', k - 1));
    const size_t u = n->nombre.rfind(" · ");
    return u == std::string::npos ? r : r + n->nombre.substr(u);
}

// Un nodo común queda antes de todas las ODT o detrás de todas; con una sola salida, ninguno es de una sola.
Look Ordena(const Look& l, const std::string& sal) {
    Look r = l;
    std::vector<NodoColor> n = l.nodos;
    if (l.salidas.size() <= 1)
        for (auto& x : n)
            if (!x.EsSalida()) x.salida.clear();
    int mio = -1, pri = -1, ult = -1;
    for (int i = 0; i < (int)n.size(); ++i)
        if (n[i].EsSalida()) {
            if (pri < 0) pri = i;
            ult = i;
            if (n[i].salida == sal) mio = i;
        }
    if (mio >= 0) {
        std::vector<NodoColor> a, antes, entre, desp, fin;
        for (int i = 0; i < (int)n.size(); ++i) {
            const bool suelto = n[i].salida.empty() && i > pri && i < ult;
            if (i < pri) a.push_back(n[i]);
            else if (i > ult) fin.push_back(n[i]);
            else if (suelto) (i < mio ? antes : desp).push_back(n[i]);
            else entre.push_back(n[i]);
        }
        n = a;
        for (auto* v : {&antes, &entre, &desp, &fin}) n.insert(n.end(), v->begin(), v->end());
    }
    r.nodos = n;
    return r;
}

void PonPipeline(Look& l, Pipe p) {
    std::vector<NodoColor> v;
    if (p != Pipe::Log && !l.Aces()) v.push_back(NodoNuevo(Nodo::Idt, kIdt[0]));
    for (NodoColor n : l.nodos) {
        const bool hdr = Hdr(SalidaCorta(&n));
        if (p == Pipe::Log && n.t == Nodo::Idt) continue;
        if (n.EsSalida()) {
            const std::string s = n.salida;
            if (p == Pipe::Log) { n = NodoNuevo(Nodo::Lut, hdr ? "ARRI LogC4 → HDR PQ" : kLutArri); n.principal = true; }
            else n = NodoNuevo(Nodo::Odt, p == Pipe::Aces2 ? kOdt2[hdr ? 3 : 0] : kOdt1[hdr ? 4 : 0]);
            n.salida = s;
        }
        v.push_back(n);
    }
    l.p = p;
    l.nodos = v;
}

int AnadeNodo(Look& l, Nodo t) {
    int j = (int)l.nodos.size(), cdls = 0;
    for (int i = (int)l.nodos.size() - 1; i >= 0; --i) {
        if (l.nodos[i].EsSalida()) j = i;
        if (l.nodos[i].t == Nodo::Cdl) ++cdls;
    }
    if (t == Nodo::Cdl) {  // con los demás CDL, para que se una a ellos
        const auto d = Destinos(l, l.salidas[0]);
        j = 0;
        for (int i = 0; i < (int)l.nodos.size(); ++i)
            if (d[i] == Destino::Cdl || l.nodos[i].t == Nodo::Idt) j = i + 1;
    }
    l.nodos.insert(l.nodos.begin() + j, NodoNuevo(t, t == Nodo::Cdl ? "CDL " + std::to_string(cdls + 1) : ""));
    return j;
}

namespace {
constexpr const char* kMarca = "\x01";
int QuitaMarca(Look& l) {
    for (int i = 0; i < (int)l.nodos.size(); ++i)
        if (l.nodos[i].c.erase(kMarca)) return i;
    return 0;
}
}  // namespace

int MueveNodo(Look& l, const std::string& sal, int de, int a) {
    if (de < 0 || a < 0 || de == a || de >= (int)l.nodos.size() || a >= (int)l.nodos.size() || l.nodos[de].t == Nodo::Idt) return de;
    const auto v = Secuencia(l, sal);
    const bool baja = std::find(v.begin(), v.end(), de) < std::find(v.begin(), v.end(), a);
    NodoColor x = l.nodos[de];
    x.c[kMarca] = {};
    const bool trasIdt = l.nodos[a].t == Nodo::Idt;
    l.nodos.erase(l.nodos.begin() + de);
    int pos = a - (de < a ? 1 : 0);
    if (baja || trasIdt) ++pos;
    l.nodos.insert(l.nodos.begin() + pos, x);
    l = Ordena(l, sal);
    return QuitaMarca(l);
}

int NodoEnSalida(Look& l, int nodo, const std::string& sal, const std::string& activa) {
    l.nodos[nodo].salida = sal;
    l.nodos[nodo].c[kMarca] = {};
    l = Ordena(l, sal.empty() ? activa : sal);
    return QuitaMarca(l);
}

std::string AnadeSalida(Look& l) {
    int k = 2;
    auto usada = [&](const std::string& s) { return std::find(l.salidas.begin(), l.salidas.end(), s) != l.salidas.end(); };
    while (usada("s" + std::to_string(k))) ++k;
    const std::string id = "s" + std::to_string(k);
    NodoColor n = l.Aces() ? NodoNuevo(Nodo::Odt, l.p == Pipe::Aces13 ? kOdt1[4] : kOdt2[3]) : NodoNuevo(Nodo::Lut, "ARRI LogC4 → HDR PQ");
    n.principal = !l.Aces();
    n.salida = id;
    l.salidas.push_back(id);
    l.nodos.push_back(n);
    return id;
}

bool IgualLook(const Look& a, const Look& b) {
    if (a.p != b.p || a.salidas != b.salidas || a.nodos.size() != b.nodos.size()) return false;
    for (size_t i = 0; i < a.nodos.size(); ++i) {
        const NodoColor &x = a.nodos[i], &y = b.nodos[i];
        const Mandos &g = x.g, &h = y.g;
        if (x.t != y.t || x.salida != y.salida || x.c != y.c || (x.t != Nodo::Cdl && x.nombre != y.nombre)) return false;
        if (g.exp != h.exp || g.con != h.con || g.temp != h.temp || g.tinte != h.tinte || g.sat != h.sat) return false;
        for (int k = 0; k < 3; ++k) if (g.gain[k] != h.gain[k] || g.lift[k] != h.lift[k] || g.gamma[k] != h.gamma[k]) return false;
    }
    return true;
}

void QuitaSalida(Look& l, const std::string& sal) {
    if (l.salidas.size() < 2) return;
    l.salidas.erase(std::remove(l.salidas.begin(), l.salidas.end(), sal), l.salidas.end());
    l.nodos.erase(std::remove_if(l.nodos.begin(), l.nodos.end(), [&](const NodoColor& n) { return n.salida == sal; }), l.nodos.end());
    l = Ordena(l, l.salidas[0]);
}

void ResetColor(Look& l) {
    for (auto& n : l.nodos) {
        if (n.t == Nodo::Cdl) n.g = Mandos();
        if (n.t == Nodo::Hue) n.c = Hue0();
        if (n.t == Nodo::Curvas) n.c = Curva0();
    }
}

bool TieneCurvasOLut(const Look& l) {
    for (Destino d : Destinos(l, l.salidas[0]))
        if (d == Destino::Amf || d == Destino::SoloLut) return true;
    return false;
}

// ------------------------------------------------------------------ campos y clips
const std::vector<Campo> kCampos = {{"th", "Thumbnail", false}, {"ban", "Bandera", false}, {"et", "Etiqueta", false}, {"sc", "Escena", true},
    {"sh", "Plano", true}, {"tk", "Toma", true}, {"cam", "Cámara", false}, {"clip", "Clip", false}, {"reel", "Rollo", false}, {"d", "Día", true},
    {"tc", "TC entrada", false}, {"tco", "TC salida", false}, {"dur", "Duración", false}, {"ei", "EI", true}, {"wb", "Balance", false},
    {"tint", "Tinte", false}, {"obt", "Obturador", false}, {"fps", "FPS sensor", false}, {"nd", "ND", false}, {"lens", "Lente", true},
    {"focal", "Distancia focal", false}, {"stop", "Diafragma", false}, {"foco", "Distancia de foco", false}, {"filt", "Filtros", true},
    {"tilt", "Tilt", false}, {"roll", "Roll", false}, {"mod", "Modelo de cámara", false}, {"serie", "Número de serie", false},
    {"res", "Resolución", false}, {"codec", "Códec", false}, {"lut", "LUT", false}, {"odt", "ODT", false}, {"look", "Look", false},
    {"com", "Comentario", true}, {"val", "Valoración", true}, {"temp", "Temporada", true}, {"ep", "Episodio", true}, {"uni", "Unidad", true},
    {"loc", "Localización", true}, {"ie", "Int/Ext", true}, {"dn", "Día/Noche", true}, {"dir", "Dirección", true},
    {"dop", "Dirección de foto", true}, {"dit", "DIT", true}, {"prod", "Productora", true}, {"pror", "Producción", true}, {"ayd", "Ayte. de dirección", true},
    {"ope", "Operador", true}, {"foq", "Foquista", true}, {"aux", "Auxiliar de cámara", true}, {"maq", "Maquinista", true}, {"son", "Sonido", true},
    {"scr", "Script", true}, {"dm", "Data manager", true}, {"col", "Colorista", true}};
const std::vector<std::string> kPuestos = {"dir", "ayd", "pror", "dop", "ope", "foq", "aux", "maq", "dit", "dm", "son", "scr", "col"};

const std::vector<std::pair<std::string, unsigned>> kColoresDaVinci = {{"Red", 0xd8433c}, {"Orange", 0xe8752a}, {"Apricot", 0xf2a65a}, {"Yellow", 0xe0b93a}, {"Lime", 0x9cc13c},
    {"Olive", 0x6f8a2e}, {"Green", 0x4a9a4f}, {"Teal", 0x2f9c95}, {"Navy", 0x2f5f9c}, {"Blue", 0x5b8fd0}, {"Purple", 0x9b6fc0}, {"Violet", 0xc065a8}, {"Pink", 0xe58fb0},
    {"Tan", 0xc2b08a}, {"Beige", 0xc4a27c}, {"Brown", 0x93622f}, {"Chocolate", 0x7a5a44}};
unsigned ColorDaVinci(const std::string& n) {
    for (const auto& c : kColoresDaVinci) if (c.first == n) return c.second;
    return 0x7d848a;
}

const Campo* BuscaCampo(const std::string& id) {
    for (const auto& c : kCampos)
        if (id == c.id) return &c;
    return nullptr;
}

std::vector<std::string> Proyecto::CamposFicha() const {
    std::vector<std::string> r = {"prod", "uni", "temp", "ep"};
    r.insert(r.end(), equipo.begin(), equipo.end());
    return r;
}
int Proyecto::FaltaFicha() const {
    int n = 0;
    for (const auto& c : clips)
        for (const auto& k : CamposFicha()) {
            auto i = claqueta.find(k);
            if (i != claqueta.end() && !i->second.empty() && c.D(k).empty()) { ++n; break; }
        }
    return n;
}
void Proyecto::PonFicha() {
    for (auto& c : clips)
        for (const auto& k : CamposFicha())
            if (c.D(k).empty() && !claqueta[k].empty()) c.d[k] = claqueta[k];
}
std::string Proyecto::TextoFicha() const {
    std::string s = "nombre\t" + nombre + "\nlogo\t" + logo + "\nequipo\t";
    for (const auto& k : equipo) s += k + " ";
    s += "\n";
    for (const auto& k : CamposFicha()) { auto i = claqueta.find(k); if (i != claqueta.end()) s += k + "\t" + i->second + "\n"; }
    return s;
}
void Proyecto::LeeFicha(const std::string& t) {
    for (size_t a = 0; a < t.size();) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        const std::string l = t.substr(a, b - a);
        a = b + 1;
        const size_t p = l.find('\t');
        if (p == std::string::npos) continue;
        const std::string k = l.substr(0, p), v = l.substr(p + 1);
        if (k == "nombre") { if (!v.empty()) nombre = v; }
        else if (k == "logo") logo = v;
        else if (k == "equipo") {
            equipo.clear();
            for (size_t i = 0, j; (j = v.find(' ', i)) != std::string::npos; i = j + 1) {
                const std::string q = v.substr(i, j - i);
                if (std::find(kPuestos.begin(), kPuestos.end(), q) != kPuestos.end() && std::find(equipo.begin(), equipo.end(), q) == equipo.end()) equipo.push_back(q);
            }
        } else if (BuscaCampo(k)) claqueta[k] = v;
    }
}

Clip* Proyecto::Busca(const std::string& id) {
    for (auto& c : clips)
        if (c.id == id) return &c;
    return nullptr;
}

std::string Proyecto::Valor(const Clip& c, const std::string& k) const {
    if (k == "look") return c.look.nombre;
    if (k == "et") return c.etiqueta >= 0 && c.etiqueta < (int)etiquetas.size() ? etiquetas[c.etiqueta].nombre : "Sin etiqueta";
    if (k == "ban") return c.bandera ? "Con bandera" : "Sin bandera";
    if (k == "clip") return c.id;
    if (k == "lut") {
        std::string r;
        for (int i : Secuencia(c.look, c.look.salidas[0]))
            if (c.look.nodos[i].t == Nodo::Lut) r += (r.empty() ? "" : " + ") + (c.look.nodos[i].nombre.empty() ? std::string("Sin elegir") : c.look.nodos[i].nombre);
        return r.empty() ? c.D("lutcam").empty() ? "—" : c.D("lutcam") : r;
    }
    if (k == "odt") {
        const NodoColor* n = NodoDeSalida(c.look, c.look.salidas[0]);
        return n && n->t == Nodo::Odt ? n->nombre.substr(n->nombre.find(" · ") + 4) : "—";
    }
    if (c.falso && (k == "sc" || k == "sh" || k == "tk")) {
        const int r = k == "tk" ? reglaFalso.toma : reglaFalso.escena;
        if (r == 0) return "—";
        if (r == 1) return "";
    }
    const std::string v = c.D(k);
    return v.empty() ? "—" : v;
}

std::string EtiquetaNivel(const std::string& k, const std::string& v) {
    const Campo* c = BuscaCampo(k);
    const std::string n = c ? c->nombre : k;
    if (v == "—" || v.empty()) {
        std::string m = n;
        if (!m.empty() && m[0] >= 'A' && m[0] <= 'Z') m[0] = (char)(m[0] + 32);
        return "Sin " + m;
    }
    static const std::set<std::string> con = {"d", "sc", "sh", "tk", "cam", "ei", "nd", "reel", "ep", "temp", "val"};
    return con.count(k) ? n + " " + v : v;
}

bool ContieneTexto(const std::string& t, const std::string& q) {
    auto baja = [](std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; };
    return baja(t).find(baja(q)) != std::string::npos;
}

bool Proyecto::Cumple(const Clip& c, const Filtro& f) const {
    if (f.valor.empty()) return true;
    const std::string v = Valor(c, f.campo);
    return f.op == 2 ? ContieneTexto(v, f.valor) : f.op == 1 ? v != f.valor : v == f.valor;
}

namespace {
std::vector<std::string> Parte(const std::string& s) {
    std::vector<std::string> r;
    size_t a = 0;
    for (size_t b; (b = s.find('\x1f', a)) != std::string::npos; a = b + 1) r.push_back(s.substr(a, b - a));
    r.push_back(s.substr(a));
    return r;
}
}  // namespace

const Grupo* Proyecto::GrupoDe(const std::string& ruta) const {
    const std::string id = Parte(ruta)[0];
    for (const auto& g : grupos)
        if (g.id == id) return &g;
    return grupos.empty() ? nullptr : &grupos[0];
}

std::vector<int> Proyecto::DeRuta(const std::string& ruta) const {
    std::vector<int> r;
    const Grupo* g = GrupoDe(ruta);
    if (!g) return r;
    const auto p = Parte(ruta);
    for (int i = 0; i < (int)clips.size(); ++i) {
        bool ok = Cumple(clips[i], g->f);
        for (size_t k = 1; ok && k < p.size() && k - 1 < g->niveles.size(); ++k) ok = Valor(clips[i], g->niveles[k - 1]) == p[k];
        if (ok) r.push_back(i);
    }
    return r;
}

std::string Proyecto::NombreRuta(const std::string& ruta) const {
    const Grupo* g = GrupoDe(ruta);
    if (!g) return "";
    const auto p = Parte(ruta);
    std::string r = g->nombre;
    for (size_t k = 1; k < p.size() && k - 1 < g->niveles.size(); ++k) r += " › " + EtiquetaNivel(g->niveles[k - 1], p[k]);
    return r;
}

std::vector<std::string> Proyecto::Juntos(const std::string& id) const {
    const Clip* t = nullptr;
    for (const auto& c : clips)
        if (c.id == id) t = &c;
    std::vector<std::string> r;
    if (!t) return r;
    const long a = TcAFotogramas(t->D("tc"), t->fpsTc);
    r.push_back(id);
    for (const auto& c : clips)
        if (c.Cam() != t->Cam() && c.D("d") == t->D("d") && std::labs(TcAFotogramas(c.D("tc"), c.fpsTc) - a) < t->fpsTc && r.size() < 2) r.push_back(c.id);
    return r;
}

bool MenorNatural(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    auto dig = [](char c) { return c >= '0' && c <= '9'; };
    while (i < a.size() && j < b.size()) {
        if (dig(a[i]) && dig(b[j])) {
            char *ea, *eb;
            const long x = strtol(a.c_str() + i, &ea, 10), y = strtol(b.c_str() + j, &eb, 10);
            if (x != y) return x < y;
            i = ea - a.c_str();
            j = eb - b.c_str();
        } else {
            if (a[i] != b[j]) return (unsigned char)a[i] < (unsigned char)b[j];
            ++i; ++j;
        }
    }
    return a.size() - i < b.size() - j;
}

long TcAFotogramas(const std::string& tc, int fps) {
    int h = 0, m = 0, s = 0, f = 0;
    if (sscanf(tc.c_str(), "%d:%d:%d%*c%d", &h, &m, &s, &f) < 4) return 0;
    return ((h * 60L + m) * 60 + s) * fps + f;
}
std::string FotogramasATc(long f, int fps) {
    const long dia = 86400L * fps;
    f = ((f % dia) + dia) % dia;
    const long s = f / fps;
    char b[32];
    snprintf(b, sizeof(b), "%02ld:%02ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60, f % fps);
    return b;
}
std::string TcMas(const std::string& tc, long n, int fps) { return FotogramasATc(TcAFotogramas(tc, fps) + n, fps); }

std::string ConComa(double v, int dec) {
    if (std::fabs(v) < 0.5 * std::pow(10.0, -dec)) v = 0;
    char b[48];
    snprintf(b, sizeof(b), "%.*f", dec, v);
    std::string r;
    for (const char* p = b; *p; ++p) r += *p == '.' ? "," : *p == '-' ? "−" : std::string(1, *p);
    return r;
}

// ------------------------------------------------------------------ datos inventados
Proyecto ProyectoDePrueba() {
    auto mandos = [](std::array<double, 3> g, std::array<double, 3> l, std::array<double, 3> m, double s) {
        Mandos x;
        for (int i = 0; i < 3; ++i) { x.gain[i] = g[i]; x.lift[i] = l[i]; x.gamma[i] = m[i]; }
        x.sat = s;
        return x;
    };
    const Mandos d1 = mandos({1.01, 1, 0.98}, {-0.01, 0, 0.01}, {1, 1, 1}, 1.05), d2 = mandos({0.96, 1, 1.08}, {0, 0, 0.02}, {0.96, 1, 1.02}, 0.92);
    auto odt = [] { NodoColor n = NodoNuevo(Nodo::Odt, kOdt2[0]); n.salida = "s1"; return n; };
    auto cdl = [](const Mandos& g) { NodoColor n = NodoNuevo(Nodo::Cdl, "Balance"); n.g = g; return n; };
    Look l1, l2, l3;
    l1.nombre = "Interior día";
    l1.nodos = {NodoNuevo(Nodo::Idt, kIdt[0]), cdl(d1), odt()};
    l2.nombre = "Contraplano";
    l2.p = Pipe::Log;
    l2.cdlEnAces = false;
    NodoColor lut = NodoNuevo(Nodo::Lut, kLutArri);
    lut.principal = true;
    lut.salida = "s1";
    l2.nodos = {cdl(d2), lut};
    l3.nombre = "Noche ventana";
    l3.nodos = {NodoNuevo(Nodo::Idt, kIdt[0]), cdl(d2), NodoNuevo(Nodo::Hue), odt()};
    l3.nodos[2].c["hs"] = {0.3, 0, 0, 0, -0.4, 0};
    Proyecto p;
    p.nombre = "Rodaje de prueba";
    p.etiquetas = {{0, "Clip falso", "Red"}, {0, "Revisar", "Orange"}, {0, "Referencia", "Yellow"},
                   {0, "Toma buena", "Green"}, {0, "Look base", "Blue"}, {0, "VFX", "Purple"}, {0, "Claqueta", "Beige"}};
    for (auto& e : p.etiquetas) e.color = ColorDaVinci(e.davinci);
    struct F { const char *d, *sc, *sh, *tk, *clip, *tc, *lens, *filt; const Look* l; };
    const F f[] = {{"3", "42", "7", "3", "A012C007", "10:58:52:09", "32 mm", "ND 0.6", &l1}, {"3", "42", "7", "3", "B008C007", "10:58:52:11", "75 mm", "", &l1},
                   {"3", "42", "7", "2", "A012C006", "10:55:32:08", "32 mm", "ND 0.6", &l1}, {"3", "42", "7", "2", "B008C006", "10:55:32:10", "75 mm", "", &l1},
                   {"3", "42", "6", "3", "B008C005", "10:41:07:02", "50 mm", "Pola", &l2}, {"3", "42", "6", "2", "A012C004", "10:37:20:16", "25 mm", "ND 0.6", &l2},
                   {"3", "42", "6", "1", "A012C003", "10:31:05:10", "25 mm", "ND 0.6", &l2}, {"3", "41", "2", "1", "A012C002", "09:20:11:04", "40 mm", "ND 0.9", &l1},
                   {"3", "41", "2", "1", "B008C002", "09:20:11:06", "100 mm", "", &l1}, {"2", "40", "1", "2", "A010C005", "21:14:40:12", "32 mm", "", &l3},
                   {"2", "40", "1", "2", "B006C005", "21:14:40:13", "50 mm", "", &l3}, {"2", "40", "1", "1", "A010C004", "21:02:03:01", "32 mm", "", &l3}};
    int i = 0;
    for (const F& x : f) {
        Clip c;
        c.id = x.clip;
        c.look = *x.l;
        c.miniDe = "carta";
        c.fpsTc = 24;
        c.falso = c.id == "A012C003";
        c.bandera = c.id == "A012C006";
        c.etiqueta = c.falso ? 0 : c.id == "A012C007" ? 3 : -1;
        const int seg = c.falso ? 1 : 34 + i * 7 % 41;
        c.d = {{"d", x.d}, {"sc", x.sc}, {"sh", x.sh}, {"tk", x.tk}, {"cam", std::string(1, x.clip[0])}, {"reel", c.id.substr(0, 4)}, {"tc", x.tc},
               {"tco", TcMas(x.tc, seg * 24L, 24)}, {"dur", std::to_string(seg) + " s"}, {"ei", "800"}, {"wb", "5600 K"}, {"tint", "0"}, {"obt", "180°"},
               {"fps", "23,98"}, {"nd", "0.6"}, {"lens", x.lens}, {"focal", x.lens}, {"stop", "T2.8"}, {"foco", std::to_string(2 + i % 5) + ",4 m"},
               {"filt", x.filt}, {"tilt", ConComa((i % 5 - 2) + 0.3, 1) + "°"}, {"roll", "0,1°"}, {"mod", "ALEXA 35"}, {"serie", x.clip[0] == 'A' ? "10001" : "10002"},
               {"res", "4608 × 3164"}, {"codec", "ARRIRAW"}, {"uni", "Principal"}, {"loc", "Localización de prueba"}, {"ie", "INT"}, {"dn", "DÍA"},
               {"com", c.falso ? "1 s" : c.id == "A012C007" ? "La buena para dirección" : ""}, {"lutcam", "Default.ALF4"}};
        p.clips.push_back(c);
        ++i;
    }
    Look l4 = l1, l5 = l1;
    l4.nombre = "Exterior atardecer";
    l4.nodos[1].g = mandos({1.06, 1, 0.9}, {0, 0, 0}, {1, 1, 0.97}, 1.1);
    l5.nombre = "Neutro";
    l5.nodos[1].g = Mandos();
    p.looks = {l1, l2, l3, l4, l5};
    p.grupos = {{"g1", "Rodaje", {"d", "sc", "sh", "tk", "cam"}, {}}, {"g2", "Por look", {"look", "d", "sc"}, {}}, {"g3", "Por cámara", {"cam", "d"}, {}}};
    p.vistas = {{"Rodaje", {"th", "clip", "sc", "sh", "tk", "val", "et", "ban", "tc", "tco", "lens", "filt", "lut", "odt", "look", "com"}},
                {"Cámara", {"th", "cam", "clip", "reel", "tc", "tco", "dur", "ei", "wb", "tint", "obt", "fps", "nd", "lens", "stop", "foco"}},
                {"Color", {"th", "et", "sc", "sh", "tk", "clip", "ei", "wb", "lut", "odt", "look", "com"}}};
    p.claqueta = {{"d", "3"}, {"sc", "42"}, {"sh", "7"}, {"tk", "4"}, {"loc", "Localización de prueba"}, {"ie", "INT"}, {"dn", "DÍA"}, {"uni", "Principal"}};
    return p;
}
