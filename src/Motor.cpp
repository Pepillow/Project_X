#include "Motor.h"

#include <algorithm>
#include <cmath>
#include <ctime>

#include "Platform.h"

namespace {
constexpr int kCartaW = 1920, kCartaH = 1080, kMiniCruda = 1000, kMiniLook = 5000;

double LogC4(double x) {  // curva publicada por ARRI
    const double a = (std::pow(2.0, 18) - 16) / 117.45, b = 928.0 / 1023, c = 95.0 / 1023;
    const double s = 7 * std::log(2.0) * std::pow(2.0, 7 - 14 * c / b) / (a * b), t = (std::pow(2.0, 14 * (-c / b) + 6) - 64) / a;
    return x >= t ? (std::log2(a * x + 64) - 6) / 14 * b + c : (x - t) / s;
}

std::string Clave(const std::vector<PasoColor>& v) {
    std::string r;
    for (const auto& p : v) {
        char b[400];
        snprintf(b, sizeof(b), "|%d;%d;%.9g,%.9g,%.9g;%.9g,%.9g,%.9g;%.9g,%.9g,%.9g;%.9g;", (int)p.tipo, p.lut, p.cdl.s[0], p.cdl.s[1], p.cdl.s[2], p.cdl.o[0], p.cdl.o[1],
                 p.cdl.o[2], p.cdl.p[0], p.cdl.p[1], p.cdl.p[2], p.cdl.sat);
        r += b + p.id;
    }
    return r;
}

std::string HoraTc(int fps) {
    const auto ahora = std::chrono::system_clock::now();
    const time_t t = std::chrono::system_clock::to_time_t(ahora);
    const long ms = (long)(std::chrono::duration_cast<std::chrono::milliseconds>(ahora.time_since_epoch()).count() % 1000);
    const tm* l = localtime(&t);
    return FotogramasATc(((l->tm_hour * 60L + l->tm_min) * 60 + l->tm_sec) * fps + ms * fps / 1000, fps);
}
}  // namespace

const std::vector<std::pair<std::string, std::vector<std::string>>>& Modelos() {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> m = {
        {"ALEXA 35", {"LogC4 · AWG4"}}, {"ALEXA Mini LF", {"LogC3 · AWG3"}}, {"VENICE 2", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}}, {"V-RAPTOR", {"Log3G10 · RWG"}}};
    return m;
}
std::string IdtDe(const Camara& c) {
    if (c.curva.find("LogC4") == 0) return "ARRI LogC4";
    if (c.curva.find("LogC3") == 0) return "ARRI LogC3 (EI 800)";
    if (c.curva.find("Log3G10") == 0) return "RED Log3G10 · RWG";
    return (c.modelo.find("VENICE") == 0 ? "Sony VENICE " : "Sony ") + c.curva;
}

bool Senal::Abre(const std::string& r) {
    Cierra();
    error.clear();
    ruta = r;
    if (r.empty()) return true;
    auto con = CreateFileConnector(r);
    cap = con->CreateCapture(0, "", true);
    if (!cap || !cap->Start(error)) {
        if (cap) cap->Drop();
        cap = nullptr;
        if (error.empty()) error = "no se puede leer el archivo";
        return false;
    }
    rep = dynamic_cast<IFilePlayer*>(cap);
    return true;
}
void Senal::Cierra() {
    if (cap) { cap->Stop(); cap->Drop(); }
    cap = nullptr;
    rep = nullptr;
    seq = 0;
}
std::string Senal::Tc(int& fps) const {
    fps = 25;
    if (!cap) return HoraTc(fps);
    const CaptureStatus s = cap->GetStatus();
    if (s.fps > 1) fps = (int)std::lround(s.fps);
    if (rep && rep->IsStill()) return HoraTc(fps);
    return s.timecode;
}

std::vector<uint8_t> Motor::Carta(int w, int h, int variante, int& rowBytes) {
    rowBytes = ((w + 63) / 64) * 256;
    std::vector<uint8_t> r((size_t)rowBytes * h);
    std::vector<uint16_t> f((size_t)w * 3);
    static const double piel[5][3] = {{.10, .055, .035}, {.20, .12, .08}, {.36, .23, .17}, {.52, .36, .28}, {.70, .50, .40}};
    static const double tono[8][3] = {{.40, .05, .04}, {.45, .22, .03}, {.50, .45, .04}, {.08, .30, .06}, {.04, .28, .30}, {.04, .09, .40}, {.22, .06, .35}, {.42, .06, .20}};
    const double wb[3] = {variante ? 0.90 : 1.0, 1.0, variante ? 1.14 : 1.0};  // la B, algo más fría: hay algo que igualar
    for (int y = 0; y < h; ++y) {
        const double v = (double)y / h;
        for (int x = 0; x < w; ++x) {
            const double u = (double)x / w;
            double c[3];
            if (v < 0.28) { const int i = (int)(u * 13); for (double& k : c) k = 0.18 * std::pow(2.0, i - 6); }
            else if (v < 0.38) { for (double& k : c) k = 0.18 * std::pow(2.0, u * 14 - 7); }
            else if (v < 0.80) {
                const int i = std::min(7, (int)(u * 8)), j = v < 0.52 ? 0 : v < 0.66 ? 1 : 2;
                for (int k = 0; k < 3; ++k) c[k] = tono[i][k] * (j == 0 ? 0.35 : j == 1 ? 1.0 : 3.5);
            } else {
                const int i = std::min(5, (int)(u * 6));
                for (int k = 0; k < 3; ++k) c[k] = i < 5 ? piel[i][k] : 0.18;
            }
            for (int k = 0; k < 3; ++k) f[(size_t)x * 3 + k] = (uint16_t)std::lround(std::clamp(LogC4(c[k] * wb[k]), 0.0, 1.0) * 65535);
        }
        PackR210VideoLine(f.data(), w, 3, &r[(size_t)y * rowBytes]);
    }
    return r;
}

bool Motor::Init(Compositor& comp, ColorGpu& color, std::string& err) {
    comp_ = &comp;
    color_ = &color;
    t0_ = tCarta_ = std::chrono::steady_clock::now();
    pr = ProyectoDePrueba();
    cams.resize(2);
    cams[1].id = 'B';
    cams[1].toma = 1;
    cams[1].caja = "b1";
    cams[1].ip = "172.16.10.3";
    for (auto& c : cams) c.look = c.enviado = pr.looks[0];
    int rb = 0;
    for (int i = 0; i < 2; ++i) carta_[i] = Carta(kCartaW, kCartaH, i, rb);
    cartaFila_ = rb;
    rutaLut_[kLutArri] = plat::BundledPath("ARRI LogC4 a Rec 709.cube");
    listaLut_ = {kLutArri};
    for (int i = 0; i < 2; ++i)  // miniaturas de los clips inventados: la carta de su cámara
        if (!comp.UploadInput(i, carta_[i].data(), kCartaW, kCartaH, rb, false, 2, false)) { err = "la GPU no acepta la imagen de prueba"; return false; }
    for (int i = 0; i < 2; ++i) {
        void* t = comp.AcquireInputTexture(i);
        color.Procesa(t, 160, 90, {}, kMiniCruda + i, err);
        comp.ReleaseTexture(t);
    }
    sigMini_ = 2;
    for (auto& c : pr.clips) c.mini = kMiniCruda + (c.Cam() == 'B' ? 1 : 0);
    return err.empty();
}

void Motor::CargaFicha() {
    FILE* f = plat::OpenFile(plat::ConfigPath("rodaje.txt"), "rb");
    if (!f) return;
    std::string t;
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;) t.append(b, n);
    fclose(f);
    pr.LeeFicha(t);
    fichaGuardada_ = pr.TextoFicha();
    if (!pr.logo.empty() && !PonLogo(pr.logo)) error.clear();  // el archivo ya no está: sin logo, sin molestar
}
void Motor::GuardaFicha() {
    const std::string t = pr.TextoFicha();
    if (t == fichaGuardada_) return;
    FILE* f = plat::OpenFile(plat::ConfigPath("rodaje.txt"), "wb");
    if (!f) { error = "No se puede guardar la ficha del rodaje"; return; }
    const bool ok = fwrite(t.data(), 1, t.size(), f) == t.size();
    if (fclose(f) == 0 && ok) fichaGuardada_ = t;
    else error = "No se ha podido guardar la ficha del rodaje";
}
bool Motor::PonLogo(const std::string& ruta) {
    constexpr int kSlot = 14, kDest = 40;
    logoW_ = logoH_ = 0;
    pr.logo = ruta;
    if (ruta.empty()) return true;
    std::string e;
    auto d = OpenMediaFile(ruta, e);
    DecodedFrame f;
    if (!d || !d->Next(f)) { error = "No se puede leer el logo: " + (e.empty() ? std::string("formato no admitido") : e); pr.logo.clear(); return false; }
    if (!comp_->UploadInput(kSlot, f.data.data(), f.w & ~1, f.h, f.rowBytes, false, f.fmt, false)) { error = "El logo no cabe en la GPU"; pr.logo.clear(); return false; }
    const double k = std::min(1.0, 600.0 / std::max(f.w, f.h));
    const int w = std::max(2, (int)std::lround(f.w * k)), h = std::max(2, (int)std::lround(f.h * k));
    void* t = comp_->AcquireInputTexture(kSlot);
    const bool ok = color_->Procesa(t, w, h, {}, kDest, e);
    comp_->ReleaseTexture(t);
    if (ok) { logoW_ = w; logoH_ = h; }
    return ok;
}
void* Motor::Logo(int& w, int& h) const {
    w = logoW_;
    h = logoH_;
    return logoW_ ? color_->Textura(40) : nullptr;
}

void Motor::Cierra() {
    for (auto& c : cams) { c.vivo.Cierra(); c.clip.Cierra(); }
}

Look Motor::LookDe(const Camara& c) const {
    if (c.play.empty()) return c.look;
    auto b = borrador.find(c.play);
    if (b != borrador.end()) return b->second;
    for (const auto& k : pr.clips)
        if (k.id == c.play) return k.look;
    return c.look;
}
void Motor::PonLook(Camara& c, const Look& l) {
    if (c.play.empty()) {
        c.look = l;
        if (!c.privado) c.enviado = l;
    } else borrador[c.play] = l;
}
void Motor::PonLookClip(const std::string& id, const Look& l) {
    for (auto& c : cams)
        if (c.play == id) { borrador[id] = l; return; }
    if (Clip* k = pr.Busca(id)) { k->look = l; k->modificado = true; }
}

void Motor::Reproduce(const std::string& id, const std::map<std::string, Look>* con) {
    if (!pr.Busca(id)) return;
    if (!borrador.empty() && !con) perdido = borrador;  // se queda como estaba, pero se puede recuperar
    borrador.clear();
    if (con) borrador = *con;
    for (auto& c : cams) { c.play.clear(); c.clip.Cierra(); }
    for (const auto& j : pr.Juntos(id)) {
        const Clip* k = pr.Busca(j);
        Camara& c = Cam(k->Cam());
        c.play = j;
        if (!k->archivo.empty()) {
            if (!c.clip.Abre(k->archivo)) { aviso = j + ": " + c.clip.error; continue; }
            if (c.clip.rep) c.clip.rep->SetRange(k->in, k->out);
        } else c.clip.ruta.clear();
    }
    pausado = false;
}
void Motor::VuelveADirecto() {
    if (!borrador.empty()) perdido = borrador;
    borrador.clear();
    for (auto& c : cams) { c.play.clear(); c.clip.Cierra(); }
    pausado = false;
}
void Motor::Pausa(bool si) {
    pausado = si;
    for (auto& c : cams)
        if (c.clip.rep) c.clip.rep->SetPlaying(!si);
}
double Motor::Progreso() const {
    for (const auto& c : cams)
        if (!c.play.empty() && c.clip.rep)
            for (const auto& k : pr.clips)
                if (k.id == c.play) {
                    const double fin = k.out > k.in ? k.out : c.clip.rep->Duration();
                    return fin > k.in ? std::clamp((c.clip.rep->Position() - k.in) / (fin - k.in), 0.0, 1.0) : 0;
                }
    return 0;
}

void Motor::Graba(bool si) {
    if (si == grabando) return;
    if (si) {
        if (EnPlayback()) VuelveADirecto();  // si la cámara graba durante el playback, vuelve a directo
        for (auto& c : cams) {
            int fps;
            c.tcIni = c.vivo.Tc(fps);
            c.posIni = c.vivo.rep ? c.vivo.rep->Position() : 0;
        }
        t0_ = std::chrono::steady_clock::now();
        grabando = true;
        return;
    }
    grabando = false;
    const double seg = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count();  // tiempo real, no timecode
    const bool corto = pr.cortoSeg > 0 && seg < pr.cortoSeg;
    std::vector<Clip> nuevos;
    for (auto& c : cams) {
        std::string rollo = std::string(1, c.id) + "001";
        int num = 0;
        for (const auto& k : pr.clips)
            if (k.Cam() == c.id && k.id.size() >= 8) rollo = std::max(rollo, k.id.substr(0, 4));
        for (const auto& k : pr.clips)
            if (k.id.compare(0, 4, rollo) == 0) num = std::max(num, atoi(k.id.c_str() + 5));
        Clip k;
        char b[32];
        snprintf(b, sizeof(b), "%sC%03d", rollo.c_str(), num + 1);
        k.id = b;
        int fps;
        c.vivo.Tc(fps);
        k.fpsTc = fps;
        k.look = c.look;
        k.archivo = c.vivo.ruta;
        k.in = c.posIni;
        k.out = c.posIni + seg;
        if (c.vivo.rep && c.vivo.rep->Duration() > 0) k.out = std::min(k.out, c.vivo.rep->Duration());  // la señal simulada va en bucle
        if (c.vivo.rep && c.vivo.rep->IsStill()) k.in = k.out = 0;
        const double dur = c.vivo.rep && !c.vivo.rep->IsStill() ? k.out - k.in : seg;
        k.d = {{"cam", std::string(1, c.id)}, {"reel", rollo}, {"tc", c.tcIni}, {"tco", TcMas(c.tcIni, std::max(1L, std::lround(dur * fps)), fps)},
               {"dur", std::to_string(std::lround(dur)) + " s"}, {"ei", c.ei}, {"mod", c.modelo}};
        if (c.vivo.cap) k.d["codec"] = c.vivo.cap->GetStatus().note;
        for (const auto& x : pr.claqueta) k.d[x.first] = x.second;
        if (corto) {
            k.falso = pr.cortoEs == 0;
            k.etiqueta = pr.cortoEs == 0 ? 0 : 6;
            if (!k.falso) {  // claqueta de una serie: su regla
                for (const char* q : {"sc", "sh"}) if (pr.reglaClaqueta.escena != 2) k.d[q] = pr.reglaClaqueta.escena ? "" : "—";
                if (pr.reglaClaqueta.toma != 2) k.d["tk"] = pr.reglaClaqueta.toma ? "" : "—";
            }
        }
        void* t = comp_->AcquireInputTexture(c.id == 'B' ? 1 : 0);
        if (t) {
            int w = 0, h = 0;
            comp_->InputSize(c.id == 'B' ? 1 : 0, w, h);
            std::string e;
            k.mini = kMiniCruda + sigMini_++;
            k.miniW = h > 0 ? std::clamp(90 * w / h, 60, 240) : 160;
            color_->Procesa(t, k.miniW, 90, {}, k.mini, e);
            comp_->ReleaseTexture(t);
        }
        nuevos.push_back(k);
    }
    pr.clips.insert(pr.clips.begin(), nuevos.begin(), nuevos.end());
    std::string& tk = pr.claqueta["tk"];
    if (!corto && !tk.empty() && tk.find_first_not_of("0123456789") == std::string::npos) tk = std::to_string(atoi(tk.c_str()) + 1);  // un texto (SRS) no sube
    aviso = nuevos[0].id + " y " + nuevos[1].id + (corto ? (pr.cortoEs == 0 ? ": clip corto, marcado como falso. No sube la toma" : ": clip corto, marcado como claqueta. No sube la toma") : " en la biblioteca");
}

void Motor::Lee(Senal& s, int slot, int variante) {
    if (!s.cap) {
        if (!version_[slot]) {
            comp_->UploadInput(slot, carta_[variante].data(), kCartaW, kCartaH, cartaFila_, false, 2, false);
            ++version_[slot];
        }
        return;
    }
    s.seq = s.cap->WithLatestFrame(s.seq, [&](const uint8_t* d, int w, int h, int rb, bool inter, int fmt) {
        if (comp_->UploadInput(slot, d, w & ~1, h, rb, inter, fmt, false)) ++version_[slot];
    });
}

int Motor::SalidaPara(const Look& l, const std::string& rango) const {
    for (int i = 0; i < (int)l.salidas.size(); ++i)
        if (SalidaCorta(NodoDeSalida(l, l.salidas[i])).find(rango) == 0) return i;
    return 0;
}

void Motor::Cuadro() {
    for (auto& c : cams) {
        const int var = c.id == 'B' ? 1 : 0;
        static std::map<int, std::string> antes;  // qué señal hay en cada entrada; al cambiar, se vuelve a subir
        for (auto* s : {&c.vivo, &c.clip}) {
            const int slot = var + (s == &c.clip ? 2 : 0);
            if (s == &c.clip && c.play.empty()) continue;
            const std::string k = s->cap ? s->ruta + std::to_string((size_t)s->cap) : "carta";
            if (antes[slot] != k) { antes[slot] = k; version_[slot] = 0; hecho_.clear(); }
            Lee(*s, slot, var);
        }
        if (!c.play.empty() && version_[var]) {  // la miniatura del directo sigue viva durante el playback
            int vw = 0, vh = 0;
            comp_->InputSize(var, vw, vh);
            const auto pasos = PasosDe(c.look, c.look.salidas[0], c.vista, [&](const std::string& n) { return LutId(n); });
            const std::string clave = std::to_string(version_[var]) + Clave(pasos);
            if (hecho_[30 + var] != clave && vh > 0) {
                void* t = comp_->AcquireInputTexture(var);
                std::string e;
                if (color_->Procesa(t, std::max(2, 180 * vw / vh), 180, pasos, 30 + var, e)) hecho_[30 + var] = clave;
                comp_->ReleaseTexture(t);
            }
        }
        const int slot = SlotCrudo(c);
        if (!version_[slot]) continue;  // aún no ha llegado imagen
        int w = 0, h = 0;
        comp_->InputSize(slot, w, h);
        const Look l = LookDe(c);
        for (int k = 0; k < std::min(4, (int)l.salidas.size()); ++k) {
            const auto pasos = PasosDe(l, l.salidas[k], c.vista, [&](const std::string& n) { return LutId(n); });
            const std::string clave = std::to_string(slot) + "#" + std::to_string(version_[slot]) + Clave(pasos);
            const int d = Destino(c, k);
            if (hecho_[d] == clave) continue;
            void* t = comp_->AcquireInputTexture(slot);
            std::string e;
            if (color_->Procesa(t, w, h, pasos, d, e)) { hecho_[d] = clave; hayImagen = true; }
            else error = e;
            comp_->ReleaseTexture(t);
            comp_->SetExternalInput(SlotLook(c, k), color_->Nativa(d), w, h);
        }
    }
    int hechas = 0;
    for (auto& k : pr.clips) {  // miniaturas con su look, unas pocas por cuadro
        if (k.mini < 0 || hechas >= 4) continue;
        const auto pasos = PasosDe(k.look, k.look.salidas[0], 0, [&](const std::string& n) { return LutId(n); });
        const std::string clave = std::to_string(k.mini) + Clave(pasos);
        if (hechoMini_[k.id] == clave) continue;
        if (!destMini_.count(k.id)) { const int n = kMiniLook + (int)destMini_.size(); destMini_[k.id] = n; }
        std::string e;
        void* t = color_->Textura(k.mini);
        if (!t) continue;
        if (color_->Procesa(t, k.miniW, 90, pasos, destMini_[k.id], e)) hechoMini_[k.id] = clave;
        ++hechas;
    }
}

void* Motor::Textura(const Camara& c, const std::string& sal) const {
    const Look l = LookDe(c);
    int k = 0;
    for (int i = 0; i < (int)l.salidas.size(); ++i)
        if (l.salidas[i] == sal) k = i;
    return color_->Textura(Destino(c, k));
}
void Motor::Tamano(const Camara& c, int& w, int& h) const { comp_->InputSize(SlotLook(c, 0), w, h); }
void* Motor::TexturaVivo(const Camara& c, int& w, int& h) const {
    const int v = c.id == 'B' ? 1 : 0;
    comp_->InputSize(v, w, h);
    return c.play.empty() ? color_->Textura(Destino(c, 0)) : color_->Textura(30 + v);
}
void* Motor::Miniatura(const Clip& c) const {
    auto i = destMini_.find(c.id);
    return i == destMini_.end() ? nullptr : color_->Textura(i->second);
}

void Motor::DibujaMonitor(int i, int W, int H) {
    if (i >= (int)monitores.size() || W < 1 || H < 1) return;
    const Monitor& m = monitores[i];
    std::vector<const Camara*> v;
    if (m.layout != "Solo B") v.push_back(&cams[0]);
    if (m.layout != "Solo A") v.push_back(&cams[1]);
    std::vector<LayerDraw> capas;
    for (size_t k = 0; k < v.size(); ++k) {
        const int slot = SlotLook(*v[k], SalidaPara(LookDe(*v[k]), m.rango));
        int w = 0, h = 0;
        comp_->InputSize(slot, w, h);
        if (w < 1 || h < 1) continue;
        const float cw = (float)W / v.size(), esc = std::min(cw / w, (float)H / h);
        const float dw = std::round(w * esc), dh = std::round(h * esc);
        LayerDraw l = {};
        l.slot = slot;
        l.dest[0] = std::round(k * cw + (cw - dw) / 2);
        l.dest[1] = std::round((H - dh) / 2);
        l.dest[2] = dw;
        l.dest[3] = dh;
        l.crop[2] = l.crop[3] = 1;
        l.kscale[0] = std::max(1.0f, w / dw);
        l.kscale[1] = std::max(1.0f, h / dh);
        l.lut = l.fc = -1;
        l.antiRing = 0.8f;
        capas.push_back(l);
    }
    comp_->RenderView(capas, W, H);
}

int Motor::LutId(const std::string& n) {
    auto i = idLut_.find(n);
    if (i != idLut_.end()) return i->second;
    int id = -1;
    auto r = rutaLut_.find(n);
    if (r != rutaLut_.end()) {
        Lut3D l;
        std::string e;
        if (LoadCube(r->second, l, e)) id = color_->CreaLut(l, e);
        if (id < 0) error = n + ": " + e;
    }
    return idLut_[n] = id;
}
bool Motor::CargaCube(const std::string& ruta, std::string& nombre, std::string& err) {
    Lut3D l;
    if (!LoadCube(ruta, l, err)) return false;
    nombre = MediaFileName(ruta);
    const size_t p = nombre.find_last_of('.');
    if (p != std::string::npos) nombre = nombre.substr(0, p);
    const int id = color_->CreaLut(l, err);
    if (id < 0) return false;
    if (idLut_.count(nombre) && idLut_[nombre] >= 0) color_->BorraLut(idLut_[nombre]);
    idLut_[nombre] = id;
    rutaLut_[nombre] = ruta;
    if (std::find(listaLut_.begin(), listaLut_.end(), nombre) == listaLut_.end()) listaLut_.push_back(nombre);
    hecho_.clear();
    hechoMini_.clear();
    return true;
}
