// La línea de tiempo entre la biblioteca y los layouts, sus atajos, el editor de curvas y la ventana de eliminar clips.
#include <algorithm>
#include <cmath>

#include "Interfaz.h"
#include "Platform.h"
#include "imgui_internal.h"

using namespace ui;

namespace {
std::string MinSeg(double s) {
    char b[24];
    snprintf(b, sizeof(b), "%02d:%02d", (int)s / 60, (int)s % 60);
    return b;
}
}  // namespace

// La que se maneja: la referencia elegida o, si no, el playback
char Interfaz::Linea() { return EsRef(cam) && m.Tr(cam) ? cam : 0; }
float Interfaz::AltoLinea() { return m.grabando || m.Tr(Linea()) ? P(84) : 0; }

void Interfaz::LineaTiempo(float w, float h) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(12), P(8)));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, C(m.grabando ? 0x2a1b1a : EsRef(Linea()) ? 0x251f2e : 0x1b2620));
    ImGui::BeginChild("linea", ImVec2(w, h), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(6)));
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float an = ImGui::GetContentRegionAvail().x;
    const ImVec2 o = ImGui::GetCursorScreenPos();
    Bot b;
    b.fondo = kCampo2;
    if (m.grabando) {
        const double g = m.Grabado();
        std::string quien;  // si no están todas
        for (const auto& c : m.cams) if (c.rec) quien += (quien.empty() ? " " : ", ") + std::string(1, c.id);
        if (std::all_of(m.cams.begin(), m.cams.end(), [](const Camara& c) { return c.rec; })) quien.clear();
        TxtFila("● Grabando" + quien, 0xff6b5c, 13, true, 28);
        ImGui::SameLine(0, P(10));
        TxtFila(MinSeg(g), kTexto, 16, true, 28);
        ImGui::SameLine(0, P(14));
        const float resto = an - (ImGui::GetCursorScreenPos().x - o.x) - P(300);
        if (resto > P(60)) TxtCorto(m.grabIn < 0 ? "El playback empezará al principio del clip" : "El playback empezará en " + MinSeg(m.grabIn) + ", el último inicio que has marcado", resto, kGris, 12, false, 28);
        ImGui::SameLine();
        ImGui::SetCursorScreenPos(ImVec2(o.x + an - P(282), o.y));
        b.w = 168;
        b.fondo = 0x7a2f2a;
        b.texto = 0xffffff;
        b.negrita = true;
        b.tip = "Para los retakes sin cortar: púlsalo en cada «acción». Se queda el último, y los de antes pasan a ser marcas. Atajo: I. Con el Stream Deck, más adelante";
        if (Boton("Inicio aquí  ·  I", b)) m.InicioAqui();
        ImGui::SameLine();
        b.w = 108;
        b.fondo = kCampo2;
        b.texto = kTexto;
        b.negrita = false;
        b.tip = "Una marca en este momento, para saltar a ella en el playback. Atajo: M";
        if (Boton("Marca  ·  M", b)) m.MarcaGrabando();
        const ImVec2 p(o.x, o.y + P(36)), z(an, P(30));
        d->AddRectFilled(p, p + z, C(0x141516), P(4));
        d->AddRectFilled(p + ImVec2(0, P(4)), p + z - ImVec2(0, P(4)), C(0x6b2a26), P(3));
        auto X = [&](double t) { return p.x + (float)(t / std::max(1.0, g)) * z.x; };
        for (double x : m.grabMarcas) d->AddLine(ImVec2(X(x), p.y + P(2)), ImVec2(X(x), p.y + z.y - P(2)), C(kAmbar), P(2));
        if (m.grabIn >= 0) { d->AddRectFilled(p, ImVec2(X(m.grabIn), p.y + z.y), C(0x000000, .45f), P(4)); d->AddLine(ImVec2(X(m.grabIn), p.y), ImVec2(X(m.grabIn), p.y + z.y), C(kVerde), P(2.5f)); }
        ImGui::PopStyleVar();
        ImGui::EndChild();
        return;
    }
    const char g = Linea();
    Transporte* t = m.Tr(g);
    if (!t) { ImGui::PopStyleVar(); ImGui::EndChild(); return; }
    // ---- botones
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(3), P(6)));
    if (BotonDibujo("ma", DMarcaAtras, "Marca anterior, in o principio. Atajo: ↑", 30, 28, kCampo2)) m.SaltaMarca(g, -1);
    ImGui::SameLine();
    if (BotonDibujo("ca", DCuadroAtras, "Un cuadro atrás. Atajo: ←. Con Mayúsculas, diez", 30, 28, kCampo2)) m.Paso(g, -1);
    ImGui::SameLine();
    if (BotonDibujo("pl", t->pausa ? DReproducir : DPausa, t->pausa ? "Reproducir. Atajo: espacio" : "Pausa. Atajo: espacio", 48, 28, kAzul)) m.Pausa(g, !t->pausa);
    ImGui::SameLine();
    if (BotonDibujo("cs", DCuadroAlante, "Un cuadro adelante. Atajo: →. Con Mayúsculas, diez", 30, 28, kCampo2)) m.Paso(g, 1);
    ImGui::SameLine();
    if (BotonDibujo("ms", DMarcaAlante, "Marca siguiente, out o final. Atajo: ↓", 30, 28, kCampo2)) m.SaltaMarca(g, 1);
    ImGui::PopStyleVar();
    ImGui::SameLine(0, P(12));
    TxtFila(m.TcDe(*t, t->t), kTexto, 16, true, 28);
    ImGui::SameLine(0, P(14));
    const bool dir = !g || m.EnPlayback();
    const float der = P(dir ? 336.f : 214.f), ancho = an - (ImGui::GetCursorScreenPos().x - o.x) - der;
    if (ancho > P(50)) {
        std::string n, s;
        for (const auto& p : t->p) n += (n.empty() ? "" : "  +  ") + p.clip;
        if (g) { n = NombreDe(g) + " · " + n; s = "Referencia: no toca el directo ni el playback"; }
        else s = t->como == Proyecto::Trigger ? "Grabados a la vez, con el mismo trigger" : t->como == Proyecto::Timecode ? "A la vez, por timecode" : t->como == Proyecto::AMano ? "Enlazados a mano: empiezan juntos en su in"
                 : std::string("Solo cámara ") + t->p[0].cam + (m.cams.size() > 1 ? " · el resto sigue en directo" : "");
        ImGui::BeginGroup();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        TxtCorto(n, ancho, kTexto, 12, true);
        TxtCorto(s, ancho, 0xb4babf, 11);
        ImGui::PopStyleVar();
        ImGui::EndGroup();
    }
    const double in = m.In(*t), out = m.Out(*t), cu = m.CuadroDe(*t);
    const Clip* k0 = m.pr.Busca(t->p[0].clip);
    const bool hay = k0 && (k0->desde > 0 || k0->hasta > 0);
    ImGui::SetCursorScreenPos(ImVec2(o.x + an - der + P(8), o.y));
    b.w = 44;
    b.margen = 4;
    b.tip = "Empieza aquí: al dar a playback, el clip arranca en este punto. Se guarda con el clip. Atajo: I";
    if (Boton("In", b)) m.PonIn(g);
    ImGui::SameLine();
    b.tip = "Acaba aquí. Atajo: O";
    if (Boton("Out", b)) m.PonOut(g);
    ImGui::SameLine(0, P(2));
    if (Restablece("io", "Quitar el in y el out", hay, 22, 28)) m.QuitaInOut(g);
    ImGui::SameLine(0, P(4));
    b.w = 76;
    b.tip = "Pone una marca en este cuadro. Si ya hay una, la quita. Atajo: M";
    if (Boton("+ Marca", b)) m.PonMarca(g);
    if (dir) {
        ImGui::SetCursorScreenPos(ImVec2(o.x + an - P(118), o.y));
        b.w = 118;
        b.fondo = kAcento;
        b.texto = 0x0b1420;
        b.negrita = true;
        b.tip = "Vuelve al directo. Atajo: D";
        if (Boton("Directo", b)) { m.VuelveADirecto(); if (!EsRef(cam)) nodo = -1; ImGui::PopStyleVar(); ImGui::EndChild(); return; }
    }
    // ---- la línea
    const ImVec2 p(o.x, o.y + P(36)), z(an, P(30));
    ImGui::SetCursorScreenPos(p);
    ImGui::InvisibleButton("linea", z);
    const bool enc = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    const float mx = ImGui::GetIO().MousePos.x;
    auto X = [&](double s) { return p.x + (float)(s / std::max(.01, t->largo)) * z.x; };
    const double sobre = std::clamp((double)(mx - p.x) / std::max(1.f, z.x), 0.0, 1.0) * t->largo;
    const auto marcas = m.Marcas(*t);
    double cerca = -1;
    for (double x : marcas) if (std::fabs(X(x) - mx) < P(5) && (cerca < 0 || std::fabs(x - sobre) < std::fabs(cerca - sobre))) cerca = x;
    const bool enIn = hay && std::fabs(X(in) - mx) < P(6), enOut = hay && std::fabs(X(out) - mx) < P(6);
    if (ImGui::IsItemClicked()) {
        coge = cerca >= 0 ? 1 : enIn && std::fabs(X(in) - mx) <= std::fabs(X(out) - mx) ? 2 : enOut ? 3 : 1;
        seguia = !t->pausa;
        if (coge == 1) { m.Pausa(g, true); m.IrA(g, cerca >= 0 ? cerca : sobre); }
    } else if (act && coge && ImGui::IsMouseDragging(0, 1)) {
        if (coge == 1) m.IrA(g, sobre);
        if (coge == 2) { m.MueveIn(g, std::min(sobre, out - cu)); }
        if (coge == 3) { m.MueveOut(g, std::max(sobre, in + cu)); }
    }
    if (ImGui::IsItemDeactivated() && coge) { if (coge == 1 && seguia) m.Pausa(g, false); coge = 0; }
    if (enc && cerca >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) m.QuitaMarca(g, cerca);
    if (enc && (enIn || enOut) && cerca < 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    d->AddRectFilled(p, p + z, C(0x141516), P(4));
    d->PushClipRect(p, p + z, true);
    const int np = (int)t->p.size();
    const float al = (z.y - P(6) - (np - 1) * P(2)) / np;
    for (int i = 0; i < np; ++i) {
        const Pista& q = t->p[i];
        const ImVec2 a(X(q.ini), p.y + P(3) + i * (al + P(2))), c(X(q.ini + q.dur), a.y + al);
        d->AddRectFilled(a, c, C(g ? 0x55407a : 0x2f6b46), P(3));
        if (np > 1 && al > P(9)) { Fuente f(10); d->AddText(ImVec2(a.x + P(6), std::floor(a.y + (al - ImGui::GetFontSize()) / 2)), C(0xffffff, .75f), q.clip.c_str()); }
    }
    if (in > 0) d->AddRectFilled(p, ImVec2(X(in), p.y + z.y), C(0x101112, .62f));
    if (out < t->largo) d->AddRectFilled(ImVec2(X(out), p.y), p + z, C(0x101112, .62f));
    for (double x : marcas) {
        const float mxx = X(x);
        d->AddLine(ImVec2(mxx, p.y), ImVec2(mxx, p.y + z.y), C(kAmbar), P(x == cerca && enc ? 3 : 1.5f));
        d->AddTriangleFilled(ImVec2(mxx - P(4), p.y), ImVec2(mxx + P(4), p.y), ImVec2(mxx, p.y + P(6)), C(kAmbar));
    }
    if (hay) {
        for (int k = 0; k < 2; ++k) {  // corchetes del in y del out
            const float x = k ? X(out) - P(1.5f) : X(in) + P(1.5f), s = k ? -1.f : 1.f;
            d->AddLine(ImVec2(x, p.y), ImVec2(x, p.y + z.y), C(0xffffff), P(3));
            d->AddLine(ImVec2(x, p.y + P(1.5f)), ImVec2(x + s * P(6), p.y + P(1.5f)), C(0xffffff), P(3));
            d->AddLine(ImVec2(x, p.y + z.y - P(1.5f)), ImVec2(x + s * P(6), p.y + z.y - P(1.5f)), C(0xffffff), P(3));
        }
    }
    const float xc = X(t->t + cu / 2);
    d->AddLine(ImVec2(xc, p.y), ImVec2(xc, p.y + z.y), C(0x000000, .7f), P(4));
    d->AddLine(ImVec2(xc, p.y), ImVec2(xc, p.y + z.y), C(0xff6b5c), P(2));
    d->PopClipRect();
    d->AddTriangleFilled(ImVec2(xc - P(6), p.y - P(5)), ImVec2(xc + P(6), p.y - P(5)), ImVec2(xc, p.y + P(3)), C(0xff6b5c));
    if (enc && !act) {
        const std::string s = cerca >= 0 ? m.TcDe(*t, cerca) + "  marca · clic derecho: quitarla" : enIn ? "In · arrástralo" : enOut ? "Out · arrástralo" : m.TcDe(*t, sobre);
        Fuente f(11);
        const ImVec2 ts = ImGui::CalcTextSize(s.c_str());
        const float x = std::clamp(mx - ts.x / 2, p.x + P(4), p.x + z.x - ts.x - P(4));
        ImDrawList* e = ImGui::GetForegroundDrawList();
        e->AddRectFilled(ImVec2(x - P(5), p.y - P(22)), ImVec2(x + ts.x + P(5), p.y - P(5)), C(0x000000, .85f), P(3));
        e->AddText(ImVec2(x, p.y - P(20)), C(kTexto), s.c_str());
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

void Interfaz::Teclas() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || pantalla != Principal || io.KeyCtrl || io.KeySuper || io.KeyAlt) return;
    auto pulsa = [](ImGuiKey k, bool repite = false) { return ImGui::IsKeyPressed(k, repite); };
    if (m.grabando) {
        if (pulsa(ImGuiKey_I)) m.InicioAqui();
        if (pulsa(ImGuiKey_M)) m.MarcaGrabando();
        return;
    }
    if (pulsa(ImGuiKey_D) && m.EnPlayback()) { m.VuelveADirecto(); if (!EsRef(cam)) nodo = -1; return; }
    const char g = Linea();
    const Transporte* t = m.Tr(g);
    if (!t) return;
    if (pulsa(ImGuiKey_Space)) m.Pausa(g, !t->pausa);
    if (pulsa(ImGuiKey_LeftArrow, true)) m.Paso(g, io.KeyShift ? -10 : -1);
    if (pulsa(ImGuiKey_RightArrow, true)) m.Paso(g, io.KeyShift ? 10 : 1);
    if (pulsa(ImGuiKey_UpArrow)) m.SaltaMarca(g, -1);
    if (pulsa(ImGuiKey_DownArrow)) m.SaltaMarca(g, 1);
    if (pulsa(ImGuiKey_I)) m.PonIn(g);
    if (pulsa(ImGuiKey_O)) m.PonOut(g);
    if (pulsa(ImGuiKey_M)) m.PonMarca(g);
}

// ------------------------------------------------------------------ curvas
// Clic en la curva: punto nuevo. Doble clic o clic derecho en un punto: quitarlo
bool Interfaz::EditorCurva(const std::string& id, std::vector<double>& v) {
    const bool rgb = CurvaRgb(id), vuelta = CurvaDaVuelta(id);
    const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(rgb ? 190.f : 132.f));
    ImGui::InvisibleButton("cv", z);
    const ImVec2 mo = ImGui::GetIO().MousePos;
    const float x0 = p.x + P(8), an = z.x - P(16), y0 = p.y + P(8), al = z.y - P(rgb ? 16.f : 28.f);
    auto X = [&](double x) { return x0 + (float)x * an; };
    auto Y = [&](double y) { return rgb ? y0 + al * (float)(1 - y) : y0 + al * (float)(.5 - y / 2); };
    std::vector<double> q = v.empty() ? CurvaDePartida(id) : v;
    auto n = [&] { return (int)q.size() / 2; };
    int en = -1;
    for (int i = 0; i < n(); ++i)
        for (int w = 0; w < (vuelta && q[i * 2] < 1e-6 ? 2 : 1); ++w)  // el rojo sale en los dos extremos
            if (std::hypot(X(q[i * 2] + w) - mo.x, Y(q[i * 2 + 1]) - mo.y) < P(9)) en = i;
    const bool enc = ImGui::IsItemHovered();
    bool cambia = false;
    auto quita = [&](int i) {
        if (!vuelta && (i == 0 || i == n() - 1)) q[i * 2 + 1] = CurvaCero(id, q[i * 2]);  // los extremos no se quitan: vuelven a su sitio
        else if (n() > 1) q.erase(q.begin() + i * 2, q.begin() + i * 2 + 2);
        cambia = true;
        punto = -1;
    };
    if (ImGui::IsItemClicked()) {
        if (en >= 0 && ImGui::IsMouseDoubleClicked(0)) quita(en);
        else if (en >= 0) punto = en;
        else if (n() < kMaxPuntos) {
            const double x = std::clamp((double)(mo.x - x0) / an, 0.0, vuelta ? .999 : 1.0);
            int i = 0;
            while (i < n() && q[i * 2] < x) ++i;
            if ((i == n() || q[i * 2] - x > .004) && (i == 0 || x - q[i * 2 - 2] > .004)) {
                q.insert(q.begin() + i * 2, {x, std::clamp(CurvaValor(id, q, x), rgb ? 0.0 : -1.0, 1.0)});
                punto = i;
                cambia = true;
            }
        }
    }
    if (enc && en >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) quita(en);
    if (!ImGui::IsItemActive()) punto = -1;
    else if (punto >= 0 && punto < n() && ImGui::IsMouseDragging(0, 1)) {
        double& px = q[punto * 2];
        const bool fijo = (!vuelta && (punto == 0 || punto == n() - 1)) || (vuelta && px < 1e-6);
        if (!fijo) px = std::clamp((double)(mo.x - x0) / an, punto ? q[punto * 2 - 2] + .006 : .001, punto + 1 < n() ? q[punto * 2 + 2] - .006 : .999);
        const double y = rgb ? 1 - (mo.y - y0) / al : (.5 - (mo.y - y0) / al) * 2;
        q[punto * 2 + 1] = std::clamp(!rgb && std::fabs(y) < .03 ? 0.0 : y, rgb ? 0.0 : -1.0, 1.0);
        cambia = true;
    }
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(p, p + z, C(0x141516), P(6));
    if (rgb) {
        for (int i = 1; i < 4; ++i) { d->AddLine(ImVec2(X(i * .25), y0), ImVec2(X(i * .25), y0 + al), C(0x24272a)); d->AddLine(ImVec2(x0, Y(i * .25)), ImVec2(x0 + an, Y(i * .25)), C(0x24272a)); }
        d->AddLine(ImVec2(X(0), Y(0)), ImVec2(X(1), Y(1)), C(0x34383c));
    } else {
        d->AddLine(ImVec2(x0, Y(0)), ImVec2(x0 + an, Y(0)), C(0x34383c));
        for (int i = 0; i < 36; ++i) {  // qué color, qué luz o qué saturación hay en cada punto
            auto tono = [&](float t) {
                float r, g, b;
                if (vuelta) ImGui::ColorConvertHSVtoRGB(t, .7f, .85f, r, g, b);
                else if (id == "ls") r = g = b = t * .9f + .05f;
                else ImGui::ColorConvertHSVtoRGB(.58f, t, .8f, r, g, b);
                return ImGui::GetColorU32(ImVec4(r, g, b, 1));
            };
            const ImU32 a = tono(i / 36.f), b = tono((i + 1) / 36.f);
            d->AddRectFilledMultiColor(ImVec2(X(i / 36.), p.y + z.y - P(14)), ImVec2(X((i + 1) / 36.), p.y + z.y - P(7)), a, b, b, a);
        }
    }
    const unsigned col = id == "r" ? 0xff7a70 : id == "g" ? 0x7ee08f : id == "b" ? 0x7fb0ff : kAzulClaro;
    for (int i = 0; i <= 120; ++i) d->PathLineTo(ImVec2(X(i / 120.), Y(CurvaValor(id, q, i / 120.))));
    d->PathStroke(C(col), S * 2.f);
    for (int i = 0; i < n(); ++i)
        for (int w = 0; w < (vuelta && q[i * 2] < 1e-6 ? 2 : 1); ++w) {
            const ImVec2 c(X(q[i * 2] + w), Y(q[i * 2 + 1]));
            d->AddCircleFilled(c, P(i == punto || (enc && i == en) ? 5.5f : 4.f), C(kTexto), 20);
            d->AddCircle(c, P(i == punto || (enc && i == en) ? 5.5f : 4.f), C(0x141516), 20, 1);
        }
    if (cambia) v = CurvaNeutra(id, q) && n() * 2 == (int)CurvaDePartida(id).size() ? std::vector<double>() : q;
    return cambia;
}

// ------------------------------------------------------------------ eliminar clips
void Interfaz::DialogoEliminar() {
    borrando.erase(std::remove_if(borrando.begin(), borrando.end(), [&](const std::string& x) { return !m.pr.Busca(x); }), borrando.end());
    if (borrando.empty()) return;
    if (!AbreDialogo("Eliminar", 520)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(8)));
    int propios = 0;
    std::string n;
    for (size_t i = 0; i < borrando.size(); ++i) {
        const Clip* c = m.pr.Busca(borrando[i]);
        propios += c->propio && !c->archivo.empty();
        if (i < 6) n += (i ? ", " : "") + borrando[i];
    }
    if (borrando.size() > 6) n += " y " + std::to_string(borrando.size() - 6) + " más";
    Txt(borrando.size() == 1 ? "Eliminar " + borrando[0] : "Eliminar " + std::to_string(borrando.size()) + " clips", kTexto, 16, true);
    if (borrando.size() > 1) Parrafo(n, kGris, 12);
    Parrafo("De la biblioteca se van el clip, su look y sus datos. En la carpeta Copias queda el proyecto como estaba.", kTexto, 13);
    Parrafo(propios ? "Del disco, " + std::string(propios == 1 ? "su vídeo grabado va" : "sus " + std::to_string(propios) + " vídeos grabados van") + " a la papelera."
                    : "En el disco no hay nada que borrar: estos clips salen de un vídeo tuyo que hace de cámara, de la carta o de una toma SDI. Los vídeos tuyos no se tocan nunca.", kGris, 12);
    Hueco(1, 4);
    bool fin = false;
    Bot b;
    b.h = 34;
    b.w = 88;
    b.fondo = kCampo2;
    if (Boton("Cancelar", b) || ImGui::IsKeyPressed(ImGuiKey_Escape)) fin = true;
    b.w = 0;
    b.margen = 14;
    b.fondo = 0x8c3530;
    b.texto = 0xffffff;
    const char *t1 = "Solo de la biblioteca", *t2 = "De la biblioteca y del disco";
    Derecha(ImGui::CalcTextSize(t1).x + ImGui::CalcTextSize(t2).x + P(4 * 14 + 8));
    int que = 0;
    if (Boton(t1, b)) que = 1;
    ImGui::SameLine();
    ImGui::BeginDisabled(!propios);
    if (!propios) { b.fondo = kCampo; b.texto = 0x7d848a; }
    if (Boton(t2, b)) que = 2;
    ImGui::EndDisabled();
    if (que) {
        const size_t c = borrando.size();
        const std::string e = m.Elimina(borrando, que == 2);
        if (!e.empty()) m.error = e;
        Avisa(std::to_string(c) + (c == 1 ? " clip eliminado" : " clips eliminados") + (que == 2 ? " de la biblioteca y del disco" : " de la biblioteca"));
        sel.clear();
        if (!m.Busca(cam)) cam = m.cams[0].id;
        nodo = -1;
        fin = true;
    }
    if (fin) { borrando.clear(); ImGui::CloseCurrentPopup(); }
    ImGui::PopStyleVar();
    CierraDialogo();
}
