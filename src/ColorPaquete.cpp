#include <cmath>
#include <cstdint>
#include <cstring>

#include "ColorGpu.h"
#include "Platform.h"

bool Cdl::Neutro() const {
    for (int i = 0; i < 3; ++i)
        if (std::fabs(s[i] - 1) > 1e-9 || std::fabs(o[i]) > 1e-9 || std::fabs(p[i] - 1) > 1e-9) return false;
    return std::fabs(sat - 1) < 1e-9;
}

bool ColorPaquete::Carga(const std::string& ruta, std::string& err) {
    FILE* f = plat::OpenFile(ruta, "rb");
    if (!f) { err = "falta color.pak junto al programa"; return false; }
    std::string d;
    char buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;) d.append(buf, n);
    fclose(f);
    size_t p = 8;
    auto u32 = [&](size_t o) { uint32_t v; memcpy(&v, d.data() + o, 4); return v; };
    if (d.size() < 8 || d.compare(0, 4, "PXC1") != 0) { err = "color.pak no es válido"; return false; }
    for (uint32_t i = 0, n = u32(4); i < n; ++i) {
        if (p + 8 > d.size()) { err = "color.pak está incompleto"; return false; }
        const size_t a = u32(p), c = u32(p + 4);
        if (p + 8 + a + c > d.size()) { err = "color.pak está incompleto"; return false; }
        b_[d.substr(p + 8, a)] = d.substr(p + 8 + a, c);
        p += 8 + a + c;
    }
    return true;
}

const std::string& ColorPaquete::Texto(const std::string& n) const {
    static const std::string nada;
    auto i = b_.find(n);
    return i == b_.end() ? nada : i->second;
}

std::vector<float> ColorPaquete::Floats(const std::string& n) const {
    const std::string& t = Texto(n);
    std::vector<float> v(t.size() / 4);
    if (!v.empty()) memcpy(v.data(), t.data(), v.size() * 4);
    return v;
}

std::vector<std::string> ColorPaquete::Lineas(const std::string& n) const {
    std::vector<std::string> r;
    const std::string& t = Texto(n);
    for (size_t a = 0; a < t.size();) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        r.push_back(t.substr(a, b - a));
        a = b + 1;
    }
    return r;
}

std::vector<ColorPaquete::Tabla> ColorPaquete::Tablas(const std::string& id) const {
    std::vector<Tabla> r;
    const std::string& t = Texto(id + "/tablas");
    if (t.size() < 4) return r;
    size_t p = 0;
    auto u32 = [&] { uint32_t v = 0; if (p + 4 <= t.size()) memcpy(&v, t.data() + p, 4); p += 4; return v; };
    auto str = [&] { const size_t n = u32(); std::string s = p + n <= t.size() ? t.substr(p, n) : std::string(); p += n; return s; };
    for (uint32_t i = 0, n = u32(); i < n; ++i) {
        Tabla x;
        x.nombre = str();
        x.muestreo = str();
        x.w = (int)u32();
        x.h = (int)u32();
        x.canales = (int)u32();
        x.lineal = u32() != 0;
        x.v.resize((size_t)x.w * x.h * x.canales);
        if (p + x.v.size() * 4 > t.size()) return {};
        memcpy(x.v.data(), t.data() + p, x.v.size() * 4);
        p += x.v.size() * 4;
        r.push_back(std::move(x));
    }
    return r;
}
