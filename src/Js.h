// Datos en árbol: JSON (FDL, cámaras ARRI y RED, Kumo) y MessagePack (VENICE). Lo justo para leerlos y contestar.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct Js {
    enum Que { Nada, Num, Txt, Si, Lista, Objeto } que = Nada;
    double n = 0;                               // Num; Si: 1 o 0
    std::string t;
    std::vector<std::pair<std::string, Js>> h;  // en una lista, sin nombre
    Js() = default;
    Js(double v) : que(Num), n(v) {}
    Js(int v) : que(Num), n(v) {}
    Js(const char* v) : que(Txt), t(v) {}
    Js(const std::string& v) : que(Txt), t(v) {}
    static Js Bool(bool v) { Js j; j.que = Si; j.n = v; return j; }
    static Js Lis(std::vector<Js> v) { Js j; j.que = Lista; for (auto& x : v) j.h.push_back({"", std::move(x)}); return j; }
    static Js Obj(std::vector<std::pair<std::string, Js>> v) { Js j; j.que = Objeto; j.h = std::move(v); return j; }
    const Js* Hijo(const std::string& k) const { for (const auto& x : h) if (x.first == k) return &x.second; return nullptr; }
    const Js* En(size_t i) const { return i < h.size() ? &h[i].second : nullptr; }
    void Pon(const std::string& k, const Js& v) { que = Objeto; for (auto& x : h) if (x.first == k) { x.second = v; return; } h.push_back({k, v}); }
    double Numero(const char* k, double no = 0) const { const Js* x = Hijo(k); return x && x->que == Num ? x->n : no; }
    std::string Texto(const char* k) const { const Js* x = Hijo(k); return x && x->que == Txt ? x->t : ""; }
    double Valor(double no = 0) const;          // un número, o un texto que empieza por uno
};
bool LeeJs(const std::string& s, Js& r);        // JSON
std::string TextoJs(const Js& j);
bool LeePack(const std::string& s, size_t& i, Js& r);  // MessagePack, uno detrás de otro; false y sin mover 'i' si aún no ha llegado entero
void PonPack(std::string& s, const Js& j);
