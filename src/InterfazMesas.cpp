// Las acciones del programa y quién las maneja: el Stream Deck, las mesas de color y el teclado.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "Interfaz.h"

using namespace ui;

namespace {
struct Accion { const char* id; unsigned num; const char* grupo; const char* nombre; const char* corto; bool repite; const char* atajo; };  // corto: en las mesas con pantalla, nueve letras. atajo: el de fábrica
const Accion kAcciones[] = {
    {"grabar", 1, "Grabación", "Grabar y parar", "Grabar", false, "Ctrl+R"},
    {"trigger", 2, "Grabación", "Armar o desarmar el trigger", "Trigger", false, "Ctrl+T"},
    {"inicio", 3, "Grabación", "Inicio aquí; en playback, In", "Inicio", false, "I"},
    {"marca", 4, "Grabación", "Poner o quitar una marca", "Marca", false, "M"},
    {"toma+", 5, "Grabación", "Toma siguiente", "Toma +", false, ""},
    {"toma-", 6, "Grabación", "Toma anterior", "Toma -", false, ""},
    {"plano+", 7, "Grabación", "Plano siguiente, toma 1", "Plano +", false, ""},
    {"bandera", 8, "Grabación", "Bandera en el último clip", "Bandera", false, "F"},
    {"falso", 9, "Grabación", "El último clip es falso", "Falso", false, ""},
    {"captura", 10, "Grabación", "Captura de la imagen", "Captura", false, "S"},
    {"ensayo", 59, "Grabación", "Grabar un ensayo, y pararlo", "Ensayo", false, "E"},
    {"ultimo", 20, "Playback", "Último clip, o volver a directo", "Ultimo", false, "U"},
    {"directo", 21, "Playback", "Volver a directo", "Directo", false, "D"},
    {"pausa", 22, "Playback", "Reproducir y pausa", "Pausa", false, "Space"},
    {"atras", 90, "Playback", "Hacia atrás; otra vez, más deprisa", "Atras", false, "J"},
    {"alto", 91, "Playback", "Pausa", "Pausa", false, "K"},
    {"adelante", 92, "Playback", "Hacia delante; otra vez, más deprisa", "Adelante", false, "L"},
    {"cuadro-", 23, "Playback", "Cuadro anterior", "Cuadro -", true, "LeftArrow"},
    {"cuadro+", 24, "Playback", "Cuadro siguiente", "Cuadro +", true, "RightArrow"},
    {"cuadro-10", 29, "Playback", "Diez cuadros atrás", "10 atras", true, "Shift+LeftArrow"},
    {"cuadro+10", 30, "Playback", "Diez cuadros adelante", "10 adelan", true, "Shift+RightArrow"},
    {"marca-", 25, "Playback", "Marca anterior", "Marca -", false, "UpArrow"},
    {"marca+", 26, "Playback", "Marca siguiente", "Marca +", false, "DownArrow"},
    {"out", 27, "Playback", "Out", "Out", false, "O"},
    {"guarda", 28, "Playback", "Guardar el look en el clip", "Guardar", false, ""},
    {"privado", 40, "Color", "Privado; al salir, se envía", "Privado", false, "P"},
    {"descarta", 41, "Color", "Descartar los cambios", "Descartar", false, ""},
    {"sincdl", 42, "Color", "Ver sin CDL", "Sin CDL", false, "2"},
    {"limpio", 43, "Color", "Ver limpio, en log", "Limpio", false, "3"},
    {"copiar", 44, "Color", "Copiar look", "Copiar", false, ""},
    {"pegar", 45, "Color", "Pegar look", "Pegar", false, ""},
    {"reset", 46, "Color", "Reset color", "Reset", false, ""},
    {"enlaza", 47, "Color", "Enlazar la cámara elegida", "Enlazar", false, ""},
    {"exp+", 48, "Color", "Exposición +0,1", "Expo +", true, ""},
    {"exp-", 49, "Color", "Exposición −0,1", "Expo -", true, ""},
    {"con+", 50, "Color", "Contraste +0,02", "Contra +", true, ""},
    {"con-", 51, "Color", "Contraste −0,02", "Contra -", true, ""},
    {"sat+", 52, "Color", "Saturación +0,02", "Satur +", true, ""},
    {"sat-", 53, "Color", "Saturación −0,02", "Satur -", true, ""},
    {"cortina", 54, "Cámaras", "Cortinilla con una referencia", "Comparar", false, "W"},
    {"guias", 55, "Cámaras", "Guías de encuadre", "Guias", false, "G"},
    {"nodo", 56, "Color", "Apagar o encender el nodo elegido", "Nodo", false, "N"},
    {"nodo_copia", 57, "Color", "Copiar el nodo elegido", "Copia nodo", false, ""},
    {"nodo_pega", 58, "Color", "Pegar el nodo en los clips elegidos", "Pega nodo", false, ""},
    {"cam_sig", 60, "Cámaras", "Cámara siguiente", "Camara +", false, "C"},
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
int MandoDe(const std::string& rueda) { return rueda == "exp" ? MExp : rueda == "con" ? MCon : rueda == "sat" ? MSat : rueda == "temp" ? MTemp : rueda == "tinte" ? MTinte : -1; }
bool SoloNumeros(const std::string& v) { return !v.empty() && v.find_first_not_of("0123456789") == std::string::npos; }
std::string Signo(double v, int dec) { return (v > .004 ? "+" : "") + ConComa(v, dec); }
}  // namespace

// ------------------------------------------------------------------ lo que comparten la pantalla, las mesas y el Stream Deck
void Interfaz::PonPrivado(Camara& c) {  // se activa y, al volver a pulsar, se envía lo que se haya cambiado
    const auto unidas = m.Unidas(c);
    bool cambiado = c.privado && !IgualLook(c.look, c.enviado);
    for (const Camara* q : unidas) cambiado = cambiado || (c.privado && !IgualLook(q->look, q->enviado));
    if (c.privado) Avisa(cambiado ? std::string("Look de la cámara ") + c.L() + " enviado. La LUT box todavía no se conecta en esta versión" : "Fuera de privado, sin cambios");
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
    if (id == "grabar") m.Graba(!m.grabando || m.ensayo);
    else if (id == "ensayo") { if (m.grabando && !m.ensayo) return false; m.Ensaya(); }
    else if (id == "atras" || id == "alto" || id == "adelante") { if (!t || m.grabando) return false; m.Jkl(g, id == "atras" ? -1 : id == "alto" ? 0 : 1); }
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
        Avisa(k.Nombre() + (id == "bandera" ? (k.bandera ? ": con bandera" : ": sin bandera") : (k.falso ? ": clip falso" : ": ya no es falso")));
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
    else if (Con(id, "cuadro", x)) { if (!t) return false; m.Paso(g, atoi(x.size() > 1 ? x.c_str() : (x + "1").c_str())); }
    else if (id == "marca-" || id == "marca+") { if (!t) return false; m.SaltaMarca(g, id == "marca+" ? 1 : -1); }
    else if (id == "out") { if (!t || m.grabando) return false; m.PonOut(g); }
    else if (id == "guarda") { if (c.play.empty() || !Pendiente(c)) return false; GuardaEnClip(c); }
    else if (id == "privado") { if (!c.play.empty()) return false; PonPrivado(c); }
    else if (id == "descarta") { if (!Pendiente(c)) return false; Descarta(c); }
    else if (id == "sincdl") c.vista = c.vista == 1 ? 0 : 1;
    else if (id == "limpio") c.vista = c.vista == 2 ? 0 : 2;
    else if (id == "nodo_copia") {
        const Look l = m.LookDe(c);
        if (nodo < 0 || nodo >= (int)l.nodos.size() || l.nodos[nodo].Fijo()) return false;
        m.CopiaNodoDe(c, nodo);
        Avisa("Nodo copiado: " + NombreNodo(m.nodoCopiado.n) + ". Elige los clips y clic derecho › «Pegar nodo»");
    }
    else if (id == "nodo_pega") {  // sin ningún clip elegido, en la cámara
        if (!m.nodoCopiado.hay) return false;
        if (sel.empty()) PegaNodoAqui();
        else Avisa(m.PegaNodoEn(sel, Motor::Pega));
    }
    else if (id == "copiar") { m.portapapeles = m.LookDe(c); m.hayPortapapeles = true; Avisa("Look copiado"); }
    else if (id == "pegar") { if (!m.hayPortapapeles) return false; m.PonLookUnidas(c, m.portapapeles); nodo = -1; }
    else if (id == "reset") { const Look a = m.LookDe(c); Look l = a; ResetColor(l); const std::string no = m.Reparte(c, a, l); if (!no.empty()) Avisa(no); }
    else if (id == "enlaza") { if (EsRef(c.id) || m.cams.size() < 2) return false; c.unida = !c.unida; }
    else if (id == "exp+" || id == "exp-") { const double d = id == "exp+" ? .1 : -.1; Mueve([&](Mandos& q) { MueveMando(q, MExp, d, false); if (std::fabs(q.exp) < 1e-9) q.exp = 0; }); }
    else if (id == "con+" || id == "con-") { const double d = id == "con+" ? .02 : -.02; Mueve([&](Mandos& q) { MueveMando(q, MCon, d, false); if (std::fabs(q.con - 1) < 1e-9) q.con = 1; }); }
    else if (id == "sat+" || id == "sat-") { const double d = id == "sat+" ? .02 : -.02; Mueve([&](Mandos& q) { MueveMando(q, MSat, d, false); if (std::fabs(q.sat - 1) < 1e-9) q.sat = 1; }); }
    else if (id == "cortina") { if (Comparando(c)) c.cortina = false; else if (!PonCortina(c)) return false; }
    else if (id == "nodo") {
        const Look antes = m.LookDe(c);
        Look l = antes;
        if (nodo < 0 || nodo >= (int)l.nodos.size() || l.nodos[nodo].Fijo()) return false;
        l.nodos[nodo].apagado = !l.nodos[nodo].apagado;
        const std::string no = m.Reparte(c, antes, l);
        if (!no.empty()) Avisa(no);
    }
    else if (id == "guias") {
        LayoutConfig* l = LayoutAhora();
        int n = 0, con = 0;
        for (const auto& k : l->layers) if (!k.kind && k.input == c.N()) { ++n; con += k.guias; }
        if (!n) return false;
        for (auto& k : l->layers) if (!k.kind && k.input == c.N()) k.guias = con < n;
    }
    else if (id == "cam_sig") {
        size_t i = 0;
        while (i < m.cams.size() && m.cams[i].id != cam) ++i;
        cam = m.cams[(i + 1) % m.cams.size()].id;
        nodo = -1;
    } else if (Con(id, "cam:", x)) { if (!quien(x)) return false; cam = x[0]; nodo = -1; }
    else if (Con(id, "rec:", x)) { Camara* q = quien(x); if (!q) return false; m.Graba(!q->rec, q->id); }
    else if (Con(id, "trae:", x)) { Camara* q = quien(x); if (!q || q == &c) return false; m.PonLookUnidas(c, m.LookDe(*q)); nodo = -1; }
    else if (Con(id, "ve:", x)) {  // ve:salida|cámara
        const size_t p = x.find('|');
        const int s = atoi(x.c_str());
        if (p == std::string::npos || p + 2 != x.size() || s < 0 || s >= (int)m.salidas.size() || !(EsRef(x[p + 1]) ? m.Tr(x[p + 1]) != nullptr : m.Busca(x[p + 1]) != nullptr)) return false;
        m.salidas[s].layout = std::string("=") + x[p + 1];
    } else if (Con(id, "ruta:", x)) { if (!m.Combina(x)) return false; }
    else if (Con(id, "layout+:", x) || Con(id, "vivo:", x) || Con(id, "hdr:", x)) {
        const int n = atoi(x.c_str());
        if (n < 0 || n >= (int)m.salidas.size()) return false;
        Salida& s = m.salidas[n];
        if (id[0] == 'v') s.directo = !s.directo;
        else if (id[0] == 'h') s.rango = s.rango == "HDR" ? "SDR" : "HDR";
        else {
            const auto& l = m.cfg.layouts;
            size_t i = 0;
            while (i < l.size() && l[i].name != s.layout) ++i;
            if (l.empty()) return false;
            s.layout = l[i < l.size() ? (i + 1) % l.size() : 0].name;
        }
    } else if (Con(id, "rueda:", x)) {  // pulsar una rueda: restablece lo suyo
        const int que = MandoDe(x);
        if (que < 0) return Haz(x == "cuadro" ? "pausa" : x == "cortina" ? "cortina" : "marca");
        Mueve([&](Mandos& q) { CeroMando(q, que, m.mesas.sop); });
    }
    else if (Con(id, "layout:", x)) {  // layout:salida|layout
        const size_t p = x.find('|');
        const int s = atoi(x.c_str());
        if (p == std::string::npos || s < 0 || s >= (int)m.salidas.size() || !m.Layout(x.substr(p + 1))) return false;
        m.salidas[s].layout = x.substr(p + 1);
    } else return false;
    return true;
}

void Interfaz::Gira(const std::string& id, int pasos) {
    std::string x;
    if (!Con(id, "rueda:", x) || !pasos) return;
    const int que = MandoDe(x);
    if (que >= 0) { const double d = pasos * (que == MExp ? .05 : que == MCon || que == MSat ? .01 : .02); Mueve([&](Mandos& q) { MueveMando(q, que, d, m.mesas.sop); }); return; }
    if (x == "cortina") { Camara& c = m.Cam(cam); if (Comparando(c) || PonCortina(c)) c.cortePos = std::clamp(c.cortePos + pasos * .02, 0.0, 1.0); return; }
    const char g = Linea();
    if (!m.Tr(g)) return;
    if (x == "cuadro") m.Paso(g, pasos);
    else if (x == "marca") for (int i = 0; i < std::abs(pasos); ++i) m.SaltaMarca(g, pasos > 0 ? 1 : -1);
}

std::string Interfaz::NombreLayout(const std::string& l) const { const char c = SoloDe(l); return !c ? l : EsRef(c) ? "Solo la " + NombreDe(c) : std::string("Solo la cámara ") + LetraDe(c); }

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
    if (id == "grabar") { k.dibujo = Tecla::Rec; k.color = 0xff6b5c; k.a = "Grabar"; if (m.grabando && !m.ensayo) { enciende(0xb8322b); k.a = "Parar"; k.b = MinSeg(m.Grabado()); } }
    else if (id == "ensayo") { k.a = "Ensayo"; vale = !m.grabando || m.ensayo; if (m.ensayo) { enciende(0x5c4a15, kAmbar); k.b = MinSeg(m.Grabado()); } }
    else if (id == "trigger") {
        bool llega = false;
        for (const auto& q : m.cams) llega = llega || q.dato.rec >= 0;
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
    else if (id == "atras" || id == "alto" || id == "adelante") {
        const int v = t ? t->vel : 1;
        k.a = id == "atras" ? "Atrás" : id == "alto" ? "Pausa" : "Adelante";
        k.dibujo = id == "alto" ? Tecla::Pausa : Tecla::Nada;
        vale = t && !m.grabando;
        if (vale && id != "alto" && !t->pausa && (v < 0) == (id == "atras")) { enciende(0x2f6b46); k.b = std::to_string(std::abs(v)) + "×"; }
        if (vale && id == "alto" && t->pausa) enciende(kAzul);
    }
    else if (Con(id, "cuadro", x)) { k.dibujo = x[0] == '+' ? Tecla::CuadroAlante : Tecla::CuadroAtras; k.a = x.size() > 1 ? "Diez" : "Cuadro"; vale = t; }
    else if (id == "marca-" || id == "marca+") { k.dibujo = id == "marca+" ? Tecla::MarcaAlante : Tecla::MarcaAtras; k.a = "Marca"; vale = t; }
    else if (id == "out") { k.a = "Out"; vale = t && !m.grabando; }
    else if (id == "guarda") { k.a = "Guardar\nlook"; vale = !c.play.empty() && Pendiente(m.Cam(cam)); if (vale) enciende(kAzul); }
    else if (id == "privado") { k.a = "Privado"; vale = c.play.empty(); if (vale && c.privado) { enciende(0x5c4a15, kAmbar); k.b = Pendiente(m.Cam(cam)) ? "Enviar" : "Activado"; } }
    else if (id == "descarta") { k.a = "Descartar"; vale = Pendiente(m.Cam(cam)); }
    else if (id == "sincdl" || id == "limpio") { k.a = id == "limpio" ? "Limpio" : "Sin CDL"; if (c.vista == (id == "limpio" ? 2 : 1)) enciende(0x5c4a15, kAmbar); }
    else if (id == "nodo_copia") { const Look l = m.LookDe(c); k.a = "Copiar\nnodo"; vale = nodo >= 0 && nodo < (int)l.nodos.size() && !l.nodos[nodo].Fijo(); }
    else if (id == "nodo_pega") { k.a = "Pegar\nnodo"; vale = m.nodoCopiado.hay; k.b = !vale || sel.empty() ? "" : sel.size() == 1 ? "1 clip" : std::to_string(sel.size()) + " clips"; }
    else if (id == "copiar") k.a = "Copiar\nlook";
    else if (id == "pegar") { k.a = "Pegar\nlook"; vale = m.hayPortapapeles; }
    else if (id == "reset") k.a = "Reset\ncolor";
    else if (id == "enlaza") { k.a = "Enlazar"; vale = !ref && m.cams.size() > 1; if (!ref) k.b = NombreDe(c.id); if (vale && c.unida) enciende(0x5c4a15, kAmbar); }
    else if (id == "cortina") { const bool on = Comparando(c); k.a = "Cortinilla"; vale = on || !ParaComparar(c).empty(); if (on) { enciende(0x4a3a66); k.b = NombreDe(c.con); } }
    else if (id == "nodo") {
        const Look& l = m.LookDe(c);
        const bool hay = nodo >= 0 && nodo < (int)l.nodos.size() && !l.nodos[nodo].Fijo();
        const char* tipos[] = {"IDT", "CDL", "Hue", "Curvas", "LUT", "ODT"};
        if (hay) k.a = std::string("Nodo ") + tipos[(int)l.nodos[nodo].t];
        k.b = !hay ? "—" : l.nodos[nodo].apagado ? "Apagado" : "Encendido";
        if (hay && l.nodos[nodo].apagado) enciende(0x4a4018, kAmbar);
    }
    else if (id == "guias") {
        k.a = "Guías";
        vale = false;
        if (!m.cfg.layouts.empty()) for (const auto& q : m.cfg.layouts[std::clamp(layout, 0, (int)m.cfg.layouts.size() - 1)].layers) if (!q.kind && q.input == c.N()) { vale = true; if (q.guias) enciende(kAzul); }
    }
    else if (id == "cam_sig") { k.a = "Cámara"; k.b = ref ? NombreDe(c.id) : std::string(1, c.L()); }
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
        k.a = "Cám. " + (q ? std::string(1, q->L()) : x);
        vale = q != nullptr;
        if (q) {
            k.b = q->rec ? "Grabando" : !q->play.empty() ? "Playback" : q->privado ? "Privado" : "Directo";
            if (cam == q->id) enciende(q->rec ? 0xb8322b : q->play.empty() ? kAzul : 0x2f6b46);
            else if (q->rec) enciende(0x5a2422, 0xffb3ab);
        }
    } else if (Con(id, "rec:", x)) {
        const Camara* q = quien(x);
        k.dibujo = Tecla::Rec;
        k.a = "Solo " + (q ? std::string(1, q->L()) : x);
        k.color = 0xff6b5c;
        vale = q != nullptr;
        if (q && q->rec) enciende(0xb8322b);
    } else if (Con(id, "trae:", x)) { const Camara* q = quien(x); k.a = "Look\nde la " + (q ? std::string(1, q->L()) : x); vale = q && q != &c; }
    else if (Con(id, "rueda:", x)) {
        const int que = MandoDe(x);
        if (que >= 0) {
            const Look l = m.LookDe(c);
            int i = -1;
            for (int j : Secuencia(l, l.salidas[0])) if (l.nodos[j].t == Nodo::Cdl && (i < 0 || j == nodo)) i = j;
            bool cero = true;
            const double v = ValorMando(i < 0 ? Mandos() : l.nodos[i].g, que, m.mesas.sop, cero);
            k.a = que == MExp ? "Exposición" : que == MCon ? "Contraste" : que == MSat ? "Saturación" : que == MTemp ? "Temperatura" : "Tinte";
            k.b = que == MCon || que == MSat ? ConComa(v, 2) : Signo(v, 2);
        } else if (x == "cortina") { k.a = "Cortinilla"; const bool on = Comparando(c); vale = on || !ParaComparar(c).empty(); k.b = on ? std::to_string((int)std::lround(c.cortePos * 100)) + " %" : ""; }
        else { k.a = x == "cuadro" ? "Cuadro" : "Marcas"; vale = t; k.b = t ? MinSeg(t->t) : ""; }
    } else if (Con(id, "ve:", x) || Con(id, "layout+:", x) || Con(id, "vivo:", x) || Con(id, "hdr:", x)) {
        const int s = atoi(x.c_str());
        vale = s >= 0 && s < (int)m.salidas.size();
        const Salida* q = vale ? &m.salidas[s] : nullptr;
        k.b = q ? q->nombre : "";
        if (id[0] == 'l') { k.a = q ? NombreLayout(q->layout) : "?"; k.color = kAzulClaro; }
        else if (id[0] == 'h') { k.a = q ? q->rango : "?"; if (q && q->rango == "HDR") enciende(0x5c4a15, kAmbar); }
        else if (id[1] == 'i') { k.a = "Siempre\ndirecto"; if (q && q->directo) enciende(kAzul); }
        else {
            const char q2 = x.back();
            k.a = EsRef(q2) ? NombreDe(q2) : std::string("Cám. ") + LetraDe(q2);
            vale = vale && (EsRef(q2) ? m.Tr(q2) != nullptr : m.Busca(q2) != nullptr);
            if (vale && SoloDe(q->layout) == q2) enciende(kAzul);
        }
    }
    else if (Con(id, "ruta:", x)) {
        k.a = x;
        k.b = "Router";
        vale = false;
        for (const auto& q : m.router.comb) if (q.nombre == x) { vale = m.rou.dentro; if (vale && m.EsComb(q)) enciende(kAzul); }
    }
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
    for (const auto& c : m.cams) v.push_back({std::string("cam:") + c.id, std::string("Elegir la cámara ") + c.L()});
    if (m.cams.size() > 1) for (const auto& c : m.cams) v.push_back({std::string("rec:") + c.id, std::string("Grabar solo la ") + c.L()});
    if (m.cams.size() > 1) for (const auto& c : m.cams) v.push_back({std::string("trae:") + c.id, std::string("Poner el look de la ") + c.L()});
    for (size_t s = 0; s < m.salidas.size(); ++s) {
        const std::string n = std::to_string(s);
        v.push_back({"", "#Salida " + m.salidas[s].nombre});
        v.push_back({"layout+:" + n, "Layout siguiente"});
        for (const auto& l : m.cfg.layouts) v.push_back({"layout:" + n + "|" + l.name, "Layout " + l.name});
        for (const auto& c : m.cams) v.push_back({"ve:" + n + "|" + c.id, NombreLayout(std::string("=") + c.id)});
        for (size_t i = 0; i < m.refs.size(); ++i) v.push_back({"ve:" + n + "|" + (char)('1' + i), NombreLayout(std::string("=") + (char)('1' + i))});
        v.push_back({"vivo:" + n, "Siempre en directo, sí o no"});
        v.push_back({"hdr:" + n, "SDR o HDR"});
    }
    if (!m.router.comb.empty()) v.push_back({"", "#Router de vídeo"});
    for (const auto& c : m.router.comb) v.push_back({"ruta:" + c.nombre, c.nombre});
    return v;
}

// ------------------------------------------------------------------ una vez por cuadro
void Interfaz::DefineTangent() {
    const bool sop = m.mesas.sop;
    const std::string clave = sop ? "sop" : "lgg";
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
    std::vector<Tangent::Mando> en;
    const char* sitio[] = {"izquierda", "centro", "derecha"};
    for (int i = 0; i < 9; ++i) {
        const std::string n = i % 3 == 2 ? std::string("Aro, ") + sitio[i / 3] : std::string("Bola, ") + sitio[i / 3] + (i % 3 ? ", arriba y abajo" : ", de lado");
        en.push_back({kIdEncoder + (unsigned)i, n, (i % 3 == 2 ? "Aro " : i % 3 ? "Bola Y" : "Bola X") + std::to_string(i / 3 + 1), -1, 1, .001});
    }
    mandos.push_back({"Bolas y aros de la mesa", en});
    bot.push_back({"Botones de la mesa", {{kIdBoton, "Boton A", "Boton A"}, {kIdBoton + 1, "Boton B", "Boton B"}}});
    tangent->Define(mandos, bot, kIdEncoder, kIdBoton);
}

int Interfaz::CapaMesa() const {
    for (int i = 1; i >= 0; --i) if (mesaOn_[i] && m.mesas.boton[i].que == 1) return i + 1;
    return 0;
}
std::string Interfaz::AvisoMesa() const {
    std::string s;
    for (int i = 0; i < 2; ++i) if (mesaOn_[i] && m.mesas.boton[i].que) s += (s.empty() ? "con " : " y ") + std::string(1, (char)('A' + i));
    return s;
}
void Interfaz::PulsaMesa(int i, bool si) {
    const auto& b = m.mesas.boton[i];
    if (si == mesaBaja_[i]) return;
    mesaBaja_[i] = si;
    if (!b.que) return;
    const bool dos = b.que == 1 || b.accion == "sincdl" || b.accion == "limpio" || b.accion == "cortina" || b.accion == "privado";  // lo que se pone y se quita
    if (!dos) { if (si) Haz(b.accion); return; }
    if (b.interruptor && !si) return;  // al soltarlo no pasa nada
    const bool antes = mesaOn_[i];
    mesaOn_[i] = b.interruptor ? !antes : si;
    if (b.que == 1) { if (mesaOn_[i] && m.mesas.boton[1 - i].que == 1) mesaOn_[1 - i] = false; return; }  // el último manda
    if (antes == mesaOn_[i]) return;
    Camara& c = m.Cam(cam);
    if (b.accion == "sincdl") c.vista = mesaOn_[i] ? 1 : 0;
    else if (b.accion == "limpio") c.vista = mesaOn_[i] ? 2 : 0;
    else if (b.accion == "cortina") { if (!mesaOn_[i]) c.cortina = false; else if (!PonCortina(c)) mesaOn_[i] = false; }
    else if (!Haz(b.accion)) mesaOn_[i] = false;
}
void Interfaz::Mesas() {
    ConfigMesas& c = m.mesas;
    const double ahora = m.Reloj();
    if (tangent) {
        DefineTangent();
        std::vector<Tangent::Suceso> mueve;
        // lo que mueve de verdad una bola o un aro ahora; −1, nada del color
        auto deEncoder = [&](unsigned id) { const int i = (int)(id - kIdEncoder), k = CapaMesa(); const auto& s = c.capa[k][i / 3]; return i % 3 == 2 ? MandoDeAro(s.aro) : MandoDeBola(s.bola, i % 3 == 1); };
        auto escala = [&](int que) { if (que < MExp && que % 6 == MAro) { const Rueda& r = RuedaDe(c.sop, que / 6); return (r.max - r.min) / 2; } return que == MExp ? 3. : que == MCon ? .5 : 1.; };
        auto aplica = [&] {  // todo lo de este cuadro, de una vez
            if (mueve.empty()) return;
            Mueve([&](Mandos& g) {
                for (const auto& s : mueve) {
                    const int que = (int)(s.id - kIdMando);
                    if (s.que == Tangent::Suceso::Restablece) CeroMando(g, que, c.sop);
                    else MueveMando(g, que, s.cuanto * (que < MExp && que % 6 <= MBolaY ? c.bolas : c.aros), c.sop);
                }
            });
            mueve.clear();
        };
        for (const auto& s : tangent->Toma()) {
            if (s.id >= kIdEncoder && s.id < kIdEncoder + 9) {
                const int i = (int)(s.id - kIdEncoder), que = deEncoder(s.id);
                Tangent::Suceso x = s;
                if (i % 3 == 2) x.cuanto = -x.cuanto;  // en la Ripple el aro cuenta al revés: hacia la derecha tiene que subir (comprobado por Edu)
                if (que >= 0) { x.id = kIdMando + (unsigned)que; x.cuanto *= escala(que); mueve.push_back(x); }
                else if (i % 3 == 2 && s.que == Tangent::Suceso::Mueve) {
                    const int aro = c.capa[CapaMesa()][i / 3].aro;
                    if (aro == kAroCortina) { Camara& q = m.Cam(cam); if (Comparando(q)) q.cortePos = std::clamp(q.cortePos + x.cuanto * c.aros, 0.0, 1.0); }
                    else if (aro == kAroCuadro && m.Tr(Linea())) { mesaCuadro_ += x.cuanto * c.aros * 60; const int n = (int)mesaCuadro_; if (n) { mesaCuadro_ -= n; m.Paso(Linea(), n); } }
                }
            }
            else if (s.id == kIdBoton || s.id == kIdBoton + 1) { aplica(); PulsaMesa((int)(s.id - kIdBoton), s.que == Tangent::Suceso::Pulsa); }
            else if (s.que == Tangent::Suceso::Mueve || s.que == Tangent::Suceso::Restablece) { if (s.id >= kIdMando && s.id < kIdMando + kMandos) mueve.push_back(s); }
            else if (s.que == Tangent::Suceso::Pulsa) { aplica(); Haz(AccionDe(s.id - kIdAccion)); }
        }
        aplica();
        const Camara& k = m.Cam(cam);
        const Look l = m.LookDe(k);
        int i = nodo >= 0 && nodo < (int)l.nodos.size() && l.nodos[nodo].t == Nodo::Cdl ? nodo : -1;
        if (i < 0) for (int j : Secuencia(l, l.salidas[0])) if (l.nodos[j].t == Nodo::Cdl) { i = j; break; }
        const Mandos g = i < 0 ? Mandos() : l.nodos[i].g;
        std::map<unsigned, Tangent::Valor> v;
        for (int q = 0; q < kMandos; ++q) { Tangent::Valor x; x.v = (float)ValorMando(g, q, c.sop, x.cero); v[kIdMando + q] = x; }
        for (unsigned q = kIdEncoder; q < kIdEncoder + 9; ++q) { const int que = deEncoder(q); v[q] = que < 0 ? Tangent::Valor() : v[kIdMando + (unsigned)que]; }
        if (!tangent->Conectada()) for (int q = 0; q < 2; ++q) if (mesaBaja_[q]) PulsaMesa(q, false);  // se ha ido apretado: que no se quede puesto
        tangent->Valores(v);
        tangent->Textos({EsRef(k.id) ? NombreDe(k.id) : std::string("Camara ") + k.L(), k.play.empty() ? l.nombre : m.pr.NombreDe(k.play), k.privado ? "Privado" : m.grabando ? "Grabando" : k.play.empty() ? "Directo" : "Playback"});
    }
    if (deck) {
        if (ahora - lista_ > 1) {  // lo que se puede elegir en el programa de Elgato
            lista_ = ahora;
            std::vector<StreamDeck::Opcion> v;
            std::string titulo, x;
            for (const auto& a : Acciones()) {
                if (a.first.empty()) { if (a.second[0] == '#') titulo = a.second.substr(1); continue; }
                const Accion* q = Busca(a.first);
                const std::string g = q ? q->grupo : "";
                v.push_back({g == "Grabación" ? "grabacion" : g == "Playback" ? "playback" : g == "Color" ? "color" : q || Con(a.first, "cam:", x) || Con(a.first, "rec:", x) || Con(a.first, "trae:", x) ? "camara" : "salida", titulo, a.first, a.second});
            }
            const std::pair<const char*, const char*> r[] = {{"exp", "Exposición"}, {"con", "Contraste"}, {"sat", "Saturación"}, {"temp", "Temperatura"}, {"tinte", "Tinte"}, {"cuadro", "Cuadro a cuadro"}, {"marca", "De marca en marca"}, {"cortina", "Cortinilla"}};
            for (const auto& y : r) v.push_back({"rueda", MandoDe(y.first) >= 0 ? "Color" : y.first == std::string("cortina") ? "Cámaras" : "Playback", std::string("rueda:") + y.first, y.second});
            deck->Lista(v);
        }
        for (const auto& s : deck->Toma()) {
            if (s.que == StreamDeck::Suceso::Suelta) { if (s.id.empty() || s.id == repite_) repite_.clear(); continue; }
            if (s.que == StreamDeck::Suceso::Gira) { Gira(s.id, s.pasos); continue; }
            if (!Haz(s.id)) deck->No(s.id);
            const Accion* a = Busca(s.id);
            repite_ = a && a->repite ? s.id : "";
            suelta_ = ahora + .4;
        }
        if (!repite_.empty() && ahora >= suelta_) { Haz(repite_); suelta_ = ahora + .08; }  // mientras se mantiene pulsada
        std::map<std::string, Tecla> t;
        for (const auto& id : deck->Pide()) t[id] = TeclaDe(id);
        deck->Pon(t);
    }
}

// ------------------------------------------------------------------ el teclado
namespace {
// «Ctrl+Shift+LeftArrow» ↔ la combinación de Dear ImGui. Se guarda con sus nombres, que no cambian de una versión a otra
int CombinacionDe(const std::string& s) {
    int mods = 0;
    size_t p = 0;
    for (size_t e; (e = s.find('+', p)) != std::string::npos && e + 1 < s.size(); p = e + 1) {
        const std::string q = s.substr(p, e - p);
        mods |= q == "Ctrl" ? ImGuiMod_Ctrl : q == "Shift" ? ImGuiMod_Shift : q == "Alt" ? ImGuiMod_Alt : q == "Super" ? ImGuiMod_Super : 0;
    }
    const std::string k = s.substr(p);
    if (k.empty()) return 0;
    for (int i = ImGuiKey_NamedKey_BEGIN; i < ImGuiKey_NamedKey_END; ++i) if (k == ImGui::GetKeyName((ImGuiKey)i)) return mods | i;
    return 0;
}
std::string TextoDe(int c) {
    std::string s;
    if (c & ImGuiMod_Ctrl) s += "Ctrl+";
    if (c & ImGuiMod_Shift) s += "Shift+";
    if (c & ImGuiMod_Alt) s += "Alt+";
    if (c & ImGuiMod_Super) s += "Super+";
    return s + ImGui::GetKeyName((ImGuiKey)(c & ~ImGuiMod_Mask_));
}
std::string Bonito(std::string s) {  // para enseñarlo
    const bool mac = ImGui::GetIO().ConfigMacOSXBehaviors;
    const std::pair<const char*, const char*> v[] = {{"LeftArrow", "←"}, {"RightArrow", "→"}, {"UpArrow", "↑"}, {"DownArrow", "↓"}, {"Space", "Espacio"}, {"Ctrl+", mac ? "Cmd + " : "Ctrl + "}, {"Shift+", "Mayús + "}, {"Alt+", mac ? "Opción + " : "Alt + "}, {"Super+", mac ? "Ctrl + " : "Win + "},
                                                     {"PageUp", "Re Pág"}, {"PageDown", "Av Pág"}, {"Home", "Inicio"}, {"End", "Fin"}, {"Keypad", "Num "}, {"Enter", "Intro"}};
    for (const auto& x : v) { const size_t p = s.find(x.first); if (p != std::string::npos) s.replace(p, std::strlen(x.first), x.second); }
    return s;
}
// Las que ya hacen otra cosa y no se pueden usar
const char* Reservada(int c) {
    const int k = c & ~ImGuiMod_Mask_, mods = c & ImGuiMod_Mask_;
    if (k == ImGuiKey_Escape || k == ImGuiKey_Tab || k == ImGuiKey_Enter || k == ImGuiKey_KeypadEnter) return "Esa tecla no se puede usar";
    if (k == ImGuiKey_Delete || k == ImGuiKey_Backspace) return "Esa tecla borra";
    if (mods == ImGuiMod_Ctrl && (k == ImGuiKey_A || k == ImGuiKey_C || k == ImGuiKey_V || k == ImGuiKey_D || k == ImGuiKey_X || k == ImGuiKey_Z)) return "Esa combinación ya sirve para elegir, copiar y pegar";
    return nullptr;
}
}  // namespace

std::string Interfaz::AtajoDe(const std::string& id) const {
    const auto i = m.mesas.atajos.find(id);
    if (i != m.mesas.atajos.end()) return i->second;
    const Accion* a = Busca(id);
    return a ? a->atajo : "";
}

const char* Interfaz::ConAtajo(const std::string& texto, const std::string& id, bool boton) {
    const std::string a = AtajoDe(id);
    std::string& s = conAtajo_[conAtajoN_ = (conAtajoN_ + 1) % 4];
    s = a.empty() ? texto : texto.empty() ? Bonito(a) : texto + (boton ? "  ·  " : ". Atajo: ") + Bonito(a);
    return s.c_str();
}

void Interfaz::Teclas() {
    if (!teclasN_ || teclasDe_ != m.mesas.atajos) {
        teclasDe_ = m.mesas.atajos;
        teclas_.clear();
        for (const auto& a : kAcciones) if (const int c = CombinacionDe(AtajoDe(a.id))) teclas_.push_back({c, a.id});
        for (const auto& x : teclasDe_) if (!Busca(x.first)) if (const int c = CombinacionDe(x.second)) teclas_.push_back({c, x.first});
        teclasN_ = teclas_.size();
    }
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || pantalla != Principal) return;
    for (const auto& x : teclas_) {
        if ((x.first & ImGuiMod_Mask_) != io.KeyMods) continue;
        const Accion* a = Busca(x.second);
        if (ImGui::IsKeyPressed((ImGuiKey)(x.first & ~ImGuiMod_Mask_), a && a->repite)) { Haz(x.second); return; }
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
    const int r = Segmentos("lgg", {"Lift · Gamma · Gain", "Offset · Power · Slope"}, c.sop, {}, 30, true, 340);
    if (r >= 0) c.sop = r == 1;
    if (tangent && ImGui::GetTime() - tMapa_ > 2) { tMapa_ = ImGui::GetTime(); mapaPropio_ = tangent->MapaPropio(); }
    if (mapaPropio_) {
        Aviso("Hay un mapa hecho en Tangent Mapper, y manda sobre lo de aquí.", kAmbar, 0x33301f);
        Bot q;
        q.tip = "El de Tangent Mapper se aparta en su carpeta, sin borrarlo";
        if (Boton("Usar lo de aquí", q)) { tangent->QuitaMapaPropio(); tMapa_ = -9; }
        Hueco(1, 4);
    }
    // ---- los botones A y B
    std::vector<std::string> op = {"Sin uso", "Cambiar aros y bolas"}, id = {"", ""};
    for (const auto& a : Acciones()) {
        std::string x;
        if (a.first.empty() ? a.second[0] != '#' || !a.second.compare(0, 8, "#Salida ") || !a.second.compare(0, 7, "#Router") : a.first.find(':') != std::string::npos && !Con(a.first, "cam:", x) && !Con(a.first, "rec:", x) && !Con(a.first, "trae:", x)) continue;
        op.push_back(a.second);
        id.push_back(a.first);
    }
    bool capas = false;
    for (int i = 0; i < 2; ++i) {
        auto& b = c.boton[i];
        const std::string n = std::string("Botón ") + (char)('A' + i);
        nombre(n.c_str(), "De la Ripple y de la Element Tk");
        size_t k = b.que == 2 ? 2 : (size_t)b.que;
        if (b.que == 2) while (k < id.size() && id[k] != b.accion) ++k;
        const int q = Desplegable(n.c_str(), k < op.size() ? op[k] : "?", op, 200);
        if (q == 0 || q == 1 || (q > 1 && !id[q].empty())) { b.que = std::min(q, 2); b.accion = q > 1 ? id[q] : ""; mesaOn_[i] = false; if (q == 1) capaMesaEd = i + 1; }
        if (b.que == 1 || (b.que == 2 && (b.accion == "sincdl" || b.accion == "limpio" || b.accion == "cortina" || b.accion == "privado"))) {
            ImGui::SameLine();
            const int s = Segmentos(("m" + n).c_str(), {"Botón", "Interruptor"}, b.interruptor ? 1 : 0, {"Solo mientras lo aprietas", "Una pulsación lo pone y otra lo quita"}, 30, true, 184);
            if (s >= 0) { b.interruptor = s == 1; mesaOn_[i] = false; }
        }
        capas = capas || b.que == 1;
    }
    // ---- qué mueve cada uno
    if (capaMesaEd && c.boton[capaMesaEd - 1].que != 1) capaMesaEd = 0;
    if (capas) {
        nombre("Aros y bolas");
        std::vector<std::string> v = {"Normal"};
        std::vector<int> cual = {0};
        for (int i = 0; i < 2; ++i) if (c.boton[i].que == 1) { v.push_back(std::string("Con ") + (char)('A' + i)); cual.push_back(i + 1); }
        int act = 0;
        for (size_t i = 0; i < cual.size(); ++i) if (cual[i] == capaMesaEd) act = (int)i;
        const int s = Segmentos("capas", v, act, {}, 30, true, 90.f * v.size());
        if (s >= 0) capaMesaEd = cual[s];
    }
    const float an = (ImGui::GetContentRegionAvail().x / S - 20) / 3;
    const char* sitio[] = {"Izquierda", "Centro", "Derecha"};
    for (int i = 0; i < 3; ++i) {
        auto& s = c.capa[capaMesaEd][i];
        if (i) ImGui::SameLine(0, P(10));
        ImGui::BeginGroup();
        Txt(sitio[i], kTexto, 12, true);
        Rotulo("Aro");
        int q = Desplegable(("aro" + std::to_string(i)).c_str(), kAros[s.aro], kAros, an);
        if (q >= 0) s.aro = q;
        Rotulo("Bola");
        q = Desplegable(("bola" + std::to_string(i)).c_str(), kBolas[s.bola], kBolas, an);
        if (q >= 0) s.bola = q;
        ImGui::EndGroup();
    }
    Hueco(1, 4);
    Parrafo("En Tangent Mapper están todos los mandos y todas las acciones, para asignarlos a cualquier otra mesa.", kGris2, 12);
}

void Interfaz::AjustesDeck() {
    auto nombre = [&](const char* n, const char* tip = nullptr) { const float x = ImGui::GetCursorPosX(); TxtFila(n, kGris, 13, false, 30); Tip(tip); ImGui::SameLine(x + P(236)); };
    const int v = deck ? deck->Version() : 0;
    const std::string nota = deck ? deck->Nota() : "";
    Parrafo("Funciona con el programa de Elgato, junto a tus otros plugins.", kGris, 13);
    nombre("Plugin", "Lo pone el programa de Elgato, y se queda para siempre");
    if (v) {
        const size_t n = deck->Pide().size();
        TxtFila(v < StreamDeck::kVersion ? "Hay una versión nueva: vuelve a instalarlo" : "Conectado. Acciones a la vista: " + std::to_string(n), v < StreamDeck::kVersion ? kAmbar : kVerde, 13, false, 30);
    } else TxtFila(nota.empty() ? "No está conectado: falta instalarlo, o el programa de Elgato está cerrado" : nota, nota.empty() ? kTexto : kAmbar, 13, false, 30);
    Bot b;
    b.fondo = kAzul;
    b.tip = "Se abre el programa de Elgato y pregunta si quieres instalarlo";
    if (Boton(v ? "Volver a instalar el plugin" : "Instalar el plugin", b) && !plat::AbreArchivo(plat::BundledPath("ProjectX.streamDeckPlugin"))) Avisa("No se puede abrir: instala antes el programa Stream Deck, de Elgato");
    Hueco(1, 4);
    Parrafo("Después, en el programa de Elgato, «Project X» sale en la lista de la derecha. Arrastra a una tecla el tipo de acción y elige cuál. Cada tecla enseña cómo está lo suyo.", kGris, 13);
    const std::pair<const char*, const char*> g[] = {{"Grabación", "Grabar, ensayo, trigger, inicio aquí, marca, toma, plano, bandera, clip falso y captura"}, {"Playback", "Último clip, directo, pausa, atrás y adelante, cuadro a cuadro, marcas, out y guardar el look"},
                                                     {"Color", "Privado, descartar, sin CDL, limpio, copiar, pegar, reset, exposición, contraste y saturación"}, {"Cámara", "Elegir una, grabar solo una o traer el look de otra"},
                                                     {"Salida", "Qué layout o qué cámara enseña cada salida, siempre en directo, SDR o HDR"}, {"Rueda (Stream Deck +)", "Exposición, contraste, saturación, temperatura, tinte, cuadro a cuadro y marcas"}};
    for (const auto& x : g) { const float y = ImGui::GetCursorPosX(); Txt(x.first, kGris, 13); ImGui::SameLine(y + P(236)); Parrafo(x.second, kTexto, 13); }
}

void Interfaz::AjustesAtajos() {
    Parrafo("Clic en un atajo y pulsa la tecla nueva. Con Supr se queda sin ninguno, y con Esc, como estaba. Todas las acciones están también en el Stream Deck y en las mesas.", kGris, 13);
    Texto("busca", buscaAtajo, ImGui::GetContentRegionAvail().x / S, 30, "Buscar una acción…");
    const auto lista = Acciones();
    auto dice = [&](const std::string& id) { std::string g; for (const auto& a : lista) { if (a.first.empty()) { if (a.second[0] == '#') g = a.second.substr(1); } else if (a.first == id) return g + ": " + a.second; } return id; };
    if (!atajoEd.empty()) {
        const ImGuiIO& io = ImGui::GetIO();
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END && !atajoEd.empty(); ++k) {
            if ((k >= ImGuiKey_LeftCtrl && k <= ImGuiKey_RightSuper) || (k >= ImGuiKey_GamepadStart && k <= ImGuiKey_MouseWheelY) || k >= ImGuiKey_ReservedForModCtrl || !ImGui::IsKeyPressed((ImGuiKey)k, false)) continue;
            const int c = k | io.KeyMods;
            if (k == ImGuiKey_Escape) atajoEd.clear();
            else if (!io.KeyMods && (k == ImGuiKey_Delete || k == ImGuiKey_Backspace)) { m.mesas.atajos[atajoEd] = ""; atajoEd.clear(); }
            else if (const char* no = Reservada(c)) Avisa(no);
            else {
                const std::string s = TextoDe(c);
                for (const auto& a : lista) if (!a.first.empty() && a.first != atajoEd && AtajoDe(a.first) == s) { m.mesas.atajos[a.first] = ""; Avisa("«" + dice(a.first) + "» se queda sin atajo"); }
                m.mesas.atajos[atajoEd] = s;
                atajoEd.clear();
            }
        }
        // lo que vuelve a ser como el de fábrica no se guarda
        for (auto i = m.mesas.atajos.begin(); i != m.mesas.atajos.end();) { const Accion* a = Busca(i->first); if (i->second == (a ? a->atajo : "")) i = m.mesas.atajos.erase(i); else ++i; }
    }
    std::string g;
    const std::string bus = Llano(buscaAtajo);
    ImGui::BeginChild("atajos", ImVec2(0, std::max(P(160), ImGui::GetContentRegionAvail().y - P(40))));
    const float an = ImGui::GetContentRegionAvail().x;
    ImDrawList* d = ImGui::GetWindowDrawList();
    for (const auto& a : lista) {
        if (a.first.empty()) { if (a.second[0] == '#') g = a.second.substr(1); continue; }
        if (!bus.empty() && Llano(g + " " + a.second).find(bus) == std::string::npos) continue;
        ImGui::PushID(a.first.c_str());
        const ImVec2 p = ImGui::GetCursorScreenPos();
        d->AddLine(p, p + ImVec2(an, 0), C(kLinea));
        const float x = ImGui::GetCursorPosX();
        TxtFila(g, kGris2, 11, false, 34);
        ImGui::SameLine(x + P(130));
        TxtFila(a.second, kTexto, 13, false, 34);
        ImGui::SameLine(x + an - P(150));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + P(3));
        const std::string s = AtajoDe(a.first);
        const bool ed = atajoEd == a.first;
        Bot b;
        b.w = 150;
        b.pt = 12;
        b.texto = ed ? kAzulClaro : s.empty() ? kGris2 : kTexto;
        b.borde = ed ? kAcento : 0;
        if (Boton(ed ? "Pulsa la tecla…" : s.empty() ? "—" : Bonito(s).c_str(), b)) atajoEd = ed ? "" : a.first;
        ImGui::PopID();
    }
    const std::pair<const char*, const char*> fijos[] = {{"Elegir varios clips, grupos o referencias", "Mayúsculas o Ctrl/Cmd. En grupos y referencias, también Alt"}, {"Elegir todo lo de esa parte", "Ctrl/Cmd + A: donde hayas hecho el último clic"}, {"No elegir nada", "Esc: donde hayas hecho el último clic"}, {"Copiar y pegar", "Ctrl/Cmd + C y V: en clips y referencias, el look; en capas, la capa"}, {"Eliminar", "Supr: los clips, las referencias o la capa, según dónde hayas hecho el último clic"}, {"Tarjeta o clip siguiente", "↑ y ↓ al escribir el reel o el clip de una entrada"}, {"Ajuste fino en bolas y barras", "Mayúsculas"}, {"Restablecer un mando", "Doble clic, o su flecha ↺"},
                                                         {"Monitor a pantalla completa", "Doble clic o F en su ventana"}, {"Salir de pantalla completa", "Esc"}, {"Medir un punto en el lienzo", "Alt (Option). Con Mayúsculas, todos los valores"}, {"Dejar un marcador", "Alt + clic"},
                                                         {"Ver solo una capa", "Doble clic en ella"}, {"Duplicar una capa", "Ctrl/Cmd + D"}};
    for (const auto& f : fijos) {
        if (!bus.empty() && Llano(std::string("Fijos ") + f.first).find(bus) == std::string::npos) continue;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        d->AddLine(p, p + ImVec2(an, 0), C(kLinea));
        const float x = ImGui::GetCursorPosX();
        TxtFila("Fijos", kGris2, 11, false, 34);
        ImGui::SameLine(x + P(130));
        TxtFila(f.first, kTexto, 13, false, 34);
        ImGui::SameLine(x + P(350));
        TxtFila(f.second, kGris, 12, false, 34);
    }
    ImGui::EndChild();
    if (!m.mesas.atajos.empty()) { Bot b; if (Boton("Volver a los de fábrica", b)) { m.mesas.atajos.clear(); atajoEd.clear(); } }
}
