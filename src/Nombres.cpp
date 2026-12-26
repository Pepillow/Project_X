// La letra de cada cámara, el nombre del próximo clip, la metadata que se escribe a mano y cambiarle el nombre a un clip.
#include <algorithm>
#include <atomic>
#include <cmath>

#include "Carpeta.h"
#include "Motor.h"

namespace {
std::atomic<char> gLetra[kMaxCams];  // la leen también los hilos de las salidas
std::string Une(const std::vector<std::string>& v, const std::string& sep) {
    std::string r;
    for (const auto& x : v) if (!x.empty()) r += (r.empty() ? "" : sep) + x;
    return r;
}
}  // namespace

char LetraDe(char id) { const int n = EsRef(id) ? -1 : NumDe(id); const char l = n >= 0 && n < kMaxCams ? gLetra[n].load() : 0; return l ? l : id; }
std::string NombreDe(char id) { return EsRef(id) ? std::string("Ref ") + id : std::string("Cámara ") + LetraDe(id); }
void Motor::CuidaLetras() {
    bool hay[kMaxCams] = {};
    for (const auto& c : cams) { gLetra[c.N()] = c.L(); hay[c.N()] = true; }
    for (int i = 0; i < kMaxCams; ++i) if (!hay[i]) gLetra[i] = 0;
}
Camara* Motor::PorLetra(char l) {
    for (auto& c : cams) if (c.L() == l) return &c;
    return nullptr;
}
bool Motor::PonLetra(Camara& c, char l) {
    if (l == c.L()) return true;
    if (l < 'A' || l > 'Z' || PorLetra(l)) return false;
    if (!c.reel.empty() && c.reel[0] == c.L()) c.reel[0] = l;
    c.letra = l == c.id ? 0 : l;
    CuidaLetras();
    guardaYa = true;
    return true;
}

// ------------------------------------------------------------------ el próximo clip
void Motor::MiraReel(Camara& c) const {  // la primera vez, el que sigue a los que ya hay de esa letra en la biblioteca
    if (!c.reel.empty()) return;
    NombrePartido p;
    int n = 0;
    std::string r;
    for (const auto& k : pr.clips) if (k.Cam() == c.L() && !k.ensayo && ParteNombre(k.Nombre(), p)) r = std::max(r, p.reel);
    for (const auto& k : pr.clips) if (!r.empty() && !k.ensayo && ParteNombre(k.Nombre(), p) && p.reel == r) n = std::max(n, atoi(p.clip.c_str() + 1));
    c.reel = !r.empty() ? r : std::string(1, c.L()) + (c.modelo.find("ALEXA 35") == 0 || c.modelo.find("ALEXA 265") == 0 ? "_0001" : "001");
    c.cl = n + 1;
}
std::string Motor::PorReel(const Camara& c) const { return c.reel + (MarcaRed(c.modelo) == CamaraRed::Red ? "_" : "") + ClipNum(c.cl); }
std::string Motor::Compone(const Camara& c) const {
    if (!c.nombra) return PorReel(c);
    std::vector<std::string> v;
    for (const auto& k : c.cps) {
        std::string x;
        if (k == "cam") x = std::string(1, c.L());
        else if (k == "reel") x = c.reel;
        else if (k == "cnum") x = ClipNum(c.cl);
        else if (const auto i = pr.claqueta.find(k); i != pr.claqueta.end()) x = i->second;
        x = SinRaros(x);
        if (x != "—") v.push_back(x);
    }
    const std::string r = Une(v, c.sep);
    return r.empty() ? PorReel(c) : r;
}
// El nombre que dice la cámara puede ser el del último clip o el del próximo: cada marca y cada camino lo cuentan a su manera
std::string Motor::Proximo(const Camara& c, bool* suyo) const {
    if (suyo) *suyo = false;
    const std::string& n = c.dato.clip;
    NombrePartido p;
    if (n.empty() || !ParteNombre(n, p)) return Compone(c);
    if (suyo) *suyo = true;
    if (c.dato.rec == 1) return n;
    const bool ultimo = (c.clipDe == Camara::Imagen_ && c.modelo.find("ALEXA 35") == 0) ||  // en espera, el menú de la ALEXA 35 enseña el último
                        std::any_of(pr.clips.begin(), pr.clips.end(), [&](const Clip& k) { return k.Nombre() == n; });
    return ultimo ? p.reel + p.sep + ClipNum(atoi(p.clip.c_str() + 1) + 1) : n;
}
void Motor::TarjetaNueva(Camara& c) {
    MiraReel(c);
    c.reel = ReelMas(c.reel, 1);
    c.cl = 1;
    guardaYa = true;
}

// ------------------------------------------------------------------ la metadata de una entrada
std::string Motor::Meta(const Camara& c, const std::string& k, bool& suyo) const {
    suyo = false;
    if (k == "reel" || k == "cnum") {
        const std::string n = Proximo(c, &suyo);
        NombrePartido p;
        if (suyo && ParteNombre(n, p)) return k == "reel" ? p.reel : p.clip;
        return k == "reel" ? c.reel : ClipNum(c.cl);
    }
    const auto i = c.dato.d.find(k);
    if (i != c.dato.d.end() && !i->second.empty()) { suyo = true; return i->second; }
    if (k == "ei") return c.ei;
    if (k == "filt") { const auto f = pr.claqueta.find(std::string("filt") + c.id); return f == pr.claqueta.end() ? "" : f->second; }
    if (k == "mod") { suyo = true; return c.modelo; }
    if (k == "pfps" && c.vivo.cap) { suyo = true; const double f = c.vivo.cap->GetStatus().fps; return f > 1 ? ConComa(f, std::fabs(f - std::round(f)) < .004 ? 0 : 2) : ""; }
    const auto m = c.mano.find(k);
    return m == c.mano.end() ? "" : m->second;
}
void Motor::PonMeta(Camara& c, const std::string& k, const std::string& texto) {
    const std::string v = SinRaros(texto);
    if (k == "reel") { if (!v.empty() && v != c.reel) { c.reel = v; c.cl = 1; } }  // tarjeta nueva: el clip vuelve a empezar
    else if (k == "cnum") { size_t i = 0; while (i < v.size() && (v[i] < '0' || v[i] > '9')) ++i; if (i < v.size()) c.cl = std::clamp(atoi(v.c_str() + i), 1, 9999); }
    else if (k == "ei") { if (atoi(v.c_str()) > 0) c.ei = std::to_string(atoi(v.c_str())); }
    else if (k == "filt") pr.claqueta[std::string("filt") + c.id] = texto;
    else if (texto.empty()) c.mano.erase(k);
    else c.mano[k] = texto;
    guardaYa = true;
}

// ------------------------------------------------------------------ cambiar el nombre de un clip
std::string Motor::Renombra(const std::string& id, const std::string& campo, const std::string& texto) {
    Clip* k = pr.Busca(id);
    if (!k || pr.Valor(*k, campo) == texto) return "";
    if (std::any_of(cerrando_.begin(), cerrando_.end(), [&](const Cerrando& c) { return c.clip == id; })) return "Su vídeo se está cerrando, espera un momento";
    Clip n = *k;
    if (!pr.PonNombre(n, campo, texto)) return campo == "cnum" ? "El clip es un número: C007" : "Ese nombre no vale";
    const bool otro = n.Nombre() != k->Nombre();
    if (otro && !n.ensayo && std::any_of(pr.clips.begin(), pr.clips.end(), [&](const Clip& c) { return c.id != id && c.Nombre() == n.Nombre(); })) aviso = "Hay otro clip que se llama " + n.Nombre();
    if (otro && k->propio && !k->archivo.empty()) {  // el ProRes que grabó el programa se llama como su clip. Los vídeos de fuera no se tocan
        const size_t p = k->archivo.find_last_of("/\\"), e = k->archivo.find_last_of('.');
        const std::string dir = k->archivo.substr(0, p), ext = e == std::string::npos || e < p ? "" : k->archivo.substr(e), ruta = carpeta::Libre(dir, carpeta::Sano(n.Nombre()), ext);
        std::vector<Camara*> abiertos;
        for (auto* v : {&cams, &refs}) for (auto& c : *v) if (c.play == id && c.clip.cap) { c.clip.Cierra(); abiertos.push_back(&c); }
        if (!abiertos.empty()) Publica();  // la foto anterior aún lo tiene abierto
        bool ya = !carpeta::Existe(k->archivo);
        for (int i = 0; i < 12 && !ya; ++i) {  // una salida puede estar aún con el último cuadro
            if (i) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            ya = carpeta::Mueve(k->archivo, ruta);
        }
        if (!ya) {
            for (Camara* c : abiertos) AbreClip(*c, *k);
            for (auto& t : tr_) Manda(t.second);
            return "No se ha podido cambiar el nombre del vídeo. ¿Lo tiene abierto otro programa?";
        }
        n.archivo = ruta;
        *k = n;
        for (Camara* c : abiertos) AbreClip(*c, *k);
        for (auto& t : tr_) Manda(t.second);
    } else *k = n;
    guardaYa = true;
    return "";
}
