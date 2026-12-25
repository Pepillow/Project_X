#include "Http.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {
using Reloj = std::chrono::steady_clock;
int Quedan(Reloj::time_point fin) { return (int)std::max<long long>(0, std::chrono::duration_cast<std::chrono::milliseconds>(fin - Reloj::now()).count()); }
std::string Baja(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
std::string Hex(const uint8_t* d, size_t n) { std::string s; char b[3]; for (size_t i = 0; i < n; ++i) { snprintf(b, sizeof(b), "%02x", d[i]); s += b; } return s; }
std::string Azar(int n) { thread_local std::mt19937 g(std::random_device{}()); std::string s; for (int i = 0; i < n; ++i) s += (char)(g() & 255); return s; }
std::string B64(const std::string& s) {
    static const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    for (size_t i = 0; i < s.size(); i += 3) {
        const unsigned v = (unsigned char)s[i] << 16 | (i + 1 < s.size() ? (unsigned char)s[i + 1] : 0) << 8 | (i + 2 < s.size() ? (unsigned char)s[i + 2] : 0);
        o += a[v >> 18]; o += a[v >> 12 & 63]; o += i + 1 < s.size() ? a[v >> 6 & 63] : '='; o += i + 2 < s.size() ? a[v & 63] : '=';
    }
    return o;
}
uint32_t Rota(uint32_t x, int n) { return x << n | x >> (32 - n); }
std::vector<uint8_t> Relleno(const std::string& s, bool grande) {  // a bloques de 64, con su largo al final
    std::vector<uint8_t> m(s.begin(), s.end());
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    const uint64_t n = (uint64_t)s.size() * 8;
    for (int k = 0; k < 8; ++k) m.push_back((uint8_t)(n >> (grande ? 56 - k * 8 : k * 8)));
    return m;
}
std::string Sha1(const std::string& s) {
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    const auto m = Relleno(s, true);
    for (size_t b = 0; b < m.size(); b += 64) {
        uint32_t w[80], a = h[0], c1 = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 16; ++i) w[i] = (uint32_t)m[b + i * 4] << 24 | (uint32_t)m[b + i * 4 + 1] << 16 | (uint32_t)m[b + i * 4 + 2] << 8 | m[b + i * 4 + 3];
        for (int i = 16; i < 80; ++i) w[i] = Rota(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        for (int i = 0; i < 80; ++i) {
            const uint32_t f = i < 20 ? (c1 & c) | (~c1 & d) : i < 40 ? c1 ^ c ^ d : i < 60 ? (c1 & c) | (c1 & d) | (c & d) : c1 ^ c ^ d;
            const uint32_t k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6;
            const uint32_t t = Rota(a, 5) + f + e + k + w[i];
            e = d; d = c; c = Rota(c1, 30); c1 = a; a = t;
        }
        h[0] += a; h[1] += c1; h[2] += c; h[3] += d; h[4] += e;
    }
    std::string o;
    for (uint32_t v : h) for (int k = 3; k >= 0; --k) o += (char)(v >> (k * 8) & 255);
    return o;
}
std::string Campo(const std::string& cab, const char* k) {  // de «Digest realm="x", nonce="y", qop="auth"»
    const std::string b = std::string(k) + "=";
    for (size_t p = cab.find(b); p != std::string::npos; p = cab.find(b, p + 1)) {
        if (p && cab[p - 1] != ' ' && cab[p - 1] != ',') continue;
        size_t q = p + b.size();
        if (q < cab.size() && cab[q] == '"') { const size_t f = cab.find('"', q + 1); return f == std::string::npos ? "" : cab.substr(q + 1, f - q - 1); }
        const size_t f = cab.find_first_of(", ", q);
        return cab.substr(q, f == std::string::npos ? f : f - q);
    }
    return "";
}
}  // namespace

std::string Md5(const std::string& s) {
    static const int giro[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    static const uint32_t k[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    const auto m = Relleno(s, false);
    for (size_t b = 0; b < m.size(); b += 64) {
        uint32_t w[16], a = h[0], c1 = h[1], c = h[2], d = h[3];
        for (int i = 0; i < 16; ++i) w[i] = m[b + i * 4] | (uint32_t)m[b + i * 4 + 1] << 8 | (uint32_t)m[b + i * 4 + 2] << 16 | (uint32_t)m[b + i * 4 + 3] << 24;
        for (int i = 0; i < 64; ++i) {
            uint32_t f;
            int g;
            if (i < 16) { f = (c1 & c) | (~c1 & d); g = i; }
            else if (i < 32) { f = (d & c1) | (~d & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = c1 ^ c ^ d; g = (3 * i + 5) % 16; }
            else { f = c ^ (c1 | ~d); g = 7 * i % 16; }
            const uint32_t t = d;
            d = c; c = c1;
            c1 += Rota(a + f + k[i] + w[g], giro[i / 16][i % 4]);
            a = t;
        }
        h[0] += a; h[1] += c1; h[2] += c; h[3] += d;
    }
    uint8_t o[16];
    for (int i = 0; i < 16; ++i) o[i] = (uint8_t)(h[i / 4] >> (i % 4 * 8));
    return Hex(o, 16);
}
static std::string AceptaWs(const std::string& clave) { return B64(Sha1(clave + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11")); }

// ------------------------------------------------------------------ HTTP
void Http::Sitio(const std::string& s, int puerto) {
    const size_t p = s.rfind(':');
    maquina_ = s.substr(0, p);
    puerto_ = p != std::string::npos && atoi(s.c_str() + p + 1) > 0 ? atoi(s.c_str() + p + 1) : puerto;
    reto_.clear();
    galleta_.clear();
    Cierra();
}
bool Http::Una(const std::string& metodo, const std::string& ruta, const std::string& cuerpo, const std::string& tipo, const std::string& mas, int ms, Respuesta& r, std::string& err, const std::function<bool()>& sigue) {
    const auto fin = Reloj::now() + std::chrono::milliseconds(ms);
    std::string p = metodo + " " + ruta + " HTTP/1.1\r\nHost: " + maquina_ + (puerto_ == 80 ? "" : ":" + std::to_string(puerto_)) + "\r\nConnection: keep-alive\r\nAccept: */*\r\n" + (galleta_.empty() ? "" : "Cookie: " + galleta_ + "\r\n") + mas;
    if (!cuerpo.empty() || metodo == "POST") p += "Content-Type: " + tipo + "\r\nContent-Length: " + std::to_string(cuerpo.size()) + "\r\n";
    p += "\r\n" + cuerpo;
    for (int vez = 0;; ++vez) {
        const bool vieja = t_.Abierta();
        if (!vieja) { resto_.clear(); if (!t_.Conecta(maquina_, puerto_, std::min(ms, 3000), err)) return false; }
        std::string b;
        b.swap(resto_);
        r = Respuesta();
        bool corta = !t_.Envia(p.data(), p.size());
        size_t cab = std::string::npos, largo = 0, desde = 0;
        bool trozos = false, conLargo = false, cierra = false;
        char d[16384];
        while (!corta) {
            if (cab == std::string::npos && (cab = b.find("\r\n\r\n")) != std::string::npos) {
                const size_t e = b.find(' ');
                r.codigo = e == std::string::npos ? 0 : atoi(b.c_str() + e + 1);
                for (size_t l = b.find("\r\n"); l < cab;) {
                    const size_t q = b.find("\r\n", l + 2);
                    const std::string x = b.substr(l + 2, q - l - 2);
                    const size_t c = x.find(':');
                    if (c != std::string::npos) { size_t v = c + 1; while (v < x.size() && x[v] == ' ') ++v; const std::string k = Baja(x.substr(0, c)); r.cab[k] = x.substr(v); if (k == "set-cookie") galleta_ += (galleta_.empty() ? "" : "; ") + x.substr(v, x.find(';', v) - v); }
                    l = q;
                }
                desde = cab + 4;
                trozos = Baja(r.cab["transfer-encoding"]).find("chunked") != std::string::npos;
                conLargo = r.cab.count("content-length") != 0;
                largo = conLargo ? (size_t)strtoull(r.cab["content-length"].c_str(), nullptr, 10) : 0;
                cierra = Baja(r.cab["connection"]).find("close") != std::string::npos;
                if (r.codigo == 204 || r.codigo == 304) { conLargo = true; largo = 0; trozos = false; }
            }
            if (cab != std::string::npos) {
                if (trozos) {
                    std::string todo;
                    size_t i = desde;
                    bool entero = false;
                    for (;;) {
                        const size_t q = b.find("\r\n", i);
                        if (q == std::string::npos) break;
                        const size_t n = (size_t)strtoull(b.c_str() + i, nullptr, 16);
                        if (b.size() < q + 2 + n + 2) break;
                        if (!n) { entero = true; i = q + 4; break; }
                        todo.append(b, q + 2, n);
                        i = q + 2 + n + 2;
                    }
                    if (entero) { r.cuerpo.swap(todo); resto_ = b.substr(std::min(i, b.size())); break; }
                } else if (conLargo && b.size() >= desde + largo) { r.cuerpo = b.substr(desde, largo); resto_ = b.substr(desde + largo); break; }
            }
            if (sigue && !sigue()) { t_.Cierra(); err = "cancelado"; return false; }
            const int q = Quedan(fin);
            if (!q) { t_.Cierra(); err = "no contesta"; return false; }
            const int n = t_.Recibe(d, sizeof(d), std::min(q, 200));
            if (n > 0) b.append(d, n);
            else if (n < 0) {
                if (cab != std::string::npos && !trozos && !conLargo) { r.cuerpo = b.substr(desde); return true; }  // hasta que cierra
                corta = true;
            }
        }
        if (!corta) { if (cierra) t_.Cierra(); return true; }
        t_.Cierra();
        if (vieja && b.empty() && !vez) continue;  // había cerrado la conexión que se guardaba abierta
        err = "se ha cortado";
        return false;
    }
}
bool Http::Pide(const std::string& metodo, const std::string& ruta, const std::string& cuerpo, const std::string& tipo, int ms, Respuesta& r, std::string& err, const std::function<bool()>& sigue) {
    auto autoriza = [&]() -> std::string {
        if (reto_.empty() || usuario_.empty()) return "";
        const std::string rea = Campo(reto_, "realm"), non = Campo(reto_, "nonce"), qop = Campo(reto_, "qop"), opa = Campo(reto_, "opaque");
        const std::string a = Md5(usuario_ + ":" + rea + ":" + clave_), b = Md5(metodo + ":" + ruta);
        std::string s = "Authorization: Digest username=\"" + usuario_ + "\", realm=\"" + rea + "\", nonce=\"" + non + "\", uri=\"" + ruta + "\", ";
        if (!qop.empty()) {
            char nc[12];
            snprintf(nc, sizeof(nc), "%08x", ++cuenta_);
            const std::string z = Azar(8), cn = Hex((const uint8_t*)z.data(), 8);
            s += std::string("qop=auth, nc=") + nc + ", cnonce=\"" + cn + "\", response=\"" + Md5(a + ":" + non + ":" + nc + ":" + cn + ":auth:" + b) + "\"";
        } else s += "response=\"" + Md5(a + ":" + non + ":" + b) + "\"";
        return s + (opa.empty() ? "" : ", opaque=\"" + opa + "\"") + "\r\n";
    };
    if (!Una(metodo, ruta, cuerpo, tipo, autoriza(), ms, r, err, sigue)) return false;
    if (r.codigo != 401 || usuario_.empty()) return true;
    reto_ = r.cab["www-authenticate"];
    cuenta_ = 0;
    return reto_.empty() || Una(metodo, ruta, cuerpo, tipo, autoriza(), ms, r, err, sigue);
}

// ------------------------------------------------------------------ WebSocket
bool WebSocket::Conecta(const std::string& maquina, int puerto, const std::string& ruta, int ms, std::string& err) {
    b_.clear();
    medio_.clear();
    if (!t_.Conecta(maquina, puerto, std::min(ms, 3000), err)) return false;
    const std::string k = B64(Azar(16)), sitio = maquina + (puerto == 80 ? "" : ":" + std::to_string(puerto));
    const std::string p = "GET " + ruta + " HTTP/1.1\r\nHost: " + sitio + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: " + k + "\r\nSec-WebSocket-Version: 13\r\nOrigin: http://" + sitio + "\r\n\r\n";
    const auto fin = Reloj::now() + std::chrono::milliseconds(ms);
    char d[4096];
    if (!t_.Envia(p.data(), p.size())) { err = "se ha cortado"; return false; }
    size_t f;
    while ((f = b_.find("\r\n\r\n")) == std::string::npos) {
        const int n = Quedan(fin) ? t_.Recibe(d, sizeof(d), std::min(Quedan(fin), 200)) : -1;
        if (n < 0) { t_.Cierra(); err = b_.empty() ? "no contesta" : "contesta algo que no se entiende"; return false; }
        b_.append(d, n);
    }
    const std::string c = b_.substr(0, f);
    b_.erase(0, f + 4);
    if (c.compare(0, 12, "HTTP/1.1 101") || c.find(AceptaWs(k)) == std::string::npos) {
        t_.Cierra();
        err = c.find(" 503") != std::string::npos ? "ya hay otro programa conectado a ella" : c.find(" 401") != std::string::npos ? "la contraseña no vale" : "no acepta la conexión";
        return false;
    }
    return true;
}
bool WebSocket::Atiende(Tcp& oye, int ms, const std::string& cuerpo) {
    char d[4096];
    b_.clear();
    medio_.clear();
    servidor_ = true;
    if (!oye.Acepta(t_, ms)) return false;
    size_t f;
    while ((f = b_.find("\r\n\r\n")) == std::string::npos) { const int n = t_.Recibe(d, sizeof(d), 1000); if (n <= 0) { t_.Cierra(); return false; } b_.append(d, n); }
    const std::string k = "Sec-WebSocket-Key: ";
    const size_t p = b_.find(k);
    if (p == std::string::npos) {
        const std::string s = "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + std::to_string(cuerpo.size()) + "\r\n\r\n" + cuerpo;
        t_.Envia(s.data(), s.size());
        t_.Cierra();
        return false;
    }
    const std::string r = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + AceptaWs(b_.substr(p + k.size(), b_.find("\r\n", p) - p - k.size())) + "\r\n\r\n";
    b_.erase(0, f + 4);
    return t_.Envia(r.data(), r.size());
}
bool WebSocket::Trama(int op, const std::string& d) {
    std::string s(1, (char)(0x80 | op));
    const int tapa = servidor_ ? 0 : 0x80;  // quien llama la manda tapada; quien contesta, no
    if (d.size() < 126) s += (char)(tapa | d.size());
    else if (d.size() < 65536) { s += (char)(tapa | 126); s += (char)(d.size() >> 8); s += (char)(d.size() & 255); }
    else { s += (char)(tapa | 127); for (int k = 7; k >= 0; --k) s += (char)((uint64_t)d.size() >> (k * 8) & 255); }
    if (servidor_) { s += d; return t_.Envia(s.data(), s.size()); }
    const std::string m = Azar(4);
    s += m;
    const size_t p = s.size();
    s += d;
    for (size_t i = 0; i < d.size(); ++i) s[p + i] = (char)(s[p + i] ^ m[i % 4]);
    return t_.Envia(s.data(), s.size());
}
bool WebSocket::Manda(const std::string& d, bool texto) { return Trama(texto ? 1 : 2, d); }
int WebSocket::Recibe(std::string& d, int ms) {
    const auto fin = Reloj::now() + std::chrono::milliseconds(ms);
    char t[16384];
    for (;;) {
        while (b_.size() >= 2) {
            const unsigned char a = (unsigned char)b_[0], c = (unsigned char)b_[1];
            size_t n = c & 127, i = 2;
            if (n == 126) { if (b_.size() < 4) break; n = (unsigned char)b_[2] << 8 | (unsigned char)b_[3]; i = 4; }
            else if (n == 127) { if (b_.size() < 10) break; n = 0; for (int k = 2; k < 10; ++k) n = n << 8 | (unsigned char)b_[k]; i = 10; }
            if (n > 64u << 20) { t_.Cierra(); return -1; }
            const bool tapada = c & 128;
            if (b_.size() < i + (tapada ? 4 : 0) + n) break;
            std::string m = tapada ? b_.substr(i, 4) : "";
            i += m.size();
            std::string q = b_.substr(i, n);
            if (tapada) for (size_t k = 0; k < n; ++k) q[k] = (char)(q[k] ^ m[k % 4]);
            b_.erase(0, i + n);
            const int op = a & 15;
            if (op == 8) { Trama(8, q.substr(0, 2)); t_.Cierra(); return -1; }
            if (op == 9) { Trama(10, q); continue; }
            if (op == 10) continue;
            medio_ += q;
            if (a & 128) { d.swap(medio_); medio_.clear(); return 1; }
        }
        const int q = Quedan(fin), n = t_.Recibe(t, sizeof(t), q);
        if (n < 0) return -1;
        if (n == 0) { if (!Quedan(fin)) return 0; continue; }
        b_.append(t, n);
    }
}
void WebSocket::Cierra() {
    if (t_.Abierta()) Trama(8, std::string("\x03\xe8", 2));
    t_.Cierra();
}
