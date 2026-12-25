// Los buscadores del sistema, sin parar el programa: mientras están abiertos, el directo sigue.
#include "Platform.h"

#include <mutex>
#include <utility>

namespace {
struct Estado {
    std::mutex mu;
    bool abierto = false, listo = false;
    std::vector<std::string> r;
    plat::Luego luego;
    std::vector<std::vector<std::string>> prueba;  // lo que se contesta en la autoprueba, sin abrir nada
};
Estado& E() { static Estado* e = new Estado; return *e; }  // no se destruye: al salir puede quedar uno abierto en su hilo
void Entrega(std::vector<std::string> r) {
    std::lock_guard<std::mutex> l(E().mu);
    E().r = std::move(r);
    E().listo = true;
}
}  // namespace

void plat::Pide(const Pedido& p, Luego luego) {
    {
        std::lock_guard<std::mutex> l(E().mu);
        if (E().abierto) return;  // ya hay uno delante
        E().abierto = true;
        E().listo = false;
        E().luego = std::move(luego);
        if (!E().prueba.empty()) {
            E().r = E().prueba.front();
            E().prueba.erase(E().prueba.begin());
            E().listo = true;
            return;
        }
    }
    AbreBuscador(p, Entrega);
}
bool plat::Buscando() { std::lock_guard<std::mutex> l(E().mu); return E().abierto; }
void plat::AtiendeBuscador() {
    Luego f;
    std::vector<std::string> r;
    {
        std::lock_guard<std::mutex> l(E().mu);
        if (!E().listo) return;
        E().listo = E().abierto = false;
        f.swap(E().luego);
        r.swap(E().r);
    }
    if (f) f(r);
}
void plat::RespondeBuscador(const std::vector<std::string>& r) { std::lock_guard<std::mutex> l(E().mu); E().prueba.push_back(r); }

void plat::PideArchivos(const std::string& titulo, const char* filtro, const char* ext, bool varios, Luego l) {
    Pedido p;
    p.titulo = titulo; p.filtro = filtro; p.ext = ext; p.varios = varios;
    Pide(p, std::move(l));
}
void plat::PideArchivo(const std::string& titulo, const char* filtro, const char* ext, std::function<void(const std::string&)> f) {
    PideArchivos(titulo, filtro, ext, false, [f](const std::vector<std::string>& v) { if (!v.empty()) f(v[0]); });
}
void plat::PideCarpeta(const std::string& titulo, std::function<void(const std::string&)> f) {
    Pedido p;
    p.que = Pedido::Carpeta;
    p.titulo = titulo;
    Pide(p, [f](const std::vector<std::string>& v) { if (!v.empty()) f(v[0]); });
}
void plat::PideGuardar(const std::string& titulo, const char* filtro, const char* ext, const std::string& nombre, std::function<void(const std::string&)> f) {
    Pedido p;
    p.que = Pedido::Guardar;
    p.titulo = titulo; p.filtro = filtro; p.ext = ext; p.nombre = nombre;
    Pide(p, [f](const std::vector<std::string>& v) { if (!v.empty()) f(v[0]); });
}
