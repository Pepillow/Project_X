// La cortinilla (comparar una cámara con una referencia u otra cámara) y la ventana de las guías de encuadre.
#include <algorithm>
#include <cmath>

#include "Interfaz.h"
#include "Platform.h"
#include "nucleo/Compositor.h"

using namespace ui;

namespace {
const std::vector<std::string> kCortes = {"Vertical", "Horizontal", "Mezcla"};
ImU32 Col3(const float* c, float a = 1) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], a)); }
std::string Pct(double v) { return ConComa(v, std::fabs(v - std::round(v)) < .05 ? 0 : 1) + " %"; }
}  // namespace

// ------------------------------------------------------------------ cortinilla
std::vector<char> Interfaz::ParaComparar(const Camara& c) const {  // las referencias primero
    std::vector<char> r;
    for (const auto* v : {&m.refs, &m.cams}) for (const auto& x : *v) if (x.id != c.id) r.push_back(x.id);
    return r;
}
bool Interfaz::Comparando(const Camara& c) const { return c.cortina && c.con && c.con != c.id && m.Busca(c.con); }
bool Interfaz::PonCortina(Camara& c, char con) {  // 0: la última que se usó, o la primera referencia
    const auto v = ParaComparar(c);
    if (!con) con = std::find(v.begin(), v.end(), c.con) != v.end() ? c.con : v.empty() ? 0 : v[0];
    if (!con || std::find(v.begin(), v.end(), con) == v.end()) { Avisa("No hay con qué comparar: carga una referencia con el clic derecho en un clip"); return false; }
    c.con = con;
    c.cortina = true;
    return true;
}
void Interfaz::MenuCortina(Camara& c) {
    const bool on = Comparando(c);
    for (char x : ParaComparar(c)) {
        const Camara* q = m.Busca(x);
        const std::string n = NombreDe(x) + (EsRef(x) && q ? " · " + q->play : "");
        if (ImGui::MenuItem(n.c_str(), nullptr, on && c.con == x)) PonCortina(c, x);
    }
    if (m.refs.empty()) ImGui::MenuItem("Una referencia: clic derecho en un clip", nullptr, false, false);
    ImGui::Separator();
    for (int k = 0; k < 3; ++k) if (ImGui::MenuItem(kCortes[k].c_str(), nullptr, on && c.corte == k, on)) c.corte = k;
    ImGui::Separator();
    if (ImGui::MenuItem("Quitar la cortinilla", ConAtajo("", "cortina"), false, on)) c.cortina = false;
}
void Interfaz::OpcionesCortina(Camara& c) {
    const bool on = Comparando(c);
    std::vector<std::string> n = {"Nada"};
    const auto ids = ParaComparar(c);
    for (char x : ids) { const Camara* q = m.Busca(x); n.push_back(NombreDe(x) + (EsRef(x) && q ? " · " + q->play : "")); }
    std::string act = "Nada";
    for (size_t i = 0; i < ids.size(); ++i) if (on && ids[i] == c.con) act = n[i + 1];
    Rotulo("Comparar con", ConAtajo("Una cortinilla con una referencia u otra cámara, en el mismo sitio y con el mismo recorte. Sale en todos los layouts donde esté esta cámara, menos en las salidas «Siempre en directo»", "cortina"));
    const int r = Desplegable("con", act, n, 0, 28, kCampo, nullptr, 12);
    if (r == 0) c.cortina = false;
    if (r > 0) PonCortina(c, ids[r - 1]);
    if (!Comparando(c)) return;
    const int k = Segmentos("corte", kCortes, c.corte, {"La división se arrastra en la imagen", "La división se arrastra en la imagen", "Una encima de la otra, más o menos transparente"}, 26);
    if (k >= 0) c.corte = k;
    BarraFila(c.corte == 2 ? "Mezcla" : "División", c.cortePos, 0, 1, .5, Pct(std::round(c.cortePos * 100)), c.corte == 2 ? "0 %: solo esta. 100 %: solo la otra" : "Dónde se parte la imagen", 74, 40);
}

// ------------------------------------------------------------------ guías de encuadre
void Interfaz::AbreGuias(int entrada) {
    pantalla = Encuadre;
    guiaCam = entrada;
    guiaDice.clear();
}
void Interfaz::VentanaGuias() {
    if (!AbreVentana("v_guias", 940, 600)) return;
    if (Cabecera("Guías de encuadre", "", "Listo", true)) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(16)));
    ImGui::BeginChild("cont", ImGui::GetContentRegionAvail(), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(8)));
    Guias& gs = m.pr.guias;
    if (!m.Busca(IdDe(guiaCam))) guiaCam = m.cams[0].N();
    guiaEd = std::clamp(guiaEd, 0, std::max(0, (int)gs.v.size() - 1));
    const float izq = P(270);

    // ---- la lista
    ImGui::BeginChild("lista", ImVec2(izq, ImGui::GetContentRegionAvail().y));
    {
        Rotulo("Guías de este proyecto", "Se ven varias a la vez. La primera que esté puesta es la que oscurece lo de fuera");
        int quita = -1, de = -1, a = -1;
        for (int i = 0; i < (int)gs.v.size(); ++i) {
            Guia& g = gs.v[i];
            ImGui::PushID(i);
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(34));
            ImDrawList* d = ImGui::GetWindowDrawList();
            d->AddRectFilled(p, p + z, C(i == guiaEd ? kSel : kCaja), P(5));
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::InvisibleButton("fila", z)) guiaEd = i;
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("guia", &i, sizeof(i)); ImGui::EndDragDropSource(); }
            if (ImGui::BeginDragDropTarget()) { if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("guia")) { de = *(const int*)pl->Data; a = i; } ImGui::EndDragDropTarget(); }
            const ImVec2 sigue = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(p + ImVec2(P(9), P(8)));
            Casilla("on", "", g.on, "Se ve en las capas que enseñan las guías");
            d->AddRectFilled(p + ImVec2(P(36), P(12)), p + ImVec2(P(46), P(22)), Col3(kColorGuia[g.color].rgb), P(2));
            d->AddRect(p + ImVec2(P(36), P(12)), p + ImVec2(P(46), P(22)), C(0x5d646a), P(2));
            ImGui::SetCursorScreenPos(p + ImVec2(P(54), 0));
            TxtCorto(g.nombre.empty() ? TextoProporcion(g.prop) : g.nombre, z.x - P(54) - P(30), g.on ? kTexto : kGris2, 13, false, 34);
            ImGui::SetCursorScreenPos(p + ImVec2(z.x - P(28), P(4)));
            if (Equis("q", "Quitar esta guía", 24, 26)) quita = i;
            ImGui::SetCursorScreenPos(sigue);
            ImGui::PopID();
        }
        if (de >= 0 && de != a) { const Guia g = gs.v[de]; gs.v.erase(gs.v.begin() + de); gs.v.insert(gs.v.begin() + a, g); guiaEd = a; }
        if (quita >= 0) { gs.v.erase(gs.v.begin() + quita); guiaEd = std::min(guiaEd, std::max(0, (int)gs.v.size() - 1)); }
        if (gs.v.empty()) Parrafo("No hay ninguna. Añade una, o importa la que habéis hecho para la cámara.");
        Bot b;
        b.w = (izq / S - 8) / 2;
        if (Boton("Añadir guía", b)) { Guia g; g.prop = gs.v.empty() ? 2.39 : 16 / 9.; g.color = (int)gs.v.size() % 5; gs.v.push_back(g); guiaEd = (int)gs.v.size() - 1; }
        ImGui::SameLine();
        b.tip = "El XML que se carga en las cámaras ARRI, o un FDL de la ASC";
        if (Boton("Importar…", b)) plat::PideArchivo("Importar guías de encuadre", "XML de ARRI y FDL de la ASC", "xml;fdl;json", [this](const std::string& f) { ImportaGuias(f); });
        if (!guiaDice.empty()) Parrafo(guiaDice, guiaDice.compare(0, 3, "No ") ? kVerde : 0xff9b90, 12);
        Hueco(1, 6);
        Rotulo("Para todas");
        BarraFila("Grosor", gs.grosor, 1, 8, 2, ConComa(gs.grosor, 0) + " px", "En una salida HD. En una 4K, el doble", 76, 40);
        gs.grosor = std::round(gs.grosor);
        BarraFila("Oscurecer", gs.sombra, 0, 1, 0, Pct(std::round(gs.sombra * 100)), "Cuánto se oscurece lo que queda fuera de la primera guía puesta", 76, 40);
        Casilla("cen", "Cruz en el centro", gs.centro);
    }
    ImGui::EndChild();
    ImGui::SameLine(0, P(22));

    // ---- la imagen, y lo de la guía elegida
    ImGui::BeginChild("una", ImGui::GetContentRegionAvail());
    {
        const Camara& c = m.Cam(IdDe(guiaCam));
        const bool hay = c.tex && c.w > 0 && c.h > 0;
        const int iw = hay ? c.w : 1920, ih = hay ? c.h : 1080;
        const float an = ImGui::GetContentRegionAvail().x, al = std::floor(an * 9 / 16);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + ImVec2(an, al), C(0x0c0d0e), P(4));
        const float e = std::min(an / iw, al / ih), w = std::floor(iw * e), h = std::floor(ih * e);
        const ImVec2 q(std::floor(p.x + (an - w) / 2), std::floor(p.y + (al - h) / 2));
        if (hay) d->AddImage((ImTextureID)(intptr_t)c.tex, q, q + ImVec2(w, h));
        else d->AddRectFilled(q, q + ImVec2(w, h), C(0x3a3e42));
        LayerPlacement pl = {};
        pl.crop[2] = pl.crop[3] = 1;
        pl.dest[0] = q.x; pl.dest[1] = q.y; pl.dest[2] = w; pl.dest[3] = h;
        for (const auto& x : DibujaGuias(gs, pl, iw, ih, 1080, false)) d->AddRectFilled(ImVec2(x.dest[0], x.dest[1]), ImVec2(x.dest[0] + x.dest[2], x.dest[1] + x.dest[3]), Col3(x.relleno, x.relleno[3]));
        ImGui::Dummy(ImVec2(an, al));
        std::vector<std::string> cn;
        std::vector<int> ci;
        for (const auto* v : {&m.cams, &m.refs}) for (const auto& k : *v) { cn.push_back(NombreDe(k.id)); ci.push_back(k.N()); }
        const int r = Desplegable("cam", NombreDe(c.id), cn, 130, 26, kCampo, "La imagen que se ve aquí", 12);
        if (r >= 0) guiaCam = ci[r];
        ImGui::SameLine();
        {  // en el layout que se está viendo
            LayoutConfig* L = LayoutAhora();
            int capas = 0, con = 0;
            for (const auto& k : L->layers) if (!k.kind && k.input == guiaCam) { ++capas; con += k.guias; }
            bool on = capas && con == capas;
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + P(5));
            ImGui::BeginDisabled(!capas);
            if (Casilla("ver", ("Verlas en " + NombreDe(c.id) + ", en el layout «" + L->name + "»").c_str(), on, ConAtajo("También en el clic derecho de cada capa", "guias"))) for (auto& k : L->layers) if (!k.kind && k.input == guiaCam) k.guias = on;
            ImGui::EndDisabled();
        }
        Hueco(1, 2);
        if (!gs.v.empty()) {
            Guia& g = gs.v[guiaEd];
            ImGui::PushID(guiaEd);
            const float ancho = an / S;
            auto campo = [&](const char* n, const char* tip, auto haz) { ImGui::BeginGroup(); Rotulo(n, tip); haz(); ImGui::EndGroup(); };
            campo("Nombre", nullptr, [&] { Texto("nom", g.nombre, ancho * .34f - 8, 28, TextoProporcion(g.prop).c_str()); });
            ImGui::SameLine();
            const bool arch = !g.lineas.empty();
            const double props[] = {2.39, 2.35, 2, 1.9, 1.85, 16 / 9., 1.66, 1.5, 4 / 3., 1, .8, 9 / 16.};
            campo("Proporción", arch ? "La de su archivo" : "Elige una, o escríbela: 2,2 o 21:9", [&] {
                ImGui::BeginDisabled(arch);
                if (guiaTxtDe != guiaEd || guiaTxtP != g.prop) { guiaTxt = TextoProporcion(g.prop); guiaTxtDe = guiaEd; guiaTxtP = g.prop; }
                if (Texto("prt", guiaTxt, 78, 28)) if (const double x = LeeProporcion(guiaTxt)) { g.prop = x; guiaTxtP = x; }
                ImGui::SameLine(0, P(4));
                std::vector<std::string> n;
                for (double x : props) n.push_back(TextoProporcion(x));
                const int k = Desplegable("pr", "", n, 30, 28);
                if (k >= 0) { g.prop = props[k]; }
                ImGui::EndDisabled();
            });
            ImGui::SameLine();
            campo("Color", nullptr, [&] {
                std::vector<std::string> n;
                for (const auto& x : kColorGuia) n.push_back(x.nombre);
                const int k = Desplegable("co", n[g.color], n, 104, 28);
                if (k >= 0) g.color = k;
            });
            ImGui::SameLine();
            campo("Dentro de", "Lo que graba la cámara, si no llena la señal: en Open Gate, la imagen llega con bandas a los lados. Al importar se pone solo", [&] {
                const std::pair<const char*, double> l[] = {{"Toda la imagen", 0}, {"ALEXA 35 Open Gate · 1,46", 4608 / 3164.}, {"Mini LF Open Gate · 1,44", 4448 / 3096.}, {"3:2", 1.5}, {"4:3", 4 / 3.}, {"6:5", 1.2}, {"1:1", 1}, {"1,90:1", 1.9}};
                std::vector<std::string> n;
                std::string act = g.lienzo > 0 ? TextoProporcion(g.lienzo) : "";
                for (const auto& x : l) { n.push_back(x.first); if (std::fabs(x.second - g.lienzo) < .004) act = x.first; }
                const int k = Desplegable("li", act, n, 0, 28);
                if (k >= 0) g.lienzo = l[k].second;
            });
            const float media = (an - P(16)) / 2;
            const ImVec2 o = ImGui::GetCursorScreenPos();
            ImGui::BeginChild("m1", ImVec2(media, P(70)), ImGuiChildFlags_AutoResizeY);
            BarraFila("Tamaño", g.escala, 20, 120, 100, Pct(g.escala), "De lo máximo que cabe", 92, 48);
            BarraFila("Zona segura", g.segura, 0, 99, 0, g.segura < 1 ? "No" : Pct(std::round(g.segura)), "Otro recuadro, más fino, dentro de la guía. Suele ser del 90 %", 92, 48);
            ImGui::EndChild();
            ImGui::SetCursorScreenPos(ImVec2(o.x + media + P(16), o.y));
            ImGui::BeginChild("m2", ImVec2(media, P(70)), ImGuiChildFlags_AutoResizeY);
            BarraFila("Horizontal", g.x, -50, 50, 0, Pct(g.x), "Hacia los lados, en % de la imagen", 92, 48);
            BarraFila("Vertical", g.y, -50, 50, 0, Pct(g.y), "Arriba o abajo, en % de la imagen", 92, 48);
            ImGui::EndChild();
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::EndChild();
    CierraDialogo();
}
void Interfaz::ImportaGuias(const std::string& f) {
    std::vector<Guia> v;
    std::string e;
    if (!LeeGuias(f, v, e)) { guiaDice = "No se ha podido importar: " + e; return; }
    guiaEd = (int)m.pr.guias.v.size();
    for (auto& g : v) { g.color = (int)m.pr.guias.v.size() % 5; m.pr.guias.v.push_back(g); }
    guiaDice = v.size() == 1 ? "Importada «" + v[0].nombre + "»" : "Importadas " + std::to_string(v.size()) + " guías";
}
