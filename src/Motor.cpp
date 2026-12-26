#include "Motor.h"

#include "Carpeta.h"
#include "Exportar.h"
#include "Guardado.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <cstring>
#include <ctime>
#include <sstream>

#include "Platform.h"
#include "nucleo/FalseColor.h"
#include "nucleo/Levels.h"

namespace {
constexpr int kCartaW = 1920, kCartaH = 1080, kMiniCruda = 1000, kMiniLook = 5000, kLogo = 16, kImagen = 100, kCaptura = 962, kEditor = 100000;
// Ranuras del compositor: la señal tal cual (Cruda) y, desde kImagen, 32 por cámara o referencia con su color
int Cruda(int n, bool clip) { return n >= kMaxCams ? 20 + n - kMaxCams : n + (clip ? kMaxCams : 0); }

double LogC4(double x) {  // curva publicada por ARRI
    const double a = (std::pow(2.0, 18) - 16) / 117.45, b = 928.0 / 1023, c = 95.0 / 1023;
    const double s = 7 * std::log(2.0) * std::pow(2.0, 7 - 14 * c / b) / (a * b), t = (std::pow(2.0, 14 * (-c / b) + 6) - 64) / a;
    return x >= t ? (std::log2(a * x + 64) - 6) / 14 * b + c : (x - t) / s;
}

std::string Clave(const std::vector<PasoColor>& v) {
    std::string r;
    for (const auto& p : v) {
        char b[400];
        snprintf(b, sizeof(b), "|%d;%d;%.9g,%.9g,%.9g;%.9g,%.9g,%.9g;%.9g,%.9g,%.9g;%.9g;", (int)p.tipo, p.lut, p.cdl.s[0], p.cdl.s[1], p.cdl.s[2], p.cdl.o[0], p.cdl.o[1],
                 p.cdl.o[2], p.cdl.p[0], p.cdl.p[1], p.cdl.p[2], p.cdl.sat);
        r += b + p.id;
    }
    return r;
}

std::string HoraTc(int fps) {
    const auto ahora = std::chrono::system_clock::now();
    const time_t t = std::chrono::system_clock::to_time_t(ahora);
    const long ms = (long)(std::chrono::duration_cast<std::chrono::milliseconds>(ahora.time_since_epoch()).count() % 1000);
    const tm* l = localtime(&t);
    return FotogramasATc(((l->tm_hour * 60L + l->tm_min) * 60 + l->tm_sec) * fps + ms * fps / 1000, fps);
}

std::string Fecha() {
    const time_t t = std::time(nullptr);
    char b[16];
    strftime(b, sizeof(b), "%Y-%m-%d", localtime(&t));
    return b;
}
bool Hdr2020(const std::string& odt) { return odt.find("Rec 2020") != std::string::npos; }
}  // namespace

const std::vector<std::pair<std::string, std::vector<std::string>>>& Modelos() {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> m = {
        {"ALEXA 35", {"LogC4 · AWG4"}}, {"ALEXA Mini LF", {"LogC3 · AWG3"}}, {"ALEXA Mini", {"LogC3 · AWG3"}}, {"VENICE 2", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}}, {"VENICE", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}},
        {"BURANO", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}}, {"FX9", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}}, {"FX6", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}}, {"FX3", {"S-Log3 · S-Gamut3.Cine", "S-Log3 · S-Gamut3"}},
        {"V-RAPTOR", {"Log3G10 · RWG"}}, {"KOMODO", {"Log3G10 · RWG"}}};
    return m;
}
int MarcaRed(const std::string& m) {
    return m.find("ALEXA") == 0 ? CamaraRed::Arri : m.find("VENICE") == 0 ? CamaraRed::Venice : m == "V-RAPTOR" || m == "KOMODO" ? CamaraRed::Red : m == "FX9" ? CamaraRed::Fx9 : m == "FX3" || m == "FX6" || m == "BURANO" ? CamaraRed::Sony : -1;
}
const std::vector<TipoAparato>& Aparatos() {
    static const std::vector<TipoAparato> t = {{"cb", "AJA ColorBox"}, {"b1", "FSI BoxIO · canal 1"}, {"b2", "FSI BoxIO · canal 2"}, {"is", "TVLogic IS-mini"}, {"co", "Teradek COLR"}, {"cam", "La cámara, por red"}, {"hd", "Monitor SmallHD"}};
    return t;
}
std::string IdtDe(const Camara& c) {
    if (c.curva.find("LogC4") == 0) return "ARRI LogC4";
    if (c.curva.find("LogC3") == 0) return "ARRI LogC3 (EI 800)";
    if (c.curva.find("Log3G10") == 0) return "RED Log3G10 · RWG";
    return (c.modelo.find("VENICE") == 0 ? "Sony VENICE " : "Sony ") + c.curva;
}

InputConfig Camara::Entrada() const {
    InputConfig in;
    in.device = 0;
    in.curve = curva.find("LogC4") == 0 ? kCurveLogC4 : curva.find("LogC3") == 0 ? kCurveLogC3 : curva.find("S-Log3") == 0 ? kCurveSLog3 : curva.find("Log3G10") == 0 ? kCurveLog3G10 : kCurveRec709;
    in.ei = atoi(ei.c_str());
    in.fullLevels = entra == "Full";
    const auto& cs = FcCameras(in.curve);
    int parecida = -1;
    for (int i = 0; i < (int)cs.size(); ++i) {  // «Sony FX3» antes que «Sony FX30»; la VENICE, la primera que la nombra, y la VENICE 2, la última
        const std::string n = cs[i].name;
        const size_t p = n.rfind(modelo);
        if (p == std::string::npos) continue;
        if (p + modelo.size() == n.size()) { parecida = i; break; }
        if (parecida < 0 || modelo != "VENICE") parecida = i;
    }
    if (parecida >= 0) in.camera = parecida;
    return in;
}

// ------------------------------------------------------------------ señales
namespace { int OtraSerie() { static int n = 100; return ++n; } }
bool Senal::Abre(const std::string& r) {
    Cierra();
    error.clear();
    serie = OtraSerie();
    ruta = r;
    sdi = false;
    if (r.empty()) return true;
    auto con = CreateFileConnector(r);
    cap = con->CreateCapture(0, "", true);
    if (!cap || !cap->Start(error)) {
        if (cap) cap->Drop();
        cap = nullptr;
        if (error.empty()) error = "no se puede leer el archivo";
        return false;
    }
    rep = dynamic_cast<IFilePlayer*>(cap);
    return true;
}
bool Senal::AbreToma(Toma& t, int n) {
    Cierra();
    error.clear();
    serie = OtraSerie();
    ruta = t.id;
    sdi = true;
    cap = t.con->CreateCapture(n, t.info.name, true);
    if (!cap || !cap->Start(error)) {
        if (error.empty()) error = "esta toma no puede capturar";
        if (cap) { cap->Stop(); cap->Drop(); }
        cap = nullptr;
        return false;
    }
    return true;
}
void Senal::Cierra() {
    if (cap) { cap->Stop(); cap->Drop(); }
    cap = nullptr;
    rep = nullptr;
}
bool Senal::Hay() const { return cap ? cap->GetStatus().signal : ruta.empty(); }
std::string Senal::Tc(int& fps) const {
    fps = 25;
    if (!cap) return HoraTc(fps);
    const CaptureStatus s = cap->GetStatus();
    if (s.fps > 1) fps = (int)std::lround(s.fps);
    if ((rep && rep->IsStill()) || s.timecode.find('-') != std::string::npos) return HoraTc(fps);
    return s.timecode;
}

std::vector<uint8_t> Motor::Carta(int w, int h, int variante, int& rowBytes) {
    rowBytes = ((w + 63) / 64) * 256;
    std::vector<uint8_t> r((size_t)rowBytes * h);
    std::vector<uint16_t> f((size_t)w * 3);
    static const double piel[5][3] = {{.10, .055, .035}, {.20, .12, .08}, {.36, .23, .17}, {.52, .36, .28}, {.70, .50, .40}};
    static const double tono[8][3] = {{.40, .05, .04}, {.45, .22, .03}, {.50, .45, .04}, {.08, .30, .06}, {.04, .28, .30}, {.04, .09, .40}, {.22, .06, .35}, {.42, .06, .20}};
    const double wb[3] = {variante ? 0.90 : 1.0, 1.0, variante ? 1.14 : 1.0};  // la B, algo más fría: hay algo que igualar
    for (int y = 0; y < h; ++y) {
        const double v = (double)y / h;
        for (int x = 0; x < w; ++x) {
            const double u = (double)x / w;
            double c[3];
            if (v < 0.28) { const int i = (int)(u * 13); for (double& k : c) k = 0.18 * std::pow(2.0, i - 6); }
            else if (v < 0.38) { for (double& k : c) k = 0.18 * std::pow(2.0, u * 14 - 7); }
            else if (v < 0.80) {
                const int i = std::min(7, (int)(u * 8)), j = v < 0.52 ? 0 : v < 0.66 ? 1 : 2;
                for (int k = 0; k < 3; ++k) c[k] = tono[i][k] * (j == 0 ? 0.35 : j == 1 ? 1.0 : 3.5);
            } else {
                const int i = std::min(5, (int)(u * 6));
                for (int k = 0; k < 3; ++k) c[k] = i < 5 ? piel[i][k] : 0.18;
            }
            for (int k = 0; k < 3; ++k) f[(size_t)x * 3 + k] = (uint16_t)std::lround(std::clamp(LogC4(c[k] * wb[k]), 0.0, 1.0) * 65535);
        }
        PackR210VideoLine(f.data(), w, 3, &r[(size_t)y * rowBytes]);
    }
    return r;
}

// ------------------------------------------------------------------ arranque y cierre
bool Motor::Init(Compositor& comp, ColorGpu& color, std::string& err) {
    comp_ = &comp;
    color_ = &color;
    pintor_ = std::make_unique<PintorCapas>(comp);
    pr = ProyectoDePrueba();
    cams.resize(2);
    cams[1].id = 'B';
    for (auto& c : cams) c.look = c.enviado = pr.looks[0];
    cfg.layouts = LayoutsDeFabrica();
    EnsureScalePresets(cfg);
    FcEnsureScales(cfg);
    AnadeSalida();
    int rb = 0;
    for (int i = 0; i < 2; ++i) carta_[i] = Carta(kCartaW, kCartaH, i, rb);
    cartaFila_ = rb;
    rutaLut_[kLutArri] = plat::BundledPath("ARRI LogC4 a Rec 709.cube");
    listaLut_ = {kLutArri};
    for (int i = 0; i < 2; ++i)  // miniaturas de los clips inventados: la carta de su cámara
        if (!comp.UploadInput(i, carta_[i].data(), kCartaW, kCartaH, rb, false, 2, false)) { err = "la GPU no acepta la imagen de prueba"; return false; }
    for (int i = 0; i < 2; ++i) {
        void* t = comp.AcquireInputTexture(i);
        color.Procesa(t, 160, 90, {}, kMiniCruda + i, err);
        comp.ReleaseTexture(t);
    }
    sigMini_ = 2;
    return err.empty();
}
void Motor::Cierra() {
    if (rastreo_) rastreo_->para = true;
    ParaExportar();
    capturas_.clear();  // espera a que se escriban
    for (auto& c : cams) if (c.video && c.graba) c.graba->Para(false);
    for (auto& c : cerrando_) Espera(*c.g);
    for (auto& c : cams) { if (c.video) Espera(*c.video); c.graba.reset(); }
    for (auto& s : salidas) Para(s);
    for (auto& h : hilos_) if (h.joinable()) h.join();
    hilos_.clear();
    { std::lock_guard<std::mutex> l(mFoto_); foto_.reset(); }
    for (auto& c : cams) { c.vivo.Cierra(); c.clip.Cierra(); }
    for (auto& c : refs) c.clip.Cierra();
    tomas.clear();
}
double Motor::Ahora() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t00_).count(); }

void Motor::CargaFicha() {
    FILE* f = plat::OpenFile(plat::ConfigPath("rodaje.txt"), "rb");
    if (!f) return;
    std::string t;
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;) t.append(b, n);
    fclose(f);
    pr.LeeFicha(t);
    if (!pr.logo.empty() && !PonLogo(pr.logo)) error.clear();  // el archivo ya no está: sin logo, sin molestar
}
bool Motor::PonLogo(const std::string& ruta) {
    constexpr int kDest = 40;
    logoW_ = logoH_ = 0;
    pr.logo = ruta;
    if (ruta.empty()) return true;
    std::string e;
    auto d = OpenMediaFile(ruta, e);
    DecodedFrame f;
    if (!d || !d->Next(f)) { error = "No se puede leer el logo: " + (e.empty() ? std::string("formato no admitido") : e); pr.logo.clear(); return false; }
    std::lock_guard<std::mutex> lk(gpu);
    if (!comp_->UploadInput(kLogo, f.data.data(), f.w & ~1, f.h, f.rowBytes, false, f.fmt, false)) { error = "El logo no cabe en la GPU"; pr.logo.clear(); return false; }
    const double k = std::min(1.0, 600.0 / std::max(f.w, f.h));
    const int w = std::max(2, (int)std::lround(f.w * k)), h = std::max(2, (int)std::lround(f.h * k));
    void* t = comp_->AcquireInputTexture(kLogo);
    const bool ok = color_->Procesa(t, w, h, {}, kDest, e);
    comp_->ReleaseTexture(t);
    if (ok) { logoW_ = w; logoH_ = h; }
    return ok;
}
void* Motor::Logo(int& w, int& h) const {
    w = logoW_;
    h = logoH_;
    return logoW_ ? color_->Textura(40) : nullptr;
}

// ------------------------------------------------------------------ cámaras, salidas y layouts entre sesiones
static std::string EnHex(const std::vector<uint8_t>& v) { std::string s; char b[3]; for (uint8_t x : v) { snprintf(b, sizeof(b), "%02x", x); s += b; } return s; }
static std::vector<uint8_t> DeHex(const std::string& s) { std::vector<uint8_t> v; for (size_t i = 0; i + 1 < s.size(); i += 2) v.push_back((uint8_t)std::strtoul(s.substr(i, 2).c_str(), nullptr, 16)); return v; }
std::string Motor::TextoMontaje(bool compartir) const {
    Filas f;
    for (const auto& c : cams) f.F({"camara", std::string(1, c.id), c.vivo.sdi ? "sdi" : "archivo", c.vivo.ruta, c.modelo, c.curva, c.ei, "no", "", "", c.entra, "", "", std::string(1, c.L()), std::to_string(c.nombra), c.sep, Num(c.zona.x), Num(c.zona.y), Num(c.zona.w), Num(c.zona.h), c.cps.empty() ? "-" : [&] { std::string s; for (const auto& x : c.cps) s += (s.empty() ? "" : " ") + x; return s; }()});
    for (const auto& c : cams) {
        const std::string id(1, c.id);
        for (const auto& a : c.ap) f.F({"aparato", id, a.t, a.ip, a.usuario, compartir ? "" : a.clave, a.recibe, a.manda, a.sale, a.suelta ? "1" : "0", compartir ? "" : a.huella});
        if (c.cruce.monitor >= 0 || c.cruce.caja >= 0 || c.cruce.tarjeta >= 0) f.F({"cruce", id, std::to_string(c.cruce.monitor), std::to_string(c.cruce.caja), std::to_string(c.cruce.tarjeta)});
        if (c.lee || !c.leeM.empty()) { Fila v = {"lee", id, c.lee ? "1" : "0"}; v.insert(v.end(), c.leeM.begin(), c.leeM.end()); f.F(v); }
    }
    for (const auto& x : salidas) {
        const auto& p = x.sitio;
        f.F({"salida", x.nombre, x.toma, x.layout, x.rango, x.formato, x.abierta ? "1" : "0", std::to_string(p.x), std::to_string(p.y), std::to_string(p.w), std::to_string(p.h), p.entera ? "1" : "0", x.directo ? "1" : "0", x.lut});
    }
    const ConfigMesas& c = mesas;
    f.F({"mesas", Num(c.bolas), Num(c.aros), c.sop ? "1" : "0"});
    for (int i = 0; i < 2; ++i) f.F({"mesa_boton", std::to_string(i), std::to_string(c.boton[i].que), c.boton[i].interruptor ? "1" : "0", c.boton[i].accion});
    for (int i = 0; i < 3; ++i) { Fila v = {"mesa_capa", std::to_string(i)}; for (const auto& s : c.capa[i]) { v.push_back(std::to_string(s.aro)); v.push_back(std::to_string(s.bola)); } f.F(v); }
    for (const auto& x : c.atajos) f.F({"atajo", x.first, x.second});
    for (const auto& o : ojos) f.F({"ojode", o.first, "1", Num(o.second.x), Num(o.second.y), Num(o.second.w), Num(o.second.h), EnHex(o.second.espera), EnHex(o.second.graba)});
    for (const auto& q : cajas) for (const auto& x : q.second) f.F({"caja", q.first, x.first, Num(x.second.x), Num(x.second.y), Num(x.second.w), Num(x.second.h), x.second.mano ? "1" : "0"});
    f.F({"camaras_red", sueltaCamaras ? "1" : "0"});
    if (!idEquipo.empty() && !compartir) f.F({"equipo", idEquipo});
    if (!sonyAceptado.empty() && !compartir) f.F({"sony", "1", sonyAceptado});  // 1: qué versión del texto
    if (!router.marca.empty() || !router.comb.empty()) f.F({"router", router.marca, router.ip, compartir ? "" : router.clave});
    if (!router.fuera.empty()) { Fila v = {"rfuera"}; for (int k : router.fuera) v.push_back(std::to_string(k)); f.F(v); }
    for (const auto& x : router.comb) { Fila v = {"comb", x.nombre}; for (int k : x.ruta) v.push_back(std::to_string(k)); f.F(v); }
    return f.s;
}
void Motor::LeeMontaje(const std::string& t) {
    router = ConfigRouter();
    ojos.clear();
    cajas.clear();
    sueltaCamaras = true;
    sonyAceptado.clear();
    auto ojo = [](const Fila& a) { Ojo o; o.on = a[2] == "1"; o.x = ANum(a, 3, .8); o.y = ANum(a, 4); o.w = ANum(a, 5, .1); o.h = ANum(a, 6, .06); o.espera = DeHex(a[7]); o.graba = DeHex(a[8]); return o; };
    std::vector<Fila> cs, ss, as;
    for (const Fila& v : LeeFilas(t)) {
        if (v[0] == "camara" && v.size() >= 13 && v[1].size() == 1 && v[1][0] >= 'A' && v[1][0] < 'A' + kMaxCams) cs.push_back(v);
        if (v[0] == "salida" && v.size() >= 7) ss.push_back(v);
        if ((v[0] == "aparato" || v[0] == "ojo") && v.size() >= 9 && !v[1].empty()) as.push_back(v);
        if (v[0] == "equipo") idEquipo = ATexto(v, 1);
        if (v[0] == "sony" && ATexto(v, 1) == "1") sonyAceptado = ATexto(v, 2);
        if (v[0] == "camaras_red") sueltaCamaras = ATexto(v, 1, "1") == "1";
        if (v[0] == "ojode" && v.size() >= 9) ojos[v[1]] = ojo(v);
        if (v[0] == "caja" && v.size() >= 8) { Caja q; q.x = (float)std::clamp(ANum(v, 3), 0., .99); q.y = (float)std::clamp(ANum(v, 4), 0., .99); q.w = (float)std::clamp(ANum(v, 5, .1), .005, 1. - q.x); q.h = (float)std::clamp(ANum(v, 6, .05), .005, 1. - q.y); q.mano = v[7] == "1"; cajas[v[1]][v[2]] = q; }
        if (v[0] == "lee" && v.size() >= 3 && !v[1].empty()) as.push_back(v);
        if (v[0] == "cruce" && v.size() >= 5 && !v[1].empty()) as.push_back(v);
        if (v[0] == "router" && v.size() >= 4) { router.marca = v[1]; router.ip = v[2]; router.clave = v[3]; }
        if (v[0] == "rfuera") for (size_t i = 1; i < v.size(); ++i) router.fuera.insert((int)ANum(v, i, -1));
        if (v[0] == "comb" && v.size() >= 2) { ConfigRouter::Comb q; q.nombre = v[1]; for (size_t i = 2; i < v.size(); ++i) q.ruta.push_back((int)ANum(v, i, -1)); router.comb.push_back(q); }
        if (v[0] == "mesas") {
            mesas = ConfigMesas();
            mesas.bolas = std::clamp(ANum(v, 1, 1), .2, 4.);
            mesas.aros = std::clamp(ANum(v, 2, 1), .2, 4.);
            mesas.sop = ATexto(v, 3) == "1";
        }
        if (v[0] == "mesa_boton" && v.size() > 4) { const int i = std::clamp((int)ANum(v, 1), 0, 1); mesas.boton[i] = {std::clamp((int)ANum(v, 2), 0, 2), v[3] == "1", v[4]}; }
        if (v[0] == "mesa_capa" && v.size() > 7) { const int i = std::clamp((int)ANum(v, 1), 0, 2); for (int k = 0; k < 3; ++k) mesas.capa[i][k] = {std::clamp((int)ANum(v, 2 + k * 2), 0, (int)kAros.size() - 1), std::clamp((int)ANum(v, 3 + k * 2), 0, (int)kBolas.size() - 1)}; }
        if (v[0] == "atajo" && v.size() >= 3) mesas.atajos[v[1]] = v[2];
    }
    if (!cs.empty()) {
        while (!cams.empty()) { cams.back().vivo.Cierra(); cams.back().clip.Cierra(); cams.pop_back(); }
        for (const auto& v : cs) {
            if (Busca(v[1][0])) continue;
            Camara c;
            c.id = v[1][0];
            for (const auto& mo : Modelos()) if (mo.first == v[4]) { c.modelo = v[4]; c.curva = mo.second[0]; for (const auto& q : mo.second) if (q == v[5]) c.curva = q; }
            c.ei = v[6]; c.entra = v[10];
            if (v.size() > 20) {
                const char l = v[13].size() == 1 ? v[13][0] : c.id;
                if (l >= 'A' && l <= 'Z' && l != c.id) c.letra = l;
                c.nombra = v[14] == "1";
                c.sep = v[15];
                c.zona = LeeZona(v, 16);
                c.cps.clear();
                std::string p;
                for (char x : v[20] + " ") { if (x != ' ') { p += x; continue; } if (BuscaCampo(p)) c.cps.push_back(p); p.clear(); }
            }
            if (v[7] != "no") c.ap.push_back({v[7], v[8], "", "", v[12], v[9], v[11]});  // de cuando solo había una LUT box por cámara
            for (const auto& a : as) {
                if (a[1][0] != c.id) continue;
                if (a[0] == "cruce") { c.cruce.monitor = (int)ANum(a, 2, -1); c.cruce.caja = (int)ANum(a, 3, -1); c.cruce.tarjeta = (int)ANum(a, 4, -1); }
                else if (a[0] == "aparato") c.ap.push_back({a[2], a[3], a[4], a[5], a[6], a[7], a[8], ATexto(a, 9) == "1", ATexto(a, 10)});
                else if (a[0] == "lee") { c.lee = a[2] == "1"; for (size_t i = 3; i < a.size(); ++i) if (BuscaCampo(a[i])) c.leeM.push_back(a[i]); }
                else if (a[0] == "ojo") {  // de cuando el recuadro se ponía y se enseñaba a mano
                    const Ojo o = ojo(a);
                    c.lee = o.on;
                    if (Distancia(o.espera, o.graba) > 3) { ojos.insert({c.modelo, o}); cajas[c.modelo].insert({"rec", {(float)o.x, (float)o.y, (float)o.w, (float)o.h, true}}); }
                }
            }
            c.look = pr.looks[0];
            for (auto& n : c.look.nodos) if (n.t == Nodo::Idt) n.nombre = IdtDe(c);
            c.enviado = c.look;
            c.vivo.ruta = v[3];
            c.vivo.sdi = v[2] == "sdi";
            cams.push_back(c);
            Senal& s = cams.back().vivo;
            if (!s.sdi && !s.ruta.empty()) s.Abre(s.ruta);  // si el archivo ya no está, queda dicho en su sitio
        }
        for (auto& c : cams) if (std::count_if(cams.begin(), cams.end(), [&](const Camara& o) { return o.L() == c.L(); }) > 1) c.letra = 0;
        CuidaLetras();
    }
    if (!ss.empty()) {
        for (auto& s : salidas) Para(s);
        salidas.clear();
        for (const auto& v : ss) {
            Salida& s = AnadeSalida();
            s.nombre = v[1]; s.toma = v[2]; s.layout = v[3]; s.rango = v[4]; s.formato = v[5]; s.abierta = v[6] == "1";
            if (v.size() > 11) { s.sitio.x = (int)ANum(v, 7); s.sitio.y = (int)ANum(v, 8); s.sitio.w = (int)ANum(v, 9); s.sitio.h = (int)ANum(v, 10); s.sitio.entera = v[11] == "1"; }
            s.directo = ATexto(v, 12) == "1";
            s.lut = ATexto(v, 13);
        }
    }
}
void Motor::PonLayouts(const AppConfig& c) {
    cfg = c;
    EnsureScalePresets(cfg);
    FcEnsureScales(cfg);
    for (auto& l : cfg.layouts) SyncSubLayers(l);
}

// ------------------------------------------------------------------ autoguardado (Guardado.cpp)
bool Motor::PonProyecto(const std::string& t) {
    if (!LeeProyecto(t, pr)) return false;
    listaLut_ = {kLutArri};
    for (const auto& l : pr.luts) { rutaLut_[l.first] = carpeta::En("Looks y LUT/") + l.second; listaLut_.push_back(l.first); }
    idLut_.clear();
    hecho_.clear();
    hechoMini_.clear();
    logoW_ = logoH_ = 0;
    if (!pr.logo.empty() && !PonLogo(pr.logo)) error.clear();  // el archivo ya no está: sin logo, sin molestar
    for (auto& c : cams) { c.look = c.enviado = pr.looks[0]; c.reel.clear(); c.cl = 1; c.mano.clear(); }  // el reel y lo escrito a mano son de cada proyecto
    return true;
}
void Motor::SueltaProyecto() {
    VuelveADirecto();
    while (!refs.empty()) QuitaRef(refs[0].id);
    borrador.clear();
    perdido.clear();
    aviso.clear();
    dudas.clear();
    firmas_.clear();
    clfLut_.clear();
    originales.clear();
    ocf_.clear();
    hayOcf = false;
    std::lock_guard<std::mutex> lk(gpu);
    for (const auto& k : pr.clips) if (k.mini >= kMiniCruda + 2) color_->Libera(k.mini);
    for (const auto& x : destMini_) color_->Libera(x.second);
    destMini_.clear();
    hechoMini_.clear();
    for (const auto& x : idLut_) if (x.second >= 0) color_->BorraLut(x.second);
    idLut_.clear();
    const std::string arri = rutaLut_[kLutArri];
    rutaLut_ = {{kLutArri, arri}};
    listaLut_ = {kLutArri};
    hecho_.clear();
}
void Motor::DatosDePrueba() {
    VuelveADirecto();
    while (!refs.empty()) QuitaRef(refs[0].id);
    if (guarda) EscribeSeguro(carpeta::En("Copias/antes_de_los_datos_de_prueba.txt"), TextoProyecto(pr));
    perdido.clear();
    Proyecto p = ProyectoDePrueba();
    p.luts = pr.luts;  // los LUT cargados no estorban
    pr = p;
    for (auto& c : cams) { c.reel.clear(); c.cl = 1; }
    hechoMini_.clear();
    logoW_ = logoH_ = 0;
    guardaYa = true;
}
void Motor::PonSesion(Filas& f) const {
    auto cortina = [&](const Camara& c) { if (c.con) f.F({"cortinilla", std::string(1, c.id), std::string(1, c.con), c.cortina ? "1" : "0", std::to_string(c.corte), Num(c.cortePos)}); };
    f.F({"trigger", armado ? "1" : "0"});
    for (const auto& c : cams) {
        f.F({"cam", std::string(1, c.id), std::to_string(c.vista), c.privado ? "1" : "0", c.unida ? "1" : "0"});
        cortina(c);
        if (!c.reel.empty()) f.F({"reel", std::string(1, c.id), c.reel, std::to_string(c.cl)});
        for (const auto& x : c.mano) f.F({"mano", std::string(1, c.id), x.first, x.second});
        f.F({"directo"}); ::PonLook(f, c.look);
        f.F({"enviado"}); ::PonLook(f, c.enviado);
    }
    std::map<std::string, Look> b = borrador;
    b.insert(perdido.begin(), perdido.end());
    for (const auto& x : b) { f.F({"singuardar", x.first}); ::PonLook(f, x.second); }
    for (const auto& r : refs) { const auto t = tr_.find(r.id); f.F({"ref", std::string(1, r.id), r.play, Num(t == tr_.end() ? 0 : t->second.t), std::to_string(r.vista)}); cortina(r); }
    for (const auto& k : cams) if (k.rec) { bool corto; PonClip(f, "encurso", HazClip(k, corto)); }  // si se corta a mitad, el clip no se pierde: se queda hasta aquí
}
std::string Motor::LeeSesion(const std::vector<Fila>& f) {
    Camara* c = nullptr;
    std::string cual, dichos;
    std::vector<Clip> nuevos;
    for (size_t i = 1; i < f.size(); ++i) {
        const Fila& q = f[i];
        if (q[0] == "trigger") armado = ATexto(q, 1) == "1";
        else if (q[0] == "cam") {
            c = q.size() > 3 && q[1].size() == 1 ? Busca(q[1][0]) : nullptr;
            if (c) { c->vista = std::clamp((int)ANum(q, 2), 0, 2); c->privado = q[3] == "1"; c->unida = ATexto(q, 4) == "1"; }
        } else if (q[0] == "ref" && q.size() > 3 && q[1].size() == 1 && EsRef(q[1][0]) && q[1][0] < '1' + kMaxRefs) {
            if (CargaRef(q[1][0], q[2], ANum(q, 3))) Busca(q[1][0])->vista = std::clamp((int)ANum(q, 4), 0, 2);
        } else if (q[0] == "cortinilla" && q.size() > 5 && q[1].size() == 1 && q[2].size() == 1) {
            if (Camara* k = Busca(q[1][0])) { k->con = q[2][0]; k->cortina = q[3] == "1"; k->corte = std::clamp((int)ANum(q, 4), 0, 2); k->cortePos = std::clamp(ANum(q, 5, .5), 0.0, 1.0); }
        } else if (q[0] == "reel" && q.size() > 3 && q[1].size() == 1) { if (Camara* k = Busca(q[1][0])) { k->reel = q[2]; k->cl = std::clamp((int)ANum(q, 3, 1), 1, 9999); } }
        else if (q[0] == "mano" && q.size() > 3 && q[1].size() == 1) { if (Camara* k = Busca(q[1][0])) if (BuscaCampo(q[2])) k->mano[q[2]] = q[3]; }
        else if (q[0] == "directo" || q[0] == "enviado" || q[0] == "singuardar") {
            Look l;
            if (i + 1 >= f.size() || !LeeLook(f, ++i, l) || l.nodos.empty()) continue;
            if (q[0] == "singuardar") { if (pr.Busca(ATexto(q, 1))) perdido[q[1]] = l; }
            else if (c) (q[0] == "directo" ? c->look : c->enviado) = l;
        } else if (q[0] == "encurso") {
            Clip k;
            if (!LeeClip(f, i, k) || pr.Busca(k.id)) continue;
            if (k.sinVideo && !k.archivo.empty()) {  // la imagen que se estaba grabando: vale si se puede abrir
                std::string e;
                const auto d = carpeta::Existe(k.archivo) ? OpenMediaFile(k.archivo, e) : nullptr;
                DecodedFrame q2;
                Grabadora::Estado v;
                v.ruta = k.archivo;
                if (d && d->Next(q2) && d->Duration() > 0) { v.fps = d->Fps(); v.cuadros = std::lround(d->Duration() * d->Fps()); v.tc = k.D("tc"); }
                TerminaVideo(k, v);
            }
            nuevos.push_back(k);
        }
    }
    for (const auto& k : nuevos) dichos += (dichos.empty() ? "" : " y ") + k.Nombre();
    if (nuevos.empty()) return "";
    const std::string hasta = nuevos[0].D("tco");
    const bool corto = pr.cortoSeg > 0 && nuevos[0].falso;
    pr.clips.insert(pr.clips.begin(), nuevos.begin(), nuevos.end());
    if (!nuevos[0].ensayo) CierraToma(!corto);
    return dichos + ": se estaba grabando al cerrarse el programa. En la biblioteca hasta " + hasta;
}

// ------------------------------------------------------------------ cámaras
Camara* Motor::Busca(char id) {
    for (auto& c : cams) if (c.id == id) return &c;
    for (auto& c : refs) if (c.id == id) return &c;
    return nullptr;
}
Camara& Motor::Cam(char id) { Camara* c = Busca(id); return c ? *c : cams[0]; }
Camara* Motor::AnadeCamara() {
    if ((int)cams.size() >= kMaxCams) return nullptr;
    Camara c;
    while (Busca(c.id)) ++c.id;
    if (PorLetra(c.id)) for (char l = 'A'; l <= 'Z' && !c.letra; ++l) if (!PorLetra(l)) c.letra = l;  // la de su hueco la lleva otra
    c.look = c.enviado = pr.looks[0];
    const auto l = Libres(false, "");
    size_t i = 0;
    while (i < cams.size() && cams[i].id < c.id) ++i;
    cams.insert(cams.begin() + i, c);
    CuidaLetras();
    if (!l.empty()) PonEntrada(cams[i], l[0].first, true);
    return &cams[i];
}
void Motor::QuitaCamara(char id) {
    if (cams.size() < 2) return;
    for (size_t i = 0; i < cams.size(); ++i)
        if (cams[i].id == id) {
            Graba(false, id);
            if (!cams[i].play.empty()) VuelveADirecto();
            cams[i].vivo.Cierra();
            cams[i].clip.Cierra();
            cams.erase(cams.begin() + i);
            CuidaLetras();
            return;
        }
}
Look Motor::LookDe(const Camara& c) const {
    if (c.play.empty()) return c.look;
    auto b = borrador.find(c.play);
    if (b != borrador.end()) return b->second;
    for (const auto& k : pr.clips)
        if (k.id == c.play) return k.look;
    return c.look;
}
void Motor::PonLook(Camara& c, const Look& l) {
    if (c.play.empty()) {
        c.look = l;
        if (!c.privado) c.enviado = l;
    } else borrador[c.play] = l;
}
Look Motor::LookDeClip(const std::string& id) const {
    const auto b = borrador.find(id);
    if (b != borrador.end()) return b->second;
    for (const auto& k : pr.clips) if (k.id == id) return k.look;
    return Look();
}
void Motor::CopiaNodoDe(Camara& c, int i) {  // la marca va en el propio look, sin que cuente como un cambio
    if (c.play.empty()) {
        nodoCopiado = CopiaNodo(c.look, i);
        if (nodoCopiado.hay && c.enviado.nodos.size() == c.look.nodos.size() && c.enviado.nodos[i].t == nodoCopiado.n.t) c.enviado.nodos[i].copia = nodoCopiado.n.copia;
    } else if (const auto b = borrador.find(c.play); b != borrador.end()) nodoCopiado = CopiaNodo(b->second, i);
    else if (Clip* k = pr.Busca(c.play)) nodoCopiado = CopiaNodo(k->look, i);
}
std::string Motor::PegaNodoEn(const std::vector<std::string>& ids, QueNodo que) {
    int hechos = 0, estaban = 0, sin = 0, otro = 0;
    for (const auto& id : ids) {
        if (!pr.Busca(id)) continue;
        Look l = LookDeClip(id);
        const int i = NodoCopia(l, nodoCopiado.n.copia);
        if (que == Pega) {
            const Pegado p = PegaNodo(l, nodoCopiado);
            if (p == Pegado::Estaba) { ++estaban; continue; }
            if (p == Pegado::SinSalida) { ++sin; continue; }
            otro += l.Aces() != nodoCopiado.aces;
        } else {
            if (i < 0) continue;
            NodoColor& n = l.nodos[i];
            if (que == Quita) l.nodos.erase(l.nodos.begin() + i);
            else if (IgualNodo(n, nodoCopiado.n)) continue;
            else { n.g = nodoCopiado.n.g; n.c = nodoCopiado.n.c; n.nombre = nodoCopiado.n.nombre; n.apagado = nodoCopiado.n.apagado; }
        }
        PonLookClip(id, l);
        ++hechos;
    }
    auto clips = [](int n) { return n == 1 ? std::string("1 clip") : std::to_string(n) + " clips"; };
    std::string r = que == Pega ? "Nodo pegado en " + clips(hechos) : que == Cambia ? "Nodo cambiado en " + clips(hechos) : "Nodo quitado de " + clips(hechos);
    if (estaban) r += estaban == 1 ? ". 1 ya lo tenía" : ". " + std::to_string(estaban) + " ya lo tenían";
    if (sin) r += ". " + clips(sin) + " sin salida " + nodoCopiado.clase;
    if (otro) r += ". En " + clips(otro) + " con otro pipeline no se verá igual";
    return r;
}
void Motor::PonLookClip(const std::string& id, const Look& l) {
    for (auto* v : {&cams, &refs}) for (auto& c : *v)
        if (c.play == id) { borrador[id] = l; return; }
    if (Clip* k = pr.Busca(id)) { k->look = l; k->modificado = true; }
}

std::string Motor::CarpetaDia() const {
    auto d = pr.claqueta.find("d");
    const std::string dia = d == pr.claqueta.end() ? "" : carpeta::Sano(d->second);
    return CarpetaClips() + (dia.empty() ? "" : "/Día " + dia);
}
bool Motor::Captura(const Camara& c, std::string& archivo, std::string& err) {
    const Look l = LookDe(c);
    std::string sal = l.salidas[0];  // en un JPG va la SDR, si hay
    for (const auto& q : l.salidas) if (SalidaCorta(NodoDeSalida(l, q)).find("HDR") == std::string::npos) { sal = q; break; }
    const auto ps = c.vista == 2 ? std::vector<PasoColor>() : PasosDe(l, sal, c.vista, [&](const std::string& n) { return LutId(n); });
    if (!Dispon(ps, err)) return false;
    const Zona zona = pr.menuFotos ? Zona() : ZonaMarcada(c.N());
    auto im = std::make_shared<Imagen8>();
    {
        std::lock_guard<std::mutex> lk(gpu);
        const int r = Cruda(c.N(), !c.play.empty());
        const Senal& s = c.play.empty() ? c.vivo : c.clip;
        if (!version_[r] || !s.Hay()) { err = "no hay imagen"; return false; }
        int w = 0, h = 0;
        ImagenF v;
        comp_->InputSize(r, w, h);
        void* t = comp_->AcquireInputTexture(r);
        const bool ok = color_->Procesa(t, w, h, ps, kCaptura, err);
        comp_->ReleaseTexture(t);
        if (!ok || !color_->Lee(kCaptura, v.rgb, v.w, v.h)) { if (err.empty()) err = "la GPU no la ha devuelto"; return false; }
        color_->Libera(kCaptura);
        Recorta(v, zona);
        *im = A8(v);
    }
    auto clq = [&](const char* k) { auto i = pr.claqueta.find(k); return i == pr.claqueta.end() ? std::string() : i->second; };
    char hora[32];
    const std::time_t ya = std::time(nullptr);
    std::strftime(hora, sizeof(hora), "%H%M%S", std::localtime(&ya));
    std::string n = c.play.empty() ? "" : pr.NombreDe(c.play);
    if (n.empty()) { n = std::string(1, c.L()); for (const char* k : {"sc", "sh", "tk"}) if (!clq(k).empty()) n += "_" + clq(k); }
    const std::string dia = carpeta::Sano(clq("d")), sub = "Capturas" + (dia.empty() ? "" : "/Día " + dia), dir = carpeta::En(sub);
    carpeta::CreaTodas(dir);
    if (!carpeta::EsCarpeta(dir)) { err = "no se puede escribir en " + dir; return false; }
    std::string ruta = carpeta::Libre(dir, carpeta::Sano(n + "_" + hora), ".jpg");
    if (ruta == ultimaCaptura_) ruta = carpeta::Libre(dir, carpeta::Sano(n + "_" + hora + "b"), ".jpg");  // la de este mismo segundo aún se está escribiendo
    ultimaCaptura_ = ruta;
    archivo = sub + ruta.substr(dir.size());
    capturas_.erase(std::remove_if(capturas_.begin(), capturas_.end(), [](std::future<void>& f) { return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }), capturas_.end());
    capturas_.push_back(std::async(std::launch::async, [im, ruta] { EscribeSeguro(ruta, Jpg(*im)); }));
    return true;
}
std::string Motor::CarpetaClips() const { return pr.grabarEn.empty() ? carpeta::En("Clips") : pr.grabarEn; }
double Motor::MbS(int codec, double fps) {  // los que da Apple para 1920 × 1080 a 25, en megabits
    static const double mb[] = {0, 38, 85, 122, 184};
    return mb[std::clamp(codec, 0, 4)] / 8 * fps / 25;
}
void Motor::MideDisco() {
    const std::string dir = CarpetaClips();
    if (dir != dirMedida_) { dirMedida_ = dir; libreDisco = -1; tDisco_ = -99; mide_.reset(); }  // la del otro disco ya no vale
    if (mide_) { if (mide_->fin) { libreDisco = mide_->libre; tDisco_ = Ahora(); mide_.reset(); } return; }
    if (Ahora() - tDisco_ <= cadaDisco) return;
    mide_ = std::make_shared<Medida>();
    std::thread([q = mide_, dir] { q->libre = (double)carpeta::Queda(dir); q->fin = true; }).detach();
}
double Motor::MinutosDisco() {
    double mb = 0;
    for (auto& c : cams) {
        if (!pr.codec || !c.vivo.sdi || !c.vivo.cap) continue;
        const double fps = c.vivo.cap->GetStatus().fps;
        int w = 0, h = 0;
        if (!TamanoEntrada(c.N(), w, h) || w < 2) { w = 1920; h = 1080; }
        mb += MbS(pr.codec, fps > 1 ? fps : 25) * w * h / (1920. * 1080);
    }
    if (mb <= 0) return -1;
    MideDisco();
    return libreDisco < 0 ? -1 : libreDisco / 1e6 / mb / 60;
}
void Motor::Ensaya() {
    if (grabando) { if (ensayo) Graba(false); return; }
    ensayo = true;
    Graba(true);
}
void Motor::Graba(bool si, char solo, bool trigger) {
    if (si && ensayo && grabando) Graba(false);  // empieza una buena: el ensayo se queda hasta aquí
    std::vector<Camara*> v;
    for (auto& c : cams) if (c.rec != si && (!solo || c.id == solo)) v.push_back(&c);
    if (v.empty()) return;
    if (si) {
        if (EnPlayback()) VuelveADirecto();  // si la cámara graba durante el playback, vuelve a directo
        const auto ya = std::chrono::steady_clock::now();
        if (!grabando) {
            t0_ = ya;
            idGrab_ = std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
            grabIn = -1;
            grabMarcas.clear();
            buenos_.clear();
        }
        for (Camara* c : v) {
            c->video.reset();
            if (!c->vivo.sdi || !c->graba || !pr.codec) continue;
            const std::string dir = CarpetaDia();
            if (libreDisco >= 0 && libreDisco < 5e9) error = "Quedan menos de 5 GB en el disco donde se graba";
            const bool red = trigger && c->recDe == Camara::Red_;
            c->video = c->graba->Empieza(dir, std::string(1, c->L()), pr.codec - 1, trigger && !red && !c->recLeido, red ? std::min(3., c->er.hace + c->er.margen) : ensayo ? 3 : trigger && c->recLeido ? .5 : 0);  // al acabar, el archivo toma el nombre del clip
            if (!grabando) t0_ = std::min(t0_, ya - std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(Ver(*c->video).hace)));  // cuenta desde su primer cuadro
        }
        for (Camara* c : v) {
            int fps;
            c->tcIni = c->vivo.Tc(fps);
            MiraReel(*c);
            bool suyo = false;
            c->nomIni = Proximo(*c, &suyo);
            if (!suyo) c->nomIni.clear();
            c->posIni = c->vivo.rep ? c->vivo.rep->Position() : 0;
            c->recEn = std::max(0.0, std::chrono::duration<double>(ya - t0_).count() - (c->video ? Ver(*c->video).hace : 0));
            c->rec = true;
            c->tRec = Ahora();
            c->porTrigger = trigger;
            c->porRed = trigger && c->recDe == Camara::Red_;
            c->avisoRed = false;
            c->datoRec = SignalData();
            c->sinDato = Ahora();
        }
        grabando = guardaYa = true;
        return;
    }
    std::vector<Clip> nuevos;
    std::vector<std::string> bien, cortos;  // para el aviso
    const size_t antes = buenos_.size();
    for (Camara* c : v) {
        bool corto;
        if (c->video && c->graba) c->graba->Para(c->porTrigger && !c->porRed);
        Clip k = HazClip(*c, corto);
        if (ensayo) corto = false;
        for (bool libre = false; !libre;) { libre = true; for (const auto& x : nuevos) if (x.id == k.id) { k.nombre = k.Nombre(); k.id += "~"; libre = false; } }
        nuevos.push_back(k);
        (corto ? cortos : bien).push_back(k.Nombre());
        if (!corto && !ensayo) buenos_.push_back(k.id);
        NombrePartido p;  // el siguiente sigue a este
        if (!ensayo && ParteNombre(k.Nombre(), p)) { c->reel = p.reel; c->cl = std::min(9999, atoi(p.clip.c_str() + 1) + 1); }
        else if (!ensayo) c->cl = std::min(9999, c->cl + 1);
        if (c->video) { cerrando_.push_back({nuevos.back().id, c->video}); c->video.reset(); }
        c->rec = c->porTrigger = c->porRed = false;
    }
    grabando = std::any_of(cams.begin(), cams.end(), [](const Camara& c) { return c.rec; });
    guardaYa = true;
    for (size_t i = 0; i < nuevos.size(); ++i) {
        Clip& k = nuevos[i];
        const Camara* c = v[i];
        std::lock_guard<std::mutex> lk(gpu);
        void* t = c && version_[c->N()] ? comp_->AcquireInputTexture(c->N()) : nullptr;
        if (!t) continue;
        int w = 0, h = 0;
        comp_->InputSize(c->N(), w, h);
        std::string e;
        k.mini = kMiniCruda + sigMini_++;
        k.miniW = h > 0 ? std::clamp(90 * w / h, 60, 240) : 160;
        color_->Procesa(t, k.miniW, 90, {}, k.mini, e);
        comp_->ReleaseTexture(t);
        std::vector<float> v;
        if (!color_->Lee(k.mini, v, w, h)) continue;
        std::string d = "PXMINI " + std::to_string(w) + " " + std::to_string(h) + "\n";  // 16 bits por canal, de -0,1 a 1,2
        for (float x : v) { const unsigned q = (unsigned)std::lround(std::clamp((x + .1f) / 1.3f, 0.f, 1.f) * 65535); d += (char)(q & 255); d += (char)(q >> 8); }
        k.miniDe = k.id + ".mini";
        archivos.push_back({carpeta::En("Miniaturas/") + k.miniDe, d});
    }
    pr.clips.insert(pr.clips.begin(), nuevos.begin(), nuevos.end());
    auto lista = [](const std::vector<std::string>& l) { std::string t; for (size_t i = 0; i < l.size(); ++i) t += (i ? i + 1 == l.size() ? " y " : ", " : "") + l[i]; return t; };
    aviso = bien.empty() ? "" : lista(bien) + " en la biblioteca";
    if (!cortos.empty()) aviso += (bien.empty() ? "" : ". ") + lista(cortos) + (pr.cortoEs == 0 ? ": clip corto, marcado como falso" : ": clip corto, marcado como claqueta");
    if (grabando) return;  // la toma se cierra cuando para la última
    if (ensayo) { ensayo = false; aviso = lista(bien) + (bien.size() > 1 ? ": ensayos" : ": ensayo") + ". La toma sigue igual"; return; }
    CierraToma(!buenos_.empty());
    if (buenos_.empty()) aviso += ". No sube la toma";
    // pasar a playback, si está puesto en Ajustes. Un clip corto no, y si mientras grababa se ha abierto otro clip, tampoco se le quita
    if (!pr.alParar || buenos_.empty() || EnPlayback()) return;
    const std::string* k = nullptr;
    auto vale = [&](const std::string& x) { const Clip* q = DeClip(x); return q && (!q->sinVideo || std::any_of(cerrando_.begin(), cerrando_.end(), [&](const Cerrando& z) { return z.clip == x; })); };
    for (size_t i = antes; i < buenos_.size() && !k; ++i) if (vale(buenos_[i])) k = &buenos_[i];  // manda la primera cámara de las que acaban de parar
    for (size_t i = antes; i-- > 0 && !k;) if (vale(buenos_[i])) k = &buenos_[i];
    if (!k) aviso += ". Sigue en directo: no se ha grabado la imagen";
    else if (cerrando_.empty()) Reproduce(*k);  // con las demás cámaras que grababan a la vez, desde el in
    else trasGrabar_ = *k;                      // en cuanto estén los vídeos en el disco
}
// El clip, cuando su vídeo ya está cerrado: su nombre, su duración y su timecode de verdad
void Motor::TerminaVideo(Clip& k, const Grabadora::Estado& e) {
    if (e.cuadros < 1 || e.fps < 1) { k.archivo.clear(); k.sinVideo = true; k.propio = false; return; }
    const size_t p = e.ruta.find_last_of("/\\");
    const std::string dir = e.ruta.substr(0, p), nombre = carpeta::Sano(k.Nombre());
    k.archivo = e.ruta;
    if (e.ruta != dir + "/" + nombre + ".mov") { const std::string n = carpeta::Libre(dir, nombre, ".mov"); if (carpeta::Mueve(e.ruta, n)) k.archivo = n; }
    k.sinVideo = false;
    k.propio = true;
    k.in = 0;
    k.out = e.cuadros / e.fps;
    k.d["dur"] = std::to_string(std::lround(k.out)) + " s";
    if (e.tc.size() == 11 && e.tc.find('-') == std::string::npos) k.d["tc"] = e.tc;
    if (!k.D("tc").empty()) k.d["tco"] = TcMas(k.D("tc"), (long)e.cuadros, k.fpsTc);
    if (k.desde >= 0) k.desde = std::min(k.desde, k.out);
    for (auto& x : k.marcas) x.t = std::min(x.t, k.out);
}
void Motor::SigueGrabando() {
    for (size_t i = 0; i < cerrando_.size();) {
        const Grabadora::Estado e = Ver(*cerrando_[i].g);
        if (!e.fin) { ++i; continue; }
        const std::string id = cerrando_[i].clip;
        cerrando_.erase(cerrando_.begin() + i);
        Clip* k = pr.Busca(id);
        if (k) TerminaVideo(*k, e);
        const std::string n = pr.NombreDe(id);
        if (!e.error.empty()) error = n + (e.cuadros ? ": la imagen se ha grabado solo en parte. " : ": no se ha podido grabar la imagen. ") + e.error;
        else if (e.perdidos) error = n + ": le faltan " + std::to_string(e.perdidos) + (e.perdidos == 1 ? " cuadro" : " cuadros");
        guardaYa = true;
    }
    if (trasGrabar_.empty() || !cerrando_.empty()) return;
    const std::string id = trasGrabar_;
    trasGrabar_.clear();
    if (!grabando && !EnPlayback()) { const Clip* k = DeClip(id); if (k && !k->sinVideo) Reproduce(id); }
}
void Motor::CierraToma(bool buena) {
    pr.claqueta["com"].clear();  // el comentario es de esa toma
    std::string& tk = pr.claqueta["tk"];
    if (buena && !tk.empty() && tk.find_first_not_of("0123456789") == std::string::npos) tk = std::to_string(atoi(tk.c_str()) + 1);  // un texto (SRS) no sube
}
// El clip de una cámara tal como quedaría si parara ahora
Clip Motor::HazClip(const Camara& c, bool& corto) const {
    const Grabadora::Estado ve = c.video ? Ver(*c.video) : Grabadora::Estado();
    const double seg = ve.dura > 0 ? ve.dura : Grabado() - c.recEn;  // tiempo real, no timecode
    SignalData dato = ve.datos;
    if (dato.clip.empty()) dato.clip = c.datoRec.clip;
    dato.d.insert(c.datoRec.d.begin(), c.datoRec.d.end());  // y lo que la señal no diga y la cámara haya contado por red
    corto = pr.cortoSeg > 0 && seg < pr.cortoSeg;
    auto clq = [&](const std::string& k) { auto i = pr.claqueta.find(k); return i == pr.claqueta.end() ? std::string() : i->second; };
    // El nombre que le pone la cámara, si lo manda. Uno repetido es que no ha cambiado: no vale. Si no lo manda, el que tocaba al empezar
    // (cuando se lee en la imagen, el siguiente al que se veía) o el que se compone aquí, con lo que haya escrito el DIT hasta ahora
    std::string n = Compone(c);
    const std::string& suyo = dato.clip;
    if (!suyo.empty() && ((suyo[0] >= 'A' && suyo[0] <= 'Z') || suyo[0] == '_') && std::none_of(pr.clips.begin(), pr.clips.end(), [&](const Clip& x) { return x.Nombre() == suyo; })) n = suyo;
    else if (!c.nomIni.empty()) n = c.nomIni;
    if (ensayo) {
        int e = 1;
        auto llamado = [&] { char b[24]; snprintf(b, sizeof(b), "%c_ENSAYO%02d", c.L(), e); return std::string(b); };
        while (std::any_of(pr.clips.begin(), pr.clips.end(), [&](const Clip& x) { return x.Nombre() == llamado(); })) ++e;
        n = llamado();
    }
    Clip k;
    k.id = pr.IdLibre(n);
    if (k.id != n) k.nombre = n;
    k.ensayo = ensayo;
    k.zona = c.zona;
    int fps;
    c.vivo.Tc(fps);
    k.fpsTc = fps;
    k.look = c.look;
    k.archivo = c.video ? ve.ruta : c.vivo.sdi ? "" : c.vivo.ruta;
    k.sinVideo = c.vivo.sdi;  // hasta que el vídeo esté cerrado en el disco (TerminaVideo)
    k.propio = c.video != nullptr;
    k.full = c.vivo.sdi && c.entra == "Full";
    k.in = c.posIni;
    k.out = c.posIni + seg;
    const double largo = c.vivo.rep && !c.vivo.rep->IsStill() ? c.vivo.rep->Duration() : 0;
    const bool vuelta = largo > 0 && k.out > largo;  // el vídeo que hace de cámara va en bucle: si ha dado la vuelta, el clip es el vídeo entero
    if (vuelta) { k.in = 0; k.out = largo; }
    const std::string tcIni = vuelta ? TcMas(c.tcIni, -std::lround(c.posIni * fps), fps) : c.tcIni;
    auto en = [&](double x) { return vuelta ? std::fmod(c.posIni + x, largo) : x; };  // dónde queda en el clip algo marcado mientras se grababa
    if (c.vivo.rep && c.vivo.rep->IsStill()) k.in = k.out = 0;
    const double dur = c.vivo.rep && !c.vivo.rep->IsStill() ? k.out - k.in : seg;
    k.grab = idGrab_;  // grabados a la vez: se reproducen juntos aunque los timecodes no cuadren
    k.grabEn = c.recEn;
    k.grabSeg = seg;
    const double q = grabIn - c.recEn;  // los inicios y las marcas cuentan desde que arrancó la primera cámara
    if (grabIn >= 0 && q >= 0 && en(q) < dur) k.desde = en(q);
    for (double x : grabMarcas) if (x >= c.recEn && en(x - c.recEn) < dur) k.marcas.push_back({en(x - c.recEn)});
    std::sort(k.marcas.begin(), k.marcas.end(), [](const Marca& a, const Marca& b) { return a.t < b.t; });
    NombrePartido np;
    const bool partido = ParteNombre(n, np);
    k.d = {{"cam", std::string(1, c.L())}, {"reel", ensayo ? "" : partido ? np.reel : c.reel}, {"cnum", ensayo ? "" : partido ? np.clip : ClipNum(c.cl)}, {"tc", tcIni}, {"tco", TcMas(tcIni, std::max(1L, std::lround(dur * fps)), fps)},
           {"dur", std::to_string(std::lround(dur)) + " s"}, {"ei", c.ei}, {"mod", c.modelo}};
    k.d["curva"] = c.curva;
    k.d["pfps"] = ConComa(fps, 0);
    k.d["fgrab"] = Fecha();
    if (c.w > 0) k.d["res"] = std::to_string(c.w) + " × " + std::to_string(c.h);
    if (c.vivo.cap) {
        const CaptureStatus s = c.vivo.cap->GetStatus();
        k.d["codec"] = s.note;
        if (s.fps > 1) k.d["pfps"] = std::fabs(s.fps - std::round(s.fps)) < .004 ? ConComa(s.fps, 0) : ConComa(s.fps, 2);
    }
    for (const auto& x : c.mano) k.d[x.first] = x.second;
    for (const auto& x : dato.d) if (x.first == "lutcam" || BuscaCampo(x.first)) k.d[x.first] = x.second;  // lo que dice la cámara manda sobre lo puesto a mano
    for (const auto& x : pr.claqueta) if (x.first.compare(0, 4, "filt")) k.d[x.first] = x.second;
    k.d["filt"] = clq(std::string("filt") + c.id);  // los filtros van por cámara
    if (ensayo) k.d["tk"] = "Ensayo";
    else if (corto) {
        k.falso = pr.cortoEs == 0;
        k.etiqueta = pr.cortoEs == 0 ? 0 : 6;
        if (!k.falso) {  // claqueta de una serie: su regla
            for (const char* q : {"sc", "sh"}) if (pr.reglaClaqueta.escena != 2) k.d[q] = pr.reglaClaqueta.escena ? "" : "—";
            if (pr.reglaClaqueta.toma != 2) k.d["tk"] = pr.reglaClaqueta.toma ? "" : "—";
        }
    }
    return k;
}

// ------------------------------------------------------------------ tomas de la tarjeta
void Motor::AnadeToma(std::unique_ptr<IConnector> c) {
    Toma t;
    t.id = c->Id();
    t.info = c->Query();
    t.con = std::move(c);
    tomas.push_back(std::move(t));
}
void Motor::BuscaTarjetas() {
    ConnectorList l;
    driverBmd = EnumerateDeckLink(l);
    driverAja = EnumerateAja(l);
    for (auto& c : l) AnadeToma(std::move(c));
}
Toma* Motor::BuscaToma(const std::string& id) {
    for (auto& t : tomas) if (t.id == id) return &t;
    return nullptr;
}
std::string Motor::QuienUsa(const std::string& id) const {
    for (const auto& c : cams) if (c.vivo.sdi && c.vivo.ruta == id) return std::string("cámara ") + c.L();
    for (const auto& s : salidas) if (s.toma == id) return s.nombre;
    for (const auto& t : tomas) if (t.id == id && (t.info.busyCapture || t.info.busyPlayback)) return "otro programa";
    return "";
}
std::vector<std::pair<std::string, std::string>> Motor::Libres(bool salida, const std::string& propia) const {
    std::vector<std::pair<std::string, std::string>> r;
    for (const auto& t : tomas) {
        if (!(salida ? t.info.hasOutput : t.info.hasInput)) continue;
        if (t.id == propia || (t.info.active && QuienUsa(t.id).empty())) r.push_back({t.id, t.info.name});
    }
    return r;
}
bool Motor::PonEntrada(Camara& c, const std::string& ruta, bool sdi) {
    if (!sdi) { const bool ok = c.vivo.Abre(ruta); c.graba.reset(); return ok; }
    c.vivo.Cierra();
    c.vivo.ruta = ruta;
    c.vivo.sdi = true;
    c.vivo.reintento = 0;
    Toma* t = BuscaToma(ruta);
    if (!t) { c.vivo.error = "la tarjeta no está conectada"; return false; }
    c.vivo.tCuadro = c.vivo.sinSenal = Ahora();
    if (c.vivo.AbreToma(*t, c.N())) {
        if (!c.graba) c.graba = std::make_shared<Grabadora>();
        c.graba->Escucha(c.vivo.cap);
        return true;
    }
    c.vivo.reintento = Ahora() + 5;
    return false;
}

// Abre las tomas elegidas y vuelve a abrir las que se quedan colgadas (por ejemplo, si otro programa acaba de soltarla)
void Motor::Vigila() {
    const double t = Ahora();
    if (t - tInfo_ > 1) { tInfo_ = t; for (auto& x : tomas) x.info = x.con->Query(); }
    for (auto& c : cams) {
        Senal& s = c.vivo;
        if (!s.sdi) continue;
        Toma* q = BuscaToma(s.ruta);
        if (!q) { if (s.error.empty()) s.error = "la tarjeta no está conectada"; continue; }
        if (!s.cap) {
            if (t >= s.reintento) PonEntrada(c, std::string(s.ruta), true);
            continue;
        }
        const CaptureStatus st = s.cap->GetStatus();
        if (st.callbacks != s.llamadas) { s.llamadas = st.callbacks; s.tCuadro = t; }
        if (st.signal) s.sinSenal = t;
        const bool parada = t - s.tCuadro > 2, atascada = t - s.sinSenal > 3 && q->info.signalKnown && q->info.signalLocked;
        if ((parada || atascada) && t - s.reabierta > 5) { PonEntrada(c, std::string(s.ruta), true); s.reabierta = t; }
    }
}

// ------------------------------------------------------------------ salidas
Salida& Motor::AnadeSalida() {
    Salida s;
    s.uid = sigUid_++;
    for (int k = 1; ; ++k) {
        s.nombre = "Monitor " + std::to_string(k);
        if (std::none_of(salidas.begin(), salidas.end(), [&](const Salida& x) { return x.nombre == s.nombre; })) break;
    }
    if (!cfg.layouts.empty()) s.layout = cfg.layouts[0].name;
    salidas.push_back(s);
    return salidas.back();
}
void Motor::QuitaSalida(int i) {
    if (i < 0 || i >= (int)salidas.size()) return;
    Para(salidas[i]);
    if (salidas[i].ventana >= 0) plat::ExtWindowClose(salidas[i].ventana);
    salidas.erase(salidas.begin() + i);
}
std::string Motor::ModoAuto() const {
    for (const auto& c : cams)
        if (c.vivo.cap) {
            const CaptureStatus s = c.vivo.cap->GetStatus();
            if (s.signal && !s.modeKey.empty()) return s.modeKey;
        }
    return "1080p25";
}
void Motor::Para(Salida& s) {
    if (!s.out) return;
    s.out->Stop();  // espera a que termine el último cuadro: nunca con 'gpu' cogido
    s.out->Drop();
    s.out = nullptr;
    std::lock_guard<std::mutex> lk(gpu);
    comp_->DropOutput(s.uid);
    ema_.erase(s.uid);
}
void Motor::Arranca(Salida& s) {
    Para(s);
    s.error.clear();
    s.nota.clear();
    s.modo.clear();
    if (s.toma.empty()) return;
    Toma* t = BuscaToma(s.toma);
    if (!t) { s.error = "la tarjeta no está conectada"; return; }
    std::string modo = s.formato == "auto" ? ModoAuto() : s.formato;
    VideoMode m;
    if (!t->con->OutputMode(modo, m)) {
        const std::string hd = HdEquivalentKey(modo), por = t->con->OutputModeWhyNot(modo);
        if (hd == modo || !t->con->OutputMode(hd, m)) { s.error = por.empty() ? "esta toma no admite " + modo : por; return; }
        s.nota = "No puede sacar " + modo + ": sale en " + hd + (por.empty() ? "" : ". " + por);
        modo = hd;
    }
    {
        std::lock_guard<std::mutex> lk(gpu);
        comp_->SelectOutput(s.uid);
        if (!comp_->SetOutputSize(m.w, m.h, true, s.error)) return;
    }
    s.w = m.w;
    s.h = m.h;
    if (s.cola == 2) scopesLo_ = false;  // salida nueva: se vuelve a probar con los scopes en alta resolución
    Publica();
    s.out = t->con->CreatePlayout();
    const int uid = s.uid;
    std::string e;
    if (!s.out || !s.out->Start(modo, s.cola, true, [this, uid](uint8_t* d, int f) { DibujaSalida(uid, d, f); }, e)) {
        if (s.out) { s.out->Stop(); s.out->Drop(); }
        s.out = nullptr;
        s.error = e.empty() ? "esta toma no puede sacar señal" : e;
        return;
    }
    s.modo = modo;
    s.t0 = Ahora();
    s.base = ~0ull;
    s.tarde.clear();
}
// Si la tarjeta pierde cuadros de forma repetida, primero bajan los scopes a resolución normal y luego se añade un cuadro de cola
void Motor::Latencia(Salida& s) {
    const double t = Ahora();
    if (!s.out || t - s.t0 < 3) return;
    const uint64_t malos = s.out->Late() + s.out->Dropped();
    if (s.base == ~0ull || malos < s.base) { s.base = malos; return; }
    if (malos == s.base) return;
    s.base = malos;
    s.tarde.push_back(t);
    s.tarde.erase(std::remove_if(s.tarde.begin(), s.tarde.end(), [&](double x) { return t - x > 10; }), s.tarde.end());
    if (s.tarde.size() < 3) return;
    s.tarde.clear();
    if (!scopesLo_) { scopesLo_ = true; return; }
    if (s.cola < 6) { ++s.cola; s.reinicia = true; }
}
void Motor::TamanoLayout(const std::string& layout, int& w, int& h) const {
    w = 1920;
    h = 1080;
    for (const auto& s : salidas)
        if (s.layout == layout && s.out) { w = s.w; h = s.h; return; }
    for (const auto& s : salidas)
        if (s.layout == layout && s.toma.empty() && s.ventana >= 0) { int a = 0, b = 0; plat::ExtWindowSize(s.ventana, a, b); if (a > 63 && b > 63) { w = a; h = b; } return; }
}
LayoutConfig* Motor::Layout(const std::string& n) {
    for (auto& l : cfg.layouts) if (l.name == n) return &l;
    return nullptr;
}

// ------------------------------------------------------------------ la foto: lo que hay que enseñar
Motor::Foto::~Foto() {
    for (auto& c : cams)
        for (auto* k : c.cap) if (k) k->Drop();
}
std::shared_ptr<const Motor::Foto> Motor::LaFoto() { std::lock_guard<std::mutex> l(mFoto_); return foto_; }

// Todas las transformaciones compiladas. Las que falten se preparan en otro hilo: la imagen sigue como estaba mientras tanto.
bool Motor::Preparados(const std::vector<PasoColor>& ps) {
    bool ok = true;
    for (const auto& p : ps) {
        if (p.tipo != PasoColor::Transforma || color_->Lista(p.id)) continue;
        if (prueba) { std::string e; color_->Prepara(p.id, e); continue; }
        ok = false;
        std::lock_guard<std::mutex> l(mPide_);
        if (!pidiendo_.insert(p.id).second) continue;
        hilos_.emplace_back([this, id = p.id] { std::string e; color_->Prepara(id, e); std::lock_guard<std::mutex> q(mPide_); pidiendo_.erase(id); });
    }
    return ok;
}
bool Motor::Fotografia(const Look& l, FotoLook& f) {
    bool listo = true;
    for (int i = 0; i < std::min(4, (int)l.salidas.size()); ++i) {
        const NodoColor* n = NodoDeSalida(l, l.salidas[i]);
        f.rangos.push_back(SalidaCorta(n));
        f.rec2020.push_back(n && Hdr2020(n->nombre));
        for (int v = 0; v < 2; ++v) {
            auto ps = PasosDe(l, l.salidas[i], v, [&](const std::string& q) { return LutId(q); });
            listo = Preparados(ps) && listo;
            f.conv[v].push_back(std::any_of(ps.begin(), ps.end(), [](const PasoColor& p) { return p.tipo == PasoColor::Lut || (p.tipo == PasoColor::Transforma && p.id.compare(0, 4, "odt/") == 0); }));
            f.clave[v].push_back(Clave(ps));
            f.pasos[v].push_back(std::move(ps));
        }
    }
    return listo;
}
void Motor::Publica() {
    auto f = std::make_shared<Foto>();
    const auto antes = LaFoto();
    preparando = false;
    const bool haydirecto = std::any_of(salidas.begin(), salidas.end(), [](const Salida& s) { return s.directo; });
    for (auto* lista : {&cams, &refs})
        for (auto& c : *lista) {
            FotoCam k;
            const bool ref = EsRef(c.id);
            k.n = c.N();
            k.vista = c.vista;
            k.con = c.cortina && c.con && c.con != c.id && Busca(c.con) ? NumDe(c.con) : -1;
            k.corte = c.corte;
            k.cortePos = (float)c.cortePos;
            k.play = !c.play.empty();
            k.full = c.entra == "Full";
            if (k.play) if (const Clip* cl = DeClip(c.play)) k.fullClip = cl->full;
            k.in = c.Entrada();
            Senal* s[2] = {&c.vivo, &c.clip};
            const Clip* cl = k.play ? DeClip(c.play) : nullptr;
            const Transporte* t = k.play ? Tr(ref ? c.id : 0) : nullptr;
            bool dentro = true;  // si sus clips no duran lo mismo, el que no tiene imagen en ese momento no enseña nada
            if (t) for (const auto& p : t->p) if (p.cam == c.id) dentro = t->t > p.ini - .5 && t->t < p.ini + p.dur + .5;
            for (int i = 0; i < 2; ++i) {
                if (i ? !k.play || !dentro : ref) continue;
                if (s[i]->cap) { s[i]->cap->Retain(); k.cap[i] = s[i]->cap; }
                else k.carta[i] = s[i]->ruta.empty() && !s[i]->sdi && (!i || (cl && cl->archivo.empty()));
                k.serie[i] = s[i]->serie;
                k.variante[i] = (i && cl ? cl->Cam() - 'A' : k.n) & 1;
            }
            k.zona[0] = c.zona;
            if (cl) k.zona[1] = ZonaMarcada(c.N());
            bool listo = Fotografia(LookDe(c), k.look);
            if (haydirecto && !ref) listo = Fotografia(c.enviado, k.enviado) && listo;
            if (!ref) {
                k.pasosVivo = PasosDe(c.look, c.look.salidas[0], 0, [&](const std::string& n) { return LutId(n); });
                listo = Preparados(k.pasosVivo) && listo;
                k.claveVivo = Clave(k.pasosVivo);
            }
            if (!listo) {
                preparando = true;
                const FotoCam* a = nullptr;
                if (antes) for (const auto& q : antes->cams) if (q.n == k.n) a = &q;
                if (a) {
                    k.look = a->look;
                    k.enviado = a->enviado.pasos[0].empty() && !a->play ? a->look : a->enviado; k.pasosVivo = a->pasosVivo; k.claveVivo = a->claveVivo;  // con el color de antes hasta que el nuevo esté compilado
                } else { k.look = k.enviado = FotoLook(); k.pasosVivo.clear(); k.claveVivo.clear(); }
            }
            f->cams.push_back(std::move(k));
        }
    f->guias = pr.guias;
    f->menuPlay = pr.menuPlay;
    f->cfg.layouts = cfg.layouts;
    f->cfg.scalePresets = cfg.scalePresets;
    f->cfg.fcScales = cfg.fcScales;
    f->cfg.fcDefaultStops = cfg.fcDefaultStops;
    f->cfg.fcDefaultIre = cfg.fcDefaultIre;
    for (const auto& s : salidas) f->salidas[s.uid] = {s.layout, s.rango, std::max(1.0, atof(s.modo.size() > 5 ? s.modo.c_str() + 5 : "25")), s.directo, LutSalida(s.lut)};
    f->soloLayout = soloLayout;
    f->soloId = soloId;
    std::lock_guard<std::mutex> l(mFoto_);
    foto_ = f;
}

// ------------------------------------------------------------------ imagen (con 'gpu' cogido)
void Motor::Recibe(const Foto& f) {
    for (const auto& c : f.cams)
        for (int i = 0; i < 2; ++i) {
            if (!i && c.n >= kMaxCams) continue;  // una referencia no tiene directo
            const int r = Cruda(c.n, i);
            const int o = c.cap[i] ? c.serie[i] : c.carta[i] ? 1 + c.variante[i] : 0;
            if (origen_[r] != o) { origen_[r] = o; version_[r] = 0; seq_[r] = 0; }
            if (c.cap[i])
                seq_[r] = c.cap[i]->WithLatestFrame(seq_[r], [&](const uint8_t* d, int w, int h, int fila, bool inter, int fmt) {
                    if (comp_->UploadInput(r, d, w & ~1, h, fila, inter, fmt, i ? c.fullClip : c.full)) version_[r] = ++recibidas_;
                });
            else if (c.carta[i] && !version_[r]) {
                comp_->UploadInput(r, carta_[c.variante[i]].data(), kCartaW, kCartaH, cartaFila_, false, 2, false);
                version_[r] = ++recibidas_;
            }
        }
}
// Ranura con la imagen de una cámara, o -1 si no hay señal. Se calcula una vez por imagen aunque la usen varias capas y salidas.
int Motor::Imagen(const Foto& f, int n, int vista, const std::string& rango, Cual cual, bool cruda, bool* r2020, bool* conv) {
    const FotoCam* c = nullptr;
    for (const auto& x : f.cams) if (x.n == n) c = &x;
    if (!c) return -1;
    const bool mini = cual == Miniatura_;
    if (n >= kMaxCams) cual = Normal;
    if (conv) *conv = false;
    const int i = c->play && cual == Normal ? 1 : 0, r = Cruda(n, i);
    if (!version_[r] || (c->cap[i] && !c->cap[i]->GetStatus().signal) || (!c->cap[i] && !c->carta[i])) return -1;
    if (cual == Normal && !vista && !mini) vista = c->vista;
    if (cruda || vista >= 2) return r;
    const FotoLook& l = cual == Directo ? c->enviado : c->look;
    if (cual != Miniatura_ && l.pasos[vista].empty()) return cual == Directo ? -1 : r;
    int k = 0;
    for (int q = 0; q < (int)l.rangos.size(); ++q) if (l.rangos[q].find(rango) == 0) { k = q; break; }
    if (cual != Miniatura_) {
        if (r2020) *r2020 = l.rec2020[k];
        if (conv) *conv = l.conv[vista][k];
    }
    const auto& ps = cual == Miniatura_ ? c->pasosVivo : l.pasos[vista][k];
    const std::string clave = std::to_string(r) + "#" + std::to_string(version_[r]) + (cual == Miniatura_ ? c->claveVivo : l.clave[vista][k]);
    int d = kImagen + n * 32 + (cual == Miniatura_ ? 8 : (cual == Directo ? 16 : 0) + vista * 4 + k);
    if (cual == Directo && hecho_[d - 16] == clave) return d - 16;  // es la misma imagen que ya se ve en el monitor del DIT
    if (hecho_[d] == clave) return d;
    int w = 0, h = 0;
    comp_->InputSize(r, w, h);
    void* t = comp_->AcquireInputTexture(r);
    std::string e;
    const bool ok = color_->Procesa(t, w, h, ps, d, e);
    comp_->ReleaseTexture(t);
    if (!ok) { errorGpu_ = e; return -1; }
    comp_->SetExternalInput(d, color_->Nativa(d), w, h);
    hecho_[d] = clave;
    return d;
}
std::vector<LayerDraw> Motor::Capas(const Foto& f, const std::string& layout, const std::string& rango, int w, int h, bool hd, bool directo, bool& r2020, double guiaMin, int entera) {
    r2020 = false;
    LayoutConfig solo;                           // «=A»: esa cámara (o referencia) a toda la salida, sin layout
    if (SoloDe(layout)) { LayerConfig c; c.id = 1; c.input = NumDe(SoloDe(layout)); solo.name = layout; solo.layers = {c}; }
    std::vector<const LayoutConfig*> todos = {&solo};
    for (const auto& l : f.cfg.layouts) todos.push_back(&l);
    for (const LayoutConfig* p : todos)
        if (const LayoutConfig& l = *p; !l.name.empty() && l.name == layout) {
            auto pide = [&](int input, int vista, bool cruda, FuenteCapa& o) {
                bool conv = false;
                o.slot = Imagen(f, input, vista, rango, directo ? Directo : Normal, cruda, &r2020, &conv);
                if (o.slot < 0) return false;
                for (const auto& c : f.cams)
                    if (c.n == input) {
                        o.in = c.in; o.in.fullLevels = false;  // la ranura ya está en 0..1
                        const bool clip = c.play && !directo;
                        o.zona = c.zona[clip];
                        o.menu = entera == input ? 2 : clip ? f.menuPlay : 0;
                        if (!directo) { o.con = c.con; o.corte = c.corte; o.pos = c.cortePos; }  // el monitor del DOP no enseña comparaciones
                    }
                if (conv) o.in = EnRec709(o.in);
                return true;
            };
            return pintor_->Capas(SoloCapa(l.layers, f.soloLayout == layout ? f.soloId : 0), f.cfg, pide, w, h, hd, &f.guias, rango.find("HDR") == 0, guiaMin);
        }
    return {};
}
// Lo llama el hilo de la tarjeta para cada cuadro
void Motor::DibujaSalida(int uid, uint8_t* dst, int fila) {
    const auto f = LaFoto();
    std::lock_guard<std::mutex> lk(gpu);
    const auto t = std::chrono::steady_clock::now();
    comp_->SelectOutput(uid);
    RenderOptions o;
    std::vector<LayerDraw> ls;
    double fps = 25;
    if (f) {
        Recibe(*f);
        auto s = f->salidas.find(uid);
        if (s != f->salidas.end()) { ls = Capas(*f, s->second.layout, s->second.rango, comp_->OutputWidth(), comp_->OutputHeight(), !scopesLo_, s->second.directo, o.rec2020); fps = s->second.fps; o.lut = s->second.lut; }
    }
    comp_->Render(ls, o, dst, fila);
    double& e = ema_[uid];
    e = e * .9 + std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() * .1;
    if (e > .6 / fps) scopesLo_ = true;  // componer cuesta más de lo que cabe en un cuadro: los scopes, a resolución normal
}
void* Motor::Editor(const std::string& layout, int& w, int& h) {
    TamanoLayout(layout, w, h);
    w &= ~1;
    std::string rango = "SDR", e;
    for (const auto& s : salidas) if (s.layout == layout) { rango = s.rango; break; }
    const auto f = LaFoto();
    std::lock_guard<std::mutex> lk(gpu);
    comp_->SelectOutput(kEditor);
    if (!f || !comp_->SetOutputSize(w, h, true, e)) return nullptr;
    RenderOptions o;
    comp_->Render(Capas(*f, layout, rango, w, h, false, false, o.rec2020, 1.6 / std::clamp(escalaEditor, .05, 2.0), marcando), o, nullptr, 0);
    void* t = comp_->AcquireOutputTexture();
    if (t) prestadas_.push_back(t);
    return t;
}
bool Motor::TamanoEntrada(int n, int& w, int& h) {
    const auto f = LaFoto();
    std::lock_guard<std::mutex> lk(gpu);
    w = h = 0;
    const int r = f ? Imagen(*f, n, 0, "SDR", Normal, true) : -1;
    if (r >= 0) comp_->InputSize(r, w, h);
    return w > 0;
}
bool Motor::Muestra(int n, float u, float v, float rgb[3], float& y, bool& full) {
    const auto f = LaFoto();
    if (!f) return false;
    for (const auto& c : f->cams) {
        if (c.n != n) continue;
        const int i = c.play ? 1 : 0;
        bool ok = false;
        full = i ? c.fullClip : c.full;
        auto lee = [&](const uint8_t* p, int w, int h, int fila, bool, int fmt) { ok = SampleCodes(p, w, h, fila, fmt, std::clamp((int)(u * w), 0, w - 1), std::clamp((int)(v * h), 0, h - 1), rgb, y); };
        if (c.cap[i]) { if (c.cap[i]->GetStatus().signal) c.cap[i]->WithLatestFrame(0, lee); }
        else if (c.carta[i]) lee(carta_[c.variante[i]].data(), kCartaW, kCartaH, cartaFila_, false, 2);
        return ok;
    }
    return false;
}
InputConfig Motor::MideImagen(const LayerConfig& l) const {
    std::shared_ptr<const Foto> f;
    { std::lock_guard<std::mutex> q(mFoto_); f = foto_; }
    if (f) for (const auto& c : f->cams)
        if (c.n == l.input) {
            const int v = l.vista ? l.vista : c.vista;
            return v < 2 && !c.look.conv[v].empty() && c.look.conv[v][0] ? EnRec709(c.in) : c.in;
        }
    return InputConfig();
}
InputConfig Motor::Mide(const LayerConfig& l) const {
    if (l.fcAfterLut) return MideImagen(l);
    LayerConfig q = l;
    q.vista = 2;
    return MideImagen(q);
}
std::string Motor::NotaFc(const LayerConfig& l) {
    const InputConfig in = Mide(l);
    std::lock_guard<std::mutex> lk(gpu);
    return pintor_->NotaFc(l.input, EscalaFc(cfg, l, in), in);
}

// ------------------------------------------------------------------ lo que cuenta la señal
Aparato* Motor::PorRed(Camara& c) const { for (auto& a : c.ap) if (a.t == "cam") return &a; return nullptr; }
void Motor::RecuerdaOjo(const Camara& c) {
    if (Distancia(c.ojo.espera, c.ojo.graba) <= 3) return;
    ojos[c.modelo] = c.ojo;
    ojos[c.modelo].on = true;
}
void Motor::TraeOjo(Camara& c) {
    const auto i = ojos.find(c.modelo);
    c.ojo = Ojo();
    if (i != ojos.end()) c.ojo = i->second;
    if (const Caja* q = CajaDe(c, "rec")) {
        if (std::fabs(c.ojo.x - q->x) + std::fabs(c.ojo.y - q->y) + std::fabs(c.ojo.w - q->w) + std::fabs(c.ojo.h - q->h) > .001) { c.ojo.espera.clear(); c.ojo.graba.clear(); }  // lo aprendido era de otro recuadro
        c.ojo.x = q->x; c.ojo.y = q->y; c.ojo.w = q->w; c.ojo.h = q->h;
    } else c.ojo.on = false;
}

// ------------------------------------------------------------------ leer lo que la cámara escribe en la imagen
Caja* Motor::CajaDe(const Camara& c, const std::string& que) {
    const auto i = cajas.find(c.modelo);
    if (i == cajas.end()) return nullptr;
    const auto j = i->second.find(que);
    return j == i->second.end() ? nullptr : &j->second;
}
std::vector<std::string> Motor::QueLee(const Camara& c) const {
    std::vector<std::string> v;
    if (c.lee) v = {"rec", "clip"};
    v.insert(v.end(), c.leeM.begin(), c.leeM.end());
    return v;
}
bool Motor::SeLee(const Camara& c, const std::string& que) const {
    if (que == "rec" && c.graba && c.graba->OjoDice() >= 0) return true;
    return Vale(c, que, 4);
}
bool Motor::Vale(const Camara& c, const std::string& que, double seg) const {
    const auto i = c.leido.find(que);
    const double t = Ahora();
    return i != c.leido.end() && t - i->second.t < seg + 3 * c.tarda + (tPide_ < 0 ? 0 : std::min(30., t - tPide_));
}
void Motor::PonLee(Camara& c, bool si) {
    c.lee = si;
    c.leido.clear();
    c.tBusca = -1e9;
    if (si) TraeOjo(c);
    guardaYa = true;
}
void Motor::PonCaja(Camara& c, const std::string& que, const Caja& q) {
    cajas[c.modelo][que] = q;
    cajas[c.modelo][que].mano = true;
    for (auto& x : cams) if (x.modelo == c.modelo) { x.leido.erase(que); if (que == "rec") { ojos.erase(c.modelo); TraeOjo(x); } }
}
void Motor::BuscaYa(Camara& c) {
    const auto i = cajas.find(c.modelo);
    if (i != cajas.end()) for (const auto& q : QueLee(c)) i->second.erase(q);
    c.leido.clear();
    c.tBusca = -1e9;
    ojos.erase(c.modelo);
    c.ojo = Ojo();
}
std::string Motor::ErrorLector() { return !Lector::Hay() ? "Falta la carpeta «lector» junto al programa" : lector_.Error(); }
void Motor::CuidaLector() {
    const double t = Ahora();
    for (Lector::Respuesta r; lector_.Toma(r);) {
        tPide_ = -1;
        Camara* c = Busca(r.cam);
        if (!c) continue;
        (r.busca ? c->busco : c->tarda) = std::min(10., t - r.t);
        if (r.busca) {
            c->buscando = false;
            for (const auto& x : r.c) {
                Caja* ya = CajaDe(*c, x.first);
                if (ya && ya->mano) continue;
                cajas[c->modelo][x.first] = x.second;
                if (x.first == "rec") { ojos.erase(c->modelo); for (auto& q : cams) if (q.modelo == c->modelo && q.lee) TraeOjo(q); }
            }
        }
        for (const auto& x : r.v) {  // vale lo que se repite: un nombre leído mal una vez no se cuela
            Camara::Leido& l = c->leido[x.first];
            if (x.second.empty()) { l.veces = 0; ++l.fallos; continue; }
            l.fallos = 0;
            if (l.va != x.second) { l.va = x.second; l.veces = 0; l.desde = r.t; }
            ++l.veces;
            if (l.veces >= (x.first == "clip" ? 3 : 2)) { l.v = l.va; l.t = r.t; }
        }
        // con la palabra leída se aprende cómo se ve el recuadro en espera y grabando; desde ahí se compara cada cuadro, y el trigger es exacto
        if (r.v.count("rec") && c->ojo.on && c->graba) {
            const Camara::Leido& l = c->leido["rec"];
            if (l.veces >= 3 && t - l.desde > .3) {
                const bool g = l.v == "1";
                // si no coinciden, se aprende otra vez; pero la lectura llega algo tarde, así que solo si lo repite y nunca a mitad de una toma
                if (c->ojoVe >= 0 && c->ojoVe != (int)g && r.t > c->tOjo + .5) { if (++c->discrepa >= 4 && !c->rec) { c->ojo.espera.clear(); c->ojo.graba.clear(); c->discrepa = 0; } }
                else c->discrepa = 0;
                std::vector<uint8_t>& m = g ? c->ojo.graba : c->ojo.espera;
                if (m.empty() && !c->ojoLee.empty()) { m = c->ojoLee; RecuerdaOjo(*c); }
            }
        }
    }
    std::vector<Camara*> orden;  // la que lleva más tiempo sin leerse, primero
    for (auto& c : cams) orden.push_back(&c);
    std::stable_sort(orden.begin(), orden.end(), [](const Camara* a, const Camara* b) { return a->tLee < b->tLee; });
    for (Camara* q : orden) {
        Camara& c = *q;
        c.ojo.on = c.lee && c.vivo.sdi && CajaDe(c, "rec") != nullptr;
        const auto que = QueLee(c);
        if (que.empty() || !c.graba || !c.vivo.sdi || !c.vivo.Hay() || !lector_.Libre()) continue;
        Lector::Pedido p;
        p.cam = c.id;
        p.t = t;
        p.red = MarcaRed(c.modelo) == CamaraRed::Red;
        // lo que no se ha encontrado, o ya no se lee, se busca en toda la imagen; de vez en cuando, y dejando sitio para leer lo demás
        for (const auto& q : que) { const Caja* k = CajaDe(c, q); if (!k || (!k->mano && c.leido[q].fallos >= 4 && t - c.tBusca > 12)) p.que.push_back(q); }
        if (!p.que.empty() && !c.buscando && t - c.tBusca > (c.tBusca < 0 ? 0 : std::max(6., 5 * c.busco))) {
            p.busca = true;
            p.im.resize(1);
            if (!c.graba->Foto({0, 0, 1, 1}, p.im[0].second)) continue;
            c.tBusca = t;
            c.buscando = true;
            tPide_ = t;
            lector_.Pide(std::move(p));
            return;  // de una en una: las demás, en la vuelta siguiente
        }
        if (t - c.tLee < .12) continue;
        for (const auto& q : que) {
            const Caja* k = CajaDe(c, q);
            if (!k) continue;
            const Camara::Leido& l = c.leido[q];
            const double cada = q == "rec" ? (c.graba->OjoDice() >= 0 ? 1 : 0) : q == "clip" ? (c.rec && l.desde <= c.tRec ? 0 : .5) : 1;  // comparando cuadros no hace falta leer tanto
            if (t - l.t < cada && l.veces >= 3) continue;
            ImagenBgr im;
            if (!c.graba->Foto(*k, im)) continue;
            p.im.push_back({q, std::move(im)});
            if (q == "rec") c.ojoLee = c.graba->OjoAhora();
        }
        if (p.im.empty()) continue;
        c.tLee = tPide_ = t;
        lector_.Pide(std::move(p));
        return;
    }
}
void Motor::AceptaSony() {
    const std::time_t t = std::time(nullptr);
    char b[24];
    strftime(b, sizeof(b), "%d/%m/%Y", localtime(&t));
    sonyAceptado = b;
}
bool Motor::FaltaSony(const Camara& c) const { return MarcaRed(c.modelo) == CamaraRed::Sony && sonyAceptado.empty(); }
void Motor::CuidaRed() {
    const double t = Ahora();
    if (idEquipo.size() != 32) {
        std::random_device azar;
        char b[9];
        idEquipo.clear();
        for (int i = 0; i < 4; ++i) { snprintf(b, sizeof(b), "%08x", (unsigned)azar()); idEquipo += b; }
    }
    if (frente >= 0 ? frente == 1 : plat::AlFrente()) tFrente_ = t;
    for (auto& c : cams) {
        Aparato* a = PorRed(c);
        const int marca = MarcaRed(c.modelo);
        // Al pasar a otro programa se sueltan todas, salvo que hagan falta para no perder una toma: grabando, o con el trigger armado y sin otro
        // sitio por el que llegue el REC. Se puede quitar en Ajustes › General, y también soltar una a mano
        c.sola = a && (marca == CamaraRed::Venice || marca == CamaraRed::Fx9);
        const bool falta = c.rec || (armado && !(c.dato.rec >= 0 && c.recDe != Camara::Red_)), fuera = sueltaCamaras && !falta && t - tFrente_ > 1.5, suelta = a && (a->suelta || fuera);
        const std::string va = !a || a->ip.empty() || marca < 0 || suelta || FaltaSony(c) ? "" : std::to_string(marca) + "|" + a->ip + "|" + a->usuario + "|" + a->clave;
        if (va != c.redVa) { c.redVa = va; c.tRed = t; }
        if (c.redDe != va && (va.empty() || (t - c.tRed > 1.2 && t - c.tSuelta > (c.sola ? 5 : 0)))) {  // no se llama a cada letra que se escribe; y una VENICE tarda unos segundos en dejar entrar a otro
            if (c.red) c.tSuelta = t;
            c.redDe = va;
            c.red = va.empty() ? nullptr : std::make_shared<CamaraRed>((CamaraRed::Marca)marca, a->ip, a->usuario, a->clave, a->huella, idEquipo);
            c.mandos = false;
        }
        c.er = c.red ? c.red->Ver() : EstadoRed();
        if (a && c.red && c.redDe == va && a->huella.empty()) a->huella = c.er.huella;  // la primera vez vale la que enseñe
        if (a && !c.red && !a->ip.empty()) c.er.nota = marca < 0 ? "Esta cámara aún no se puede conectar por red" : FaltaSony(c) ? "Falta aceptar las condiciones de Sony" : a->suelta ? "Soltada para otro programa" : fuera ? "Soltada mientras usas otro programa" : "Conectando…";
        if (c.graba) c.graba->Guarda(pr.codec ? 3 : 0);  // por red el REC llega tarde, y un ensayo se graba a mano: hay que poder empezar antes
    }
}
void Motor::PonMando(Camara& c, EstadoRed::Que q, double v) {
    if (!c.red || !c.mandos) return;
    c.red->Pon(q, v);
    if (q == EstadoRed::Ei) c.ei = std::to_string(std::lround(v));  // el False Color la necesita
}
void Motor::CuidaRouter() {
    const double t = Ahora();
    const std::string va = router.marca.empty() || router.ip.empty() ? "" : router.marca + "|" + router.ip + "|" + router.clave;
    if (va != rouVa_) { rouVa_ = va; tRou_ = t; }
    if (rouDe_ != va && (va.empty() || t - tRou_ > 1.2)) {
        rouDe_ = va;
        router_ = va.empty() ? nullptr : std::make_shared<RouterRed>(router.marca == "kumo" ? RouterRed::Kumo : RouterRed::Videohub, router.ip, router.clave);
    }
    rou = router_ ? router_->Ver() : EstadoRouter();
    if (!rou.dentro) { cruzado_.clear(); return; }
    // En directo, la LUT box; en privado o en playback, la tarjeta. Solo se mueve el monitor del DIT: el del DOP sigue con la LUT box
    std::map<int, int> quiero;
    for (const auto& c : cams) {
        if (c.cruce.monitor < 0 || c.cruce.caja < 0 || c.cruce.tarjeta < 0) continue;
        const bool fuera = c.privado || !c.play.empty(), ya = quiero.count(c.cruce.monitor) != 0;
        if (fuera) quiero[c.cruce.monitor] = c.cruce.tarjeta;
        else if (!ya) quiero[c.cruce.monitor] = c.cruce.caja;
    }
    for (const auto& c : cams)  // si varias comparten monitor y ninguna está fuera, la elegida
        if (c.id == elegida && c.cruce.monitor >= 0 && c.cruce.caja >= 0 && c.cruce.tarjeta >= 0 && std::none_of(cams.begin(), cams.end(), [&](const Camara& q) { return q.cruce.monitor == c.cruce.monitor && q.cruce.tarjeta >= 0 && q.cruce.caja >= 0 && (q.privado || !q.play.empty()); })) quiero[c.cruce.monitor] = c.cruce.caja;
    std::vector<std::pair<int, int>> v;
    for (const auto& x : quiero) {
        const auto i = cruzado_.find(x.first);
        if (i != cruzado_.end() && i->second != x.second) v.push_back(x);  // solo al cambiar: si se ha tocado el router a mano, se respeta. Y al conectar no se mueve nada
        cruzado_[x.first] = x.second;
    }
    Cruza(v);
}
void Motor::Cruza(const std::vector<std::pair<int, int>>& v) {
    std::vector<std::pair<int, int>> q;
    for (const auto& x : v) if (x.first >= 0 && x.second >= 0 && x.first < (int)rou.ruta.size() && x.second < (int)rou.entradas.size() && rou.ruta[x.first] != x.second && !rou.fija[x.first]) q.push_back(x);
    if (router_ && !q.empty()) router_->Pon(q);
}
bool Motor::Combina(const std::string& nombre) {
    for (const auto& c : router.comb) {
        if (c.nombre != nombre) continue;
        std::vector<std::pair<int, int>> v;
        for (size_t i = 0; i < c.ruta.size(); ++i) v.push_back({(int)i, c.ruta[i]});
        Cruza(v);
        return rou.dentro;
    }
    return false;
}
bool Motor::EsComb(const ConfigRouter::Comb& c) const {
    for (size_t i = 0; i < c.ruta.size() && i < rou.ruta.size(); ++i) if (c.ruta[i] >= 0 && c.ruta[i] != rou.ruta[i]) return false;
    return rou.dentro;
}
void Motor::OyeSenal() {
    CuidaRed();
    CuidaRouter();
    CuidaLector();
    const double t = Ahora();
    for (auto& c : cams) {
        AncReader* a = c.vivo.sdi && c.vivo.cap ? c.vivo.cap->Anc() : nullptr;
        c.dato = a ? a->Data() : SignalData();
        c.recDe = c.clipDe = Camara::Senal_;
        // por orden de lo exactos que son: la señal, la imagen y la red
        c.recLeido = false;
        if (c.graba) {
            c.graba->Mira(c.ojo);
            if (const int ve = c.graba->OjoDice(); ve != c.ojoVe) { c.ojoVe = ve; c.tOjo = t; }
            if (c.dato.rec < 0 && c.lee) {
                const auto i = c.leido.find("rec");
                if (c.graba->OjoDice() >= 0) { c.dato.rec = c.graba->OjoDice(); c.recDe = Camara::Imagen_; }
                else if (Vale(c, "rec", 1.5)) { c.dato.rec = i->second.v == "1"; c.recDe = Camara::Imagen_; c.recLeido = true; }  // aún no lo ha visto de las dos maneras
            }
            if (c.dato.clip.empty() && c.lee) {  // al empezar a grabar cambia un momento después: hasta entonces enseña el de antes
                const auto i = c.leido.find("clip");
                // leyendo la palabra, el REC se confirma un poco tarde y el nombre nuevo puede verse antes: vale si ya no es el de espera
                if (Vale(c, "clip", 5) && (!c.rec || i->second.desde > c.tRec || (!c.enEspera.empty() && i->second.v != c.enEspera))) { c.dato.clip = i->second.v; c.clipDe = Camara::Imagen_; }
                if (!c.rec && c.dato.rec == 0 && !c.dato.clip.empty()) c.enEspera = c.dato.clip;
            }
            for (const auto& k : c.leeM) { const auto i = c.leido.find(k); if (Vale(c, k, 10) && !c.dato.d.count(k)) c.dato.d[k] = i->second.v; }
        }
        if (c.er.dentro) {
            const SignalData& q = c.er.dato;
            if (c.dato.rec < 0 && q.rec >= 0) { c.dato.rec = q.rec; c.recDe = Camara::Red_; }
            if (c.dato.brand.empty()) c.dato.brand = q.brand;
            if (c.dato.clip.empty() && !q.clip.empty()) { c.dato.clip = q.clip; c.clipDe = Camara::Red_; }
            c.dato.d.insert(q.d.begin(), q.d.end());
        }
        const bool red = c.recDe == Camara::Red_;
        const int r = c.dato.rec;
        if (r >= 0) c.sinDato = t;
        if (r == 0) c.pidio = false;
        if (!armado && !c.rec) c.pidio = false;  // al armarlo con la cámara ya grabando, arranca
        if (c.graba) {  // la imagen arranca y para sola, en el hilo de la tarjeta; aquí se recoge
            const bool si = armado && pr.codec;
            if (si != c.armada || t - c.tArma > 1) { c.armada = si; c.tArma = t; c.graba->Arma(si, si ? CarpetaDia() : "", std::string(1, c.L()), pr.codec - 1); }
            if (c.rec && c.porTrigger && c.video && Ver(*c.video).parada) Graba(false, c.id);
            while (!c.rec && c.graba->HayPendiente()) {
                Graba(true, c.id, true);
                c.pidio = r == 1;
                if (c.video && Ver(*c.video).parada) Graba(false, c.id);
            }
        }
        if (armado && r == 1 && !c.pidio) {
            c.pidio = true;  // si se para a mano, no vuelve a arrancar hasta el siguiente REC
            if (ensayo && grabando) Graba(false);  // la cámara graba: el ensayo se cierra solo y empieza la buena
            if (!c.rec) Graba(true, c.id, true);
            else if (c.graba && !red) c.graba->ParaConLaCamara();
            c.porTrigger = true;
            c.porRed = red;
        }
        // El nombre del clip vale mientras graba. Al parar puede cambiar un cuadro antes de que se note el paro, y al arrancar, uno después:
        // se queda lo que contaba hace medio segundo
        if (c.rec && ((r == 1 && (c.recDe != Camara::Senal_ || a->RecAhora() == 1)) || (r < 0 && !c.dato.clip.empty()))) {
            if (c.datoRec.clip.empty() && c.datoRec.d.empty()) { c.datoRec = c.datoVa = c.dato; c.tDato = t; }
            else if (t - c.tDato > .5) { c.datoRec = c.datoVa; c.datoVa = c.dato; c.tDato = t; }
        }
        const bool perdida = r < 0 && t - c.sinDato > 10;  // si se va la señal, se le dan diez segundos
        // si lo que se ha ido es la red, la imagen sigue llegando: no se corta la toma
        if (perdida && c.rec && c.porRed && c.vivo.Hay()) { if (!c.avisoRed) error = std::string("Cámara ") + c.L() + ": se ha perdido la conexión por red y no se sabe si sigue grabando. El clip sigue; páralo a mano si hace falta"; c.avisoRed = true; }
        else { if (r >= 0) c.avisoRed = false; if (c.rec && c.porTrigger && (r == 0 || perdida)) Graba(false, c.id); }
    }
    VuelcaRegistro();
}
std::string Motor::NoCuadra(const Camara& c) const {
    std::string s;
    auto mira = [&](const char* k, const std::string& aqui, const std::string& nombre) {
        auto i = c.dato.d.find(k);
        if (i != c.dato.d.end() && !i->second.empty() && i->second != aqui) s += (s.empty() ? "" : " · ") + nombre + " " + i->second;
    };
    mira("ei", c.ei, "EI");
    mira("camletra", std::string(1, c.L()), "Cámara");
    if (!c.dato.brand.empty()) {
        const int ma = MarcaRed(c.modelo);
        const bool red = ma == CamaraRed::Red, arri = ma == CamaraRed::Arri, sony = c.curva.find("S-Log3") == 0;
        if ((c.dato.brand == "RED") != red || (c.dato.brand == "ARRI") != arri || (c.dato.brand == "SONY") != sony) s += (s.empty() ? "" : " · ") + c.dato.brand;
    }
    return s;
}
void Motor::UsaLosDeLaSenal(Camara& c) {
    auto i = c.dato.d.find("ei");
    if (i != c.dato.d.end() && !i->second.empty()) c.ei = i->second;
}
bool Motor::Registra(char id, const std::string& nota) {
    ParaRegistro();
    Camara* c = Busca(id);
    AncReader* a = c && c->vivo.sdi && c->vivo.cap ? c->vivo.cap->Anc() : nullptr;
    if (!a) return false;
    const std::string dir = plat::ConfigPath("Datos SDI");
    plat::MakeDir(dir);
    std::time_t t = std::time(nullptr);
    char b[32];
    strftime(b, sizeof(b), "%Y-%m-%d %H.%M.%S", localtime(&t));
    archivoRegistro = dir + "/" + b + " Camara " + c->L() + ".txt";
    fRegistro_ = plat::OpenFile(archivoRegistro, "wb");
    if (!fRegistro_) { aviso = "No se puede escribir en " + dir; return false; }
    const Toma* q = nullptr;
    for (const auto& x : tomas) if (x.id == c->vivo.ruta) q = &x;
    const CaptureStatus s = c->vivo.cap->GetStatus();
    a->EmpiezaRegistro(std::string("# Datos auxiliares de la señal SDI. Cada línea: segundos, H (HANC) o V (VANC), Y o C, línea, DID, SDID y los datos.\n# Solo se escribe lo que cambia. Las marcas llevan #\n# ") +
                       b + "\n# Tarjeta: " + (q ? q->info.model + " · " + q->info.name : c->vivo.ruta) + "\n# Señal: " + s.modeName + " " + s.sampling + "\n# Cámara: " + (nota.empty() ? c->modelo : nota) + "\n");
    registra = id;
    tRegistro = Ahora();
    bytesRegistro = 0;
    return true;
}
void Motor::VuelcaRegistro() {
    if (!registra) return;
    Camara* c = Busca(registra);
    AncReader* a = c && c->vivo.sdi && c->vivo.cap ? c->vivo.cap->Anc() : nullptr;
    if (!a || !a->Registrando()) { ParaRegistro(); return; }  // se ha cerrado la entrada
    const std::string s = a->SacaRegistro();
    if (!s.empty() && fRegistro_) { fwrite(s.data(), 1, s.size(), fRegistro_); fflush(fRegistro_); bytesRegistro += s.size(); }
}
void Motor::ParaRegistro() {
    Camara* c = registra ? Busca(registra) : nullptr;
    AncReader* a = c && c->vivo.sdi && c->vivo.cap ? c->vivo.cap->Anc() : nullptr;
    if (a) { a->ParaRegistro(); const std::string s = a->SacaRegistro(); if (fRegistro_ && !s.empty()) { fwrite(s.data(), 1, s.size(), fRegistro_); bytesRegistro += s.size(); } }
    if (fRegistro_) fclose(fRegistro_);
    fRegistro_ = nullptr;
    registra = 0;
}

void Motor::Cuadro() {
    for (auto& c : cams) MiraReel(c);
    Vigila();
    OyeSenal();
    VigilaImportar();
    SigueExportando();
    SigueGrabando();
    for (auto& s : salidas) {
        Latencia(s);
        const double t = Ahora();
        if (s.out && s.formato == "auto" && t - s.t0 > 2) {  // la cámara ha cambiado de formato: la salida la sigue
            const std::string m = ModoAuto();
            if (m == s.modo || HdEquivalentKey(m) == s.modo) s.cambio = t;
            else if (t - s.cambio > 1) s.reinicia = true;
        } else s.cambio = t;
        if (s.reinicia) { s.reinicia = false; Arranca(s); }
    }
    Transporta();
    Publica();
    for (const auto& k : pr.clips)
        for (const auto& n : k.look.nodos) if (n.t == Nodo::Lut && !n.nombre.empty()) LutId(n.nombre);  // los que piden las miniaturas
    const auto f = LaFoto();
    {
        std::lock_guard<std::mutex> lk(gpu);
        Recibe(*f);
        for (auto* lista : {&cams, &refs})
            for (auto& c : *lista) {
                const int d = Imagen(*f, c.N(), 0, "SDR", Miniatura_, false);
                c.tex = nullptr;
                c.w = c.h = 0;
                if (d < kImagen) continue;
                comp_->InputSize(d, c.w, c.h);
                c.tex = color_->Textura(d);
                hayImagen = true;
            }
        int leidas = 0;
        for (auto& k : pr.clips) if (k.mini < 0 && !k.miniDe.empty() && leidas < 8) { CargaMini(k); ++leidas; }  // las de la última vez
        int hechas = 0;
        const size_t nc = pr.clips.size();
        for (size_t i = 0; i < std::min<size_t>(nc, 200) && hechas < 4; ++i) {  // miniaturas con su look, unas pocas por cuadro; en una biblioteca grande, por turnos
            Clip& k = pr.clips[turno_++ % nc];
            if (k.mini >= 0 && Mini(k)) ++hechas;
        }
        if (!errorGpu_.empty()) { error = errorGpu_; errorGpu_.clear(); }
    }
}
void Motor::CargaMini(Clip& k) {  // con 'gpu'
    if (k.miniDe == "carta") { k.mini = kMiniCruda + (k.Cam() == 'B' ? 1 : 0); return; }
    const std::string t = LeeArchivo(carpeta::En("Miniaturas/") + k.miniDe);
    k.miniDe.clear();
    int w = 0, h = 0;
    const size_t p = t.find('\n');
    if (p == std::string::npos || sscanf(t.c_str(), "PXMINI %d %d", &w, &h) != 2 || w < 1 || h < 1 || w > 512 || h > 512 || t.size() != p + 1 + (size_t)w * h * 6) return;  // no está o no sirve: sin miniatura
    std::vector<float> v((size_t)w * h * 3);
    for (size_t i = 0; i < v.size(); ++i) v[i] = ((uint8_t)t[p + 1 + i * 2] | (uint8_t)t[p + 2 + i * 2] << 8) / 65535.f * 1.3f - .1f;
    k.mini = kMiniCruda + sigMini_++;
    k.miniW = w;
    if (color_->Sube(v.data(), w, h, k.mini)) k.miniDe = k.id + ".mini";
    else k.mini = -1;
}
bool Motor::Mini(Clip& k) {  // con 'gpu' cogido: los LUT ya están cargados
    const auto ps = PasosDe(k.look, k.look.salidas[0], 0, [&](const std::string& n) { auto i = idLut_.find(n); return i == idLut_.end() ? -1 : i->second; });
    const std::string clave = std::to_string(k.mini) + Clave(ps);
    if (hechoMini_[k.id] == clave || !Preparados(ps)) return false;
    if (!destMini_.count(k.id)) { const int n = kMiniLook + (int)destMini_.size(); destMini_[k.id] = n; }
    void* t = color_->Textura(k.mini);
    std::string e;
    if (!t || !color_->Procesa(t, k.miniW, 90, ps, destMini_[k.id], e)) return false;
    hechoMini_[k.id] = clave;
    return true;
}
void Motor::FinCuadro() {
    std::lock_guard<std::mutex> lk(gpu);
    for (void* t : prestadas_) comp_->ReleaseTexture(t);
    prestadas_.clear();
    color_->Recicla();
    pintor_->Recoge();
}
void Motor::Ventanas() {
    bool usada[plat::kExtWindows] = {};
    for (auto& s : salidas) if (s.ventana >= 0) usada[s.ventana] = true;
    for (auto& s : salidas) {
        const bool quiere = s.abierta && s.toma.empty();
        if (quiere && s.ventana < 0) {
            for (int i = 0; i < plat::kExtWindows && s.ventana < 0; ++i) if (!usada[i]) { s.ventana = i; usada[i] = true; }
            if (s.ventana < 0) { s.abierta = false; aviso = "No caben más de " + std::to_string(plat::kExtWindows) + " ventanas a la vez"; continue; }
            if (!plat::ExtWindowOpen(s.ventana, s.nombre.c_str())) { s.ventana = -1; s.abierta = false; continue; }
            if (s.sitio.w > 0) plat::ExtWindowPon(s.ventana, s.sitio);  // en la pantalla en la que estaba
        } else if (s.ventana >= 0 && (!quiere || !plat::ExtWindowIsOpen(s.ventana))) {  // quitada, o cerrada con su botón
            if (!plat::ExtWindowIsOpen(s.ventana)) s.abierta = false;
            plat::ExtWindowClose(s.ventana);
            s.ventana = -1;
        }
        if (s.ventana < 0) continue;
        plat::ExtWindowSitio(s.ventana, s.sitio);
        int w = 0, h = 0;
        plat::ExtWindowSize(s.ventana, w, h);
        const auto f = LaFoto();
        if (w < 1 || h < 1 || !f) continue;
        const int calib = LutSalida(s.lut);
        std::lock_guard<std::mutex> lk(gpu);
        bool r = false;
        if (comp_->RenderView(Capas(*f, s.layout, s.rango, w, h, !scopesLo_, s.directo, r), w, h, calib)) plat::ExtWindowPresent(s.ventana, comp_->ViewNativeTexture(), w, h);
    }
}
Zona Motor::ZonaClip(const Clip& k) const {
    if (k.zona.Hay()) return k.zona;
    for (const auto& x : cams) if (x.L() == k.Cam()) return x.zona;  // grabado antes de marcarla: vale la de su cámara
    return Zona();
}
Zona Motor::ZonaMarcada(int n) const {
    const Camara* c = nullptr;
    for (const auto* v : {&cams, &refs}) for (const auto& x : *v) if (x.N() == n) c = &x;
    if (!c) return Zona();
    const Clip* k = c->play.empty() ? nullptr : DeClip(c->play);
    return k ? ZonaClip(*k) : c->zona;
}
Zona Motor::ZonaDe(const LayerConfig& l) const {
    const Camara* c = const_cast<Motor*>(this)->Busca(IdDe(l.input));
    const InputConfig r = Recortada(l, ZonaMarcada(l.input), marcando == l.input ? 2 : c && !c->play.empty() ? pr.menuPlay : 0);
    return {r.crop[0], r.crop[1], r.crop[2], r.crop[3]};
}
void Motor::PonZona(int n, const Zona& z) {  // queda para esa cámara; si se está viendo un clip suyo, también para el clip
    Camara* c = Busca(IdDe(n));
    if (!c) return;
    if (Clip* k = c->play.empty() ? nullptr : pr.Busca(c->play)) { k->zona = z; if (Camara* q = PorLetra(k->Cam())) if (!q->zona.Hay()) q->zona = z; }
    else c->zona = z;
    guardaYa = true;
}

// ------------------------------------------------------------------ LUT de calibración de los monitores
namespace { std::string DirCalib() { return plat::ConfigPath("Calibración"); } }
const std::vector<std::string>& Motor::Calibraciones() {
    if (calibLeida_) return calib_;
    calibLeida_ = true;
    std::vector<std::string>& r = calib_;
    r.clear();
    for (const auto& c : carpeta::Lista(DirCalib())) if (!c.carpeta && c.nombre.size() > 5 && c.nombre.compare(c.nombre.size() - 5, 5, ".cube") == 0) r.push_back(c.nombre.substr(0, c.nombre.size() - 5));
    return r;
}
bool Motor::CargaCalibracion(const std::string& ruta, std::string& nombre, std::string& err) {
    Lut3D l;
    if (!LoadCube(ruta, l, err)) return false;
    nombre = MediaFileName(ruta);
    const size_t p = nombre.find_last_of('.');
    nombre = carpeta::Sano(p == std::string::npos ? nombre : nombre.substr(0, p));
    plat::MakeDir(DirCalib());
    if (!EscribeSeguro(DirCalib() + "/" + nombre + ".cube", LeeArchivo(ruta))) { err = "no se puede guardar en la carpeta de ajustes"; return false; }
    calibLeida_ = false;
    const auto i = idCalib_.find(nombre);
    if (i != idCalib_.end()) { std::lock_guard<std::mutex> lk(gpu); if (i->second >= 0) comp_->DestroyLut(i->second); idCalib_.erase(i); }
    return true;
}
int Motor::LutSalida(const std::string& n) {
    if (n.empty()) return -1;
    const auto i = idCalib_.find(n);
    if (i != idCalib_.end()) return i->second;
    Lut3D l;
    std::string e;
    int id = -1;
    if (LoadCube(DirCalib() + "/" + n + ".cube", l, e)) { std::lock_guard<std::mutex> lk(gpu); id = comp_->CreateLut(l, e); }
    return idCalib_[n] = id;
}

// ------------------------------------------------------------------ nodos sueltos
bool Motor::GuardaSuelto(const Look& l, int i) {
    Look q = l;
    NodoSuelto s;
    s.n = CopiaNodo(q, i);
    if (!s.n.hay) return false;
    s.n.n.copia = CopiaNodo(q, i).n.copia + "s";  // otro que el que se copia y se pega: es uno de la biblioteca
    s.nombre = NombreNodo(q.nodos[i]);
    for (int k = 2; std::any_of(pr.sueltos.begin(), pr.sueltos.end(), [&](const NodoSuelto& x) { return x.nombre == s.nombre; }); ++k) s.nombre = NombreNodo(q.nodos[i]) + " " + std::to_string(k);
    pr.sueltos.push_back(s);
    guardaYa = true;
    return true;
}
std::string Motor::PonSuelto(Camara& c, int i, int* donde) {
    if (i < 0 || i >= (int)pr.sueltos.size()) return "";
    const NodoSuelto& s = pr.sueltos[i];
    const Look antes = LookDe(c);
    Look l = antes;
    const Pegado p = PegaNodo(l, s.n, donde);
    const std::string n = "«" + s.nombre + "»";
    if (p == Pegado::Estaba) return n + " ya estaba puesto";
    if (p == Pegado::SinSalida) return "Este look no tiene salida " + s.n.clase;
    if (s.n.n.t == Nodo::Cdl && donde) l.nodos[*donde].nombre = s.nombre;
    const std::string mal = Reparte(c, antes, l);
    return !mal.empty() ? mal : n + " añadido" + (l.Aces() != s.n.aces ? ". Se guardó con otro pipeline: no se verá igual" : "");
}

// ------------------------------------------------------------------ el montaje en un archivo
std::string Motor::TextoCompartir() const {
    Filas f("montaje");
    f.s += TextoMontaje(true);
    for (const auto& t : tomas) f.F({"toma", t.id, t.info.name});  // en otro ordenador, la misma toma tiene otro identificador
    f.F({"layouts", TextoConfig(cfg)});
    f.F({"corto", std::to_string(pr.cortoSeg), std::to_string(pr.cortoEs), std::to_string(pr.reglaFalso.escena), std::to_string(pr.reglaFalso.toma), std::to_string(pr.reglaClaqueta.escena), std::to_string(pr.reglaClaqueta.toma)});
    f.F({"grabacion", std::to_string(pr.codec), std::to_string(pr.alParar), std::to_string(pr.menuPlay), std::to_string(pr.menuFotos)});
    for (const auto& e : pr.etiquetas) f.F({"etiqueta", e.davinci, e.nombre});
    for (const auto& q : pr.vistas) { Fila v = {"vista", q.first}; v.insert(v.end(), q.second.begin(), q.second.end()); f.F(v); }
    return f.Fin();
}
bool Motor::LeeCompartido(const std::string& t, std::string& err) {
    if (!Entero(t, "montaje")) { err = "No es un montaje de Project X, o está a medias"; return false; }
    if (grabando) { err = "Hay una cámara grabando"; return false; }
    AppConfig nueva;
    std::map<std::string, std::string> nombre;
    std::vector<Etiqueta> et;
    std::map<std::string, std::vector<std::string>> vi;
    const auto f = LeeFilas(t);
    bool hayLayouts = false;
    for (const auto& q : f) {
        if (q[0] == "layouts") hayLayouts = LoadConfigTexto(ATexto(q, 1), nueva, err) && !nueva.layouts.empty();
        if (q[0] == "toma" && q.size() > 2) nombre[q[1]] = q[2];
        if (q[0] == "etiqueta" && q.size() > 2) et.push_back({ColorDaVinci(q[1]), q[2], q[1]});
        if (q[0] == "vista" && q.size() > 2) for (size_t i = 2; i < q.size(); ++i) if (BuscaCampo(q[i])) vi[q[1]].push_back(q[i]);
    }
    if (!hayLayouts) { if (err.empty()) err = "No trae layouts"; return false; }
    err.clear();
    VuelveADirecto();
    const auto antes = cams;                           // el color, y lo que no viaja, se queda como esté aquí
    const std::string sony = sonyAceptado, equipo = idEquipo, clave = router.ip.empty() ? "" : router.ip + "|" + router.clave;
    LeeMontaje(t);
    sonyAceptado = sony;
    idEquipo = equipo;
    if (!clave.empty() && clave.compare(0, router.ip.size() + 1, router.ip + "|") == 0) router.clave = clave.substr(router.ip.size() + 1);
    for (auto& c : cams)
        for (const auto& a : antes) {
            if (a.id == c.id) { c.look = a.look; c.enviado = a.enviado; c.privado = a.privado; c.unida = a.unida; c.reel = a.L() == c.L() ? a.reel : ""; c.cl = a.cl; c.mano = a.mano; }
            for (auto& x : c.ap) for (const auto& y : a.ap) if (x.t == y.t && x.ip == y.ip && x.clave.empty()) { x.clave = y.clave; x.huella = y.huella; }
        }
    auto aqui = [&](std::string& id) {
        if (BuscaToma(id) || !nombre.count(id)) return;
        for (const auto& q : tomas) if (q.info.name == nombre[id]) { id = q.id; return; }
    };
    int sin = 0;
    for (auto& c : cams) if (c.vivo.sdi) { aqui(c.vivo.ruta); sin += !BuscaToma(c.vivo.ruta); }
    for (auto& s : salidas) if (!s.toma.empty()) { aqui(s.toma); sin += !BuscaToma(s.toma); }
    PonLayouts(nueva);
    for (const auto& q : f) {
        if (q[0] == "corto" && q.size() > 6) {
            auto r = [&](size_t i) { return std::clamp((int)ANum(q, i), 0, 2); };
            pr.cortoSeg = std::clamp((int)ANum(q, 1, 3), 0, 60); pr.cortoEs = ANum(q, 2) == 1;
            pr.reglaFalso = {r(3), r(4)}; pr.reglaClaqueta = {r(5), r(6)};
        }
        if (q[0] == "grabacion") { pr.codec = std::clamp((int)ANum(q, 1, 3), 0, 4); pr.alParar = ANum(q, 2) == 1; pr.menuPlay = std::clamp((int)ANum(q, 3), 0, 2); pr.menuFotos = ANum(q, 4) == 1; }
    }
    if (et.size() == pr.etiquetas.size()) pr.etiquetas = et;
    for (const auto& v : vi) pr.vistas[v.first] = v.second;
    guardaYa = true;
    std::string falta;
    for (const auto& s : salidas) if (!s.lut.empty() && LutSalida(s.lut) < 0) falta = s.lut;
    aviso = "Montaje cargado" + (sin ? ". " + std::to_string(sin) + (sin == 1 ? " toma no está" : " tomas no están") + " en este ordenador: elige otra" : std::string()) + (falta.empty() ? "" : ". Falta el LUT de calibración «" + falta + "»");
    return true;
}
void* Motor::Miniatura(const Clip& c) const {
    auto i = destMini_.find(c.id);
    return i == destMini_.end() ? nullptr : color_->Textura(i->second);
}

int Motor::LutId(const std::string& n) {
    auto i = idLut_.find(n);
    if (i != idLut_.end()) return i->second;
    int id = -1;
    auto r = rutaLut_.find(n);
    if (r != rutaLut_.end()) {
        Lut3D l;
        std::string e;
        const bool ok = LoadCube(r->second, l, e);
        std::lock_guard<std::mutex> lk(gpu);
        if (ok) id = color_->CreaLut(l, e);
        if (id < 0) error = n + ": " + e;
    }
    return idLut_[n] = id;
}
bool Motor::CargaCube(const std::string& ruta, std::string& nombre, std::string& err) {
    Lut3D l;
    if (!LoadCube(ruta, l, err)) return false;
    nombre = MediaFileName(ruta);
    const size_t p = nombre.find_last_of('.');
    if (p != std::string::npos) nombre = nombre.substr(0, p);
    return CargaLut(l, LeeArchivo(ruta), nombre, err);
}
bool Motor::CargaLut(const Lut3D& l, const std::string& datos, std::string& nombre, std::string& err) {
    // Se guarda una copia: el look tiene que verse igual aunque el original se mueva o se borre
    const std::string base = nombre;
    auto igual = [&](const std::string& r) {
        Lut3D q;
        std::string e;
        if (LeeArchivo(r) == datos) return true;
        if (!LoadCube(r, q, e) || q.size != l.size || q.rgb.size() != l.rgb.size()) return false;
        for (int k = 0; k < 3; ++k) if (q.domainMin[k] != l.domainMin[k] || q.domainMax[k] != l.domainMax[k]) return false;
        for (size_t i = 0; i < q.rgb.size(); ++i) if (std::fabs(q.rgb[i] - l.rgb[i]) > 2e-5f) return false;  // el mismo, escrito por otro programa
        return true;
    };
    for (int n = 2; rutaLut_.count(nombre); ++n) {  // otro LUT con el mismo nombre no puede cambiar los looks que ya usan el primero
        if (igual(rutaLut_[nombre])) { if (LutId(nombre) >= 0) return true; break; }
        nombre = base + " (" + std::to_string(n) + ")";
    }
    plat::MakeDir(carpeta::En("Looks y LUT"));
    const std::string copia = carpeta::En("Looks y LUT/") + nombre + ".cube";
    if (!EscribeSeguro(copia, datos)) { err = "no se puede copiar a la carpeta del proyecto"; return false; }
    pr.luts[nombre] = nombre + ".cube";
    std::lock_guard<std::mutex> lk(gpu);
    const int id = color_->CreaLut(l, err);
    if (id < 0) return false;
    if (idLut_.count(nombre) && idLut_[nombre] >= 0) color_->BorraLut(idLut_[nombre]);
    idLut_[nombre] = id;
    rutaLut_[nombre] = copia;
    if (std::find(listaLut_.begin(), listaLut_.end(), nombre) == listaLut_.end()) listaLut_.push_back(nombre);
    hecho_.clear();
    hechoMini_.clear();
    return true;
}
