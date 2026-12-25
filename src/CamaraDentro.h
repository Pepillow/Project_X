// Lo que comparte CamaraRed con el hilo de cada cámara, para los archivos que hablan con ellas (CamaraRed.cpp y CamaraSony.cpp).
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>

#include "CamaraRed.h"

namespace {  // cada archivo, las suyas
using E = EstadoRed;
inline double Reloj() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline void Duerme(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline std::string Num(double v, int dec = 3) {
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
    std::string sitio, usuario, clave, huella, id;
    double pausa = 0;                        // si no sirve de nada volver a llamar enseguida, cuánto esperar
    EstadoRed e;
    double tRec = 0;
    std::map<int, double> pide;             // lo que falta por mandar: de cada mando, solo lo último
    double pedido[E::N] = {}, hasta[E::N] = {};  // se enseña lo pedido hasta que la cámara lo confirma, o se cansa de esperar
    int rec = -1;

    bool Fin() { std::lock_guard<std::mutex> l(m); return fin; }
    void Nota(const std::string& s) { std::lock_guard<std::mutex> l(m); const std::string h = e.huella; e = EstadoRed(); e.nota = s; e.huella = h; }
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
        if (n.m[E::Nd].hay) n.dato.d["nd"] = !n.m[E::Nd].texto.empty() ? n.m[E::Nd].texto : n.m[E::Nd].v > 0 ? Num(n.m[E::Nd].v, 2) : "Clear";
        for (auto& x : n.m) { std::sort(x.op.begin(), x.op.end()); if (x.hay && x.escribe && x.texto.empty() && !x.op.empty() && std::none_of(x.op.begin(), x.op.end(), [&](double v) { return std::fabs(v - x.v) < .01; })) { x.op.push_back(x.v); std::sort(x.op.begin(), x.op.end()); } }
        for (int i = 0; i < E::N; ++i) if (hasta[i] && std::fabs(n.m[i].v - pedido[i]) < (i == E::Nd ? .02 : .06)) hasta[i] = 0;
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
    std::string Una_Venice();                // y la FX9
    std::string Una_Sony();                  // CamaraSony.cpp
    void Corre() {
        int espera = 0;
        Nota("Conectando…");
        while (!Fin()) {
            const double t = Reloj();
            pausa = 0;
            const std::string s = marca == Arri ? Una_Arri() : marca == Red ? Una_Red() : marca == Sony ? Una_Sony() : Una_Venice();
            if (Fin()) return;
            Nota(s);
            // cada vez más despacio: una VENICE a la que se llama sin parar se puede quedar colgada
            espera = Reloj() - t > 60 ? 0 : std::min(espera + 1, 4);
            const double hasta_ = Reloj() + std::max(pausa, (marca == Venice || marca == Fx9 ? 6. : 2.) + espera * 2);
            while (Reloj() < hasta_ && !Fin()) Duerme(50);
        }
    }
};
