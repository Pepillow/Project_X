#include "Router.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>

#include "Http.h"
#include "Js.h"

namespace {
double Reloj() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void Duerme(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
}  // namespace

struct RouterRed::Dentro {
    std::mutex m;
    bool fin = false;
    Marca marca = Videohub;
    std::string sitio, clave;
    EstadoRouter e;
    std::vector<std::pair<int, int>> pide;

    bool Fin() { std::lock_guard<std::mutex> l(m); return fin; }
    void Publica(const EstadoRouter& n) { std::lock_guard<std::mutex> l(m); e = n; }
    std::vector<std::pair<int, int>> Toma() { std::lock_guard<std::mutex> l(m); std::vector<std::pair<int, int>> v; v.swap(pide); return v; }
    std::string UnVideohub();
    std::string UnKumo();
    void Corre() {
        while (!Fin()) {
            EstadoRouter n;
            n.nota = marca == Videohub ? UnVideohub() : UnKumo();
            if (Fin()) return;
            Toma();
            Publica(n);
            for (const double t = Reloj() + 3; Reloj() < t && !Fin();) Duerme(50);
        }
    }
};
RouterRed::RouterRed(Marca m, const std::string& sitio, const std::string& clave) : d_(std::make_shared<Dentro>()) {
    d_->marca = m;
    d_->sitio = sitio;
    d_->clave = clave;
    d_->e.nota = "Conectando…";
    std::thread([d = d_] { d->Corre(); }).detach();
}
RouterRed::~RouterRed() { std::lock_guard<std::mutex> l(d_->m); d_->fin = true; }
EstadoRouter RouterRed::Ver() const { std::lock_guard<std::mutex> l(d_->m); return d_->e; }
void RouterRed::Pon(const std::vector<std::pair<int, int>>& v) {
    std::lock_guard<std::mutex> l(d_->m);
    if (d_->e.dentro) d_->pide.insert(d_->pide.end(), v.begin(), v.end());
}

// Bloques de líneas: un título acabado en dos puntos, sus líneas y una vacía. A cada orden contesta ACK o NAK
std::string RouterRed::Dentro::UnVideohub() {
    Http s;
    s.Sitio(sitio, 9990);
    Tcp c;
    std::string err, b;
    if (!c.Conecta(s.Maquina(), s.Puerto(), 3000, err)) return err;
    EstadoRouter n;
    std::deque<bool> espera;  // lo que falta por contestar; true: era un cambio
    double oido = Reloj(), ping = oido;
    char d[8192];
    auto cabe = [&](size_t k) { if (n.ruta.size() < k) { n.ruta.resize(k, -1); n.fija.resize(k, false); } };
    while (!Fin()) {
        const int q = c.Recibe(d, sizeof(d), 50);
        if (q < 0) return n.dentro ? "se ha perdido la conexión" : "ha cortado la conexión";
        const double t = Reloj();
        if (q > 0) { b.append(d, (size_t)q); oido = t; }
        if (t - oido > 15) return "ha dejado de contestar";
        if (t - ping > 5) { ping = t; c.Envia("PING:\n\n", 7); espera.push_back(false); }
        bool nuevo = false;
        for (size_t f; (f = b.find("\n\n")) != std::string::npos; b.erase(0, f + 2)) {
            std::vector<std::string> l;
            for (size_t i = 0; i <= f;) { const size_t z = std::min(b.find('\n', i), f); if (z > i) l.push_back(b.substr(i, z - i)); i = z + 1; }
            if (l.empty()) continue;
            if (l[0] == "ACK" || l[0] == "NAK") {
                if (!espera.empty()) { if (espera.front()) { n.nota = l[0] == "NAK" ? "no ha aceptado el cambio" : ""; nuevo = true; } espera.pop_front(); }
                l.erase(l.begin());
                if (l.empty()) continue;
            }
            const std::string que = l[0];
            for (size_t k = 1; k < l.size(); ++k) {
                const size_t e2 = l[k].find(' ');
                const int i = atoi(l[k].c_str());
                const std::string v = e2 == std::string::npos ? "" : l[k].substr(e2 + 1);
                if (que == "VIDEOHUB DEVICE:") {
                    const size_t p = l[k].find(": ");
                    const std::string clave2 = l[k].substr(0, p), val = p == std::string::npos ? "" : l[k].substr(p + 2);
                    if (clave2 == "Model name") n.modelo = val;
                    if (clave2 == "Device present" && val != "true") { n.nota = "el Videohub no está listo"; }
                    if (clave2 == "Video inputs") n.entradas.resize(std::clamp(atoi(val.c_str()), 0, 512));
                    if (clave2 == "Video outputs") { n.salidas.resize(std::clamp(atoi(val.c_str()), 0, 512)); cabe(n.salidas.size()); }
                    continue;
                }
                if (i < 0 || i > 511 || l[k][0] < '0' || l[k][0] > '9') continue;
                if (que == "INPUT LABELS:") { if ((int)n.entradas.size() <= i) n.entradas.resize(i + 1); n.entradas[i] = v; }
                if (que == "OUTPUT LABELS:") { if ((int)n.salidas.size() <= i) n.salidas.resize(i + 1); n.salidas[i] = v; cabe(n.salidas.size()); }
                if (que == "VIDEO OUTPUT ROUTING:") { cabe(i + 1); n.ruta[i] = atoi(v.c_str()); }
                if (que == "VIDEO OUTPUT LOCKS:") { cabe(i + 1); n.fija[i] = v == "L"; }  // U libre, O mía, L de otro
            }
            if (que == "VIDEO OUTPUT ROUTING:") n.dentro = true;
            nuevo = true;
        }
        if (nuevo && n.dentro) Publica(n);
        const auto v = Toma();
        if (!v.empty()) {
            std::string o = "VIDEO OUTPUT ROUTING:\n";
            for (const auto& x : v) o += std::to_string(x.first) + " " + std::to_string(x.second) + "\n";
            o += "\n";
            c.Envia(o.data(), o.size());
            espera.push_back(true);
        }
    }
    return "";
}

std::string RouterRed::Dentro::UnKumo() {
    Http h, oye;
    h.Sitio(sitio);
    Http::Respuesta r;
    std::string err;
    auto sigue = [&] { return !Fin(); };
    if (!clave.empty()) {
        std::string c;
        for (unsigned char x : clave) { char b[4]; snprintf(b, sizeof(b), "%%%02X", x); c += b; }
        if (!h.Pide("POST", "/authenticator/login", "password_provided=" + c, "application/x-www-form-urlencoded", 4000, r, err, sigue)) return err;
        if (r.cuerpo.find("success") == std::string::npos) return "la contraseña no vale";
    }
    if (!h.Pide("GET", "/config?action=connect&configid=0", "", "", 4000, r, err, sigue)) return err;
    Js j;
    if (r.codigo != 200) return "pide la contraseña";
    if (!LeeJs(r.cuerpo, j) || !j.Hijo("connectionid")) return "contesta, pero no como un Kumo";
    const Js* id = j.Hijo("connectionid");
    const std::string con = id->que == Js::Txt ? id->t : TextoJs(*id);
    oye = h;
    auto lee = [&](const std::string& p) -> Js {
        Js q;
        if (Fin() || !h.Pide("GET", "/config?action=get&configid=0&paramid=eParamID_" + p, "", "", 4000, r, err, sigue) || r.codigo != 200 || !LeeJs(r.cuerpo, q)) return Js();
        const Js* v = q.Hijo("value");
        return v ? *v : Js();
    };
    EstadoRouter n;
    n.modelo = "KUMO";
    const int ne = (int)lee("NumberOfSources").Valor(-1), ns = (int)lee("NumberOfDestinations").Valor(-1);
    if (ne < 1 || ns < 1 || ne > 256 || ns > 256) return Fin() ? "" : "contesta, pero no dice cuántas entradas tiene";
    std::vector<std::string> l1[2], l2[2];
    for (int s = 0; s < 2; ++s) {
        const std::string que = s ? "XPT_Destination" : "XPT_Source";
        for (int i = 1; i <= (s ? ns : ne); ++i) { l1[s].push_back(lee(que + std::to_string(i) + "_Line_1").t); l2[s].push_back(lee(que + std::to_string(i) + "_Line_2").t); }
    }
    auto nombres = [&] { for (int s = 0; s < 2; ++s) { auto& v = s ? n.salidas : n.entradas; v.clear(); for (size_t i = 0; i < l1[s].size(); ++i) v.push_back(l1[s][i] + (l2[s][i].empty() ? "" : " ") + l2[s][i]); } };
    nombres();
    for (int i = 1; i <= ns; ++i) {
        n.ruta.push_back((int)lee("XPT_Destination" + std::to_string(i) + "_Status").Valor(0) - 1);
        n.fija.push_back(lee("XPT_Destination" + std::to_string(i) + "_Locked").Valor() == 1);
    }
    if (Fin()) return "";
    n.dentro = true;
    Publica(n);
    auto atiende = [&] {
        for (const auto& x : Toma()) {
            Http::Respuesta q;
            std::string e2;
            const bool bien = h.Pide("GET", "/config?action=set&configid=0&paramid=eParamID_XPT_Destination" + std::to_string(x.first + 1) + "_Status&value=" + std::to_string(x.second + 1), "", "", 4000, q, e2) && q.codigo == 200;
            if (bien && x.first < (int)n.ruta.size()) n.ruta[x.first] = x.second;
            n.nota = bien ? "" : "no ha aceptado el cambio";
            Publica(n);
        }
        return !Fin();
    };
    while (atiende()) {
        const double t = Reloj();
        if (!oye.Pide("GET", "/config?action=wait_for_config_events&configid=0&connectionid=" + con, "", "", 15000, r, err, atiende)) return Fin() ? "" : "se ha perdido la conexión";
        Js v;
        if (r.codigo != 200 || !LeeJs(r.cuerpo, v)) return "se ha perdido la conexión";
        bool nuevo = false;
        for (const auto& x : v.h) {
            const std::string p = x.second.Texto("param_id");
            const bool dest = p.compare(0, 24, "eParamID_XPT_Destination") == 0, fuente = p.compare(0, 19, "eParamID_XPT_Source") == 0;
            if (!dest && !fuente) continue;
            const int i = atoi(p.c_str() + (dest ? 24 : 19)) - 1;
            const Js *num = x.second.Hijo("int_value"), *txt = x.second.Hijo("str_value");
            if (i < 0 || i >= (dest ? ns : ne)) continue;
            if (dest && p.find("_Status") != std::string::npos && num) n.ruta[i] = (int)num->Valor() - 1;
            if (dest && p.find("_Locked") != std::string::npos && num) n.fija[i] = num->Valor() == 1;
            if (p.find("_Line_1") != std::string::npos && txt) l1[dest][i] = txt->t;
            if (p.find("_Line_2") != std::string::npos && txt) l2[dest][i] = txt->t;
            nuevo = true;
        }
        if (nuevo) { nombres(); Publica(n); }
        else if (Reloj() - t < .1) Duerme(100);
    }
    return "";
}
