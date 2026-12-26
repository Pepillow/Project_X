// Playback de uno o varios clips a la vez, referencias, marcas y enlaces de cámaras (Motor.h).
#include <algorithm>
#include <cmath>

#include "Carpeta.h"
#include "Motor.h"

const Clip* Motor::DeClip(const std::string& id) const {
    for (const auto& c : pr.clips) if (c.id == id) return &c;
    return nullptr;
}
Transporte* Motor::Tr(char g) {
    auto i = tr_.find(g);
    return i == tr_.end() || i->second.p.empty() ? nullptr : &i->second;
}
double Motor::CuadroDe(const Transporte& t) const {
    for (const auto& c : cams) if (!t.p.empty() && c.id == t.p[0].cam && c.clip.rep && c.clip.rep->Fps() > 1) return 1 / c.clip.rep->Fps();
    for (const auto& c : refs) if (!t.p.empty() && c.id == t.p[0].cam && c.clip.rep && c.clip.rep->Fps() > 1) return 1 / c.clip.rep->Fps();
    const Clip* k = t.p.empty() ? nullptr : DeClip(t.p[0].clip);
    return 1.0 / (k ? std::max(1, k->fpsTc) : 25);
}
std::string Motor::TcDe(const Transporte& t, double en) const {
    const Clip* k = t.p.empty() ? nullptr : DeClip(t.p[0].clip);
    return k ? TcMas(k->D("tc"), std::lround((en - t.p[0].ini) * k->fpsTc), k->fpsTc) : "";
}

// ------------------------------------------------------------------ cargar y soltar
void Motor::Suelta() {
    std::map<std::string, Look> fuera;
    for (auto i = borrador.begin(); i != borrador.end();) {
        bool hay = false;
        for (const auto* v : {&cams, &refs}) for (const auto& c : *v) hay = hay || c.play == i->first;
        if (hay) { ++i; continue; }
        if (DeClip(i->first)) fuera.insert(*i);
        i = borrador.erase(i);
    }
    if (!fuera.empty()) perdido = fuera;  // el clip se queda como estaba, pero se puede recuperar
}
void Motor::AbreClip(Camara& c, const Clip& k) {
    c.clip.Cierra();
    c.play = k.id;
    c.clip.ruta.clear();
    c.clip.error.clear();
    if (k.archivo.empty()) return;  // grabado de la carta
    if (!c.clip.Abre(k.archivo)) { aviso = k.Nombre() + ": " + c.clip.error; return; }
    if (!c.clip.rep) return;
    c.clip.rep->SetPlaying(false);
    c.clip.rep->SetLoop(false);
    c.clip.rep->SetRange(k.in, k.out);
}

void Motor::Reproduce(const std::string& id, const std::map<std::string, Look>* con) {
    const Clip* q = DeClip(id);
    if (!q) return;
    if (q->sinVideo) { aviso = q->Nombre() + (std::any_of(cerrando_.begin(), cerrando_.end(), [&](const Cerrando& c) { return c.clip == id; }) ? ": su vídeo se está cerrando, espera un momento" : ": no se grabó su imagen, solo los datos"); return; }
    for (auto& c : cams) { c.play.clear(); c.clip.Cierra(); }
    Transporte t;
    for (const auto& j : pr.Juntos(id, &t.como)) {
        const Clip& k = *DeClip(j);
        if (k.sinVideo) continue;
        Camara* c = PorLetra(k.Cam());  // la cámara que lleva su letra
        if (!c) {
            if (j != id) continue;
            c = Busca(elegida);  // ninguna la lleva: sale en la elegida
            if (!c || EsRef(c->id)) c = &cams[0];
        }
        if (!c->play.empty()) continue;
        AbreClip(*c, k);
        Pista p;
        p.cam = c->id;
        p.clip = j;
        p.dur = k.Dur();
        if (p.dur <= 0 && c->clip.rep) p.dur = c->clip.rep->Duration();
        if (p.dur <= 0) p.dur = 1;
        // Dónde empieza cada uno: por trigger, como se grabaron; a mano, con sus in alineados; si no, por timecode
        p.ini = t.como == Proyecto::AMano ? -std::max(0.0, k.desde) : t.como == Proyecto::Timecode ? (double)TcAFotogramas(k.D("tc"), k.fpsTc) / k.fpsTc : t.como == Proyecto::Trigger ? k.grabEn : 0;
        t.p.push_back(p);
    }
    if (t.p.size() < 2) t.como = Proyecto::Solo;
    double pri = 1e30;
    for (const auto& p : t.p) pri = std::min(pri, p.ini);
    for (auto& p : t.p) { p.ini -= pri; t.largo = std::max(t.largo, p.ini + p.dur); }
    if (con) for (const auto& x : *con) borrador[x.first] = x.second;
    Suelta();
    t.reloj = Ahora();
    tr_[0] = t;
    IrA(0, In(tr_[0]));  // siempre empieza en el in
}
void Motor::VuelveADirecto() {
    tr_.erase(0);
    for (auto& c : cams) { c.play.clear(); c.clip.Cierra(); }
    Suelta();
}
bool Motor::EnPlayback() const { return std::any_of(cams.begin(), cams.end(), [](const Camara& c) { return !c.play.empty(); }); }

char Motor::RefLibre() const {
    for (int k = 0; k < kMaxRefs; ++k)
        if (std::none_of(refs.begin(), refs.end(), [&](const Camara& c) { return c.id == '1' + k; })) return (char)('1' + k);
    return 0;
}
bool Motor::CargaRef(char id, const std::string& clip, double en) {
    const Clip* k = DeClip(clip);
    if (!k || !EsRef(id)) return false;
    if (k->sinVideo) { aviso = k->Nombre() + ": no se grabó su imagen, solo los datos"; return false; }
    QuitaRef(id);
    size_t i = 0;
    while (i < refs.size() && refs[i].id < id) ++i;
    Camara c;
    c.id = id;
    if (const Camara* o = PorLetra(k->Cam())) { c.modelo = o->modelo; c.curva = o->curva; c.ei = o->ei; }  // para medirla
    for (const auto& m : Modelos()) if (m.first == k->D("mod")) { c.modelo = m.first; c.curva = m.second[0]; for (const auto& q : m.second) if (q == k->D("curva")) c.curva = q; }
    if (atoi(k->D("ei").c_str()) > 0) c.ei = k->D("ei");
    refs.insert(refs.begin() + i, c);
    AbreClip(refs[i], *k);
    Transporte t;
    t.p.push_back({id, clip, 0, k->Dur() > 0 ? k->Dur() : refs[i].clip.rep && refs[i].clip.rep->Duration() > 0 ? refs[i].clip.rep->Duration() : 1});
    t.largo = t.p[0].dur;
    t.pausa = true;  // una referencia se queda quieta en su cuadro hasta que se le dé a reproducir
    t.reloj = Ahora();
    if (en < 0)  // el cuadro que se está viendo de ese clip; si no, su in
        if (Transporte* pl = Tr(0)) for (const auto& p : pl->p) if (p.clip == clip) en = pl->t - p.ini;
    tr_[id] = t;
    IrA(id, en >= 0 ? en : In(tr_[id]));
    return true;
}
void Motor::QuitaRef(char id) {
    for (size_t i = 0; i < refs.size(); ++i)
        if (refs[i].id == id) { refs[i].clip.Cierra(); refs.erase(refs.begin() + i); break; }
    tr_.erase(id);
    Suelta();
}

// ------------------------------------------------------------------ mover la cabeza
void Motor::Manda(Transporte& t) {
    for (const auto& p : t.p) {
        Camara* c = Busca(p.cam);
        const Clip* k = DeClip(p.clip);
        if (!c || !k || !c->clip.rep || c->clip.rep->IsStill()) continue;
        c->clip.rep->SetPlaying(false);
        c->clip.rep->Seek(k->in + std::clamp(t.t - p.ini, 0.0, std::max(0.0, p.dur - CuadroDe(t))));
    }
    t.espera = true;
    t.reloj = Ahora();
}
void Motor::IrA(char g, double x) {
    Transporte* t = Tr(g);
    if (!t) return;
    const double q = CuadroDe(*t);
    t->t = std::clamp(std::round(x / q) * q, 0.0, std::max(0.0, t->largo - q));
    Manda(*t);
}
void Motor::Pausa(char g, bool si) {
    Transporte* t = Tr(g);
    if (!t || t->pausa == si) return;
    t->pausa = si;
    if (t->vel != 1) { t->vel = 1; if (!si) Manda(*t); }
    t->reloj = Ahora();
    if (!si && t->t >= t->largo - CuadroDe(*t) * 1.5) IrA(g, In(*t));  // estaba al final: vuelve a empezar
    if (!si) return;
    bool primero = true;
    for (const auto& p : t->p) {
        Camara* c = Busca(p.cam);
        const Clip* k = DeClip(p.clip);
        if (!c || !k || !c->clip.rep || c->clip.rep->IsStill()) continue;
        c->clip.rep->SetPlaying(false);
        if (primero && !t->espera && t->t >= p.ini && t->t < p.ini + p.dur) t->t = std::max(0.0, p.ini + c->clip.rep->Position() - k->in);  // en el cuadro que se ve
        primero = false;
    }
}
void Motor::Paso(char g, int n) {
    Transporte* t = Tr(g);
    if (!t) return;
    Pausa(g, true);
    IrA(g, t->t + n * CuadroDe(*t));
}
void Motor::Jkl(char g, int hacia) {
    Transporte* t = Tr(g);
    if (!t) return;
    if (!hacia) { Pausa(g, true); t->vel = 1; return; }
    const int v = t->pausa || (t->vel > 0) != (hacia > 0) ? hacia : std::clamp(t->vel * 2, -8, 8);
    if (hacia > 0) Pausa(g, false);  // si estaba al final, vuelve a empezar
    t->pausa = false;
    t->vel = v;
    t->reloj = Ahora();
    if (v == 1) Manda(*t);  // vuelve a ir con el reloj de sus archivos
}
void Motor::Transporta() {
    const double ya = Ahora();
    for (auto& par : tr_) {
        Transporte& t = par.second;
        if (t.p.empty()) continue;
        const double cu = CuadroDe(t);
        struct S { IFilePlayer* r; double ini, dur, pos; };
        std::vector<S> v;
        for (const auto& p : t.p) {
            Camara* c = Busca(p.cam);
            const Clip* k = DeClip(p.clip);
            if (c && k && c->clip.rep && !c->clip.rep->IsStill()) v.push_back({c->clip.rep, p.ini, p.dur, p.ini + c->clip.rep->Position() - k->in});
        }
        const double dt = std::clamp(ya - t.reloj, 0.0, .5);
        t.reloj = ya;
        if (t.espera) {  // todas en su sitio antes de seguir
            if (std::any_of(v.begin(), v.end(), [](const S& s) { return s.r->Seeking(); })) continue;
            t.espera = false;
        }
        if (t.pausa) {
            if (!v.empty() && t.t >= v[0].ini && t.t < v[0].ini + v[0].dur) t.t = std::max(0.0, v[0].pos);  // el cuadro que se ve de verdad
            continue;
        }
        if (t.vel != 1) {  // a otra velocidad o hacia atrás: se va pidiendo el cuadro que toca, los que dé tiempo a leer
            const double in = In(t), out = Out(t);
            t.t += dt * t.vel;
            if (t.vel < 0 && t.t < in) t.t = out - cu;
            if (t.vel > 0 && t.t >= out - cu * .25) t.t = in;
            if (std::none_of(v.begin(), v.end(), [](const S& s) { return s.r->Seeking(); }))
                for (const auto& p : t.p) {
                    Camara* c = Busca(p.cam);
                    const Clip* k = DeClip(p.clip);
                    if (!c || !k || !c->clip.rep || c->clip.rep->IsStill()) continue;
                    c->clip.rep->SetPlaying(false);
                    c->clip.rep->Seek(k->in + std::clamp(t.t - p.ini, 0.0, std::max(0.0, p.dur - cu)));
                }
            continue;
        }
        auto dentro = [&](const S& s) { return t.t >= s.ini - cu / 2 && t.t < s.ini + s.dur - cu * .6; };
        const S* manda = nullptr;
        bool descuadre = false;
        for (const auto& s : v) {
            const bool va = dentro(s) && s.pos < s.ini + s.dur - cu * 1.5;  // en su último cuadro ya no tiene nada más que dar
            if (va && !s.r->Playing()) s.r->SetPlaying(true);
            if (!va && !dentro(s) && s.r->Playing()) s.r->SetPlaying(false);
            if (va && !manda) manda = &s;
            else if (va && std::fabs(s.pos - manda->pos) > std::max(3 * cu, .12)) descuadre = true;
        }
        const double antes = t.t;
        t.t += dt;
        if (manda && (t.t < manda->pos || t.t > manda->pos + cu * 1.6)) t.t = t.t < manda->pos ? manda->pos : manda->pos + cu;  // el archivo va con su propio reloj
        const double in = In(t), out = Out(t), fin = antes < out ? out : t.largo;  // si se ha llevado más allá del out, sigue hasta el final
        if (t.t >= fin - cu * .25) { t.t = in; Manda(t); }
        else if (descuadre && ya - t.recolocada > 2) { t.recolocada = ya; Manda(t); }
    }
}

// ------------------------------------------------------------------ in, out y marcas: se guardan en los clips
double Motor::In(const Transporte& t) const {
    const Clip* k = t.p.empty() ? nullptr : DeClip(t.p[0].clip);
    return k && k->desde > 0 ? std::min(t.largo, t.p[0].ini + k->desde) : 0;
}
double Motor::Out(const Transporte& t) const {
    const Clip* k = t.p.empty() ? nullptr : DeClip(t.p[0].clip);
    const double o = k && k->hasta > 0 ? std::min(t.largo, t.p[0].ini + k->hasta) : t.largo;
    return o > In(t) + CuadroDe(t) / 2 ? o : t.largo;
}
std::vector<Marca> Motor::Marcas(const Transporte& t) const {
    std::vector<Marca> r;
    for (const auto& p : t.p) if (const Clip* k = DeClip(p.clip)) for (const auto& x : k->marcas) r.push_back({p.ini + x.t, x.et});
    std::stable_sort(r.begin(), r.end(), [](const Marca& a, const Marca& b) { return a.t < b.t; });
    const double cu = CuadroDe(t);
    r.erase(std::unique(r.begin(), r.end(), [&](const Marca& a, const Marca& b) { return b.t - a.t < cu * .9; }), r.end());
    return r;
}
void Motor::EtiquetaMarca(char g, double x, int et) {
    if (Transporte* t = Tr(g))
        for (const auto& p : t->p)
            if (Clip* k = pr.Busca(p.clip)) for (auto& m : k->marcas) if (std::fabs(p.ini + m.t - x) < CuadroDe(*t) * .6) m.et = et;
}
void Motor::MueveIn(char g, double x) {
    if (Transporte* t = Tr(g))
        for (const auto& p : t->p)
            if (Clip* k = pr.Busca(p.clip)) {
                k->desde = std::clamp(x - p.ini, 0.0, p.dur);
                if (k->hasta >= 0 && k->hasta <= k->desde) k->hasta = -1;
            }
}
void Motor::MueveOut(char g, double x) {
    if (Transporte* t = Tr(g))
        for (const auto& p : t->p)
            if (Clip* k = pr.Busca(p.clip)) {
                k->hasta = std::clamp(x - p.ini, 0.0, p.dur);
                if (k->desde >= k->hasta) k->desde = -1;
            }
}
void Motor::PonIn(char g) { if (Transporte* t = Tr(g)) MueveIn(g, t->t); }
void Motor::PonOut(char g) { if (Transporte* t = Tr(g)) MueveOut(g, t->t + CuadroDe(*t)); }  // el cuadro que se ve entra
void Motor::QuitaInOut(char g) {
    if (Transporte* t = Tr(g)) for (const auto& p : t->p) if (Clip* k = pr.Busca(p.clip)) k->desde = k->hasta = -1;
}
void Motor::QuitaMarca(char g, double x) {
    if (Transporte* t = Tr(g))
        for (const auto& p : t->p)
            if (Clip* k = pr.Busca(p.clip)) k->marcas.erase(std::remove_if(k->marcas.begin(), k->marcas.end(), [&](const Marca& m) { return std::fabs(p.ini + m.t - x) < CuadroDe(*t) * .6; }), k->marcas.end());
}
void Motor::PonMarca(char g) {
    Transporte* t = Tr(g);
    if (!t) return;
    for (const auto& x : Marcas(*t)) if (std::fabs(x.t - t->t) < CuadroDe(*t) * .6) { QuitaMarca(g, x.t); return; }
    for (const auto& p : t->p)
        if (Clip* k = pr.Busca(p.clip))
            if (t->t >= p.ini && t->t <= p.ini + p.dur) { k->marcas.push_back({t->t - p.ini}); std::sort(k->marcas.begin(), k->marcas.end(), [](const Marca& a, const Marca& b) { return a.t < b.t; }); }
}
void Motor::SaltaMarca(char g, int hacia) {
    Transporte* t = Tr(g);
    if (!t) return;
    const double cu = CuadroDe(*t);
    std::vector<double> v;
    for (const auto& x : Marcas(*t)) v.push_back(x.t);
    v.push_back(0);
    v.push_back(In(*t));
    v.push_back(Out(*t) - cu);
    std::sort(v.begin(), v.end());
    double a = -1;
    if (hacia > 0) { for (double x : v) if (x > t->t + cu * .6) { a = x; break; } }
    else for (double x : v) if (x < t->t - cu * .6 - (t->pausa ? 0 : .5)) a = x;  // en marcha, volver no se queda clavado en la que acaba de pasar
    if (a >= 0) IrA(g, a);
}

// ------------------------------------------------------------------ grabando
double Motor::Grabado() const { return grabando ? std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count() : 0; }
void Motor::InicioAqui() {
    if (!grabando) return;
    if (grabIn > 0) grabMarcas.push_back(grabIn);
    grabIn = Grabado();
    guardaYa = true;
}
void Motor::MarcaGrabando() {
    if (!grabando) return;
    grabMarcas.push_back(Grabado());
    guardaYa = true;
}

// ------------------------------------------------------------------ cámaras enlazadas
std::vector<Camara*> Motor::Unidas(const Camara& c) {
    std::vector<Camara*> r;
    if (c.unida && !EsRef(c.id)) for (auto& o : cams) if (o.unida && o.id != c.id && o.play.empty() == c.play.empty()) r.push_back(&o);
    return r;
}
std::string Motor::Reparte(Camara& c, const Look& antes, const Look& ahora) {
    PonLook(c, ahora);
    std::string no;
    for (Camara* o : Unidas(c)) {
        bool entero;
        const Look l = Traslada(antes, ahora, LookDe(*o), entero);
        if (!entero) no += (no.empty() ? "" : " y ") + std::string(1, o->L());
        PonLook(*o, l);
    }
    return no.empty() ? "" : "La cámara " + no + " no tiene los mismos nodos: ese cambio no le ha llegado. Copia y pega el look para igualarlas";
}
void Motor::PonLookUnidas(Camara& c, const Look& l) {
    PonLook(c, l);
    for (Camara* o : Unidas(c)) PonLook(*o, ConSuIdt(l, LookDe(*o)));
}

// ------------------------------------------------------------------ quitar clips de la biblioteca
std::string Motor::Elimina(const std::vector<std::string>& ids, bool disco) {
    if (guarda) EscribeSeguro(carpeta::En("Copias/antes_de_eliminar.txt"), TextoProyecto(pr));  // por si acaso
    auto esta = [&](const std::string& x) { return std::find(ids.begin(), ids.end(), x) != ids.end(); };
    if (std::any_of(cams.begin(), cams.end(), [&](const Camara& c) { return esta(c.play); })) VuelveADirecto();
    std::string fuera;
    for (const auto& r : refs) if (esta(r.play)) fuera += r.id;
    for (char r : fuera) QuitaRef(r);
    std::vector<std::string> enlaces;
    std::string no;
    for (const auto& i : ids) {
        const Clip* k = DeClip(i);
        if (!k) continue;
        if (k->enlace.size() > 1) enlaces.push_back(k->enlace);
        if (disco && k->propio && !k->archivo.empty() && !plat::ALaPapelera(k->archivo)) no += (no.empty() ? "" : ", ") + k->Nombre();  // nunca un vídeo que no haya grabado el programa
        borrador.erase(i);
        perdido.erase(i);
    }
    pr.clips.erase(std::remove_if(pr.clips.begin(), pr.clips.end(), [&](const Clip& c) { return esta(c.id); }), pr.clips.end());
    for (const auto& e : enlaces) {
        std::vector<Clip*> q;
        for (auto& c : pr.clips) if (c.enlace == e) q.push_back(&c);
        if (q.size() == 1) q[0]->enlace.clear();
    }
    guardaYa = true;
    return no.empty() ? "" : "No se ha podido borrar del disco: " + no;
}
