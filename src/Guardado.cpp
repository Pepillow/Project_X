#include "Guardado.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <set>

#include "Carpeta.h"
#include "Interfaz.h"
#include "Motor.h"
#include "Platform.h"

// ------------------------------------------------------------------ filas
void Filas::F(const Fila& v) {
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += '\t';
        for (char c : v[i]) {
            if (c == '\\') s += "\\\\";
            else if (c == '\t') s += "\\t";
            else if (c == '\n') s += "\\n";
            else if (c == '\r') s += "\\r";
            else s += c;
        }
    }
    s += '\n';
}
std::vector<Fila> LeeFilas(const std::string& t) {
    std::vector<Fila> r;
    Fila f(1);
    for (size_t i = 0; i < t.size(); ++i) {
        const char c = t[i];
        if (c == '\n') { r.push_back(f); f.assign(1, ""); }
        else if (c == '\t') f.emplace_back();
        else if (c == '\\' && i + 1 < t.size()) { const char q = t[++i]; f.back() += q == 't' ? '\t' : q == 'n' ? '\n' : q == 'r' ? '\r' : q; }
        else if (c != '\r') f.back() += c;
    }
    return r;
}
std::string MontajeViejo(const std::string& t) {
    if (t.compare(0, 7, "camara\t")) return t;
    std::string r;  // no llevaba cabecera, y las barras de las rutas de Windows iban tal cual
    for (char c : t) { r += c; if (c == '\\') r += c; }
    return r;
}
bool Entero(const std::string& t, const std::string& tipo) {
    const std::string fin = "\nfin\n";
    return t.compare(0, 9, "projectx\t") == 0 && t.size() > fin.size() && t.compare(t.size() - fin.size(), fin.size(), fin) == 0 &&
           t.substr(0, t.find('\n')).find("\t" + tipo) != std::string::npos;
}
std::string Num(double v) {
    char b[40];
    snprintf(b, sizeof(b), "%.17g", v);
    return b;
}
double ANum(const Fila& f, size_t i, double no) { return i < f.size() && !f[i].empty() ? strtod(f[i].c_str(), nullptr) : no; }
std::string ATexto(const Fila& f, size_t i, const std::string& no) { return i < f.size() ? f[i] : no; }

// ------------------------------------------------------------------ looks, clips y proyecto
namespace {
const char* kPipes[] = {"aces2", "aces13", "log"};
const char* kNodos[] = {"idt", "cdl", "hue", "curvas", "lut", "odt"};
template <size_t N> int Cual(const char* (&v)[N], const std::string& s) { for (size_t i = 0; i < N; ++i) if (s == v[i]) return (int)i; return -1; }
int AInt(const Fila& f, size_t i, int no = 0) { return (int)ANum(f, i, no); }
}  // namespace

Zona LeeZona(const Fila& f, size_t i) {
    Zona z;
    z.x = (float)std::clamp(ANum(f, i), 0., .95); z.y = (float)std::clamp(ANum(f, i + 1), 0., .95);
    z.w = (float)std::clamp(ANum(f, i + 2, 1), .05, 1. - z.x); z.h = (float)std::clamp(ANum(f, i + 3, 1), .05, 1. - z.y);
    return z;
}
void PonLook(Filas& f, const Look& l) {
    Fila v = {"look", kPipes[(int)l.p], l.cdlEnAces ? "1" : "0", l.nombre};
    v.insert(v.end(), l.salidas.begin(), l.salidas.end());
    f.F(v);
    if (l.gama) f.F({"gama"});
    for (const auto& n : l.nodos) {
        const Mandos& g = n.g;
        Fila q = {"nodo", kNodos[(int)n.t], n.nombre, n.salida, n.principal ? "1" : "0", Num(g.exp), Num(g.con), Num(g.temp), Num(g.tinte), Num(g.sat)};
        for (const double* p : {g.gain, g.lift, g.gamma}) for (int k = 0; k < 3; ++k) q.push_back(Num(p[k]));
        q.push_back(n.apagado ? "1" : "0");
        q.push_back(n.copia);
        f.F(q);
        for (const auto& c : n.c) {
            if (c.second.empty()) continue;
            Fila w = {"puntos", c.first};
            for (double x : c.second) w.push_back(Num(x));
            f.F(w);
        }
    }
}
bool LeeLook(const std::vector<Fila>& f, size_t& i, Look& l) {
    if (i >= f.size() || f[i][0] != "look" || Cual(kPipes, ATexto(f[i], 1)) < 0) return false;
    l = Look();
    l.p = (Pipe)Cual(kPipes, f[i][1]);
    l.cdlEnAces = ATexto(f[i], 2, "1") == "1";
    l.nombre = ATexto(f[i], 3);
    if (f[i].size() > 4) l.salidas.assign(f[i].begin() + 4, f[i].end());
    for (; i + 1 < f.size(); ++i) {
        const Fila& q = f[i + 1];
        if (q[0] == "gama") l.gama = true;
        else if (q[0] == "nodo") {
            const int t = Cual(kNodos, ATexto(q, 1));
            if (t < 0) continue;
            NodoColor n;
            n.t = (Nodo)t;
            n.nombre = ATexto(q, 2);
            n.salida = ATexto(q, 3);
            n.principal = ATexto(q, 4) == "1";
            Mandos& g = n.g;
            g.exp = ANum(q, 5); g.con = ANum(q, 6, 1); g.temp = ANum(q, 7); g.tinte = ANum(q, 8); g.sat = ANum(q, 9, 1);
            for (int k = 0; k < 3; ++k) { g.gain[k] = ANum(q, 10 + k, 1); g.lift[k] = ANum(q, 13 + k); g.gamma[k] = ANum(q, 16 + k, 1); }
            n.apagado = ATexto(q, 19) == "1";
            n.copia = ATexto(q, 20);
            if (n.copia.empty() || n.copia[0] != 'n') n.copia.clear();  // hubo una versión con un número aquí
            l.nodos.push_back(n);
        } else if (q[0] == "curva" && q.size() > 1) {
            if (l.nodos.empty()) continue;
            std::vector<double>& c = l.nodos.back().c[q[1]];
            c.clear();
            for (size_t k = 2; k < q.size(); ++k) c.push_back(ANum(q, k));
            c = CurvaVieja(q[1], c);
            if (c.empty()) l.nodos.back().c.erase(q[1]);
        } else if (q[0] == "puntos" && q.size() > 3 && q.size() % 2 == 0) {
            if (l.nodos.empty()) continue;
            std::vector<double> c;
            for (size_t k = 2; k + 1 < q.size() && c.size() < (size_t)kMaxPuntos * 2; k += 2)
                if (const double x = ANum(q, k); x >= 0 && x <= 1 && (c.empty() || x > c[c.size() - 2])) { c.push_back(x); c.push_back(std::clamp(ANum(q, k + 1), -1.0, 1.0)); }
            l.nodos.back().c[q[1]] = c;
        } else break;
    }
    return true;
}
void PonClip(Filas& f, const char* tipo, const Clip& c) {
    f.F({tipo, c.id, c.falso ? "1" : "0", c.bandera ? "1" : "0", c.modificado ? "1" : "0", std::to_string(c.etiqueta), std::to_string(c.fpsTc), carpeta::Relativa(c.archivo), c.sinVideo ? "1" : "0", Num(c.in), Num(c.out), c.miniDe, c.propio ? "1" : "0", c.full ? "1" : "0"});
    if (c.desde >= 0 || c.hasta >= 0 || !c.marcas.empty() || !c.grab.empty() || !c.enlace.empty()) {
        Fila q = {"playback", Num(c.desde), Num(c.hasta), c.grab, c.enlace};
        for (const auto& x : c.marcas) q.push_back(Num(x.t));
        f.F(q);
        Fila e = {"etiquetas"};
        bool hay = false;
        for (const auto& x : c.marcas) { e.push_back(std::to_string(x.et)); hay = hay || x.et >= 0; }
        if (hay) f.F(e);
    }
    if (c.grabEn > 0 || c.grabSeg > 0) f.F({"grabado", Num(c.grabEn), Num(c.grabSeg)});
    if (!c.nombre.empty() || c.ensayo) f.F({"clipname", c.nombre, c.ensayo ? "1" : "0"});
    if (c.zona.Hay()) f.F({"zona", Num(c.zona.x), Num(c.zona.y), Num(c.zona.w), Num(c.zona.h)});
    for (const auto& d : c.d) if (!d.second.empty()) f.F({"dato", d.first, d.second});
    PonLook(f, c.look);
}
bool LeeClip(const std::vector<Fila>& f, size_t& i, Clip& c) {
    const Fila& q = f[i];
    if (q.size() < 2 || q[1].empty()) return false;
    c = Clip();
    c.id = q[1];
    c.falso = ATexto(q, 2) == "1"; c.bandera = ATexto(q, 3) == "1"; c.modificado = ATexto(q, 4) == "1";
    c.etiqueta = AInt(q, 5, -1);
    c.fpsTc = std::max(1, AInt(q, 6, 25));
    c.archivo = carpeta::Absoluta(ATexto(q, 7));
    c.sinVideo = ATexto(q, 8) == "1";
    c.in = ANum(q, 9); c.out = ANum(q, 10);
    c.miniDe = ATexto(q, 11);
    c.propio = ATexto(q, 12) == "1";
    c.full = ATexto(q, 13) == "1";
    if (i + 1 < f.size() && f[i + 1][0] == "playback") {
        const Fila& w = f[++i];
        c.desde = ANum(w, 1, -1); c.hasta = ANum(w, 2, -1); c.grab = ATexto(w, 3); c.enlace = ATexto(w, 4);
        for (size_t k = 5; k < w.size(); ++k) c.marcas.push_back({ANum(w, k)});
        if (i + 1 < f.size() && f[i + 1][0] == "etiquetas") { ++i; for (size_t k = 0; k < c.marcas.size(); ++k) c.marcas[k].et = std::clamp(AInt(f[i], k + 1, -1), -1, 6); }
    }
    if (i + 1 < f.size() && f[i + 1][0] == "grabado") { ++i; c.grabEn = std::max(0.0, ANum(f[i], 1)); c.grabSeg = std::max(0.0, ANum(f[i], 2)); }
    if (i + 1 < f.size() && f[i + 1][0] == "clipname") { ++i; c.nombre = ATexto(f[i], 1); c.ensayo = ATexto(f[i], 2) == "1"; }
    if (i + 1 < f.size() && f[i + 1][0] == "zona") { ++i; c.zona = LeeZona(f[i], 1); }
    for (; i + 1 < f.size() && f[i + 1][0] == "dato"; ++i) if (f[i + 1].size() > 2) c.d[f[i + 1][1]] = f[i + 1][2];
    if (i + 1 < f.size() && f[i + 1][0] == "look") { ++i; LeeLook(f, i, c.look); }
    return !c.look.nodos.empty();
}
std::string TextoProyecto(const Proyecto& p) {
    Filas f("proyecto");
    f.F({"nombre", p.nombre});
    f.F({"logo", carpeta::Relativa(p.logo)});
    Fila e = {"equipo"};
    e.insert(e.end(), p.equipo.begin(), p.equipo.end());
    f.F(e);
    f.F({"corto", std::to_string(p.cortoSeg), std::to_string(p.cortoEs), std::to_string(p.reglaFalso.escena), std::to_string(p.reglaFalso.toma), std::to_string(p.reglaClaqueta.escena), std::to_string(p.reglaClaqueta.toma)});
    f.F({"alparar", std::to_string(p.alParar)});
    f.F({"menu", std::to_string(p.menuPlay), std::to_string(p.menuFotos)});
    f.F({"grabar", std::to_string(p.codec), carpeta::Relativa(p.grabarEn)});
    for (const auto& q : p.claqueta) f.F({"claqueta", q.first, q.second});
    for (const auto& q : p.etiquetas) f.F({"etiqueta", q.davinci, q.nombre});
    for (const auto& q : p.vistas) { Fila v = {"vista", q.first}; v.insert(v.end(), q.second.begin(), q.second.end()); f.F(v); }
    for (const auto& q : p.grupos) { Fila v = {"grupo", q.id, q.nombre, q.f.campo, std::to_string(q.f.op), q.f.valor}; v.insert(v.end(), q.niveles.begin(), q.niveles.end()); f.F(v); }
    for (const auto& q : p.luts) f.F({"lut", q.first, q.second});
    for (const auto& q : p.looks) { f.F({"biblioteca"}); PonLook(f, q); }
    for (const auto& q : p.sueltos) {
        f.F({"suelto", q.nombre, q.n.despues ? "1" : "0", q.n.enCdl ? "1" : "0", q.n.aces ? "1" : "0", q.n.clase});
        Look l;
        l.nodos = {q.n.n};
        PonLook(f, l);
    }
    for (const auto& q : p.clips) PonClip(f, "clip", q);
    f.F({"vigila", carpeta::Relativa(p.vigila), std::to_string(p.alCargar)});
    for (const auto& q : p.leidos) f.F({"leido", q.first, q.second});
    f.F({"originales", carpeta::Relativa(p.ocf), p.ocfSub, std::to_string(p.ocfHdr)});
    f.F({"guias", Num(p.guias.grosor), Num(p.guias.sombra), p.guias.centro ? "1" : "0"});
    for (const auto& g : p.guias.v) {
        Fila v = {"guia", g.nombre, g.on ? "1" : "0", std::to_string(g.color)};
        for (double x : {g.prop, g.lienzo, g.escala, g.x, g.y, g.segura}) v.push_back(Num(x));
        for (double x : g.lineas) v.push_back(Num(x));
        f.F(v);
    }
    for (const auto& q : p.amfCopiados) f.F({"amfcopiado", q.first, q.second});
    for (const auto& q : p.llegados) {
        const ColorLeido& c = q.c;
        Fila v = {"llega", carpeta::Relativa(c.archivo), q.clip, q.por, q.estado, std::to_string(q.que), q.eraMod ? "1" : "0", c.amf ? "1" : "0", kPipes[(int)c.pipe], c.idt, c.odt, c.nota, c.rollo, c.tc, Num(c.cdl.sat)};
        for (const double* x : {c.cdl.s, c.cdl.o, c.cdl.p}) for (int k = 0; k < 3; ++k) v.push_back(Num(x[k]));
        f.F(v);
        auto lista = [&](const char* k, const std::vector<std::string>& l) { if (l.empty()) return; Fila w = {k}; for (const auto& x : l) w.push_back(carpeta::Relativa(x)); f.F(w); };
        lista("llegan", c.nombres);
        lista("llegac", c.clf);
        lista("llegap", q.posibles);
        if (c.gama) f.F({"llegag", "1"});
        if (!q.antes.nodos.empty()) PonLook(f, q.antes);
    }
    return f.Fin();
}
bool LeeProyecto(const std::string& t, Proyecto& p) {
    if (!Entero(t, "proyecto")) return false;
    const auto f = LeeFilas(t);
    Proyecto r;
    r.equipo.clear();
    for (size_t i = 1; i < f.size(); ++i) {
        const Fila& q = f[i];
        const std::string& k = q[0];
        const std::string a = ATexto(q, 1);
        if (k == "nombre") r.nombre = a;
        else if (k == "logo") r.logo = carpeta::Absoluta(a);
        else if (k == "equipo") r.equipo.assign(q.begin() + 1, q.end());
        else if (k == "corto") {
            auto regla = [&](size_t n) { return std::clamp(AInt(q, n), 0, 2); };
            r.cortoSeg = AInt(q, 1, 3); r.cortoEs = AInt(q, 2) == 1;
            r.reglaFalso = {regla(3), regla(4)}; r.reglaClaqueta = {regla(5), regla(6)};
        } else if (k == "alparar") r.alParar = AInt(q, 1) == 1;
        else if (k == "menu") { r.menuPlay = std::clamp(AInt(q, 1), 0, 2); r.menuFotos = std::clamp(AInt(q, 2), 0, 1); }
        else if (k == "suelto" && i + 1 < f.size()) {
            NodoSuelto s;
            s.nombre = a;
            s.n.despues = ATexto(q, 2) == "1"; s.n.enCdl = ATexto(q, 3) == "1"; s.n.aces = ATexto(q, 4, "1") == "1"; s.n.clase = ATexto(q, 5);
            Look l;
            ++i;
            if (LeeLook(f, i, l) && l.nodos.size() == 1 && !l.nodos[0].Fijo()) { s.n.n = l.nodos[0]; s.n.hay = true; r.sueltos.push_back(s); }
        }
        else if (k == "grabar") { r.codec = std::clamp(AInt(q, 1, 3), 0, 4); r.grabarEn = carpeta::Absoluta(ATexto(q, 2)); }
        else if (k == "claqueta" && q.size() > 2) r.claqueta[a] = q[2];
        else if (k == "etiqueta" && q.size() > 2) r.etiquetas.push_back({ColorDaVinci(a), q[2], a});
        else if (k == "vista" && q.size() > 2) {
            std::vector<std::string> v;
            for (size_t n = 2; n < q.size(); ++n) if (BuscaCampo(q[n])) v.push_back(q[n]);
            static const std::vector<std::string> vieja = {"th", "cam", "clip", "reel", "tc", "tco", "dur", "ei", "wb", "tint", "obt", "fps", "nd", "lens", "stop", "foco"};
            if (a == "Cámara" && v == vieja) v = kVistaCamara;  // la de fábrica, sin tocar: se pone al día
            if (!v.empty()) r.vistas[a] = v;
        } else if (k == "grupo" && q.size() > 5) {
            Grupo g;
            g.id = a; g.nombre = q[2]; g.f.campo = q[3]; g.f.op = std::clamp(AInt(q, 4), 0, 2); g.f.valor = q[5];
            g.niveles.assign(q.begin() + 6, q.end());
            r.grupos.push_back(g);
        } else if (k == "vigila") { r.vigila = carpeta::Absoluta(a); r.alCargar = std::clamp(AInt(q, 2), 0, 2); }
        else if (k == "leido" && q.size() > 2) r.leidos[a] = q[2];
        else if (k == "originales") { r.ocf = carpeta::Absoluta(a); r.ocfSub = ATexto(q, 2); r.ocfHdr = AInt(q, 3) == 1; }
        else if (k == "guias" && q.size() > 3) { r.guias.v.clear(); r.guias.grosor = std::clamp(ANum(q, 1, 2), 1.0, 8.0); r.guias.sombra = std::clamp(ANum(q, 2), 0.0, 1.0); r.guias.centro = q[3] == "1"; }
        else if (k == "guia" && q.size() > 9) {
            Guia g;
            g.nombre = a; g.on = q[2] == "1"; g.color = std::clamp(AInt(q, 3), 0, 5);
            g.prop = std::clamp(ANum(q, 4, 2.39), .1, 10.0); g.lienzo = std::max(0.0, ANum(q, 5)); g.escala = std::clamp(ANum(q, 6, 100), 5.0, 200.0);
            g.x = std::clamp(ANum(q, 7), -100.0, 100.0); g.y = std::clamp(ANum(q, 8), -100.0, 100.0); g.segura = std::clamp(ANum(q, 9), 0.0, 100.0);
            for (size_t n = 10; n + 3 < q.size() && g.lineas.size() < 4 * 256; n += 4) for (size_t w = n; w < n + 4; ++w) g.lineas.push_back(ANum(q, w));
            r.guias.v.push_back(g);
        }
        else if (k == "amfcopiado" && q.size() > 2) r.amfCopiados[a] = q[2];
        else if (k == "llega" && q.size() > 23) {
            Llegado l;
            ColorLeido& c = l.c;
            c.archivo = carpeta::Absoluta(a); l.clip = q[2]; l.por = q[3]; l.estado = q[4]; l.que = std::clamp(AInt(q, 5), 0, 2); l.eraMod = q[6] == "1"; c.amf = q[7] == "1";
            c.pipe = (Pipe)std::max(0, Cual(kPipes, q[8])); c.idt = q[9]; c.odt = q[10]; c.nota = q[11]; c.rollo = q[12]; c.tc = q[13]; c.cdl.sat = ANum(q, 14, 1);
            for (int n = 0; n < 3; ++n) { c.cdl.s[n] = ANum(q, 15 + n, 1); c.cdl.o[n] = ANum(q, 18 + n); c.cdl.p[n] = ANum(q, 21 + n, 1); }
            for (; i + 1 < f.size(); ++i) {
                const Fila& w = f[i + 1];
                if (w[0] == "llegag") { c.gama = true; continue; }
                std::vector<std::string>* d = w[0] == "llegan" ? &c.nombres : w[0] == "llegac" ? &c.clf : w[0] == "llegap" ? &l.posibles : nullptr;
                if (!d) break;
                for (size_t n = 1; n < w.size(); ++n) d->push_back(carpeta::Absoluta(w[n]));
            }
            if (i + 1 < f.size() && f[i + 1][0] == "look") { ++i; LeeLook(f, i, l.antes); }
            r.llegados.push_back(l);
        }
        else if (k == "lut" && q.size() > 2) r.luts[a] = q[2];
        else if (k == "biblioteca" && i + 1 < f.size()) { Look l; ++i; if (LeeLook(f, i, l) && !l.nodos.empty()) r.looks.push_back(l); }
        else if (k == "clip") { Clip c; if (LeeClip(f, i, c)) r.clips.push_back(c); }
    }
    if (r.looks.empty() || r.vistas.empty() || r.grupos.empty() || r.etiquetas.size() < 7) return false;  // el programa cuenta con ellos
    p = std::move(r);
    return true;
}

// ------------------------------------------------------------------ archivos
std::string LeeArchivo(const std::string& ruta) {
    std::string t;
    if (FILE* f = plat::OpenFile(ruta, "rb")) {
        char b[65536];
        for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;) t.append(b, n);
        fclose(f);
    }
    return t;
}
bool EscribeSeguro(const std::string& ruta, const std::string& datos) {
    const std::string n = ruta + ".nuevo";
    FILE* f = plat::OpenFile(n, "wb");
    if (!f) return false;
    bool ok = fwrite(datos.data(), 1, datos.size(), f) == datos.size();
    ok = plat::AlDisco(f) && ok;
    ok = fclose(f) == 0 && ok;
    return ok && plat::Sustituye(n, ruta, ruta + ".anterior");
}

// ------------------------------------------------------------------ guardar
namespace {
double Reloj() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
constexpr int kCopias = 24;  // una cada cinco minutos de trabajo: las últimas dos horas
std::string Copia(int i) { char b[40]; snprintf(b, sizeof(b), "Copias/proyecto_%02d.txt", i); return carpeta::En(b); }
}  // namespace

void Guardado::Manda(const std::string& ruta, std::string datos, bool siempre) {
    if (!siempre) {
        auto i = ultimo_.find(ruta);
        if (i != ultimo_.end() && i->second == datos) return;
        ultimo_[ruta] = datos;
    }
    {
        std::lock_guard<std::mutex> l(mu_);
        for (auto& c : cola_) if (c.ruta == ruta) { c.datos = std::move(datos); return; }  // aún sin escribir: vale lo último
        cola_.push_back({ruta, std::move(datos)});
    }
    if (!hilo_.joinable()) hilo_ = std::thread([this] { Escribe(); });
    cv_.notify_one();
}
void Guardado::Escribe() {  // aparte, para que un disco lento no frene la imagen
    std::unique_lock<std::mutex> l(mu_);
    for (;;) {
        cv_.wait(l, [this] { return acaba_ || !cola_.empty(); });
        if (cola_.empty()) return;
        const Cosa c = std::move(cola_.front());
        cola_.pop_front();
        escribiendo_ = true;
        l.unlock();
        const bool ok = EscribeSeguro(c.ruta, c.datos);
        l.lock();
        escribiendo_ = false;
        if (!ok) fallos_.push_back(c.ruta);
        if (cola_.empty()) vacia_.notify_all();
    }
}
void Guardado::Mira() {
    std::vector<std::string> mal;
    { std::lock_guard<std::mutex> l(mu_); mal.swap(fallos_); }
    for (const auto& r : mal) ultimo_.erase(r);  // se vuelve a intentar
    if (!mal.empty()) m_.errorGuardado = "No se puede guardar en el disco: lo que cambies ahora se perdería al cerrar";
    else { std::lock_guard<std::mutex> l(mu_); if (cola_.empty()) m_.errorGuardado.clear(); }
    for (auto& x : m_.archivos) Manda(x.first, std::move(x.second), true);  // las miniaturas, antes que el clip que las usa
    m_.archivos.clear();
    const std::string p = TextoProyecto(m_.pr);
    Manda(carpeta::En("proyecto.txt"), p);
    Filas s("sesion");
    m_.PonSesion(s);
    v_.PonSesion(s);
    Manda(carpeta::En("sesion.txt"), s.Fin());
    Filas mo("montaje");
    mo.s += m_.TextoMontaje();
    Manda(plat::ConfigPath("montaje.txt"), mo.Fin());
    AppConfig c = m_.cfg;
    c.inputs.clear();
    Manda(plat::ConfigPath("layouts.ini"), TextoConfig(c));
    if (Reloj() - tCopia_ > 300 && p != copiado_) {  // por si algo se estropea y se guarda estropeado
        if (!copiado_.empty()) {
            const long long t = (long long)std::time(nullptr);
            Manda(Copia((int)(t / 300 % kCopias)), "projectx\t1\tproyecto\t" + std::to_string(t) + p.substr(p.find('\n')), true);
        }
        copiado_ = p;
        tCopia_ = Reloj();
    }
}
void Guardado::Cuadro() {
    Atiende();
    if (!cargado_) return;
    const double t = Reloj();
    if (!estable_ && tArranque_ > 0 && t - tArranque_ > 10) { estable_ = true; Manda(plat::ConfigPath("arranque.txt"), "0", true); }
    if (t - t_ < cada && !m_.guardaYa) return;
    m_.guardaYa = false;
    Mira();
    t_ = Reloj();
}
void Guardado::Cierra() {
    if (cargado_) {
        Mira();
        Manda(plat::ConfigPath("arranque.txt"), "0", true);
        cargado_ = false;
    }
    { std::lock_guard<std::mutex> l(mu_); acaba_ = true; }
    cv_.notify_one();
    if (hilo_.joinable()) hilo_.join();
}

// ------------------------------------------------------------------ abrir
std::string Guardado::Elige(const std::string& nombre, const std::string& tipo, bool& copia) {
    const std::string r = tipo == "montaje" ? plat::ConfigPath(nombre.c_str()) : carpeta::En(nombre);
    std::string t = LeeArchivo(r);
    Proyecto p;
    auto vale = [&](const std::string& x) { return tipo == "proyecto" ? LeeProyecto(x, p) : Entero(x, tipo) || (tipo == "montaje" && x.compare(0, 7, "camara\t") == 0); };  // montaje: la versión anterior no llevaba cabecera
    if (vale(t)) return t;
    if (!t.empty()) {  // está, pero no se puede leer: se aparta, no se pisa
        if (FILE* f = plat::OpenFile(r + ".danado", "wb")) { fwrite(t.data(), 1, t.size(), f); fclose(f); }
        copia = true;
    }
    t = LeeArchivo(r + ".anterior");
    if (vale(t)) { copia = true; return t; }
    if (tipo != "proyecto") return "";
    std::string mejor;
    long long cuando = -1;
    for (int i = 0; i < kCopias; ++i) {
        t = LeeArchivo(Copia(i));
        if (!vale(t)) continue;
        const long long c = atoll(t.substr(18, 24).c_str());  // detrás de «projectx 1 proyecto»
        if (c > cuando) { cuando = c; mejor = t; }
    }
    copia = copia || !mejor.empty();
    return mejor;
}
void Guardado::Carga() {
    std::vector<std::string> di;
    PrimeraCarpeta(di);
    const std::string ra = plat::ConfigPath("arranque.txt");
    const int van = atoi(LeeArchivo(ra).c_str());
    EscribeSeguro(ra, std::to_string(van + 1));
    tArranque_ = Reloj();
    bool copia = false, otra = false;
    const std::string p = Elige("proyecto.txt", "proyecto", copia);
    if (!p.empty()) m_.PonProyecto(p);
    else m_.CargaFicha();  // la primera vez, o si viene de una versión que solo guardaba la ficha
    if (copia) di.push_back(p.empty() ? "No se puede leer lo guardado y no hay copias. El archivo está apartado en la carpeta del proyecto" : "El último guardado estaba dañado: se ha abierto el anterior");
    std::string mo = Elige("montaje.txt", "montaje", otra);
    if (van >= 2 && !mo.empty()) {  // se ha caído al abrir dos veces seguidas: que se pueda entrar
        EscribeSeguro(plat::ConfigPath("montaje_apartado.txt"), mo);
        mo.clear();
        di.push_back("El programa se ha cerrado solo dos veces seguidas al abrir. Esta vez ha entrado sin las entradas ni las salidas que tenías; los clips y los looks están");
    }
    m_.LeeMontaje(MontajeViejo(mo));
    AppConfig c;
    std::string e;
    const std::string rl = plat::ConfigPath("layouts.ini");
    for (const std::string& r : {rl, rl + ".anterior"})
        if (LoadConfigTexto(LeeArchivo(r), c, e) && !c.layouts.empty()) {
            m_.PonLayouts(c);
            break;
        }
    const std::string s = Elige("sesion.txt", "sesion", otra);
    if (!s.empty()) {
        const auto f = LeeFilas(s);
        const std::string q = m_.LeeSesion(f);
        if (!q.empty()) di.push_back(q);
        v_.LeeSesion(f);
    }
    for (const auto& x : di) m_.aviso += (m_.aviso.empty() ? "" : ". ") + x;
    cargado_ = true;
    copiado_ = p;
    tCopia_ = Reloj();
}

// ------------------------------------------------------------------ proyectos: cada uno en su carpeta
void Guardado::Vacia() {
    std::unique_lock<std::mutex> l(mu_);
    vacia_.wait(l, [this] { return cola_.empty() && !escribiendo_; });
}
void Guardado::LeeGeneral() {
    raiz_ = plat::DocumentsPath() + "/Project X";
    abierto_.clear();
    recientes_.clear();
    const std::string r = plat::ConfigPath("general.txt");
    std::string t = LeeArchivo(r);
    if (!Entero(t, "general")) t = LeeArchivo(r + ".anterior");
    if (Entero(t, "general"))
        for (const auto& q : LeeFilas(t)) {
            if (q.size() < 2 || q[1].empty()) continue;
            if (q[0] == "raiz") raiz_ = q[1];
            else if (q[0] == "abierto") abierto_ = q[1];
            else if (q[0] == "reciente") recientes_.push_back(q[1]);
        }
    m_.raiz = raiz_;
}
void Guardado::PonGeneral() {
    recientes_.erase(std::remove(recientes_.begin(), recientes_.end(), abierto_), recientes_.end());
    recientes_.insert(recientes_.begin(), abierto_);
    if (recientes_.size() > 20) recientes_.resize(20);
    Filas f("general");
    f.F({"raiz", raiz_});
    f.F({"abierto", abierto_});
    for (const auto& r : recientes_) f.F({"reciente", r});
    EscribeSeguro(plat::ConfigPath("general.txt"), f.Fin());
    m_.raiz = raiz_;
}
bool EsProyecto(const std::string& dir) { return carpeta::Existe(dir + "/proyecto.txt") || carpeta::Existe(dir + "/proyecto.txt.anterior"); }

// Al arrancar: el último abierto. La primera vez, o si viene de una versión sin carpetas, se le hace la suya
void Guardado::PrimeraCarpeta(std::vector<std::string>& di) {
    LeeGeneral();
    if (!abierto_.empty() && EsProyecto(abierto_)) { carpeta::Pon(abierto_); carpeta::Estructura(abierto_); return; }
    if (!abierto_.empty()) {
        const std::string falta = abierto_;
        for (const auto& r : recientes_) if (r != falta && EsProyecto(r)) { abierto_ = r; break; }
        di.push_back("No se encuentra " + falta + ": puede que el disco no esté conectado" + (abierto_ == falta ? ". Se ha hecho un proyecto nuevo" : ". Se ha abierto el proyecto anterior"));
        if (abierto_ != falta) { carpeta::Pon(abierto_); PonGeneral(); recientes_.push_back(falta); return; }
        carpeta::Estructura(raiz_);
        abierto_ = carpeta::Libre(raiz_, "Rodaje");
        carpeta::Estructura(abierto_);
        carpeta::Pon(abierto_);
        Proyecto p = ProyectoVacio();
        p.nombre = "Rodaje";
        EscribeSeguro(carpeta::En("proyecto.txt"), TextoProyecto(p));
        PonGeneral();
        recientes_.push_back(falta);
        return;
    }
    Proyecto p;
    const bool viejo = LeeProyecto(LeeArchivo(plat::ConfigPath("proyecto.txt")), p);
    abierto_ = carpeta::Libre(raiz_, viejo && !carpeta::Sano(p.nombre).empty() ? carpeta::Sano(p.nombre) : "Rodaje de prueba");
    carpeta::Estructura(abierto_);
    if (carpeta::EsCarpeta(abierto_)) {
        const std::pair<const char*, const char*> v[] = {{"proyecto.txt", "proyecto.txt"}, {"proyecto.txt.anterior", "proyecto.txt.anterior"}, {"sesion.txt", "sesion.txt"}, {"LUT", "Looks y LUT"}, {"Miniaturas", "Miniaturas"}, {"Copias", "Copias"}};
        for (const auto& x : v) if (carpeta::Existe(plat::ConfigPath(x.first))) carpeta::Copia(plat::ConfigPath(x.first), abierto_ + "/" + x.second);  // se copian: lo de antes se queda donde estaba
        carpeta::Pon(abierto_);
        PonGeneral();
    } else {  // no se puede escribir en Documentos: como antes, en la de ajustes
        abierto_.clear();
        carpeta::Pon("");
        for (const char* d : {"Copias", "Looks y LUT", "Miniaturas"}) plat::MakeDir(plat::ConfigPath(d));
        di.push_back("No se puede crear la carpeta del proyecto en " + raiz_ + ". Elige otra en Proyectos");
    }
}
bool Guardado::Abre(const std::string& dir, std::string& err) {
    if (m_.grabando) { err = "Para antes la grabación"; return false; }
    if (m_.Exportando() || m_.CierraVideos()) { err = m_.Exportando() ? "Se está exportando: espera a que acabe" : "Se está cerrando un vídeo: espera un momento"; return false; }
    if (!EsProyecto(dir)) { err = "En esa carpeta no hay ningún proyecto"; return false; }
    Mira();
    Vacia();
    const std::string antes = carpeta::Abierta();
    m_.SueltaProyecto();
    carpeta::Pon(dir);
    bool copia = false, otra = false;
    const std::string p = Elige("proyecto.txt", "proyecto", copia);
    if (p.empty()) {
        carpeta::Pon(antes);
        const std::string q = Elige("proyecto.txt", "proyecto", otra);
        if (!q.empty()) m_.PonProyecto(q);
        err = "No se puede leer ese proyecto, y no tiene copias";
        return false;
    }
    carpeta::Estructura(dir);
    m_.PonProyecto(p);
    v_.OtroProyecto();
    if (copia) m_.aviso = "El último guardado estaba dañado: se ha abierto el anterior";
    const std::string s = Elige("sesion.txt", "sesion", otra);
    if (!s.empty()) {
        const auto f = LeeFilas(s);
        const std::string q = m_.LeeSesion(f);
        if (!q.empty()) m_.aviso += (m_.aviso.empty() ? "" : ". ") + q;
        const plat::Sitio ahora = v_.sitio;
        v_.LeeSesion(f, false);
        v_.sitio = ahora;
    }
    ultimo_.clear();
    copiado_ = p;
    tCopia_ = Reloj();
    abierto_ = dir;
    if (cargado_ || !raiz_.empty()) PonGeneral();
    return true;
}
bool Guardado::Crea(const std::string& nombre, bool copiar, std::string& err) {
    if (m_.grabando) { err = "Para antes la grabación"; return false; }
    if (m_.Exportando() || m_.CierraVideos()) { err = m_.Exportando() ? "Se está exportando: espera a que acabe" : "Se está cerrando un vídeo: espera un momento"; return false; }
    if (raiz_.empty()) LeeGeneral();
    const std::string n = carpeta::Sano(nombre);
    if (n.empty()) { err = "Escribe un nombre"; return false; }
    const std::string dir = raiz_ + "/" + n;
    if (carpeta::Existe(dir)) { err = "Ya hay una carpeta con ese nombre"; return false; }
    carpeta::Estructura(dir);
    if (!carpeta::EsCarpeta(dir)) { err = "No se puede crear la carpeta en " + raiz_; return false; }
    Proyecto p = ProyectoVacio();
    if (copiar) {
        const Proyecto& a = m_.pr;
        p.looks = a.looks; p.vistas = a.vistas; p.grupos = a.grupos; p.etiquetas = a.etiquetas; p.equipo = a.equipo; p.luts = a.luts;
        p.cortoSeg = a.cortoSeg; p.cortoEs = a.cortoEs; p.reglaFalso = a.reglaFalso; p.reglaClaqueta = a.reglaClaqueta; p.alParar = a.alParar; p.codec = a.codec;
        for (const auto& k : a.CamposFicha()) { auto i = a.claqueta.find(k); if (i != a.claqueta.end()) p.claqueta[k] = i->second; }
        for (const auto& l : a.luts) carpeta::Copia(carpeta::En("Looks y LUT/") + l.second, dir + "/Looks y LUT/" + l.second);
        if (!a.logo.empty()) {
            const std::string f = dir + "/Looks y LUT/" + a.logo.substr(a.logo.find_last_of("/\\") + 1);
            if (carpeta::Copia(a.logo, f)) p.logo = f;
        }
    }
    p.nombre = nombre;
    const std::string antes = carpeta::Abierta();
    carpeta::Pon(dir);  // para que las rutas salgan relativas a la suya
    const std::string t = TextoProyecto(p);
    carpeta::Pon(antes);
    if (!EscribeSeguro(dir + "/proyecto.txt", t)) { err = "No se puede escribir en " + dir; return false; }
    return Abre(dir, err);
}
void Guardado::BuscaProyectos() {
    m_.proyectos.clear();
    std::vector<std::string> d = {abierto_.empty() ? carpeta::Abierta() : abierto_};
    for (const auto& c : carpeta::Lista(raiz_)) if (c.carpeta) d.push_back(raiz_ + "/" + c.nombre);
    d.insert(d.end(), recientes_.begin(), recientes_.end());
    std::set<std::string> ya;
    for (std::string x : d) {
        std::replace(x.begin(), x.end(), '\\', '/');
        if (x.empty() || !ya.insert(x).second) continue;
        FichaProyecto f;
        f.dir = x;
        f.abierto = m_.proyectos.empty();
        f.nombre = x.substr(x.find_last_of('/') + 1);
        if (!EsProyecto(x)) { if (carpeta::EsCarpeta(x)) continue; f.falta = true; m_.proyectos.push_back(f); continue; }  // un disco sin conectar
        std::set<std::string> dias;
        std::string dia;
        const auto filas = LeeFilas(LeeArchivo(x + "/proyecto.txt"));
        for (const auto& q : filas) {
            if (q[0] == "nombre" && q.size() > 1 && !q[1].empty()) f.nombre = q[1];
            else if (q[0] == "clip") ++f.clips;
            else if (q[0] == "dato" && q.size() > 2 && q[1] == "d") dias.insert(q[2]);
        }
        f.dias = (int)dias.size();
        m_.proyectos.push_back(f);
    }
}
void Guardado::Atiende() {
    const auto p = m_.pide;
    m_.pide = {};
    std::string e;
    if (p.que == PideProyecto::Lista) { if (raiz_.empty()) LeeGeneral(); BuscaProyectos(); }
    else if (p.que == PideProyecto::Abrir) { if (Abre(p.texto, e)) BuscaProyectos(); }
    else if (p.que == PideProyecto::Crear) { if (Crea(p.texto, p.copiar, e)) BuscaProyectos(); }
    else if (p.que == PideProyecto::Raiz) { raiz_ = p.texto; PonGeneral(); BuscaProyectos(); }
    if (p.que) m_.errorProyecto = e;
}
