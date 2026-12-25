#include "CamaraRed.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>

#include "Http.h"
#include "Js.h"

namespace {
using E = EstadoRed;
double Reloj() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void Duerme(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
std::string Num(double v, int dec = 3) {
    char b[32];
    snprintf(b, sizeof(b), "%.*f", dec, v);
    std::string s = b;
    if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
    return s == "-0" ? "0" : s;
}
}  // namespace

struct CamaraRed::Dentro {
    std::mutex m;
    bool fin = false;
    Marca marca = Arri;
    std::string sitio, usuario, clave;
    EstadoRed e;
    double tRec = 0;
    std::map<int, double> pide;             // lo que falta por mandar: de cada mando, solo lo último
    double pedido[E::N] = {}, hasta[E::N] = {};  // se enseña lo pedido hasta que la cámara lo confirma, o se cansa de esperar
    int rec = -1;

    bool Fin() { std::lock_guard<std::mutex> l(m); return fin; }
    void Nota(const std::string& s) { std::lock_guard<std::mutex> l(m); e = EstadoRed(); e.nota = s; }
    void Publica(EstadoRed n) {
        std::lock_guard<std::mutex> l(m);
        const double t = Reloj();
        if (n.dato.rec != e.dato.rec) tRec = t;
        n.dentro = true;
        n.dato.d.clear();
        auto pon = [&](const char* k, E::Que q, const char* detras, int dec) { if (n.m[q].hay) n.dato.d[k] = n.m[q].texto.empty() ? Num(n.m[q].v, dec) + detras : n.m[q].texto; };
        pon("ei", E::Ei, "", 0);
        pon("obt", E::Obt, "°", 1);
        pon("fps", E::Fps, "", 3);
        pon("wb", E::Wb, " K", 0);
        pon("tint", E::Tinte, "", 1);
        if (n.m[E::Nd].hay) n.dato.d["nd"] = !n.m[E::Nd].texto.empty() ? n.m[E::Nd].texto : n.m[E::Nd].v > 0 ? Num(n.m[E::Nd].v, 1) : "Clear";
        for (auto& x : n.m) { std::sort(x.op.begin(), x.op.end()); if (x.hay && x.escribe && x.texto.empty() && !x.op.empty() && std::none_of(x.op.begin(), x.op.end(), [&](double v) { return std::fabs(v - x.v) < .01; })) { x.op.push_back(x.v); std::sort(x.op.begin(), x.op.end()); } }
        for (int i = 0; i < E::N; ++i) if (hasta[i] && std::fabs(n.m[i].v - pedido[i]) < .06) hasta[i] = 0;
        for (const auto& x : mas) if (!x.second.empty()) n.dato.d[x.first] = x.second;
        e = std::move(n);
    }
    std::map<std::string, std::string> mas;  // lente, cámara… Solo lo toca el hilo

    // Lo que haya que mandar; lo llama el hilo a menudo
    template <class P, class R> void Atiende(P&& pon, R&& graba) {
        std::map<int, double> q;
        int r;
        bool ahora;
        { std::lock_guard<std::mutex> l(m); q.swap(pide); r = rec; rec = -1; ahora = e.dato.rec == 1; }
        for (const auto& x : q) pon((E::Que)x.first, x.second);
        if (r >= 0 && (r == 1) != ahora) graba(r == 1);
    }
    std::string Una_Arri();
    std::string Una_Red();
    std::string Una_Venice();
    void Corre() {
        int espera = 0;
        Nota("Conectando…");
        while (!Fin()) {
            const double t = Reloj();
            const std::string s = marca == Arri ? Una_Arri() : marca == Red ? Una_Red() : Una_Venice();
            if (Fin()) return;
            Nota(s);
            // cada vez más despacio: una VENICE a la que se llama sin parar se puede quedar colgada
            espera = Reloj() - t > 60 ? 0 : std::min(espera + 1, 4);
            const double hasta_ = Reloj() + (marca == Venice ? 6 : 2) + espera * 2;
            while (Reloj() < hasta_ && !Fin()) Duerme(50);
        }
    }
};

CamaraRed::CamaraRed(Marca m, const std::string& sitio, const std::string& usuario, const std::string& clave) : d_(std::make_shared<Dentro>()) {
    d_->marca = m;
    d_->sitio = sitio;
    d_->usuario = usuario;
    d_->clave = clave;
    d_->e.nota = "Conectando…";
    std::thread([d = d_] { d->Corre(); }).detach();
}
CamaraRed::~CamaraRed() { std::lock_guard<std::mutex> l(d_->m); d_->fin = true; }
EstadoRed CamaraRed::Ver() const {
    std::lock_guard<std::mutex> l(d_->m);
    EstadoRed r = d_->e;
    const double t = Reloj();
    r.hace = t - d_->tRec;
    for (int i = 0; i < E::N; ++i) if (d_->hasta[i] > t && r.m[i].hay) { r.m[i].v = d_->pedido[i]; }
    return r;
}
void CamaraRed::Pon(EstadoRed::Que q, double v) {
    std::lock_guard<std::mutex> l(d_->m);
    if (!d_->e.dentro || !d_->e.m[q].escribe) return;
    d_->pide[q] = d_->pedido[q] = v;
    d_->hasta[q] = Reloj() + 2.5;
}
void CamaraRed::Rec(bool si) { std::lock_guard<std::mutex> l(d_->m); if (d_->e.dentro) d_->rec = si; }

// ------------------------------------------------------------------ ARRI
namespace {
bool Letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$'; }
// Las listas (EI, ND, estado) llegan como un número de orden; qué es cada uno lo dice el programa de la página de la cámara
struct NombresArri {
    std::string s;
    std::string Tipo(const std::string& var) const {  // X.ExposureIndex={…type:"ExposureIndex"…}
        const std::string b = "." + var + "={";
        for (size_t p = s.find(b); p != std::string::npos; p = s.find(b, p + 1)) {
            const size_t f = s.find('}', p);
            if (f == std::string::npos || f - p > 700) continue;
            for (size_t q = s.find("type:", p); q < f; q = s.find("type:", q + 1)) {
                const char c = s[q + 5];
                if (Letra(s[q - 1]) || (c != '"' && c != '\'')) continue;
                return s.substr(q + 6, s.find(c, q + 6) - q - 6);
            }
        }
        return var;
    }
    std::vector<std::string> Lista(const std::string& tipo) const {  // «Tipo:"UNO DOS".split(" ")» o «Tipo:["UNO","DOS"]»
        const std::string b = tipo + ":";
        for (size_t p = s.find(b); p != std::string::npos; p = s.find(b, p + 1)) {
            if (p && Letra(s[p - 1])) continue;
            size_t q = p + b.size();
            while (q < s.size() && s[q] == ' ') ++q;
            std::vector<std::string> v;
            if (q < s.size() && (s[q] == '"' || s[q] == '\'')) {
                const size_t f = s.find(s[q], q + 1);
                if (f == std::string::npos || s.compare(f + 1, 7, ".split(")) continue;
                for (size_t i = q + 1; i < f;) { size_t e = s.find(' ', i); if (e == std::string::npos || e > f) e = f; if (e > i) v.push_back(s.substr(i, e - i)); i = e + 1; }
            } else if (q < s.size() && s[q] == '[') {
                const size_t f = s.find(']', q);
                for (size_t i = q + 1; f != std::string::npos && i < f; ++i) if (s[i] == '"' || s[i] == '\'') { const size_t e = s.find(s[i], i + 1); if (e == std::string::npos || e > f) break; v.push_back(s.substr(i + 1, e - i - 1)); i = e; }
            }
            // con el mismo nombre hay listas de identificadores de la página («_aiYR0OjXEeSdT43XlOyQBg»): no son estas
            if (!v.empty() && !std::all_of(v.begin(), v.end(), [](const std::string& x) { return x.size() >= 20 && x[0] == '_'; })) return v;
        }
        return {};
    }
    std::string Rotulo(const std::string& tipo, const std::string& t) const {
        for (const char* sep : {"=\"", ":\""}) {
            const std::string b = "ENUM_" + tipo + "_" + t + sep;
            const size_t p = s.find(b);
            if (p != std::string::npos) return s.substr(p + b.size(), s.find('"', p + b.size()) - p - b.size());
        }
        return "";
    }
};
bool PrimerNumero(const std::string& s, double& v) {
    const size_t p = s.find_first_of("0123456789");
    if (p == std::string::npos) return false;
    v = std::strtod(s.c_str() + p, nullptr);
    return true;
}
}  // namespace

std::string CamaraRed::Dentro::Una_Arri() {
    Http h, orden;
    h.Sitio(sitio);
    orden.Sitio(sitio);
    Http::Respuesta r;
    std::string err;
    std::map<std::string, Js> var;
    std::map<std::string, std::string> cmd;
    std::string sesion;
    auto vivo = [&] { return !Fin(); };
    auto todo = [&]() -> std::string {
        Js j;
        if (!h.Pide("GET", "/all.cgi", "", "", 15000, r, err, vivo)) return err;
        if (r.codigo != 200 || !LeeJs(r.cuerpo, j) || !j.Hijo("variables")) return "contesta, pero no como una ARRI. ¿Tiene activada su web (Web Remote)?";
        var.clear();
        cmd.clear();
        for (const auto& x : j.Hijo("variables")->h) var[x.first] = x.second;
        if (const Js* c = j.Hijo("commands")) for (const auto& x : c->h) if (x.second.que == Js::Txt && !cmd.count(x.second.t)) cmd[x.second.t] = x.first;
        const Js* id = j.Hijo("id");
        sesion = id ? id->que == Js::Txt ? id->t : TextoJs(*id) : "";
        return "";
    };
    err = todo();
    if (!err.empty()) return err;
    NombresArri nom;
    {
        std::string e2;
        if (h.Pide("GET", "/js/all-dg.min.js", "", "", 20000, r, e2, vivo) && r.codigo == 200) nom.s.swap(r.cuerpo);
        if (Fin()) return "";
    }
    auto hay = [&](std::initializer_list<const char*> v) -> std::string { for (const char* k : v) if (var.count(k)) return k; return ""; };
    const std::string vEstado = hay({"MajorState", "CameraState", "RecState", "RecordingState"}), vEi = hay({"ExposureIndex"}), vNd = hay({"NDFilterPosition"}), vObt = hay({"ShutterNominal"}), vFps = hay({"FPSNominal"}),
                      vWb = hay({"WBCurrentKelvin"}), vTi = hay({"WBCurrentColorComp"}), vClip = hay({"ClipName", "ClipNameCurrent"}), vLetra = hay({"CameraIndex", "SystemCameraIndex"}), vLente = hay({"LensModelName"});
    const std::string tEstado = nom.Tipo(vEstado), tEi = nom.Tipo(vEi), tNd = nom.Tipo(vNd);
    const std::vector<std::string> estados = nom.Lista(tEstado), eis = nom.Lista(tEi), nds = nom.Lista(tNd);
    std::vector<double> tablaEi, tablaNd;
    for (const auto& t : eis) { double v = 0; if (!PrimerNumero(nom.Rotulo(tEi, t), v)) PrimerNumero(t, v); tablaEi.push_back(v); }
    for (const auto& t : nds) { double v = 0; const std::string q = nom.Rotulo(tNd, t); if (!PrimerNumero(q, v)) v = t.find("CLEAR") != std::string::npos || q.find('-') != std::string::npos ? 0 : -1; tablaNd.push_back(v); }
    if (tablaEi.empty() && !vEi.empty()) {  // sin ese programa: los de la ALEXA Mini, que en la 35 siguen por arriba
        const std::vector<double> t = {160, 200, 250, 320, 400, 500, 640, 800, 1000, 1280, 1600, 2000, 2560, 3200, 4000, 5120, 6400};
        const int n = (int)var[vEi].Numero("max", -1) + 1;
        if (n == 14 || n == 17) tablaEi.assign(t.begin(), t.begin() + n);
    }
    auto valor = [&](const std::string& k) { auto i = var.find(k); const Js* v = i == var.end() ? nullptr : i->second.Hijo("value"); return v ? v->Valor() : 0.; };
    auto fijo = [&](const Js& v) { const Js* x = v.Hijo("readonly"); return x && x->Valor() != 0; };
    auto dentroDe = [&](const std::string& k, const std::string& tabla, MandoRed& m, bool grabando) {
        if (k.empty()) return;
        const Js& v = var[k];
        m.hay = true;
        m.v = valor(k);
        m.min = v.Numero("min", 0);
        m.max = v.Numero("max", 0);
        m.escribe = !fijo(v) && !grabando;
        auto t = var.find(tabla);
        if (t == var.end() || !t->second.Hijo("value")) return;
        for (const auto& x : t->second.Hijo("value")->h) if (x.second.h.size() > 1 && x.second.h[0].second.Valor()) { const double q = x.second.h[1].second.Valor(); if (q >= m.min - 1e-3 && q <= m.max + 1e-3) m.op.push_back(q); }
    };
    auto deLista = [&](const std::string& k, const std::vector<double>& t, MandoRed& m) {
        const int i = (int)valor(k);
        if (k.empty() || i < 0 || i >= (int)t.size() || t[i] < 0) return;
        const Js& v = var[k];
        const Js* p = v.Hijo("properties");
        m.hay = true;
        m.v = t[i];
        m.escribe = !fijo(v);
        for (size_t q = 0; q < t.size(); ++q) if (t[q] >= 0 && (!p || q >= p->h.size() || ((int)p->h[q].second.Valor() & 3) == 3)) m.op.push_back(t[q]);
    };
    auto publica = [&] {
        EstadoRed n;
        n.margen = 1;  // los cambios se cuentan cada 0,2 a 1 s
        n.dato.brand = "ARRI";
        const int s = (int)valor(vEstado);
        if (!vEstado.empty()) n.dato.rec = s >= 0 && s < (int)estados.size() ? estados[s] == "REC" || estados[s] == "RECORDING" : estados.empty() && vEstado == "MajorState" ? s == 5 : -1;
        const bool g = n.dato.rec == 1;
        deLista(vEi, tablaEi, n.m[E::Ei]);
        deLista(vNd, tablaNd, n.m[E::Nd]);
        dentroDe(vObt, "ShutterTable", n.m[E::Obt], g);  // grabando contesta que sí y no lo cambia
        dentroDe(vFps, "FPSTable", n.m[E::Fps], g);
        dentroDe(vWb, "", n.m[E::Wb], false);
        dentroDe(vTi, "", n.m[E::Tinte], false);
        const std::vector<double> usuales[] = {{11.2, 22.5, 45, 90, 144, 172.8, 180, 270, 356}, {24, 25, 30, 48, 50, 60, 75, 100, 120}};
        for (int i : {0, 1}) { MandoRed& m = n.m[i ? E::Fps : E::Obt]; if (m.op.empty()) for (double q : usuales[i]) if (q >= m.min && q <= m.max) m.op.push_back(q); }
        auto texto = [&](const std::string& k) { const Js* v = k.empty() ? nullptr : var[k].Hijo("value"); return v && v->que == Js::Txt ? v->t : std::string(); };
        n.dato.clip = texto(vClip);
        mas["lens"] = texto(vLente);
        mas["camletra"] = vLetra.empty() || valor(vLetra) < 0 || valor(vLetra) > 25 ? "" : std::string(1, (char)('A' + (int)valor(vLetra)));
        Publica(n);
    };
    auto escribe = [&](const std::string& k, const Js& v) {
        Http::Respuesta q;
        std::string e2;
        orden.Pide("POST", "/set.cgi", TextoJs(Js::Obj({{k, v}})), "application/json", 3000, q, e2);
    };
    auto atiende = [&] {
        Atiende(
            [&](E::Que q, double v) {
                auto en = [&](const std::vector<double>& t) { for (size_t i = 0; i < t.size(); ++i) if (std::fabs(t[i] - v) < .01) return (int)i; return -1; };
                if (q == E::Ei || q == E::Nd) { const int i = en(q == E::Ei ? tablaEi : tablaNd); if (i >= 0) escribe(q == E::Ei ? vEi : vNd, i); }
                else escribe(q == E::Obt ? vObt : q == E::Fps ? vFps : q == E::Wb ? vWb : vTi, v);
            },
            [&](bool si) {
                auto i = cmd.find(si ? "RecordingStart" : "RecordingStop");
                Http::Respuesta q;
                std::string e2;
                if (i != cmd.end()) orden.Pide("POST", "/call.cgi", "{\"command\":\"" + i->second + "\",\"set\":{}}", "application/json", 3000, q, e2);
            });
        return !Fin();
    };
    publica();
    double otra = Reloj();
    bool sinCambios = false;  // las que no tienen update.cgi: se pregunta por todo
    while (!Fin()) {
        if (sinCambios) {
            if (!(err = todo()).empty()) return err;
            publica();
            for (const double t = Reloj() + 1; Reloj() < t && atiende();) Duerme(50);
            continue;
        }
        const double t = Reloj();
        // solo con el número que ha dado ella: con uno inventado, su servidor se queda colgado
        if (!h.Pide("GET", "/update.cgi?id=" + sesion, "", "", 12000, r, err, atiende)) return Fin() ? "" : "se ha perdido la conexión";
        Js j;
        if (r.codigo == 404) { sinCambios = true; continue; }
        if (r.codigo != 200 || !LeeJs(r.cuerpo, j)) return "se ha perdido la conexión";
        if (j.Hijo("ERROR")) {  // la sesión se ha cerrado: se abre otra, sin insistir
            if (t - otra < 2) Duerme(1000);
            otra = Reloj();
            if (!(err = todo()).empty()) return err;
            publica();
            continue;
        }
        const Js* v = j.Hijo("variables");
        if (!v || v->h.empty()) { if (Reloj() - t < .1) Duerme(100); continue; }
        for (const auto& x : v->h) {
            Js& a = var[x.first];
            if (x.second.que != Js::Objeto) a.Pon("value", x.second);
            else for (const auto& y : x.second.h) a.Pon(y.first, y.second);
        }
        publica();
    }
    return "";
}

// ------------------------------------------------------------------ RED
std::string CamaraRed::Dentro::Una_Red() {
    Http s;
    s.Sitio(sitio, 9998);
    WebSocket w;
    std::string err, t;
    if (!w.Conecta(s.Maquina(), s.Puerto(), "/", 5000, err)) return err;
    auto manda = [&](Js j) { return w.Manda(TextoJs(j), true); };
    auto pon = [&](const char* id, double v) { manda(Js::Obj({{"type", "rcp_set"}, {"id", id}, {"value", v}})); };
    manda(Js::Obj({{"type", "rcp_config"}, {"strings_decoded", 1}, {"json_minified", 1}, {"include_cacheable_flags", 0}, {"encoding_type", "legacy"}, {"client", Js::Obj({{"name", "Project X"}, {"version", "1"}})}}));
    manda(Js::Obj({{"type", "rcp_get"}, {"id", "CAMERA_INFO"}}));
    for (const char* id : {"RECORD_STATE", "ISO", "COLOR_TEMPERATURE", "TINT", "ND", "SENSOR_FRAME_RATE", "EXPOSURE_DISPLAY", "CLIP_NAME", "CAMERA_ID"}) {
        manda(Js::Obj({{"type", "rcp_subscribe"}, {"id", id}, {"on_off", Js::Bool(true)}}));
        manda(Js::Obj({{"type", "rcp_get"}, {"id", id}}));
    }
    EstadoRed n;
    n.margen = .3;
    n.dato.brand = "RED";
    n.nota = "";
    double oido = Reloj(), pregunta = oido, divTinte = 0;
    bool algo = false;
    while (!Fin()) {
        const int q = w.Recibe(t, 50);
        if (q < 0) return algo ? "se ha perdido la conexión" : "ha cortado la conexión";
        const double a = Reloj();
        if (a - oido > 15) return algo ? "ha dejado de contestar" : "no contesta como una RED";
        if (a - pregunta > 5) { pregunta = a; manda(Js::Obj({{"type", "rcp_get"}, {"id", "RECORD_STATE"}})); }
        Atiende(
            [&](E::Que c, double v) {
                if (c == E::Ei) pon("ISO", std::round(v));
                if (c == E::Wb) pon("COLOR_TEMPERATURE", std::round(v));
                if (c == E::Fps) pon("SENSOR_FRAME_RATE", std::round(v * 1000));
                if (c == E::Tinte && divTinte > 0) pon("TINT", std::round(v * divTinte));
            },
            [&](bool si) { pon("RECORD_STATE", si); });
        Js j;
        if (q == 0) continue;
        oido = a;
        if (!LeeJs(t, j)) continue;
        const std::string tipo = j.Texto("type"), id = j.Texto("id");
        if (tipo == "rcp_session") {  // si no se le contesta, corta
            if (j.Texto("status") != "closed") { Js r = Js::Obj({{"type", "rcp_session"}}); if (const Js* d = j.Hijo("data")) r.Pon("data", *d); manda(r); }
            continue;
        }
        if (tipo == "rcp_cur_cam_info" || id == "CAMERA_INFO") { if (const Js* c = j.Hijo("camera_type")) n.modelo = c->Texto("str"); }
        const Js *cur = j.Hijo("cur"), *dis = j.Hijo("display"), *edi = j.Hijo("edit_info");
        const Js* val = cur ? cur->Hijo("val") : nullptr;
        const std::string texto = dis ? dis->Texto("str") : "";
        if (!val && texto.empty()) continue;
        const bool num = val && val->que == Js::Num;
        if (id == "RECORD_STATE" && num) n.dato.rec = val->n == 1;
        else if (id == "ISO" && num) { n.m[E::Ei].hay = n.m[E::Ei].escribe = true; n.m[E::Ei].v = val->n; n.m[E::Ei].op = {250, 320, 400, 500, 640, 800, 1000, 1280, 1600, 2000, 2560, 3200, 4000, 5120, 6400, 8000, 10240, 12800}; }
        else if (id == "COLOR_TEMPERATURE" && num) { MandoRed& m = n.m[E::Wb]; m.hay = m.escribe = true; m.v = val->n; m.min = 2000; m.max = 10000; }
        else if (id == "TINT" && num) {
            MandoRed& m = n.m[E::Tinte];
            if (edi) divTinte = edi->Numero("divider", divTinte);
            m.hay = divTinte > 0;
            m.escribe = m.hay;
            if (m.hay) m.v = val->n / divTinte;
            m.min = -100; m.max = 100;
        } else if (id == "ND") { MandoRed& m = n.m[E::Nd]; double v = 0; m.hay = !texto.empty(); m.texto = PrimerNumero(texto, v) && v > 0 ? texto : "Clear"; }
        else if (id == "SENSOR_FRAME_RATE") {  // redondea los de 1001: vale más lo que escribe ella
            MandoRed& m = n.m[E::Fps];
            double v = 0;
            if (PrimerNumero(texto, v) && v > 0) { m.v = v; m.hay = true; }
            else if (num && !m.hay) { m.v = val->n / 1000; m.hay = true; }
            m.op = {23.976, 24, 25, 29.97, 30, 48, 50, 60, 75, 100, 120};
        } else if (id == "EXPOSURE_DISPLAY") { n.m[E::Obt].hay = !texto.empty(); n.m[E::Obt].texto = texto; }  // cómo se cambia no está documentado: solo se lee
        else if (id == "CLIP_NAME") n.dato.clip = !texto.empty() ? texto : val->t;
        else if (id == "CAMERA_ID") { const std::string s2 = !texto.empty() ? texto : val->t; mas["camletra"] = s2.size() == 1 ? s2 : ""; }
        else continue;
        n.m[E::Fps].escribe = n.m[E::Fps].hay && n.dato.rec != 1;
        algo = true;
        Publica(n);
    }
    w.Cierra();
    return "";
}

// ------------------------------------------------------------------ Sony VENICE
std::string CamaraRed::Dentro::Una_Venice() {
    if (clave.empty()) return "pide la contraseña de su Web Remote";
    Http h;
    h.Sitio(sitio);
    h.Clave(usuario.empty() ? "admin" : usuario, clave);
    Http::Respuesta r;
    std::string err, b, t;
    if (!h.Pide("GET", "/cgi-bin/getsavonacred.cgi", "", "", 10000, r, err, [&] { return !Fin(); })) return err;
    if (r.codigo == 401 || r.codigo == 403) return "el usuario o la contraseña no valen";
    while (!r.cuerpo.empty() && (unsigned char)r.cuerpo.back() <= ' ') r.cuerpo.pop_back();
    const size_t dos = r.cuerpo.find(':');
    if (r.codigo != 200 || dos == std::string::npos) return "contesta, pero no como una VENICE con el firmware 4.00 o posterior";
    h.Cierra();
    WebSocket w;
    if (!w.Conecta(h.Maquina(), h.Puerto(), "/linear", 8000, err)) return err;
    std::map<std::string, Js> prop;
    std::vector<double> eis;
    int num = 0;
    bool nuevo = false, cortada = false;
    double oido = Reloj();
    auto guarda = [&](const Js& o) {
        for (const auto& x : o.h) {
            Js& a = prop[x.first];
            if (a.que == Js::Objeto && x.second.que == Js::Objeto) for (const auto& y : x.second.h) a.Pon(y.first, y.second);  // un mapa llega entrada a entrada
            else a = x.second;
            nuevo = true;
        }
    };
    auto lista = [&](const Js& o) {
        const Js *e = o.Hijo("Camera.Gain.ExposureIndex.Value"), *v = e && e->h.size() > 2 ? e->En(2) : nullptr;
        if (!v) return;
        eis.clear();
        for (const auto& x : v->h) if (x.second.Valor() > 0) eis.push_back(x.second.Valor());
        nuevo = true;
    };
    auto manda = [&](const char* metodo, const Js& p) { std::string s; PonPack(s, Js::Lis({0, ++num, metodo, p})); w.Manda(s, false); return num; };
    // lee lo que haya; devuelve true si ha llegado la respuesta 'cual'
    auto oye = [&](int ms, int cual, Js* res, std::string* mal) {
        const int q = w.Recibe(t, ms);
        if (q < 0) cortada = true;
        if (q <= 0) return false;
        oido = Reloj();
        b += t;
        size_t i = 0;
        Js j;
        bool es = false;
        while (i < b.size() && LeePack(b, i, j)) {
            if (j.que != Js::Lista || j.h.size() < 3) continue;
            const double que = j.En((size_t)0)->n;
            if (que == 1 && j.h.size() > 3 && (int)j.En(1)->n == cual) { es = true; if (mal && j.En(2)->que != Js::Nada) *mal = TextoJs(*j.En(2)); if (res) *res = *j.En(3); }
            if (que == 2 && j.En(2)->que == Js::Lista) for (const auto& x : j.En(2)->h) { if (j.En(1)->t == "Notify.Property.Value.Changed") guarda(x.second); if (j.En(1)->t == "Notify.Capability.Value.Changed") lista(x.second); }
        }
        b.erase(0, i);
        return es;
    };
    auto pregunta = [&](const char* metodo, const Js& p, Js* res, std::string* mal) {
        const int id = manda(metodo, p);
        for (const double f = Reloj() + 8; Reloj() < f && !Fin() && !cortada;) if (oye(100, id, res, mal)) return true;
        return false;
    };
    std::string mal;
    if (!pregunta("Alternate.Authentication.Basic", Js::Lis({Js::Obj({{"username", r.cuerpo.substr(0, dos)}, {"password", r.cuerpo.substr(dos + 1)}})}), nullptr, &mal)) return cortada ? "ha cortado la conexión" : "no contesta";
    if (!mal.empty()) return "el usuario o la contraseña no valen";
    pregunta("Notify.Subscribe", Js::Lis({Js::Lis({"Notify.Properties", "Notify.Process", "Notify.Property", "Notify.Capability"})}), nullptr, nullptr);
    const char *kEi = "Camera.Gain.ExposureIndex.Value", *kNd = "Camera.NDFilter.Value", *kAng = "Camera.Shutter.Angle.DisplayValue", *kVel = "Camera.Shutter.Speed.DisplayValue", *kModo = "Camera.Shutter.Mode",
               *kWb = "Camera.WhiteBalance.ColorTemperature.Value", *kTi = "Camera.WhiteBalance.ColorTemperature.Tint.Value", *kSq = "Camera.SlowAndQuickMotion.Enabled", *kSqf = "Camera.SlowAndQuickMotion.FrameRate",
               *kFps = "P.Clip.Mediabox.Video.Format.FrameRate", *kRec = "Storage.Media.Recording", *kClip = "P.Clip.Mediabox.ClipName", *kLetra = "System.CameraID";
    Js sel = Js::Obj({}), res;
    for (const char* k : {kEi, kNd, kAng, kVel, kModo, kWb, kTi, kSq, kSqf, kFps, kRec, kClip, kLetra}) sel.Pon(k, Js::Lis({"*"}));
    if (!pregunta("Property.GetValue", Js::Lis({sel}), &res, nullptr)) return cortada ? "ha cortado la conexión" : "no contesta";
    guarda(res);
    if (pregunta("Capability.GetValue", Js::Lis({Js::Lis({kEi})}), &res, nullptr)) lista(res);
    auto plano = [&](const char* k) -> Js {
        auto i = prop.find(k);
        if (i == prop.end()) return Js();
        const Js& v = i->second;
        if (v.que != Js::Objeto) return v;
        for (const char* s2 : {"cam", "main"}) if (const Js* x = v.Hijo(s2)) return *x;
        return v.h.empty() ? Js() : v.h[0].second;
    };
    auto publica = [&] {
        EstadoRed n;
        n.margen = .3;
        n.dato.brand = "SONY";
        n.modelo = "VENICE";
        auto i = prop.find(kRec);
        if (i != prop.end()) { n.dato.rec = i->second.t == "Recording"; for (const auto& x : i->second.h) if (x.second.t == "Recording") n.dato.rec = 1; }
        auto nume = [&](const char* k, E::Que q, double mi, double ma) { const double v = plano(k).Valor(-1e9); if (v < -1e8) return; MandoRed& m = n.m[q]; m.hay = m.escribe = true; m.v = v; m.min = mi; m.max = ma; };
        nume(kEi, E::Ei, 0, 0);
        n.m[E::Ei].op = eis;
        n.m[E::Ei].escribe = n.m[E::Ei].hay && !eis.empty();
        const double nd = plano(kNd).Valor();
        if (nd >= 1) { MandoRed& m = n.m[E::Nd]; m.hay = m.escribe = true; m.v = std::round(std::log2(nd)) * .3; for (int k = 0; k < 9; ++k) m.op.push_back(k * .3); }
        const bool grab = n.dato.rec == 1;
        if (plano(kModo).t == "Speed") { n.m[E::Obt].hay = true; n.m[E::Obt].texto = plano(kVel).t; }
        else { nume(kAng, E::Obt, 4.2, 360); n.m[E::Obt].op = {5.6, 11.2, 22.5, 45, 90, 144, 172.8, 180, 360}; n.m[E::Obt].escribe = n.m[E::Obt].hay && !grab; }
        const bool sq = plano(kSq).n != 0;
        nume(sq ? kSqf : kFps, E::Fps, 1, 120);
        n.m[E::Fps].op = {24, 25, 30, 48, 50, 60, 75};
        n.m[E::Fps].escribe = n.m[E::Fps].hay && !grab;
        nume(kWb, E::Wb, 2000, 15000);
        nume(kTi, E::Tinte, -99, 99);
        n.dato.clip = plano(kClip).t;
        mas["camletra"] = plano(kLetra).t.size() == 1 ? plano(kLetra).t : "";
        Publica(n);
    };
    publica();
    double viva = Reloj();
    while (!Fin()) {
        nuevo = false;
        oye(50, 0, nullptr, nullptr);
        if (cortada) return "se ha perdido la conexión";
        if (nuevo) publica();
        const double a = Reloj();
        if (a - oido > 12) return "ha dejado de contestar";
        if (a - viva > 3) { viva = a; manda("Property.GetValue", Js::Lis({Js::Obj({{"Network.Connection.KeepAlive", Js::Lis({"cam"})}})})); }
        Atiende(
            [&](E::Que q, double v) {
                Js o = Js::Obj({});
                if (q == E::Ei) o.Pon(kEi, Num(v, 0) + "EI");
                if (q == E::Nd) { const int k = (int)std::lround(v / .3); o.Pon("Camera.NDFilter.Mode", k ? "Preset" : "PresetClear"); o.Pon(kNd, 1 << k); }
                if (q == E::Obt) { char s2[16]; snprintf(s2, sizeof(s2), "%.1f", v); o.Pon(kModo, "Angle"); o.Pon(kAng, s2); }
                if (q == E::Fps) {  // la velocidad del proyecto no se toca: la del sensor va por S&Q
                    const bool sq = std::fabs(plano(kFps).Valor() - v) > .05;
                    o.Pon(kSq, Js::Bool(sq));
                    if (sq) { o.Pon(kSqf, v); o.Pon("Camera.SlowAndQuickMotion.FrameRate.Denominator", 1); }
                }
                if (q == E::Wb || q == E::Tinte) { o.Pon("Camera.WhiteBalance.ColorTemperature.Type", "User"); o.Pon(q == E::Wb ? kWb : kTi, Num(v, 0)); }
                manda("Property.SetValue", Js::Lis({o}));
            },
            [&](bool) { manda("Button.SendKeys", Js::Lis({Js::Lis({"Rec"})})); });  // esta tecla arranca y para: solo se pulsa si no está como se pide
    }
    w.Cierra();
    return "";
}
