// CDL, ALE, EDL y AMF: cargarlos a mano o desde la carpeta vigilada, aplicarlos y deshacerlos. Leer y emparejar, en Importar.cpp.
#include <algorithm>
#include <chrono>
#include <set>

#include "Carpeta.h"
#include "Guardado.h"
#include "Importar.h"
#include "Motor.h"
#include "Platform.h"

struct Motor::Lectura {
    std::string dir;                                   // la carpeta mirada, si viene de ahí
    std::map<std::string, std::string> firmas;         // sus archivos, con su tamaño y su fecha
    std::vector<std::string> nuevos;                   // los que se han leído
    std::vector<ColorLeido> v;
    std::vector<std::pair<std::string, std::string>> mal;  // archivo y por qué
    std::map<std::string, Lut3D> luts;                 // sus CLF
    std::map<std::string, std::string> malClf;
};
namespace {
std::string Archivo_(const std::string& r) { const size_t p = r.find_last_of("/\\"); return p == std::string::npos ? r : r.substr(p + 1); }
std::string Cuantos(size_t n) { return std::to_string(n) + (n == 1 ? " clip" : " clips"); }
}  // namespace

std::shared_ptr<Motor::Lectura> Motor::LeeTodo(const std::vector<std::string>& rutas) {
    auto q = std::make_shared<Lectura>();
    q->nuevos = rutas;
    for (const auto& r : rutas) {
        std::string e;
        if (!LeeColor(r, q->v, e)) q->mal.push_back({r, e});
    }
    for (const auto& c : q->v)
        for (const auto& f : c.clf) {
            if (q->luts.count(f) || q->malClf.count(f)) continue;
            Lut3D l;
            std::string e;
            if (LeeClf(f, l, e)) q->luts[f] = std::move(l);
            else q->malClf[f] = e;
        }
    return q;
}
// Los CLF, cargados como LUT del proyecto. El que no se pueda leer se dice, y se queda fuera
std::vector<std::string> Motor::LutsDe(const Lectura& q, ColorLeido& c) {
    std::vector<std::string> r;
    for (const auto& f : c.clf) {
        if (!clfLut_.count(f)) {
            auto i = q.luts.find(f);
            std::string e = q.malClf.count(f) ? q.malClf.at(f) : std::string("no se ha leído");
            std::string n = Archivo_(f);
            n = carpeta::Sano(n.substr(0, n.find_last_of('.')));
            if (i == q.luts.end() && pr.luts.count(n)) { r.push_back(n); continue; }  // el archivo ya no está, pero se cargó en su día
            if (i == q.luts.end() || !CargaLut(i->second, CubeText(i->second, n), n, e)) { c.nota += (c.nota.empty() ? "" : "; ") + Archivo_(f) + ": " + e; continue; }
            clfLut_[f] = n;
        }
        r.push_back(clfLut_[f]);
    }
    return r;
}
bool Motor::AplicaLlegado(Llegado l) {
    Lectura q;
    for (const auto& f : l.c.clf) if (!clfLut_.count(f)) { Lut3D x; std::string e; if (LeeClf(f, x, e)) q.luts[f] = x; else q.malClf[f] = e; }
    return Aplica(l, q);
}
bool Motor::Aplica(Llegado l, const Lectura& q) {
    Clip* k = pr.Busca(l.clip);
    if (!k) return false;
    const auto luts = LutsDe(q, l.c);
    l.antes = k->look;
    l.eraMod = k->modificado;
    PonColor(k->look, l.c, luts);
    k->modificado = false;
    borrador.erase(k->id);
    l.que = Llegado::Aplicado;
    l.estado = "Aplicado";
    if (!l.c.nota.empty()) l.estado += " · " + l.c.nota;
    pr.llegados.insert(pr.llegados.begin(), std::move(l));
    if (pr.llegados.size() > 500) pr.llegados.resize(500);
    guardaYa = true;
    return true;
}
int Motor::PonLlegados(const Lectura& q, std::vector<Llegado>& v) {
    int n = 0;
    for (auto& l : v) {
        if (l.que == Llegado::Aplicado && borrador.count(l.clip)) { l.que = Llegado::Revisar; l.estado = "Lo estás retocando en playback"; }
        if (l.que != Llegado::Aplicado) continue;
        n += Aplica(l, q);
    }
    v.erase(std::remove_if(v.begin(), v.end(), [](const Llegado& l) { return l.que == Llegado::Aplicado; }), v.end());
    return n;
}

void Motor::CargaColor(const std::vector<std::string>& rutas, const std::vector<std::string>& entre, bool sinGuardar) {
    if (rutas.empty()) return;
    std::map<std::string, std::pair<Look, bool>> eran;  // cómo están en la biblioteca
    const auto sueltos_ = borrador;
    if (sinGuardar) for (const auto& id : entre) if (const Clip* k = pr.Busca(id)) { eran[id] = {k->look, k->modificado}; borrador.erase(id); }
    const auto q = LeeTodo(rutas);
    clfLut_.clear();  // puede ser otro CLF con el mismo nombre
    std::string dice;
    for (const auto& x : q->mal) dice += (dice.empty() ? "" : ". ") + Archivo_(x.first) + ": " + x.second;
    std::vector<Llegado> v;
    if (entre.size() == 1 && q->v.size() == 1) {  // un CDL para un clip: es para ese, se llame como se llame
        Llegado l;
        l.c = q->v[0];
        l.clip = entre[0];
        l.por = "Elegido a mano";
        l.que = Llegado::Aplicado;
        borrador.erase(entre[0]);
        v.push_back(l);
    } else v = ReparteColor(pr, q->v, entre, entre.size() == 1);
    const int n = PonLlegados(*q, v);
    const std::string cual = n ? pr.NombreDe(pr.llegados[0].clip) : "", ojo = n ? pr.llegados[0].c.nota : "";
    if (sinGuardar) {  // el look nuevo se queda en la referencia, y el clip, como estaba
        std::set<std::string> van;
        for (int i = 0; i < n; ++i) van.insert(pr.llegados[i].clip);
        pr.llegados.erase(pr.llegados.begin(), pr.llegados.begin() + n);
        for (auto& e : eran) {
            Clip* k = pr.Busca(e.first);
            if (van.count(e.first)) borrador[e.first] = k->look;
            else if (const auto i = sueltos_.find(e.first); i != sueltos_.end()) borrador[e.first] = i->second;
            k->look = e.second.first;
            k->modificado = e.second.second;
        }
    }
    size_t otros = 0;
    if (!entre.empty())  // un ALE del día entero, cargado en unos pocos clips: lo que no es suyo no es ninguna duda
        for (size_t i = 0; i < v.size();) { if (v[i].posibles.empty()) { v.erase(v.begin() + i); ++otros; } else ++i; }
    dudas = v;
    std::string t;
    if (n == 1) t = "Color cargado en " + cual + (ojo.empty() ? "" : ". Ojo: " + ojo);
    else if (n) t = "Color cargado en " + Cuantos(n);
    if (otros && n + dudas.size()) t += (t.empty() ? "" : ". ") + std::string(otros == 1 ? "Había otro que es de otro clip" : "Había otros " + std::to_string(otros) + " que son de otros clips");
    else if (otros) t = otros == 1 ? "Ese CDL no es de " + std::string(entre.size() == 1 ? "este clip" : "ninguno de estos clips") : "Ninguno de esos " + std::to_string(otros) + " CDL es de " + (entre.size() == 1 ? "este clip" : "estos clips");
    if (n && sinGuardar) t += ". Sin guardar en la biblioteca";
    if (!dice.empty()) t += (t.empty() ? "" : ". ") + dice;
    if (!t.empty()) aviso = t;
}
void Motor::ResuelveLlegado(int i, const std::string& clip) {
    if (i < 0 || i >= (int)pr.llegados.size()) return;
    Llegado l = pr.llegados[i];
    const std::string a = l.c.archivo;
    if (clip.empty()) { pr.llegados[i].que = Llegado::Fuera; pr.llegados[i].estado = "Descartado"; }
    else {
        pr.llegados.erase(pr.llegados.begin() + i);
        if (l.clip != clip || l.por.empty()) l.por = "Elegido a mano";
        l.clip = clip;
        if (!AplicaLlegado(l)) pr.llegados.insert(pr.llegados.begin() + std::min<size_t>(i, pr.llegados.size()), l);
    }
    Termina(a);
    guardaYa = true;
}
void Motor::DeshazLlegado(int i) {
    if (i < 0 || i >= (int)pr.llegados.size() || pr.llegados[i].que != Llegado::Aplicado) return;
    Llegado& l = pr.llegados[i];
    if (Clip* k = pr.Busca(l.clip)) {
        if (!l.antes.nodos.empty()) k->look = l.antes;
        k->modificado = l.eraMod;
        borrador.erase(k->id);
    }
    l.que = Llegado::Fuera;
    l.estado = "Deshecho";
    guardaYa = true;
}
int Motor::PorRevisar() const {
    int n = 0;
    for (const auto& l : pr.llegados) n += l.que == Llegado::Revisar;
    return n;
}

// ------------------------------------------------------------------ la carpeta vigilada
std::string Motor::Vigilada() const { return pr.vigila.empty() ? carpeta::En("Importar") : pr.vigila; }
void Motor::Termina(const std::string& archivo) {
    const std::string dir = Vigilada(), n = Archivo_(archivo);
    if (archivo.size() != dir.size() + 1 + n.size() || !carpeta::Existe(dir + "/" + n)) return;  // cargado a mano desde otro sitio: no se toca
    for (const auto& l : pr.llegados) if (l.que == Llegado::Revisar && l.c.archivo == archivo) return;
    std::vector<std::string> fuera = {archivo};
    std::set<std::string> hacen;  // los CLF que aún necesita otro AMF
    for (const auto& l : pr.llegados) if (l.que == Llegado::Revisar) for (const auto& f : l.c.clf) hacen.insert(f);
    for (const auto& l : pr.llegados) if (l.c.archivo == archivo) for (const auto& f : l.c.clf) if (!hacen.count(f) && std::find(fuera.begin(), fuera.end(), f) == fuera.end()) fuera.push_back(f);
    for (const auto& f : fuera) {
        const std::string x = Archivo_(f);
        if (!carpeta::Existe(f)) continue;
        if (pr.alCargar == 1) carpeta::Borra(f);
        else if (pr.alCargar == 0) {
            const size_t p = x.find_last_of('.');
            carpeta::Mueve(f, carpeta::Libre(dir + "/Hechos", x.substr(0, p), x.substr(p)));
        }
        if (pr.alCargar != 2) pr.leidos.erase(x);
    }
}
void Motor::VigilaImportar() {
    if (!guarda && !prueba) return;
    if (mirando_.valid()) {
        if (mirando_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        const auto q = mirando_.get();
        tVigila_ = Ahora();
        if (q->dir != Vigilada()) return;  // de otro proyecto
        for (auto i = pr.leidos.begin(); i != pr.leidos.end();) i = q->firmas.count(i->first) ? std::next(i) : pr.leidos.erase(i);
        firmas_ = q->firmas;
        if (q->nuevos.empty()) return;
        clfLut_.clear();
        for (const auto& r : q->nuevos) {
            pr.leidos[Archivo_(r)] = q->firmas[Archivo_(r)];
            pr.llegados.erase(std::remove_if(pr.llegados.begin(), pr.llegados.end(), [&](const Llegado& l) { return l.que == Llegado::Revisar && l.c.archivo == r; }), pr.llegados.end());  // ha cambiado: vale lo nuevo
        }
        auto v = ReparteColor(pr, q->v, {}, false);
        for (const auto& x : q->mal) { Llegado l; l.c.archivo = x.first; l.estado = "No se puede cargar: " + x.second; v.push_back(l); }
        const int n = PonLlegados(*q, v);
        pr.llegados.insert(pr.llegados.begin(), v.begin(), v.end());
        for (const auto& r : q->nuevos) Termina(r);
        const std::string de = q->nuevos.size() == 1 ? Archivo_(q->nuevos[0]) : std::to_string(q->nuevos.size()) + " archivos";
        aviso = "Ha llegado " + de + ": color cargado en " + Cuantos(n) + (v.empty() ? "" : ", y " + std::to_string(v.size()) + " por revisar en Proyectos");
        guardaYa = true;
        return;
    }
    if (Ahora() - tVigila_ < cadaVigila) return;
    tVigila_ = Ahora();
    const std::string dir = Vigilada();
    mirando_ = std::async(std::launch::async, [dir, antes = firmas_, leidos = pr.leidos] {  // aparte: puede ser un disco de red
        std::map<std::string, std::string> f;
        for (const auto& c : carpeta::Lista(dir)) if (!c.carpeta) f[c.nombre] = std::to_string(c.bytes) + " " + std::to_string(c.fecha);
        std::vector<std::string> nuevos;
        if (f == antes)  // si aún se está copiando algo, se espera: un AMF puede llegar antes que su CLF
            for (const auto& x : f) {
                auto i = leidos.find(x.first);
                if (EsColor(x.first) && (i == leidos.end() || i->second != x.second)) nuevos.push_back(dir + "/" + x.first);
            }
        auto q = LeeTodo(nuevos);
        q->dir = dir;
        q->firmas = f;
        return q;
    });
}
