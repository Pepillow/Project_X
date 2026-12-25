// Sony FX3, FX6 y BURANO por Camera Remote: PTP por la red, con dos conexiones al puerto 15740 (órdenes y avisos). Con «Access Authentication»
// encendido, como viene de fábrica, las dos van dentro de SSH y hacen falta el usuario y la contraseña que enseña la cámara; apagado, hay que
// aceptar el programa una vez en la pantalla de la cámara (Pairing). Lo que se sabe de estas cámaras sale de github.com/Pepillow/tiles (MIT), que lo
// comprobó con una de cada. De ahí vienen las condiciones de Sony que hay que aceptar antes de conectar: están en NOTICE.
#include <cstdlib>
#include <cstring>

#include <libssh2.h>

#include "CamaraDentro.h"
#include "Red.h"

namespace {
void Pega16(std::string& s, unsigned v) { s += (char)(v & 255); s += (char)(v >> 8 & 255); }
void Pega32(std::string& s, uint32_t v) { Pega16(s, v & 65535); Pega16(s, v >> 16); }
void Pega64(std::string& s, uint64_t v) { Pega32(s, (uint32_t)v); Pega32(s, (uint32_t)(v >> 32)); }
void PegaN(std::string& s, uint64_t v, int n) { for (int i = 0; i < n; ++i) s += (char)(v >> (8 * i) & 255); }
uint64_t Lee(const std::string& s, size_t p, int n) { uint64_t v = 0; for (int i = 0; i < n && p + i < s.size(); ++i) v |= (uint64_t)(unsigned char)s[p + i] << (8 * i); return v; }

// Un dato de la cámara: el valor, si se puede cambiar ahora y cuáles admite
struct Dato {
    int tipo = 0, en = 0;        // en: 0, apagado en este modo; 1, se puede cambiar; 2, solo mirar
    bool cambia = false;
    uint64_t v = 0, min = 0, max = 0, paso = 0;
    std::string t;
    std::vector<uint64_t> op, todas;
    int Bytes() const { const int k = tipo & 255; return k <= 2 ? 1 : k <= 4 ? 2 : k <= 6 ? 4 : k <= 8 ? 8 : 16; }
    double Num() const { return tipo == 1 ? (double)(int8_t)v : tipo == 3 ? (double)(int16_t)v : tipo == 5 ? (double)(int32_t)v : (double)v; }
    bool Escribe() const { return cambia && en == 1; }
};
bool LeeTexto(const std::string& s, size_t& p, std::string& t) {  // cuántas letras, con la última a cero, y las letras de dos en dos bytes
    if (p >= s.size()) return false;
    const size_t n = (unsigned char)s[p++];
    if (p + n * 2 > s.size()) return false;
    t.clear();
    for (size_t i = 0; i + 1 < n; ++i) { const unsigned c = (unsigned)Lee(s, p + i * 2, 2); t += c < 128 ? (char)c : '?'; }
    p += n * 2;
    return true;
}
bool LeeDatos(const std::string& s, std::map<int, Dato>& m) {
    size_t p = 8;
    for (uint64_t k = Lee(s, 0, 8); k; --k) {
        if (p + 6 > s.size()) return false;
        const int cod = (int)Lee(s, p, 2);
        Dato d;
        d.tipo = (int)Lee(s, p + 2, 2);
        d.cambia = s[p + 4] == 1;
        d.en = (unsigned char)s[p + 5];
        p += 6;
        const size_t n = (size_t)d.Bytes();
        auto uno = [&] { const uint64_t v = Lee(s, p, (int)std::min<size_t>(n, 8)); p += n; return v; };
        auto lista = [&](std::vector<uint64_t>& l) { const size_t c = (size_t)Lee(s, p, 2); p += 2; if (p + c * n > s.size()) return false; for (size_t i = 0; i < c; ++i) l.push_back(uno()); return true; };
        std::string fabrica;
        if (d.tipo == 0xFFFF) { if (!LeeTexto(s, p, fabrica) || !LeeTexto(s, p, d.t)) return false; }
        else if (d.tipo & 0x4000) {
            for (int i = 0; i < 2; ++i) { const uint64_t c = Lee(s, p, 4); p += 4; if (c > s.size() || p + c * n > s.size()) return false; p += (size_t)c * n; }
        } else if (d.tipo >= 1 && d.tipo <= 10) { uno(); d.v = uno(); }
        else return false;
        if (p >= s.size()) return false;
        const int forma = s[p++];
        if (forma == 1) { d.min = uno(); d.max = uno(); d.paso = uno(); }
        if (forma == 2 && (!lista(d.op) || !lista(d.todas))) return false;
        if (p > s.size()) return false;
        m[cod] = std::move(d);
    }
    return true;
}
double Fps(int k) {  // cómo llama la cámara a cada velocidad del proyecto
    static const double v[] = {0, 120, 100, 60, 50, 30, 25, 24, 23.976, 29.97, 59.94, 19.98, 14.99, 12.5, 12, 11.99, 10, 9.99, 6, 5.99, 5, 4.995, 24, 119.88};
    return k > 0 && k < (int)(sizeof(v) / sizeof(v[0])) ? v[k] : 0;
}
std::string Fraccion(uint64_t v) {  // el obturador en tiempo
    const uint64_t a = v >> 32, b = v & 0xFFFFFFFF;
    return !a || !b ? "" : std::to_string(a) + "/" + std::to_string(b);
}

// ------------------------------------------------------------------ SSH: una conexión y dos canales
std::mutex& Turno() { static std::mutex m; return m; }  // la biblioteca comparte cosas entre sesiones: se usa de una en una, y nunca esperando
void Contesta(const char*, int, const char*, int, int n, const LIBSSH2_USERAUTH_KBDINT_PROMPT*, LIBSSH2_USERAUTH_KBDINT_RESPONSE* r, void** mio) {
    const std::string& clave = *(const std::string*)*mio;
    for (int i = 0; i < n; ++i) {
        r[i].text = (char*)std::malloc(clave.size() + 1);
        std::memcpy(r[i].text, clave.c_str(), clave.size() + 1);
        r[i].length = (unsigned)clave.size();
    }
}
std::string Base64(const unsigned char* d, size_t n) {
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string s;
    for (size_t i = 0; i < n; i += 3) {
        const unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        for (int j = 0; j < 4 && i * 8 + j * 6 < n * 8; ++j) s += k[v >> (18 - 6 * j) & 63];
    }
    return s;
}

class Enlace {
public:
    Tcp t[2];                    // sin SSH, una por canal; con SSH, solo la primera
    ~Enlace() { Cierra(); }
    bool Ssh() const { return s_ != nullptr; }

    // Entra en la cámara por SSH. Devuelve por qué no, o nada. 'sigue': para dejarlo a medias
    template <class F> std::string Entra(const std::string& usuario, const std::string& clave, const std::string& espero, std::string& huella, F&& sigue) {
        clave_ = clave;
        const double fin = Reloj() + 15;
        {
            std::lock_guard<std::mutex> l(Turno());
            static const int listo = libssh2_init(0);
            if (listo) return "no se puede preparar la conexión SSH";
            s_ = libssh2_session_init_ex(nullptr, nullptr, nullptr, &clave_);
            if (!s_) return "no se puede preparar la conexión SSH";
            libssh2_session_set_blocking(s_, 0);
            libssh2_keepalive_config(s_, 0, 60);
        }
        const int m = Hasta(fin, sigue, [&] { return libssh2_session_handshake(s_, (libssh2_socket_t)t[0].Zocalo()); });
        if (m) return m == LIBSSH2_ERROR_EAGAIN ? "no termina de contestar" : "contesta, pero no se entienden por SSH (" + std::to_string(m) + ")";
        {
            std::lock_guard<std::mutex> l(Turno());
            const char* h = libssh2_hostkey_hash(s_, LIBSSH2_HOSTKEY_HASH_SHA256);
            if (!h) return "contesta, pero no dice quién es";
            huella = Base64((const unsigned char*)h, 32);
        }
        if (!espero.empty() && huella != espero) return "ya no es la misma cámara, o le han cambiado la contraseña: vuelve a escribirla aquí";  // antes de mandarle la contraseña
        int r = Hasta(fin, sigue, [&] { return libssh2_userauth_keyboard_interactive_ex(s_, usuario.data(), (unsigned)usuario.size(), Contesta); });
        if (r == LIBSSH2_ERROR_METHOD_NOT_SUPPORTED || r == LIBSSH2_ERROR_METHOD_NONE)
            r = Hasta(fin, sigue, [&] { return libssh2_userauth_password_ex(s_, usuario.data(), (unsigned)usuario.size(), clave.data(), (unsigned)clave.size(), nullptr); });
        if (r) return r == LIBSSH2_ERROR_EAGAIN ? "no termina de contestar" : r == LIBSSH2_ERROR_SOCKET_DISCONNECT || r == LIBSSH2_ERROR_SOCKET_RECV ? "ha cortado la conexión" : "el usuario o la contraseña no valen";
        return "";
    }
    template <class F> bool Canal(int c, F&& sigue) {
        const double fin = Reloj() + 10;
        while (sigue() && Reloj() < fin) {
            {
                std::lock_guard<std::mutex> l(Turno());
                ch_[c] = libssh2_channel_direct_tcpip_ex(s_, "localhost", 15740, "127.0.0.1", 22);  // «localhost»: con 127.0.0.1, la FX3 no deja
                if (ch_[c]) return true;
                if (libssh2_session_last_errno(s_) != LIBSSH2_ERROR_EAGAIN) return false;
            }
            t[0].Espera(false, 50);
        }
        return false;
    }
    bool Envia(int c, const std::string& d) {
        if (!s_) return t[c].Envia(d.data(), d.size());
        const double fin = Reloj() + 5;
        for (size_t p = 0; p < d.size();) {
            ssize_t n;
            { std::lock_guard<std::mutex> l(Turno()); n = libssh2_channel_write_ex(ch_[c], 0, d.data() + p, d.size() - p); }
            if (n > 0) { p += (size_t)n; continue; }
            if (n != LIBSSH2_ERROR_EAGAIN || Reloj() > fin) return false;
            t[0].Espera(true, 50);
        }
        return true;
    }
    // Lo que haya llegado, sin esperar: 1, algo; 0, nada; −1, se ha cortado
    int Recibe(int c, std::string& b) {
        char d[32768];
        if (!s_) { const int n = t[c].Recibe(d, sizeof(d), 0); if (n > 0) b.append(d, (size_t)n); return n < 0 ? -1 : n > 0; }
        std::lock_guard<std::mutex> l(Turno());
        const ssize_t n = libssh2_channel_read_ex(ch_[c], 0, d, sizeof(d));
        if (n > 0) { b.append(d, (size_t)n); return 1; }
        return n == LIBSSH2_ERROR_EAGAIN || (n == 0 && !libssh2_channel_eof(ch_[c])) ? 0 : -1;
    }
    void Espera(int ms) {
        if (!s_) { Tcp::Espera(t[0], t[1], ms); return; }
        int n;
        { std::lock_guard<std::mutex> l(Turno()); libssh2_keepalive_send(s_, &n); }
        t[0].Espera(false, ms);
    }
    void Cierra() {
        if (s_) {
            std::lock_guard<std::mutex> l(Turno());
            for (auto& c : ch_) if (c) { libssh2_channel_free(c); c = nullptr; }
            libssh2_session_disconnect_ex(s_, SSH_DISCONNECT_BY_APPLICATION, "", "");
            libssh2_session_free(s_);
            s_ = nullptr;
        }
        for (auto& x : t) x.Cierra();
    }

private:
    template <class F, class H> int Hasta(double fin, F&& sigue, H&& hace) {
        for (;;) {
            int r;
            { std::lock_guard<std::mutex> l(Turno()); r = hace(); }
            if (r != LIBSSH2_ERROR_EAGAIN || Reloj() > fin || !sigue()) return r;
            t[0].Espera(false, 50);
        }
    }
    LIBSSH2_SESSION* s_ = nullptr;
    LIBSSH2_CHANNEL* ch_[2] = {};
    std::string clave_;
};
}  // namespace

std::string CamaraRed::Dentro::Una_Sony() {
    auto sigue = [&] { return !Fin(); };
    // ---- dónde está
    std::string ip = sitio;
    if (ip.compare(0, 7, "http://") == 0) ip.erase(0, 7);
    ip = ip.substr(0, ip.find('/'));
    int puerto = 0;
    if (const size_t p = ip.rfind(':'); p != std::string::npos) { puerto = atoi(ip.c_str() + p + 1); ip.erase(p); }
    Enlace en;
    std::string err;
    const bool ssh = !clave.empty();
    if (!en.t[0].Conecta(ip, puerto ? puerto : ssh ? 22 : 15740, 5000, err)) {
        Tcp x;
        std::string otro;
        if (!puerto && x.Conecta(ip, ssh ? 15740 : 22, 1500, otro)) {
            pausa = 10;
            return ssh ? "tiene apagado «Access Authentication»: borra aquí la contraseña para emparejarla" : "pide usuario y contraseña: están en su menú, en «Access Authen. Info»";
        }
        return err;
    }
    if (ssh) {
        std::string h;
        const std::string mal = en.Entra(usuario, clave, huella, h, sigue);
        if (!mal.empty()) { if (mal.find("contraseña") != std::string::npos) pausa = 30; return Fin() ? "" : mal; }
        huella = h;
        { std::lock_guard<std::mutex> l(m); e.huella = h; }
        if (!en.Canal(0, sigue)) return "deja entrar, pero no controlarla: mira que tenga encendido el control remoto";
    }

    // ---- paquetes: cuánto mide, de qué tipo es y lo que lleva
    std::string b[2];
    bool cortada = false, cambio = false;
    double oido = Reloj();
    auto manda = [&](int c, uint32_t tipo, const std::string& d) { std::string s; Pega32(s, (uint32_t)(8 + d.size())); Pega32(s, tipo); if (!en.Envia(c, s + d)) cortada = true; };
    auto saca = [&](int c, uint32_t& tipo, std::string& d) {
        if (b[c].size() < 8) return false;
        const size_t n = (size_t)Lee(b[c], 0, 4);
        if (n < 8 || n > (32u << 20)) { cortada = true; return false; }
        if (b[c].size() < n) return false;
        tipo = (uint32_t)Lee(b[c], 4, 4);
        d = b[c].substr(8, n - 8);
        b[c].erase(0, n);
        return true;
    };
    bool avisos = false;  // si ya está el segundo canal
    auto llega = [&](int ms) {
        bool algo = false;
        for (int c = 0; c < (avisos ? 2 : 1); ++c) { const int r = en.Recibe(c, b[c]); if (r < 0) cortada = true; algo = algo || r > 0; }
        if (algo) oido = Reloj();
        else if (!cortada && ms) en.Espera(ms);
        uint32_t t;
        for (std::string d; avisos && saca(1, t, d);) {
            if (t == 13) manda(1, 14, "");                                     // «¿sigues ahí?»
            if (t == 8) { const unsigned q = (unsigned)Lee(d, 0, 2); if (q == 0xC203 || q == 0xC224) cambio = true; }  // ha cambiado algo; ha terminado un REC
        }
    };
    // espera un paquete del primer canal; 0 si se corta o se pasa el tiempo
    auto uno = [&](int c, double hasta_, std::string& d) -> uint32_t {
        uint32_t t;
        while (!cortada && sigue()) {
            if (saca(c, t, d)) { if (t != 13) return t; manda(c, 14, ""); continue; }
            if (Reloj() > hasta_) return 0;
            llega(20);
        }
        return 0;
    };
    uint32_t orden = 0;
    // una orden: devuelve lo que contesta (0x2001, bien) o 0
    auto opera = [&](int op, const std::vector<uint32_t>& p, const std::string* lleva, std::string* trae, int ms) -> unsigned {
        const uint32_t n = ++orden;
        std::string s, d;
        Pega32(s, lleva ? 2 : 1);
        Pega16(s, (unsigned)op);
        Pega32(s, n);
        for (uint32_t x : p) Pega32(s, x);
        manda(0, 6, s);
        if (lleva) { std::string a, z; Pega32(a, n); Pega64(a, lleva->size()); manda(0, 9, a); Pega32(z, n); manda(0, 12, z + *lleva); }
        if (trae) trae->clear();
        const double hasta_ = Reloj() + ms / 1000.;
        while (const uint32_t t = uno(0, hasta_, d)) {
            if ((t == 10 || t == 12) && trae && Lee(d, 0, 4) == n) trae->append(d, 4, std::string::npos);
            if (t == 7 && Lee(d, 2, 4) == n) return (unsigned)Lee(d, 0, 2);
        }
        return 0;
    };

    // ---- presentarse
    std::string s, d;
    for (size_t i = 0; i < 16; ++i) s += (char)(i * 2 + 1 < id.size() ? strtol(id.substr(i * 2, 2).c_str(), nullptr, 16) : 7);
    for (const char* k = "Project X"; ; ++k) { Pega16(s, (unsigned char)*k); if (!*k) break; }
    Pega32(s, 0x10000);
    manda(0, 1, s);
    uint32_t t = uno(0, Reloj() + (ssh ? 10 : 3), d);
    if (!t && !ssh && !cortada && sigue()) {  // la cámara no contesta hasta que alguien lo acepta en su pantalla
        Nota("acepta «Project X» en la cámara, en su menú Pairing");
        t = uno(0, Reloj() + 90, d);
    }
    if (Fin()) return "";
    if (t == 5) return Lee(d, 0, 4) == 2 ? "está ocupada con otro programa" : "no ha dejado entrar: abre su menú Pairing y acepta «Project X»";
    if (t != 2) return cortada ? "ha cerrado la conexión: solo deja entrar a un programa a la vez" : ssh ? "no contesta" : "nadie lo ha aceptado en la cámara";
    const uint32_t numero = (uint32_t)Lee(d, 0, 4);
    if (ssh ? !en.Canal(1, sigue) : !en.t[1].Conecta(ip, puerto ? puerto : 15740, 5000, err)) return "no se puede abrir la conexión de avisos";
    avisos = true;
    s.clear();
    Pega32(s, numero);
    manda(1, 3, s);
    // la respuesta llega por el canal de avisos, así que se mira a mano
    for (const double f = Reloj() + 5; !cortada && Reloj() < f && sigue();) {
        const int r = en.Recibe(1, b[1]);
        if (r < 0) cortada = true;
        if (saca(1, t, d) && t == 4) break;
        if (r == 0) en.Espera(20);
        t = 0;
    }
    const char* kOcupada = "ha cerrado la conexión: solo deja entrar a un programa a la vez";
    if (cortada || t != 4) return cortada ? kOcupada : "no contesta";
    const unsigned kBien = 0x2001;
    unsigned r = opera(0x1002, {1}, nullptr, nullptr, 8000);
    if (r == 0x201E) { opera(0x1003, {}, nullptr, nullptr, 3000); r = opera(0x1002, {1}, nullptr, nullptr, 8000); }  // una sesión que alguien dejó abierta
    if (r != kBien) return cortada ? kOcupada : "no abre la sesión";
    std::string info;
    for (uint32_t fase = 1; fase <= 2; ++fase) if (opera(0x9201, {fase, 0, 0}, nullptr, &d, 8000) != kBien) return cortada ? kOcupada : "no abre la sesión";
    for (int i = 0; i < 20 && info.empty() && !cortada && sigue(); ++i) { if (i) Duerme(300); if (opera(0x9202, {300, 1}, nullptr, &info, 8000) != kBien) break; }
    if (info.size() < 6) return cortada ? kOcupada : "no cuenta qué sabe hacer";
    if (opera(0x9201, {3, 0, 0}, nullptr, &d, 8000) != kBien) return cortada ? kOcupada : "no abre la sesión";
    opera(0x9210, {1, 0}, nullptr, nullptr, 8000);  // control remoto; si ya lo estaba, lo dice, y da igual
    std::vector<int> mandos;  // qué botones se le pueden pulsar
    { size_t p = 2; const size_t n = (size_t)Lee(info, p, 4); p += 4 + n * 2; const size_t k = p < info.size() ? (size_t)Lee(info, p, 4) : 0; for (size_t i = 0; i < k && p + 6 + i * 2 <= info.size(); ++i) mandos.push_back((int)Lee(info, p + 4 + i * 2, 2)); }
    auto sabe = [&](int c) { return std::find(mandos.begin(), mandos.end(), c) != mandos.end(); };
    std::string modelo;
    if (opera(0x1001, {}, nullptr, &d, 8000) == kBien) {
        size_t p = 8;
        std::string x;
        bool bien = LeeTexto(d, p, x);
        p += 2;
        for (int i = 0; i < 5 && bien; ++i) { const uint64_t n = Lee(d, p, 4); bien = n < 4096; p += 4 + (size_t)n * 2; }
        if (bien && LeeTexto(d, p, x)) LeeTexto(d, p, modelo);
    }

    // ---- los datos
    std::map<int, Dato> v;
    auto pide_ = [&](bool todo) { return opera(0x9209, {todo ? 0u : 1u, 1}, nullptr, &d, 10000) == kBien && (d.size() < 8 || LeeDatos(d, v)); };
    if (!pide_(true) || v.empty()) return cortada ? "se ha perdido la conexión" : "entra, pero no da sus datos";
    auto dato = [&](int c) -> const Dato* { const auto i = v.find(c); return i == v.end() || (!i->second.en && i->second.tipo != 0xFFFF) ? nullptr : &i->second; };
    auto escribe = [&](int c, double x) {
        const auto i = v.find(c);
        if (i == v.end()) return;
        std::string q;
        PegaN(q, (uint64_t)(int64_t)std::llround(x), i->second.Bytes());
        opera(0x9205, {(uint32_t)c, 1}, &q, nullptr, 5000);
    };
    auto grabando = [&] {  // FX3, por un dato; FX6 y BURANO, por el estado de su grabador
        if (v.count(0xD21D)) return v[0xD21D].v == 1 ? 1 : 0;
        if (v.count(0xE010)) return v[0xE010].v == 4 ? 1 : 0;
        return -1;
    };
    auto cualEi = [&] {  // en Cine EI manda uno; en los demás modos, el otro
        for (int en_ : {1, 2}) for (int c : {0xD022, 0xD21E}) if (v.count(c) && v[c].en == en_ && v[c].v) return c;
        return 0;
    };
    auto publica = [&] {
        EstadoRed n;
        n.margen = .3;
        n.huella = huella;
        n.modelo = modelo;
        n.dato.brand = "SONY";
        n.dato.rec = grabando();
        const bool grab = n.dato.rec == 1;
        if (const int c = cualEi()) { MandoRed& x = n.m[E::Ei]; x.hay = true; x.v = v[c].Num(); x.escribe = v[c].Escribe() && !v[c].op.empty(); for (auto o : v[c].op) x.op.push_back((double)o); }
        if (v.count(0xD018)) {  // si lleva filtros; la densidad, aparte
            MandoRed& x = n.m[E::Nd];
            const Dato* od = dato(0xD14F);
            const bool puesto = v[0xD018].v == 2;
            x.hay = !puesto || (od && od->v != 0xFFFF);
            x.v = puesto && od ? od->v / 100. : 0;
            x.escribe = od && od->Escribe() && v[0xD018].Escribe();
            x.op.push_back(0);
            if (od) for (auto o : od->op) if (o != 0xFFFF) x.op.push_back(o / 100.);
        }
        {
            MandoRed& x = n.m[E::Obt];
            const Dato *modo = dato(0xD010), *est = dato(0xD011), *ang = dato(0xD00E), *vel = dato(0xD016), *exp = dato(0xD017);
            if (est && est->v == 4) { x.hay = true; x.texto = "ECS"; }
            else if (ang && (!modo || modo->v == 2)) { x.hay = true; x.v = ang->v / 1000.; x.escribe = ang->Escribe(); for (auto o : ang->op) x.op.push_back(o / 1000.); }
            else if (est && est->v == 1) { x.hay = true; x.texto = "Off"; }
            else if (vel || exp) { x.texto = Fraccion((vel ? vel : exp)->v); x.hay = !x.texto.empty(); }
        }
        if (const Dato* p = dato(0xD286)) {
            // la velocidad del proyecto no se toca: la del sensor va por S&Q, en las que lo tienen aparte
            MandoRed& x = n.m[E::Fps];
            const Dato *sq = dato(0xD051), *f = dato(0xD052);
            const double proyecto = Fps((int)p->v);
            x.v = sq && sq->v == 2 && f && f->v ? (double)f->v : proyecto;
            x.hay = x.v > 0;
            x.escribe = sq && f && sq->Escribe() && !grab && proyecto > 0;
            if (x.escribe) { x.op.push_back(proyecto); for (auto o : f->op) if (o && std::fabs((double)o - proyecto) > .1) x.op.push_back((double)o); }
        }
        if (const Dato* w = dato(0xD20F); w && w->v && w->v != 0xFFFF) { MandoRed& x = n.m[E::Wb]; x.hay = true; x.v = (double)w->v; x.escribe = w->Escribe(); x.min = w->min ? (double)w->min : 2500; x.max = w->max > w->min ? (double)w->max : 9900; }
        if (const Dato* g = dato(0xD210)) { MandoRed& x = n.m[E::Tinte]; x.hay = true; x.v = (192. - (double)g->v) / 4; x.min = -9; x.max = 9; x.escribe = g->Escribe(); }  // la FX3: al revés y de cuarto en cuarto
        else if (const Dato* h = dato(0xD00D)) { MandoRed& x = n.m[E::Tinte]; x.hay = true; x.v = h->Num(); x.min = -99; x.max = 99; x.escribe = h->Escribe(); }
        if (const auto i = v.find(0xE00B); i != v.end()) n.dato.clip = i->second.t;
        Publica(n);
    };
    publica();
    double cambiado = 0, ultima = Reloj(), sonda = 0;
    bool prioridad = false;
    cambio = false;
    while (sigue()) {
        llega(50);
        { std::string x; for (uint32_t q; saca(0, q, x);) if (q == 13) manda(0, 14, ""); }
        if (cortada) return "se ha perdido la conexión";
        const double a = Reloj();
        if (a - oido > 5 && a - sonda > 5) { sonda = a; manda(0, 13, ""); }  // «¿sigues ahí?»
        if (a - oido > 14) return "ha dejado de contestar";
        if (cambio) { cambio = false; if (!cambiado) cambiado = a; }
        if ((cambiado && a - cambiado > .08) || a - ultima > 20) {  // solo lo que haya cambiado
            cambiado = 0;
            ultima = a;
            if (pide_(false)) publica();
            else if (cortada) return "se ha perdido la conexión";
        }
        Atiende(
            [&](E::Que q, double x) {
                if (!prioridad) { prioridad = true; std::string uno_(1, (char)1); opera(0x9205, {0xD25A, 1}, &uno_, nullptr, 3000); }  // que haga caso al mando a distancia; se suelta al cerrar
                if (q == E::Ei && cualEi()) escribe(cualEi(), x);
                if (q == E::Nd) { if (x < .05) escribe(0xD018, 1); else { if (v[0xD018].v != 2) escribe(0xD018, 2); escribe(0xD14F, x * 100); } }
                if (q == E::Obt) escribe(0xD00E, x * 1000);
                if (q == E::Fps) { const bool sq = std::fabs(Fps((int)v[0xD286].v) - x) > .05; escribe(0xD051, sq ? 2 : 1); if (sq) escribe(0xD052, x); }
                if (q == E::Wb) { const double p = std::max<double>(1, (double)v[0xD20F].paso); escribe(0xD20F, std::round(x / p) * p); }
                if (q == E::Tinte) { if (dato(0xD210)) escribe(0xD210, 192 - x * 4); else escribe(0xD00D, x); }
                cambio = true;
            },
            [&](bool si) {
                auto pulsa = [&](int c, unsigned como) { std::string q; Pega16(q, como); opera(0x9207, {(uint32_t)c, 1}, &q, nullptr, 5000); };
                if (sabe(0xD2C8)) pulsa(0xD2C8, si ? 2 : 1);  // apretado, graba; suelto, para: repetirlo no cambia nada
                else if (sabe(0xF001) && grabando() >= 0) { pulsa(0xF001, 2); pulsa(0xF001, 1); }  // este arranca y para: solo si se sabe cómo está
                cambio = true;
            });
        if (cortada) return "se ha perdido la conexión";
    }
    cortada = false;
    // despedirse, para que pueda entrar otro
    { std::string x; Pega32(x, 1); Pega16(x, 0x1003); Pega32(x, ++orden); Pega32(x, 1); manda(0, 6, x); for (const double f = Reloj() + .5; Reloj() < f && !cortada;) { uint32_t q; if (saca(0, q, x)) { if (q == 7) break; continue; } if (en.Recibe(0, b[0]) < 0) break; en.Espera(20); } }
    return "";
}
