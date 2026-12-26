// Parte de abajo de la pantalla principal: entradas, layouts con sus capas y salidas. El editor de capas sale de Rotato.
#include "Interfaz.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Carpeta.h"
#include "Platform.h"
#include "imgui_internal.h"
#include "nucleo/FalseColor.h"
#include "nucleo/Scopes.h"

using namespace ui;

namespace {
const ImU32 kColCapa[] = {IM_COL32(86, 170, 255, 255), IM_COL32(255, 166, 77, 255), IM_COL32(120, 210, 130, 255), IM_COL32(235, 120, 170, 255),
                          IM_COL32(190, 150, 255, 255), IM_COL32(240, 210, 90, 255), IM_COL32(90, 210, 210, 255), IM_COL32(230, 130, 110, 255)};
ImU32 ColCapa(const LayerConfig& l) { return kColCapa[((l.parent ? l.parent : l.id) + 7) % 8]; }
ImU32 ConAlfa(ImU32 c, int a) { return (c & 0x00FFFFFF) | ((ImU32)a << 24); }
std::string NombreCapa(const LayerConfig& l) {
    if (l.kind == 1) return "Leyenda";
    return NombreDe(IdDe(l.input)) + (l.kind == 2 ? std::string(" · ") + ScopeTypeName(l.scope.type) : "");
}
bool Item(const std::string& t, bool activo = true, const char* nota = nullptr, bool marcado = false) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(P(8), P(6)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(8)));
    const bool r = ImGui::MenuItem(t.c_str(), nota, marcado, activo);
    ImGui::PopStyleVar(2);
    return r;
}
struct EstiloMenu {
    EstiloMenu() { ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(10), P(9))); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(9))); }
    ~EstiloMenu() { ImGui::PopStyleVar(2); }
};
float Iman(float v) {
    static const float l[] = {0, 1 / 6.f, .25f, 1 / 3.f, .5f, 2 / 3.f, .75f, 5 / 6.f, 1};
    for (float x : l) if (std::fabs(v - x) < .012f) return x;
    return v;
}
ImVec2 AlLienzo(const LayerPlacement& pl, float u, float v) {  // punto de la imagen -> píxel de la salida
    const float s = (u - pl.crop[0]) / pl.crop[2], t = (v - pl.crop[1]) / pl.crop[3];
    float x = s, y = t;
    if (pl.rotation == 90) { x = 1 - t; y = s; }
    else if (pl.rotation == 180) { x = 1 - s; y = 1 - t; }
    else if (pl.rotation == 270) { x = t; y = 1 - s; }
    return ImVec2(pl.dest[0] + x * pl.dest[2], pl.dest[1] + y * pl.dest[3]);
}
bool ALaImagen(const LayerPlacement& pl, float ox, float oy, float& u, float& v) {
    const float x = (ox - pl.dest[0]) / pl.dest[2], y = (oy - pl.dest[1]) / pl.dest[3];
    if (x < 0 || y < 0 || x >= 1 || y >= 1) return false;
    float s = x, t = y;
    if (pl.rotation == 90) { s = y; t = 1 - x; }
    else if (pl.rotation == 180) { s = 1 - x; t = 1 - y; }
    else if (pl.rotation == 270) { s = 1 - y; t = x; }
    u = pl.crop[0] + s * pl.crop[2];
    v = pl.crop[1] + t * pl.crop[3];
    return true;
}
int Borde(ImVec2 a, ImVec2 b, ImVec2 m) {  // 1 izquierda, 2 derecha, 4 arriba, 8 abajo, 16 dentro
    const float t = P(6);
    if (m.x < a.x - t || m.x > b.x + t || m.y < a.y - t || m.y > b.y + t) return 0;
    int e = 0;
    if (std::fabs(m.x - a.x) < t) e |= 1;
    if (std::fabs(m.x - b.x) < t) e |= 2;
    if (std::fabs(m.y - a.y) < t) e |= 4;
    if (std::fabs(m.y - b.y) < t) e |= 8;
    return e ? e : 16;
}
void Cursor(int e) {
    if ((e & 3) && (e & 12)) ImGui::SetMouseCursor(((e & 1) != 0) == ((e & 4) != 0) ? ImGuiMouseCursor_ResizeNWSE : ImGuiMouseCursor_ResizeNESW);
    else if (e & 3) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    else if (e & 12) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    else if (e & 16) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
}
std::string Coma(double v, int dec, bool signo = false) {
    char b[32];
    snprintf(b, sizeof(b), signo ? "%+.*f" : "%.*f", dec, v);
    std::string s = b;
    for (auto& c : s) if (c == '.') c = ',';
    return s;
}
}  // namespace

// ------------------------------------------------------------------ entradas
void Interfaz::Entradas(float w, float h) {
    ImGui::BeginChild("entradas", ImVec2(w, h));
    TxtFila("Entradas", kTexto, 13, true);
    Bot b;
    b.pt = 12;
    b.margen = 9;
    b.tip = "Qué metadata sale debajo de cada entrada, y cuánto ocupa";
    const bool largo = w >= P(212);
    float bm, bc;
    { Fuente f(12); bm = ImGui::CalcTextSize("Metadata").x + P(18); bc = largo ? ImGui::CalcTextSize("+ Cámara").x + P(18) : P(26); }
    Derecha(bm + bc + P(4));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(4), P(8)));
    if (ImGui::IsPopupOpen("meta")) b.fondo = kCampo2;
    if (Boton("Metadata", b)) ImGui::OpenPopup("meta");
    metaP_ = ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + P(4));
    VentanaMeta();
    ImGui::SameLine();
    b.fondo = kCampo;
    b.tip = "Otra cámara, por una toma SDI libre, un archivo o la carta de prueba";
    ImGui::PopStyleVar();
    ImGui::BeginDisabled((int)m.cams.size() >= kMaxCams);
    if (!largo) b.margen = 4, b.w = 26;
    if (Boton(largo ? "+ Cámara" : "+##cam", b)) if (Camara* c = m.AnadeCamara()) { cam = c->id; nodo = -1; entradaDe = c->id; }
    ImGui::EndDisabled();
    const float an = ImGui::GetContentRegionAvail().x;
    // si con la imagen entera no caben todas, más baja
    const float mh_ = !meta ? 0 : meta == 1 ? P(32) : P(22) + ((metaCampos.size() + 3 - std::count(metaCampos.begin(), metaCampos.end(), "reel") - std::count(metaCampos.begin(), metaCampos.end(), "cnum")) / 2) * P(27);
    const float todo_ = P(36) + m.cams.size() * (an * 9 / 16 + P(60) + mh_ + P(14)) + (m.refs.empty() ? 0 : P(20) + m.refs.size() * (an * 9 / 16 + P(58)));
    const float ai = std::floor(m.cams.size() + m.refs.size() > 2 || todo_ > h ? an * .4f : an * 9 / 16);
    char quita = 0, carga = 0, graba = 0;
    std::string clip, trae;  // el que se suelta, y en qué referencia; y el que está encima
    auto cae = [&](char id) {
        bool suelta = false;
        const std::string x = ClipEncima(suelta, true);
        if (suelta) { carga = id; clip = x; }
        if (!x.empty()) trae = x;
        return !x.empty();
    };
    auto tarjeta = [&](Camara& c) {
        const bool ref = EsRef(c.id), puesta = ref && refSel.find(c.id) != std::string::npos;
        ImGui::PushID(c.id);
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(an, ai + P(ref ? 44.f : 60.f));
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(!puesta ? kPanel : ultimo == EnReferencias ? 0x3b3050 : 0x2f3438), P(6), !ref && meta ? ImDrawFlags_RoundCornersTop : 0);
        ImGui::SetNextItemAllowOverlap();
        const bool pulsa = ImGui::InvisibleButton("c", z);
        if (ImGui::IsItemHovered() && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1))) ultimo = ref ? EnReferencias : EnNada;
        if (pulsa && ref) {  // varias a la vez, igual que los clips
            const ImGuiIO& io = ImGui::GetIO();
            auto pos = [&](char q) { for (size_t k = 0; k < m.refs.size(); ++k) if (m.refs[k].id == q) return (int)k; return -1; };
            const int a = ancRef_.empty() ? -1 : pos(ancRef_[0]), n = pos(c.id);
            bool dentro = true;
            if (io.KeyShift && a >= 0) { refSel.clear(); for (int k = std::min(a, n); k <= std::max(a, n); ++k) refSel += m.refs[k].id; }
            else if (io.KeyCtrl || io.KeySuper || io.KeyAlt) {
                if (puesta) { refSel.erase(refSel.find(c.id), 1); dentro = false; }
                else refSel += c.id;
                ancRef_ = std::string(1, c.id);
            } else refSel = ancRef_ = std::string(1, c.id);
            if (dentro) { cam = c.id; nodo = -1; }
        } else if (pulsa) { cam = c.id; nodo = -1; }
        bool encima = false;
        if (ref && ImGui::BeginDragDropTarget()) { encima = cae(c.id); ImGui::EndDragDropTarget(); }
        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            cam = c.id;
            nodo = -1;
            menu = ref ? "refs" : "live";
            menuId = std::string(1, c.id);
            if (ref && !puesta) refSel = ancRef_ = menuId;
            abreMenu = true;
        }
        if (!ref && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) entradaDe = c.id;
        Tip(ref ? "Clip de referencia: ponlo en cualquier layout con «+ Capa». Clic: moverse por él en la línea de tiempo. Alt o Mayúsculas: elegir varias. Clic derecho: más opciones"
                : "Recuadro azul: en directo; verde: playback; rojo: grabando. Clic: elegirla para el color. Doble clic: configurarla. Clic derecho: más opciones");
        d->AddRectFilled(p, p + ImVec2(an, ai), C(0x0c0d0e), P(6), ImDrawFlags_RoundCornersTop);
        if (c.tex) Imagen(c.tex, c.w, c.h, p, p + ImVec2(an, ai));  // de una cámara, siempre el directo, también durante el playback
        else { Fuente f(12); const char* t = ref ? "Sin imagen" : "Sin señal"; d->AddText(p + (ImVec2(an, ai) - ImGui::CalcTextSize(t)) * .5f, C(kAmbar), t); }
        auto chapa = [&](const std::string& t, bool der, unsigned col, bool neg) {
            Fuente f(neg ? 12.f : 11.f, neg);
            const ImVec2 tz = ImGui::CalcTextSize(t.c_str()), q(der ? p.x + an - tz.x - P(14) : p.x + P(6), p.y + P(6));
            d->AddRectFilled(q, q + tz + ImVec2(P(8), P(4)), C(0x000000, .65f), P(3));
            d->AddText(q + ImVec2(P(4), P(2)), C(col), t.c_str());
        };
        chapa(ref ? NombreDe(c.id) : std::string(1, c.L()), false, 0xffffff, true);
        const bool sola = !ref && m.cams.size() > 1;  // con una sola cámara basta el botón de arriba
        const float tw = an - P(sola ? 80.f : 48.f);
        float alto = 0;
        if (ref) {
            ImGui::SetCursorScreenPos(p + ImVec2(P(8), ai + P(6)));
            TxtCorto(m.pr.NombreDe(c.play), tw, kTexto, 12, true);
            const Transporte* t = m.Tr(c.id);
            ImGui::SetCursorScreenPos(p + ImVec2(P(8), ai + P(23)));
            const bool sucio = m.borrador.count(c.play) != 0;
            TxtCorto(!c.clip.error.empty() ? c.clip.error : (t ? m.TcDe(*t, t->t) : "") + (sucio ? " · sin guardar" : ""), tw, c.clip.error.empty() && !sucio ? kGris : kAmbar, 11);
            d->AddRect(p, p + z, cam == c.id || encima ? C(0xc9a4ff) : C(puesta ? 0x9a86b8 : 0x5a4a70), P(6), encima ? P(3) : cam == c.id ? P(2) : 1.f);
            if (encima) { d->AddRectFilled(p, p + ImVec2(an, ai), C(0x101112, .7f), P(6)); Fuente f(12, true); const std::string t = NombreDe(c.id) + " · " + m.pr.NombreDe(trae); d->AddText(p + (ImVec2(an, ai) - ImGui::CalcTextSize(t.c_str())) * .5f, C(0xe6d6ff), t.c_str()); }
            ImGui::SetCursorScreenPos(p + ImVec2(an - P(30), ai + P(8)));
            if (Equis("x", "Quitar la referencia. El clip sigue en la biblioteca", 24, 27)) quita = c.id;
        } else {
            CaptureStatus s;
            if (c.vivo.cap) s = c.vivo.cap->GetStatus();
            const bool pl = !c.play.empty();
            if (c.rec) chapa(m.ensayo ? "● ENSAYO" : "● REC", true, m.ensayo ? kAmbar : 0xff6b5c, false);
            else if (c.dato.rec == 1) chapa("Cámara en REC", true, 0xffb0a8, false);
            else if (c.tex) chapa(c.vivo.sdi ? s.modeName : c.vivo.cap ? "Archivo" : "Carta", true, 0xd5e8da, false);
            const unsigned estado = c.rec ? kRojo : pl ? 0x4fb872 : kAcento;  // rojo grabando, verde en playback, azul en directo
            float mh = 0;
            if (meta) {
                ImGui::SetCursorScreenPos(p + ImVec2(0, z.y));
                MetaDe(c, an);
                mh = ImGui::GetCursorScreenPos().y - p.y - z.y;
            }
            alto = z.y + mh;
            d->AddRect(p, p + z + ImVec2(0, mh), C(estado, cam == c.id || c.rec || pl ? 1.f : .5f), P(6), cam == c.id ? P(2.5f) : P(1.2f));
            const Toma* t = c.vivo.sdi ? m.BuscaToma(c.vivo.ruta) : nullptr;
            const std::string de = c.vivo.sdi ? (t ? t->info.name : std::string("Tarjeta desconectada")) : c.vivo.ruta.empty() ? "Carta de prueba" : MediaFileName(c.vivo.ruta);
            ImGui::SetCursorScreenPos(p + ImVec2(P(8), ai + P(6)));
            TxtCorto(c.modelo, tw, kTexto, 12, true);
            ImGui::SetCursorScreenPos(p + ImVec2(P(8), ai + P(23)));
            TxtCorto(c.vivo.error.empty() ? de : c.vivo.error, tw, c.vivo.error.empty() ? kGris : kAmbar, 11);
            if (!c.vivo.error.empty()) Tip((de + ": " + c.vivo.error).c_str());
            ImGui::SetCursorScreenPos(p + ImVec2(P(8), ai + P(39)));
            const std::string mal = pl ? "" : m.NoCuadra(c);
            TxtCorto(pl ? "Playback: " + m.pr.NombreDe(c.play) : mal.empty() ? c.curva.substr(0, c.curva.find(" · ")) + " · EI " + c.ei : "La cámara dice " + mal, tw, pl ? kVerde : mal.empty() ? kGris : kAmbar, 11);
            if (!mal.empty()) Tip(("La señal dice " + mal + ", y aquí está puesto " + c.modelo + " · EI " + c.ei + ". Se cambia en «•••»").c_str());
            ImGui::SetCursorScreenPos(p + ImVec2(an - P(36), ai + P(16)));
            Bot q;
            q.w = q.h = 28;
            q.margen = 4;
            q.tip = "Toma SDI, cámara, curva y LUT box";
            if (Boton("•••", q)) { entradaDe = c.id; cam = c.id; }
            if (sola) {
                const std::string tip = c.rec ? "Parar la cámara " + std::string(1, c.L()) + ". Las demás siguen como estén" : "Grabar solo la cámara " + std::string(1, c.L());
                q.tip = tip.c_str();
                q.fondo = c.rec ? 0x3a1f1c : q.fondo;
                q.borde = c.rec ? 0xc0392b : 0;
                const ImVec2 r = p + ImVec2(an - P(68), ai + P(16)), o = r + ImVec2(P(14), P(14));
                ImGui::SetCursorScreenPos(r);
                if (Boton("##rec", q)) graba = c.id;
                if (c.rec) d->AddRectFilled(o - ImVec2(P(4), P(4)), o + ImVec2(P(4), P(4)), C(0xff6b5c), P(1));
                else d->AddCircleFilled(o, P(4.5f), C(0xa7adb3), 16);
            }
        }
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(ImVec2(z.x, std::max(z.y, alto)));
        Hueco(1, 1);
        ImGui::PopID();
    };
    for (auto& c : m.cams) tarjeta(c);
    if (!m.refs.empty()) {
        Txt("Referencias", kGris, 11);
        for (auto& c : m.refs) tarjeta(c);
    }
    // mientras se arrastra un clip, un hueco para hacer otra referencia. Vale soltarlo en cualquier sitio de la columna
    if (const ImGuiPayload* pl = ImGui::GetDragDropPayload(); pl && pl->IsDataType("clip")) {
        const char libre = m.RefLibre();
        const ImRect v = ImGui::GetCurrentWindow()->InnerRect;
        const ImVec2 z(an, P(56));
        ImVec2 p = ImGui::GetCursorScreenPos();
        p.y = std::max(v.Min.y, std::min(p.y, v.Max.y - z.y - P(2)));
        bool encima = false;
        if (libre) {
            if (ImGui::BeginDragDropTargetCustom(v, ImGui::GetID("columna"))) { encima = cae(libre); ImGui::EndDragDropTarget(); }
            if (ImGui::BeginDragDropTargetCustom(ImRect(p, p + z), ImGui::GetID("hueco"))) { encima = cae(libre) || encima; ImGui::EndDragDropTarget(); }
        }
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(encima ? 0x4a3d5e : 0x2a2533), P(6));
        d->AddRect(p, p + z, C(encima ? 0xc9a4ff : 0x7d68a0), P(6), P(encima ? 2.f : 1.2f));
        const std::string t = libre ? (encima ? NombreDe(libre) + " · " + m.pr.NombreDe(trae) : "Suelta aquí: " + NombreDe(libre)) : "Ya hay seis referencias", s = libre ? "" : "Suéltalo en la que quieras cambiar";
        const float alto = s.empty() ? 0 : P(9);
        { Fuente f(12, true); d->AddText(p + (z - ImGui::CalcTextSize(t.c_str())) * .5f - ImVec2(0, alto), C(0xe6d6ff), t.c_str()); }
        if (!s.empty()) { Fuente f(11); d->AddText(p + (z - ImGui::CalcTextSize(s.c_str())) * .5f + ImVec2(0, alto), C(kGris), s.c_str()); }
    }
    if (carga) {
        const bool nueva = !m.Busca(carga);
        std::vector<std::string> v = nueva ? ALos(clip) : std::vector<std::string>{clip};  // en el hueco, todos los elegidos que quepan
        for (const auto& x : v) {
            const char q = nueva ? m.RefLibre() : carga;
            if (!q) { Avisa("Caben seis referencias. No se han cargado todos los clips"); break; }
            if (m.CargaRef(q, x)) { cam = q; nodo = -1; }
        }
    }
    if (graba) m.Graba(!m.Cam(graba).rec, graba);
    if (quita) { m.QuitaRef(quita); if (cam == quita) { cam = m.cams[0].id; nodo = -1; } }
    refSel.erase(std::remove_if(refSel.begin(), refSel.end(), [&](char q) { return !m.Busca(q); }), refSel.end());
    if (ultimo == EnReferencias && pantalla == Principal && !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
        if (ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_A)) { refSel.clear(); for (const auto& c : m.refs) refSel += c.id; }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) refSel.clear();
        if (!refSel.empty() && (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))) {  // los clips siguen en la biblioteca
            for (char q : std::string(refSel)) m.QuitaRef(q);
            refSel.clear();
            if (!m.Busca(cam)) { cam = m.cams[0].id; nodo = -1; }
        }
        const auto v = ClipsDe(refSel);
        if (v.size() == 1 && ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_C)) { m.portapapeles = m.LookDeClip(v[0]); m.hayPortapapeles = true; Avisa("Look de " + m.pr.NombreDe(v[0]) + " copiado"); }
        if (!v.empty() && m.hayPortapapeles && ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_V)) { PegaLook(v); Avisa(v.size() == 1 ? "Look pegado en la referencia, sin guardar" : "Look pegado en " + std::to_string(v.size()) + " referencias, sin guardar"); }
    }
    ImGui::EndChild();
}

// ------------------------------------------------------------------ la metadata debajo de cada entrada
namespace {
std::string CortoCampo(const std::string& k) {
    static const std::map<std::string, const char*> v = {{"cnum", "Clip"}, {"wb", "WB"}, {"obt", "Obt."}, {"fps", "FPS"}, {"pfps", "FPS proy."}, {"lens", "Lente"}, {"focal", "Focal"}, {"stop", "Diafr."}, {"filt", "Filtros"}, {"foco", "Foco"}, {"mod", "Modelo"}, {"serie", "Serie"}};
    const auto i = v.find(k);
    const Campo* c = BuscaCampo(k);
    return i != v.end() ? i->second : c ? c->nombre : k;
}
// Los que se pueden enseñar debajo de una entrada: los de la cámara
const std::vector<std::string> kCamposMeta = {"reel", "cnum", "ei", "nd", "wb", "tint", "obt", "fps", "pfps", "filt", "lens", "focal", "stop", "foco", "desq", "tilt", "roll", "mod", "serie"};
}  // namespace
void Interfaz::VentanaMeta() {
    ImGui::SetNextWindowPos(metaP_, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(8), P(8)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(2), P(6)));
    if (ImGui::BeginPopup("meta")) {
        const int r = Segmentos("cuanta", {"Oculta", "Una línea", "Completa"}, meta, {"Solo la imagen", "Solo el reel y el clip", "El próximo clipname y los campos que elijas"}, 28, true, 250);
        if (r >= 0) meta = r;
        if (meta == 2) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(2), 0));
            const float an = std::floor((P(250) - P(2)) / 2);
            for (size_t i = 0; i < kCamposMeta.size(); ++i) {
                const std::string& k = kCamposMeta[i];
                if (i % 2) ImGui::SameLine();
                const bool fijo = i < 2;  // el reel y el clip van siempre, y los primeros
                const auto en = std::find(metaCampos.begin(), metaCampos.end(), k);
                const bool on = fijo || en != metaCampos.end();
                const ImVec2 p = ImGui::GetCursorScreenPos(), z(an, P(27));
                if (ImGui::InvisibleButton(k.c_str(), z) && !fijo) { if (on) metaCampos.erase(en); else metaCampos.push_back(k); }
                ImDrawList* d = ImGui::GetWindowDrawList();
                if (ImGui::IsItemHovered() && !fijo) d->AddRectFilled(p, p + z, C(0x3f454b), P(4));
                if (on) { d->PathLineTo(p + ImVec2(P(7), P(13.5f))); d->PathLineTo(p + ImVec2(P(10.5f), P(17))); d->PathLineTo(p + ImVec2(P(17), P(9.5f))); d->PathStroke(C(fijo ? kGris2 : kVerde), 0, S * 1.8f); }
                const char* n = k == "cnum" ? "Clip" : BuscaCampo(k)->nombre;
                const ImVec2 t = ImGui::CalcTextSize(n);
                ImGui::PushStyleColor(ImGuiCol_Text, C(on ? kTexto : 0xb4babf));
                ImGui::RenderTextEllipsis(d, p + ImVec2(P(24), std::floor((z.y - t.y) / 2)), p + z, p.x + z.x, n, nullptr, &t);
                ImGui::PopStyleColor();
            }
            ImGui::PopStyleVar();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}
// Lo que manda la cámara se lee; lo que no llega se escribe aquí mismo
void Interfaz::MetaDe(Camara& c, float w) {
    m.MiraReel(c);
    ImGui::PushID("meta");
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    bool suyo = false;
    const std::string prox = m.Proximo(c, &suyo);
    const bool campos = !suyo && c.nombra;
    std::vector<std::string> v;
    if (!campos) v = {"reel", "cnum"};
    if (meta == 2) for (const auto& k : metaCampos) if (k != "reel" && k != "cnum") v.push_back(k);
    const float g = P(6), an = std::floor((w - 3 * g) / 2), al = P(24);
    const int filas = ((int)v.size() + 1) / 2;
    const float alto = (meta == 2 ? P(17) : 0) + (campos ? al + P(3) : 0) + filas * (al + P(3)) + P(5);
    d->AddRectFilled(o, o + ImVec2(w, alto), C(kPanel), P(6), ImDrawFlags_RoundCornersBottom);
    float y = o.y;
    if (meta == 2) {
        ImGui::SetCursorScreenPos(ImVec2(o.x + P(8), y));
        const bool ens = c.rec && m.ensayo;
        TxtCorto(ens ? "Ensayo · no cuenta" : c.rec ? "Grabando" : std::string("Próximo clip") + (!suyo ? "" : c.clipDe == Camara::Imagen_ ? " · leído en la imagen" : c.clipDe == Camara::Red_ ? " · por red" : " · por SDI"), w - P(16), ens ? kAmbar : c.rec ? 0xff6b5c : kGris, 11);
        Tip(suyo ? "El nombre lo dice la cámara" : "Cómo se llamará el próximo clip. Se cambia aquí, o en el «•••» para hacerlo con campos");
        y += P(17);
    }
    if (campos) {
        ImGui::SetCursorScreenPos(ImVec2(o.x + g, y));
        if (ImGui::InvisibleButton("nom", ImVec2(w - 2 * g, al))) entradaDe = c.id;
        Tip("Se hace con los campos de la claqueta que has elegido. Clic: cambiarlos");
        ImGui::SetCursorScreenPos(ImVec2(o.x + P(8), y));
        TxtCorto(prox, w - P(16), kTexto, 12, true, 24);
        y += al + P(3);
    }
    for (size_t i = 0; i < v.size(); ++i) {
        const std::string& k = v[i];
        const std::string clave = std::string(1, c.id) + k;
        const bool nombre = k == "reel" || k == "cnum";
        const ImVec2 p(o.x + g + (i % 2) * (an + g), y + (i / 2) * (al + P(3))), z(an, al);
        if (donde) (*donde)[clave] = p + z / 2;
        ImGui::PushID(k.c_str());
        ImGui::SetCursorScreenPos(p);
        if (metaEd_ == clave) {
            if (metaFoco_) { ImGui::SetKeyboardFocusHere(); metaFoco_ = false; metaFija_ = true; }
            const bool intro = Texto("ed", metaTxt_, an / S, 24, nullptr, kFondo, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            const bool fuera = ImGui::IsItemDeactivated();
            const int paso = !nombre ? 0 : ImGui::IsKeyPressed(ImGuiKey_UpArrow) ? 1 : ImGui::IsKeyPressed(ImGuiKey_DownArrow) ? -1 : 0;
            if (paso && !metaFija_) {
                if (k == "reel") m.PonMeta(c, k, ReelMas(metaTxt_.empty() ? c.reel : metaTxt_, paso));
                else { m.PonMeta(c, k, metaTxt_); m.PonMeta(c, k, ClipNum(c.cl + paso)); }
                bool q = false;
                metaTxt_ = m.Meta(c, k, q);
                if (ImGuiInputTextState* s = ImGui::GetInputTextState(ImGui::GetItemID())) s->ReloadUserBufAndSelectAll();
            }
            metaFija_ = false;
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) metaEd_.clear();
            else if (intro || fuera) { m.PonMeta(c, k, metaTxt_); metaEd_.clear(); }
        } else {
            bool llega = false;
            const std::string t = m.Meta(c, k, llega);
            const bool toca = !llega && !(c.rec && nombre);
            if (ImGui::InvisibleButton("v", z) && toca) { metaEd_ = clave; metaTxt_ = t; metaFoco_ = true; }
            const bool enc = ImGui::IsItemHovered() && toca;
            if (toca) d->AddRectFilled(p, p + z, C(enc ? kCampo2 : kCampo), P(4));
            if (enc) ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
            const std::string n = CortoCampo(k);
            Fuente f(11);
            const float tn = ImGui::CalcTextSize(n.c_str()).x;
            d->AddText(p + ImVec2(P(6), std::floor((al - ImGui::GetFontSize()) / 2)), C(kGris2), n.c_str());
            ImGui::SetCursorScreenPos(p + ImVec2(P(10) + tn, 0));
            const bool mal = k == "ei" && llega && t != c.ei;
            TxtCorto(t, std::max(P(10), an - tn - P(14)), mal ? kAmbar : kTexto, 12, nombre, 24);
            ImGui::SetCursorScreenPos(p);
            Tip(llega ? (n + " " + t + ". Lo dice la cámara").c_str() : c.rec && nombre ? "Grabando no se cambia" : k == "reel" ? "Clic para escribirlo; ↑ y ↓ pasan a la tarjeta siguiente o a la anterior. Al cambiarlo, el clip vuelve a C001" : k == "cnum" ? "Clic para escribirlo; ↑ y ↓ suben o bajan uno" : k == "ei" ? "El que está puesto en la entrada. Clic para cambiarlo" : k == "filt" ? "El de la claqueta. Clic para escribirlo" : "No llega de la cámara. Clic para escribirlo: se guarda con cada clip");
        }
        ImGui::PopID();
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(o + ImVec2(0, alto));
}

// ------------------------------------------------------------------ datos auxiliares de la señal
namespace {
std::string QueEs(const AncPacket& p) {
    if (p.did == 0x52 && p.sdid == 0x4D) return "REC de ARRI";
    if (p.did == 0x44 && p.sdid == 0x04) return "Metadatos de ARRI";
    if (p.did == 0x60 && p.sdid == 0x60) return "Timecode";
    if (p.did == 0x41 && p.sdid == 0x01) return "Formato de la señal";
    if (p.did == 0x61) return "Subtítulos";
    if (p.did == 0x41 && p.sdid == 0x05) return "Formato de imagen (AFD)";
    if ((p.did & 0xF0) == 0xE0 || (p.did & 0xF0) == 0xA0) return "Audio";
    return "Sin identificar";
}
}  // namespace
void Interfaz::VentanaDatos() {
    if (!AbreVentana("v_datos", 1000, 640)) return;
    if (Cabecera("Datos de la señal SDI", "", "Cerrar", false)) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(16)));
    ImGui::BeginChild("cont", ImGui::GetContentRegionAvail(), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(10), P(10)));
    std::vector<std::string> n;
    std::vector<char> ids;
    int act = -1;
    for (const auto& c : m.cams) if (c.vivo.sdi) { if (c.id == datosDe) act = (int)ids.size(); ids.push_back(c.id); n.push_back(NombreDe(c.id) + " · " + c.modelo); }
    if (act < 0 && !ids.empty()) { act = 0; datosDe = ids[0]; }
    if (ids.empty()) Parrafo("Aquí se ve todo lo que manda la cámara escondido en la señal: si está grabando, el nombre del clip, el EI… Hace falta una cámara que entre por una toma SDI.", kGris, 13);
    else {
        Camara& c = m.Cam(datosDe);
        AncReader* a = c.vivo.cap ? c.vivo.cap->Anc() : nullptr;
        const bool guarda = m.registra != 0;
        ImGui::BeginDisabled(guarda);
        const int r = Desplegable("cual", n[act], n, 260);
        if (r >= 0) datosDe = ids[r];
        ImGui::EndDisabled();
        ImGui::SameLine();
        {
            const SignalData& s = c.dato;
            const float an = ImGui::GetContentRegionAvail().x;
            TxtCorto(!a ? "Sin señal" : !s.hanc && !s.vanc ? "No llega ningún dato" : (s.brand.empty() ? "Marca sin identificar" : s.brand) + (s.rec < 0 ? " · no dice si graba" : s.rec ? " · en REC" : " · en espera") + (s.clip.empty() ? "" : " · " + s.clip) + (s.hanc ? "" : " · solo VANC: esta tarjeta no entrega el HANC"), an, s.rec == 1 ? 0xff6b5c : kTexto, 13, false, 30);
        }
        // ---- guardar
        Bot b;
        b.w = 190;
        if (!guarda) {
            b.fondo = kAzul;
            b.texto = 0xffffff;
            b.tip = "Escribe en un archivo de texto cada dato que cambie, con su momento. Sirve para descubrir lo que mandan las cámaras sin documentar";
            ImGui::BeginDisabled(!a);
            if (Boton("Guardar en un archivo", b)) m.Registra(datosDe, notaDatos);
            ImGui::EndDisabled();
            ImGui::SameLine();
            Texto("nota", notaDatos, 300, 30, "Cámara y firmware");
            Tip("Modelo de la cámara y versión de firmware. Se escribe al principio del archivo");
            ImGui::SameLine();
            b = Bot();
            if (Boton("Abrir la carpeta", b)) { plat::MakeDir(plat::ConfigPath("Datos SDI")); plat::OpenFolder(plat::ConfigPath("Datos SDI")); }
        } else {
            b.fondo = 0x3a1f1c;
            b.borde = 0xc0392b;
            if (Boton("Dejar de guardar", b)) m.ParaRegistro();
            else {
                ImGui::SameLine();
                b = Bot();
                b.w = 130;
                b.tip = "Púlsalo a la vez que el REC de la cámara";
                AncReader* q = m.Cam(m.registra).vivo.cap ? m.Cam(m.registra).vivo.cap->Anc() : nullptr;
                if (Boton("REC pulsado", b) && q) q->Marca("REC");
                ImGui::SameLine();
                b.tip = "Púlsalo a la vez que paras la cámara";
                if (Boton("Paro pulsado", b) && q) q->Marca("PARO");
                ImGui::SameLine();
                Texto("marca", marcaDatos, 220, 30, "EI 1600");
                Tip("Lo que acabas de cambiar en la cámara: «EI 1600», «ND 0.6»… Intro para anotarlo");
                const bool intro = ImGui::IsItemDeactivatedAfterEdit() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
                ImGui::SameLine();
                b.w = 80;
                b.tip = nullptr;
                if ((Boton("Anotar", b) || intro) && q && !marcaDatos.empty()) { q->Marca(marcaDatos); marcaDatos.clear(); }
                ImGui::SameLine();
                TxtFila(MinSeg(m.Reloj() - m.tRegistro) + " · " + std::to_string((m.bytesRegistro + 1023) / 1024) + " kB", kGris, 12, false, 30);
            }
        }
        if (!m.archivoRegistro.empty()) { TxtCorto((guarda ? "Guardando en " : "Guardado en ") + m.archivoRegistro, ImGui::GetContentRegionAvail().x, kGris2, 11); Hueco(1, 2); }
        // ---- lo que llega
        const auto tipos = a ? a->Kinds() : std::vector<AncKind>();
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(P(8), P(5)));
        if (ImGui::BeginTable("anc", 6, ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH, ImGui::GetContentRegionAvail())) {
            ImGui::TableSetupScrollFreeze(0, 1);
            const std::pair<const char*, float> col[] = {{"Dato", 190}, {"DID · SDID", 80}, {"Sitio", 100}, {"Llegan", 80}, {"Cambian", 80}, {"Lo último", 0}};
            for (const auto& x : col) ImGui::TableSetupColumn(x.first, x.second ? ImGuiTableColumnFlags_WidthFixed : ImGuiTableColumnFlags_WidthStretch, P(x.second));
            ImGui::TableNextRow();
            for (int i = 0; i < 6; ++i) { ImGui::TableSetColumnIndex(i); Txt(col[i].first, kGris, 11); }
            for (const auto& k : tipos) {
                const AncPacket& p = k.last;
                ImGui::TableNextRow();
                char t[64];
                ImGui::TableSetColumnIndex(0); const std::string q = QueEs(p); Txt(q, q == "Sin identificar" ? kAmbar : kTexto, 12);
                snprintf(t, sizeof(t), "%02X · %02X", p.did, p.sdid);
                ImGui::TableSetColumnIndex(1); Txt(t, kTexto, 12);
                snprintf(t, sizeof(t), "%s %s · %u", p.hanc ? "HANC" : "VANC", p.y ? "Y" : "C", p.line);
                ImGui::TableSetColumnIndex(2); Txt(t, kGris, 12);
                ImGui::TableSetColumnIndex(3); Txt(std::to_string(k.count), kGris, 12);
                ImGui::TableSetColumnIndex(4); Txt(std::to_string(k.changes), k.changes ? kTexto : kGris2, 12);
                ImGui::TableSetColumnIndex(5);
                std::string h;
                for (size_t i = 0; i < p.d.size() && i < 64; ++i) { snprintf(t, sizeof(t), "%02X ", p.d[i]); h += t; }
                TxtCorto(h, ImGui::GetContentRegionAvail().x, kGris, 12);
            }
            ImGui::EndTable();
        }
        ImGui::PopStyleVar();
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    CierraDialogo();
}

void Interfaz::SueltaCamara(const Camara& c, Aparato& a, float w, float h) {
    Bot b;
    b.w = w;
    b.h = h;
    b.pt = 12;
    b.margen = 6;
    b.fondo = a.suelta ? kAzul : kCampo2;
    b.texto = a.suelta ? 0xffffff : kTexto;
    b.tip = a.suelta ? "Vuelve a entrar en la cámara. Antes hay que salir del otro programa" : c.rec ? "Mientras graba no se suelta" : "Deja la cámara a otro programa, por ejemplo en un iPad, hasta que pulses «Conectar». En este ordenador se suelta sola al pasar a otro programa: se cambia en Ajustes › General";
    ImGui::BeginDisabled(c.rec && !a.suelta);
    if (Boton(a.suelta ? "Conectar##suelta" : "Soltar##suelta", b)) a.suelta = !a.suelta;
    ImGui::EndDisabled();
}
// Cómo se llamará el próximo clip: primero, lo que diga la cámara
void Interfaz::ProximoDe(Camara& c) {
    m.MiraReel(c);
    bool suyo = false;
    const std::string n = m.Proximo(c, &suyo);
    TxtFila("Próximo clipname", kGris, 12, false, 24);
    ImGui::SameLine();
    TxtFila(n, kTexto, 14, true, 24);
    bool igual = false;
    for (const auto& q : m.cams) igual = igual || (q.id != c.id && m.Proximo(q) == n);
    const std::string de = igual ? "Otra cámara se llamaría igual" : !suyo ? "" : c.clipDe == Camara::Imagen_ ? "Leído en la imagen" : c.clipDe == Camara::Red_ ? "Lo dice la cámara, por red" : "Lo dice la cámara, por SDI";
    if (!de.empty()) { float t; { Fuente f(12); t = ImGui::CalcTextSize(de.c_str()).x; } Derecha(t); TxtFila(de, igual ? kAmbar : 0x6fd38f, 12, false, 24); }
    ImGui::BeginGroup();
    Rotulo("Si la cámara no lo dice", "Primero vale el que manda la cámara; si no, el leído en la imagen. Esto es para cuando no hay ninguno. El reel y el clip se escriben en la propia entrada");
    const int s = Segmentos("nombra", {"Con el reel y el clip", "Con campos"}, c.nombra, {}, 28, true, 280);
    if (s >= 0) { c.nombra = s; m.guardaYa = true; }
    ImGui::EndGroup();
    if (!c.nombra) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(5), P(6)));
    int quita = -1, de_ = -1, a = -1;
    auto nombre = [](const std::string& k) { return std::string(k == "cnum" ? "Clip" : BuscaCampo(k) ? BuscaCampo(k)->nombre : k); };
    const float fin = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    for (int i = 0; i < (int)c.cps.size(); ++i) {
        ImGui::PushID(i);
        const std::string t = nombre(c.cps[i]);
        const float w = ImGui::CalcTextSize(t.c_str()).x + P(38);
        if (i && ImGui::GetItemRectMax().x + P(5) + w < fin) ImGui::SameLine();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, p + ImVec2(w, P(26)), C(kCampo2), P(13));
        ImGui::InvisibleButton("c", ImVec2(w - P(24), P(26)));
        Tip("Arrástralo para cambiar el orden");
        ImGui::GetWindowDrawList()->AddText(p + ImVec2(P(11), std::floor((P(26) - ImGui::GetFontSize()) / 2)), C(kTexto), t.c_str());
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("cp", &i, sizeof(i)); ImGui::EndDragDropSource(); }
        if (ImGui::BeginDragDropTarget()) { if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("cp")) { de_ = *(const int*)pl->Data; a = i; } ImGui::EndDragDropTarget(); }
        ImGui::SameLine(0, 0);
        if (Equis("q", "Quitar el campo", 22, 26) && c.cps.size() > 1) quita = i;
        ImGui::PopID();
    }
    if (ImGui::GetItemRectMax().x + P(200) < fin) ImGui::SameLine();
    std::vector<std::string> ids, ns;
    for (const char* k : {"d", "sc", "sh", "tk", "cam", "reel", "cnum", "loc", "ie", "dn", "uni", "ep"}) if (std::find(c.cps.begin(), c.cps.end(), k) == c.cps.end()) { ids.push_back(k); ns.push_back(nombre(k)); }
    const int r = Desplegable("mascp", "+ Campo", ns, 86, 26, kCampo, nullptr, 12);
    if (r >= 0) { c.cps.push_back(ids[r]); m.guardaYa = true; }
    ImGui::SameLine();
    const std::vector<std::string> sp = {"Con _", "Con -", "Todo junto"}, sv = {"_", "-", ""};
    int k = 0;
    for (int i = 0; i < 3; ++i) if (sv[i] == c.sep) k = i;
    k = Desplegable("sepcp", sp[k], sp, 96, 26, kCampo, "Lo que va entre un campo y otro", 12);
    if (k >= 0) { c.sep = sv[k]; m.guardaYa = true; }
    if (quita >= 0) c.cps.erase(c.cps.begin() + quita);
    if (de_ >= 0 && a >= 0 && de_ != a) { const auto x = c.cps[de_]; c.cps.erase(c.cps.begin() + de_); c.cps.insert(c.cps.begin() + a, x); }
    ImGui::PopStyleVar();
}
// Leer lo que la cámara escribe en su imagen. Los recuadros se ven solo aquí: ni en el directo ni en las salidas
void Interfaz::LeeImagen(Camara& c, ImVec2 p, ImVec2 z) {
    auto corto = [](const std::string& k) { return k == "rec" ? std::string("REC") : k == "clip" ? std::string("Clipname") : CortoCampo(k); };
    const auto que = m.QueLee(c);
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (!c.tex) cajaCoge_.clear();
    std::string faltan;
    std::vector<std::pair<std::string, Caja>> v;
    int sin = 0;
    for (const auto& k : que) {
        const Caja* q = m.CajaDe(c, k);
        Caja x = q ? *q : Caja{.38f, .3f + .1f * sin, .24f, .08f, false};
        if (!q) ++sin;
        if (q || (c.tBusca > 0 && !c.buscando)) v.push_back({k, x});
        if (!m.SeLee(c, k)) faltan += (faltan.empty() ? "" : ", ") + corto(k);
    }
    if (c.tex && z.x > 1) {
        const ImVec2 vuelve = ImGui::GetCursorScreenPos(), mo = ImGui::GetIO().MousePos;
        ImGui::SetCursorScreenPos(p);
        ImGui::InvisibleButton("recuadros", z);
        const bool enc = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        static ImVec2 m0;
        static Caja c0;
        auto rect = [&](const Caja& q, ImVec2& a, ImVec2& b) { a = p + ImVec2(q.x * z.x, q.y * z.y); b = a + ImVec2(q.w * z.x, q.h * z.y); };
        if (!act && !cajaCoge_.empty()) {
            if (const Caja* q = m.CajaDe(c, cajaCoge_)) { const Caja x = *q; m.PonCaja(c, cajaCoge_, x); }  // al soltarlo, se vuelve a leer ahí
            cajaCoge_.clear();
        }
        int sobre = -1, borde = 0;
        for (int i = (int)v.size() - 1; i >= 0 && sobre < 0 && !act; --i) { ImVec2 a, b; rect(v[i].second, a, b); borde = Borde(a, b, mo); if (borde) sobre = i; }
        if (enc && sobre >= 0) { Cursor(borde); if (ImGui::IsMouseClicked(0)) { cajaCoge_ = v[sobre].first; zonaCoge_ = borde; m0 = mo; c0 = v[sobre].second; } }
        if (act && !cajaCoge_.empty() && ImGui::IsMouseDragging(0, 1)) {
            const float dx = (mo.x - m0.x) / z.x, dy = (mo.y - m0.y) / z.y;
            float x0 = c0.x, y0 = c0.y, x1 = c0.x + c0.w, y1 = c0.y + c0.h;
            if (zonaCoge_ == 16) { const float ax = std::clamp(dx, -x0, 1 - x1), ay = std::clamp(dy, -y0, 1 - y1); x0 += ax; x1 += ax; y0 += ay; y1 += ay; }
            else {
                if (zonaCoge_ & 1) x0 = std::clamp(x0 + dx, 0.f, x1 - .01f);
                if (zonaCoge_ & 2) x1 = std::clamp(x1 + dx, x0 + .01f, 1.f);
                if (zonaCoge_ & 4) y0 = std::clamp(y0 + dy, 0.f, y1 - .01f);
                if (zonaCoge_ & 8) y1 = std::clamp(y1 + dy, y0 + .01f, 1.f);
            }
            Cursor(zonaCoge_);
            const Caja n{x0, y0, x1 - x0, y1 - y0, true};
            if (Caja* q = m.CajaDe(c, cajaCoge_)) *q = n;
            else m.PonCaja(c, cajaCoge_, n);
        }
        for (const auto& x : v) {
            ImVec2 a, b;
            rect(x.first == cajaCoge_ && m.CajaDe(c, x.first) ? *m.CajaDe(c, x.first) : x.second, a, b);
            const bool ok = m.SeLee(c, x.first);
            const unsigned col = ok ? 0x6fd38f : kAmbar;
            d->AddRect(a, b, C(col), P(3), 0, P(1.5f));
            Fuente f(10, true);
            const std::string t = corto(x.first);
            const ImVec2 ts = ImGui::CalcTextSize(t.c_str());
            const ImVec2 q(a.x, b.y + ts.y + P(2) > p.y + z.y ? a.y - ts.y - P(2) : b.y);
            d->AddRectFilled(q, q + ts + ImVec2(P(8), P(2)), C(col), P(2));
            d->AddText(q + ImVec2(P(4), P(1)), C(0x101112), t.c_str());
        }
        ImGui::SetCursorScreenPos(vuelve);
    }
    bool on = c.lee;
    if (Casilla("lee", "Leer el REC y el clipname en la imagen", on, "Para cuando no llegan por la señal. La cámara tiene que sacar sus datos en la imagen. El programa los busca solo, y los recuadros se guardan para cada modelo de cámara. Medido solo con la ALEXA 35")) m.PonLee(c, on);
    const std::string mal = que.empty() ? "" : m.ErrorLector();
    const std::string dice = que.empty() ? "" : !mal.empty() ? mal : !c.tex ? "Sin señal" : c.buscando ? "Buscando…" : faltan.empty() ? "Se lee bien" : c.tBusca < 0 ? "" : "No encuentra: " + faltan;
    if (!dice.empty()) {
        float t;
        { Fuente f(12); t = ImGui::CalcTextSize(dice.c_str()).x; }
        const bool otra = !faltan.empty() && mal.empty() && c.tex && !c.buscando && c.tBusca > 0;
        Derecha(std::min(t + P(otra ? 108.f : 0.f), ImGui::GetContentRegionAvail().x - P(8)));
        TxtFila(dice, faltan.empty() && mal.empty() ? 0x6fd38f : kAmbar, 12, false, 20);
        if (!faltan.empty() && mal.empty()) Tip("Arrastra su recuadro hasta donde salga ese dato");
        if (otra) { ImGui::SameLine(); Bot b; b.h = 22; b.w = 100; b.pt = 12; b.margen = 4; b.tip = "En toda la imagen, desde el principio"; if (Boton("Buscar otra vez", b)) m.BuscaYa(c); }
    }
    if (que.empty()) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(5), P(6)));
    std::string quita;
    const float fin = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    for (size_t i = 0; i < que.size(); ++i) {
        const std::string& k = que[i];
        ImGui::PushID(k.c_str());
        const auto l = c.leido.find(k);
        std::string t = l == c.leido.end() ? "" : l->second.v;
        if (k == "rec") { const int r = c.graba ? c.graba->OjoDice() : -1; t = r >= 0 ? r ? "Grabando" : "En espera" : t.empty() ? "" : t == "1" ? "Grabando" : "En espera"; }
        if (t.empty()) t = "—";
        const bool ok = m.SeLee(c, k), x = i >= (c.lee ? 2u : 0u);
        const std::string n = corto(k);
        Fuente f(12);
        const float tn = ImGui::CalcTextSize(n.c_str()).x, w = tn + ImGui::CalcTextSize(t.c_str()).x + P(x ? 44.f : 28.f);
        if (i && ImGui::GetItemRectMax().x + P(5) + w < fin) ImGui::SameLine();
        const ImVec2 q = ImGui::GetCursorScreenPos();
        d->AddRectFilled(q, q + ImVec2(w, P(26)), C(kCampo2), P(13));
        const float y = std::floor(q.y + (P(26) - ImGui::GetFontSize()) / 2);
        d->AddText(ImVec2(q.x + P(11), y), C(kGris), n.c_str());
        d->AddText(ImVec2(q.x + P(16) + tn, y), C(ok ? k == "rec" && t == "Grabando" ? 0xff6b5c : kTexto : kAmbar), t.c_str());
        ImGui::InvisibleButton("c", ImVec2(w - (x ? P(22) : 0), P(26)));
        Tip(k == "rec" ? "Cuando ya lo ha visto en espera y grabando, compara cada cuadro y el trigger es exacto" : k == "clip" ? "En espera, la ALEXA 35 enseña el último clip: el próximo es el siguiente" : "Se busca por su etiqueta, y se guarda con cada clip");
        if (x) { ImGui::SameLine(0, 0); if (Equis("q", "Dejar de leerlo", 20, 26)) quita = k; }
        ImGui::PopID();
    }
    std::vector<std::string> ids, ns;
    for (const auto& k : CamposLeidos()) if (std::find(c.leeM.begin(), c.leeM.end(), k) == c.leeM.end()) { ids.push_back(k); ns.push_back(BuscaCampo(k)->nombre); }
    if (!ids.empty()) {
        if (ImGui::GetItemRectMax().x + P(105) < fin) ImGui::SameLine();
        const int r = Desplegable("masle", "+ Metadata", ns, 100, 26, kCampo, "Solo lo que quieras que lea. Se busca por su etiqueta, como «EI» o «ND»", 12);
        if (r >= 0) { c.leeM.push_back(ids[r]); c.tBusca = -1e9; m.guardaYa = true; }
    }
    if (!quita.empty()) { c.leeM.erase(std::remove(c.leeM.begin(), c.leeM.end(), quita), c.leeM.end()); c.leido.erase(quita); m.guardaYa = true; }
    ImGui::PopStyleVar();
}
// Lo que cuelga de la cámara por red
void Interfaz::AparatosDe(Camara& c) {
    const float w = ImGui::GetContentRegionAvail().x;
    TxtFila("Aparatos", kTexto, 13, true, 24);
    if (c.ap.empty()) { ImGui::SameLine(); TxtFila("Ninguno", kGris, 12, false, 24); }
    Derecha(P(92));
    std::vector<std::string> n;
    for (const auto& x : Aparatos()) n.push_back(x.nombre);
    const int mas = Desplegable("masap", "+ Aparato", n, 92, 24, kCampo2, "LUT boxes, monitores SmallHD y la propia cámara. Todos los de esta lista van con el look de esta cámara", 12);
    if (mas >= 0) {
        const std::string t = Aparatos()[mas].id;
        if (t != "cam" || !m.PorRed(c)) { Aparato a; a.t = t; if (t == "cam" && c.modelo.find("VENICE") == 0) a.usuario = "admin"; c.ap.push_back(a); }
    }
    int fuera = -1;
    for (size_t i = 0; i < c.ap.size(); ++i) {
        Aparato& a = c.ap[i];
        ImGui::PushID((int)i);
        {
            Tarjeta tj("ap", 0x26292c, 8);
            std::string nom;
            for (const auto& x : Aparatos()) if (a.t == x.id) nom = x.nombre;
            const bool cam_ = a.t == "cam", son = MarcaRed(c.modelo) == CamaraRed::Sony, ven = son || MarcaRed(c.modelo) == CamaraRed::Venice || MarcaRed(c.modelo) == CamaraRed::Fx9, falta = cam_ && !a.ip.empty() && m.FaltaSony(c);
            TxtFila(nom, kTexto, 13, false, 22);
            ImGui::SameLine(0, P(10));
            const std::string e = a.ip.empty() ? "Falta la IP" : !cam_ ? "Se guarda, pero aún no se conecta" : c.er.dentro ? c.er.modelo.empty() ? "Conectada" : "Conectada · " + c.er.modelo : c.er.nota.empty() ? "Conectando…" : c.er.nota;
            const bool solt = cam_ && !a.ip.empty() && MarcaRed(c.modelo) >= 0;
            TxtCorto(e, ImGui::GetContentRegionAvail().x - P(solt ? 118 : 28), cam_ && c.er.dentro ? 0x6fd38f : kAmbar, 12, false, 22);
            Derecha(P(solt ? 112 : 22));
            if (falta) {
                Bot b;
                b.w = 82; b.h = 22; b.pt = 12; b.margen = 6;
                b.borde = 0xd9a93a;
                b.tip = "Hay que aceptarlas una vez, antes de conectar una FX3, una FX6 o una BURANO";
                if (Boton("Condiciones", b) || (sonyVisto != a.ip && !ImGui::IsAnyItemActive())) { verSony = true; sonyVisto = a.ip; }  // la primera vez, sola
                ImGui::SameLine(0, P(8));
            } else if (solt) { SueltaCamara(c, a, 82, 22); ImGui::SameLine(0, P(8)); }
            if (Equis("x", "Quitar", 22, 22)) fuera = (int)i;
            const float wt = ImGui::GetContentRegionAvail().x / S;
            auto texto = [&](const char* id, const char* r, std::string& v, float an, const char* pista, const char* tip = nullptr, bool tapa = false) {
                ImGui::BeginGroup();
                Rotulo(r, tip);
                Texto(id, v, an, 30, pista, kCampo, tapa ? ImGuiInputTextFlags_Password : 0);
                ImGui::EndGroup();
            };
            auto elige = [&](const char* id, const char* r, std::string& v, const std::vector<std::string>& op, float an, const char* tip) {
                ImGui::SameLine();
                ImGui::BeginGroup();
                Rotulo(r, tip);
                const int k = Desplegable(id, v, op, an);
                if (k >= 0) v = op[k];
                ImGui::EndGroup();
            };
            const float an = cam_ && !ven ? wt : (wt - 30) / 4;
            if (cam_ && !ven) {
                texto("ip", "IP", a.ip, (wt - 10) / 2, "172.16.10.20", "La de la cámara. También vale a través de un BitBox, un Spudnik o un Set Link Nano, si están en la misma red");
            } else if (cam_) {
                const std::string era = a.ip + "|" + a.usuario + "|" + a.clave;
                const char* donde = son ? "En la cámara, en su menú de red: «Access Authen. Info» en la FX3 y «Show Authentication» en la BURANO. Si tiene apagado «Access Authentication», déjalos vacíos y acepta «Project X» en su pantalla" : "La de su Web Remote: en la cámara, Technical › Authentication. Se guarda en este ordenador";
                texto("ip", "IP", a.ip, an * 2, "172.16.10.20", son ? "La de la cámara. Solo deja entrar a un programa a la vez" : "La de la cámara. Solo deja entrar a uno a la vez: cierra su página web si la tienes abierta");
                ImGui::SameLine();
                texto("us", "Usuario", a.usuario, an, son ? "" : "admin", son ? donde : nullptr);
                ImGui::SameLine();
                texto("cl", "Contraseña", a.clave, an, "", donde, true);
                if (era != a.ip + "|" + a.usuario + "|" + a.clave) { a.huella.clear(); c.redDe.clear(); }  // al cambiar su contraseña, la cámara cambia también de huella
            } else {
                texto("ip", "IP", a.ip, an, "172.16.10.2");
                elige("rec", "Look que recibe", a.recibe, {"SDR", "HDR"}, an, "Si el look tiene las dos salidas, cuál se le manda. Siempre recibe el log de la cámara");
                if (a.t != "hd") {
                    elige("man", "Quién manda en el rango", a.manda, {"Programa", "Caja"}, an, "Si manda el programa, se impone a lo que diga la app del fabricante y avisa si alguien lo cambia");
                    elige("sal", "Sale hacia el monitor", a.sale, {"Legal", "Full"}, an, "Los niveles de la salida de la caja");
                }
            }
            if (cam_) TxtFila(MarcaRed(c.modelo) == CamaraRed::Fx9 ? "Da el REC y los datos del clip. Sus mandos solo se ven. Sin probar con ninguna FX9" : "Da el REC, los datos del clip y sus mandos, abajo en Color. Mandarle el look, aún no", kGris, 11, false, 18);
        }
        ImGui::PopID();
    }
    if (fuera >= 0) c.ap.erase(c.ap.begin() + fuera);
    Hueco(w / S, 0);
}
// Lo que pide la licencia con la que se hizo el control de estas cámaras: explicarlo y que se acepte antes de conectar ninguna (NOTICE)
void Interfaz::DialogoSony() {
    if (!AbreDialogo("Condiciones de Sony", 520)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(10)));
    TxtFila("Antes de conectar una cámara Sony", kTexto, 16, true);
    Parrafo("Project X no es de Sony, y Sony no da soporte de este programa.", kTexto, 13);
    Parrafo("Según la licencia de Sony, una cámara controlada con este programa queda fuera de la garantía del fabricante. Si es alquilada, consúltalo antes con la casa de alquiler.", kTexto, 13);
    Parrafo("Solo se puede usar para el control normal de la cámara. No se puede usar para armas, para transportar explosivos u otros materiales peligrosos, ni para actividades militares.", kTexto, 13);
    Parrafo("Vale para FX3, FX6 y BURANO. El texto completo está en el archivo NOTICE, junto al programa.", kGris, 12);
    Hueco(1, 2);
    const bool ya = !m.sonyAceptado.empty();
    if (ya) TxtFila("Aceptadas el " + m.sonyAceptado, kGris, 12, false, 32);
    else Hueco(1, 0);
    if (ya) ImGui::SameLine();
    Derecha(P(ya ? 96 : 200));
    Bot b;
    b.h = 32;
    b.w = 96;
    bool cierra = false;
    if (Boton(ya ? "Cerrar" : "Cancelar", b) || ImGui::IsKeyPressed(ImGuiKey_Escape)) cierra = true;
    if (!ya) {
        ImGui::SameLine();
        b.fondo = kAzul;
        b.texto = 0xffffff;
        if (Boton("Acepto", b)) { m.AceptaSony(); cierra = true; }
    }
    if (cierra) { verSony = false; ImGui::CloseCurrentPopup(); }
    ImGui::PopStyleVar();
    CierraDialogo();
}
void Interfaz::DialogoEntrada() {
    Camara* c = m.Busca(entradaDe);
    if (!c || EsRef(entradaDe)) { entradaDe = 0; return; }
    if (!AbreDialogo("Entrada", 640)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(10), P(8)));
    TxtFila("Cámara", kTexto, 16, true);
    ImGui::SameLine();
    {
        std::vector<std::string> v;
        for (char x = 'A'; x <= 'Z'; ++x) if (x == c->L() || !m.PorLetra(x)) v.push_back(std::string(1, x));
        const int r = Desplegable("letra", std::string(1, c->L()), v, 58, 28, kCampo, "La letra de esta cámara, sin repetir. Sus clips la llevan en el nombre, y en playback cada clip sale en la cámara de su letra", 14);
        if (r >= 0) m.PonLetra(*c, v[r][0]);
    }
    Derecha(ImGui::CalcTextSize("Quitar cámara").x + P(24));
    bool quita = false;
    ImGui::BeginDisabled(m.cams.size() < 2);
    if (Boton("Quitar cámara")) quita = true;
    ImGui::EndDisabled();
    const float w = ImGui::GetContentRegionAvail().x;
    const bool lee = c->vivo.sdi && !m.QueLee(*c).empty();  // para poner los recuadros, la imagen a lo ancho
    const float wi = lee ? w : std::floor(w * .5f), hi = std::floor(std::min(wi * 9 / 16, ImGui::GetMainViewport()->Size.y * .4f));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(p, p + ImVec2(wi, hi), C(0x0c0d0e), P(6));
    ImVec2 ip = p, iz(0, 0);
    if (c->tex && c->w && c->h) {
        const float e = std::min(wi / c->w, hi / c->h);
        iz = ImVec2(c->w * e, c->h * e);
        ip = p + (ImVec2(wi, hi) - iz) * .5f;
        Imagen(c->tex, c->w, c->h, p, p + ImVec2(wi, hi), P(5));
    } else { const char* t = "Sin señal"; d->AddText(p + (ImVec2(wi, hi) - ImGui::CalcTextSize(t)) * .5f, C(kAmbar), t); }
    ImGui::Dummy(ImVec2(wi, hi));
    if (!lee) ImGui::SameLine(0, P(14));
    ImGui::BeginGroup();
    const float wd = lee ? (w - P(10)) / 2 / S : (w - wi - P(14)) / S;
    auto idt = [&] { for (auto& n : c->look.nodos) if (n.t == Nodo::Idt) n.nombre = IdtDe(*c); if (!c->privado) c->enviado = c->look; };
    {
        ImGui::BeginGroup();
        Rotulo("Entra por");
        std::vector<std::string> op = {"Carta de prueba", "Archivo de vídeo…"}, ids = {"", ""};
        const auto l = m.Libres(false, c->vivo.sdi ? c->vivo.ruta : "");
        op.push_back(m.tomas.empty() ? "#No hay ninguna tarjeta" : l.empty() ? "#No quedan tomas libres" : "#Tarjeta");
        ids.push_back("");
        std::string act = c->vivo.ruta.empty() ? op[0] : c->vivo.sdi ? "Tarjeta desconectada" : MediaFileName(c->vivo.ruta);
        for (const auto& x : l) { op.push_back(x.second); ids.push_back(x.first); if (c->vivo.sdi && x.first == c->vivo.ruta) act = x.second; }
        const int r = Desplegable("por", act, op, wd);
        if (r == 0) m.PonEntrada(*c, "", false);
        if (r == 1) EligeArchivo(*c);
        if (r > 2) m.PonEntrada(*c, ids[r], true);
        ImGui::EndGroup();
        if (lee) ImGui::SameLine();
    }
    std::vector<std::string> mods;
    int im = 0;
    for (const auto& x : Modelos()) { if (x.first == c->modelo) im = (int)mods.size(); mods.push_back(x.first); }
    auto campo = [&](const char* id, const char* n, const std::string& v, const std::vector<std::string>& op, float an, const char* tip = nullptr) {
        ImGui::BeginGroup();
        Rotulo(n, tip);
        const int r = Desplegable(id, v, op, an);
        ImGui::EndGroup();
        return r;
    };
    int r = campo("mod", "Cámara", c->modelo, mods, wd, "Lo pones tú: la señal muchas veces no trae metadatos");
    if (r >= 0) { c->modelo = mods[r]; c->curva = Modelos()[r].second[0]; im = r; idt(); c->leido.clear(); c->tBusca = -1e9; if (c->lee) m.TraeOjo(*c); }
    r = campo("cur", "Curva y gamut", c->curva, Modelos()[im].second, wd * .64f);
    if (r >= 0) { c->curva = Modelos()[im].second[r]; idt(); }
    ImGui::SameLine();
    const std::vector<std::string> eis = {"200", "400", "800", "1600", "3200"}, lf = {"Legal", "Full"}, dr = {"SDR", "HDR"};
    r = campo("ei", "EI", c->ei, eis, wd * .36f - 10, "Coloca el gris medio y el quemado en el False Color");
    if (r >= 0) c->ei = eis[r];
    ImGui::EndGroup();
    if (!c->vivo.error.empty()) Aviso(c->vivo.error, kAmbar, 0x33301f);
    if (c->vivo.sdi || c->er.dentro) {
        const SignalData& s = c->dato;
        std::string t;
        for (const char* k : {"ei", "wb", "obt", "fps", "nd", "lens"}) {
            auto i = s.d.find(k);
            if (i != s.d.end() && !i->second.empty()) t += " · " + std::string(!strcmp(k, "ei") ? "EI " : !strcmp(k, "nd") ? "ND " : "") + i->second + (!strcmp(k, "fps") ? " FPS" : "");
        }
        Rotulo("Lo que cuenta la cámara", "Lo que manda por el SDI y, si está conectada, por red. Se guarda con cada clip y manda sobre lo puesto a mano");
        const std::string mal = m.NoCuadra(*c);
        const bool ei = s.d.count("ei") && s.d.at("ei") != c->ei;
        const float an = ImGui::GetContentRegionAvail().x - (ei ? P(170) : 0);
        std::string dice;  // la marca solo se sabe por la señal o por red
        const auto pon = [&](const std::string& x) { if (!x.empty()) dice += (dice.empty() ? "" : " · ") + x; };
        pon(s.brand);
        if (s.rec >= 0) pon(std::string(s.rec ? "En REC" : "En espera") + (c->recDe == Camara::Red_ ? ", por red" : c->recDe == Camara::Imagen_ ? ", leído en la imagen" : ""));
        pon(s.clip);
        TxtCorto(dice.empty() && t.empty() ? "Nada: esta cámara no manda datos, o la tarjeta no los entrega" : dice + (dice.empty() ? t.substr(4) : t), an, mal.empty() ? kTexto : kAmbar, 12, false, 28);
        if (!t.empty()) Tip(t.substr(4).c_str());
        if (ei) { ImGui::SameLine(); Derecha(P(160)); Bot b; b.w = 160; if (Boton(("Usar EI " + s.d.at("ei")).c_str(), b)) m.UsaLosDeLaSenal(*c); }
    }
    if (c->vivo.rep && !c->vivo.rep->IsStill()) {
        const bool on = c->vivo.rep->Playing();
        Bot b;
        b.w = 96;
        if (Boton(on ? "Pausa" : "Reproducir", b)) c->vivo.rep->SetPlaying(!on);
        ImGui::SameLine();
        double t = c->vivo.rep->Position();
        if (BarraSola("pos", t, 0, std::max(.04, c->vivo.rep->Duration()), ImGui::GetContentRegionAvail().x)) c->vivo.rep->Seek(t);
    }
    const float w3 = (w - P(20)) / 3 / S;
    r = campo("ran", "Rango de la señal", c->entra, lf, w3, "Cómo sale la señal de la cámara. Vale para la tarjeta y para la LUT box");
    if (r >= 0) c->entra = lf[r];
    ImGui::SameLine();
    ImGui::BeginGroup();
    Rotulo("IDT en ACES", "Sale sola de la cámara y la curva");
    TxtFila(IdtDe(*c), kTexto, 13, false, 30);
    ImGui::EndGroup();
    auto raya = [&] { d->AddLine(ImGui::GetCursorScreenPos(), ImGui::GetCursorScreenPos() + ImVec2(w, 0), C(kLinea)); Hueco(1, 1); };
    raya();
    ProximoDe(*c);
    if (c->vivo.sdi) { raya(); LeeImagen(*c, ip, iz); }
    raya();
    AparatosDe(*c);
    const bool enSony = verSony;
    if (verSony) DialogoSony();
    Hueco(1, 2);
    Hueco(1, 0);
    Derecha(P(96));
    Bot b;
    b.fondo = kAzul;
    b.texto = 0xffffff;
    b.h = 32;
    b.w = 96;
    if (Boton("Listo", b) || quita || (!enSony && ImGui::IsKeyPressed(ImGuiKey_Escape))) { entradaDe = 0; ImGui::CloseCurrentPopup(); }
    ImGui::PopStyleVar();
    CierraDialogo();
    if (quita) { m.QuitaCamara(c->id); cam = m.cams[0].id; nodo = -1; }
}

// ------------------------------------------------------------------ layouts
LayoutConfig* Interfaz::LayoutAhora() {
    auto& v = m.cfg.layouts;
    if (v.empty()) { LayoutConfig l; l.name = "Layout 1"; v.push_back(l); }
    layout = std::clamp(layout, 0, (int)v.size() - 1);
    return &v[layout];
}
void Interfaz::Sincroniza(LayoutConfig& l) {
    const int id = capa >= 0 && capa < (int)l.layers.size() ? l.layers[capa].id : -1;
    if (SyncSubLayers(l)) capa = id >= 0 ? LayerIndexById(l.layers, id) : -1;
}
void Interfaz::BorraCapa(LayoutConfig& l) {
    if (capa < 0 || capa >= (int)l.layers.size()) return;
    l.layers.erase(l.layers.begin() + capa);
    capa = -1;
    SyncSubLayers(l);
    if (l.autoLayout) TileLayers(l);
}
void Interfaz::ElijeCapa(int i) {  // y con ella, su entrada: Color y la mesa mueven lo que se está mirando
    capa = i;
    LayoutConfig* l = LayoutAhora();
    if (i < 0 || i >= (int)l->layers.size()) return;
    const char id = IdDe(l->layers[i].input);
    if (id != cam && m.Busca(id)) { cam = id; nodo = -1; }
}
void Interfaz::MarcaZona(int i) {
    LayoutConfig* l = LayoutAhora();
    if (i < 0 || i >= (int)l->layers.size() || l->layers[i].kind) return;
    LayerConfig& c = l->layers[i];
    int w, h;
    if (!m.TamanoEntrada(c.input, w, h)) { Avisa("Hace falta señal para marcar la zona sin menú"); return; }
    const Zona z = m.ZonaMarcada(c.input);
    zonaEd = z.Hay() ? z : Zona{.032f, .09f, .936f, .82f};
    zonaCapa = c.id;
    zonaCoge_ = 0;
    c.cropOn = false;  // o el menú, o el recorte
    c.hidden = false;
    m.marcando = c.input;
}
void Interfaz::LayoutCon(const std::string& refs) {  // uno nuevo, con esas referencias
    LayoutConfig x;
    x.name = "Ref ";
    for (size_t i = 0; i < refs.size(); ++i) x.name += (i ? " + " : "") + std::string(1, refs[i]);
    if (LayoutConfig* ya = m.Layout(x.name)) { layout = (int)(ya - &m.cfg.layouts[0]); capa = -1; return; }
    for (size_t i = refs.size(); i-- > 0;) { LayerConfig c; c.id = (int)i + 1; c.input = NumDe(refs[i]); x.layers.push_back(c); }
    x.autoLayout = true;
    TileLayers(x);
    x.saved = x.layers;
    m.cfg.layouts.push_back(x);
    layout = (int)m.cfg.layouts.size() - 1;
    capa = -1;
    m.soloId = 0;
}
void Interfaz::TipoCapa(LayoutConfig& l, int i, int tipo) {  // −1 imagen, −2 False Color; si no, ese scope
    LayerConfig& c = l.layers[i];
    if (tipo < 0) {
        c.kind = 0;
        if (tipo == -1) c.fc.clear();
        else if (c.fc.empty()) { c.fc = m.cfg.fcDefaultStops; c.fcIre = m.cfg.fcDefaultIre; }
    } else {
        if (c.kind != 2 || c.scope.type != tipo) {
            auto d = m.cfg.scopeDefaults.find(tipo);
            c.scope = d != m.cfg.scopeDefaults.end() ? d->second : ScopeConfig();
            c.scope.type = tipo;
        }
        c.kind = 2;
        c.fc.clear();
    }
    Sincroniza(l);
}
void Interfaz::NuevaCapa(LayoutConfig& l, int entrada, int tipo, float cx, float cy) {
    int arriba = 0, giradas = 0;
    for (const auto& x : l.layers) if (!x.parent) { ++arriba; giradas += x.rotation == 90 || x.rotation == 270; }
    if (!arriba) l.autoLayout = true;
    LayerConfig c;
    c.input = entrada;
    if (tipo >= 0) {
        c.kind = 2;
        auto d = m.cfg.scopeDefaults.find(tipo);
        if (d != m.cfg.scopeDefaults.end()) c.scope = d->second;
        c.scope.type = tipo;
    }
    for (const auto& x : l.layers) if (!x.parent && giradas == arriba) { c.rotation = x.rotation; break; }  // monitor en vertical
    c.cell[2] = c.cell[3] = .5f;
    c.cell[0] = cx - .25f;
    c.cell[1] = cy - .25f;
    ClampCell(c.cell);
    c.id = NextLayerId(l);
    if (l.autoLayout) l.layers.insert(l.layers.begin(), c);
    else l.layers.push_back(c);  // delante, para que se vea
    if (l.autoLayout) TileLayers(l);
    capa = LayerIndexById(l.layers, c.id);
}
std::string Interfaz::ClipEncima(bool& suelta, bool dice) {  // entre BeginDragDropTarget y End
    const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("clip", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect | (dice ? ImGuiDragDropFlags_AcceptNoPreviewTooltip : 0));
    suelta = pl && pl->IsDelivery();
    return pl ? (const char*)pl->Data : "";
}
char Interfaz::RefPara(const LayoutConfig& L, int i, const std::string& clip) const {
    for (const auto& r : m.refs) if (r.play == clip) return r.id;  // ya está cargado
    if (i >= 0) {  // la suya, si nadie más la usa
        const LayerConfig& l = L.layers[i];
        int usan = 0;
        for (const auto& x : m.cfg.layouts) for (const auto& k : x.layers) usan += !k.parent && k.input == l.input;
        if (EsRef(IdDe(l.input)) && usan <= 1) return IdDe(l.input);
    }
    return m.RefLibre();
}
bool Interfaz::PonClip(LayoutConfig& L, int i, const std::string& clip) {
    if (i >= 0 && L.layers[i].parent) i = LayerIndexById(L.layers, L.layers[i].parent);
    const char r = RefPara(L, i, clip);
    if (!r) { Avisa("Ya hay seis referencias. Quita una de Entradas para poder usar otro clip"); return false; }
    const Camara* ya = m.Busca(r);
    if ((!ya || ya->play != clip) && !m.CargaRef(r, clip)) return false;
    if (i < 0) { NuevaCapa(L, NumDe(r), -1, ctx[0], ctx[1]); return true; }
    L.layers[i].input = NumDe(r);
    ElijeCapa(i);
    Sincroniza(L);
    return true;
}
void Interfaz::MenuClic(LayoutConfig& L) {
    EstiloMenu est;
    if (!ImGui::BeginPopup("capa")) return;
    const bool hay = capa >= 0 && capa < (int)L.layers.size();
    if (hay) {
        Txt(NombreCapa(L.layers[capa]), kGris2, 11);
        const int o = L.layers[capa].parent ? LayerIndexById(L.layers, L.layers[capa].parent) : capa;  // la leyenda va con su capa
        if (o >= 0 && ImGui::BeginMenu("Entrada")) {  // cambia de dónde viene y deja el tipo, el recorte y lo demás
            for (const auto* v : {&m.cams, &m.refs})
                for (const auto& c : *v)
                    if (Item(NombreDe(c.id) + (EsRef(c.id) ? " · " + m.pr.NombreDe(c.play) : ""), true, nullptr, L.layers[o].input == c.N())) { L.layers[o].input = c.N(); ElijeCapa(capa); Sincroniza(L); }
            if (m.refs.empty()) Item("Un clip: arrástralo aquí desde la biblioteca", false);
            ImGui::EndMenu();
        }
        if (o >= 0 && ImGui::BeginMenu("Tipo")) {
            const LayerConfig& q = L.layers[o];
            const int ahora = q.kind == 2 ? q.scope.type : q.fc.empty() ? -1 : -2;
            if (Item("Imagen", true, nullptr, ahora == -1)) TipoCapa(L, o, -1);
            if (Item("False Color", true, nullptr, ahora == -2)) TipoCapa(L, o, -2);
            for (int k = 0; k < kScopeTypes; ++k) if (Item(ScopeTypeName(k), true, nullptr, ahora == k)) TipoCapa(L, o, k);
            ImGui::EndMenu();
        }
        if (o >= 0 && !L.layers[o].kind) {
            if (Item("Sin menú", true, nullptr, L.layers[o].sinMenu && m.ZonaMarcada(L.layers[o].input).Hay())) { if (m.ZonaMarcada(L.layers[o].input).Hay()) L.layers[o].sinMenu = !L.layers[o].sinMenu; else MarcaZona(o); }
            Camara* c = m.Busca(IdDe(L.layers[o].input));
            if (c && ImGui::BeginMenu("Comparar con")) { MenuCortina(*c); ImGui::EndMenu(); }
            if (Item("Guías de encuadre", true, ConAtajo("", "guias"), L.layers[o].guias)) L.layers[o].guias = !L.layers[o].guias;
        }
    }
    if (ImGui::BeginMenu("Nueva capa")) {
        MenuCapa(L, ctx[0], ctx[1]);
        ImGui::EndMenu();
    }
    if (Item("Ordenar capas", !L.layers.empty())) { L.autoLayout = true; TileLayers(L); }
    if (hay) {
        const bool sub = L.layers[capa].parent != 0;
        if (!sub && L.layers[capa].kind == 0 && ImGui::BeginMenu("Dividir una señal multiview")) {
            const char* n[] = {"2 lado a lado", "2 lado a lado, con bandas negras", "2 arriba y abajo", "Quad"};
            for (int k = 0; k < 4; ++k) if (Item(n[k])) Divide(L, k);
            ImGui::EndMenu();
        }
        if (Item("Ver solo esta capa", true, "Doble clic")) { const LayerConfig& s = L.layers[capa]; m.soloId = s.parent ? s.parent : s.id; m.soloLayout = L.name; }
        if (Item("Quitar los marcadores", !L.layers[capa].pins.empty())) L.layers[capa].pins.clear();
        if (Item(L.layers[capa].hidden ? "Mostrar" : "Ocultar")) { L.layers[capa].hidden = !L.layers[capa].hidden; if (L.autoLayout) TileLayers(L); }
        if (Item("Copiar", true, "Ctrl C")) copiaCapa = CapaConHijas(L, capa);
    }
    if (Item("Pegar", !copiaCapa.empty(), "Ctrl V")) PegaCapa(L, copiaCapa);
    if (hay && Item("Duplicar", true, "Ctrl D")) PegaCapa(L, CapaConHijas(L, capa));
    if (hay && Item("Borrar", true, "Supr")) BorraCapa(L);
    ImGui::EndPopup();
}
void Interfaz::MenuCapa(LayoutConfig& L, float x, float y) {  // imagen o scope de una cámara o de una referencia
    for (const auto* v : {&m.cams, &m.refs})
        for (const auto& c : *v)
            if (ImGui::BeginMenu((NombreDe(c.id) + (EsRef(c.id) ? " · " + m.pr.NombreDe(c.play) : "")).c_str())) {
                if (Item("Imagen")) NuevaCapa(L, c.N(), -1, x, y);
                for (int k = 0; k < kScopeTypes; ++k) if (Item(ScopeTypeName(k))) NuevaCapa(L, c.N(), k, x, y);
                ImGui::EndMenu();
            }
    if (m.refs.empty()) Item("Una referencia", false, "clic derecho en un clip");
}
void Interfaz::PegaCapa(LayoutConfig& l, const std::vector<LayerConfig>& v) {
    if (v.empty()) return;
    std::vector<LayerConfig> n = v;
    const int id = NextLayerId(l);
    for (size_t i = 0; i < n.size(); ++i) {
        n[i].id = id + (int)i;
        if (i) n[i].parent = id;
        else { n[i].cell[0] += .03f; n[i].cell[1] += .03f; ClampCell(n[i].cell); }
        l.layers.push_back(n[i]);
    }
    SyncSubLayers(l);
    if (l.autoLayout) TileLayers(l);
    capa = LayerIndexById(l.layers, id);
}
std::vector<LayerConfig> Interfaz::CapaConHijas(const LayoutConfig& l, int i) const {
    std::vector<LayerConfig> v;
    if (i < 0 || i >= (int)l.layers.size()) return v;
    const LayerConfig& c = l.layers[i];
    const int p = c.parent ? LayerIndexById(l.layers, c.parent) : i;
    if (p < 0) return v;
    v.push_back(l.layers[p]);
    for (const auto& x : l.layers) if (x.parent == l.layers[p].id) v.push_back(x);
    return v;
}
void Interfaz::Divide(LayoutConfig& l, int modo) {  // una señal multiview: una capa por cámara, con su recorte
    if (capa < 0) return;
    const LayerConfig base = l.layers[capa];
    int w = 0, h = 0;
    if (!m.TamanoEntrada(base.input, w, h)) return;
    const float W = (float)w, H = (float)h, *c = base.cell;
    struct R { float x, y, w, h; };
    std::vector<R> s, z;
    const float a = c[2] / 2, b = c[3] / 2;
    if (modo == 2) { s = {{0, 0, W, H / 2}, {0, H / 2, W, H / 2}}; z = {{c[0], c[1], c[2], b}, {c[0], c[1] + b, c[2], b}}; }
    else if (modo == 3) {
        s = {{0, 0, W / 2, H / 2}, {W / 2, 0, W / 2, H / 2}, {0, H / 2, W / 2, H / 2}, {W / 2, H / 2, W / 2, H / 2}};
        z = {{c[0], c[1], a, b}, {c[0] + a, c[1], a, b}, {c[0], c[1] + b, a, b}, {c[0] + a, c[1] + b, a, b}};
    } else {
        const float y = modo ? H / 4 : 0, q = modo ? H / 2 : H;
        s = {{0, y, W / 2, q}, {W / 2, y, W / 2, q}};
        z = {{c[0], c[1], a, c[3]}, {c[0] + a, c[1], a, c[3]}};
    }
    l.layers.erase(l.layers.begin() + capa);
    int id = std::max(NextLayerId(l), base.id + 1);
    std::vector<LayerConfig> n;
    for (size_t k = 0; k < s.size(); ++k) {
        LayerConfig x = base;
        x.cropMode = 2;
        x.cropOn = true;
        x.crop[0] = s[k].x; x.crop[1] = s[k].y; x.crop[2] = s[k].w; x.crop[3] = s[k].h;
        x.cell[0] = z[k].x; x.cell[1] = z[k].y; x.cell[2] = z[k].w; x.cell[3] = z[k].h;
        x.id = k ? id++ : base.id;
        n.push_back(x);
    }
    l.layers.insert(l.layers.begin() + capa, n.rbegin(), n.rend());
    l.autoLayout = false;
    capa = LayerIndexById(l.layers, base.id);
}

void Interfaz::Layouts(float w, float h) {
    ImGui::BeginChild("layouts", ImVec2(w, h), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    LayoutConfig* l = LayoutAhora();
    // pestañas
    TxtFila("Layouts", kTexto, 13, true);
    ImGui::SameLine(0, P(10));
    const float tw = ImGui::GetContentRegionAvail().x - P(34);
    ImGui::BeginChild("tabs", ImVec2(tw, P(28)), 0, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollbar);
    int quita = -1, dup = -1;
    auto& ls = m.cfg.layouts;
    for (int i = 0; i < (int)ls.size(); ++i) {
        if (i) ImGui::SameLine(0, P(4));
        ImGui::PushID(i);
        if (renombra == i) {
            if (enfocaNombre) { ImGui::SetKeyboardFocusHere(); enfocaNombre = false; }
            const bool intro = Texto("n", nombreLayout, 120, 28, nullptr, kFondo, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) renombra = -1;
            else if (intro || ImGui::IsItemDeactivated()) {
                std::string n;
                for (char c : nombreLayout) if (c != '[' && c != ']' && c != '#' && c != ';' && (unsigned char)c >= 32) n += c;
                if (!n.empty() && (!m.Layout(n) || m.Layout(n) == &ls[i])) {
                    for (auto& s : m.salidas) if (s.layout == ls[i].name) s.layout = n;
                    ls[i].name = n;
                } else if (!n.empty()) Avisa("Ya hay un layout que se llama así");
                renombra = -1;
            }
        } else {
            Bot b;
            b.fondo = i == layout ? kAzul : kCaja;
            b.texto = i == layout ? 0xffffff : 0xc4c9ce;
            b.r = 5;
            b.pt = 12;
            b.margen = 10;
            const bool pulsada = Boton((ls[i].name + "##l").c_str(), b);
            if (i == layout && pestana_ != layout) { pestana_ = layout; ImGui::SetScrollHereX(.5f); }  // que se vea la elegida
            if (pulsada) { layout = i; capa = -1; m.soloId = 0; }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { renombra = i; nombreLayout = ls[i].name; enfocaNombre = true; }
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("layout", &i, sizeof(i)); ImGui::EndDragDropSource(); }
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("layout")) { const int de = *(const int*)pl->Data; if (de < (int)ls.size()) { const LayoutConfig x = ls[de]; ls.erase(ls.begin() + de); ls.insert(ls.begin() + i, x); layout = i; } }
                ImGui::EndDragDropTarget();
            }
            Tip("Doble clic: cambiar el nombre. Clic derecho: más opciones. Arrastra para ordenarlos");
            EstiloMenu e;
            if (ImGui::BeginPopupContextItem("ml")) {
                if (Item("Cambiar el nombre")) { renombra = i; nombreLayout = ls[i].name; enfocaNombre = true; }
                if (Item("Duplicar")) dup = i;
                if (Item("Guardar como plantilla")) { m.cfg.templates.push_back(ls[i]); Avisa("Plantilla «" + ls[i].name + "» guardada: sale en +"); }
                if (Item("Fijar esta versión")) { ls[i].saved = ls[i].layers; Avisa("«Restablecer» volverá a esta versión"); }
                if (Item("Restablecer", !ls[i].saved.empty())) { ls[i].layers = ls[i].saved; capa = -1; }
                if (Item("Borrar", ls.size() > 1)) quita = i;
                ImGui::EndPopup();
            }
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (dup >= 0) { LayoutConfig x = ls[dup]; std::string n = x.name + " copia"; while (m.Layout(n)) n += " 2"; x.name = n; ls.insert(ls.begin() + dup + 1, x); layout = dup + 1; capa = -1; }
    if (quita >= 0) {
        const std::string n = ls[quita].name;
        ls.erase(ls.begin() + quita);
        for (auto& s : m.salidas) if (s.layout == n) s.layout = ls[0].name;
        capa = -1;
    }
    ImGui::SameLine(0, P(6));
    Bot b;
    b.w = 28;
    b.margen = 4;
    b.tip = "Nuevo layout: plantilla, rejilla o vacío";
    if (Boton("+", b)) ImGui::OpenPopup("nuevo");
    {
        EstiloMenu e;
        if (ImGui::BeginPopup("nuevo")) {
            auto anade = [&](LayoutConfig x) {
                std::string n = x.name;
                for (int k = 2; m.Layout(x.name); ++k) x.name = n + " " + std::to_string(k);
                if (x.saved.empty()) x.saved = x.layers;
                ls.push_back(x);
                layout = (int)ls.size() - 1;
                capa = -1;
            };
            Txt("Plantillas", kGris2, 11);
            const char* nom[] = {"Lado a lado", "Quad", "2 apiladas (monitor vertical)", "3 apiladas (monitor vertical)", "Pantalla completa"};
            for (int k = 0; k < PresetCount(); ++k) if (Item(nom[k])) { LayoutConfig x = PresetLayout(k); x.name = nom[k]; anade(x); }
            if (!m.refs.empty()) {  // para igualar: la cámara al lado de la referencia
                const char a = EsRef(cam) ? m.cams[0].id : cam, q = EsRef(cam) ? cam : m.refs[0].id;
                const std::string n = std::string(1, LetraDe(a)) + " | " + NombreDe(q);
                if (Item(n)) { LayoutConfig x = LayoutsDeFabrica()[0]; x.name = n; x.saved.clear(); x.layers[1].input = NumDe(a); x.layers[0].input = NumDe(q); anade(x); }
            }
            int borra = -1;
            for (int k = 0; k < (int)m.cfg.templates.size(); ++k) {
                ImGui::PushID(k);
                if (!k) { ImGui::Separator(); Txt("Mis plantillas", kGris2, 11); }
                const float y = ImGui::GetCursorPosY();
                ImGui::SetNextItemAllowOverlap();
                if (Item(m.cfg.templates[k].name)) { LayoutConfig x = m.cfg.templates[k]; x.preset = -1; x.saved = x.layers; anade(x); }
                ImGui::SetCursorPos(ImVec2(P(230), y));
                if (Equis("b", "Borrar esta plantilla", 22, 18)) borra = k;
                ImGui::PopID();
            }
            if (borra >= 0) m.cfg.templates.erase(m.cfg.templates.begin() + borra);
            ImGui::Separator();
            Txt("Rejilla", kGris2, 11);
            TxtFila("Columnas y filas", kTexto, 13, false, 26);
            ImGui::SameLine();
            const std::vector<std::string> n4 = {"1", "2", "3", "4"};
            int r = Desplegable("co", std::to_string(rejCol), n4, 48, 26, kCampo2);
            if (r >= 0) rejCol = r + 1;
            ImGui::SameLine();
            r = Desplegable("fi", std::to_string(rejFil), n4, 48, 26, kCampo2);
            if (r >= 0) rejFil = r + 1;
            Casilla("ve", "Monitor en vertical", rejVert, "Gira cada capa 90° para un monitor girado a la izquierda");
            if (Item("Crear la rejilla")) { std::vector<int> in; for (const auto& c : m.cams) in.push_back(c.N()); anade(GridLayout(rejCol, rejFil, rejVert, in)); }
            ImGui::Separator();
            if (Item("Vacío")) { LayoutConfig x; x.name = "Layout " + std::to_string(ls.size() + 1); anade(x); }
            ImGui::EndPopup();
        }
    }
    l = LayoutAhora();
    Lienzo(*l);
    ImGui::EndChild();
}

// Los valores de un punto, como en el cuentagotas de Rotato: de la señal de la cámara
std::string Interfaz::TextoPunto(const LayerConfig& l, const float cod[3], float y, bool full, bool todo) {
    const Camara* c = m.Busca(IdDe(l.input));
    const InputConfig in = c ? c->Entrada() : InputConfig();
    auto sig = [&](float v) { return full ? v / 1023.f : (v - 64) / 876.f; };
    const FcScale* sc = l.fc.empty() ? nullptr : FcFindScale(m.cfg, EscalaFc(m.cfg, l, in));
    const bool log = FcCurveIsLog(in.curve);
    auto st = [&](float v) { const double s = FcStopsAt(in.curve, in.ei, full, sig(v)); return s <= -29 ? std::string("--") : Coma(s, 1, true); };
    if (!todo) {
        if (sc && sc->stops && log) return st(y) + " st";
        return sc && sc->bits10 ? Coma(y, 0) : Coma(sig(y) * 100, 0) + " %";
    }
    std::string s = "R " + Coma(cod[0], 0) + "  G " + Coma(cod[1], 0) + "  B " + Coma(cod[2], 0) + "\nY " + Coma(sig(y) * 100, 0) + " %";
    if (log) s += "\nR " + st(cod[0]) + "  G " + st(cod[1]) + "  B " + st(cod[2]) + " st";
    return s;
}

void Interfaz::Lienzo(LayoutConfig& L) {
    int ow = 0, oh = 0;
    void* t = m.Editor(L.name, ow, oh);
    const ImVec2 caja0 = ImGui::GetCursorScreenPos(), caja = ImGui::GetContentRegionAvail();
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(caja0, caja0 + caja, C(0x101112), P(6));
    const ImVec2 av(caja.x - P(20), caja.y - P(20) - P(22));
    if (!t || ow < 1 || av.x < 20 || av.y < 20) return;
    const float e = std::min(av.x / ow, av.y / oh);
    m.escalaEditor = e;
    const ImVec2 z(std::floor(ow * e), std::floor(oh * e)), p0(std::floor(caja0.x + (caja.x - z.x) / 2), std::floor(caja0.y + P(10) + (av.y - z.y) / 2));
    d->AddImage((ImTextureID)(intptr_t)t, p0, p0 + z);
    d->AddRect(p0 - ImVec2(1, 1), p0 + z + ImVec2(1, 1), C(0x3a3e42));
    ImGui::SetCursorScreenPos(p0);
    if (zonaCapa >= 0) ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("lienzo", z);
    std::string trae;
    bool suelta = false;
    if (ImGui::BeginDragDropTarget()) { trae = ClipEncima(suelta, true); ImGui::EndDragDropTarget(); }
    bool enc = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    bool clic = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    const ImVec2 mo = ImGui::GetIO().MousePos;
    d->PushClipRect(p0, p0 + z, true);
    if (m.soloId && (m.soloLayout != L.name || LayerIndexById(L.layers, m.soloId) < 0)) m.soloId = 0;
    if (capa >= (int)L.layers.size()) capa = -1;
    auto sitio = [&](const LayerConfig& l, LayerPlacement& pl) {
        int w = 0, h = 0;
        const Zona z = m.ZonaDe(l);
        InputConfig in;
        in.crop[0] = z.x; in.crop[1] = z.y; in.crop[2] = z.w; in.crop[3] = z.h;
        return m.TamanoEntrada(l.input, w, h) && PlaceLayer(l, in, w, h, ow, oh, pl);
    };
    // marcar la zona sin menú: se arrastra encima de la imagen, y queda para esa cámara
    if (zonaCapa >= 0) {
        const int k = LayerIndexById(L.layers, zonaCapa);
        LayerPlacement pl;
        auto fin = [&] { zonaCapa = -1; m.marcando = -1; };
        if (k < 0 || L.layers[k].input != m.marcando || pantalla != Principal) fin();
        else if (sitio(L.layers[k], pl)) {
            const ImVec2 ia = p0 + ImVec2(pl.dest[0], pl.dest[1]) * e, ib = ia + ImVec2(pl.dest[2], pl.dest[3]) * e;
            const ImVec2 q0 = p0 + AlLienzo(pl, zonaEd.x, zonaEd.y) * e, q1 = p0 + AlLienzo(pl, zonaEd.x + zonaEd.w, zonaEd.y + zonaEd.h) * e;
            ImVec2 a(std::min(q0.x, q1.x), std::min(q0.y, q1.y)), b(std::max(q0.x, q1.x), std::max(q0.y, q1.y));
            static ImVec2 a0, b0, m0;
            if (clic) { zonaCoge_ = Borde(a, b, mo); a0 = a; b0 = b; m0 = mo; }
            if (enc && !act) Cursor(Borde(a, b, mo));
            if (act && zonaCoge_ && ImGui::IsMouseDragging(0, 1)) {
                Cursor(zonaCoge_);
                const float dx = mo.x - m0.x, dy = mo.y - m0.y, mi = P(24);
                a = a0; b = b0;
                if (zonaCoge_ == 16) { const float x = std::clamp(dx, ia.x - a.x, ib.x - b.x), y = std::clamp(dy, ia.y - a.y, ib.y - b.y); a += ImVec2(x, y); b += ImVec2(x, y); }
                else {
                    if (zonaCoge_ & 1) a.x = std::clamp(a.x + dx, ia.x, b.x - mi);
                    if (zonaCoge_ & 2) b.x = std::clamp(b.x + dx, a.x + mi, ib.x);
                    if (zonaCoge_ & 4) a.y = std::clamp(a.y + dy, ia.y, b.y - mi);
                    if (zonaCoge_ & 8) b.y = std::clamp(b.y + dy, a.y + mi, ib.y);
                }
                float u0, v0, u1, v1;
                auto uv = [&](ImVec2 s, float& u, float& v) { ALaImagen(pl, std::clamp((s.x - p0.x) / e, pl.dest[0], pl.dest[0] + pl.dest[2] * .99999f), std::clamp((s.y - p0.y) / e, pl.dest[1], pl.dest[1] + pl.dest[3] * .99999f), u, v); };
                uv(a, u0, v0);
                uv(b, u1, v1);
                zonaEd = {std::min(u0, u1), std::min(v0, v1), std::fabs(u1 - u0), std::fabs(v1 - v0)};
                if (zonaEd.x < .002f) { zonaEd.w += zonaEd.x; zonaEd.x = 0; }
                if (zonaEd.y < .002f) { zonaEd.h += zonaEd.y; zonaEd.y = 0; }
                if (zonaEd.x + zonaEd.w > .998f) zonaEd.w = 1 - zonaEd.x;
                if (zonaEd.y + zonaEd.h > .998f) zonaEd.h = 1 - zonaEd.y;
            }
            const ImU32 so = IM_COL32(0, 0, 0, 150);
            d->AddRectFilled(ia, ImVec2(ib.x, a.y), so);
            d->AddRectFilled(ImVec2(ia.x, b.y), ib, so);
            d->AddRectFilled(ImVec2(ia.x, a.y), ImVec2(a.x, b.y), so);
            d->AddRectFilled(ImVec2(b.x, a.y), ImVec2(ib.x, b.y), so);
            d->AddRect(a, b, C(kAcento), 0, P(2));
            for (float x : {a.x, (a.x + b.x) / 2, b.x}) for (float y : {a.y, (a.y + b.y) / 2, b.y}) if (x != (a.x + b.x) / 2 || y != (a.y + b.y) / 2) { const float r = P(4); d->AddRectFilled(ImVec2(x - r, y - r), ImVec2(x + r, y + r), IM_COL32_WHITE, 2); }
            const std::string t = "La imagen sin el menú · vale para todas las capas de la " + (EsRef(IdDe(L.layers[k].input)) ? NombreDe(IdDe(L.layers[k].input)) : std::string("cámara ") + LetraDe(IdDe(L.layers[k].input)));
            { Fuente f(12); const ImVec2 ts = ImGui::CalcTextSize(t.c_str()), q((ia.x + ib.x - ts.x) / 2, a.y + P(10)); d->AddRectFilled(q - ImVec2(P(8), P(4)), q + ts + ImVec2(P(8), P(4)), IM_COL32(0, 0, 0, 190), P(4)); d->AddText(q, IM_COL32_WHITE, t.c_str()); }
            d->PopClipRect();
            ImGui::SetCursorScreenPos(ImVec2(std::floor((ia.x + ib.x) / 2 - P(108)), std::floor(b.y - P(44))));
            Bot q;
            q.w = 90;
            q.fondo = kCampo2;
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(8)));
            ImGui::SetNextItemAllowOverlap();
            const bool no = Boton("Cancelar##zona", q) || ImGui::IsKeyPressed(ImGuiKey_Escape);
            ImGui::SameLine();
            q.w = 120;
            q.fondo = kAzul;
            q.texto = 0xffffff;
            const bool si = Boton("Usar esta zona", q);
            ImGui::PopStyleVar();
            if (si) { m.PonZona(L.layers[k].input, zonaEd); L.layers[k].sinMenu = true; }
            if (si || no) fin();
            return;
        }
    }
    // cuentagotas (Alt) y marcadores
    const auto vis = SoloCapa(L.layers, m.soloId);
    {  // cortinilla: la división se arrastra en la imagen
        static int coge = 0;  // la capa que se ha cogido
        if (!ImGui::IsMouseDown(0)) coge = 0;
        LayerPlacement pl;
        for (int o : DrawOrder(vis)) {
            const LayerConfig& l = vis[o];
            Camara* c = l.kind || l.hidden ? nullptr : m.Busca(IdDe(l.input));
            int w = 0, h = 0;
            if (!c || !Comparando(*c) || !m.TamanoEntrada(NumDe(c->con), w, h) || !sitio(l, pl)) continue;
            const ImVec2 a = p0 + ImVec2(pl.dest[0], pl.dest[1]) * e, b = a + ImVec2(pl.dest[2], pl.dest[3]) * e;
            const std::string otra = NombreDe(c->con) + (c->corte == 2 ? " · " + std::to_string((int)std::lround(c->cortePos * 100)) + " %" : "");
            const ImVec2 ts = ImGui::CalcTextSize(otra.c_str()), t(b.x - ts.x - P(16), b.y - ts.y - P(14));
            d->AddRectFilled(t, t + ts + ImVec2(P(10), P(6)), IM_COL32(0, 0, 0, 170), P(3));
            d->AddText(t + ImVec2(P(5), P(3)), C(0xc9a4ff), otra.c_str());
            if (c->corte == 2) continue;
            const bool hz = c->corte == 1;
            const float q = std::floor(hz ? a.y + (b.y - a.y) * (float)c->cortePos : a.x + (b.x - a.x) * (float)c->cortePos);
            const ImVec2 l0 = hz ? ImVec2(a.x, q) : ImVec2(q, a.y), l1 = hz ? ImVec2(b.x, q) : ImVec2(q, b.y), me = (l0 + l1) * .5f;
            const bool cerca = enc && !ImGui::GetIO().KeyAlt && mo.x >= a.x - P(7) && mo.x <= b.x + P(7) && mo.y >= a.y && mo.y <= b.y && std::fabs(hz ? mo.y - q : mo.x - q) < P(7);
            if (cerca && clic && !coge) coge = l.id;
            if (coge == l.id) {
                c->cortePos = std::clamp(hz ? (mo.y - a.y) / (b.y - a.y) : (mo.x - a.x) / (b.x - a.x), 0.f, 1.f);
                act = enc = clic = false;
            }
            if (cerca || coge == l.id) {
                ImGui::SetMouseCursor(hz ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_ResizeEW);
                if (cerca && ImGui::IsMouseDoubleClicked(0)) { c->cortePos = .5; coge = 0; }
                enc = false;
            }
            d->AddLine(l0, l1, IM_COL32(0, 0, 0, 160), P(3));
            d->AddLine(l0, l1, IM_COL32_WHITE, P(1));
            d->AddCircleFilled(me, P(8), IM_COL32(0, 0, 0, 200));
            d->AddCircleFilled(me, P(6.5f), cerca || coge == l.id ? C(0xc9a4ff) : IM_COL32_WHITE);
        }
    }
    {
        const bool todo = ImGui::GetIO().KeyShift;
        auto cruz = [&](ImVec2 c, ImU32 col) {
            for (int k = 0; k < 2; ++k) {
                const ImU32 q = k ? col : IM_COL32(0, 0, 0, 220);
                const float g = k ? 1.5f : 3.5f, r = P(6);
                d->AddLine(c - ImVec2(r, 0), c - ImVec2(2, 0), q, g); d->AddLine(c + ImVec2(2, 0), c + ImVec2(r, 0), q, g);
                d->AddLine(c - ImVec2(0, r), c - ImVec2(0, 2), q, g); d->AddLine(c + ImVec2(0, 2), c + ImVec2(0, r), q, g);
            }
        };
        auto rotulo = [&](ImVec2 c, const std::string& s, ImU32 col) {
            Fuente f(todo ? 13.f : 18.f, !todo);
            const ImVec2 ts = ImGui::CalcTextSize(s.c_str());
            ImVec2 a = c + ImVec2(P(9), P(6));
            if (a.x + ts.x + P(8) > p0.x + z.x) a.x = c.x - P(17) - ts.x;
            if (a.y + ts.y + P(6) > p0.y + z.y) a.y = c.y - P(12) - ts.y;
            d->AddRectFilled(a, a + ts + ImVec2(P(8), P(6)), IM_COL32(0, 0, 0, 190), P(4));
            d->AddText(a + ImVec2(P(4), P(3)), col, s.c_str());
        };
        float rgb[3], y;
        bool full = false;
        LayerPlacement pl;
        for (const auto& l : vis) {
            if (l.kind || l.hidden || l.pins.empty() || !sitio(l, pl)) continue;
            for (size_t k = 0; k + 1 < l.pins.size(); k += 2) {
                const ImVec2 c = p0 + AlLienzo(pl, l.pins[k], l.pins[k + 1]) * e;
                cruz(c, IM_COL32(255, 220, 60, 255));
                rotulo(c, std::to_string(k / 2 + 1) + "  " + (m.Muestra(l.input, l.pins[k], l.pins[k + 1], rgb, y, full) ? TextoPunto(l, rgb, y, full, todo) : "sin señal"), IM_COL32(255, 220, 60, 255));
            }
        }
        if (enc && ImGui::GetIO().KeyAlt) {
            const auto o = DrawOrder(vis);
            for (int k = (int)o.size() - 1; k >= 0; --k) {
                const LayerConfig& l = vis[o[k]];
                float u, v;
                if (l.kind || l.hidden || !sitio(l, pl) || !ALaImagen(pl, (mo.x - p0.x) / e, (mo.y - p0.y) / e, u, v)) continue;
                ImGui::SetMouseCursor(ImGuiMouseCursor_None);
                cruz(mo, IM_COL32_WHITE);
                rotulo(mo, m.Muestra(l.input, u, v, rgb, y, full) ? TextoPunto(l, rgb, y, full, todo) : "sin señal", IM_COL32_WHITE);
                if (clic) { const int r = LayerIndexById(L.layers, l.id); if (r >= 0 && L.layers[r].pins.size() < 16) { L.layers[r].pins.push_back(u); L.layers[r].pins.push_back(v); } }
                break;
            }
            clic = false;
            ImGui::ClearActiveID();
        }
    }
    const bool alt = ImGui::GetIO().KeyAlt;
    if (m.soloId) {
        const std::string s = "Solo: " + NombreCapa(L.layers[LayerIndexById(L.layers, m.soloId)]) + "  ·  doble clic o Esc para volver";
        const ImVec2 ts = ImGui::CalcTextSize(s.c_str()), a(p0.x + (z.x - ts.x) / 2 - P(8), p0.y + P(8));
        d->AddRectFilled(a, a + ts + ImVec2(P(16), P(8)), IM_COL32(0, 0, 0, 190), P(5));
        d->AddText(a + ImVec2(P(8), P(4)), IM_COL32_WHITE, s.c_str());
        if ((enc && ImGui::IsMouseDoubleClicked(0) && !alt) || (!ImGui::GetIO().WantTextInput && ultimo != EnBiblioteca && ultimo != EnReferencias && ImGui::IsKeyPressed(ImGuiKey_Escape))) m.soloId = 0;
    } else if (!alt || act) {
        auto celda = [&](const LayerConfig& l, ImVec2& a, ImVec2& b) { a = p0 + ImVec2(l.cell[0] * z.x, l.cell[1] * z.y); b = a + ImVec2(l.cell[2] * z.x, l.cell[3] * z.y); };
        const auto orden_ = DrawOrder(L.layers);
        for (int pasada = 0; pasada < 2; ++pasada)
            for (int i = 0; i < (int)L.layers.size(); ++i) {
                const LayerConfig& l = L.layers[i];
                const bool s = i == capa;
                if ((pasada == 1) != s || (l.hidden && !s)) continue;
                const ImU32 col = ColCapa(l);
                ImVec2 a, b;
                celda(l, a, b);
                const Camara* c = m.Busca(IdDe(l.input));
                int iw, ih;
                if (!l.hidden && !m.TamanoEntrada(l.input, iw, ih)) {
                    const char* n = EsRef(IdDe(l.input)) ? c ? "Sin imagen" : "Sin referencia" : c ? "Sin señal" : "Sin cámara";
                    d->AddRectFilled(a, b, ConAlfa(col, 20));
                    d->AddText((a + b - ImGui::CalcTextSize(n)) * .5f, ConAlfa(col, 190), n);
                }
                const ImU32 co = s && (ultimo == EnBiblioteca || ultimo == EnReferencias) ? C(0x8d949a) : col;  // en gris si las teclas son para otra parte
                if (s) { d->AddRect(a - ImVec2(1, 1), b + ImVec2(1, 1), IM_COL32(0, 0, 0, 200), 0, P(4)); d->AddRect(a, b, co, 0, P(2)); }
                else d->AddRect(a, b, ConAlfa(col, 130));
                std::string n = NombreCapa(l);
                if (l.rotation && !l.parent) n += "  " + std::to_string(l.rotation) + "°";
                if (l.hidden) n += " · oculta";
                Fuente f(11);
                const ImVec2 ts = ImGui::CalcTextSize(n.c_str());
                d->PushClipRect(a, b, true);
                d->AddRectFilled(a + ImVec2(P(4), P(4)), a + ts + ImVec2(P(12), P(8)), s ? col : IM_COL32(0, 0, 0, 170), P(3));
                d->AddText(a + ImVec2(P(8), P(6)), s ? IM_COL32(10, 10, 12, 255) : IM_COL32_WHITE, n.c_str());
                d->PopClipRect();
                if (s)
                    for (float x : {a.x, (a.x + b.x) / 2, b.x})
                        for (float y : {a.y, (a.y + b.y) / 2, b.y})
                            if (x != (a.x + b.x) / 2 || y != (a.y + b.y) / 2) { const float r = P(4); d->AddRectFilled(ImVec2(x - r, y - r), ImVec2(x + r, y + r), IM_COL32_WHITE, 2); d->AddRect(ImVec2(x - r, y - r), ImVec2(x + r, y + r), col, 2, 1.5f); }
            }
        static int modo = 0, giro0 = 0;  // bordes, 16 mover, 32 girar
        static float c0[4];
        static ImVec2 m0;
        auto tirador = [&](ImVec2& h) {
            if (capa < 0 || (L.layers[capa].parent && L.layers[capa].anchored)) return false;
            ImVec2 a, b;
            celda(L.layers[capa], a, b);
            h = ImVec2(b.x + P(15), a.y - P(15));
            if (h.x > p0.x + z.x - 6 || h.y < p0.y + 6) h = ImVec2(b.x - P(20), a.y + P(20));
            return true;
        };
        ImVec2 h;
        const bool hay = tirador(h), enTirador = hay && std::hypot(mo.x - h.x, mo.y - h.y) < P(9);
        if (hay) {
            const float r = P(7);
            d->AddCircleFilled(h, r + 2, IM_COL32(0, 0, 0, 200));
            d->AddCircleFilled(h, r, IM_COL32_WHITE);
            d->PathArcTo(h, r * .55f, -2.6f, 1.6f, 12);
            d->PathStroke(ColCapa(L.layers[capa]), 2.f);
            if (enc && enTirador && !act) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("Arrastra para girar la capa en pasos de 90°"); }
        }
        auto borde = [&](const LayerConfig& l) { ImVec2 a, b; celda(l, a, b); return Borde(a, b, mo); };
        auto debajo = [&] { for (int k = (int)orden_.size() - 1; k >= 0; --k) if (!L.layers[orden_[k]].hidden && borde(L.layers[orden_[k]]) == 16) return orden_[k]; return -1; };
        if (enc && capa >= 0 && !act && !enTirador) Cursor(borde(L.layers[capa]));
        if (act && modo != 32) Cursor(modo);
        if (clic) {
            modo = 0;
            if (enTirador) { modo = 32; giro0 = L.layers[capa].rotation; }
            else if (capa >= 0) modo = borde(L.layers[capa]);
            if (!modo || (modo == 16 && debajo() >= 0 && debajo() != capa)) { ElijeCapa(debajo()); modo = capa >= 0 ? 16 : 0; }
            else if (capa >= 0) ElijeCapa(capa);
            if (capa >= 0) { memcpy(c0, L.layers[capa].cell, sizeof(c0)); m0 = mo; }
        }
        if (enc && ImGui::IsMouseDoubleClicked(0) && capa >= 0) { const LayerConfig& s = L.layers[capa]; m.soloId = s.parent ? s.parent : s.id; m.soloLayout = L.name; modo = 0; }
        if (enc && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { ElijeCapa(debajo()); ctx[0] = (mo.x - p0.x) / z.x; ctx[1] = (mo.y - p0.y) / z.y; ImGui::OpenPopup("capa"); }
        if (act && capa >= 0 && modo == 32 && ImGui::IsMouseDragging(0, 1)) {
            ImVec2 a, b;
            celda(L.layers[capa], a, b);
            const ImVec2 c = (a + b) * .5f;
            float g = (std::atan2(mo.y - c.y, mo.x - c.x) - std::atan2(m0.y - c.y, m0.x - c.x)) * 57.29578f;
            while (g > 180) g -= 360;
            while (g < -180) g += 360;
            L.layers[capa].rotation = ((giro0 + (int)std::lround(g / 90) * 90) % 360 + 360) % 360;
            Sincroniza(L);
        } else if (act && capa >= 0 && modo && ImGui::IsMouseDragging(0, 2)) {
            const float dx = (mo.x - m0.x) / z.x, dy = (mo.y - m0.y) / z.y;
            float x0 = c0[0], y0 = c0[1], x1 = x0 + c0[2], y1 = y0 + c0[3];
            auto im = [&](float v) { return iman ? Iman(v) : v; };
            if (modo == 16) {
                auto pega = [&](float p, float q) { const float a = im(p), b = im(p + q); if (a != p && (b == p + q || std::fabs(a - p) <= std::fabs(b - p - q))) return a; return b != p + q ? b - q : p; };
                x0 = pega(std::clamp(x0 + dx, 0.f, 1 - c0[2]), c0[2]);
                y0 = pega(std::clamp(y0 + dy, 0.f, 1 - c0[3]), c0[3]);
                x1 = x0 + c0[2];
                y1 = y0 + c0[3];
            } else {
                if (modo & 1) x0 = im(std::clamp(x0 + dx, 0.f, 1.f));
                if (modo & 2) x1 = im(std::clamp(x1 + dx, 0.f, 1.f));
                if (modo & 4) y0 = im(std::clamp(y0 + dy, 0.f, 1.f));
                if (modo & 8) y1 = im(std::clamp(y1 + dy, 0.f, 1.f));
            }
            LayerConfig& c = L.layers[capa];
            if (!c.parent) L.autoLayout = false;  // colocada a mano: se acaba el reparto automático
            c.cell[0] = std::min(x0, x1); c.cell[1] = std::min(y0, y1);
            c.cell[2] = std::fabs(x1 - x0); c.cell[3] = std::fabs(y1 - y0);
            ClampCell(c.cell);
            if (c.parent) { const int o = LayerIndexById(L.layers, c.parent); if (o >= 0) ComputeRel(c, L.layers[o]); }
            Sincroniza(L);
        }
    }
    // un clip de la biblioteca encima: se resalta la capa que lo va a enseñar
    if (!trae.empty()) {
        int k = -1;
        if (m.soloId) k = LayerIndexById(L.layers, m.soloId);
        else {
            const auto o = DrawOrder(L.layers);
            for (int q = (int)o.size() - 1; q >= 0 && k < 0; --q) {
                const LayerConfig& l = L.layers[o[q]];
                const ImVec2 a = p0 + ImVec2(l.cell[0] * z.x, l.cell[1] * z.y), b = a + ImVec2(l.cell[2] * z.x, l.cell[3] * z.y);
                if (!l.hidden && mo.x >= a.x && mo.x < b.x && mo.y >= a.y && mo.y < b.y) k = o[q];
            }
            if (k >= 0 && L.layers[k].parent) k = LayerIndexById(L.layers, L.layers[k].parent);
        }
        ImVec2 a = p0, b = p0 + z;
        if (k >= 0 && !m.soloId) { const LayerConfig& l = L.layers[k]; a = p0 + ImVec2(l.cell[0] * z.x, l.cell[1] * z.y); b = a + ImVec2(l.cell[2] * z.x, l.cell[3] * z.y); }
        const char r = RefPara(L, k, trae);
        const std::string que = k < 0 ? "Imagen" : L.layers[k].kind == 2 ? ScopeTypeName(L.layers[k].scope.type) : "Imagen", t = r ? que + " · " + m.pr.NombreDe(trae) : "Ya hay seis referencias", s = !r ? "Quita una para poder usar otro clip" : (k < 0 ? "Capa nueva, con " : "Cambia la entrada a ") + NombreDe(r);
        d->AddRectFilled(a, b, C(0x2a2533, .72f));
        d->AddRect(a, b, C(0xc9a4ff), 0, P(3));
        { Fuente f(14, true); d->AddText((a + b - ImGui::CalcTextSize(t.c_str())) * .5f - ImVec2(0, P(9)), C(0xffffff), t.c_str()); }
        { Fuente f(12); d->AddText((a + b - ImGui::CalcTextSize(s.c_str())) * .5f + ImVec2(0, P(10)), C(0xe6d6ff), s.c_str()); }
        if (suelta) { ctx[0] = (mo.x - p0.x) / z.x; ctx[1] = (mo.y - p0.y) / z.y; PonClip(L, k, trae); }
    }
    d->PopClipRect();
    MenuClic(L);
    // el teclado es de las capas solo si el último clic ha sido aquí
    if (ultimo == EnCapas && pantalla == Principal && !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
        if (!m.soloId && ImGui::IsKeyPressed(ImGuiKey_Escape)) capa = -1;
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) BorraCapa(L);
        if (ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_C) && capa >= 0) copiaCapa = CapaConHijas(L, capa);
        if (ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_V)) PegaCapa(L, copiaCapa);
        if (ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_D)) PegaCapa(L, CapaConHijas(L, capa));
    }
    ImGui::SetCursorScreenPos(ImVec2(caja0.x + P(10), caja0.y + caja.y - P(25)));
    Casilla("iman", "Imantar", iman, "Al mover o cambiar de tamaño, las capas se ajustan a mitades, tercios, cuartos y sextos");
    const std::string inf = std::to_string(ow) + " × " + std::to_string(oh);
    std::string ay = "Alt: medir un punto · Doble clic: ver solo una capa";
    Fuente f(11);
    const float ti = ImGui::CalcTextSize(inf.c_str()).x, ta = ImGui::CalcTextSize(ay.c_str()).x;
    d->AddText(ImVec2(caja0.x + caja.x - P(10) - ti, caja0.y + caja.y - P(23)), C(kGris2), inf.c_str());
    if (ta + ti + P(130) < caja.x) d->AddText(ImVec2(caja0.x + (caja.x - ta) / 2, caja0.y + caja.y - P(23)), C(kGris2), ay.c_str());
}

// ------------------------------------------------------------------ capas
void Interfaz::Capas(float w, float h) {
    ImGui::BeginChild("capas", ImVec2(w, h));
    LayoutConfig& L = *LayoutAhora();
    if (capa >= (int)L.layers.size()) capa = -1;
    TxtFila("Capas", kTexto, 13, true);
    Derecha(P(64));
    Bot b;
    b.pt = 12;
    b.margen = 9;
    b.tip = "Una imagen o un scope de cualquier cámara";
    if (Boton("+ Capa", b)) ImGui::OpenPopup("mas");
    {
        EstiloMenu e;
        if (ImGui::BeginPopup("mas")) {
            MenuCapa(L, .5f, .5f);
            ImGui::EndPopup();
        }
    }
    // de la de delante a la del fondo, cada una con su leyenda debajo
    std::vector<int> filas;
    for (int i = (int)L.layers.size() - 1; i >= 0; --i) {
        if (L.layers[i].parent) continue;
        filas.push_back(i);
        for (int k = (int)L.layers.size() - 1; k >= 0; --k) if (L.layers[k].parent == L.layers[i].id) filas.push_back(k);
    }
    int de = -1, a = -1, enCapa = -1;
    std::string clip;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, P(3)));
    for (int i : filas) {
        LayerConfig& l = L.layers[i];
        ImGui::PushID(l.id);
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(27));
        ImGui::SetNextItemAllowOverlap();
        if (ImGui::InvisibleButton("l", z)) ElijeCapa(i);
        bool encima = false;
        if (ImGui::BeginDragDropTarget()) { bool suelta = false; const std::string x = ClipEncima(suelta, false); encima = !x.empty(); if (suelta) { enCapa = i; clip = x; } ImGui::EndDragDropTarget(); }
        const bool derecho = ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(i == capa ? ultimo == EnBiblioteca || ultimo == EnReferencias ? 0x2f3438 : kSel : ImGui::IsItemHovered() ? 0x24272a : kPanel), P(4));
        if (encima) d->AddRect(p, p + z, C(0xc9a4ff), P(4), P(2));
        if (!l.parent) {
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("capa", &l.id, sizeof(int)); ImGui::EndDragDropSource(); }
            if (ImGui::BeginDragDropTarget()) { if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("capa")) { de = *(const int*)pl->Data; a = l.id; } ImGui::EndDragDropTarget(); }
        }
        Tip("La primera de la lista queda delante. Arrastra para cambiar el orden");
        const float x = p.x + P(l.parent ? 22.f : 8.f);
        d->AddRectFilled(ImVec2(x, p.y + P(9)), ImVec2(x + P(9), p.y + P(18)), l.hidden ? ConAlfa(ColCapa(l), 90) : ColCapa(l), P(2));
        Fuente f(12);
        const std::string n = NombreCapa(l);
        const ImVec2 t = ImGui::CalcTextSize(n.c_str());
        const char* ojo = l.hidden ? "Oculta" : "Visible";
        const float to = ImGui::CalcTextSize(ojo).x + P(14), fin = p.x + z.x - to;
        ImGui::PushStyleColor(ImGuiCol_Text, C(l.hidden ? 0x7d848a : kTexto));
        ImGui::RenderTextEllipsis(d, ImVec2(x + P(16), std::floor(p.y + (z.y - t.y) / 2)), ImVec2(fin, p.y + z.y), fin, n.c_str(), nullptr, &t);
        ImGui::PopStyleColor();
        ImGui::SetCursorScreenPos(ImVec2(fin, p.y));
        if (ImGui::InvisibleButton("ojo", ImVec2(to, z.y))) { l.hidden = !l.hidden; if (L.autoLayout) TileLayers(L); }
        d->AddText(ImVec2(fin + P(7), std::floor(p.y + (z.y - t.y) / 2)), C(ImGui::IsItemHovered() ? kTexto : kGris), ojo);
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(z);
        ImGui::PopID();
        if (derecho) { ElijeCapa(i); ctx[0] = ctx[1] = .5f; ImGui::OpenPopup("capa"); }
    }
    ImGui::PopStyleVar();
    if (enCapa >= 0) PonClip(L, enCapa, clip);
    if (de >= 0 && de != a) {  // por identificador: la lista va al revés que el dibujo
        const int id = capa >= 0 ? L.layers[capa].id : -1, i = LayerIndexById(L.layers, de);
        const int j0 = LayerIndexById(L.layers, a);
        const LayerConfig x = L.layers[i];
        L.layers.erase(L.layers.begin() + i);
        L.layers.insert(L.layers.begin() + std::min(j0, (int)L.layers.size()), x);
        SyncSubLayers(L);
        if (L.autoLayout) TileLayers(L);
        capa = id >= 0 ? LayerIndexById(L.layers, id) : -1;
    }
    MenuClic(L);
    if (filas.empty()) Parrafo("Este layout está vacío. Añade una capa con «+ Capa», con el clic derecho en el lienzo o arrastrando un clip de la biblioteca.");
    if (capa >= 0) {
        const ImVec2 p = ImGui::GetCursorScreenPos() + ImVec2(0, P(4));
        ImGui::GetWindowDrawList()->AddLine(p, p + ImVec2(ImGui::GetContentRegionAvail().x, 0), C(kLinea));
        Hueco(1, 8);
        ImGui::PushID(L.layers[capa].id);
        CapaElegida(L);
        ImGui::PopID();
    } else if (!filas.empty()) Parrafo("Elige una capa para ver sus opciones: imagen, escalado, recorte, False Color…", kGris2);
    ImGui::EndChild();
}

void Interfaz::CapaElegida(LayoutConfig& L) {
    LayerConfig& l = L.layers[capa];
    const float an = ImGui::GetContentRegionAvail().x;
    Bot b;
    b.h = 26;
    b.pt = 12;
    b.margen = 9;
    if (l.parent) {
        Parrafo("Va con su capa: se mueve, gira y cambia de tamaño con ella. Se puede colocar aparte en el lienzo.");
        if (Boton("Quitar la leyenda", b)) BorraCapa(L);
        return;
    }
    auto campo = [&](const char* id, const char* n, const std::string& v, const std::vector<std::string>& op, const char* tip = nullptr) {
        Rotulo(n, tip);
        return Desplegable(id, v, op, 0, 28, kCampo, nullptr, 12);
    };
    std::vector<std::string> en, tipos = {"Imagen", "False Color"};
    std::vector<int> num;
    for (const auto* v : {&m.cams, &m.refs}) for (const auto& c : *v) { en.push_back(NombreDe(c.id) + (EsRef(c.id) ? " · " + m.pr.NombreDe(c.play) : "")); num.push_back(c.N()); }
    for (int k = 0; k < kScopeTypes; ++k) tipos.push_back(ScopeTypeName(k));
    std::string ea = NombreDe(IdDe(l.input));
    for (size_t k = 0; k < num.size(); ++k) if (num[k] == l.input) ea = en[k];
    int r = campo("en", "Entrada", ea, en, "La capa enseña el directo de esa cámara, su playback o sus pruebas en privado; o una referencia de la biblioteca");
    if (r >= 0) { l.input = num[r]; ElijeCapa(capa); Sincroniza(L); return; }
    r = campo("ti", "Tipo", tipos[l.kind == 2 ? l.scope.type + 2 : l.fc.empty() ? 0 : 1], tipos);
    if (r >= 0) { TipoCapa(L, capa, r == 0 ? -1 : r == 1 ? -2 : r - 2); return; }
    const std::vector<std::string> vis = {"Con look", "Sin CDL", "Limpio · log"};
    r = campo("vi", l.kind == 2 ? "Qué mide" : "Imagen", vis[l.vista], vis, "Con look sigue a la vista elegida en Color. Limpio es la señal de la cámara, y permite medir en Stops");
    if (r >= 0) { l.vista = r; Sincroniza(L); return; }
    if (l.kind == 2) { OpcionesScope(l); Hueco(1, 2); }
    else {
        // recortar y girar; debajo, el menú de la cámara. Después, el escalado, que depende de lo que se vea
        const bool rec = l.cropMode != 0 && l.cropOn, hayZona = m.ZonaMarcada(l.input).Hay(), sin = l.sinMenu && hayZona && !rec;
        auto chip = [&](const std::string& t, bool on, const char* tip, float ancho) {
            Bot q;
            q.h = 26; q.pt = 12; q.margen = 4; q.w = ancho;
            q.fondo = on ? kAzul : kCampo;
            q.texto = on ? 0xffffff : kTexto;
            q.tip = tip;
            return Boton(t.c_str(), q);
        };
        const float me = (an / S - 6) / 2;
        Hueco(1, 1);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(6)));
        if (chip("Recortar", rec, "Qué parte de la señal usa esta capa: separar un multiview o hacer zoom. Al quitarlo se recuerda", me)) {
            if (!rec && l.cropMode == 0) { const Zona z = sin ? m.ZonaMarcada(l.input) : Zona(); l.cropMode = 1; l.crop[0] = z.x; l.crop[1] = z.y; l.crop[2] = z.w; l.crop[3] = z.h; }
            l.cropOn = !rec;
        }
        ImGui::SameLine();
        if (chip(l.rotation ? "Girar 90° · " + std::to_string(l.rotation) + "°" : "Girar 90°", l.rotation != 0, "Cada clic, 90° más a la derecha", me)) { l.rotation = (l.rotation + 90) % 360; Sincroniza(L); }
        if (chip("Sin menú", sin, "Quita de esta capa el menú y las líneas de encuadre de la cámara. La primera vez se marca la zona encima de la imagen", me)) {
            if (!hayZona) MarcaZona(capa);
            else { l.sinMenu = !sin; if (l.sinMenu) l.cropOn = false; }
        }
        if (hayZona && l.sinMenu) { ImGui::SameLine(); if (chip("Cambiar la zona…", false, "La parte de la imagen sin menú. Vale para todas las capas de esta cámara y para sus scopes", me)) MarcaZona(capa); }
        ImGui::PopStyleVar();
        if (const Camara* c = m.Busca(IdDe(l.input)); c && hayZona && !c->play.empty() && m.pr.menuPlay && !rec) Parrafo(m.pr.menuPlay == 1 ? "En playback, siempre sin menú: Ajustes › Grabación" : "En playback, siempre con menú: Ajustes › Grabación", kGris, 11);
        if (rec) Recorte(l);
        Escalado(l);
        // false color
        const InputConfig in = m.Mide(l);
        const bool log = FcCurveIsLog(in.curve), fc = !l.fc.empty();
        if (fc) {
            std::vector<std::string> ids, noms;
            for (const auto& s : m.cfg.fcScales) if (log || !s.stops) { ids.push_back(s.id); noms.push_back(s.name); }
            const FcScale* s = FcFindScale(m.cfg, EscalaFc(m.cfg, l, in));
            r = campo("es", log ? "Escala · mide la señal en log" : "Escala · mide la imagen con el look, en IRE", s ? s->name : "", noms, "En log se mide en Stops; una imagen ya convertida, en IRE. Al cambiar de una a otra vuelve la escala que tenías en cada una");
            if (r >= 0) { (log ? l.fc : l.fcIre) = ids[r]; Sincroniza(L); return; }
            Bot be;
            be.h = 26;
            be.pt = 12;
            be.tip = "Cambiar sus colores y sus tramos, o hacer otra";
            if (Boton("Cambiar la escala…", be) && s) { escLayout = L.name; AbreEscalas(s->id, l.input, l.id); }
            if (Casilla("de", "Medir la imagen que se ve", l.fcAfterLut, "Quitado, mide siempre la señal de la cámara, en Stops. Puesto, mide la imagen de esta capa: con el look, en IRE; si está en limpio, en Stops")) { Sincroniza(L); return; }
            int ley = -1;
            for (int k = 0; k < (int)L.layers.size(); ++k) if (L.layers[k].kind == 1 && L.layers[k].parent == l.id) ley = k;
            bool on = ley >= 0;
            if (Casilla("le", "Leyenda", on, "La barra de colores, dentro de la capa")) {
                const int id = l.id;
                if (on) {
                    LayerConfig x;
                    x.kind = 1;
                    x.parent = l.id;
                    x.input = l.input;
                    x.fc = l.fc;
                    x.fcIre = l.fcIre;
                    x.fcAfterLut = l.fcAfterLut;
                    x.vista = l.vista;
                    x.rel[1] = .92f; x.rel[2] = 1; x.rel[3] = .08f;
                    x.id = NextLayerId(L);
                    L.layers.push_back(x);
                } else L.layers.erase(L.layers.begin() + ley);
                SyncSubLayers(L);
                capa = LayerIndexById(L.layers, id);
                return;
            }
            const std::string nota = m.NotaFc(l);
            if (!nota.empty()) Parrafo(nota, kAmbar, 11);
        }
        if (Camara* c = m.Busca(IdDe(l.input))) OpcionesCortina(*c);
        Casilla("gu", "Guías de encuadre", l.guias, ConAtajo("Las que estén puestas en la lista del proyecto", "guias"));
        if (l.guias) { Bot g; g.h = 26; g.pt = 12; g.tip = "Proporciones, tamaño, color y zona segura, o importarlas de ARRI o de un FDL"; if (Boton("Cambiar las guías…", g)) AbreGuias(l.input); }
        Casilla("ga", "Avisar fuera de rango", l.gamut, "Raya en magenta lo que pasa del 100 % y en azul lo que baja del 0 %");
    }
    b.w = (an / S - 6) / 2;
    if (l.kind == 2) { if (Boton(l.rotation ? ("Girar 90° · " + std::to_string(l.rotation) + "°").c_str() : "Girar 90°", b)) { l.rotation = (l.rotation + 90) % 360; Sincroniza(L); } }
    if (Boton("Ordenar capas", b)) { L.autoLayout = true; TileLayers(L); }
    Tip("Coloca todas las capas del layout, y las mantiene ordenadas al añadir o quitar");
    ImGui::SameLine();
    if (Boton("Borrar capa", b)) BorraCapa(L);
}

// Reescalado: el mismo que en Rotato. Automático según cuánto se amplía o se reduce la capa, o un preset, o a mano.
void Interfaz::Escalado(LayerConfig& l) {
    int w = 0, h = 0, ow, oh;
    m.TamanoLayout(LayoutAhora()->name, ow, oh);
    LayerPlacement pl;
    const Zona zo = m.ZonaDe(l);
    InputConfig in;
    in.crop[0] = zo.x; in.crop[1] = zo.y; in.crop[2] = zo.w; in.crop[3] = zo.h;
    const bool sabe = m.TamanoEntrada(l.input, w, h) && PlaceLayer(l, in, w, h, ow, oh, pl);
    const float zoom = sabe ? pl.zoom : 1;
    ScaleSettings v = ResolveScale(m.cfg, l, zoom);
    Rotulo("Escalado", "Automático no toca nada a 1:1 y añade nitidez poco a poco, según cuánto se amplía o se reduce de verdad la capa");
    std::vector<std::string> op = {"Automático"}, ids = {"auto"};
    std::string act = l.scale == "auto" ? "Automático" : l.scale;
    for (const auto& p : m.cfg.scalePresets) { op.push_back(p.name); ids.push_back(p.id); if (p.id == l.scale) act = p.name; }
    if (l.scaleCustom) act += " · modificado";
    const int r = Desplegable("esc", act, op, 0, 28, kCampo, nullptr, 12);
    if (r >= 0) { l.scale = ids[r]; l.scaleCustom = false; }
    const std::string z = !sabe ? "Sin señal" : zoom > 1.03f ? "Ampliada ×" + Coma(zoom, 2) : zoom < .97f ? "Reducida ×" + Coma(zoom, 2) : "1:1";
    Bot b;
    b.h = 24;
    b.pt = 12;
    b.margen = 8;
    const float tb = P(66);
    TxtCorto(z, ImGui::GetContentRegionAvail().x - tb - P(6), kGris, 11, false, 24);
    Derecha(tb);
    b.w = 66;
    if (Boton(escAbierto ? "Ocultar" : "Ajustar…", b)) escAbierto = !escAbierto;
    if (!escAbierto) return;
    bool c = false;
    const std::vector<std::string> fi = {"Lanczos-3", "Lanczos-4 (más nítido)", "Píxel exacto"};
    const int mapa[] = {0, 2, 1};
    Rotulo("Filtro", "Lanczos: al reducir conserva el detalle sin aliasing y al ampliar da transiciones limpias. Píxel exacto repite cada píxel");
    const int f = Desplegable("fil", fi[v.scaler == 2 ? 1 : v.scaler == 1 ? 2 : 0], fi, 0, 28, kCampo, nullptr, 12);
    if (f >= 0) { v.scaler = mapa[f]; c = true; }
    ImGui::BeginDisabled(v.scaler == 1);
    const ScaleSettings base = [&] { LayerConfig x = l; x.scaleCustom = false; return ResolveScale(m.cfg, x, zoom); }();
    double n = v.sharpen, a = v.antiRing;
    if (BarraFila("Nitidez", n, 0, 1.5, base.sharpen, Coma(n, 2), "Compensa el detalle que pierde el propio escalado: 0,20 al ampliar y 0,10 al reducir dejan la imagen como el original", 74, 34)) { v.sharpen = (float)n; c = true; }
    if (BarraFila("Anti-ringing", a, 0, 1, base.antiRing, Coma(a, 2), "Solo al ampliar: evita el halo junto a los bordes de mucho contraste", 74, 34)) { v.antiRing = (float)a; c = true; }
    ImGui::EndDisabled();
    if (c) { l.scaleCustom = true; l.custom = v; }
    if (sabe && v.scaler != 1 && v.sharpen > (zoom > 1.03f ? .2f : zoom < .97f ? .1f : 0.f) + .12f) Parrafo("Con esta nitidez la imagen sale con más definición que el original, y puede engañar al juzgar el foco.", kAmbar, 11);
    if (!l.scaleCustom) return;
    b.w = 0;
    if (Boton("Guardar como preset…", b)) { nombrePreset.clear(); ImGui::OpenPopup("preset"); }
    EstiloMenu e;
    if (ImGui::BeginPopup("preset")) {
        Txt("Nombre del preset", kGris2, 11);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        const bool intro = Texto("np", nombrePreset, 180, 28, nullptr, kFondo, ImGuiInputTextFlags_EnterReturnsTrue);
        if ((Boton("Guardar") || intro) && !nombrePreset.empty()) {
            ScalePreset p;
            int k = 1;
            while (FindScalePreset(m.cfg, "u" + std::to_string(k))) ++k;
            p.id = "u" + std::to_string(k);
            p.name = nombrePreset;
            p.s = l.custom;
            m.cfg.scalePresets.push_back(p);
            l.scale = p.id;
            l.scaleCustom = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void Interfaz::Recorte(LayerConfig& l) {
    const Camara* c = m.Busca(IdDe(l.input));
    int w = 0, h = 0;
    if (!c || !c->tex || !m.TamanoEntrada(l.input, w, h)) { Parrafo("Hace falta señal para dibujar el recorte."); return; }
    if (l.cropMode != 2) {
        l.crop[0] *= w; l.crop[1] *= h; l.crop[2] *= w; l.crop[3] *= h;
        l.cropMode = 2;
    }
    const float an = ImGui::GetContentRegionAvail().x, s = an / w;
    const ImVec2 z(an, h * s), p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("reco", z);
    const bool act = ImGui::IsItemActive(), enc = ImGui::IsItemHovered();
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddImage((ImTextureID)(intptr_t)c->tex, p, p + z);
    const ImVec2 a = p + ImVec2(l.crop[0], l.crop[1]) * s, b = a + ImVec2(l.crop[2], l.crop[3]) * s;
    const ImU32 so = IM_COL32(0, 0, 0, 160);
    d->AddRectFilled(p, ImVec2(p.x + z.x, a.y), so);
    d->AddRectFilled(ImVec2(p.x, b.y), p + z, so);
    d->AddRectFilled(ImVec2(p.x, a.y), ImVec2(a.x, b.y), so);
    d->AddRectFilled(ImVec2(b.x, a.y), ImVec2(p.x + z.x, b.y), so);
    d->AddRect(a, b, ColCapa(l), 0, 2.f);
    const ImVec2 mo = ImGui::GetIO().MousePos;
    static int modo = 0;
    static float c0[4];
    static ImVec2 m0;
    if (enc && !act) Cursor(Borde(a, b, mo));
    if (ImGui::IsItemClicked(0)) {
        modo = Borde(a, b, mo);
        if (!modo) { modo = 10; l.crop[0] = (mo.x - p.x) / s; l.crop[1] = (mo.y - p.y) / s; l.crop[2] = l.crop[3] = 1; }
        memcpy(c0, l.crop, sizeof(c0));
        m0 = mo;
    }
    if (act && modo && ImGui::IsMouseDragging(0, 1)) {
        const float dx = (mo.x - m0.x) / s, dy = (mo.y - m0.y) / s, W = (float)w, H = (float)h;
        float x0 = c0[0], y0 = c0[1], x1 = x0 + c0[2], y1 = y0 + c0[3];
        if (modo == 16) { x0 = std::clamp(x0 + dx, 0.f, W - c0[2]); y0 = std::clamp(y0 + dy, 0.f, H - c0[3]); x1 = x0 + c0[2]; y1 = y0 + c0[3]; }
        else {
            if (modo & 1) x0 += dx;
            if (modo & 2) x1 += dx;
            if (modo & 4) y0 += dy;
            if (modo & 8) y1 += dy;
            x0 = std::clamp(x0, 0.f, W); x1 = std::clamp(x1, 0.f, W); y0 = std::clamp(y0, 0.f, H); y1 = std::clamp(y1, 0.f, H);
            if (x1 < x0) std::swap(x0, x1);
            if (y1 < y0) std::swap(y0, y1);
            if (l.cropLock) {  // zoom sin deformar: se conserva la proporción, anclado en el lado contrario
                const float A = W / H;
                float cw = (modo & 3) ? x1 - x0 : (y1 - y0) * A, ch = cw / A;
                const float ax = (modo & 1) ? c0[0] + c0[2] : c0[0], ay = (modo & 4) ? c0[1] + c0[3] : c0[1];
                const float mw = (modo & 1) ? ax : W - ax, mh = (modo & 4) ? ay : H - ay, q = std::min({1.f, mw / std::max(cw, 1.f), mh / std::max(ch, 1.f)});
                cw *= q; ch *= q;
                x0 = (modo & 1) ? ax - cw : ax; x1 = x0 + cw;
                y0 = (modo & 4) ? ay - ch : ay; y1 = y0 + ch;
            }
        }
        if (x1 - x0 >= 8 && y1 - y0 >= 8) { l.crop[0] = std::round(x0); l.crop[1] = std::round(y0); l.crop[2] = std::round(x1 - x0); l.crop[3] = std::round(y1 - y0); }
    }
    Casilla("prop", "Mantener proporción", l.cropLock, "Conserva la forma de la imagen: funciona como un zoom sin deformar");
    Derecha(P(24));
    if (Restablece("rr", "Volver a toda la imagen", l.crop[0] > 0 || l.crop[1] > 0 || l.crop[2] < w || l.crop[3] < h)) { l.crop[0] = l.crop[1] = 0; l.crop[2] = (float)w; l.crop[3] = (float)h; }
}

void Interfaz::OpcionesScope(LayerConfig& l) {
    ScopeConfig& s = l.scope;
    const ScopeConfig antes = s;
    const bool log = FcCurveIsLog(m.MideImagen(l).curve);
    auto campo = [&](const char* id, const char* n, int& v, const std::vector<std::string>& op, const char* tip = nullptr) {
        Rotulo(n, tip);
        const int r = Desplegable(id, op[std::clamp(v, 0, (int)op.size() - 1)], op, 0, 28, kCampo, nullptr, 12);
        if (r >= 0) v = r;
    };
    if (ScopeModeCount(s.type) > 1) {
        std::vector<std::string> op;
        for (int k = 0; k < ScopeModeCount(s.type); ++k) op.push_back(ScopeModeName(s.type, k));
        campo("mo", s.type == kScopeCie ? "Espacio de la señal" : "Modo", s.mode, op);
    }
    if (s.type == kScopeCie) campo("fu", "Marcar fuera de", s.cieCheck, {"Nada", "Rec 709", "P3", "Rec 2020"}, "Pinta en magenta los colores que no caben en ese espacio");
    if (s.type == kScopeWaveform || s.type == kScopeSatLum) {
        const std::vector<std::pair<int, std::string>> es = {{0, "IRE"}, {3, "8 bits"}, {1, "10 bits"}, {2, "Stops"}, {4, "PQ, nits"}, {5, "HLG, nits (1000)"}};
        std::vector<std::string> op;
        std::vector<int> val;
        std::string act = "IRE";  // unos Stops elegidos en log se quedan en IRE mientras mida la imagen con el look
        for (const auto& x : es) { if (x.first == 2 && !log) continue; op.push_back(x.second); val.push_back(x.first); if (x.first == s.scale) act = x.second; }
        Rotulo("Escala", "Los Stops salen al medir la señal limpia, en log. PQ y HLG son para una salida HDR");
        const int r = Desplegable("sc", act, op, 0, 28, kCampo, nullptr, 12);
        if (r >= 0) s.scale = val[r];
    }
    if (s.type == kScopeVector) {
        campo("zo", "Zona", s.zone, {"Toda la imagen", "Sombras", "Medios", "Luces"}, "Solo los píxeles de un tercio de la luminancia");
        bool z2 = s.zoom == 2;
        if (Casilla("z2", "Zoom ×2", z2)) s.zoom = z2 ? 2 : 1;
        Casilla("pi", "Línea de piel", s.skin);
    }
    if (s.type == kScopeWaveform) Casilla("mm", "Máximo y mínimo", s.peaks, "Marca el valor más alto y el más bajo de cada canal");
    Casilla("re", "Retícula", s.grid);
    ImGui::BeginDisabled(!s.grid);
    double g = s.gridAlpha, f = s.bg;
    if (BarraFila("Opacidad", g, .05, 1, 1, Coma(g, 2), "De las líneas y los números", 74, 34)) s.gridAlpha = (float)g;
    ImGui::EndDisabled();
    if (BarraFila("Fondo", f, 0, 1, .7, Coma(f, 2), "Opacidad del fondo negro. A cero deja ver la imagen de debajo", 74, 34)) s.bg = (float)f;
    if (!SameScope(antes, s)) m.cfg.scopeDefaults[s.type] = s;  // el siguiente de este tipo sale igual
}

// ------------------------------------------------------------------ salidas
void Interfaz::Salidas(float w, float h) {
    ImGui::BeginChild("salidas", ImVec2(w, h));
    TxtFila("Salidas", kTexto, 13, true);
    Derecha(P(68));
    Bot b;
    b.pt = 12;
    b.margen = 9;
    b.tip = "Otro monitor, por una toma SDI o en una ventana";
    if (Boton("+ Salida", b)) {
        Salida& s = m.AnadeSalida();
        s.layout = LayoutAhora()->name;
        const auto l = m.Libres(true, "");
        if (!l.empty()) s.toma = l[0].first;
    }
    std::vector<std::string> ly;
    for (const auto& l : m.cfg.layouts) ly.push_back(l.name);
    int quita = -1;
    for (int i = 0; i < (int)m.salidas.size(); ++i) {
        Salida& s = m.salidas[i];
        ImGui::PushID(s.uid);
        {
            Tarjeta t("s", kPanel, 8, 6, 0, kLinea);
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(5)));
            const float an = ImGui::GetContentRegionAvail().x;
            Texto("n", s.nombre, (an - P(26)) / S, 24, nullptr, kPanel);
            ImGui::SameLine(0, P(2));
            if (Equis("x", "Quitar salida", 22, 24)) quita = i;
            const auto l = m.Libres(true, s.toma);
            std::vector<std::string> op = {"Ventana", m.tomas.empty() ? "#No hay ninguna tarjeta" : l.empty() ? "#No quedan tomas libres" : "#Tarjeta"}, ids = {"", ""};
            std::string act = s.toma.empty() ? "Ventana" : "Tarjeta desconectada";
            for (const auto& x : l) { op.push_back(x.second); ids.push_back(x.first); if (x.first == s.toma) act = x.second; }
            Rotulo("Sale por", "Una toma SDI de la tarjeta, o una ventana en otro monitor del ordenador");
            int r = Desplegable("por", act, op, 0, 28, kCampo, nullptr, 12);
            if (r == 0 || r > 1) { s.toma = ids[r]; s.reinicia = true; if (r) s.abierta = false; }
            Rotulo("Layout", "Un layout, o una sola cámara a toda la salida");
            std::vector<std::string> lt = ly, li = ly;
            lt.push_back("#Una sola");
            li.push_back("");
            auto una = [&](char c2) { li.push_back(std::string("=") + c2); lt.push_back(NombreLayout(li.back())); };
            for (const auto& c2 : m.cams) una(c2.id);
            for (size_t k = 0; k < m.refs.size(); ++k) una((char)('1' + k));
            r = Desplegable("lay", NombreLayout(s.layout), lt, 0, 28, kCampo, nullptr, 12);
            if (r >= 0 && !li[r].empty()) s.layout = li[r];
            const float mitad = (an - P(6)) / 2 / S;
            ImGui::BeginGroup();
            Rotulo("Formato", s.toma.empty() ? "El de la ventana" : "Automático: el de la primera cámara con señal");
            if (s.toma.empty()) { ImGui::BeginDisabled(); Desplegable("fmt", "La ventana", {}, mitad, 28, kCampo, nullptr, 12); ImGui::EndDisabled(); }
            else {
                std::vector<std::string> fo = {"Automático"};
                for (const auto& k : StandardModeKeys()) fo.push_back(k);
                r = Desplegable("fmt", s.formato == "auto" ? "Automático" : s.formato, fo, mitad, 28, kCampo, nullptr, 12);
                if (r >= 0) { s.formato = r ? fo[r] : "auto"; s.reinicia = true; }
            }
            ImGui::EndGroup();
            ImGui::SameLine();
            ImGui::BeginGroup();
            Rotulo("Color", "Qué salida del look se ve en este monitor, si el look tiene SDR y HDR");
            const std::vector<std::string> dr = {"SDR", "HDR"};
            r = Desplegable("dr", s.rango, dr, mitad, 28, kCampo, nullptr, 12);
            if (r >= 0) s.rango = dr[r];
            ImGui::EndGroup();
            Rotulo("Durante el playback y en privado", "«Siempre en directo»: este monitor no se entera de tus playbacks ni de tus pruebas en privado. Sigue la cámara, con el último look enviado. Para el monitor del DOP mientras buscas referencias");
            const std::vector<std::string> pb = {"Enseña lo mismo que yo", "Siempre en directo"};
            r = Desplegable("pb", pb[s.directo], pb, 0, 28, s.directo ? 0x2c3e52 : kCampo, nullptr, 12);
            if (r >= 0) s.directo = r == 1;
            {
                Rotulo("LUT de este monitor", "El de calibración, si el monitor no lo lleva dentro. Es lo último que se aplica, y solo en esta salida: no toca el look, las LUT boxes ni lo que se exporta");
                std::vector<std::string> lu = {"Ninguno"};
                for (const auto& x : m.Calibraciones()) lu.push_back(x);
                lu.push_back("Buscar un .cube…");
                r = Desplegable("cal", s.lut.empty() ? "Ninguno" : s.lut, lu, 0, 28, kCampo, nullptr, 12);
                if (r == 0) s.lut.clear();
                else if (r == (int)lu.size() - 1) plat::PideArchivo("LUT de calibración de " + s.nombre, "LUT 3D", "cube", [this, uid = s.uid](const std::string& f) {
                    std::string n, err;
                    if (!m.CargaCalibracion(f, n, err)) { m.error = "No se puede cargar el LUT: " + err; return; }
                    m.error.clear();
                    for (auto& q : m.salidas) if (q.uid == uid) q.lut = n;
                });
                else if (r > 0) s.lut = lu[r];
            }
            if (s.toma.empty()) {
                Bot q;
                q.w = -1;
                q.pt = 12;
                q.fondo = s.abierta ? kCampo2 : kCampo;
                q.tip = "Arrástrala a otra pantalla y haz doble clic para verla entera. Esc la devuelve a ventana";
                if (Boton(s.abierta ? "Cerrar la ventana" : "Abrir la ventana", q)) s.abierta = !s.abierta;
            } else if (!s.error.empty()) Parrafo(s.error, 0xff9b90, 11);
            else if (s.out) {
                Txt("● En el aire · " + s.out->ModeName(), kVerde, 11);
                const uint64_t malos = s.out->Late() + s.out->Dropped();
                Tip(("Cola de " + std::to_string(s.cola) + " cuadros. Tarde o perdidos desde que arrancó: " + std::to_string(malos)).c_str());
                if (!s.nota.empty()) Parrafo(s.nota, kAmbar, 11);
            }
            ImGui::PopStyleVar();
        }
        ImGui::PopID();
    }
    if (quita >= 0) m.QuitaSalida(quita);
    ImGui::EndChild();
}

// ------------------------------------------------------------------ menús de arriba y claqueta
void Interfaz::BarraMenus(float alto) {
    const ImVec2 o = ImGui::GetCursorScreenPos(), z(ImGui::GetWindowWidth(), alto);
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(o, o + z, C(kBarra));
    d->AddLine(o + ImVec2(0, z.y - 1), o + z - ImVec2(0, 1), C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(P(8), P(7)));
    Camara& c = m.Cam(cam);
    const char* n[] = {"Archivo", "Edición", "Ver", "Herramientas", "Ajustes"};
    static float px = 0;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(2), 0));
    bool algo = false;
    for (int i = 0; i < 5; ++i) algo = algo || ImGui::IsPopupOpen(n[i]);
    std::string abre;
    for (int i = 0; i < 5; ++i) {
        if (i) ImGui::SameLine();
        Bot b;
        b.transparente = !ImGui::IsPopupOpen(n[i]);
        b.fondo = 0x34383c;
        b.r = 5;
        b.margen = 10;
        const float x = ImGui::GetCursorScreenPos().x;
        if (Boton(n[i], b)) { abre = n[i]; px = x; }
    }
    if (!abre.empty()) ImGui::OpenPopup(abre.c_str());
    ImGui::PopStyleVar();
    {
        EstiloMenu e;
        for (int i = 0; i < 5; ++i) {
            if (ImGui::IsPopupOpen(n[i])) ImGui::SetNextWindowPos(ImVec2(px, o.y + alto + P(2)), ImGuiCond_Appearing);
            if (!ImGui::BeginPopup(n[i])) continue;
            if (i == 0) {
                if (Item("Proyectos y ficha del rodaje…")) pantalla = Proyectos;
                ImGui::Separator();
                const bool varios = !sel.empty();
                if (Item(varios ? "Exportar los clips elegidos…" : "Exportar los clips a la vista…")) {
                    std::vector<std::string> v = sel;
                    if (v.empty()) for (int k : ListaVisible()) v.push_back(m.pr.clips[k].id);
                    if (!v.empty()) Exporta(v, varios ? std::to_string(v.size()) + " elegidos" : m.pr.NombreRuta(foco));
                }
                if (Item("Cargar CDL, ALE, EDL o AMF…")) CargaColor({});
                ImGui::Separator();
                if (Item("Guardar montaje…")) {
                    const std::string t = m.TextoCompartir();
                    plat::PideGuardar("Guardar el montaje", "Montaje de Project X", "pxmontaje", "Montaje", [this, t](const std::string& f) {
                        if (EscribeSeguro(f, t)) Avisa("Montaje guardado: cámaras, salidas, layouts, router, mesas, atajos y ajustes. Sin contraseñas");
                        else m.error = "No se puede escribir en ese sitio";
                    });
                }
                Tip("Cámaras, salidas, layouts, router, mesas, atajos y ajustes, en un archivo: para otro ordenador o para otra persona. Las contraseñas no van");
                if (Item("Cargar montaje…", !m.grabando)) plat::PideArchivo("Cargar un montaje", "Montaje de Project X", "pxmontaje", [this](const std::string& f) {
                    std::string err;
                    const std::string antes = m.TextoCompartir();
                    if (!m.LeeCompartido(LeeArchivo(f), err)) { m.error = "No se puede cargar el montaje: " + err; return; }
                    m.error.clear();
                    if (EscribeSeguro(plat::ConfigPath("Montaje anterior.pxmontaje"), antes)) m.aviso += ". El de antes está en la carpeta del programa";
                    if (!m.Busca(cam)) cam = m.cams[0].id;
                    capa = nodo = -1;
                    layout = 0;
                    defTan_.clear();
                });
                Tip("Cambia las cámaras, las salidas, los layouts y los ajustes. Los clips y los looks no se tocan");
                ImGui::Separator();
                if (Item("Abrir la carpeta del proyecto")) plat::OpenFolder(carpeta::En(""));
                if (Item("Salir")) salir = true;
            } else if (i == 1) {
                const std::string de = c.play.empty() ? std::string(" · directo ") + c.L() : " · " + m.pr.NombreDe(c.play);
                if (Item("Copiar look" + de)) { m.portapapeles = m.LookDe(c); m.hayPortapapeles = true; }
                if (Item("Pegar look" + de, m.hayPortapapeles)) m.PonLookUnidas(c, m.portapapeles);
                if (Item("Reset color" + de)) { const Look a = m.LookDe(c); Look l = a; ResetColor(l); Avisa(m.Reparte(c, a, l)); }
                ImGui::Separator();
                if (Item("Elegir todos los clips", true, "Ctrl A")) { sel.clear(); for (int k : ListaVisible()) sel.push_back(m.pr.clips[k].id); ultimo = EnBiblioteca; }
                if (Item("No elegir ninguno", !sel.empty(), "Esc")) sel.clear();
                if (Item("Eliminar los clips elegidos…", !sel.empty(), "Supr")) borrando = sel;
            } else if (i == 2) {
                if (Item("Más sitio para la biblioteca")) reparto = .68f;
                if (Item("Más sitio para los layouts")) reparto = .24f;
                if (Item("Mitad y mitad")) reparto = .44f;
            } else if (i == 3) {
                if (Item("Datos de la señal SDI…")) { pantalla = Datos; if (!m.Busca(datosDe) || !m.Cam(datosDe).vivo.sdi) for (const auto& c2 : m.cams) if (c2.vivo.sdi) { datosDe = c2.id; break; } }
                ImGui::Separator();
                if (Item(("Captura de " + NombreDe(cam)).c_str(), true, ConAtajo("La imagen de su hueco, tal como se ve, en un JPG de la carpeta Capturas del proyecto", "captura"))) Haz("captura");
                if (Item("Guías de encuadre…")) AbreGuias(m.Cam(cam).N());
                if (Item("Escalas de False Color…")) AbreEscalas(m.cfg.fcDefaultStops, m.Cam(cam).N(), -1);
                Item("LUT boxes…", false, "Aún no");
                if (Item("Router de vídeo…")) pantalla = Router;
                if (Item("Stream Deck…")) { ajuste = "deck"; pantalla = Ajustes; }
                if (Item("Mesas de color…")) { ajuste = "tangent"; pantalla = Ajustes; }
            } else {
                const std::pair<const char*, const char*> a[] = {{"grabacion", "Grabación…"}, {"etiquetas", "Etiquetas…"}, {"exportar", "Exportar…"}, {"davinci", "DaVinci…"}, {"dispositivos", "Dispositivos…"}, {"general", "General…"}, {"atajos", "Atajos de teclado…"}};
                for (const auto& x : a) if (Item(x.second)) { ajuste = x.first; pantalla = Ajustes; }
            }
            ImGui::EndPopup();
        }
    }
    // en el centro, el rodaje
    {
        const std::string dia = "Día " + m.pr.claqueta["d"];
        Bot b;
        b.negrita = true;
        b.transparente = true;
        b.tip = "Cambiar de proyecto y ficha del rodaje";
        float a, q;
        { Fuente f(13, true); a = ImGui::CalcTextSize(m.pr.nombre.c_str()).x + P(24); }
        q = ImGui::CalcTextSize(dia.c_str()).x;
        ImGui::SetCursorScreenPos(ImVec2(std::floor(o.x + (z.x - a - q) / 2), o.y + P(7)));
        if (Boton((m.pr.nombre + "##rod").c_str(), b)) pantalla = Proyectos;
        ImGui::SameLine(0, 0);
        TxtFila(dia, kGris);
    }
    // a la derecha, grabar a mano
    float x;
    {
        Bot b;
        b.r = 6;
        b.w = 84;
        const bool si = m.grabando && !m.ensayo;  // en un ensayo, «Grabar» sigue ahí: lo cierra y empieza la buena
        b.fondo = si ? 0x3a1f1c : kCaja;
        b.borde = si ? 0xc0392b : 0x3a3e42;
        b.izquierda = true;
        b.margen = 28;
        b.tip = si ? "Para todas las cámaras que estén grabando" : m.ensayo ? "Cierra el ensayo y empieza a grabar la buena" : m.cams.size() > 1 ? "Graba todas las cámaras a la vez, un clip por cámara. Para grabar solo una, su botón ● en Entradas." : "Graba un clip. Lo que se graba de las tomas SDI está en Ajustes › Grabación";
        ImGui::SetCursorScreenPos(ImVec2(o.x + z.x - P(b.w + 10), o.y + P(7)));
        if (Boton(si ? "Parar##grab" : "Grabar##grab", b)) m.Graba(!si);
        const ImVec2 q = ImGui::GetItemRectMin() + ImVec2(P(16), P(14));
        if (si) d->AddRectFilled(q - ImVec2(P(4), P(4)), q + ImVec2(P(4), P(4)), C(0xff6b5c), P(1));
        else d->AddCircleFilled(q, P(4.5f), C(0xa7adb3), 16);
        x = ImGui::GetItemRectMin().x;
        b.izquierda = false;
        b.margen = 6;
        b.w = 72;
        b.fondo = m.ensayo ? 0x3d3214 : kCaja;
        b.borde = m.ensayo ? 0xd9a93a : 0x3a3e42;
        b.texto = m.ensayo ? kAmbar : kTexto;
        const std::string te = ConAtajo(m.ensayo ? "Para el ensayo y lo deja en la biblioteca" : "Graba un ensayo, aunque la cámara no grabe: empieza unos segundos antes, no sube la toma ni gasta número de clip. Si la cámara graba, se cierra solo y empieza la buena", "ensayo");
        b.tip = te.c_str();
        ImGui::SetCursorScreenPos(ImVec2(x - P(b.w + 6), o.y + P(7)));
        ImGui::BeginDisabled(si);
        if (Boton(m.ensayo ? "Parar##ens" : "Ensayo##ens", b)) m.Ensaya();
        ImGui::EndDisabled();
        x = ImGui::GetItemRectMin().x;
    }
    // y al lado el trigger: llega por el SDI, por red o leído en la imagen
    if (std::any_of(m.cams.begin(), m.cams.end(), [](const Camara& c) { return c.vivo.sdi || c.red; })) {
        const char* t = m.armado ? "Trigger armado" : "Trigger desarmado";
        Bot b;
        b.r = 6;
        b.w = ImGui::CalcTextSize("Trigger desarmado").x / S + 38;  // siempre igual de ancho
        b.fondo = kCaja;
        std::string tip = m.armado ? "Armado: cuando una cámara graba, se graba su clip. Clic para desarmarlo." : "Desarmado: aunque la cámara grabe, no se crea ningún clip. Clic para armarlo.";
        bool llega = false;
        for (const auto& c : m.cams) if (c.vivo.sdi || c.red) {
            llega = llega || c.dato.rec >= 0;
            tip += "\n" + NombreDe(c.id) + ": " + (c.dato.rec < 0 ? "no llega el REC" : std::string(c.dato.rec ? "grabando" : "en espera") + (c.recDe == Camara::Red_ ? ", por red" : c.recDe == Camara::Imagen_ ? ", leído en la imagen" : ", por la señal"));
        }
        if (!llega) tip += "\nPara que llegue, la cámara tiene que mandarlo y la tarjeta dejar leerlo: las AJA y las DeckLink 8K Pro. Con cualquier otra: conectar la cámara por red o leer el REC en la imagen, en el «•••» de su entrada";
        b.borde = m.armado ? (llega ? 0x7a3a37 : 0x7a6a37) : 0x3a3e42;
        b.texto = m.armado ? (llega ? kTexto : kAmbar) : kGris;
        b.izquierda = true;
        b.margen = 28;
        b.tip = tip.c_str();
        ImGui::SetCursorScreenPos(ImVec2(x - P(b.w + 8), o.y + P(7)));
        if (Boton((std::string(t) + "##trig").c_str(), b)) m.armado = !m.armado;
        const ImVec2 q = ImGui::GetItemRectMin() + ImVec2(P(16), P(14));
        if (m.armado) d->AddCircleFilled(q, P(4.5f), C(llega ? 0xe0564f : kAmbar), 16);
        else d->AddCircle(q, P(4.f), C(0x7d848a), 16, P(1.5f));
        x = ImGui::GetItemRectMin().x;
    }
    x -= P(14);
    if (!m.errorGuardado.empty()) {
        Fuente f(12, true);
        const char* s = "No se está guardando";
        x -= ImGui::CalcTextSize(s).x + P(14);
        ImGui::SetCursorScreenPos(ImVec2(x, o.y + P(7)));
        TxtFila(s, 0xff9b90, 12, true, 28);
        Tip(m.errorGuardado.c_str());
    }
    const double min = m.MinutosDisco();
    if (min >= 0 && min < 30) {
        Fuente f(12, true);
        const std::string s = "Disco: quedan " + std::to_string((int)min) + " min";
        x -= ImGui::CalcTextSize(s.c_str()).x + P(14);
        ImGui::SetCursorScreenPos(ImVec2(x, o.y + P(7)));
        TxtFila(s, min < 5 ? 0xff9b90 : kAmbar, 12, true, 28);
        Tip("Grabando a la vez todas las tomas SDI. La carpeta y la calidad se cambian en Ajustes › Grabación");
    }
    if (const std::string am = AvisoMesa(); !am.empty()) {  // para no creer que los aros hacen otra cosa
        Fuente f(12, true);
        const std::string s = "Tangent · " + am;
        x -= ImGui::CalcTextSize(s.c_str()).x + P(14);
        ImGui::SetCursorScreenPos(ImVec2(x, o.y + P(7)));
        TxtFila(s, kAmbar, 12, true, 28);
        Tip("Lo que hace cada botón se elige en Ajustes › Mesas de color");
    }
    if (m.preparando) { Fuente f(12); const char* s = "Preparando el color…"; x -= ImGui::CalcTextSize(s).x; d->AddText(ImVec2(x, o.y + P(13)), C(kAmbar), s); }
    ImGui::SetCursorScreenPos(o + ImVec2(0, alto));
}

void Interfaz::Claqueta() {
    Txt("Claqueta · próximo clip", kTexto, 12, true);
    Tip("Lo que llevará el próximo clip que se grabe");
    auto& q = m.pr.claqueta;
    const float an = ImGui::GetContentRegionAvail().x, g = P(8), c4 = std::floor((an - 3 * g) / 4), c2 = std::floor((an - g) / 2);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(g, P(5)));
    auto campo = [&](const char* k, const char* n, float w, bool sigue, bool grande = false, const char* tip = nullptr) {
        if (sigue) ImGui::SameLine();
        ImGui::BeginGroup();
        Rotulo(n, tip);
        if (grande) ImGui::PushFont(normal, 15 * S);
        Texto(k, q[k], w / S, 28);
        if (grande) ImGui::PopFont();
        ImGui::EndGroup();
    };
    campo("d", "Día", c4, false, true);
    campo("sc", "Escena", c4, true, true);
    campo("sh", "Plano", c4, true, true);
    campo("tk", "Toma", c4, true, true, "Sube sola con cada clip bueno. Si es un texto, como SRS, no sube");
    campo("ie", "INT/EXT", c2, false);
    campo("dn", "Día/Noche", c2, true);
    campo("loc", "Localización", an, false);
    for (size_t i = 0; i < m.cams.size() && i < 4; ++i) {
        const std::string k = std::string("filt") + m.cams[i].id, n = std::string("Filtros ") + m.cams[i].L();
        campo(k.c_str(), n.c_str(), c2, i % 2 == 1);
    }
    campo("com", "Comentario", an, false, false, "Se borra después de cada clip");
    ImGui::PopStyleVar();
}
