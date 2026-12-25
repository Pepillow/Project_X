#include "Carpeta.h"

#include <algorithm>
#include <filesystem>

#include "Platform.h"

namespace fs = std::filesystem;
namespace {
std::string abierta;
fs::path P(const std::string& s) { return fs::u8path(s); }
std::string T(const fs::path& p) { return p.u8string(); }
bool Barra(char c) { return c == '/' || c == '\\'; }
}  // namespace

namespace carpeta {
void Pon(const std::string& d) {
    abierta = d;
    while (!abierta.empty() && Barra(abierta.back())) abierta.pop_back();
}
const std::string& Abierta() { return abierta; }
std::string En(const std::string& rel) { return abierta.empty() ? plat::ConfigPath(rel.c_str()) : abierta + "/" + rel; }
std::string Relativa(const std::string& r) {
    if (abierta.empty() || r.size() <= abierta.size() + 1 || !Barra(r[abierta.size()])) return r;
    for (size_t i = 0; i < abierta.size(); ++i) if (r[i] != abierta[i] && !(Barra(r[i]) && Barra(abierta[i]))) return r;
    std::string s = "@/" + r.substr(abierta.size() + 1);
    std::replace(s.begin(), s.end(), '\\', '/');  // vale igual en Windows y en Mac
    return s;
}
std::string Absoluta(const std::string& r) { return r.compare(0, 2, "@/") == 0 ? En(r.substr(2)) : r; }
std::string Bonita(std::string r) {
#ifdef _WIN32
    std::replace(r.begin(), r.end(), '/', '\\');
#endif
    return r;
}
void CreaTodas(const std::string& dir) { std::error_code e; fs::create_directories(P(dir), e); }
void Estructura(const std::string& dir) {
    std::error_code e;
    for (const char* s : {"", "Clips", "Capturas", "Looks y LUT", "Importar", "Exportar", "Copias", "Miniaturas"}) fs::create_directories(P(dir) / P(s), e);
}

bool Existe(const std::string& r) { std::error_code e; return fs::exists(P(r), e); }
bool EsCarpeta(const std::string& r) { std::error_code e; return fs::is_directory(P(r), e); }
std::vector<Cosa> Lista(const std::string& dir) {
    std::vector<Cosa> v;
    std::error_code e;
    for (fs::directory_iterator i(P(dir), fs::directory_options::skip_permission_denied, e), fin; !e && i != fin; i.increment(e)) {
        std::error_code x;
        Cosa c;
        c.nombre = T(i->path().filename());
        c.carpeta = i->is_directory(x);
        if (c.carpeta) c.enlace = i->symlink_status(x).type() != fs::file_type::directory;
        if (!c.carpeta) c.bytes = (unsigned long long)i->file_size(x);
        c.fecha = (long long)i->last_write_time(x).time_since_epoch().count();
        if (!c.nombre.empty() && c.nombre[0] != '.') v.push_back(c);
    }
    std::sort(v.begin(), v.end(), [](const Cosa& a, const Cosa& b) { return a.nombre < b.nombre; });
    return v;
}
bool Copia(const std::string& de, const std::string& a) {
    std::error_code e;
    fs::create_directories(P(a).parent_path(), e);
    e.clear();
    fs::copy(P(de), P(a), fs::copy_options::recursive | fs::copy_options::overwrite_existing, e);
    return !e;
}
bool Mueve(const std::string& de, const std::string& a) {
    std::error_code e;
    fs::create_directories(P(a).parent_path(), e);
    e.clear();
    fs::rename(P(de), P(a), e);
    if (!e) return true;
    return Copia(de, a) && Borra(de);  // a otro disco
}
bool Borra(const std::string& r) { std::error_code e; return !fs::is_directory(P(r), e) && fs::remove(P(r), e); }
std::string Libre(const std::string& dir, const std::string& n, const std::string& ext) {
    std::string r = dir + "/" + n + ext;
    for (int i = 2; Existe(r); ++i) r = dir + "/" + n + " (" + std::to_string(i) + ")" + ext;
    return r;
}
std::string Sano(const std::string& n) {
    std::string r;
    for (char c : n) if ((unsigned char)c >= 32 && std::string("\\/:*?\"<>|").find(c) == std::string::npos && !(c == ' ' && !r.empty() && r.back() == ' ')) r += c;
    while (!r.empty() && (r.back() == '.' || r.back() == ' ')) r.pop_back();
    while (!r.empty() && r.front() == ' ') r.erase(0, 1);
    return r;
}
unsigned long long Queda(const std::string& dir) {
    std::error_code e;
    fs::path p = P(dir);
    while (!p.empty() && !fs::exists(p, e) && p.has_parent_path() && p != p.parent_path()) p = p.parent_path();
    const auto s = fs::space(p, e);
    return e ? 0 : (unsigned long long)s.available;
}
}  // namespace carpeta
