#include "Tangent.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Carpeta.h"
#include "Platform.h"
#include "Red.h"
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
enum { kHola = 0x01, kMueve = 0x02, kRestablece = 0x03, kPideValor = 0x04, kMenu = 0x05, kMenuCero = 0x06, kMenuPide = 0x07, kPulsa = 0x08, kCambiaModo = 0x09, kTransporte = 0x0A, kSuelta = 0x0B,
       kSomos = 0x81, kValor = 0x82, kModoEs = 0x85, kTexto = 0x86 };
void P32(std::string& s, uint32_t v) { for (int i = 24; i >= 0; i -= 8) s += (char)(v >> i & 255); }
void PF(std::string& s, float f) { uint32_t v; std::memcpy(&v, &f, 4); P32(s, v); }
void PT(std::string& s, const std::string& t) { P32(s, (uint32_t)t.size()); s += t; }
uint32_t G32(const std::string& s, size_t p) { return (uint32_t)(uint8_t)s[p] << 24 | (uint32_t)(uint8_t)s[p + 1] << 16 | (uint32_t)(uint8_t)s[p + 2] << 8 | (uint32_t)(uint8_t)s[p + 3]; }
float GF(const std::string& s, size_t p) { const uint32_t v = G32(s, p); float f; std::memcpy(&f, &v, 4); return f; }
const char* Panel(uint32_t t) {
    switch (t) {
        case 0x03: case 0x04: case 0x05: case 0x09: return "CP200";
        case 0x0A: return "Wave";
        case 0x0C: return "Element Tk";
        case 0x0D: return "Element Mf";
        case 0x0E: return "Element Kb";
        case 0x0F: return "Element Bt";
        case 0x11: return "Ripple";
    }
    return "otra mesa";
}
// Las pantallas de las mesas no tienen acentos
std::string Llano(const std::string& t, size_t max = 31) {
    static const std::pair<const char*, const char*> k[] = {{"á", "a"}, {"é", "e"}, {"í", "i"}, {"ó", "o"}, {"ú", "u"}, {"ñ", "n"}, {"Á", "A"}, {"É", "E"}, {"Í", "I"}, {"Ó", "O"}, {"Ú", "U"}, {"·", "-"}, {"−", "-"}};
    std::string r = t;
    for (const auto& x : k) for (size_t p; (p = r.find(x.first)) != std::string::npos;) r.replace(p, std::strlen(x.first), x.second);
    r.erase(std::remove_if(r.begin(), r.end(), [](char c) { return (unsigned char)c < 32 || (unsigned char)c > 126; }), r.end());
    return r.substr(0, max);
}
std::string X(const std::string& t) {
    std::string r;
    for (char c : t) r += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
    return r;
}
std::string Id(unsigned v) { char b[16]; snprintf(b, sizeof(b), "0x%08x", v); return b; }
std::string Num(double v) { char b[32]; snprintf(b, sizeof(b), "%.6f", v); for (char& c : b) if (c == ',') c = '.'; return b; }
const char* kCabeza = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
bool Escribe(const std::string& ruta, const std::string& t) {
    FILE* f = plat::OpenFile(ruta, "wb");
    if (!f) return false;
    const bool bien = fwrite(t.data(), 1, t.size(), f) == t.size();
    return fclose(f) == 0 && bien;
}
// El Hub no dice en qué codificación espera las rutas: si llevan acentos, en Windows va la corta, que no los tiene
std::string RutaLlana(const std::string& r) {
#ifdef _WIN32
    if (std::any_of(r.begin(), r.end(), [](char c) { return (unsigned char)c > 126; })) {
        wchar_t w[1024], c[1024];
        if (MultiByteToWideChar(CP_UTF8, 0, r.c_str(), -1, w, 1024) && GetShortPathNameW(w, c, 1024)) {
            char s[2048];
            if (WideCharToMultiByte(CP_UTF8, 0, c, -1, s, sizeof(s), nullptr, nullptr)) return s;
        }
    }
#endif
    return r;
}
}  // namespace

std::string Tangent::XmlMandos(const std::vector<std::pair<std::string, std::vector<Mando>>>& mandos, const std::vector<std::pair<std::string, std::vector<Boton>>>& botones) {
    std::string s = kCabeza;
    s += "<TangentWave fileType=\"ControlSystem\" fileVersion=\"3.0\">\n  <Capabilities>\n    <Jog enabled=\"false\"/>\n    <Shuttle enabled=\"false\"/>\n    <StatusDisplay lineCount=\"3\"/>\n  </Capabilities>\n"
         "  <DefaultGlobalSettings>\n    <KnobSensitivity std=\"3\" alt=\"5\"/>\n    <JogDialSensitivity std=\"1\" alt=\"5\"/>\n    <TrackerballSensitivity std=\"1\" alt=\"5\"/>\n    <TrackerballDialSensitivity std=\"1\" alt=\"5\"/>\n"
         "    <IndependentPanelBanks enabled=\"false\"/>\n  </DefaultGlobalSettings>\n";
    s += "  <Modes>\n    <Mode id=\"" + Id(kModo) + "\">\n      <Name>Color</Name>\n    </Mode>\n  </Modes>\n  <Controls>\n";
    auto nombre = [&](const std::string& n, const std::string& c) { s += "        <Name>" + X(Llano(n)) + "</Name>\n        <Name9>" + X(Llano(c, 9)) + "</Name9>\n"; };
    for (const auto& g : mandos) {
        s += "    <Group name=\"" + X(Llano(g.first)) + "\">\n";
        for (const auto& m : g.second) {
            s += "      <Parameter id=\"" + Id(m.id) + "\">\n";
            nombre(m.nombre, m.corto);
            s += "        <MinValue>" + Num(m.min) + "</MinValue>\n        <MaxValue>" + Num(m.max) + "</MaxValue>\n        <StepSize>" + Num(m.paso) + "</StepSize>\n      </Parameter>\n";
        }
        s += "    </Group>\n";
    }
    for (const auto& g : botones) {
        s += "    <Group name=\"" + X(Llano(g.first)) + "\">\n";
        for (const auto& b : g.second) { s += "      <Action id=\"" + Id(b.id) + "\">\n"; nombre(b.nombre, b.corto); s += "      </Action>\n"; }
        s += "    </Group>\n";
    }
    return s + "  </Controls>\n</TangentWave>\n";
}
// Ripple y Element Tk: tres bolas (mandos 0-1, 3-4 y 6-7), tres aros (2, 5 y 8) y dos botones (0 y 7). Los de poner a cero los lleva el Hub
std::string Tangent::XmlMapa(const char* panel, bool pantalla, unsigned encoder, unsigned boton) {
    std::string s = kCabeza;
    s += std::string("<TangentWave fileType=\"PanelMap\" fileVersion=\"3.0\">\n  <Panels>\n    <Panel type=\"") + panel + "\">\n      <Mode id=\"" + Id(kModo) + "\">\n";
    auto mapa = [&](const char* modo, unsigned id, int sens, bool vuelta) {
        s += std::string("              <Mapping mode=\"") + modo + "\">\n                <Key>" + Id(id) + "</Key>\n";
        if (sens && pantalla) s += "                <Display>Number</Display>\n";
        if (sens) s += "                <Sensitivity>" + std::to_string(sens) + "</Sensitivity>\n";
        if (vuelta) s += "                <Argument>0x00000001</Argument>\n";  // el aro cuenta al revés
        s += "              </Mapping>\n";
    };
    s += "        <ControlBank id=\"Standard\">\n          <Bank>\n";
    const std::pair<int, unsigned> bot[] = {{0, boton}, {7, boton + 1}};
    for (const auto& x : bot) {
        s += "            <Control type=\"Button\" number=\"" + std::to_string(x.first) + "\">\n";
        mapa("Std", x.second, 0, false);
        mapa("Alt", x.second, 0, false);
        s += "            </Control>\n";
    }
    s += "          </Bank>\n        </ControlBank>\n        <ControlBank id=\"Trackerball\">\n          <Bank>\n";
    // cada bola y cada aro se cuenta con su número: qué mueve lo decide Project X, y cambia al momento con los botones A y B
    for (int i = 0; i < 9; ++i) {
        const int parte = i % 3;
        s += "            <Control type=\"Encoder\" number=\"" + std::to_string(i) + "\">\n";
        mapa("Std", encoder + (unsigned)i, parte == 2 ? 3 : 2, parte == 2);
        mapa("Alt", encoder + (unsigned)i, parte == 2 ? 3 : 2, parte == 2);
        s += "            </Control>\n";
    }
    return s + "          </Bank>\n        </ControlBank>\n      </Mode>\n    </Panel>\n  </Panels>\n</TangentWave>\n";
}

Tangent::Tangent(const std::string& carpeta, int puerto) : carpeta_(carpeta), puerto_(puerto) {
    plat::MakeDir(carpeta_);
    plat::MakeDir(carpeta_ + "/usuario");  // aquí guarda Tangent Mapper lo que se cambie en él
    hilo_ = std::thread([this] { Hilo(); });
}
Tangent::~Tangent() {
    { std::lock_guard<std::mutex> l(mu_); fin_ = true; }
    cv_.notify_all();
    hilo_.join();
}
void Tangent::Define(const std::vector<std::pair<std::string, std::vector<Mando>>>& mandos, const std::vector<std::pair<std::string, std::vector<Boton>>>& botones, unsigned a, unsigned b) {  // a, el primer encoder; b, el primer botón
    const bool bien = Escribe(carpeta_ + "/controls.xml", XmlMandos(mandos, botones)) && Escribe(carpeta_ + "/ripple-map.xml", XmlMapa("Ripple", false, a, b)) && Escribe(carpeta_ + "/element-tk-map.xml", XmlMapa("Element-Tk", true, a, b));
    { std::lock_guard<std::mutex> l(mu_); otraVez_ = bien; }
    cv_.notify_all();
}
std::vector<Tangent::Suceso> Tangent::Toma() { std::lock_guard<std::mutex> l(mu_); std::vector<Suceso> v; v.swap(cola_); return v; }
void Tangent::Valores(const std::map<unsigned, Valor>& v) { std::lock_guard<std::mutex> l(mu_); valores_ = v; }
void Tangent::Textos(const std::vector<std::string>& t) { std::lock_guard<std::mutex> l(mu_); textos_ = t; }
bool Tangent::MapaPropio() const {
    for (const auto& c : carpeta::Lista(carpeta_ + "/usuario")) if (!c.carpeta && c.nombre.size() > 4 && c.nombre.compare(c.nombre.size() - 4, 4, ".xml") == 0) return true;
    return false;
}
void Tangent::QuitaMapaPropio() {
    const std::string de = carpeta_ + "/usuario/", a = carpeta_ + "/apartados";
    plat::MakeDir(a);
    for (const auto& c : carpeta::Lista(de)) if (!c.carpeta) carpeta::Mueve(de + c.nombre, carpeta::Libre(a, c.nombre.substr(0, c.nombre.find_last_of('.')), c.nombre.find_last_of('.') == std::string::npos ? "" : c.nombre.substr(c.nombre.find_last_of('.'))));
    { std::lock_guard<std::mutex> l(mu_); otraVez_ = true; }
    cv_.notify_all();
}
std::string Tangent::Paneles() const { std::lock_guard<std::mutex> l(mu_); return paneles_; }

bool Tangent::Manda(const std::string& m) {
    std::string s;
    PT(s, m);  // delante, lo que mide
    return red_->Envia(s.data(), s.size());
}
void Tangent::Lee(const std::string& m) {  // un mensaje puede llevar varias órdenes seguidas
    size_t p = 0;
    auto hay = [&](size_t n) { return p + n <= m.size(); };
    while (hay(4)) {
        const uint32_t c = G32(m, p);
        p += 4;
        if (c == kHola) {
            if (!hay(8)) return;
            const uint32_t n = G32(m, p + 4);
            p += 8;
            std::string t;
            for (uint32_t i = 0; i < n && hay(8); ++i, p += 8) t += (t.empty() ? "" : ", ") + std::string(Panel(G32(m, p)));
            { std::lock_guard<std::mutex> l(mu_); paneles_ = t; }
            std::string s, u, e;
            P32(s, kSomos);
            PT(s, "Project X");
            PT(s, RutaLlana(carpeta_));
            PT(s, RutaLlana(carpeta_ + "/usuario"));
            Manda(s);
            P32(e, kModoEs);
            P32(e, kModo);
            Manda(e);
            conectada_ = true;
        } else if (c == kMueve) {
            if (!hay(8)) return;
            const float f = GF(m, p + 4);
            const unsigned id = G32(m, p);
            p += 8;
            if (f == f && f > -1e6f && f < 1e6f) { std::lock_guard<std::mutex> l(mu_); cola_.push_back({Suceso::Mueve, id, f}); }
        } else if (c == kRestablece || c == kPulsa || c == kSuelta || c == kPideValor) {
            if (!hay(4)) return;
            const unsigned id = G32(m, p);
            p += 4;
            std::lock_guard<std::mutex> l(mu_);
            if (c == kPideValor) mandados_.erase(id);  // en la vuelta siguiente se le manda
            else cola_.push_back({c == kRestablece ? Suceso::Restablece : c == kPulsa ? Suceso::Pulsa : Suceso::Suelta, id, 0});
        } else if (c == kMenu || c == kTransporte) p += 8;
        else if (c == kMenuCero || c == kMenuPide || c == kCambiaModo) p += 4;
        else return;  // una orden que no se conoce: no se sabe cuánto mide
    }
}
void Tangent::Hilo() {
    Tcp red;
    red_ = &red;
    std::string llega;
    char b[4096];
    bool listo = false;  // ya hay XML
    for (;;) {
        {
            std::unique_lock<std::mutex> l(mu_);
            if (fin_) break;
            if (otraVez_) { otraVez_ = false; listo = true; if (red.Abierta()) { l.unlock(); red.Cierra(); conectada_ = false; continue; } }  // al presentarse otra vez, el Hub vuelve a leerlos
            if (!listo) { cv_.wait_for(l, std::chrono::seconds(1)); continue; }
        }
        if (!red.Abierta()) {
            conectada_ = false;
            { std::lock_guard<std::mutex> l(mu_); paneles_.clear(); mandados_.clear(); textosM_.clear(); cola_.clear(); }
            llega.clear();
            std::string err;
            if (!red.Conecta("127.0.0.1", puerto_, 1000, err)) {
                std::unique_lock<std::mutex> l(mu_);
                cv_.wait_for(l, std::chrono::seconds(3), [this] { return fin_ || otraVez_; });
                continue;
            }
        }
        const int n = red.Recibe(b, sizeof(b), 8);
        if (n < 0) continue;
        llega.append(b, (size_t)n);
        while (llega.size() >= 4) {
            const uint32_t z = G32(llega, 0);
            if (z > (1u << 20)) { red.Cierra(); break; }  // no es el Hub
            if (llega.size() < 4 + (size_t)z) break;
            Lee(llega.substr(4, z));
            llega.erase(0, 4 + (size_t)z);
        }
        if (!conectada_) continue;
        std::vector<std::string> van;
        {
            std::lock_guard<std::mutex> l(mu_);
            for (const auto& x : valores_) {
                const auto y = mandados_.find(x.first);
                if (y != mandados_.end() && y->second == x.second) continue;
                std::string s;
                P32(s, kValor);
                P32(s, x.first);
                PF(s, x.second.v);
                P32(s, x.second.cero ? 1 : 0);
                van.push_back(s);
                mandados_[x.first] = x.second;
            }
            if (textos_ != textosM_) {
                std::string s;
                P32(s, kTexto);
                P32(s, (uint32_t)textos_.size());
                for (const auto& t : textos_) { std::string q = Llano(t, 32); if (q.empty()) q = " "; PT(s, q); P32(s, 0); }
                van.push_back(s);
                textosM_ = textos_;
            }
        }
        for (const auto& s : van) if (!Manda(s)) break;
    }
    red.Cierra();
    conectada_ = false;
}
