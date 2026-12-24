#include "Guardado.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>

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

void PonLook(Filas& f, const Look& l) {
    Fila v = {"look", kPipes[(int)l.p], l.cdlEnAces ? "1" : "0", l.nombre};
    v.insert(v.end(), l.salidas.begin(), l.salidas.end());
    f.F(v);
    for (const auto& n : l.nodos) {
        const Mandos& g = n.g;
        Fila q = {"nodo", kNodos[(int)n.t], n.nombre, n.salida, n.principal ? "1" : "0", Num(g.exp), Num(g.con), Num(g.temp), Num(g.tinte), Num(g.sat)};
        for (const double* p : {g.gain, g.lift, g.gamma}) for (int k = 0; k < 3; ++k) q.push_back(Num(p[k]));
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
        if (q[0] == "nodo") {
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
    f.F({tipo, c.id, c.falso ? "1" : "0", c.bandera ? "1" : "0", c.modificado ? "1" : "0", std::to_string(c.etiqueta), std::to_string(c.fpsTc), c.archivo, c.sinVideo ? "1" : "0", Num(c.in), Num(c.out), c.miniDe, c.propio ? "1" : "0"});
    if (c.desde >= 0 || c.hasta >= 0 || !c.marcas.empty() || !c.grab.empty() || !c.enlace.empty()) {
        Fila q = {"playback", Num(c.desde), Num(c.hasta), c.grab, c.enlace};
        for (double x : c.marcas) q.push_back(Num(x));
        f.F(q);
    }
    if (c.grabEn > 0 || c.grabSeg > 0) f.F({"grabado", Num(c.grabEn), Num(c.grabSeg)});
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
    c.archivo = ATexto(q, 7);
    c.sinVideo = ATexto(q, 8) == "1";
    c.in = ANum(q, 9); c.out = ANum(q, 10);
    c.miniDe = ATexto(q, 11);
    c.propio = ATexto(q, 12) == "1";
    if (i + 1 < f.size() && f[i + 1][0] == "playback") {
        const Fila& w = f[++i];
        c.desde = ANum(w, 1, -1); c.hasta = ANum(w, 2, -1); c.grab = ATexto(w, 3); c.enlace = ATexto(w, 4);
        for (size_t k = 5; k < w.size(); ++k) c.marcas.push_back(ANum(w, k));
    }
    if (i + 1 < f.size() && f[i + 1][0] == "grabado") { ++i; c.grabEn = std::max(0.0, ANum(f[i], 1)); c.grabSeg = std::max(0.0, ANum(f[i], 2)); }
    for (; i + 1 < f.size() && f[i + 1][0] == "dato"; ++i) if (f[i + 1].size() > 2) c.d[f[i + 1][1]] = f[i + 1][2];
    if (i + 1 < f.size() && f[i + 1][0] == "look") { ++i; LeeLook(f, i, c.look); }
    return !c.look.nodos.empty();
}
std::string TextoProyecto(const Proyecto& p) {
    Filas f("proyecto");
    f.F({"nombre", p.nombre});
    f.F({"logo", p.logo});
    Fila e = {"equipo"};
    e.insert(e.end(), p.equipo.begin(), p.equipo.end());
    f.F(e);
    f.F({"corto", std::to_string(p.cortoSeg), std::to_string(p.cortoEs), std::to_string(p.reglaFalso.escena), std::to_string(p.reglaFalso.toma), std::to_string(p.reglaClaqueta.escena), std::to_string(p.reglaClaqueta.toma)});
    f.F({"alparar", std::to_string(p.alParar)});
    for (const auto& q : p.claqueta) f.F({"claqueta", q.first, q.second});
    for (const auto& q : p.etiquetas) f.F({"etiqueta", q.davinci, q.nombre});
    for (const auto& q : p.vistas) { Fila v = {"vista", q.first}; v.insert(v.end(), q.second.begin(), q.second.end()); f.F(v); }
    for (const auto& q : p.grupos) { Fila v = {"grupo", q.id, q.nombre, q.f.campo, std::to_string(q.f.op), q.f.valor}; v.insert(v.end(), q.niveles.begin(), q.niveles.end()); f.F(v); }
    for (const auto& q : p.luts) f.F({"lut", q.first, q.second});
    for (const auto& q : p.looks) { f.F({"biblioteca"}); PonLook(f, q); }
    for (const auto& q : p.clips) PonClip(f, "clip", q);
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
        else if (k == "logo") r.logo = a;
        else if (k == "equipo") r.equipo.assign(q.begin() + 1, q.end());
        else if (k == "corto") {
            auto regla = [&](size_t n) { return std::clamp(AInt(q, n), 0, 2); };
            r.cortoSeg = AInt(q, 1, 3); r.cortoEs = AInt(q, 2) == 1;
            r.reglaFalso = {regla(3), regla(4)}; r.reglaClaqueta = {regla(5), regla(6)};
        } else if (k == "alparar") r.alParar = AInt(q, 1) == 1;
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
        } else if (k == "lut" && q.size() > 2) r.luts[a] = q[2];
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
std::string Copia(int i) { char b[40]; snprintf(b, sizeof(b), "Copias/proyecto_%02d.txt", i); return plat::ConfigPath(b); }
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
        l.unlock();
        const bool ok = EscribeSeguro(c.ruta, c.datos);
        l.lock();
        if (!ok) fallos_.push_back(c.ruta);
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
    Manda(plat::ConfigPath("proyecto.txt"), p);
    Filas s("sesion");
    m_.PonSesion(s);
    v_.PonSesion(s);
    Manda(plat::ConfigPath("sesion.txt"), s.Fin());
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
    const std::string r = plat::ConfigPath(nombre.c_str());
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
    for (const char* d : {"Copias", "LUT", "Miniaturas"}) plat::MakeDir(plat::ConfigPath(d));
    const std::string ra = plat::ConfigPath("arranque.txt");
    const int van = atoi(LeeArchivo(ra).c_str());
    EscribeSeguro(ra, std::to_string(van + 1));
    tArranque_ = Reloj();
    std::vector<std::string> di;
    bool copia = false, otra = false;
    const std::string p = Elige("proyecto.txt", "proyecto", copia);
    if (!p.empty()) m_.PonProyecto(p);
    else m_.CargaFicha();  // la primera vez, o si viene de una versión que solo guardaba la ficha
    if (copia) di.push_back(p.empty() ? "No se puede leer lo guardado y no hay copias. El archivo está apartado en la carpeta de ajustes" : "El último guardado estaba dañado: se ha abierto el anterior");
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
