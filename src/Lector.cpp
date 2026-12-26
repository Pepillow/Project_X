#include "Lector.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <regex>

#include "Modelo.h"
#include "Platform.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef _MSC_VER
#ifndef _stdcall
#define _stdcall __stdcall
#endif
#ifndef _Frees_ptr_opt_
#define _Frees_ptr_opt_
#endif
#endif
#else
#include <dlfcn.h>
#endif
#include "terceros/onnxruntime_c_api.h"

// ------------------------------------------------------------------ entender lo leído
namespace {
std::string Seguido(const std::string& t) {  // en mayúsculas y sin espacios
    std::string r;
    for (char c : t) if ((unsigned char)c > 32) r += c >= 'a' && c <= 'z' ? (char)(c - 32) : c;
    return r;
}
char Cifra(char c) {  // letras que se confunden con cifras, donde solo puede haber cifras
    switch (c) {
        case 'O': case 'Q': case 'D': return '0';
        case 'I': case '|': case 'L': return '1';
        case 'Z': return '2';
        case 'S': return '5';
        case 'G': return '6';
        case 'B': return '8';
    }
    return c;
}
bool Es(char c) { c = Cifra(c); return c >= '0' && c <= '9'; }
struct Dato { const char *campo, *etiqueta, *valor; };
// La etiqueta como la escriben las cámaras, con lo que se suele leer mal. Medido solo con el menú de la ALEXA 35
const Dato kDatos[] = {
    {"ei", "(^|[^A-Z])(E[I1LR]|ISO|ASA)[:=]?", "([0-9]{3,5})(?![0-9])"},
    {"nd", "(^|[^A-Z])ND[:=]?", "([0-9]\\.[0-9])"},
    {"wb", "(^|[^A-Z])WB[:=]?", "([0-9]{4,5})K"},
    {"tint", "WB[:=]?[0-9]{4,5}K", "([+-][0-9]{1,2}\\.[0-9])"},
    {"obt", "(SHUTTER|SHTR|SHT)[:=]?", "([0-9]{1,3}\\.[0-9])"},
    {"fps", "FPS[:=]?", "([0-9]{1,3}\\.[0-9]{2,3})"},
    {"stop", "IRIS[:=]?", "T?([0-9]{1,2}\\.[0-9])"},
    {"focal", "FCL[:=]?", "([0-9]{1,3}\\.[0-9])MM"},
};
const std::regex& Regla(size_t i) {
    static std::vector<std::regex> v = [] { std::vector<std::regex> r; for (const Dato& d : kDatos) r.emplace_back(std::string(d.etiqueta) + d.valor); return r; }();
    return v[i];
}
std::string SinCeros(std::string s) {
    const size_t p = s.find('.');
    if (p != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
    for (char& c : s) if (c == '.') c = ',';
    return s;
}
}  // namespace

std::string NombreLeido(const std::string& t, bool red) {
    std::string s;
    for (char c : Seguido(t)) if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '|') s += c;
    if (s.size() < 8 || s[0] < 'A' || s[0] > 'Z') return "";
    for (int salta = 0; salta < 2; ++salta) {  // «A_0012» se lee a veces «AL0012»
        size_t i = 1;
        if (salta) { if (s[i] != 'L' && s[i] != 'I') break; ++i; }
        for (size_t n = 4; n >= 3; --n) {
            if (s.size() < i + n + 4) continue;
            if (!std::all_of(s.begin() + i, s.begin() + i + n, Es) || (s[i + n] != 'C' && s[i + n] != 'G')) continue;
            size_t k = i + n + 1;
            if (s.size() == k + 4 && Cifra(s[k]) == '0') ++k;  // una O de más entre la C y su número
            if (s.size() != k + 3 || !std::all_of(s.begin() + k, s.end(), Es)) continue;
            std::string r(1, s[0]);
            if (n == 4) r += '_';
            for (size_t j = i; j < i + n; ++j) r += Cifra(s[j]);
            r += red ? "_C" : "C";
            for (size_t j = k; j < s.size(); ++j) r += Cifra(s[j]);
            return r;
        }
    }
    return "";
}
int RecLeido(const std::string& t) {
    std::string s;
    for (char c : Seguido(t)) if (c >= 'A' && c <= 'Z') s += c; else if (c >= '0' && c <= '9') return -1;
    for (const char* x : {"REC", "RFC", "REG", "RECORD", "RECORDING"}) if (s == x) return 1;
    for (const char* x : {"STBY", "STBV", "STB", "STEY", "STANDBY", "STY"}) if (s == x) return 0;
    return -1;
}
std::string DatoLeido(const std::string& campo, const std::string& t) {
    const std::string s = Seguido(t);
    for (size_t i = 0; i < sizeof(kDatos) / sizeof(kDatos[0]); ++i) {
        if (campo != kDatos[i].campo) continue;
        std::smatch z;
        if (!std::regex_search(s, z, Regla(i))) return "";
        const std::string v = z[z.size() - 1].str();
        if (campo == "ei") return v;
        if (campo == "wb") return v + " K";
        if (campo == "obt") return SinCeros(v) + "°";
        if (campo == "stop") return "T" + SinCeros(v);
        if (campo == "focal") return SinCeros(v) + " mm";
        if (campo == "nd") return v == "0.0" ? "0" : SinCeros(v);
        return SinCeros(v[0] == '+' ? v.substr(1) : v);
    }
    return "";
}
const std::vector<std::string>& CamposLeidos() {
    static const std::vector<std::string> v = [] { std::vector<std::string> r; for (const Dato& d : kDatos) r.push_back(d.campo); return r; }();
    return v;
}

// ------------------------------------------------------------------ el lector
struct Lector::Motor_ {
    const OrtApi* a = nullptr;
    OrtEnv* env = nullptr;
    OrtSession *texto = nullptr, *busca = nullptr;
    OrtMemoryInfo* mem = nullptr;
    std::string eT, sT, eB, sB;                      // cómo se llaman sus entradas y sus salidas
    std::vector<std::string> letras;
    ~Motor_() {
        if (!a) return;
        if (texto) a->ReleaseSession(texto);
        if (busca) a->ReleaseSession(busca);
        if (mem) a->ReleaseMemoryInfo(mem);
        if (env) a->ReleaseEnv(env);
    }
    bool Mal(OrtStatus* s, std::string& err) const {
        if (!s) return false;
        err = a->GetErrorMessage(s);
        a->ReleaseStatus(s);
        return true;
    }
    void Va(OrtStatus* s) const { if (s) a->ReleaseStatus(s); }  // no puede fallar
    bool Abre(const std::string& ruta, OrtSession*& s, std::string& e, std::string& sal, std::string& err) {
        OrtSessionOptions* o = nullptr;
        if (Mal(a->CreateSessionOptions(&o), err)) return false;
        Va(a->SetIntraOpNumThreads(o, 1));  // un núcleo: el resto es para la imagen y la grabación
        Va(a->SetInterOpNumThreads(o, 1));
        Va(a->SetSessionGraphOptimizationLevel(o, ORT_ENABLE_ALL));
#ifdef _WIN32
        wchar_t w[1024];
        MultiByteToWideChar(CP_UTF8, 0, ruta.c_str(), -1, w, 1024);
        const bool mal = Mal(a->CreateSession(env, w, o, &s), err);
#else
        const bool mal = Mal(a->CreateSession(env, ruta.c_str(), o, &s), err);
#endif
        a->ReleaseSessionOptions(o);
        if (mal) return false;
        OrtAllocator* al = nullptr;
        Va(a->GetAllocatorWithDefaultOptions(&al));
        char* n = nullptr;
        if (Mal(a->SessionGetInputName(s, 0, al, &n), err)) return false;
        e = n;
        al->Free(al, n);
        if (Mal(a->SessionGetOutputName(s, 0, al, &n), err)) return false;
        sal = n;
        al->Free(al, n);
        return true;
    }
    bool Corre(OrtSession* s, const std::string& e, const std::string& sal, std::vector<float>& in, int w, int h, std::vector<float>& out, std::vector<int64_t>& d, std::string& err) {
        const int64_t dim[4] = {1, 3, h, w};
        OrtValue *vi = nullptr, *vo = nullptr;
        if (Mal(a->CreateTensorWithDataAsOrtValue(mem, in.data(), in.size() * 4, dim, 4, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &vi), err)) return false;
        const char *ne[] = {e.c_str()}, *ns[] = {sal.c_str()};
        const bool mal = Mal(a->Run(s, nullptr, ne, &vi, 1, ns, 1, &vo), err);
        a->ReleaseValue(vi);
        if (mal) return false;
        OrtTensorTypeAndShapeInfo* i = nullptr;
        size_t n = 0, total = 0;
        float* p = nullptr;
        Va(a->GetTensorTypeAndShape(vo, &i));
        Va(a->GetDimensionsCount(i, &n));
        d.resize(n);
        Va(a->GetDimensions(i, d.data(), n));
        Va(a->GetTensorShapeElementCount(i, &total));
        a->ReleaseTensorTypeAndShapeInfo(i);
        Va(a->GetTensorMutableData(vo, (void**)&p));
        out.assign(p, p + total);
        a->ReleaseValue(vo);
        return true;
    }
};

namespace {
std::string Dir() { return plat::BundledPath("lector") + "/"; }
#ifdef _WIN32
const char* kLib = "onnxruntime.dll";
#elif defined(__APPLE__)
const char* kLib = "libonnxruntime.dylib";
#else
const char* kLib = "libonnxruntime.so";
#endif
bool Esta(const std::string& r) { FILE* f = plat::OpenFile(r, "rb"); if (f) fclose(f); return f != nullptr; }
// Bilineal, con los centros de los píxeles alineados
void Escala(const ImagenBgr& s, float x0, float y0, float sw, float sh, int w, int h, std::vector<float>& d) {
    d.resize((size_t)w * h * 3);
    for (int y = 0; y < h; ++y) {
        const float v = std::clamp(y0 + (y + .5f) * sh / h - .5f, 0.f, s.h - 1.f);
        const int j = std::min((int)v, s.h - 2 < 0 ? 0 : s.h - 2);
        const float fv = v - j;
        for (int x = 0; x < w; ++x) {
            const float u = std::clamp(x0 + (x + .5f) * sw / w - .5f, 0.f, s.w - 1.f);
            const int i = std::min((int)u, s.w - 2 < 0 ? 0 : s.w - 2);
            const float fu = u - i;
            const uint8_t *a = &s.d[((size_t)j * s.w + i) * 3], *b = s.h > 1 ? a + s.w * 3 : a;
            const int m = s.w > 1 ? 3 : 0;
            for (int c = 0; c < 3; ++c) d[((size_t)y * w + x) * 3 + c] = (a[c] * (1 - fu) + a[c + m] * fu) * (1 - fv) + (b[c] * (1 - fu) + b[c + m] * fu) * fv;
        }
    }
}
}  // namespace

Lector::~Lector() {
    { std::lock_guard<std::mutex> l(mu_); fin_ = true; }
    cv_.notify_all();
    if (hilo_.joinable()) hilo_.join();
    delete m_;
}
bool Lector::Hay() {
    static const bool si = Esta(Dir() + kLib) && Esta(Dir() + "texto.onnx") && Esta(Dir() + "busca.onnx");
    return si;
}
bool Lector::Carga(std::string& err) {  // con 'usa_'
    if (m_) return m_->texto && m_->busca;
    m_ = new Motor_;
    typedef const OrtApiBase* (ORT_API_CALL * Base)();
    Base b = nullptr;
#ifdef _WIN32
    wchar_t w[1024];
    MultiByteToWideChar(CP_UTF8, 0, (Dir() + kLib).c_str(), -1, w, 1024);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';  // con la ruta entera: Windows trae otra versión, más vieja
    if (HMODULE h = LoadLibraryExW(w, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) b = (Base)(void*)GetProcAddress(h, "OrtGetApiBase");
#else
    if (void* h = dlopen((Dir() + kLib).c_str(), RTLD_NOW | RTLD_LOCAL)) b = (Base)dlsym(h, "OrtGetApiBase");
#endif
    if (!b || !b()) { err = "no se puede cargar el lector de texto"; return false; }
    m_->a = b()->GetApi(17);
    if (!m_->a) { err = "la versión del lector de texto no vale"; return false; }
    if (m_->Mal(m_->a->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "px", &m_->env), err) || m_->Mal(m_->a->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &m_->mem), err)) return false;
    if (!m_->Abre(Dir() + "texto.onnx", m_->texto, m_->eT, m_->sT, err) || !m_->Abre(Dir() + "busca.onnx", m_->busca, m_->eB, m_->sB, err)) return false;
    OrtModelMetadata* me = nullptr;  // las letras van dentro del modelo
    OrtAllocator* al = nullptr;
    char* t = nullptr;
    m_->Va(m_->a->GetAllocatorWithDefaultOptions(&al));
    if (m_->Mal(m_->a->SessionGetModelMetadata(m_->texto, &me), err)) return false;
    if (m_->Mal(m_->a->ModelMetadataLookupCustomMetadataMap(me, al, "character", &t), err) || !t) { if (err.empty()) err = "al lector de texto le falta su tabla"; return false; }
    m_->letras = {""};
    std::string q;
    for (const char* p = t;; ++p) { if (*p && *p != '\n') { if (*p != '\r') q += *p; continue; } m_->letras.push_back(q); q.clear(); if (!*p) break; }
    m_->letras.push_back(" ");
    al->Free(al, t);
    m_->a->ReleaseModelMetadata(me);
    return true;
}
bool Lector::Lee(const ImagenBgr& im, std::string& t, float& fe, std::string& err) {
    t.clear();
    fe = 0;
    if (im.w < 4 || im.h < 4 || !Carga(err)) return false;
    const int h = 48, ancho = std::clamp((int)std::ceil(48.f * im.w / im.h), 16, 960), w = std::max(320, ancho);
    std::vector<float> f, in((size_t)w * h * 3, 0.f), out;
    Escala(im, 0, 0, (float)im.w, (float)im.h, ancho, h, f);
    for (int y = 0; y < h; ++y) for (int x = 0; x < ancho; ++x) for (int c = 0; c < 3; ++c) in[((size_t)c * h + y) * w + x] = (f[((size_t)y * ancho + x) * 3 + c] / 255 - .5f) / .5f;
    std::vector<int64_t> d;
    if (!m_->Corre(m_->texto, m_->eT, m_->sT, in, w, h, out, d, err) || d.size() != 3) return false;
    const size_t pasos = (size_t)d[1], clases = (size_t)d[2];
    size_t antes = 0;
    int n = 0;
    for (size_t p = 0; p < pasos; ++p) {
        const float* q = &out[p * clases];
        const size_t k = std::max_element(q, q + clases) - q;
        if (k && k != antes && k < m_->letras.size()) { t += m_->letras[k]; fe += q[k]; ++n; }
        antes = k;
    }
    if (n) fe /= n;
    return true;
}
bool Lector::Todo(const ImagenBgr& im, std::vector<Linea>& v, std::string& err) {
    v.clear();
    if (im.w < 64 || im.h < 64 || !Carga(err)) return false;
    // dónde hay texto
    const float k = std::max(1.f, 736.f / std::min(im.w, im.h));
    const int w = std::max(32, (int)std::lround(im.w * k / 32) * 32), h = std::max(32, (int)std::lround(im.h * k / 32) * 32);
    static const float me[3] = {.485f, .456f, .406f}, de[3] = {.229f, .224f, .225f};
    std::vector<float> f, in((size_t)w * h * 3), pr;
    Escala(im, 0, 0, (float)im.w, (float)im.h, w, h, f);
    for (size_t i = 0; i < (size_t)w * h; ++i) for (int c = 0; c < 3; ++c) in[(size_t)c * w * h + i] = (f[i * 3 + c] / 255 - me[c]) / de[c];
    std::vector<int64_t> d;
    if (!m_->Corre(m_->busca, m_->eB, m_->sB, in, w, h, pr, d, err) || pr.size() < (size_t)w * h) return false;
    std::vector<uint8_t> b((size_t)w * h);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {  // por encima del umbral, y un píxel más gordo
        bool si = false;
        for (int j = 0; j < 2 && !si; ++j) for (int i = 0; i < 2 && !si; ++i) si = y >= j && x >= i && pr[(size_t)(y - j) * w + x - i] > .3f;
        b[(size_t)y * w + x] = si;
    }
    std::vector<int> pila;
    for (int o = 0; o < w * h; ++o) {
        if (!b[o]) continue;
        int x0 = w, y0 = h, x1 = 0, y1 = 0, n = 0;
        double s = 0;
        pila.assign(1, o);
        b[o] = 0;
        while (!pila.empty()) {
            const int p = pila.back(), x = p % w, y = p / w;
            pila.pop_back();
            x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
            s += pr[p];
            ++n;
            for (int j = std::max(0, y - 1); j <= std::min(h - 1, y + 1); ++j) for (int i = std::max(0, x - 1); i <= std::min(w - 1, x + 1); ++i) if (uint8_t& q = b[(size_t)j * w + i]) { q = 0; pila.push_back(j * w + i); }
        }
        const float bw = (float)(x1 - x0 + 1), bh = (float)(y1 - y0 + 1);
        if (n < 12 || bh < 4 || s / n < .5) continue;
        const float g = bw * bh * 1.6f / (2 * (bw + bh));  // el modelo marca el centro de la línea: se agranda hasta su borde
        Linea l;
        l.x = std::max(0.f, (x0 - g) / w); l.y = std::max(0.f, (y0 - g) / h);
        l.w = std::min(1.f, (x1 + 1 + g) / w) - l.x; l.h = std::min(1.f, (y1 + 1 + g) / h) - l.y;
        ImagenBgr z;
        const int zx = (int)(l.x * im.w), zy = (int)(l.y * im.h);
        z.w = std::min(im.w - zx, (int)std::ceil(l.w * im.w)); z.h = std::min(im.h - zy, (int)std::ceil(l.h * im.h));
        if (z.w < 6 || z.h < 6 || z.h > z.w * 3) continue;
        z.d.resize((size_t)z.w * z.h * 3);
        for (int y = 0; y < z.h; ++y) memcpy(&z.d[(size_t)y * z.w * 3], &im.d[((size_t)(zy + y) * im.w + zx) * 3], (size_t)z.w * 3);
        if (!Lee(z, l.t, l.fe, err)) return false;
        if (!l.t.empty()) v.push_back(l);
    }
    return true;
}
// De todo lo leído, qué es cada cosa. Un dato puede estar partido en dos trozos de la misma línea: su etiqueta y su valor
void Lector::Encuentra(const std::vector<Linea>& v, const std::vector<std::string>& que, bool red, Respuesta& r) {
    std::vector<Linea> l = v;
    std::sort(l.begin(), l.end(), [](const Linea& a, const Linea& b) { return a.x < b.x; });
    auto junto = [&](size_t i, size_t j) {  // el de la derecha, en la misma línea y cerca
        const Linea &a = l[i], &b = l[j];
        return j != i && std::fabs(b.y + b.h / 2 - a.y - a.h / 2) < .5f * a.h && b.x > a.x && b.x - a.x - a.w < 2.2f * a.h && b.x - a.x - a.w > -.5f * a.h;  // a.h se mide en alto y b.x en ancho: basta como vara
    };
    auto prueba = [&](const std::string& t, const std::string& k) { if (k == "clip") return NombreLeido(t, red); if (k == "rec") { const int q = RecLeido(t); return q < 0 ? std::string() : std::string(q ? "1" : "0"); } return DatoLeido(k, t); };
    for (const auto& k : que) {
        float mejor = 0;
        for (size_t i = 0; i < l.size(); ++i) {
            std::string t = l[i].t;
            float x1 = l[i].x + l[i].w, y0 = l[i].y, y1 = l[i].y + l[i].h, fe = l[i].fe;
            size_t ult = i;
            for (int n = 0; n < 3; ++n) {  // solo, con el siguiente y con los dos siguientes
                const std::string x = prueba(t, k);
                if (!x.empty() && fe > mejor + .02f * n) { mejor = fe; r.v[k] = x; r.c[k] = {l[i].x, y0, x1 - l[i].x, y1 - y0}; }
                if (!x.empty() || k == "rec") break;
                size_t sig = l.size();
                for (size_t j = 0; j < l.size(); ++j) if (junto(ult, j) && (sig == l.size() || l[j].x < l[sig].x)) sig = j;
                if (sig == l.size()) break;
                t += l[sig].t;
                x1 = l[sig].x + l[sig].w; y0 = std::min(y0, l[sig].y); y1 = std::max(y1, l[sig].y + l[sig].h); fe = std::min(fe, l[sig].fe);
                ult = sig;
            }
        }
        if (!r.c.count(k)) continue;
        Caja& c = r.c[k];  // algo de aire alrededor: el texto cambia de largo
        const float ax = c.h * (k == "rec" ? 1.4f : .25f), ay = c.h * .12f;
        if (k == "rec") c.w = std::max(c.w, c.h * 1.6f);
        c.x = std::max(0.f, c.x - (k == "rec" ? c.h * .3f : ax)); c.y = std::max(0.f, c.y - ay);
        c.w = std::min(1 - c.x, c.w + ax + (k == "rec" ? c.h * .3f : ax)); c.h = std::min(1 - c.y, c.h + 2 * ay);
    }
}

bool Lector::Libre() { std::lock_guard<std::mutex> l(mu_); return cola_.empty() && !ocupado_; }
std::string Lector::Error() { std::lock_guard<std::mutex> l(mu_); return error_; }
void Lector::Pide(Pedido p) {
    if (!Hay()) return;
    { std::lock_guard<std::mutex> l(mu_); cola_.push_back(std::move(p)); }
    if (!hilo_.joinable()) hilo_ = std::thread([this] { Hilo(); });
    cv_.notify_all();
}
bool Lector::Toma(Respuesta& r) {
    std::lock_guard<std::mutex> l(mu_);
    if (hecho_.empty()) return false;
    r = std::move(hecho_.front());
    hecho_.pop_front();
    return true;
}
void Lector::Hilo() {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    for (;;) {
        Pedido p;
        {
            std::unique_lock<std::mutex> l(mu_);
            cv_.wait(l, [this] { return fin_ || !cola_.empty(); });
            if (fin_) return;
            p = std::move(cola_.front());
            cola_.pop_front();
            ocupado_ = true;
        }
        Respuesta r;
        r.cam = p.cam;
        r.busca = p.busca;
        r.t = p.t;
        std::string err;
        const auto t0 = std::chrono::steady_clock::now();
        {
            std::lock_guard<std::mutex> u(usa_);
            if (p.busca) { std::vector<Linea> v; if (!p.im.empty() && Todo(p.im[0].second, v, err)) Encuentra(v, p.que, p.red, r); }
            else for (const auto& x : p.im) {
                std::string t;
                float fe = 0;
                if (!Lee(x.second, t, fe, err)) break;
                const int q = x.first == "rec" ? RecLeido(t) : -1;
                r.v[x.first] = fe < .5f ? "" : x.first == "rec" ? q < 0 ? "" : q ? "1" : "0" : x.first == "clip" ? NombreLeido(t, p.red) : DatoLeido(x.first, t);
            }
        }
        r.ms = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1000;
        std::lock_guard<std::mutex> l(mu_);
        if (!err.empty()) error_ = err;
        hecho_.push_back(std::move(r));
        ocupado_ = false;
    }
}
