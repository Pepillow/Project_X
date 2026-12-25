#include "Js.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

double Js::Valor(double no) const {
    if (que == Num || que == Si) return n;
    if (que != Txt) return no;
    char* f = nullptr;
    const double v = std::strtod(t.c_str(), &f);
    return f == t.c_str() ? no : v;
}

static bool Lee(const std::string& s, size_t& i, Js& r, int nivel) {
    auto blanco = [&] { while (i < s.size() && (unsigned char)s[i] <= ' ') ++i; };
    auto cadena = [&](std::string& o) {
        if (i >= s.size() || s[i] != '"') return false;
        for (++i; i < s.size() && s[i] != '"'; ++i) {
            if (s[i] != '\\') { o += s[i]; continue; }
            if (++i >= s.size()) return false;
            if (s[i] == 'u') {
                if (i + 4 >= s.size()) return false;
                const unsigned u = (unsigned)std::strtoul(s.substr(i + 1, 4).c_str(), nullptr, 16);
                i += 4;
                if (u < 0x80) o += (char)u;
                else if (u < 0x800) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); }
                else { o += (char)(0xE0 | u >> 12); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); }
            } else o += s[i] == 'n' ? '\n' : s[i] == 't' ? '\t' : s[i] == 'r' ? '\r' : s[i] == 'b' || s[i] == 'f' ? ' ' : s[i];
        }
        return i < s.size() && s[i++] == '"';
    };
    if (nivel > 32) return false;
    blanco();
    if (i >= s.size()) return false;
    if (s[i] == '"') { r.que = Js::Txt; return cadena(r.t); }
    if (s[i] == '{' || s[i] == '[') {
        const bool ob = s[i] == '{';
        const char fin = ob ? '}' : ']';
        r.que = ob ? Js::Objeto : Js::Lista;
        ++i;
        blanco();
        if (i < s.size() && s[i] == fin) { ++i; return true; }
        for (;;) {
            r.h.emplace_back();
            auto& x = r.h.back();
            blanco();
            if (ob) { if (!cadena(x.first)) return false; blanco(); if (i >= s.size() || s[i++] != ':') return false; }
            if (!Lee(s, i, x.second, nivel + 1)) return false;
            blanco();
            if (i >= s.size()) return false;
            if (s[i] == fin) { ++i; return true; }
            if (s[i++] != ',') return false;
        }
    }
    for (const char* p : {"true", "false", "null"}) if (!s.compare(i, strlen(p), p)) { i += strlen(p); r.n = p[0] == 't'; r.que = p[0] == 'n' ? Js::Nada : Js::Si; return true; }
    char* f = nullptr;
    r.n = std::strtod(s.c_str() + i, &f);
    if (f == s.c_str() + i) return false;
    r.que = Js::Num;
    i = f - s.c_str();
    return true;
}
bool LeeJs(const std::string& s, Js& r) {
    size_t i = 0;
    r = Js();
    return Lee(s, i, r, 0);
}
std::string TextoJs(const Js& j) {
    auto cadena = [](const std::string& t) {
        std::string o = "\"";
        for (char c : t) {
            if (c == '"' || c == '\\') { o += '\\'; o += c; }
            else if ((unsigned char)c < 32) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
            else o += c;
        }
        return o + "\"";
    };
    switch (j.que) {
        case Js::Nada: return "null";
        case Js::Si: return j.n ? "true" : "false";
        case Js::Txt: return cadena(j.t);
        case Js::Num: {
            char b[40];
            if (j.n == std::floor(j.n) && std::fabs(j.n) < 1e15) snprintf(b, sizeof(b), "%.0f", j.n);
            else snprintf(b, sizeof(b), "%.10g", j.n);
            return b;
        }
        default: break;
    }
    const bool ob = j.que == Js::Objeto;
    std::string o(1, ob ? '{' : '[');
    for (size_t i = 0; i < j.h.size(); ++i) o += (i ? "," : "") + (ob ? cadena(j.h[i].first) + ":" : std::string()) + TextoJs(j.h[i].second);
    return o + (ob ? '}' : ']');
}

// ------------------------------------------------------------------ MessagePack
static bool Paquete(const std::string& s, size_t& i, Js& r, int nivel) {
    auto falta = [&](size_t n) { return s.size() - i < n; };
    auto entero = [&](int n) { uint64_t v = 0; for (int k = 0; k < n; ++k) v = v << 8 | (unsigned char)s[i++]; return v; };
    if (nivel > 32 || falta(1)) return false;
    const unsigned c = (unsigned char)s[i++];
    size_t largo = 0;
    int que = 0;  // 1 texto, 2 lista, 3 objeto
    r = Js();
    if (c < 0x80) { r = Js((double)c); return true; }
    if (c >= 0xe0) { r = Js((double)(int8_t)c); return true; }
    if (c < 0x90) { que = 3; largo = c & 15; }
    else if (c < 0xa0) { que = 2; largo = c & 15; }
    else if (c < 0xc0) { que = 1; largo = c & 31; }
    else switch (c) {
        case 0xc0: return true;
        case 0xc2: case 0xc3: r = Js::Bool(c == 0xc3); return true;
        case 0xca: { if (falta(4)) return false; const uint32_t v = (uint32_t)entero(4); float f; memcpy(&f, &v, 4); r = Js((double)f); return true; }
        case 0xcb: { if (falta(8)) return false; const uint64_t v = entero(8); double f; memcpy(&f, &v, 8); r = Js(f); return true; }
        case 0xcc: case 0xcd: case 0xce: case 0xcf: { const int n = 1 << (c - 0xcc); if (falta(n)) return false; r = Js((double)entero(n)); return true; }
        case 0xd0: if (falta(1)) return false; r = Js((double)(int8_t)entero(1)); return true;
        case 0xd1: if (falta(2)) return false; r = Js((double)(int16_t)entero(2)); return true;
        case 0xd2: if (falta(4)) return false; r = Js((double)(int32_t)entero(4)); return true;
        case 0xd3: if (falta(8)) return false; r = Js((double)(int64_t)entero(8)); return true;
        case 0xc4: case 0xd9: if (falta(1)) return false; que = 1; largo = entero(1); break;
        case 0xc5: case 0xda: if (falta(2)) return false; que = 1; largo = entero(2); break;
        case 0xc6: case 0xdb: if (falta(4)) return false; que = 1; largo = entero(4); break;
        case 0xdc: if (falta(2)) return false; que = 2; largo = entero(2); break;
        case 0xdd: if (falta(4)) return false; que = 2; largo = entero(4); break;
        case 0xde: if (falta(2)) return false; que = 3; largo = entero(2); break;
        case 0xdf: if (falta(4)) return false; que = 3; largo = entero(4); break;
        case 0xc7: case 0xc8: case 0xc9: { const int n = 1 << (c - 0xc7); if (falta(n)) return false; largo = entero(n) + 1; if (falta(largo)) return false; i += largo; return true; }  // extensiones: se saltan
        case 0xd4: case 0xd5: case 0xd6: case 0xd7: case 0xd8: largo = ((size_t)1 << (c - 0xd4)) + 1; if (falta(largo)) return false; i += largo; return true;
        default: return true;
    }
    if (que == 1) {
        if (falta(largo)) return false;
        r = Js(s.substr(i, largo));
        i += largo;
        const size_t z = r.t.find('\0');  // la cámara los rellena con ceros
        if (z != std::string::npos) r.t.resize(z);
        return true;
    }
    r.que = que == 3 ? Js::Objeto : Js::Lista;
    for (size_t k = 0; k < largo; ++k) {
        std::pair<std::string, Js> x;
        if (que == 3) { Js n; if (!Paquete(s, i, n, nivel + 1)) return false; x.first = n.que == Js::Txt ? n.t : TextoJs(n); }
        if (!Paquete(s, i, x.second, nivel + 1)) return false;
        r.h.push_back(std::move(x));
    }
    return true;
}
bool LeePack(const std::string& s, size_t& i, Js& r) {
    size_t k = i;
    if (!Paquete(s, k, r, 0)) return false;
    i = k;
    return true;
}
void PonPack(std::string& s, const Js& j) {
    auto pon = [&](uint64_t v, int n) { for (int k = n - 1; k >= 0; --k) s += (char)(v >> (k * 8) & 255); };
    auto texto = [&](const std::string& t) {
        if (t.size() < 32) s += (char)(0xa0 | t.size());
        else if (t.size() < 256) { s += (char)0xd9; pon(t.size(), 1); }
        else { s += (char)0xda; pon(t.size(), 2); }
        s += t;
    };
    switch (j.que) {
        case Js::Nada: s += (char)0xc0; return;
        case Js::Si: s += (char)(j.n ? 0xc3 : 0xc2); return;
        case Js::Txt: texto(j.t); return;
        case Js::Num:
            if (j.n == std::floor(j.n) && std::fabs(j.n) < 4294967295.) {
                const int64_t v = (int64_t)j.n;
                if (v >= 0 && v < 128) s += (char)v;
                else if (v < 0 && v >= -32) s += (char)(int8_t)v;
                else if (v >= 0 && v < 65536) { s += (char)0xcd; pon((uint64_t)v, 2); }
                else if (v >= 0) { s += (char)0xce; pon((uint64_t)v, 4); }
                else { s += (char)0xd2; pon((uint64_t)(uint32_t)(int32_t)v, 4); }
            } else { uint64_t v; memcpy(&v, &j.n, 8); s += (char)0xcb; pon(v, 8); }
            return;
        default: break;
    }
    const bool ob = j.que == Js::Objeto;
    if (j.h.size() < 16) s += (char)((ob ? 0x80 : 0x90) | j.h.size());
    else { s += (char)(ob ? 0xde : 0xdc); pon(j.h.size(), 2); }
    for (const auto& x : j.h) { if (ob) texto(x.first); PonPack(s, x.second); }
}
