// Mesas de color y Stream Deck: qué hace cada tecla, qué enseña y cómo se mueven los mandos desde fuera de la pantalla.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "Interfaz.h"

using namespace ui;

namespace {
constexpr int kCols = 8, kFilas = 4, kPaginas = 4;
struct Accion { const char* id; unsigned num; const char* grupo; const char* nombre; const char* corto; bool repite; };  // corto: en las mesas con pantalla, nueve letras
const Accion kAcciones[] = {
    {"grabar", 1, "Grabación", "Grabar y parar", "Grabar", false},
    {"trigger", 2, "Grabación", "Armar o desarmar el trigger", "Trigger", false},
    {"inicio", 3, "Grabación", "Inicio aquí; en playback, In", "Inicio", false},
    {"marca", 4, "Grabación", "Poner o quitar una marca", "Marca", false},
    {"toma+", 5, "Grabación", "Toma siguiente", "Toma +", false},
    {"toma-", 6, "Grabación", "Toma anterior", "Toma -", false},
    {"plano+", 7, "Grabación", "Plano siguiente, toma 1", "Plano +", false},
    {"bandera", 8, "Grabación", "Bandera en el último clip", "Bandera", false},
    {"falso", 9, "Grabación", "El último clip es falso", "Falso", false},
    {"captura", 10, "Grabación", "Captura de la imagen", "Captura", false},
    {"ultimo", 20, "Playback", "Último clip, o volver a directo", "Ultimo", false},
    {"directo", 21, "Playback", "Volver a directo", "Directo", false},
    {"pausa", 22, "Playback", "Reproducir y pausa", "Pausa", false},
    {"cuadro-", 23, "Playback", "Cuadro anterior", "Cuadro -", true},
    {"cuadro+", 24, "Playback", "Cuadro siguiente", "Cuadro +", true},
    {"marca-", 25, "Playback", "Marca anterior", "Marca -", false},
    {"marca+", 26, "Playback", "Marca siguiente", "Marca +", false},
    {"out", 27, "Playback", "Out", "Out", false},
    {"guarda", 28, "Playback", "Guardar el look en el clip", "Guardar", false},
    {"privado", 40, "Color", "Privado; al salir, se envía", "Privado", false},
    {"descarta", 41, "Color", "Descartar los cambios", "Descartar", false},
    {"sincdl", 42, "Color", "Ver sin CDL", "Sin CDL", false},
    {"limpio", 43, "Color", "Ver limpio, en log", "Limpio", false},
    {"copiar", 44, "Color", "Copiar look", "Copiar", false},
    {"pegar", 45, "Color", "Pegar look", "Pegar", false},
    {"reset", 46, "Color", "Reset color", "Reset", false},
    {"enlaza", 47, "Color", "Enlazar la cámara elegida", "Enlazar", false},
    {"exp+", 48, "Color", "Exposición +0,1", "Expo +", true},
    {"exp-", 49, "Color", "Exposición −0,1", "Expo -", true},
    {"con+", 50, "Color", "Contraste +0,02", "Contra +", true},
    {"con-", 51, "Color", "Contraste −0,02", "Contra -", true},
    {"sat+", 52, "Color", "Saturación +0,02", "Satur +", true},
    {"sat-", 53, "Color", "Saturación −0,02", "Satur -", true},
    {"cam_sig", 60, "Cámaras", "Cámara siguiente", "Camara +", false},
};
const Accion* Busca(const std::string& id) { for (const auto& a : kAcciones) if (id == a.id) return &a; return nullptr; }
bool Con(const std::string& id, const char* p, std::string& resto) { const std::string q = p; if (id.compare(0, q.size(), q)) return false; resto = id.substr(q.size()); return true; }
std::string AccionDe(unsigned num) {  // la de una mesa Tangent
    for (const auto& a : kAcciones) if (a.num == num) return a.id;
    const std::pair<unsigned, const char*> s[] = {{61, "cam:"}, {71, "rec:"}, {81, "trae:"}};
    for (const auto& x : s) if (num >= x.first && num < x.first + kMaxCams) return x.second + std::string(1, (char)('A' + num - x.first));
    return "";
}
// 7 → 8; 7A → 7B
std::string Otra(const std::string& v, int d) {
    size_t p = v.size();
    while (p && isdigit((unsigned char)v[p - 1])) --p;
    if (p < v.size()) return v.substr(0, p) + std::to_string(std::max(1, atoi(v.c_str() + p) + d));
    if (v.empty()) return "1";
    std::string r = v;
    char& c = r.back();
    if ((c >= 'a' && c + d <= 'z' && c + d >= 'a' && c <= 'z') || (c >= 'A' && c + d <= 'Z' && c + d >= 'A' && c <= 'Z')) c = (char)(c + d);
    return r;
}
bool SoloNumeros(const std::string& v) { return !v.empty() && v.find_first_not_of("0123456789") == std::string::npos; }
std::string Signo(double v, int dec) { return (v > .004 ? "+" : "") + ConComa(v, dec); }
}  // namespace

std::vector<std::vector<std::string>> PaginasDeFabrica() {
    const std::vector<std::vector<std::string>> cinco[2] = {
        {{"grabar", "inicio", "marca", "ultimo", "trigger"}, {"cam:A", "cam:B", "privado", "descarta", "limpio"}, {"copiar", "pegar", "captura", "toma+", "pag:2"}},
        {{"cuadro-", "pausa", "cuadro+", "inicio", "out"}, {"marca-", "marca", "marca+", "guarda", "directo"}, {"exp-", "exp+", "sincdl", "enlaza", "pag:1"}}};
    std::vector<std::vector<std::string>> v(kPaginas, std::vector<std::string>(kCols * kFilas));
    for (int p = 0; p < 2; ++p) for (size_t f = 0; f < cinco[p].size(); ++f) for (size_t c = 0; c < cinco[p][f].size(); ++c) v[p][f * kCols + c] = cinco[p][f][c];
    return v;
}

// ------------------------------------------------------------------ lo que comparten la pantalla, las mesas y el Stream Deck
void Interfaz::PonPrivado(Camara& c) {  // se activa y, al volver a pulsar, se envía lo que se haya cambiado
    const auto unidas = m.Unidas(c);
    bool cambiado = c.privado && !IgualLook(c.look, c.enviado);
    for (const Camara* q : unidas) cambiado = cambiado || (c.privado && !IgualLook(q->look, q->enviado));
    if (c.privado) Avisa(cambiado ? std::string("Look de la cámara ") + c.id + " enviado. La LUT box todavía no se conecta en esta versión" : "Fuera de privado, sin cambios");
    const bool pon = !c.privado;
    c.enviado = c.look;
    c.privado = pon;
    for (Camara* q : unidas) { q->enviado = q->look; q->privado = pon; }
}
bool Interfaz::Pendiente(Camara& c) {  // en privado, sin enviar; en playback, sin guardar
    std::vector<Camara*> v = m.Unidas(c);
    v.push_back(&c);
    return std::any_of(v.begin(), v.end(), [&](const Camara* q) { return q->play.empty() ? c.privado && !IgualLook(q->look, q->enviado) : m.borrador.count(q->play) != 0; });
}
void Interfaz::Descarta(Camara& c) {
    std::vector<Camara*> v = m.Unidas(c);
    v.push_back(&c);
    for (Camara* q : v) { if (q->play.empty()) q->look = q->enviado; else m.borrador.erase(q->play); }
}
void Interfaz::GuardaEnClip(Camara& c) {
    std::vector<Camara*> v = m.Unidas(c);
    v.push_back(&c);
    for (Camara* q : v) if (m.borrador.count(q->play)) if (Clip* k = m.pr.Busca(q->play)) { k->look = m.borrador[q->play]; k->modificado = true; m.borrador.erase(q->play); }
}
// Cambia los mandos del CDL elegido (o del primero que haya) y enseña ese nodo
void Interfaz::Mueve(const std::function<void(Mandos&)>& f) {
    Camara& c = m.Cam(cam);
    const Look antes = m.LookDe(c);
    Look l = antes;
    if (std::find(l.salidas.begin(), l.salidas.end(), rama) == l.salidas.end()) rama = l.salidas[0];
    int i = nodo >= 0 && nodo < (int)l.nodos.size() && l.nodos[nodo].t == Nodo::Cdl && (l.nodos[nodo].salida.empty() || l.nodos[nodo].salida == rama) ? nodo : -1;
    if (i < 0) for (int k : Secuencia(l, rama)) if (l.nodos[k].t == Nodo::Cdl) { i = k; break; }
    if (i < 0) i = AnadeNodo(l, Nodo::Cdl);
    const bool era = l.nodos[i].g.Cero();
    f(l.nodos[i].g);
    if (era) l.cdlEnAces = l.Aces();
    nodo = i;
    const std::string no = m.Reparte(c, antes, l);
    if (!no.empty()) Avisa(no);
}

bool Interfaz::Haz(const std::string& id) {
    std::string x;
    Camara& c = m.Cam(cam);
    const char g = Linea();
    Transporte* t = m.Tr(g);
    auto quien = [&](const std::string& s) { return s.size() == 1 ? m.Busca(s[0]) : nullptr; };
    if (id == "grabar") m.Graba(!m.grabando);
    else if (id == "trigger") m.armado = !m.armado;
    else if (id == "inicio") { if (m.grabando) m.InicioAqui(); else if (t) m.PonIn(g); else return false; }
    else if (id == "marca") { if (m.grabando) m.MarcaGrabando(); else if (t) m.PonMarca(g); else return false; }
    else if (id == "toma+" || id == "toma-") {
        std::string& tk = m.pr.claqueta["tk"];
        if (!tk.empty() && !SoloNumeros(tk)) return false;  // SRS, VFX…
        tk = Otra(tk, id == "toma+" ? 1 : -1);
    } else if (id == "plano+") {
        m.pr.claqueta["sh"] = Otra(m.pr.claqueta["sh"], 1);
        if (SoloNumeros(m.pr.claqueta["tk"])) m.pr.claqueta["tk"] = "1";
    } else if (id == "bandera" || id == "falso") {
        if (m.pr.clips.empty()) return false;
        Clip& k = m.pr.clips[0];
        if (id == "bandera") k.bandera = !k.bandera;
        else { k.falso = !k.falso; k.etiqueta = k.falso ? 0 : -1; }
        Avisa(k.id + (id == "bandera" ? (k.bandera ? ": con bandera" : ": sin bandera") : (k.falso ? ": clip falso" : ": ya no es falso")));
    } else if (id == "captura") {
        std::string f, e;
        if (!m.Captura(c, f, e)) { Avisa("No se puede hacer la captura: " + e); return false; }
        Avisa("Captura guardada: " + f);
        captura_ = m.Reloj();
    } else if (id == "directo" || (id == "ultimo" && m.EnPlayback())) {
        if (!m.EnPlayback()) return false;
        m.VuelveADirecto();
        if (!EsRef(cam)) nodo = -1;
    } else if (id == "ultimo") {
        if (m.grabando || m.pr.clips.empty()) return false;
        m.Reproduce(m.pr.clips[0].id);
        nodo = -1;
    } else if (id == "pausa") { if (!t) return false; m.Pausa(g, !t->pausa); }
    else if (id == "cuadro-" || id == "cuadro+") { if (!t) return false; m.Paso(g, id == "cuadro+" ? 1 : -1); }
    else if (id == "marca-" || id == "marca+") { if (!t) return false; m.SaltaMarca(g, id == "marca+" ? 1 : -1); }
    else if (id == "out") { if (!t || m.grabando) return false; m.PonOut(g); }
    else if (id == "guarda") { if (c.play.empty() || !Pendiente(c)) return false; GuardaEnClip(c); }
    else if (id == "privado") { if (!c.play.empty()) return false; PonPrivado(c); }
    else if (id == "descarta") { if (!Pendiente(c)) return false; Descarta(c); }
    else if (id == "sincdl") c.vista = c.vista == 1 ? 0 : 1;
    else if (id == "limpio") c.vista = c.vista == 2 ? 0 : 2;
    else if (id == "copiar") { m.portapapeles = m.LookDe(c); m.hayPortapapeles = true; Avisa("Look copiado"); }
    else if (id == "pegar") { if (!m.hayPortapapeles) return false; m.PonLookUnidas(c, m.portapapeles); nodo = -1; }
    else if (id == "reset") { const Look a = m.LookDe(c); Look l = a; ResetColor(l); const std::string no = m.Reparte(c, a, l); if (!no.empty()) Avisa(no); }
    else if (id == "enlaza") { if (EsRef(c.id) || m.cams.size() < 2) return false; c.unida = !c.unida; }
    else if (id == "exp+" || id == "exp-") { const double d = id == "exp+" ? .1 : -.1; Mueve([&](Mandos& q) { MueveMando(q, MExp, d, false, false); if (std::fabs(q.exp) < 1e-9) q.exp = 0; }); }
    else if (id == "con+" || id == "con-") { const double d = id == "con+" ? .02 : -.02; Mueve([&](Mandos& q) { MueveMando(q, MCon, d, false, false); if (std::fabs(q.con - 1) < 1e-9) q.con = 1; }); }
    else if (id == "sat+" || id == "sat-") { const double d = id == "sat+" ? .02 : -.02; Mueve([&](Mandos& q) { MueveMando(q, MSat, d, false, false); if (std::fabs(q.sat - 1) < 1e-9) q.sat = 1; }); }
    else if (id == "cam_sig") {
        size_t i = 0;
        while (i < m.cams.size() && m.cams[i].id != cam) ++i;
        cam = m.cams[(i + 1) % m.cams.size()].id;
        nodo = -1;
    } else if (Con(id, "cam:", x)) { if (!quien(x)) return false; cam = x[0]; nodo = -1; }
    else if (Con(id, "rec:", x)) { Camara* q = quien(x); if (!q) return false; m.Graba(!q->rec, q->id); }
    else if (Con(id, "trae:", x)) { Camara* q = quien(x); if (!q || q == &c) return false; m.PonLookUnidas(c, m.LookDe(*q)); nodo = -1; }
    else if (Con(id, "pag:", x)) pagina = std::clamp(atoi(x.c_str()) - 1, 0, kPaginas - 1);
    else if (Con(id, "layout:", x)) {  // layout:salida|layout
        const size_t p = x.find('|');
        const int s = atoi(x.c_str());
        if (p == std::string::npos || s < 0 || s >= (int)m.salidas.size() || !m.Layout(x.substr(p + 1))) return false;
        m.salidas[s].layout = x.substr(p + 1);
    } else return false;
    return true;
}

Tecla Interfaz::TeclaDe(const std::string& id) {
    Tecla k;
    std::string x;
    const Camara& c = m.Cam(cam);
    const Transporte* t = m.Tr(Linea());
    const bool ref = EsRef(c.id);
    bool vale = true;
    auto enciende = [&](unsigned fondo, unsigned color = 0xffffff) { k.fondo = fondo; k.color = color; };
    auto quien = [&](const std::string& s) { return s.size() == 1 ? m.Busca(s[0]) : nullptr; };
    auto clq = [&](const char* q) { const auto i = m.pr.claqueta.find(q); return i == m.pr.claqueta.end() ? std::string() : i->second; };
    if (id.empty()) { k.fondo = 0x000000; return k; }
    if (id == "grabar") { k.dibujo = Tecla::Rec; k.color = 0xff6b5c; k.a = "Grabar"; if (m.grabando) { enciende(0xb8322b); k.a = "Parar"; k.b = MinSeg(m.Grabado()); } }
    else if (id == "trigger") {
        bool llega = false;
        for (const auto& q : m.cams) llega = llega || (q.vivo.sdi && q.dato.rec >= 0);
        k.a = "Trigger";
        k.b = m.armado ? (llega ? "Armado" : "No llega") : "Desarmado";
        if (m.armado) enciende(llega ? 0x5a2422 : 0x4a4018, llega ? 0xffb3ab : kAmbar);
    } else if (id == "inicio") { k.a = m.grabando || !t ? "Inicio\naquí" : "In"; vale = m.grabando || t; if (m.grabando && m.grabIn >= 0) k.b = MinSeg(m.grabIn); }
    else if (id == "marca") { k.a = "Marca"; vale = m.grabando || t; if (m.grabando && !m.grabMarcas.empty()) k.b = std::to_string(m.grabMarcas.size()); }
    else if (id == "toma+" || id == "toma-") { k.a = id == "toma+" ? "Toma +" : "Toma −"; k.b = clq("tk"); vale = k.b.empty() || SoloNumeros(k.b); }
    else if (id == "captura") { k.a = "Captura"; if (m.Reloj() - captura_ < 1.2) { enciende(0x2f6b46); k.b = "Guardada"; } }
    else if (id == "plano+") { k.a = "Plano +"; k.b = clq("sh"); }
    else if (id == "bandera" || id == "falso") {
        k.a = id == "bandera" ? "Bandera" : "Clip\nfalso";
        vale = !m.pr.clips.empty();
        if (vale && (id == "bandera" ? m.pr.clips[0].bandera : m.pr.clips[0].falso)) enciende(kAzul);
    } else if (id == "ultimo" && !m.EnPlayback()) { k.a = "Último\nclip"; k.dibujo = Tecla::Reproducir; vale = !m.grabando && !m.pr.clips.empty(); }
    else if (id == "directo" || id == "ultimo") { k.a = "Directo"; vale = m.EnPlayback(); if (vale) enciende(kAcento, 0x0b1420); }
    else if (id == "pausa") { const bool pa = !t || t->pausa; k.dibujo = pa ? Tecla::Reproducir : Tecla::Pausa; k.a = pa ? "Play" : "Pausa"; vale = t; if (t && !pa) enciende(0x2f6b46); }
    else if (id == "cuadro-" || id == "cuadro+") { k.dibujo = id == "cuadro+" ? Tecla::CuadroAlante : Tecla::CuadroAtras; k.a = "Cuadro"; vale = t; }
    else if (id == "marca-" || id == "marca+") { k.dibujo = id == "marca+" ? Tecla::MarcaAlante : Tecla::MarcaAtras; k.a = "Marca"; vale = t; }
    else if (id == "out") { k.a = "Out"; vale = t && !m.grabando; }
    else if (id == "guarda") { k.a = "Guardar\nlook"; vale = !c.play.empty() && Pendiente(m.Cam(cam)); if (vale) enciende(kAzul); }
    else if (id == "privado") { k.a = "Privado"; vale = c.play.empty(); if (vale && c.privado) { enciende(0x5c4a15, kAmbar); k.b = Pendiente(m.Cam(cam)) ? "Enviar" : "Activado"; } }
    else if (id == "descarta") { k.a = "Descartar"; vale = Pendiente(m.Cam(cam)); }
    else if (id == "sincdl" || id == "limpio") { k.a = id == "limpio" ? "Limpio" : "Sin CDL"; if (c.vista == (id == "limpio" ? 2 : 1)) enciende(0x5c4a15, kAmbar); }
    else if (id == "copiar") k.a = "Copiar\nlook";
    else if (id == "pegar") { k.a = "Pegar\nlook"; vale = m.hayPortapapeles; }
    else if (id == "reset") k.a = "Reset\ncolor";
    else if (id == "enlaza") { k.a = "Enlazar"; vale = !ref && m.cams.size() > 1; if (!ref) k.b = std::string("Cámara ") + c.id; if (vale && c.unida) enciende(0x5c4a15, kAmbar); }
    else if (id == "cam_sig") { k.a = "Cámara"; k.b = ref ? NombreDe(c.id) : std::string(1, c.id); }
    else if (id.size() == 4 && (id[3] == '+' || id[3] == '-')) {  // exp, con y sat
        const std::string q = id.substr(0, 3);
        const Look l = m.LookDe(c);
        int i = -1;
        for (int j : Secuencia(l, l.salidas[0])) if (l.nodos[j].t == Nodo::Cdl && (i < 0 || j == nodo)) i = j;
        const Mandos g = i < 0 ? Mandos() : l.nodos[i].g;
        k.a = std::string(q == "exp" ? "Expo" : q == "con" ? "Contr." : "Satur.") + (id[3] == '+' ? " +" : " −");
        k.b = q == "exp" ? Signo(g.exp, 1) : ConComa(q == "con" ? g.con : g.sat, 2);
    } else if (Con(id, "cam:", x)) {
        const Camara* q = quien(x);
        k.a = "Cám. " + x;
        vale = q != nullptr;
        if (q) {
            k.b = q->rec ? "Grabando" : !q->play.empty() ? "Playback" : q->privado ? "Privado" : "Directo";
            if (cam == q->id) enciende(q->rec ? 0xb8322b : q->play.empty() ? kAzul : 0x2f6b46);
            else if (q->rec) enciende(0x5a2422, 0xffb3ab);
        }
    } else if (Con(id, "rec:", x)) {
        const Camara* q = quien(x);
        k.dibujo = Tecla::Rec;
        k.a = "Solo " + x;
        k.color = 0xff6b5c;
        vale = q != nullptr;
        if (q && q->rec) enciende(0xb8322b);
    } else if (Con(id, "trae:", x)) { const Camara* q = quien(x); k.a = "Look\nde la " + x; vale = q && q != &c; }
    else if (Con(id, "pag:", x)) { const int p = atoi(x.c_str()); k.a = p == 1 ? "Rodaje" : p == 2 ? "Playback" : "Página " + x; k.fondo = 0x1c1e20; k.color = kAzulClaro; }
    else if (Con(id, "layout:", x)) {
        const size_t p = x.find('|');
        const int s = atoi(x.c_str());
        k.a = p == std::string::npos ? "?" : x.substr(p + 1);
        vale = s >= 0 && s < (int)m.salidas.size() && m.Layout(k.a);
        k.b = s >= 0 && s < (int)m.salidas.size() ? m.salidas[s].nombre : "";
        if (vale && m.salidas[s].layout == k.a) enciende(kAzul);
    } else k.a = "?";
    if (!vale) { k.color = 0x5d646a; k.fondo = 0x1c1e20; k.b.clear(); }
    return k;
}

std::vector<std::pair<std::string, std::string>> Interfaz::Acciones() const {  // id y nombre; los títulos, sin id
    std::vector<std::pair<std::string, std::string>> v = {{"", "Nada"}};
    std::string g;
    for (const auto& a : kAcciones) {
        if (g != a.grupo) { g = a.grupo; v.push_back({"", "#" + g}); }
        v.push_back({a.id, a.nombre});
    }
    for (const auto& c : m.cams) v.push_back({std::string("cam:") + c.id, std::string("Elegir la cámara ") + c.id});
    if (m.cams.size() > 1) for (const auto& c : m.cams) v.push_back({std::string("rec:") + c.id, std::string("Grabar solo la ") + c.id});
    if (m.cams.size() > 1) for (const auto& c : m.cams) v.push_back({std::string("trae:") + c.id, std::string("Poner el look de la ") + c.id});
    v.push_back({"", "#Páginas"});
    for (int i = 1; i <= kPaginas; ++i) v.push_back({"pag:" + std::to_string(i), i == 1 ? "Página 1 · Rodaje" : i == 2 ? "Página 2 · Playback" : "Página " + std::to_string(i)});
    for (size_t s = 0; s < m.salidas.size(); ++s) {
        v.push_back({"", "#Layouts en " + m.salidas[s].nombre});
        for (const auto& l : m.cfg.layouts) v.push_back({"layout:" + std::to_string(s) + "|" + l.name, l.name});
    }
    return v;
}

// ------------------------------------------------------------------ una vez por cuadro
void Interfaz::DefineTangent() {
    const bool sop = m.mesas.sop;
    const std::string clave = m.mesas.a + "|" + m.mesas.b + (sop ? "|sop" : "|lgg");
    if (clave == defTan_) return;
    defTan_ = clave;
    std::vector<std::pair<std::string, std::vector<Tangent::Mando>>> mandos;
    for (int i = 0; i < 3; ++i) {
        const Rueda& r = RuedaDe(sop, i);
        const std::string n = r.n, c = n.substr(0, 6);
        const double paso = (r.max - r.min) / 2 * .001;
        const unsigned b = kIdMando + (unsigned)i * 6;
        mandos.push_back({n, {{b, n + " bola, de lado", c + " X", -1, 1, .001}, {b + 1, n + " bola, arriba y abajo", c + " Y", -1, 1, .001}, {b + 2, n + " aro", c, r.min, r.max, paso},
                              {b + 3, n + " rojo", c + " R", r.min, r.max, paso}, {b + 4, n + " verde", c + " G", r.min, r.max, paso}, {b + 5, n + " azul", c + " B", r.min, r.max, paso}}});
    }
    mandos.push_back({"Ajustes", {{kIdMando + MExp, "Exposición", "Exposic.", -3, 3, .003}, {kIdMando + MCon, "Contraste", "Contraste", .5, 1.5, .0005}, {kIdMando + MTemp, "Temperatura", "Temperat", -1, 1, .001},
                                  {kIdMando + MTinte, "Tinte", "Tinte", -1, 1, .001}, {kIdMando + MSat, "Saturación", "Saturac.", 0, 2, .001}}});
    std::vector<std::pair<std::string, std::vector<Tangent::Boton>>> bot;
    for (const auto& a : kAcciones) {
        if (bot.empty() || bot.back().first != a.grupo) bot.push_back({a.grupo, {}});
        bot.back().second.push_back({kIdAccion + a.num, a.nombre, a.corto});
    }
    for (int i = 0; i < 4; ++i) {
        const std::string l(1, (char)('A' + i));
        bot.back().second.push_back({kIdAccion + 61 + (unsigned)i, "Elegir la cámara " + l, "Camara " + l});
        bot.back().second.push_back({kIdAccion + 71 + (unsigned)i, "Grabar solo la " + l, "Grabar " + l});
        bot.back().second.push_back({kIdAccion + 81 + (unsigned)i, "Poner el look de la " + l, "Look de " + l});
    }
    auto id = [&](const std::string& a) {
        if (a == "alt") return Tangent::kAlt;
        for (unsigned n = 1; n < 100; ++n) if (AccionDe(n) == a) return kIdAccion + n;
        return Tangent::kAlt;
    };
    tangent->Define(mandos, bot, id(m.mesas.a), id(m.mesas.b));
}

void Interfaz::Mesas() {
    ConfigMesas& c = m.mesas;
    if ((int)c.paginas.size() != kPaginas) c.paginas = PaginasDeFabrica();
    for (auto& p : c.paginas) p.resize(kCols * kFilas);
    const double ahora = m.Reloj();
    if (c.sigue && enPlay_ != m.EnPlayback()) pagina = m.EnPlayback() ? 1 : pagina == 1 ? 0 : pagina;
    enPlay_ = m.EnPlayback();
    if (tangent) {
        DefineTangent();
        std::vector<Tangent::Suceso> mueve;
        auto aplica = [&] {  // todo lo de este cuadro, de una vez
            if (mueve.empty()) return;
            Mueve([&](Mandos& g) {
                for (const auto& s : mueve) {
                    const int que = (int)(s.id - kIdMando);
                    if (s.que == Tangent::Suceso::Restablece) CeroMando(g, que, c.sop);
                    else MueveMando(g, que, s.cuanto * (que < MExp && que % 6 <= MBolaY ? c.bolas : c.aros), c.sop, c.vector);
                }
            });
            mueve.clear();
        };
        for (const auto& s : tangent->Toma()) {
            if (s.que == Tangent::Suceso::Mueve || s.que == Tangent::Suceso::Restablece) { if (s.id >= kIdMando && s.id < kIdMando + kMandos) mueve.push_back(s); }
            else if (s.que == Tangent::Suceso::Pulsa) { aplica(); Haz(AccionDe(s.id - kIdAccion)); }
        }
        aplica();
        const Camara& k = m.Cam(cam);
        const Look l = m.LookDe(k);
        int i = nodo >= 0 && nodo < (int)l.nodos.size() && l.nodos[nodo].t == Nodo::Cdl ? nodo : -1;
        if (i < 0) for (int j : Secuencia(l, l.salidas[0])) if (l.nodos[j].t == Nodo::Cdl) { i = j; break; }
        const Mandos g = i < 0 ? Mandos() : l.nodos[i].g;
        std::map<unsigned, Tangent::Valor> v;
        for (int q = 0; q < kMandos; ++q) { Tangent::Valor x; x.v = (float)ValorMando(g, q, c.sop, c.vector, x.cero); v[kIdMando + q] = x; }
        tangent->Valores(v);
        tangent->Textos({EsRef(k.id) ? NombreDe(k.id) : std::string("Camara ") + k.id, k.play.empty() ? l.nombre : k.play, k.privado ? "Privado" : m.grabando ? "Grabando" : k.play.empty() ? "Directo" : "Playback"});
    }
    if (deck) {
        const StreamDeck::Modelo mo = deck->Cual();
        for (const auto& p : deck->Toma()) {
            if (!mo.pid) { suelta_ = 0; repite_.clear(); break; }
            if (!p.abajo) { if (p.tecla == tecla_) repite_.clear(); continue; }
            const std::string id = c.paginas[pagina][(size_t)(p.tecla / mo.cols * kCols + p.tecla % mo.cols)];
            Haz(id);
            const Accion* a = Busca(id);
            tecla_ = p.tecla;
            repite_ = a && a->repite ? id : "";
            suelta_ = ahora + .4;
        }
        if (!repite_.empty() && ahora >= suelta_) { Haz(repite_); suelta_ = ahora + .08; }  // mientras se mantiene pulsada
        std::vector<Tecla> t;
        for (int i = 0; i < mo.cols * mo.filas; ++i) t.push_back(TeclaDe(c.paginas[pagina][(size_t)(i / mo.cols * kCols + i % mo.cols)]));
        deck->Pon(t, c.brillo);
    }
}

// ------------------------------------------------------------------ Ajustes
void Interfaz::AjustesTangent() {
    ConfigMesas& c = m.mesas;
    auto nombre = [&](const char* n, const char* tip = nullptr) { const float x = ImGui::GetCursorPosX(); TxtFila(n, kGris, 13, false, 30); Tip(tip); ImGui::SameLine(x + P(236)); };
    const bool si = tangent && tangent->Conectada();
    nombre("Tangent", "Ripple, Element y Wave, a través de Tangent Hub, que se instala con la mesa");
    TxtFila(si ? "Conectada" + (tangent->Paneles().empty() ? std::string() : ": " + tangent->Paneles()) : "No hay conexión con Tangent Hub", si ? kVerde : kTexto, 13, false, 30);
    nombre("Blackmagic Micro Color Panel");
    TxtFila("Aún no", kGris, 13, false, 30);
    Hueco(1, 4);
    auto barra = [&](const char* n, double& v, const char* tip) {
        BarraFila(n, v, .2, 4, 1, ConComa(v, 1) + " ×", tip, 228);
    };
    barra("Sensibilidad de las bolas", c.bolas, "Cuánto cambia el color con el mismo gesto");
    barra("Sensibilidad de los aros", c.aros, "También la de los demás mandos");
    nombre("Ruedas, bolas y aros", "El CDL es el mismo; solo cambia qué mueve cada rueda, en la pantalla y en la mesa");
    int r = Segmentos("lgg", {"Lift · Gamma · Gain", "Offset · Power · Slope"}, c.sop, {}, 30, true, 340);
    if (r >= 0) c.sop = r == 1;
    nombre("El rojo de las ruedas", "Hacia dónde hay que mover la bola para cada color, en la pantalla y en la mesa");
    r = Segmentos("giro", {"A la derecha", "Como un vectorscopio"}, c.vector, {}, 30, true, 340);
    if (r >= 0) c.vector = r == 1;
    std::vector<std::string> op = {"Segunda función"}, id = {"alt"};
    for (const auto& a : Acciones()) {
        std::string x;
        if (a.first.empty() ? a.second[0] != '#' || !a.second.compare(0, 8, "#Páginas") || !a.second.compare(0, 8, "#Layouts") : Con(a.first, "pag:", x) || Con(a.first, "layout:", x)) continue;
        op.push_back(a.second);
        id.push_back(a.first);
    }
    auto boton = [&](const char* n, std::string& v) {
        nombre(n, "En la Ripple y en la Element Tk. Con «Segunda función» pulsado, los aros mueven exposición, contraste y saturación, y la primera bola, temperatura y tinte");
        size_t k = 0;
        while (k < id.size() && id[k] != v) ++k;
        const int q = Desplegable(n, k < op.size() ? op[k] : "?", op, 340);
        if (q >= 0 && !id[q].empty()) v = id[q];
    };
    boton("Botón A", c.a);
    boton("Botón B", c.b);
    Parrafo("En Tangent Mapper están todos los mandos y todas las acciones, para asignarlos a cualquier otra mesa.", kGris2, 12);
}

void Interfaz::AjustesDeck() {
    ConfigMesas& c = m.mesas;
    auto nombre = [&](const char* n, const char* tip = nullptr) { const float x = ImGui::GetCursorPosX(); TxtFila(n, kGris, 13, false, 30); Tip(tip); ImGui::SameLine(x + P(236)); };
    StreamDeck::Modelo mo = {0, "", 5, 3, 72, StreamDeck::Modelo::Actual};
    std::string nota;
    if (deck) { const auto q = deck->Cual(); nota = deck->Nota(); if (q.pid) mo = q; }
    nombre("Stream Deck");
    TxtFila(mo.pid ? std::string("Conectado: ") + mo.nombre + ", " + std::to_string(mo.cols * mo.filas) + " teclas" : nota.empty() ? "No hay ninguno conectado" : nota, mo.pid ? kVerde : nota.empty() ? kTexto : kAmbar, 13, false, 30);
    if ((int)c.paginas.size() != kPaginas) c.paginas = PaginasDeFabrica();
    const int r = Segmentos("pag", {"1 · Rodaje", "2 · Playback", "3", "4"}, pagina, {}, 30, true, 420);
    if (r >= 0) pagina = r;
    // las teclas, como se ven en el aparato
    const float z = P(mo.cols > 5 ? 62.f : 78.f), g = P(8);
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (teclaEd % kCols >= mo.cols || teclaEd / kCols >= mo.filas) teclaEd = 0;
    for (int f = 0; f < mo.filas; ++f) for (int q = 0; q < mo.cols; ++q) {
        const int i = f * kCols + q;
        const ImVec2 p = o + ImVec2(q * (z + g), f * (z + g));
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(p);
        if (ImGui::InvisibleButton("t", ImVec2(z, z))) teclaEd = i;
        const Tecla t = TeclaDe(c.paginas[pagina][i]);
        d->AddRectFilled(p, p + ImVec2(z, z), C(t.fondo ? t.fondo : 0x111213), P(8));
        if (teclaEd == i) d->AddRect(p, p + ImVec2(z, z), C(kTexto), P(8), 0, P(2));
        else if (ImGui::IsItemHovered()) d->AddRect(p, p + ImVec2(z, z), C(kGris2), P(8));
        std::vector<std::string> v;
        for (size_t s = 0; !t.a.empty() && s <= t.a.size();) { const size_t e = std::min(t.a.find('\n', s), t.a.size()); v.push_back(t.a.substr(s, e - s)); s = e + 1; }
        float y = p.y + z / 2 - (P(14.f * v.size()) + (t.b.empty() ? 0 : P(12)) + (t.dibujo ? P(18) : 0)) / 2;
        if (t.dibujo) {
            const ImVec2 k(p.x + z / 2, y + P(8));
            const ImU32 col = C(t.color);
            const float a = P(7);
            const bool atras = t.dibujo == Tecla::CuadroAtras || t.dibujo == Tecla::MarcaAtras;
            const float s = atras ? -a : a;
            auto tri = [&](float x0, float x1) { const ImVec2 A(k.x + x0 * s, k.y - a * .8f), B(k.x + x0 * s, k.y + a * .8f), D(k.x + x1 * s, k.y); if (atras) d->AddTriangleFilled(A, D, B, col); else d->AddTriangleFilled(A, D, B, col); };
            if (t.dibujo == Tecla::Rec) d->AddCircleFilled(k, a * .9f, col, 24);
            else if (t.dibujo == Tecla::Pausa) for (float x : {-.6f, .2f}) d->AddRectFilled(k + ImVec2(x * a, -a * .8f), k + ImVec2((x + .4f) * a, a * .8f), col);
            else if (t.dibujo == Tecla::Reproducir) tri(-.6f, .85f);
            else if (t.dibujo == Tecla::CuadroAtras || t.dibujo == Tecla::CuadroAlante) { tri(-.75f, .35f); d->AddRectFilled(ImVec2(k.x + (atras ? -.72f : .48f) * a, k.y - a * .8f), ImVec2(k.x + (atras ? -.48f : .72f) * a, k.y + a * .8f), col); }
            else { tri(-.9f, 0); tri(-.05f, .85f); }
            y += P(18);
        }
        d->PushClipRect(p, p + ImVec2(z, z), true);
        for (const auto& s : v) { Fuente fu(12, true); d->AddText(ImVec2(p.x + std::max(P(3), (z - ImGui::CalcTextSize(s.c_str()).x) / 2), y), C(t.color), s.c_str()); y += P(14); }
        if (!t.b.empty()) { Fuente fu(10); d->AddText(ImVec2(p.x + std::max(P(3), (z - ImGui::CalcTextSize(t.b.c_str()).x) / 2), y), C(t.color, .85f), t.b.c_str()); }
        d->PopClipRect();
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(mo.cols * (z + g), mo.filas * (z + g)));
    const auto a = Acciones();
    std::string& id = c.paginas[pagina][teclaEd];
    std::vector<std::string> op;
    std::string esta = id.empty() ? "Nada" : id;
    for (const auto& x : a) { op.push_back(x.second); if (!x.first.empty() && x.first == id) esta = x.second; }
    std::string x;
    if (esta == id && Con(id, "layout:", x) && x.find('|') != std::string::npos) esta = "Layout " + x.substr(x.find('|') + 1);
    nombre("La tecla elegida hace");
    const int q = Desplegable("acc", esta, op, 340);
    if (q >= 0 && (q == 0 || !a[q].first.empty())) id = a[q].first;
    Casilla("sigue", "En playback, pasar a la página 2", c.sigue, "Al volver a directo regresa a la 1");
    double b = c.brillo;
    if (BarraFila("Brillo", b, 5, 100, 70, std::to_string(c.brillo) + " %", nullptr, 228)) c.brillo = (int)std::lround(b);
    Bot bo;
    if (Boton("Volver a las teclas de fábrica", bo)) c.paginas = PaginasDeFabrica();
}
