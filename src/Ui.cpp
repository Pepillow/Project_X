#include "Ui.h"

#include <algorithm>
#include <cmath>

#include "imgui_internal.h"

namespace ui {
float S = 1;
ImFont *normal = nullptr, *negrita = nullptr;

void Estilo() {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    s.WindowPadding = ImVec2(0, 0);
    s.WindowBorderSize = s.ChildBorderSize = s.FrameBorderSize = 0;
    s.PopupBorderSize = 1;
    s.FrameRounding = P(4);
    s.PopupRounding = P(8);
    s.GrabRounding = P(6);
    s.GrabMinSize = P(10);
    s.ItemSpacing = ImVec2(P(6), P(6));
    s.ItemInnerSpacing = ImVec2(P(6), P(4));
    s.FramePadding = ImVec2(P(8), P(5));
    s.ScrollbarSize = P(9);
    s.ScrollbarRounding = P(5);
    s.CellPadding = ImVec2(P(8), P(4));
    s.DisabledAlpha = 0.45f;
    s.HoverDelayNormal = 0.45f;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = V(kTexto);
    c[ImGuiCol_TextDisabled] = V(kGris2);
    c[ImGuiCol_WindowBg] = V(kFondo);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = V(kCampo);
    c[ImGuiCol_Border] = V(0x44494e);
    c[ImGuiCol_FrameBg] = V(kCampo);
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = V(0x32363a);
    c[ImGuiCol_Button] = V(kCampo);
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_ButtonActive] = V(0x3a3f44);
    c[ImGuiCol_Header] = V(kSel);
    c[ImGuiCol_HeaderHovered] = V(0x3a4148);
    c[ImGuiCol_HeaderActive] = V(kAzul);
    c[ImGuiCol_CheckMark] = V(0xffffff);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = V(0x2e3236);  // casi como el fondo: que no llamen la atención
    c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] = V(0x454b51);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, .65f);
    c[ImGuiCol_NavCursor] = V(kAcento);
    c[ImGuiCol_TextSelectedBg] = V(kAcento, .45f);
    c[ImGuiCol_DragDropTarget] = V(kAcento);
}

static unsigned Aclara(unsigned c) {
    auto f = [](unsigned v) { return std::min(255u, (unsigned)(v * 1.14f + 6)); };
    return f(c >> 16 & 255) << 16 | f(c >> 8 & 255) << 8 | f(c & 255);
}

std::string Llano(const std::string& t) {
    static const std::pair<const char*, char> q[] = {{"á", 'a'}, {"é", 'e'}, {"í", 'i'}, {"ó", 'o'}, {"ú", 'u'}, {"ñ", 'n'}, {"Á", 'a'}, {"É", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ú", 'u'}};
    std::string r = t;
    for (const auto& x : q) for (size_t k; (k = r.find(x.first)) != std::string::npos;) r.replace(k, strlen(x.first), 1, x.second);
    for (auto& c : r) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    return r;
}
void Tip(const char* t) {
    if (!t || !*t || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(10), P(8)));
    if (ImGui::BeginTooltip()) {
        {
            Fuente f(12);
            ImGui::PushTextWrapPos(P(300));
            ImGui::TextUnformatted(t);
            ImGui::PopTextWrapPos();
        }
        ImGui::EndTooltip();
    }
    ImGui::PopStyleVar();
}

bool Boton(const char* texto, const Bot& b) {
    Fuente f(b.pt, b.negrita);
    const char* fin = ImGui::FindRenderedTextEnd(texto);
    const ImVec2 t = ImGui::CalcTextSize(texto, fin);
    const ImVec2 z(b.w > 0 ? P(b.w) : b.w < 0 ? std::max(1.f, ImGui::GetContentRegionAvail().x) : t.x + 2 * P(b.margen), P(b.h));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool r = ImGui::InvisibleButton(texto, z);
    const bool enc = ImGui::IsItemHovered();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float a = ImGui::GetStyle().Alpha;
    if (!b.transparente || enc) d->AddRectFilled(p, p + z, C(enc && !b.transparente ? Aclara(b.fondo) : b.transparente ? 0x3a4148 : b.fondo, a), P(b.r));
    if (b.borde) d->AddRect(p, p + z, C(b.borde, a), P(b.r));
    const float x = b.izquierda ? p.x + P(b.margen) : p.x + std::max(P(4), (z.x - t.x) / 2);
    const ImVec4 clip(p.x, p.y, p.x + z.x - P(3), p.y + z.y);
    d->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(std::floor(x), std::floor(p.y + (z.y - t.y) / 2)), C(b.texto, a), texto, fin, 0, &clip);
    Tip(b.tip);
    return r;
}

bool Equis(const char* id, const char* tip, float w, float h, unsigned color) {
    ImGui::PushID(id);
    const ImVec2 p = ImGui::GetCursorScreenPos(), z(P(w), P(h));
    const bool r = ImGui::InvisibleButton("x", z), enc = ImGui::IsItemHovered();
    const ImVec2 c = p + z * 0.5f;
    const float k = P(3.5f);
    const ImU32 col = C(enc ? 0xffffff : color, ImGui::GetStyle().Alpha);
    ImGui::GetWindowDrawList()->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), col, S * 1.4f);
    ImGui::GetWindowDrawList()->AddLine(c + ImVec2(k, -k), c + ImVec2(-k, k), col, S * 1.4f);
    Tip(tip);
    ImGui::PopID();
    return r;
}

void Txt(const std::string& t, unsigned color, float pt, bool neg) {
    Fuente f(pt, neg);
    Color c(color);
    ImGui::TextUnformatted(t.c_str(), t.c_str() + t.size());
}
void TxtFila(const std::string& t, unsigned color, float pt, bool neg, float h) {
    Fuente f(pt, neg);
    const ImVec2 p = ImGui::GetCursorScreenPos(), z = ImGui::CalcTextSize(t.c_str());
    ImGui::Dummy(ImVec2(z.x, P(h)));
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x, std::floor(p.y + (P(h) - z.y) / 2)), C(color, ImGui::GetStyle().Alpha), t.c_str());
}
void TxtCorto(const std::string& t, float w, unsigned color, float pt, bool neg, float h) {
    Fuente f(pt, neg);
    ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 z = ImGui::CalcTextSize(t.c_str());
    ImGui::Dummy(ImVec2(w, h > 0 ? P(h) : z.y));
    if (h > 0) p.y = std::floor(p.y + (P(h) - z.y) / 2);
    if (w < 2) return;
    ImGui::PushStyleColor(ImGuiCol_Text, C(color));
    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), p, p + ImVec2(w, z.y + 2), p.x + w, t.c_str(), t.c_str() + t.size(), &z);
    ImGui::PopStyleColor();
}
void Parrafo(const std::string& t, unsigned color, float pt) {
    Fuente f(pt);
    Color c(color);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(t.c_str());
    ImGui::PopTextWrapPos();
}
void Rotulo(const char* t, const char* tip) {
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(4)));
    ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0;  // al lado de un campo de texto no baja
    Txt(t, kGris, 11);
    Tip(tip);
    ImGui::PopStyleVar();
}
void Hueco(float w, float h) { ImGui::Dummy(ImVec2(P(w), P(h))); }
void Derecha(float ancho) {
    ImGui::SameLine();
    const float x = ImGui::GetWindowContentRegionMax().x - ancho;
    if (x > ImGui::GetCursorPosX()) ImGui::SetCursorPosX(x);
}

int Desplegable(const char* id, const std::string& actual, const std::vector<std::string>& op, float w, float h, unsigned fondo, const char* tip, float pt) {
    ImGui::PushID(id);
    const float an = w > 0 ? P(w) : ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos(), z(an, P(h));
    if (ImGui::InvisibleButton("d", z)) ImGui::OpenPopup("op");
    const bool enc = ImGui::IsItemHovered();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float a = ImGui::GetStyle().Alpha;
    d->AddRectFilled(p, p + z, C(enc ? Aclara(fondo) : fondo, a), P(4));
    {
        Fuente f(pt);
        const ImVec2 t = ImGui::CalcTextSize(actual.c_str());
        ImGui::RenderTextEllipsis(d, ImVec2(p.x + P(8), std::floor(p.y + (z.y - t.y) / 2)), ImVec2(p.x + z.x - P(18), p.y + z.y), p.x + z.x - P(18), actual.c_str(), nullptr, &t);
    }
    const ImVec2 c(p.x + z.x - P(11), p.y + z.y / 2);
    d->AddLine(c + ImVec2(-P(3), -P(1.5f)), c + ImVec2(0, P(2)), C(kGris, a), S * 1.3f);
    d->AddLine(c + ImVec2(0, P(2)), c + ImVec2(P(3), -P(1.5f)), C(kGris, a), S * 1.3f);
    Tip(tip);
    int r = -1;
    ImGui::SetNextWindowSizeConstraints(ImVec2(an, 0), ImVec2(FLT_MAX, P(420)));
    ImGui::SetNextWindowPos(ImVec2(p.x, p.y + z.y + P(3)), ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(5), P(5)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), 0));
    if (ImGui::BeginPopup("op")) {
        ImGui::PushFont(normal, 13 * S);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, P(5));
        for (int i = 0; i < (int)op.size(); ++i) {
            ImGui::PushID(i);
            if (op[i].empty()) { Hueco(1, 6); ImGui::PopID(); continue; }
            if (op[i][0] == '#') { Hueco(1, 3); ImGui::Indent(P(8)); Txt(op[i].substr(1), kGris2, 11); ImGui::Unindent(P(8)); Hueco(1, 3); ImGui::PopID(); continue; }
            const ImVec2 q = ImGui::GetCursorScreenPos();
            const float tw = ImGui::CalcTextSize(op[i].c_str()).x + P(22);
            if (ImGui::InvisibleButton("o", ImVec2(std::max(tw, ImGui::GetContentRegionAvail().x), P(28)))) { r = i; ImGui::CloseCurrentPopup(); }
            const bool en = ImGui::IsItemHovered();
            if (en || op[i] == actual) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), C(en ? 0x3f454b : kSel), P(5));
            ImGui::GetWindowDrawList()->AddText(ImVec2(q.x + P(9), std::floor(q.y + (P(28) - ImGui::GetFontSize()) / 2)), C(kTexto), op[i].c_str());
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    ImGui::PopID();
    return r;
}

static int Crece(ImGuiInputTextCallbackData* d) {
    if (d->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* s = (std::string*)d->UserData;
        s->resize(d->BufTextLen);
        d->Buf = &(*s)[0];
    }
    return 0;
}
bool Texto(const char* id, std::string& v, float w, float h, const char* pista, unsigned fondo, ImGuiInputTextFlags f) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(P(7), std::max(0.f, std::floor((P(h) - ImGui::GetFontSize()) / 2))));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, C(fondo));
    ImGui::SetNextItemWidth(w > 0 ? P(w) : ImGui::GetContentRegionAvail().x);
    const std::string n = std::string("##") + id;
    const bool r = ImGui::InputTextWithHint(n.c_str(), pista ? pista : "", v.empty() ? (v.reserve(32), &v[0]) : &v[0], v.capacity() + 1, f | ImGuiInputTextFlags_CallbackResize, Crece, &v);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    return r;
}

bool Casilla(const char* id, const char* texto, bool& v, const char* tip) {
    ImGui::PushID(id);
    const ImVec2 p = ImGui::GetCursorScreenPos(), t = ImGui::CalcTextSize(texto);
    const float k = P(16), alto = std::max(k, t.y);
    const bool r = ImGui::InvisibleButton("c", ImVec2(k + P(10) + t.x, alto));
    if (r) v = !v;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 a(p.x, std::floor(p.y + (alto - k) / 2)), b = a + ImVec2(k, k);
    const float al = ImGui::GetStyle().Alpha;
    if (v) {
        d->AddRectFilled(a, b, C(kAcento, al), P(3));
        d->PathLineTo(a + ImVec2(k * .24f, k * .52f));
        d->PathLineTo(a + ImVec2(k * .43f, k * .70f));
        d->PathLineTo(a + ImVec2(k * .77f, k * .30f));
        d->PathStroke(C(0xffffff, al), 0, S * 1.8f);
    } else {
        d->AddRectFilled(a, b, C(0x2e3236, al), P(3));
        d->AddRect(a, b, C(0x6a7076, al), P(3));
    }
    d->AddText(ImVec2(p.x + k + P(10), std::floor(p.y + (alto - t.y) / 2)), ImGui::GetColorU32(ImGuiCol_Text), texto);
    Tip(tip);
    ImGui::PopID();
    return r;
}

bool BarraSola(const char* id, double& v, double min, double max, float w) {
    ImGui::PushID(id);
    const ImVec2 p = ImGui::GetCursorScreenPos(), z(w, P(16));
    ImGui::InvisibleButton("b", z);
    const float r = P(6);
    bool cambia = false;
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0) && (ImGui::GetIO().MouseDelta.x != 0 || ImGui::IsItemActivated())) {
        const float paso = ImGui::GetIO().KeyShift ? 0.1f : 1.0f;  // Mayúsculas: fino
        v = std::clamp(v + ImGui::GetIO().MouseDelta.x * paso / (w - 2 * r) * (max - min), min, max);
        cambia = true;
    }
    if (ImGui::IsItemClicked() && !ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        const float x = p.x + r + (float)((v - min) / (max - min)) * (w - 2 * r);
        if (std::fabs(ImGui::GetIO().MousePos.x - x) > r * 1.6f) {  // clic en la barra: salta ahí
            v = std::clamp((ImGui::GetIO().MousePos.x - p.x - r) / (w - 2 * r) * (max - min) + min, min, max);
            cambia = true;
        }
    }
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float a = ImGui::GetStyle().Alpha, y = p.y + z.y / 2, k = (float)std::clamp((v - min) / (max - min), 0.0, 1.0), x = p.x + r + k * (w - 2 * r);
    d->AddRectFilled(ImVec2(p.x, y - P(2)), ImVec2(p.x + w, y + P(2)), C(0x3f444a, a), P(2));
    d->AddRectFilled(ImVec2(p.x, y - P(2)), ImVec2(x, y + P(2)), C(kAcento, a), P(2));
    d->AddCircleFilled(ImVec2(x, y), r, C(ImGui::IsItemHovered() || ImGui::IsItemActive() ? 0x8fbdf2 : kAcento, a), 20);
    ImGui::PopID();
    return cambia;
}
bool Barra(const char* nombre, double& v, double min, double max, double cero, const std::string& valor, const char* tip) {
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(1)));
    ImGui::BeginGroup();
    Txt(nombre, 0xb4babf, 12);
    {
        Fuente f(12);
        Derecha(ImGui::CalcTextSize(valor.c_str()).x);
        ImGui::TextUnformatted(valor.c_str());
    }
    bool r = BarraSola(nombre, v, min, max, ImGui::GetContentRegionAvail().x);
    ImGui::EndGroup();
    ImGui::PopStyleVar();
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { v = cero; r = true; }
    Tip(tip);
    return r;
}

bool Restablece(const char* id, const char* tip, bool cambiado, float w, float h) {
    ImGui::PushID(id);
    const ImVec2 p = ImGui::GetCursorScreenPos(), z(P(w), P(h)), c = p + z * .5f;
    const bool r = ImGui::InvisibleButton("r", z), enc = ImGui::IsItemHovered();
    const ImU32 col = C(!cambiado ? 0x565c62 : enc ? 0xffffff : 0xd0d4d8, ImGui::GetStyle().Alpha);
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float k = P(5);
    d->PathArcTo(c, k, -2.2f, 2.9f, 20);
    d->PathStroke(col, 0, S * 1.4f);
    const ImVec2 t = c + ImVec2(k * std::cos(-2.2f), k * std::sin(-2.2f));
    d->AddTriangleFilled(t + ImVec2(-P(3), -P(1.5f)), t + ImVec2(P(2), -P(3)), t + ImVec2(P(1), P(2.5f)), col);
    Tip(tip);
    ImGui::PopID();
    return r && cambiado;
}
void Estrella(ImVec2 c, float r, ImU32 col) {
    ImVec2 v[10];
    for (int i = 0; i < 10; ++i) { const float a = -1.5708f + i * .62832f, q = i & 1 ? r * .42f : r; v[i] = c + ImVec2(q * std::cos(a), q * std::sin(a)); }
    ImGui::GetWindowDrawList()->AddConcavePolyFilled(v, 10, col);
}
bool BarraFila(const char* nombre, double& v, double min, double max, double cero, const std::string& valor, const char* tip, float anN, float anV) {
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(2)));
    ImGui::BeginGroup();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float an = ImGui::GetContentRegionAvail().x, w = an - P(anN + anV + 22 + 10);
    TxtCorto(nombre, P(anN), 0xb4babf, 12, false, 24);
    Tip(tip);
    ImGui::SetCursorScreenPos(p + ImVec2(P(anN + 4), P(4)));
    bool r = BarraSola(nombre, v, min, max, std::max(P(24), w));
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { v = cero; r = true; }
    Tip(tip);
    {
        Fuente f(12);
        const ImVec2 t = ImGui::CalcTextSize(valor.c_str());
        ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + an - P(24) - t.x, std::floor(p.y + (P(24) - t.y) / 2)), C(kTexto, ImGui::GetStyle().Alpha), valor.c_str());
    }
    ImGui::SetCursorScreenPos(p + ImVec2(an - P(22), 0));
    if (Restablece(nombre, "Restablecer", std::fabs(v - cero) > 1e-6)) { v = cero; r = true; }
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(an, P(24)));
    ImGui::EndGroup();
    ImGui::PopStyleVar();
    return r;
}

int Segmentos(const char* id, const std::vector<std::string>& op, int sel, const std::vector<const char*>& tips, float h, bool activo, float w) {
    ImGui::PushID(id);
    const float an = w > 0 ? P(w) : ImGui::GetContentRegionAvail().x, m = P(2), cada = std::floor((an - m * (op.size() + 1)) / op.size());
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float a = activo ? 1.f : .45f;
    d->AddRectFilled(p, p + ImVec2(an, P(h) + 2 * m), C(0x141516, a), P(6));
    int r = -1;
    Fuente f(12);
    for (int i = 0; i < (int)op.size(); ++i) {
        const ImVec2 q(p.x + m + i * (cada + m), p.y + m);
        ImGui::SetCursorScreenPos(q);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("s", ImVec2(cada, P(h))) && activo) r = i;
        const bool enc = ImGui::IsItemHovered() && activo;
        if (i == sel && activo) d->AddRectFilled(q, q + ImVec2(cada, P(h)), C(kAzul), P(4));
        else if (enc) d->AddRectFilled(q, q + ImVec2(cada, P(h)), C(kCaja), P(4));
        const ImVec2 t = ImGui::CalcTextSize(op[i].c_str());
        d->AddText(ImVec2(std::floor(q.x + std::max(P(2), (cada - t.x) / 2)), std::floor(q.y + (P(h) - t.y) / 2)), C(i == sel && activo ? 0xffffff : 0xb4babf, a), op[i].c_str());
        if (i < (int)tips.size()) Tip(tips[i]);
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(an, P(h) + 2 * m));
    ImGui::PopID();
    return r;
}

int Pestanas(const char* id, const std::vector<std::string>& op, int sel) {
    ImGui::PushID(id);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(4), P(4)));
    int r = -1;
    for (int i = 0; i < (int)op.size(); ++i) {
        Bot b;
        b.fondo = i == sel ? kAzul : kCaja;
        b.texto = i == sel ? 0xffffff : kGris;
        b.h = 26;
        b.r = 5;
        if (i) ImGui::SameLine();
        if (Boton(op[i].c_str(), b)) r = i;
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return r;
}

void Aviso(const std::string& t, unsigned texto, unsigned fondo) {
    Tarjeta c(t.c_str(), fondo, 8);
    Parrafo(t, texto, 12);
}

void Triangulo(ImVec2 c, bool abierto, ImU32 col) {
    const float k = P(3.5f);
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (abierto) d->AddTriangleFilled(c + ImVec2(-k, -k * .6f), c + ImVec2(k, -k * .6f), c + ImVec2(0, k * .8f), col);
    else d->AddTriangleFilled(c + ImVec2(-k * .6f, -k), c + ImVec2(k * .8f, 0), c + ImVec2(-k * .6f, k), col);
}
void Banderita(ImVec2 p, ImU32 col) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddLine(p, p + ImVec2(0, P(13)), col, S * 1.5f);
    d->AddTriangleFilled(p + ImVec2(S, 0), p + ImVec2(P(10), P(3.5f)), p + ImVec2(S, P(7.5f)), col);
}

Tarjeta::Tarjeta(const char* id, unsigned fondo, float margen, float radio, float w, unsigned borde) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, C(fondo));
    ImGui::PushStyleColor(ImGuiCol_Border, C(borde ? borde : fondo));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, P(radio));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, borde ? 1.f : 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(margen), P(margen)));
    ImGui::BeginChild(id, ImVec2(w, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}
Tarjeta::~Tarjeta() { ImGui::EndChild(); }

bool AbreDialogo(const char* id, float w) {
    if (!ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id);
    const ImVec2 z = ImGui::GetMainViewport()->Size;
    ImGui::SetNextWindowPos(ImVec2(z.x / 2, z.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(P(w), 0), ImVec2(P(w), z.y - P(30)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(20), P(18)));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, P(12));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, P(12));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, C(0x232629));
    const bool r = ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
    return r;
}
void CierraDialogo() { ImGui::EndPopup(); }
std::string MinSeg(double s) {
    char b[24];
    snprintf(b, sizeof(b), "%02d:%02d", (int)s / 60, (int)s % 60);
    return b;
}
bool Cabecera(const char* titulo, const std::string& sub, const char* boton, bool azul) {
    const ImVec2 o = ImGui::GetCursorScreenPos(), z(ImGui::GetWindowWidth(), P(52));
    ImGui::GetWindowDrawList()->AddRectFilled(o + ImVec2(1, 1), o + z - ImVec2(1, 0), C(kBarra), P(9), ImDrawFlags_RoundCornersTop);
    ImGui::GetWindowDrawList()->AddLine(o + ImVec2(0, z.y), o + z, C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(P(16), P(17)));
    Txt(titulo, kTexto, 15, true);
    ImGui::SameLine(0, P(12));
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, o.y + P(18)));
    Txt(sub, kGris);
    Bot b;
    b.h = 34;
    b.r = 6;
    b.fondo = azul ? kAzul : kCampo;
    b.texto = azul ? 0xffffff : kTexto;
    b.margen = 16;
    ImGui::SetCursorScreenPos(ImVec2(o.x + z.x - P(48) - ImGui::CalcTextSize(boton).x, o.y + P(9)));
    const bool r = Boton(boton, b) || (!ImGui::GetIO().WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape));
    ImGui::SetCursorScreenPos(o + ImVec2(0, P(53)));
    return r;
}
bool AbreVentana(const char* id, float w, float h) {
    if (!ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id);
    const ImVec2 z = ImGui::GetMainViewport()->Size;
    ImGui::SetNextWindowPos(ImVec2(std::floor(z.x / 2), std::floor(z.y / 2)), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(P(w), z.x - P(40)), std::min(P(h), z.y - P(40))), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, P(10));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, P(10));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, C(kFondo));
    ImGui::PushStyleColor(ImGuiCol_Border, C(0x4a5056));
    const bool r = ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(4);
    return r;
}
bool BotonDibujo(const char* id, Dibujo k, const char* tip, float w, float h, unsigned fondo) {
    ImGui::PushID(id);
    const ImVec2 p = ImGui::GetCursorScreenPos(), z(P(w), P(h));
    const bool r = ImGui::InvisibleButton("d", z), enc = ImGui::IsItemHovered();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float a = ImGui::GetStyle().Alpha;
    d->AddRectFilled(p, p + z, C(enc ? Aclara(fondo) : fondo, a), P(4));
    const ImVec2 c(std::floor(p.x + z.x / 2), std::floor(p.y + z.y / 2));
    const ImU32 col = C(kTexto, a);
    const float s = k & 1 ? 1.f : -1.f, q = P(5.5f);  // los impares miran a la derecha
    if (k == DReproducir) d->AddTriangleFilled(c + ImVec2(-q * .75f, -q), c + ImVec2(-q * .75f, q), c + ImVec2(q, 0), col);
    else if (k == DPausa) { d->AddRectFilled(c + ImVec2(-P(5), -q), c + ImVec2(-P(1.5f), q), col); d->AddRectFilled(c + ImVec2(P(1.5f), -q), c + ImVec2(P(5), q), col); }
    else if (k == DCuadroAtras || k == DCuadroAlante) {
        d->PathLineTo(c + ImVec2(-s * P(2.5f), -P(5))); d->PathLineTo(c + ImVec2(s * P(2.5f), 0)); d->PathLineTo(c + ImVec2(-s * P(2.5f), P(5)));
        d->PathStroke(col, 0, S * 1.8f);
    } else {
        d->AddTriangleFilled(c + ImVec2(-s * P(4.5f), -P(4.5f)), c + ImVec2(-s * P(4.5f), P(4.5f)), c + ImVec2(s * P(2.5f), 0), col);
        d->AddRectFilled(c + ImVec2(s > 0 ? P(3.5f) : -P(5.5f), -P(5)), c + ImVec2(s > 0 ? P(5.5f) : -P(3.5f), P(5)), col);
    }
    Tip(tip);
    ImGui::PopID();
    return r;
}
void Cadena(ImVec2 c, ImU32 col) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    for (float s : {-1.f, 1.f}) d->AddRect(c + ImVec2(s * P(3) - P(4), -P(2.6f)), c + ImVec2(s * P(3) + P(4), P(2.6f)), col, P(2.6f), S * 1.4f);
}
}  // namespace ui
