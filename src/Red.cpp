#include "Red.h"

#include <algorithm>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Zocalo_ = SOCKET;
static int Fallo() { return WSAGetLastError(); }
static bool Aun(int e) { return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS; }
static void CierraZ(Zocalo_ s) { closesocket(s); }
static void SinBloquear(Zocalo_ s) { u_long si = 1; ioctlsocket(s, FIONBIO, &si); }
static void Prepara() { static const bool ya = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }(); (void)ya; }
#else
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using Zocalo_ = int;
static int Fallo() { return errno; }
static bool Aun(int e) { return e == EWOULDBLOCK || e == EAGAIN || e == EINPROGRESS; }
static void CierraZ(Zocalo_ s) { close(s); }
static void SinBloquear(Zocalo_ s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
static void Prepara() { static const bool ya = [] { std::signal(SIGPIPE, SIG_IGN); return true; }(); (void)ya; }  // si el otro cierra, que lo diga send
#endif

// Espera a poder leer o escribir. 1: listo; 0: se ha pasado el tiempo; −1: error
static int Listo(Zocalo_ s, bool escribir, int ms) {
    fd_set f, e;
    FD_ZERO(&f);
    FD_ZERO(&e);
    FD_SET(s, &f);
    FD_SET(s, &e);
    timeval t;
    t.tv_sec = ms / 1000;
    t.tv_usec = (ms % 1000) * 1000;
    const int r = select((int)s + 1, escribir ? nullptr : &f, escribir ? &f : nullptr, &e, &t);
    if (r < 0) return -1;
    if (r == 0) return 0;
    return FD_ISSET(s, &f) ? 1 : -1;
}

bool Tcp::Conecta(const std::string& ip, int puerto, int ms, std::string& err) {
    Cierra();
    Prepara();
    sockaddr_in a;
    std::memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)puerto);
    if (inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1) {  // un nombre, como «alexa35-12345.local»
        addrinfo pista, *r = nullptr;
        std::memset(&pista, 0, sizeof(pista));
        pista.ai_family = AF_INET;
        pista.ai_socktype = SOCK_STREAM;
        if (ip.empty() || getaddrinfo(ip.c_str(), nullptr, &pista, &r) != 0 || !r) { err = "no se encuentra «" + ip + "» en la red"; return false; }
        a.sin_addr = ((sockaddr_in*)r->ai_addr)->sin_addr;
        freeaddrinfo(r);
    }
    const Zocalo_ s = socket(AF_INET, SOCK_STREAM, 0);
    if ((intptr_t)s == -1) { err = "no se puede abrir la conexión"; return false; }
    SinBloquear(s);
    int si = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&si, sizeof(si));  // cada orden sale al momento
    if (connect(s, (sockaddr*)&a, sizeof(a)) != 0) {
        bool bien = Aun(Fallo()) && Listo(s, true, ms) == 1;
        if (bien) {
            int e = 0;
            socklen_t n = sizeof(e);
            bien = getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&e, &n) == 0 && e == 0;
        }
        if (!bien) { CierraZ(s); err = "no responde"; return false; }
    }
    s_ = (intptr_t)s;
    return true;
}
bool Tcp::Envia(const void* d, size_t n, int ms) {
    const char* p = (const char*)d;
    while (n) {
        if (s_ == -1) return false;
        const int q = (int)send((Zocalo_)s_, p, (int)(n > 65536 ? 65536 : n), 0);
        if (q > 0) { p += q; n -= (size_t)q; continue; }
        if (!Aun(Fallo()) || Listo((Zocalo_)s_, true, ms) != 1) { Cierra(); return false; }
    }
    return true;
}
int Tcp::Recibe(void* d, size_t n, int ms) {
    if (s_ == -1) return -1;
    const int l = Listo((Zocalo_)s_, false, ms);
    if (l == 0) return 0;
    if (l < 0) { Cierra(); return -1; }
    const int q = (int)recv((Zocalo_)s_, (char*)d, (int)n, 0);
    if (q > 0) return q;
    if (q < 0 && Aun(Fallo())) return 0;
    Cierra();
    return -1;
}
void Tcp::Espera(bool escribir, int ms) { if (s_ != -1) Listo((Zocalo_)s_, escribir, ms); }
void Tcp::Espera(const Tcp& a, const Tcp& b, int ms) {
    fd_set f;
    FD_ZERO(&f);
    int mayor = -1;
    for (const Tcp* t : {&a, &b}) if (t->s_ != -1) { FD_SET((Zocalo_)t->s_, &f); mayor = std::max(mayor, (int)t->s_); }
    if (mayor < 0) return;
    timeval t;
    t.tv_sec = ms / 1000;
    t.tv_usec = (ms % 1000) * 1000;
    select(mayor + 1, &f, nullptr, nullptr, &t);
}
void Tcp::Cierra() {
    if (s_ != -1) CierraZ((Zocalo_)s_);
    s_ = -1;
}
bool Tcp::Escucha(int& puerto) {
    Cierra();
    Prepara();
    const Zocalo_ s = socket(AF_INET, SOCK_STREAM, 0);
    if ((intptr_t)s == -1) return false;
#ifndef _WIN32
    int si = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &si, sizeof(si));  // para volver a abrir el mismo puerto al momento
#endif
    sockaddr_in a;
    std::memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)puerto);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // solo este ordenador
    socklen_t n = sizeof(a);
    if (bind(s, (sockaddr*)&a, sizeof(a)) != 0 || listen(s, 1) != 0 || getsockname(s, (sockaddr*)&a, &n) != 0) { CierraZ(s); return false; }
    puerto = ntohs(a.sin_port);
    SinBloquear(s);
    s_ = (intptr_t)s;
    return true;
}
bool Tcp::Acepta(Tcp& c, int ms) {
    if (s_ == -1 || Listo((Zocalo_)s_, false, ms) != 1) return false;
    const Zocalo_ q = accept((Zocalo_)s_, nullptr, nullptr);
    if ((intptr_t)q == -1) return false;
    SinBloquear(q);
    c.Cierra();
    c.s_ = (intptr_t)q;
    return true;
}
