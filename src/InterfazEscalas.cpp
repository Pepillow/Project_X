// Escalas de False Color: la ventana para cambiar sus tramos y colores, hacer otras y pasarlas de un sitio a otro.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "Guardado.h"
#include "Interfaz.h"
#include "Platform.h"
#include "imgui_internal.h"
#include "nucleo/FalseColor.h"

using namespace ui;

namespace {
std::string Cifra(double v, int dec, bool signo = false) { std::string s = ConComa(std::fabs(v) < 1e-9 ? 0 : v, dec); return signo && v > 1e-9 ? "+" + s : s; }
std::string Stops(double v) {  // como un fotómetro: +2, +1 1/3, −2/3
    const double t = std::round(v * 3), h = std::round(v * 2);
    const std::string s = v < 0 ? "−" : "+";
    if (std::fabs(v * 3 - t) < .02) {
        const int n = std::abs((int)t), e = n / 3, f = n % 3;
        if (!n) return "0";
        return s + (e ? std::to_string(e) : "") + (f ? std::string(e ? " " : "") + std::to_string(f) + "/3" : "");
    }
    if (std::fabs(v * 2 - h) < .02) { const int e = std::abs((int)h) / 2; return s + (e ? std::to_string(e) + " " : "") + "1/2"; }
    return Cifra(v, 2, true);
}
std::string Unidad(const FcScale& s, double x) { return s.stops ? Stops(x) : s.bits10 ? Cifra(64 + x * 8.76, 0) : Cifra(x, 0) + " %"; }
ImU32 Col3(const float* c) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], 1)); }

// Primero van los tramos del gris medio, cada uno hasta el siguiente; detrás, los anclados al quemado
int Grises(const FcScale& s) { int n = 0; while (n < (int)s.bands.size() && !s.bands[n].fromClip) ++n; return n; }
double Inicio(const FcScale& s, int i, double clip) { const FcBand& b = s.bands[i]; return b.fromClip ? clip + b.lo : i == 0 ? -1e9 : b.lo; }
double Fin(const FcScale& s, int i, double clip) { const FcBand& b = s.bands[i]; return b.fromClip ? clip + std::max(b.hi, b.lo) : i + 1 < Grises(s) ? s.bands[i + 1].lo : 1e9; }
int TramoEn(const FcScale& s, double v, double clip) {
    int k = -1;
    for (int i = Grises(s); i < (int)s.bands.size(); ++i) if (v >= Inicio(s, i, clip) && v < Fin(s, i, clip)) k = i;
    if (k >= 0) return k;
    for (int i = 0; i < Grises(s); ++i) if (i == 0 || v >= s.bands[i].lo) k = i;
    return k;
}
int Cual(const FcScale& s, const FcBand& x) {  // dónde ha quedado un tramo después de ordenar
    for (int k = 0; k < (int)s.bands.size(); ++k) {
        const FcBand& b = s.bands[k];
        if (b.fromClip == x.fromClip && std::fabs(b.lo - x.lo) < 1e-4f && std::fabs(b.hi - x.hi) < 1e-4f && !memcmp(b.rgb, x.rgb, sizeof(x.rgb))) return k;
    }
    return -1;
}
std::string OtroId(const AppConfig& c) { for (int n = 1;; ++n) { const std::string id = "f" + std::to_string(n); if (!FcFindScale(c, id)) return id; } }
bool Tinta(const char* id, float* rgb, const char* tip) {
    const bool r = ImGui::ColorEdit3(id, rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoTooltip);
    Tip(tip);
    return r;
}
}  // namespace

// Abre la ventana. Con una capa, lo que se elige aquí es también la escala de esa capa
void Interfaz::AbreEscalas(const std::string& escala, int camara, int capaId) {
    pantalla = Escalas;
    escEd = escala;
    escCam = camara;
    escCapa = capaId;
    tramo = -1;
    escDice.clear();
}
void Interfaz::EligeEscala(const std::string& id) {
    escEd = id;
    tramo = -1;
    const FcScale* s = FcFindScale(m.cfg, id);
    if (escCapa < 0 || !s) return;
    for (auto& l : m.cfg.layouts) {
        if (l.name != escLayout) continue;
        const int k = LayerIndexById(l.layers, escCapa);
        if (k < 0 || l.layers[k].fc.empty()) return;
        (FcCurveIsLog(m.Mide(l.layers[k]).curve) ? l.layers[k].fc : l.layers[k].fcIre) = id;
        SyncSubLayers(l);
    }
}

// La escala tal como sale con esa cámara, con su quemado y su ruido. Un clic elige un tramo; sus bordes se arrastran
void Interfaz::BarraEscala(FcScale& s, const InputConfig& in, float alto) {
    const auto eff = FcEffectiveBands(s, in);
    const int curva = FcCurveIsLog(in.curve) ? in.curve : (int)kCurveLogC4;
    const FcLimits lim = FcInputLimits(in);
    const double clip = FcClipX(s, in);
    double lo = 0, hi = 109;  // en vídeo, hasta el superblanco
    if (s.stops) {
        lo = std::floor(std::min(lim.floorV >= 0 ? FcStopsAt(curva, in.ei, in.fullLevels, lim.floorV) : -8.0, -6.0)) - 1;
        hi = std::ceil(clip) + 1;
        for (int i = 0; i < (int)s.bands.size(); ++i) { const double a = Inicio(s, i, clip); if (a > -1e8) { lo = std::min(lo, std::floor(a) - 1); hi = std::max(hi, std::ceil(a) + 1); } }
        hi = std::min(hi, 16.0);
        lo = std::max(lo, -14.0);
    }
    const float w = ImGui::GetContentRegionAvail().x, h = P(alto), pie = P(20);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    auto X = [&](double v) { return p.x + (float)((std::clamp(v, lo, hi) - lo) / (hi - lo)) * w; };
    auto gris = [&](double v) { const float g = (float)std::clamp(s.stops ? FcSignalAtStops(curva, in.ei, in.fullLevels, v) : v / 100, 0.0, 1.0); return ImGui::ColorConvertFloat4ToU32(ImVec4(g, g, g, 1)); };
    auto pinta = [&](double a, double b, ImU32 ca, ImU32 cb) { if (b > a) d->AddRectFilledMultiColor(ImVec2(X(a), p.y), ImVec2(X(b), p.y + h), ca, cb, cb, ca); };
    for (size_t i = 0; i < eff.size(); ++i) {
        const double a = std::max<double>(eff[i].lo, lo), b = i + 1 < eff.size() ? std::min<double>(eff[i + 1].lo, hi) : hi;
        if (b <= a) continue;
        const ImU32 ca = eff[i].gray ? gris(a) : Col3(eff[i].rgb);
        if (eff[i].blend && i + 1 < eff.size()) {  // como en la GPU: ocupa la última parte del tramo; en el primero, 1 Stop o 10 IRE como mucho
            const double a0 = std::max<double>(eff[i].lo, eff[i + 1].lo - (s.stops ? 1.0 : 10.0)), s0 = std::max(a, eff[i + 1].lo - (eff[i + 1].lo - a0) * std::clamp(eff[i].blendW, .02f, 1.f));
            const ImU32 cs = eff[i].gray ? gris(s0) : ca;
            pinta(a, s0, ca, cs);
            pinta(s0, b, cs, eff[i + 1].gray ? gris(eff[i + 1].lo) : Col3(eff[i + 1].rgb));
        } else pinta(a, b, ca, eff[i].gray ? gris(b) : ca);
    }
    d->AddRect(p, p + ImVec2(w, h), C(0x4a5056));
    const bool b10 = !s.stops && s.bits10;
    const double paso = s.stops ? 1 : b10 ? 100 / 8.76 : 10, des = b10 ? 64 / 8.76 : 0;
    Fuente f(11);
    const int cada = w / (float)((hi - lo) / paso) < ImGui::CalcTextSize("1000").x + P(6) ? 2 : 1;
    for (double v0 = std::ceil((lo + des) / paso) * paso; v0 - des <= hi + 1e-9; v0 += paso) {
        const double v = v0 - des;
        const bool cero = s.stops && std::fabs(v) < 1e-9;
        d->AddLine(ImVec2(X(v), p.y + h), ImVec2(X(v), p.y + h + P(4)), C(cero ? 0xffffff : 0x7d848a));
        if ((int)std::lround(v0 / paso) % cada) continue;
        const std::string t = s.stops ? Stops(v) : b10 ? Cifra(v0 * 8.76, 0) : Cifra(v, 0);
        const float tw = ImGui::CalcTextSize(t.c_str()).x;
        d->AddText(ImVec2(std::clamp(X(v) - tw / 2, p.x, p.x + w - tw), p.y + h + P(6)), C(cero ? 0xffffff : kGris), t.c_str());
    }
    const bool hay = tramo >= 0 && tramo < (int)s.bands.size();
    double a = 0, b = 0;
    if (hay) { a = std::max(lo, Inicio(s, tramo, clip)); b = std::min(hi, Fin(s, tramo, clip)); d->AddRect(ImVec2(X(a) - 1, p.y - P(2)), ImVec2(X(b) + 1, p.y + h + P(2)), C(0xffffff), P(2), 0, P(2)); }
    ImGui::InvisibleButton("barra", ImVec2(w, h + pie));
    const float mx = ImGui::GetIO().MousePos.x;
    const double v = lo + (mx - p.x) / w * (hi - lo), q = s.stops ? .1 : 1;
    const int nG = Grises(s);
    int borde = 0;
    if (hay) {
        FcBand& x = s.bands[tramo];
        if (ImGui::IsItemHovered()) {
            if ((x.fromClip || tramo > 0) && a > lo && std::fabs(mx - X(a)) <= P(5)) borde = 1;
            else if ((x.fromClip || tramo + 1 < nG) && b < hi && std::fabs(mx - X(b)) <= P(5)) borde = 2;
        }
        if (borde && ImGui::IsItemActivated()) escArr = borde;
        if (escArr || borde) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        if (escArr && ImGui::IsItemActive()) {
            const double z = std::round(v / q) * q;  // en décimas de Stop, o de uno en uno en IRE
            if (x.fromClip) { if (escArr == 1) x.lo = (float)std::min(z - clip, (double)std::max(x.hi, x.lo) - q); else x.hi = (float)std::clamp(z - clip, (double)x.lo + q, 3.0); }
            else {
                const int k = escArr == 1 ? tramo : tramo + 1;  // el fin de uno es el principio del siguiente
                s.bands[k].lo = (float)std::clamp(z, k > 1 ? s.bands[k - 1].lo + q : -1e8, k + 1 < nG ? s.bands[k + 1].lo - q : 1e8);
            }
        }
    }
    if (!ImGui::IsMouseDown(0)) escArr = 0;
    if (ImGui::IsItemHovered() && !borde && !escArr && ImGui::IsItemClicked()) tramo = TramoEn(s, v, clip);
    if (ImGui::IsItemHovered() || escArr) {
        std::string t = Unidad(s, s.stops ? std::round(v * 10) / 10 : std::round(v));
        if (s.stops && FcCurveIsLog(in.curve)) t += "  ·  señal " + Cifra(FcSignalAtStops(in.curve, in.ei, in.fullLevels, v) * 100, 1) + " %";
        ImGui::SetTooltip("%s\n%s", t.c_str(), escArr || borde ? "Arrastra para mover el borde" : "Clic para cambiar este tramo");
    }
}

void Interfaz::VentanaEscalas() {
    if (!AbreVentana("v_escalas", 860, 600)) return;
    if (Cabecera("Escalas de False Color", "", "Listo", true)) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(16)));
    ImGui::BeginChild("cont", ImGui::GetContentRegionAvail(), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(8)));
    if (!m.Busca(IdDe(escCam))) escCam = m.cams[0].N();
    InputConfig in;
    {
        LayerConfig l;  // la señal de esa cámara tal como la mediría una capa
        l.input = escCam;
        in = m.Mide(l);
    }
    auto halla = [&](const std::string& id) -> FcScale* { for (auto& x : m.cfg.fcScales) if (x.id == id) return &x; return nullptr; };
    if (!halla(escEd)) escEd = m.cfg.fcDefaultStops;
    FcScale* s = halla(escEd);
    if (!s && !m.cfg.fcScales.empty()) s = &m.cfg.fcScales[0], escEd = s->id;
    if (!s) { ImGui::PopStyleVar(); ImGui::EndChild(); CierraDialogo(); return; }
    const float an = (ImGui::GetContentRegionAvail().x / S - 8) / 2;

    // ---- cuál, y con qué cámara se ve
    ImGui::BeginGroup();
    Rotulo("Escala");
    std::vector<std::string> ids, noms;
    auto con = [](const FcScale& x) { const std::string u = x.stops ? "Stops" : "IRE"; return x.name + (x.name.find(u) == std::string::npos ? " · " + u : ""); };
    for (const auto& x : m.cfg.fcScales) { ids.push_back(x.id); noms.push_back(con(x) + (x.id == m.cfg.fcDefaultStops || x.id == m.cfg.fcDefaultIre ? " · de entrada" : "")); }
    int r = Desplegable("cual", con(*s), noms, an);
    ImGui::EndGroup();
    if (r >= 0) { EligeEscala(ids[r]); s = halla(escEd); }
    ImGui::SameLine();
    ImGui::BeginGroup();
    Rotulo("Se ve como con la cámara", "El quemado y el ruido dependen de la cámara, de su curva y de su EI. Una escala en Stops vale para todas");
    std::vector<std::string> cn;
    std::vector<int> ci;
    for (const auto& c : m.cams) { ci.push_back(c.N()); cn.push_back(NombreDe(c.id) + " · " + c.modelo); }
    r = Desplegable("cam", NombreDe(IdDe(escCam)) + " · " + m.Cam(IdDe(escCam)).modelo, cn, an);
    if (r >= 0) escCam = ci[r];
    ImGui::EndGroup();
    // ---- nombre y copias
    ImGui::BeginGroup();
    Rotulo("Nombre");
    Texto("nom", s->name, an, 30);
    ImGui::EndGroup();
    const ImVec2 bajo(ImGui::GetItemRectMax().x + P(8), ImGui::GetItemRectMax().y - P(30));
    ImGui::SetCursorScreenPos(bajo);
    ImGui::BeginGroup();
    Bot b;
    b.h = 30;
    b.tip = "Hace otra igual, para cambiarla sin tocar esta";
    if (Boton("Duplicar", b)) {
        FcScale c = *s;
        c.id = OtroId(m.cfg);
        c.name += " copia";
        c.builtin = false;
        m.cfg.fcScales.push_back(c);
        EligeEscala(c.id);
        s = halla(escEd);
    }
    ImGui::SameLine();
    if (s->builtin) {
        b.tip = "Vuelve a los tramos y colores con los que viene";
        if (Boton("Como venía", b)) { for (const auto& x : FcBuiltinScales()) if (x.id == s->id) { *s = x; tramo = -1; } }
    } else {
        b.tip = "Las capas que la usan pasan a la escala de entrada";
        b.texto = 0xff9b90;
        if (Boton("Eliminar", b)) {
            const std::string id = s->id, otra = s->stops ? (m.cfg.fcDefaultStops == id ? "rotato" : m.cfg.fcDefaultStops) : (m.cfg.fcDefaultIre == id ? "ire" : m.cfg.fcDefaultIre);
            if (m.cfg.fcDefaultStops == id) m.cfg.fcDefaultStops = otra;
            if (m.cfg.fcDefaultIre == id) m.cfg.fcDefaultIre = otra;
            for (auto* v : {&m.cfg.layouts, &m.cfg.templates}) for (auto& l : *v) for (auto& x : l.layers) { if (x.fc == id) x.fc = otra; if (x.fcIre == id) x.fcIre = otra; }
            m.cfg.fcScales.erase(std::remove_if(m.cfg.fcScales.begin(), m.cfg.fcScales.end(), [&](const FcScale& x) { return x.id == id; }), m.cfg.fcScales.end());
            EligeEscala(otra);
            s = halla(escEd);
        }
        b.texto = kTexto;
    }
    ImGui::SameLine();
    {
        std::string& de = s->stops ? m.cfg.fcDefaultStops : m.cfg.fcDefaultIre;
        bool es = de == s->id;
        ImGui::SetCursorPos(ImGui::GetCursorPos() + ImVec2(P(6), P(6)));
        ImGui::BeginDisabled(es);
        if (Casilla("def", "La de entrada", es, "La que sale al activar False Color en una capa")) de = s->id;
        ImGui::EndDisabled();
    }
    ImGui::EndGroup();
    Hueco(1, 8);
    BarraEscala(*s, in, 46);
    Hueco(1, 2);

    // ---- el tramo elegido
    if (tramo >= (int)s->bands.size()) tramo = -1;
    if (tramo < 0) Parrafo("Haz clic en un tramo para cambiar su color, dividirlo o juntarlo con el de al lado. Con uno elegido, arrastra sus bordes.", kGris, 12);
    else {
        Tarjeta t("tramo", kCaja, 12, 8);
        const int i = tramo, nG = Grises(*s), nT = (int)s->bands.size();
        FcBand& x = s->bands[i];
        const double clip = FcClipX(*s, in), A = Inicio(*s, i, clip), B = Fin(*s, i, clip), q = s->stops ? .1 : 1;
        std::string donde = A < -1e8 ? "Por debajo de " + Unidad(*s, B) : B > 1e8 ? "De " + Unidad(*s, A) + " hacia arriba" : "De " + Unidad(*s, A) + " a " + Unidad(*s, B);
        if (s->stops) donde += " Stops";
        else if (s->bits10) donde += ", en 10 bits";
        if (s->stops && A > -1e8 && FcCurveIsLog(in.curve)) donde += " · señal desde " + Cifra(FcSignalAtStops(in.curve, in.ei, in.fullLevels, A) * 100, 1) + " %";
        ImGui::BeginDisabled(x.gray);
        Tinta("##col", x.rgb, "Color del tramo");
        ImGui::EndDisabled();
        ImGui::SameLine(0, P(10));
        TxtFila(donde, kTexto, 13, true, 26);
        int haz = 0;
        Casilla("gris", "Imagen en gris", x.gray, "En vez de un color enseña la imagen en blanco y negro, para que solo destaque lo importante");
        ImGui::SameLine(0, P(18));
        Casilla("deg", "Degradado hacia el siguiente", x.blend, "El color pasa poco a poco al del tramo de al lado");
        ImGui::SameLine(0, P(18));
        bool ancla = x.fromClip;
        ImGui::BeginDisabled(!x.fromClip && (A < -1e8 || A >= clip));
        if (Casilla("anc", "Se mueve con el quemado", ancla, "Para las altas luces: se coloca según el quemado de cada cámara y no según el gris medio. Un amarillo a 1 Stop del quemado queda a 1 Stop en todas")) haz = 1;
        ImGui::EndDisabled();
        if (x.blend) {
            double pc = x.blendW * 100;
            if (BarraFila("Largo del degradado", pc, 5, 100, 100, Cifra(pc, 0) + " %", "Qué parte del tramo ocupa, contando desde el final", 140, 46)) x.blendW = (float)(pc / 100);
        }
        const int ant = x.fromClip ? (i - 1 >= nG ? i - 1 : -1) : i - 1, sig = x.fromClip ? (i + 1 < nT ? i + 1 : -1) : (i + 1 < nG ? i + 1 : -1);
        Bot z;
        z.h = 26;
        z.pt = 12;
        z.tip = "Dos mitades iguales. Después, cada una con su color";
        if (Boton("Dividir en 2", z)) haz = 2;
        ImGui::SameLine();
        z.tip = "Tres partes iguales: tercios de Stop, si el tramo es de uno";
        if (Boton("Dividir en 3", z)) haz = 3;
        ImGui::SameLine(0, P(18));
        z.tip = "El de la izquierda se alarga hasta cubrir este";
        ImGui::BeginDisabled(ant < 0);
        if (Boton("Juntar con el anterior", z)) haz = 4;
        ImGui::EndDisabled();
        ImGui::SameLine();
        z.tip = "Este se alarga hasta cubrir el de la derecha";
        ImGui::BeginDisabled(sig < 0);
        if (Boton("Juntar con el siguiente", z)) haz = 5;
        ImGui::EndDisabled();
        FcBand y = x;
        auto& v = s->bands;
        if (haz == 1) {
            y.fromClip = ancla;
            v.erase(v.begin() + i);
            if (ancla) {  // conserva su sitio y su anchura con esta cámara
                y.lo = (float)(A - clip);
                y.hi = (float)std::max(std::min(B, clip + 3) - clip, (double)y.lo + q);
            } else {      // vuelve al gris medio, y lo que había debajo sigue detrás de él
                int k = -1;
                for (int j = 0; j < nG; ++j) if (j == 0 || v[j].lo <= B) k = j;
                y.lo = (float)A;
                y.hi = 0;
                if (k >= 0 && (k == 0 || v[k].lo < A) && B < 1e8) { FcBand d = v[k]; d.lo = (float)B; v.push_back(d); }
            }
            v.push_back(y);
        } else if (haz == 2 || haz == 3) {
            const double u = s->stops ? 1 : 10, a = A < -1e8 ? (B < 1e8 ? B : 0) - u : A, e = B > 1e8 ? a + u : B;
            if (e > a && nT + haz - 1 <= kFcMaxBands) {
                const FcBand base = y;
                v.erase(v.begin() + i);
                for (int k = 0; k < haz; ++k) {
                    FcBand d = base;
                    const double pa = a + (e - a) * k / haz, pb = a + (e - a) * (k + 1) / haz;
                    if (base.fromClip) { d.lo = (float)(pa - clip); d.hi = (float)(pb - clip); }
                    else d.lo = k == 0 ? base.lo : (float)pa;
                    v.push_back(d);
                    if (k == 0) y = d;  // queda elegido el primero
                }
            }
        } else if (haz == 4 || haz == 5) {
            const int k = haz == 4 ? ant : i, fuera = haz == 4 ? i : sig;
            y = v[k];
            const FcBand d = v[fuera];
            if (y.fromClip) y.hi = std::max(std::max(y.hi, y.lo), std::max(d.hi, d.lo));
            y.lo = std::min(y.lo, d.lo);
            v[k] = y;
            v.erase(v.begin() + fuera);
        } else y = v[i];
        FcSortBands(*s);
        tramo = Cual(*s, y);
    }
    Hueco(1, 4);

    // ---- quemado y ruido
    {
        const float w = ImGui::GetContentRegionAvail().x;
        const ImVec2 o = ImGui::GetCursorScreenPos();
        auto margen = [&](const char* id, float& g, bool quemado) {
            if (!s->stops) { double d = g; if (BarraSola(id, d, 0, 10, 120)) g = (float)d; ImGui::SameLine(); TxtFila(Cifra(g, 0) + " IRE", kGris, 12, false, 26); return; }
            const float op[] = {0, 1 / 3.f, 2 / 3.f, 1};
            const std::vector<std::string> n = quemado ? std::vector<std::string>{"Justo en el quemado", "1/3 antes", "2/3 antes", "1 Stop antes"} : std::vector<std::string>{"Justo en el ruido", "1/3 por encima", "2/3 por encima", "1 Stop por encima"};
            int k = 0;
            for (int j = 0; j < 4; ++j) if (std::fabs(g - op[j]) < .01f) k = j;
            const int e = Desplegable(id, n[k], n, 170, 26, kCampo, nullptr, 12);
            if (e >= 0) g = op[e];
        };
        ImGui::BeginGroup();
        Casilla("qm", "Aviso de quemado", s->clipOn, "Donde se quema el sensor de cada cámara, y cualquier punto con un canal quemado aunque su luminancia sea más baja");
        ImGui::BeginDisabled(!s->clipOn);
        Tinta("##cq", s->clipRgb, "Color del aviso");
        ImGui::SameLine();
        margen("mq", s->clipMargin, true);
        ImGui::EndDisabled();
        ImGui::EndGroup();
        if (s->stops) {
            ImGui::SetCursorScreenPos(ImVec2(o.x + w / 2, o.y));
            ImGui::BeginGroup();
            Casilla("rm", "Sin información", s->floorOn, "Lo que queda por debajo del ruido de la cámara. Solo sale si se conoce su ruido a ese EI");
            ImGui::BeginDisabled(!s->floorOn);
            Tinta("##cr", s->floorRgb, "Color del tramo sin información");
            ImGui::SameLine();
            margen("mr", s->floorMargin, false);
            ImGui::EndDisabled();
            ImGui::EndGroup();
            if (s->floorOn && FcCurveIsLog(in.curve) && FcInputLimits(in).floorV < 0) Parrafo("De esta cámara, a EI " + std::to_string(in.ei) + ", no hay ruido publicado: ese tramo no se ve.", kAmbar, 12);
        }
    }
    Hueco(1, 8);

    // ---- archivos
    b = Bot();
    b.tip = "Una escala hecha en otro programa. Sus posiciones van en % de la señal: elige arriba una cámara con la curva para la que se hizo";
    if (Boton("Importar .tfc4…", b)) {
        plat::PideArchivo("Importar una escala", "Escala de False Color", "tfc4", [this, in](const std::string& f) {
            FcScale n;
            std::string e;
            std::string nom = f.substr(f.find_last_of("/\\") + 1);
            nom = nom.substr(0, nom.find_last_of('.'));
            if (!FcParseTfc4(LeeArchivo(f), nom, in.curve, in.ei, n, e)) { escDice = "No se ha podido importar: " + e; return; }
            n.id = OtroId(m.cfg);
            m.cfg.fcScales.push_back(n);
            EligeEscala(n.id);
            escDice = "Importada con la curva " + std::string(FcCurveName(in.curve));
        });
    }
    ImGui::SameLine();
    const bool puede = !s->stops || FcCurveIsLog(in.curve);
    auto guarda = [&](const char* ext, const char* tit, auto haz) {
        plat::PideGuardar(tit, "False Color", ext, s->name + " " + FcCurveKey(in.curve), [this, haz](const std::string& f) {
            std::string t, e;
            escDice = !haz(t, e) ? "No se ha podido exportar: " + e : EscribeSeguro(f, t) ? "Guardada en " + f : "No se puede escribir " + f;
        });
    };
    ImGui::BeginDisabled(!puede);
    b.tip = "Con la curva y el quemado de la cámara elegida arriba";
    if (Boton("Exportar .tfc4…", b)) guarda("tfc4", "Exportar la escala", [q = *s, in](std::string& t, std::string& e) { return FcTfc4Text(q, in, t, e); });
    ImGui::SameLine();
    b.tip = "Un LUT 3D de 65 puntos para poner esta escala en un monitor. En los bordes es menos exacto que aquí";
    if (Boton("Exportar .cube…", b)) guarda("cube", "Exportar la escala como LUT", [this, q = *s, in](std::string& t, std::string& e) { return FcCubeText(q, in, FcFindScale(m.cfg, "ire"), 65, t, e); });
    ImGui::EndDisabled();
    if (!escDice.empty()) Parrafo(escDice, escDice.compare(0, 3, "No ") ? kVerde : 0xff9b90, 12);
    ImGui::PopStyleVar();
    ImGui::EndChild();
    CierraDialogo();
}
