#include "Interfaz.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Carpeta.h"
#include "Importar.h"
#include "Platform.h"
#include "imgui_internal.h"

using namespace ui;

namespace {
bool Item(const char* t, bool activo = true, const char* tip = nullptr, unsigned color = kTexto) {
    Bot b;
    b.transparente = b.izquierda = true;
    b.w = 236;
    b.h = 30;
    b.r = 5;
    b.margen = 9;
    b.texto = color;
    b.tip = tip;
    ImGui::BeginDisabled(!activo);
    const bool r = Boton(t, b);
    ImGui::EndDisabled();
    if (r) ImGui::CloseCurrentPopup();
    return r;
}
// Un desplegable dentro de un menú, con el mismo aspecto que Item
struct Sub {
    bool on;
    float sp = P(30) - ImGui::GetFontSize();
    explicit Sub(const char* t, bool activo = true) {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(18), sp));
        ImGui::SetCursorPos(ImGui::GetCursorPos() + ImVec2(P(9), sp / 2));
        on = ImGui::BeginMenu(t, activo);
        ImGui::PopStyleVar();
        if (!on) Baja();
    }
    ~Sub() { if (on) { ImGui::EndMenu(); Baja(); } }
    explicit operator bool() const { return on; }
    void Baja() { ImGui::SetCursorPosY(ImGui::GetCursorPosY() - std::floor(sp / 2)); ImGui::Dummy(ImVec2(P(236), 0)); }
    Sub(const Sub&) = delete;
};
std::string Clips(size_t n) { return std::to_string(n) + (n == 1 ? " clip" : " clips"); }
}  // namespace

void Interfaz::Imagen(void* t, int w, int h, ImVec2 a, ImVec2 b, float radio, const Zona& q) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (!t || w < 1 || h < 1) return;
    const float cw = w * q.w, ch = h * q.h, e = std::min((b.x - a.x) / cw, (b.y - a.y) / ch);
    const ImVec2 z(cw * e, ch * e), p(a.x + (b.x - a.x - z.x) / 2, a.y + (b.y - a.y - z.y) / 2);
    d->AddImageRounded((ImTextureID)(intptr_t)t, p, p + z, ImVec2(q.x, q.y), ImVec2(q.x + q.w, q.y + q.h), IM_COL32_WHITE, radio);
}

void Interfaz::Dibuja() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::PushFont(normal, 13 * S);
    ImGui::Begin("px", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    PantallaPrincipal();
    if (pantalla == Proyectos) VentanaProyectos();
    if (pantalla == Ajustes) VentanaAjustes();
    if (pantalla == Datos) VentanaDatos();
    if (pantalla == Escalas) VentanaEscalas();
    if (pantalla == Encuadre) VentanaGuias();
    if (pantalla == Router) VentanaRouter();
    m.elegida = EsRef(cam) ? m.elegida : cam;
    if (exportando) DialogoExportar();
    if (editaGrupo) DialogoGrupo();
    if (entradaDe) DialogoEntrada();
    if (marcasOn) DialogoMarcas();
    if (!borrando.empty()) DialogoEliminar();
    if (!m.dudas.empty()) DialogoDudas();
    Teclas();
    Mesas();
    ImGui::End();
    ImGui::PopFont();
}

// ------------------------------------------------------------------ principal
void Interfaz::PantallaPrincipal() {
    const float menuAlto = P(42);
    const bool clic = (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1)) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
    auto en = [&](ImVec2 a, ImVec2 t, Donde q) { const ImVec2 r = ImGui::GetIO().MousePos; if (clic && r.x >= a.x && r.y >= a.y && r.x < a.x + t.x && r.y < a.y + t.y) ultimo = q; };
    if (clic) ultimo = EnNada;
    BarraMenus(menuAlto);
    const ImVec2 z = ImGui::GetContentRegionAvail(), o = ImGui::GetCursorScreenPos();
    const float alto = z.y, li = std::floor(std::clamp(z.x * .142f, P(216), P(270))), ld = std::floor(std::clamp(z.x * .194f, P(316), P(372)));
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(o, o + ImVec2(li, alto), C(kPanel));
    d->AddRectFilled(o + ImVec2(z.x - ld, 0), o + ImVec2(z.x, alto), C(kPanel));
    // izquierda: grupos o looks y, debajo, la claqueta
    const float altoClaq = P(280 + 51 * (float)((std::min<size_t>(m.cams.size(), 4) + 1) / 2 - 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(8), P(8)));
    ImGui::BeginChild("izq", ImVec2(li, alto - altoClaq), ImGuiChildFlags_AlwaysUseWindowPadding);
    const int p = Pestanas("izq", {"Grupos", "Looks"}, izq);
    if (p >= 0) izq = p;
    Hueco(1, 2);
    if (izq == 0) Grupos();
    else Looks();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    d->AddRectFilled(o + ImVec2(0, alto - altoClaq), o + ImVec2(li, alto), C(kBarra));
    d->AddLine(o + ImVec2(0, alto - altoClaq), o + ImVec2(li, alto - altoClaq), C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(0, alto - altoClaq));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(12), P(10)));
    ImGui::BeginChild("claq", ImVec2(li, altoClaq), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    Claqueta();
    ImGui::EndChild();
    // centro: arriba la biblioteca; abajo, entradas, layouts con sus capas y salidas
    const float wc = z.x - li - ld, div = P(9), hl = AltoLinea(), hb = std::max(std::floor(std::clamp(reparto, .16f, .8f) * alto), hl ? hl + P(110) : 0);
    ImGui::SetCursorScreenPos(o + ImVec2(li, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(12), P(8)));
    en(o + ImVec2(li, 0), ImVec2(wc, hb - hl), EnBiblioteca);
    ImGui::BeginChild("bib", ImVec2(wc, hb - hl), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    Biblioteca();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    if (hl) {  // en medio: el playback, la referencia elegida o la grabación en curso
        ImGui::SetCursorScreenPos(o + ImVec2(li, hb - hl));
        LineaTiempo(wc, hl);
    }
    ImGui::SetCursorScreenPos(o + ImVec2(li, hb));
    ImGui::InvisibleButton("reparto", ImVec2(wc, div));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    if (ImGui::IsItemActive()) reparto = std::clamp((ImGui::GetIO().MousePos.y - o.y) / alto, .16f, .8f);
    Tip("Arrastra para dar más sitio a la biblioteca o a los layouts");
    d->AddLine(o + ImVec2(li, hb), o + ImVec2(li + wc, hb), C(kLinea));
    d->AddRectFilled(o + ImVec2(li + wc / 2 - P(22), hb + P(3)), o + ImVec2(li + wc / 2 + P(22), hb + P(6)), C(0x4a5056), P(2));
    const float y = hb + div + P(3), h = alto - y - P(10), g = P(12), an = wc - 2 * g;
    const float we = std::floor(std::clamp(an * .178f, P(168), P(228))), wk = std::floor(std::clamp(an * .172f, P(184), P(216))), ws = std::floor(std::clamp(an * .185f, P(190), P(236)));
    float wl = an - we - wk - ws - 3 * g;
    const bool junta = wl < P(400);  // en una pantalla estrecha, capas y salidas comparten columna
    if (junta) wl = std::max(P(120), an - we - ws - 2 * g);
    float x = li + g;
    ImGui::SetCursorScreenPos(o + ImVec2(x, y));
    Entradas(we, h);
    x += we + g;
    ImGui::SetCursorScreenPos(o + ImVec2(x, y));
    en(o + ImVec2(x, y), ImVec2(wl, h), EnCapas);
    Layouts(wl, h);
    x += wl + g;
    ImGui::SetCursorScreenPos(o + ImVec2(x, y));
    if (junta) {
        const int q = Pestanas("cs", {"Capas", "Salidas"}, colDer);
        if (q >= 0) colDer = q;
        ImGui::SetCursorScreenPos(o + ImVec2(x, y + P(34)));
        if (colDer == 0) { en(o + ImVec2(x, y + P(34)), ImVec2(ws, h - P(34)), EnCapas); Capas(ws, h - P(34)); }
        else Salidas(ws, h - P(34));
    } else {
        en(o + ImVec2(x, y), ImVec2(wk, h), EnCapas);
        Capas(wk, h);
        x += wk + g;
        ImGui::SetCursorScreenPos(o + ImVec2(x, y));
        Salidas(ws, h);
    }
    // derecha: el color
    ImGui::SetCursorScreenPos(o + ImVec2(z.x - ld, 0));
    ImGui::BeginChild("der", ImVec2(ld, alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    PanelColor();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    d->AddLine(o + ImVec2(li, 0), o + ImVec2(li, alto), C(kLinea));
    d->AddLine(o + ImVec2(z.x - ld, 0), o + ImVec2(z.x - ld, alto), C(kLinea));
    Menus();
}

void Interfaz::Grupos() {
    ImGui::BeginChild("arbol", ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, P(1)));
    struct Fila { std::string ruta, texto; int n, nivel; bool hay; };
    std::vector<Fila> filas;
    auto baja = [&](auto&& self, const Grupo& g, const std::string& ruta, const std::vector<int>& cl, int n) -> void {
        const bool hay = n < (int)g.niveles.size();
        const std::string v = n ? ruta.substr(ruta.rfind('\x1f') + 1) : "";
        filas.push_back({ruta, n ? EtiquetaNivel(g.niveles[n - 1], v) : g.nombre, (int)cl.size(), n, hay});
        if (!hay || !abiertos.count(ruta)) return;
        std::vector<std::string> vals;
        for (int i : cl) {
            const std::string x = m.pr.Valor(m.pr.clips[i], g.niveles[n]);
            if (std::find(vals.begin(), vals.end(), x) == vals.end()) vals.push_back(x);
        }
        std::sort(vals.begin(), vals.end(), MenorNatural);
        for (const auto& x : vals) {
            std::vector<int> s;
            for (int i : cl)
                if (m.pr.Valor(m.pr.clips[i], g.niveles[n]) == x) s.push_back(i);
            self(self, g, ruta + '\x1f' + x, s, n + 1);
        }
    };
    for (const auto& g : m.pr.grupos) baja(baja, g, g.id, m.pr.DeRuta(g.id), 0);
    for (const auto& f : filas) {
        ImGui::PushID(f.ruta.c_str());
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(28));
        const float x = p.x + P(4 + f.nivel * 13.f);
        const bool clic = ImGui::InvisibleButton("f", z);
        const bool enc = ImGui::IsItemHovered();
        ImDrawList* d = ImGui::GetWindowDrawList();
        const bool puesta = f.ruta == foco || std::find(focoMas.begin(), focoMas.end(), f.ruta) != focoMas.end();
        if (puesta || enc) d->AddRectFilled(p, p + z, C(puesta ? kSel : 0x24272a), P(4));
        if (f.hay) Triangulo(ImVec2(x + P(10), p.y + z.y / 2), abiertos.count(f.ruta) != 0, C(kGris));
        if (clic) {
            const bool flecha = f.hay && ImGui::GetIO().MousePos.x < x + P(20), estaba = abiertos.count(f.ruta) != 0;
            const ImGuiIO& io = ImGui::GetIO();
            const bool mas = io.KeyAlt || io.KeyCtrl || io.KeySuper;
            if (flecha || (!mas && !io.KeyShift && f.ruta == foco && focoMas.empty() && f.hay)) { if (estaba) abiertos.erase(f.ruta); else abiertos.insert(f.ruta); }
            else if (f.hay && !mas && !io.KeyShift) abiertos.insert(f.ruta);
            if (flecha) {}
            else if (mas) {  // varios a la vez: se ven los clips de todos
                const auto k = std::find(focoMas.begin(), focoMas.end(), f.ruta);
                if (k != focoMas.end()) focoMas.erase(k);
                else if (f.ruta != foco) focoMas.push_back(f.ruta);
                else if (!focoMas.empty()) { foco = focoMas[0]; focoMas.erase(focoMas.begin()); }
            } else if (io.KeyShift) {
                size_t a = 0, b = 0;
                for (size_t k = 0; k < filas.size(); ++k) { if (filas[k].ruta == foco) a = k; if (filas[k].ruta == f.ruta) b = k; }
                focoMas.clear();
                for (size_t k = std::min(a, b); k <= std::max(a, b); ++k) if (k != a) focoMas.push_back(filas[k].ruta);
            } else { foco = f.ruta; focoMas.clear(); }
            if (!flecha) sel.clear();
        }
        if (enc && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { menu = "grupo"; menuId = f.ruta; abreMenu = true; }
        if (enc && f.nivel == 0) {
            std::string t;
            for (const auto& n : m.pr.GrupoDe(f.ruta)->niveles) t += (t.empty() ? "" : " › ") + std::string(BuscaCampo(n)->nombre);
            Tip((t + ". Alt o Mayúsculas: elegir varios. Clic derecho para editar o exportar").c_str());
        } else Tip("Alt o Mayúsculas: elegir varios. Clic derecho para exportar");
        {
            Fuente ff(13, f.nivel == 0);
            const std::string n = std::to_string(f.n);
            Fuente f2(12);
            const float tn = ImGui::CalcTextSize(n.c_str()).x;
            d->AddText(ImVec2(p.x + z.x - tn - P(8), p.y + (z.y - ImGui::GetFontSize()) / 2), C(kGris2), n.c_str());
            Fuente f3(13, f.nivel == 0);
            const ImVec2 t = ImGui::CalcTextSize(f.texto.c_str());
            ImGui::RenderTextEllipsis(d, ImVec2(x + P(22), std::floor(p.y + (z.y - t.y) / 2)), ImVec2(p.x + z.x - tn - P(14), p.y + z.y), p.x + z.x - tn - P(14), f.texto.c_str(), nullptr, &t);
        }
        ImGui::PopID();
    }
    Hueco(1, 6);
    Bot b;
    b.transparente = true;
    b.borde = 0x3a3e42;
    b.texto = kGris;
    b.w = -1;
    b.h = 32;
    b.r = 6;
    if (Boton("+ Grupo inteligente", b)) { ed = Grupo(); ed.nombre = "Grupo nuevo"; ed.niveles = {"d", "sc"}; editaGrupo = true; }
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

void Interfaz::Looks() {
    ImGui::BeginChild("looks", ImVec2(0, 0));
    int n = 0, borra = -1;
    for (auto& l : m.pr.looks) {
        ImGui::PushID(n);
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(46));
        ImGui::InvisibleButton("l", z);
        const bool enc = ImGui::IsItemHovered();
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(enc ? 0x30343a : kCaja), P(6));
        // Muestra: tres tonos por el CDL del look
        const Cdl c = CdlDelClip(l, l.salidas[0]);
        for (int k = 0; k < 3; ++k) {
            float v[3];
            for (int i = 0; i < 3; ++i) v[i] = (float)std::pow(std::clamp((0.25 + k * 0.17) * c.s[i] + c.o[i], 0.0, 1.0), c.p[i]);
            d->AddRectFilled(p + ImVec2(P(6) + k * P(17), P(8)), p + ImVec2(P(6) + (k + 1) * P(17), P(38)), ImGui::GetColorU32(ImVec4(v[0], v[1], v[2], 1)));
        }
        d->AddText(p + ImVec2(P(66), P(7)), C(kTexto), l.nombre.c_str());
        {
            Fuente f(11);
            d->AddText(p + ImVec2(P(66), P(25)), C(kGris), PipeNombre(l.p));
        }
        Tip("Doble clic: usarlo en la cámara elegida. Clic derecho: más opciones");
        if (enc && ImGui::IsMouseDoubleClicked(0)) m.PonLookUnidas(m.Cam(cam), l);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(5), P(5)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        if (ImGui::BeginPopupContextItem("ml")) {
            if (Item("Usar en la cámara elegida")) m.PonLookUnidas(m.Cam(cam), l);
            if (Item("Copiar look")) { m.portapapeles = l; m.hayPortapapeles = true; }
            if (Item("Quitar de la biblioteca", m.pr.looks.size() > 1)) borra = n;
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
        ImGui::PopID();
        ++n;
    }
    if (borra >= 0) m.pr.looks.erase(m.pr.looks.begin() + borra);
    if (!m.pr.sueltos.empty()) { Hueco(1, 4); Txt("Nodos sueltos", kGris, 11); Tip("Se guardan con el clic derecho en un nodo, en Color"); }
    int pon = -1, quita = -1;
    for (int k = 0; k < (int)m.pr.sueltos.size(); ++k) {
        const NodoSuelto& s = m.pr.sueltos[k];
        ImGui::PushID(1000 + k);
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(34));
        if (ImGui::InvisibleButton("s", z)) pon = k;
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(ImGui::IsItemHovered() ? 0x30343a : kCaja), P(6));
        const char* tipos[] = {"IDT", "CDL", "HUE", "CRV", "LUT", "ODT"};
        { Fuente f(10, true); d->AddText(p + ImVec2(P(10), std::floor((z.y - ImGui::GetFontSize()) / 2)), C(kAzulClaro), tipos[(int)s.n.n.t]); }
        ImGui::SetCursorScreenPos(p + ImVec2(P(44), 0));
        TxtCorto(s.nombre, z.x - P(52), kTexto, 12, false, 34);
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(z);
        Tip("Clic: se añade al look de la cámara o del clip elegido, sin cambiar lo demás. Clic derecho: quitarlo de aquí");
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(5), P(5)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        if (ImGui::BeginPopupContextItem("ms")) {
            if (Item("Añadir a la cámara elegida")) pon = k;
            if (Item("Quitar de la biblioteca", true, "Los looks que ya lo llevan se quedan como están")) quita = k;
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
        ImGui::PopID();
    }
    if (pon >= 0) { int d = nodo; const std::string t = m.PonSuelto(m.Cam(cam), pon, &d); nodo = d; if (!t.empty()) Avisa(t); }
    if (quita >= 0) { m.pr.sueltos.erase(m.pr.sueltos.begin() + quita); m.guardaYa = true; }
    ImGui::EndChild();
}

// ------------------------------------------------------------------ biblioteca
std::vector<std::string> Interfaz::Columnas() const {
    if (!orden.empty()) return orden;
    auto i = m.pr.vistas.find(vista);
    return i != m.pr.vistas.end() ? i->second : m.pr.vistas.begin()->second;
}
std::vector<std::string> Interfaz::Rutas() const { std::vector<std::string> r = {foco}; r.insert(r.end(), focoMas.begin(), focoMas.end()); return r; }
std::vector<int> Interfaz::DeRutas(const std::vector<std::string>& v) const {
    std::vector<int> r;
    std::set<int> ya;
    for (const auto& x : v) for (int i : m.pr.DeRuta(x)) if (ya.insert(i).second) r.push_back(i);
    return r;
}
void Interfaz::VeA(const std::string& clip) {
    for (const auto& c : m.cams) if (c.play == clip) cam = c.id;
    nodo = -1;
}
Zona Interfaz::ZonaMini(const Clip& c) const { return m.pr.menuFotos ? Zona() : m.ZonaClip(c); }
void Interfaz::Compara(char en, const std::string& clip) {
    char r = 0;
    for (const auto& q : m.refs) if (q.play == clip) r = q.id;
    if (!r && !(r = m.RefLibre())) { Avisa("Ya hay seis referencias. Quita una de Entradas para poder comparar con otro clip"); return; }
    if (!m.Busca(r) && !m.CargaRef(r, clip)) return;
    if (Camara* c = m.Busca(en); c && en != r) PonCortina(*c, r);
}
std::vector<std::string> Interfaz::ClipsDe(const std::string& refs) const {
    std::vector<std::string> v;
    for (char q : refs) if (const Camara* c = m.Busca(q)) v.push_back(c->play);
    return v;
}
std::vector<int> Interfaz::ListaVisible() const {
    std::vector<int> r;
    for (int i : DeRutas(Rutas())) {
        const Clip& c = m.pr.clips[i];
        bool ok = busca.empty();
        for (const char* k : {"sc", "sh", "tk", "cam", "clip", "reel", "lens", "filt", "com", "et", "look"}) ok = ok || ContieneTexto(m.pr.Valor(c, k), busca);
        if (ok) r.push_back(i);
    }
    const Grupo* g = m.pr.GrupoDe(foco);
    std::stable_sort(r.begin(), r.end(), [&](int a, int b) {
        const Clip &x = m.pr.clips[a], &y = m.pr.clips[b];
        if (g)
            for (const auto& k : g->niveles) {
                const std::string u = m.pr.Valor(x, k), v = m.pr.Valor(y, k);
                if (u != v) return MenorNatural(u, v);
            }
        return x.D("tc") < y.D("tc");
    });
    if (!ordenCol.empty())  // la columna elegida manda; lo que está vacío, siempre al final
        std::stable_sort(r.begin(), r.end(), [&](int a, int b) {
            const Clip &x = m.pr.clips[a], &y = m.pr.clips[b];
            std::string u = m.pr.Valor(x, ordenCol), v = m.pr.Valor(y, ordenCol);
            if (ordenCol == "ban") { u = x.bandera ? "1" : "0"; v = y.bandera ? "1" : "0"; }
            if (ordenCol == "th") { u = x.Nombre(); v = y.Nombre(); }
            if (ordenCol == "et") { if (x.etiqueta < 0) u.clear(); if (y.etiqueta < 0) v.clear(); }
            const bool vu = u.empty() || u == "—", vv = v.empty() || v == "—";
            if (vu || vv) return vv && !vu;
            return ordenAsc ? MenorNatural(u, v) : MenorNatural(v, u);
        });
    return r;
}
std::vector<std::string> Interfaz::ALos(const std::string& c) const {
    return std::find(sel.begin(), sel.end(), c) != sel.end() ? sel : std::vector<std::string>{c};
}

// Cómo está la pantalla, para volver a abrirla igual
void Interfaz::PonSesion(Filas& f) const {
    auto lista = [&](const char* k, const std::vector<std::string>& v) { Fila q = {k}; q.insert(q.end(), v.begin(), v.end()); f.F(q); };
    auto n = [](int v) { return std::to_string(v); };
    f.F({"ventana", n(sitio.x), n(sitio.y), n(sitio.w), n(sitio.h), sitio.entera ? "1" : "0"});
    f.F({"pantalla", n(izq), std::string(1, cam), n(nodo), rama, n(layout), n(capa), n(colDer), escAbierto ? "1" : "0", iman ? "1" : "0", Num(reparto)});
    f.F({"tabla", foco, vista, ordenCol, ordenAsc ? "1" : "0", busca, ancla});
    lista("orden", orden);
    lista("sel", sel);
    lista("grupos", focoMas);
    lista("metadata", [&] { std::vector<std::string> v = {n(meta)}; v.insert(v.end(), metaCampos.begin(), metaCampos.end()); return v; }());
    f.F({"marcas", n(om.clips), n(om.marcas), n(om.imagen), n(om.menu), n(om.formato), n(om.nombre)});
    lista("abiertos", {abiertos.begin(), abiertos.end()});
    for (const auto& a : anchos) f.F({"ancho", a.first, Num(std::round(a.second))});
    f.F({"exportar", op.cdl ? "1" : "0", op.amf ? "1" : "0", op.edl ? "1" : "0", op.csv ? "1" : "0", carpeta::Relativa(op.carpeta), n(op.cdlTipo), n(op.edlTipo), op.sep,
         op.lut ? "1" : "0", op.ale ? "1" : "0", op.imagen ? "1" : "0", op.informe ? "1" : "0", op.davinci ? "1" : "0", n(op.lutTipo), n(op.imagenTipo)});
    for (const auto& p : op.piezas) f.F({"pieza", p.first, p.second});
}
void Interfaz::OtroProyecto() {
    sel.clear(); borrando.clear(); expClips.clear(); recuBase_.clear();
    ancla.clear(); editando.clear(); busca.clear(); menu.clear();
    orden.clear(); anchos.clear(); abiertos.clear(); parejas.clear();
    focoMas.clear(); refSel.clear(); marcasOn = false; zonaCapa = -1;
    ultimo = EnNada;
    foco = m.pr.grupos.empty() ? "" : m.pr.grupos[0].id;
    abiertos = {foco};
    vista = m.pr.vistas.count("Rodaje") ? "Rodaje" : m.pr.vistas.empty() ? "" : m.pr.vistas.begin()->first;
    ordenCol.clear();
    nodo = -1;
    exportando = editaGrupo = false;
    op.carpeta.clear();
    if (!m.Busca(cam)) cam = m.cams[0].id;
}
void Interfaz::LeeSesion(const std::vector<Fila>& f, bool conVentana) {
    bool pieza = false;
    auto si = [](const Fila& q, size_t i) { return ATexto(q, i) == "1"; };
    auto resto = [](const Fila& q) { return std::vector<std::string>(q.begin() + 1, q.end()); };
    for (const Fila& q : f) {
        const std::string& k = q[0];
        if (k == "ventana" && q.size() > 5 && !conVentana) continue;
        else if (k == "ventana" && q.size() > 5) { sitio = {(int)ANum(q, 1), (int)ANum(q, 2), (int)ANum(q, 3), (int)ANum(q, 4), si(q, 5)}; plat::MainWindowPon(sitio); }
        else if (k == "pantalla" && q.size() > 10) {
            izq = (int)ANum(q, 1) == 1;
            if (q[2].size() == 1 && m.Busca(q[2][0])) cam = q[2][0];
            nodo = (int)ANum(q, 3); rama = q[4];
            layout = std::clamp((int)ANum(q, 5), 0, std::max(0, (int)m.cfg.layouts.size() - 1));
            capa = (int)ANum(q, 6); colDer = (int)ANum(q, 7) == 1; escAbierto = si(q, 8); iman = si(q, 9);
            reparto = std::clamp((float)ANum(q, 10, .44), .16f, .8f);
        } else if (k == "tabla" && q.size() > 6) {
            foco = q[1]; ordenCol = BuscaCampo(q[3]) ? q[3] : ""; ordenAsc = si(q, 4); busca = q[5]; ancla = q[6];
            if (m.pr.vistas.count(q[2])) vista = q[2];
        } else if (k == "orden") { orden.clear(); for (const auto& c : resto(q)) if (BuscaCampo(c)) orden.push_back(c); }
        else if (k == "grupos") focoMas = resto(q);
        else if (k == "metadata" && q.size() > 1) { meta = std::clamp((int)ANum(q, 1), 0, 2); metaCampos.clear(); for (size_t j = 2; j < q.size(); ++j) if (BuscaCampo(q[j])) metaCampos.push_back(q[j]); }
        else if (k == "marcas" && q.size() > 6) { om.clips = std::max(0, (int)ANum(q, 1)); om.marcas = std::max(0, (int)ANum(q, 2)); om.imagen = std::clamp((int)ANum(q, 3), 0, 2); om.menu = (int)ANum(q, 4) == 1; om.formato = std::clamp((int)ANum(q, 5), 0, 2); om.nombre = (int)ANum(q, 6) == 1; }
        else if (k == "sel") { sel.clear(); for (const auto& c : resto(q)) if (m.pr.Busca(c)) sel.push_back(c); }
        else if (k == "abiertos") { const auto v = resto(q); abiertos = {v.begin(), v.end()}; }
        else if (k == "ancho" && q.size() > 2) anchos[q[1]] = (float)std::clamp(ANum(q, 2, 80), 20.0, 900.0);
        else if (k == "exportar" && q.size() > 5) { op.cdl = si(q, 1); op.amf = si(q, 2); op.edl = si(q, 3); op.csv = si(q, 4); op.carpeta = carpeta::Absoluta(q[5]); op.cdlTipo = std::clamp((int)ANum(q, 6), 0, 2); op.edlTipo = std::clamp((int)ANum(q, 7), 0, 1); op.sep = ATexto(q, 8, "_");
            op.lut = si(q, 9); op.ale = si(q, 10); op.imagen = si(q, 11); op.informe = si(q, 12); op.davinci = si(q, 13); op.lutTipo = std::clamp((int)ANum(q, 14), 0, 2); op.imagenTipo = std::clamp((int)ANum(q, 15), 0, 2); }
        else if (k == "pieza" && q.size() > 2) { if (!pieza) op.piezas.clear(); pieza = true; op.piezas.push_back({q[1], q[2]}); }
    }
}

void Interfaz::Biblioteca() {
    if (!m.perdido.empty()) {
        std::string n;
        for (const auto& x : m.perdido) n += (n.empty() ? "" : " y ") + m.pr.NombreDe(x.first);
        bool rec = false, fuera = false;
        {
            Tarjeta t("perdido", kCaja, 6);
            TxtFila("Sin guardar: " + n + (m.perdido.size() > 1 ? " conservan el look que tenían" : " conserva el look que tenía"), kTexto, 12, false, 26);
            Derecha(P(110));
            Bot b;
            b.fondo = kCampo2;
            b.h = 26;
            b.pt = 12;
            rec = Boton("Recuperar", b);
            ImGui::SameLine();
            fuera = Equis("p", "Cerrar aviso", 22, 26);
        }
        if (rec) { const auto x = m.perdido; m.perdido.clear(); m.Reproduce(x.begin()->first, &x); VeA(x.begin()->first); }
        if (fuera) m.perdido.clear();
    }
    if (!m.aviso.empty()) {
        Tarjeta t("aviso", 0x1f3025, 6);
        TxtCorto(m.aviso, ImGui::GetContentRegionAvail().x - P(30), 0xa8e0b4, 12, false, 20);
        Derecha(P(22));
        if (Equis("a", "Cerrar aviso", 22, 20, 0xa8e0b4)) m.aviso.clear();
    }
    if (!m.error.empty()) {
        Tarjeta t("error", 0x3a1f1c, 6);
        TxtCorto(m.error, ImGui::GetContentRegionAvail().x - P(30), 0xff9b90, 12, false, 20);
        Derecha(P(22));
        if (Equis("e", "Cerrar aviso", 22, 20, 0xff9b90)) m.error.clear();
    }
    const std::vector<int> lista = ListaVisible();
    for (size_t i = 0; i < sel.size();) {  // fuera de la selección lo que ya no se ve
        const bool hay = std::any_of(lista.begin(), lista.end(), [&](int k) { return m.pr.clips[k].id == sel[i]; });
        if (hay) ++i; else sel.erase(sel.begin() + i);
    }
    // fila de herramientas
    const float x0 = ImGui::GetCursorPosX(), total = ImGui::GetContentRegionAvail().x, der_ = P(128 + 82 + 150 + 12 + (sel.size() > 1 ? 210.f : 0.f));
    const std::string ruta = focoMas.empty() ? m.pr.NombreRuta(foco) : std::to_string(focoMas.size() + 1) + " grupos", cuantos = Clips(lista.size());
    TxtFila("Biblioteca", kTexto, 13, true);
    ImGui::SameLine(0, P(12));
    const float ya = ImGui::GetCursorPosX() - x0, tr = std::min(ImGui::CalcTextSize(ruta.c_str()).x + P(2), std::max(P(20), total - der_ - ya - P(70)));
    TxtCorto(ruta, tr, 0xc4c9ce, 13, false, 28);
    if (total - der_ - tr - ya > P(60)) { ImGui::SameLine(0, P(10)); TxtFila(cuantos, kGris2); }
    ImGui::SameLine();
    ImGui::SetCursorPosX(x0 + total - der_ + P(6));
    Bot b;
    if (sel.size() > 1) {
        TxtFila(std::to_string(sel.size()) + " seleccionados");
        ImGui::SameLine();
        b.fondo = kAzul;
        b.texto = 0xffffff;
        if (Boton("Exportar…", b)) Exporta(sel, Clips(sel.size()));
        ImGui::SameLine();
        ImGui::SetCursorPosX(x0 + total - P(128 + 82 + 150 + 12));
    }
    Texto("busca", busca, 150, 28, "Buscar clips");
    ImGui::SameLine();
    std::vector<std::string> vs;
    for (const auto& v : m.pr.vistas) vs.push_back(v.first);
    const bool cambiada = !orden.empty() && orden != m.pr.vistas[vista];
    const int e = Desplegable("vista", vista + (cambiada ? " *" : ""), vs, 128, 28, kCampo, "Vistas de columnas guardadas");
    if (e >= 0) { vista = vs[e]; orden.clear(); nombreVista = vista; }
    ImGui::SameLine();
    b = Bot();
    b.w = 82;
    b.fondo = panelCol ? kAzul : kCampo;
    b.tip = "Añadir, quitar y guardar columnas";
    if (Boton("Columnas", b)) { panelCol = true; ImGui::OpenPopup("columnas"); buscaCol.clear(); nombreVista = vista; }
    PanelColumnas();
    Tabla(lista);
}

// Todas las columnas, por orden alfabético. Al escribir se van acotando
void Interfaz::PanelColumnas() {
    const ImVec2 p = ImGui::GetItemRectMax();
    ImGui::SetNextWindowPos(ImVec2(p.x, p.y + P(4)), ImGuiCond_Always, ImVec2(1, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(8), P(8)));
    if (ImGui::BeginPopup("columnas")) {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        Texto("bc", buscaCol, 264, 30, "Buscar columna…", kPanel);
        std::vector<const Campo*> v;
        for (const auto& c : kCampos) if (Llano(c.nombre).find(Llano(buscaCol)) != std::string::npos) v.push_back(&c);
        std::sort(v.begin(), v.end(), [&](const Campo* a, const Campo* b) { return Llano(a->nombre) < Llano(b->nombre); });
        const auto cols = Columnas();
        ImGui::BeginChild("lc", ImVec2(P(264), P(std::min(300.f, 28.f * std::max<size_t>(v.size(), 1) + 4))));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        for (const Campo* c : v) {
            const bool on = std::find(cols.begin(), cols.end(), c->id) != cols.end();
            const ImVec2 q = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(28));
            if (ImGui::InvisibleButton(c->id, z) && !(on && cols.size() < 2)) {
                orden = cols;
                if (on) orden.erase(std::find(orden.begin(), orden.end(), std::string(c->id)));
                else orden.push_back(c->id);
            }
            ImDrawList* d = ImGui::GetWindowDrawList();
            if (ImGui::IsItemHovered()) d->AddRectFilled(q, q + z, C(0x3f454b), P(4));
            if (on) { d->PathLineTo(q + ImVec2(P(8), P(14))); d->PathLineTo(q + ImVec2(P(11.5f), P(17.5f))); d->PathLineTo(q + ImVec2(P(18), P(10))); d->PathStroke(C(kVerde), 0, S * 1.8f); }
            d->AddText(q + ImVec2(P(28), std::floor((z.y - ImGui::GetFontSize()) / 2)), C(on ? kTexto : 0xb4babf), c->nombre);
        }
        ImGui::PopStyleVar();
        if (v.empty()) Txt("Ninguna columna con ese nombre", kGris, 12);
        ImGui::EndChild();
        ImGui::Separator();
        Rotulo("Guardar estas columnas como vista", "Con otro nombre crea una vista nueva");
        Texto("nomv", nombreVista, 178);
        ImGui::SameLine();
        Bot b;
        b.fondo = kAzul;
        b.texto = 0xffffff;
        b.w = 80;
        if (Boton("Guardar", b) && !nombreVista.empty()) { m.pr.vistas[nombreVista] = cols; vista = nombreVista; orden.clear(); Avisa("Vista «" + vista + "» guardada"); ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    } else panelCol = false;
    ImGui::PopStyleVar();
}

const Interfaz::Pareja& Interfaz::ParejaDe(const std::string& id) {
    Pareja& p = parejas[id];
    const double t = ImGui::GetTime();
    if (t - p.t > .5) { p.t = t; p.con = m.pr.Juntos(id, &p.como); }
    return p;
}
void Interfaz::Recuadro(const std::vector<int>& lista, float y0, float alto) {  // y0: dónde está la primera fila, a la vista o no
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mo = io.MousePos;
    const ImRect v(ImVec2(w->InnerClipRect.Min.x, w->Pos.y + P(28)), w->InnerClipRect.Max);  // sin la cabecera
    const float x0 = w->Pos.x - w->Scroll.x;
    const int n = (int)lista.size();
    if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && v.Contains(mo) && mo.y >= y0 + alto * n) {  // en el fondo, debajo de los clips
        coge_ = 2;
        recuBase_ = io.KeyCtrl || io.KeySuper || io.KeyShift ? sel : std::vector<std::string>();
        sel = recuBase_;
    }
    if (coge_ == 2 && ImGui::IsMouseClicked(0)) { recu_[0] = mo.x - x0; recu_[1] = mo.y - y0; }
    if (coge_ == 2 && ImGui::IsMouseDragging(0)) coge_ = 3;
    if (coge_ == 3) {
        const float a = std::min(recu_[1], mo.y - y0), b = std::max(recu_[1], mo.y - y0);
        sel = recuBase_;
        const std::set<std::string> ya(sel.begin(), sel.end());
        for (int f = std::max(0, (int)std::floor(a / alto)); f < n && f * alto <= b; ++f) if (!ya.count(m.pr.clips[lista[f]].id)) sel.push_back(m.pr.clips[lista[f]].id);
        const int q = (int)std::floor(recu_[1] / alto);
        if (q >= 0 && q < n) ancla = m.pr.clips[lista[q]].id;
        // cerca del borde, la lista se mueve; más deprisa cuanto más fuera
        const float fuera = mo.y > v.Max.y - P(14) ? mo.y - v.Max.y + P(14) : mo.y < v.Min.y + P(14) ? mo.y - v.Min.y - P(14) : 0;
        if (fuera != 0) ImGui::SetScrollY(std::clamp(w->Scroll.y + std::clamp(fuera / P(14), -4.f, 4.f) * P(260) * std::min(io.DeltaTime, .1f), 0.f, w->ScrollMax.y));
        const ImVec2 p(x0 + recu_[0], y0 + recu_[1]);
        ImDrawList* d = ImGui::GetForegroundDrawList(w->Viewport);
        d->PushClipRect(v.Min, v.Max);
        const ImVec2 r1(std::min(p.x, mo.x), std::min(p.y, mo.y)), r2(std::max(p.x, mo.x), std::max(p.y, mo.y));
        d->AddRectFilled(r1, r2, C(kAcento, .14f));
        d->AddRect(r1, r2, C(kAcento, .9f));
        d->PopClipRect();
    }
    if (!ImGui::IsMouseDown(0)) {
        if (!reduce_.empty() && ImGui::IsMouseReleased(0)) { sel = {reduce_}; ancla = reduce_; }
        reduce_.clear();
        coge_ = 0;
    }
}
void Interfaz::Tabla(const std::vector<int>& lista) {
    const auto cols = Columnas();
    if (cols.empty()) return;
    ImGui::PushStyleColor(ImGuiCol_TableRowBg, 0);
    ImGui::PushStyleColor(ImGuiCol_TableBorderLight, C(0x2a2d30));
    ImGui::PushFont(normal, 12 * S);
    std::string reproduce;
    // El nombre lleva las columnas: al cambiarlas, la tabla empieza de nuevo con sus anchos
    std::string idt = "t";
    for (const auto& c : cols) idt += c;
    if (ImGui::BeginTable(idt.c_str(), (int)cols.size(), ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_NoBordersInBody | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_NoPadOuterX,
                          ImVec2(0, ImGui::GetContentRegionAvail().y))) {
        static const std::map<std::string, float> kAncho = {{"th", 62}, {"ban", 62}, {"et", 96}, {"val", 86}, {"sc", 56}, {"sh", 52}, {"tk", 50}, {"cam", 58}, {"clip", 78}, {"tc", 84}, {"tco", 84}, {"dur", 66},
            {"lens", 62}, {"filt", 72}, {"lut", 118}, {"odt", 150}, {"look", 120}, {"com", 170}, {"loc", 120}, {"mod", 120}, {"codec", 140}};
        for (const auto& c : cols) {
            const std::string k = c;
            if (!anchos.count(k)) { const auto q = kAncho.find(k); anchos[k] = std::max(q == kAncho.end() ? 70.f : q->second, ImGui::CalcTextSize(BuscaCampo(k)->nombre).x / S + 14); }
            ImGui::TableSetupColumn(BuscaCampo(k)->nombre, ImGuiTableColumnFlags_WidthFixed, P(anchos[k]));
        }
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, P(28));  // sin esta marca no se pueden ensanchar
        for (int i = 0; i < (int)cols.size(); ++i) {
            ImGui::TableSetColumnIndex(i);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, C(kPanel));
            ImGui::PushID(i);
            const char* n = BuscaCampo(cols[i])->nombre;
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x;
            anchos[cols[i]] = ImGui::GetColumnWidth() / S;
            const bool on = ordenCol == cols[i];
            if (ImGui::InvisibleButton("h", ImVec2(std::max(P(12), w - P(2)), P(20))) && !ImGui::IsMouseDragging(0)) {  // primero de mayor a menor; otro clic, al revés
                if (on) ordenAsc = !ordenAsc;
                else { ordenCol = cols[i]; ordenAsc = false; }
            }
            const bool encima = ImGui::IsItemHovered();
            {
                Fuente f(12, on);
                const ImVec2 t = ImGui::CalcTextSize(n);
                const float fin = p.x + w - (on ? P(12) : 0);
                ImGui::PushStyleColor(ImGuiCol_Text, C(on || encima ? kTexto : kGris));
                ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), p + ImVec2(0, std::floor((P(20) - t.y) / 2)), ImVec2(fin, p.y + P(20)), fin, n, nullptr, &t);
                ImGui::PopStyleColor();
                if (on) {
                    const ImVec2 c(std::min(p.x + t.x + P(9), p.x + w - P(5)), p.y + P(10));
                    const float k = P(3.5f), q = ordenAsc ? -1.f : 1.f;
                    ImGui::GetWindowDrawList()->AddTriangleFilled(c + ImVec2(-k, -k * .6f * q), c + ImVec2(k, -k * .6f * q), c + ImVec2(0, k * .8f * q), C(kAzulClaro));
                }
            }
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("col", &i, sizeof(i)); ImGui::EndDragDropSource(); }
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("col")) {
                    const int de = *(const int*)pl->Data;
                    std::vector<std::string> v = cols;
                    if (de < (int)v.size()) { const std::string x = v[de]; v.erase(v.begin() + de); v.insert(v.begin() + i, x); orden = v; }
                }
                ImGui::EndDragDropTarget();
            }
            if (encima && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { menu = "col"; menuId = cols[i]; abreMenu = true; }
            Tip("Clic: ordenar; otro clic, al revés. Arrastra para moverla, o su borde para el ancho. Doble clic en el borde: ancho justo");
            ImGui::PopID();
        }
        const ImGuiIO& io = ImGui::GetIO();
        const ImVec2 mo = io.MousePos;
        int f1 = -1, f2 = -1;  // la primera y la última fila dibujadas, y su altura en la pantalla
        float y1 = 0, y2 = 0;
        ImGuiListClipper cl;  // solo las filas a la vista: con miles de clips, si no, se nota
        cl.Begin((int)lista.size());
        while (cl.Step()) for (int fila = cl.DisplayStart; fila < cl.DisplayEnd; ++fila) {
            Clip& c = m.pr.clips[lista[fila]];
            ImGui::PushID(c.id.c_str());
            ImGui::TableNextRow(0, P(42));
            const bool jug = std::any_of(m.cams.begin(), m.cams.end(), [&](const Camara& q) { return q.play == c.id; }), s = std::find(sel.begin(), sel.end(), c.id) != sel.end();
            if (jug || s) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, C(jug ? kSel : ultimo == EnBiblioteca ? 0x33404d : 0x2f3438));  // en gris si las teclas ya no son para la biblioteca
            bool encima = false, texto = false, propio = false;  // el ratón: en la fila, en algo escrito o dibujado, en un control que hace otra cosa
            auto lleva = [&] {  // justo después de cada control que cubre la fila
                if (coge_ != 1 || !ImGui::BeginDragDropSource()) return;
                reduce_.clear();
                ImGui::SetDragDropPayload("clip", c.id.c_str(), c.id.size() + 1);
                const ImVec2 q = ImGui::GetCursorScreenPos(), z(P(96), P(54));
                ImGui::GetWindowDrawList()->AddRectFilled(q, q + z, C(0x101112), P(4));
                Imagen(m.Miniatura(c), c.miniW, 90, q, q + z, P(3), ZonaMini(c));
                ImGui::Dummy(z);
                Txt(c.Nombre(), kTexto, 12);
                if (c.sinVideo) Txt("Sin imagen: solo están sus datos", kAmbar, 11);
                else if (!ImGui::GetCurrentContext()->DragDropAcceptIdPrev) Txt("Suéltalo en una referencia o en una capa", kGris, 11);
                ImGui::EndDragDropSource();
            };
            for (int i = 0; i < (int)cols.size(); ++i) {
                const std::string& k = cols[i];
                const Campo* campo = BuscaCampo(k);
                ImGui::TableSetColumnIndex(i);
                const ImVec2 p = ImGui::GetCursorScreenPos();
                auto en = [&](float ancho) { if (encima && mo.x >= p.x && mo.x < p.x + ancho) texto = true; };  // hasta dónde llega lo que hay en la celda
                if (i == 0) {
                    f2 = fila;
                    y2 = ImGui::GetCurrentTable()->RowPosY1;
                    if (f1 < 0) { f1 = f2; y1 = y2; }
                    ImGui::Selectable("##fila", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, P(34)));
                    encima = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem);
                    lleva();
                    ImGui::SetCursorScreenPos(p);
                }
                ImGui::PushID(i);
                const float medio = std::floor(p.y + (P(34) - ImGui::GetFontSize()) / 2);
                auto linea = [&](const std::string& t, unsigned col, const std::string& sub = "") {
                    ImGui::SetCursorScreenPos(ImVec2(p.x, sub.empty() ? medio : p.y + P(2)));
                    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
                    Txt(t, col, 12);
                    if (!sub.empty()) { ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + P(18))); Txt(sub, kGris, 11); }
                    ImGui::PopStyleVar();
                    if (encima) en(std::max(ImGui::CalcTextSize(t.c_str()).x, ImGui::CalcTextSize(sub.c_str()).x));
                };
                const std::string v = m.pr.Valor(c, k), clave = c.id + k;
                if (k == "th") {
                    ImGui::SetNextItemAllowOverlap();
                    const ImVec2 z(P(60), P(34));
                    ImGui::InvisibleButton("th", z);
                    en(z.x);
                    lleva();
                    ImDrawList* d = ImGui::GetWindowDrawList();
                    d->AddRectFilled(p, p + z, C(0x101112), P(4));
                    Imagen(m.Miniatura(c), c.miniW, 90, p, p + z, P(3), ZonaMini(c));
                    std::string insignia = jug ? "PLAY" : "";
                    for (const auto& q : m.refs) if (q.play == c.id && !jug) insignia = "REF " + std::string(1, q.id);
                    if (!insignia.empty()) {
                        const unsigned col = jug ? kVerde : 0xc9a4ff;
                        d->AddRect(p, p + z, C(col), P(4), P(2));
                        Fuente f(10, true);
                        const ImVec2 t = ImGui::CalcTextSize(insignia.c_str());
                        d->AddRectFilled(p + (z - t) * .5f - ImVec2(P(3), P(1)), p + (z + t) * .5f + ImVec2(P(3), P(1)), C(0x101112, .8f), P(3));
                        d->AddText(p + (z - t) * .5f, C(col), insignia.c_str());
                    }
                    const Pareja& pa = ParejaDe(c.id);
                    const auto& con = pa.con;
                    const auto como = pa.como;
                    if (con.size() > 1) { const ImVec2 q = p + z - ImVec2(P(9), P(6)); d->AddRectFilled(q - ImVec2(P(9), P(5)), q + ImVec2(P(9), P(6)), C(0x000000, .6f), P(3)); Cadena(q, C(como == Proyecto::AMano ? kAmbar : 0xd5dade)); }
                    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) reproduce = c.id;
                    std::string otros;
                    for (size_t q = 1; q < con.size(); ++q) otros += (q > 1 ? " y " : "") + m.pr.NombreDe(con[q]);
                    Tip(c.sinVideo ? "No se grabó su imagen, solo los datos"
                        : (con.size() > 1 ? "Doble clic: playback junto con " + otros + (como == Proyecto::AMano ? ", enlazados a mano" : como == Proyecto::Trigger ? ", grabados a la vez" : ", por timecode") : std::string("Doble clic: playback. Para que salga con otro, elige los dos y «Enlazar» en el clic derecho")).c_str());
                } else if (k == "val") {
                    const int n = atoi(c.D("val").c_str());
                    int sobre = 0;
                    ImGui::SetNextItemAllowOverlap();
                    if (ImGui::InvisibleButton("v", ImVec2(P(76), P(34)))) {
                        const int q = std::clamp((int)((ImGui::GetIO().MousePos.x - p.x) / P(15)) + 1, 1, 5);
                        for (const auto& x : ALos(c.id)) m.pr.Busca(x)->d["val"] = q == n ? "" : std::to_string(q);
                    }
                    propio = propio || ImGui::IsItemHovered();
                    if (ImGui::IsItemHovered()) sobre = std::clamp((int)((ImGui::GetIO().MousePos.x - p.x) / P(15)) + 1, 1, 5);
                    for (int q = 0; q < 5; ++q) Estrella(p + ImVec2(P(8 + q * 15.f), P(17)), P(6), C(q < n ? 0xf0c04a : q < sobre ? 0x8a7a48 : 0x43494f));
                    Tip("De 1 a 5 estrellas. Clic en la misma para quitarlas. Con varios clips elegidos, se aplica a todos");
                } else if (k == "ban") {
                    ImGui::SetNextItemAllowOverlap();
                    if (ImGui::InvisibleButton("b", ImVec2(P(24), P(34)))) { const bool on = !c.bandera; for (const auto& x : ALos(c.id)) m.pr.Busca(x)->bandera = on; }
                    propio = propio || ImGui::IsItemHovered();
                    Banderita(p + ImVec2(P(6), P(10)), C(c.bandera ? kTexto : 0x4a5056));
                    Tip("Clic para poner o quitar la bandera");
                } else if (k == "et") {
                    ImGui::SetNextItemAllowOverlap();
                    const bool hay = c.etiqueta >= 0;
                    const std::string t = hay ? v : "—";
                    if (ImGui::InvisibleButton("e", ImVec2(ImGui::CalcTextSize(t.c_str()).x + P(20), P(34)))) {
                        if (!s) { sel = {c.id}; ancla = c.id; }
                        menu = "et";
                        menuId = c.id;
                        abreMenu = true;
                    }
                    propio = propio || ImGui::IsItemHovered();
                    Tip("Clic para elegir la etiqueta. Los nombres se cambian en Ajustes › Etiquetas");
                    if (hay) ImGui::GetWindowDrawList()->AddCircleFilled(p + ImVec2(P(6), P(17)), P(5.5f), C(m.pr.etiquetas[c.etiqueta].color), 20);
                    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + (hay ? P(17) : 0), medio), C(hay ? kTexto : 0x7d848a), t.c_str());
                } else if (k == "look") {
                    linea(v, kTexto, std::string(PipeNombre(c.look.p)) + (c.modificado ? " · modificado" : ""));
                } else if (k == "lut") {
                    bool enLook = false;
                    for (const auto& n : c.look.nodos) enLook = enLook || n.t == Nodo::Lut;
                    linea(v, kTexto, v == "—" ? "" : enLook ? "En el look" : "En la cámara");
                } else if (editando == clave) {
                    propio = propio || (mo.x >= p.x && mo.x < p.x + P(std::max(60.f, anchos[k] - 4)));
                    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + P(5)));
                    if (enfocaEd) { ImGui::SetKeyboardFocusHere(); enfocaEd = false; }
                    ImGui::SetNextItemAllowOverlap();
                    const bool intro = Texto("ed", textoEd, std::max(60.f, anchos[k] - 4), 24, nullptr, kFondo, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) editando.clear();
                    else if (intro || ImGui::IsItemDeactivated()) {
                        if (k == "clip" || k == "reel" || k == "cnum") {  // el nombre: cada uno lleva el suyo; el reel sí puede ser de varios
                            std::string no;
                            const std::string id = c.id;
                            for (const auto& x : k == "reel" ? ALos(id) : std::vector<std::string>{id}) { const std::string r = m.Renombra(x, k, textoEd); if (!r.empty()) no = r; }
                            if (!no.empty()) Avisa(no);
                        } else for (const auto& x : ALos(c.id)) m.pr.Busca(x)->d[k] = textoEd;
                        editando.clear();
                    }
                } else {
                    const bool edita = campo->editable && !(c.falso && (k == "sc" || k == "sh" || k == "tk")) && !(c.ensayo && k == "tk");
                    if (edita) {
                        ImGui::SetNextItemAllowOverlap();
                        ImGui::InvisibleButton("t", ImVec2(std::max(P(k == "com" ? 90.f : 26.f), ImGui::CalcTextSize(v.c_str()).x), P(34)));
                        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { editando = clave; textoEd = v == "—" ? "" : v; enfocaEd = true; }
                        lleva();
                        Tip(k == "clip" || k == "cnum" ? c.propio ? "Doble clic para cambiarlo. Cambia también el nombre de su vídeo" : "Doble clic para cambiarlo" : "Doble clic para cambiarlo. Con varios clips elegidos, se aplica a todos");
                        ImGui::SetCursorScreenPos(p);
                    }
                    linea(v == "—" && edita && k == "com" ? "" : v, kTexto);
                }
                ImGui::PopID();
            }
            ImGui::PopID();
            if (encima && !propio && ImGui::IsMouseClicked(0)) {
                // lo que se coge decide: una miniatura, un texto o un clip ya elegido se arrastran; desde el negro sale un recuadro
                const bool mas = io.KeyCtrl || io.KeySuper;
                auto pos = [&](const std::string& id) { for (int q = 0; q < (int)lista.size(); ++q) if (m.pr.clips[lista[q]].id == id) return q; return -1; };
                const int a = pos(ancla);
                coge_ = texto || (s && !mas && !io.KeyShift) ? 1 : 2;
                recuBase_ = mas || io.KeyShift ? sel : std::vector<std::string>();
                if (io.KeyShift && a >= 0) {
                    sel.clear();
                    for (int q = std::min(a, fila); q <= std::max(a, fila); ++q) sel.push_back(m.pr.clips[lista[q]].id);
                } else if (mas) {
                    auto it = std::find(sel.begin(), sel.end(), c.id);
                    if (it != sel.end()) sel.erase(it); else sel.push_back(c.id);
                    ancla = c.id;
                } else if (s && sel.size() > 1) reduce_ = c.id;
                else { sel = {c.id}; ancla = c.id; }
            }
            if (encima && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                if (!s) { sel = {c.id}; ancla = c.id; }
                menu = "clip";
                menuId = c.id;
                abreMenu = true;
            }
        }
        if (!lista.empty()) {  // siempre queda algo de fondo donde empezar un recuadro
            ImGui::TableNextRow(0, P(26));
            ImGui::TableEndRow(ImGui::GetCurrentTable());
            ImGui::GetCurrentTable()->Flags &= ~ImGuiTableFlags_BordersInnerH;  // sin raya por debajo
        }
        Recuadro(lista, f1 < 0 ? ImGui::GetWindowPos().y + P(28) : f2 > f1 ? y1 - f1 * (y2 - y1) / (f2 - f1) : y1 - f1 * P(42), f2 > f1 ? (y2 - y1) / (f2 - f1) : P(42));
        if (ultimo == EnBiblioteca && pantalla == Principal && !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
            if (ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_A)) { sel.clear(); for (int i : lista) sel.push_back(m.pr.clips[i].id); }
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) sel.clear();
            if (!sel.empty() && (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_Backspace))) borrando = sel;
            if (sel.size() == 1 && ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_C)) { m.portapapeles = m.LookDeClip(sel[0]); m.hayPortapapeles = true; Avisa("Look de " + m.pr.NombreDe(sel[0]) + " copiado"); }
            if (!sel.empty() && m.hayPortapapeles && ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_V)) { PegaLook(sel); Avisa("Look pegado en " + Clips(sel.size())); }
        }
        ImGui::EndTable();
    }
    ImGui::PopFont();
    ImGui::PopStyleColor(2);
    if (!reproduce.empty()) { m.Reproduce(reproduce); VeA(reproduce); }
}

// ------------------------------------------------------------------ color
void Interfaz::PanelColor() {
    ImGui::BeginChild("color", ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(8)));
    // cámaras: directo o clip en playback; detrás, las referencias
    const float w = ImGui::GetContentRegionAvail().x;
    std::vector<Camara*> todas;
    for (auto* v : {&m.cams, &m.refs}) for (auto& c : *v) todas.push_back(&c);
    const int nc = (int)todas.size(), porFila = std::min(nc, 4), nf = (nc + porFila - 1) / porFila;
    const float cada = std::floor((w - (porFila - 1) * P(6)) / porFila);
    const ImVec2 o = ImGui::GetCursorScreenPos();
    for (int i = 0; i < nc; ++i) {
        Camara& c = *todas[i];
        const bool ref = EsRef(c.id), pl = !c.play.empty(), on = cam == c.id, cad = !ref && m.cams.size() > 1;
        const ImVec2 p = o + ImVec2((i % porFila) * (cada + P(6)), (i / porFila) * P(50)), z(cada, P(44));
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(p);
        ImGui::SetNextItemAllowOverlap();
        if (ImGui::InvisibleButton("cam", z)) { cam = c.id; nodo = -1; }
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(on ? ref ? 0x55407a : pl ? 0x2f6b46 : kAzul : kCaja), P(6));
        d->PushClipRect(p, p + z - ImVec2(P(cad ? 26.f : 5.f), 0), true);
        { Fuente f(13, true); d->AddText(p + ImVec2(P(9), P(6)), C(on ? 0xffffff : kTexto), (ref ? NombreDe(c.id) : pl ? m.pr.NombreDe(c.play) : (nc > 3 ? std::string() : std::string("Directo ")) + c.L()).c_str()); }
        { Fuente f(11); d->AddText(p + ImVec2(P(9), P(24)), C(ref ? 0xdccbf5 : pl ? 0xc6ecd2 : c.privado ? kAmbar : 0xc4c9ce), (ref ? m.pr.NombreDe(c.play) : pl ? "Playback" : c.privado ? "En privado" : c.look.nombre).c_str()); }
        d->PopClipRect();
        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { cam = c.id; menu = ref ? "refs" : pl ? "clip" : "live"; menuId = pl && !ref ? c.play : std::string(1, c.id); if (ref) refSel = menuId; else if (pl) sel.clear(); abreMenu = true; }
        Tip("Clic derecho para más opciones");
        if (cad) {  // enlazada: el color de todas las que lleven la cadena se mueve a la vez
            const ImVec2 q = p + ImVec2(cada - P(26), 0);
            ImGui::SetCursorScreenPos(q);
            if (ImGui::InvisibleButton("cadena", ImVec2(P(26), P(24)))) c.unida = !c.unida;
            const bool e = ImGui::IsItemHovered();
            if (c.unida) d->AddRectFilled(q + ImVec2(P(3), P(5)), q + ImVec2(P(24), P(19)), C(kAmbar), P(4));
            Cadena(q + ImVec2(P(13.5f), P(12)), C(c.unida ? 0x1c1e20 : e ? 0xffffff : 0x8d949a));
            Tip(c.unida ? "Enlazada: lo que toques en una cámara enlazada se mueve igual en las demás, y cada una conserva su diferencia. Pulsa para soltarla" : "Enlazar: pon la cadena en las cámaras que quieras etalonar a la vez");
        }
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, nf * P(50) - P(6)));
    if (!m.Busca(cam)) cam = m.cams[0].id;
    Camara& c = m.Cam(cam);
    Bot b;
    const auto unidas = m.Unidas(c);
    if (!unidas.empty()) {
        std::string n(1, c.L());
        for (const Camara* q : unidas) n += std::string(" + ") + q->L();
        Txt("Etalonas " + n + " a la vez", kAmbar, 11);
    }
    if (c.play.empty()) {  // privado: se activa y, al volver a pulsar, se envía lo que se haya cambiado
        const bool cambiado = Pendiente(c);
        b.h = 32;
        b.r = 6;
        b.negrita = true;
        b.w = cambiado ? w / S - 96 : -1;
        b.fondo = c.privado ? 0x3d3214 : kCaja;
        b.borde = c.privado ? 0xd9a93a : 0x3a3e42;
        b.texto = c.privado ? kAmbar : kTexto;
        b.tip = "Ves tus pruebas en tu monitor y la LUT box sigue con el look enviado. Al volver a pulsar, se envía lo que hayas cambiado";
        if (Boton(cambiado ? "Privado · pulsa para enviar" : "Privado", b)) PonPrivado(c);
        if (cambiado) {
            ImGui::SameLine();
            Bot q;
            q.h = 32;
            q.w = -1;
            q.r = 6;
            q.tip = "Vuelve al look enviado y sigue en privado";
            if (Boton("Descartar", q)) Descarta(c);
        }
        b = Bot();
    } else {
        const bool sucio = Pendiente(c);
        if (!EsRef(c.id)) {  // aquí mismo, donde en directo está «Privado»
            b.h = 32;
            b.r = 6;
            b.w = -1;
            b.negrita = true;
            b.fondo = kAcento;
            b.texto = 0x0b1420;
            b.tip = ConAtajo("Deja el playback", "directo");
            if (Boton("Volver a directo", b)) { m.VuelveADirecto(); nodo = -1; ImGui::PopStyleVar(); ImGui::EndChild(); return; }
            b = Bot();
        }
        if (sucio) {
            Tarjeta t("sucio", 0x24303d, 8);
            TxtFila("Look sin guardar", kTexto, 12, false, 26);
            ImGui::SameLine();
            b.h = 26;
            b.margen = 9;
            b.fondo = kCampo2;
            Derecha(P(202));
            if (Boton("Descartar", b)) Descarta(c);
            ImGui::SameLine();
            b.fondo = kAzul;
            b.texto = 0xffffff;
            b.w = -1;
            if (Boton(unidas.empty() ? "Guardar en el clip" : "Guardar en los clips", b)) GuardaEnClip(c);
        }
        b = Bot();
    }
    const int v = Segmentos("vista", {"Con look", "Sin CDL", "Limpio"}, c.vista, {"Pipeline entero. Solo cambia tu monitor: la LUT box sigue igual", "Solo el paso a Rec 709 o el LUT. Solo cambia tu monitor", "La señal de la cámara en log. Solo cambia tu monitor"});
    if (v >= 0) c.vista = v;
    Look l = m.LookDe(c);
    const Look antes = l;
    bool cambia = false;
    ImGui::BeginGroup();
    Rotulo("Pipeline", "Se guarda con cada clip. Al cargarlo vuelve con el pipeline con el que se grabó");
    const std::vector<std::string> pp = {"ACES 2.0", "ACES 1.3", "Sin ACES · CDL y LUT"};
    const int p = Desplegable("pipe", pp[(int)l.p], pp, 0);
    ImGui::EndGroup();
    if (p >= 0 && p != (int)l.p) { PonPipeline(l, (Pipe)p); nodo = -1; cambia = true; }
    bool tocado = false;
    for (const auto& n : l.nodos) tocado = tocado || (n.t == Nodo::Cdl && !n.g.Cero());
    if (tocado && l.Aces() != l.cdlEnAces) {
        Tarjeta t("ojo", 0x33301f, 8);
        Parrafo(std::string("Este CDL se hizo en ") + (l.cdlEnAces ? "ACEScct" : "log") + ". Con el pipeline nuevo no se verá igual.", kAmbar);
        b = Bot();
        b.fondo = 0x4a4426;
        b.texto = kAmbar;
        b.h = 24;
        b.margen = 8;
        if (Boton("Poner el CDL a cero", b)) { for (auto& n : l.nodos) if (n.t == Nodo::Cdl) n.g = Mandos(); l.cdlEnAces = l.Aces(); cambia = true; }
    } else if (!tocado) l.cdlEnAces = l.Aces();
    if (std::find(l.salidas.begin(), l.salidas.end(), rama) == l.salidas.end()) rama = l.salidas[0];
    PanelNodos(l, cambia);
    PanelNodoElegido(l, cambia);
    if (cambia) { const std::string no = m.Reparte(c, antes, l); if (!no.empty()) Avisa(no); }
    if (c.play.empty() && !EsRef(c.id)) if (const Aparato* a = m.PorRed(c); a && !a->ip.empty()) MandosDeCamara(c);
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

// Lo que se mueve aquí cambia la cámara de verdad: por eso hay que activarlo
void Interfaz::MandosDeCamara(Camara& c) {
    const EstadoRed& e = c.er;
    struct Id { Id() { ImGui::PushID("camara"); } ~Id() { ImGui::PopID(); } } id;
    auto Decimal = [](double v, int dec) { std::string s = ConComa(v, dec); if (dec) { while (s.back() == '0') s.pop_back(); if (s.back() == ',') s.pop_back(); } return s; };
    ImDrawList* d = ImGui::GetWindowDrawList();
    Hueco(1, 2);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    d->AddLine(p, p + ImVec2(ImGui::GetContentRegionAvail().x, 0), C(kLinea));
    Hueco(1, 1);
    TxtFila(std::string("Cámara ") + c.L(), kTexto, 13, true, 26);
    ImGui::SameLine();
    const float bw = 116;
    TxtCorto(!e.dentro ? e.nota : e.dato.rec == 1 ? "grabando" : "conectada", ImGui::GetContentRegionAvail().x - P(e.dentro || (m.PorRed(c) && m.PorRed(c)->suelta) ? bw + 8 : 0), e.dentro ? e.dato.rec == 1 ? 0xff6b5c : 0x6fd38f : kAmbar, 11, false, 26);
    if (!e.dentro) { c.mandos = false; if (Aparato* a = m.PorRed(c); a && a->suelta) { Derecha(P(bw)); SueltaCamara(c, *a, bw, 26); } return; }
    Derecha(P(bw));
    Bot b;
    b.h = 26;
    b.w = bw;
    b.pt = 12;
    b.fondo = c.mandos ? 0x3d3214 : kCampo2;
    b.borde = c.mandos ? 0xd9a93a : 0x3a3e42;
    b.texto = c.mandos ? kAmbar : kTexto;
    b.tip = "Lo que se mueva aquí cambia la cámara de verdad";
    if (Boton(c.mandos ? "Mandos activos" : "Activar mandos", b)) c.mandos = !c.mandos;
    ImGui::BeginDisabled(!c.mandos);
    struct { EstadoRed::Que q; const char *n, *id, *tip; } campos[] = {{EstadoRed::Ei, "EI", "cei", "Se pone también en la entrada, para el False Color"}, {EstadoRed::Nd, "ND", "cnd", "Los filtros internos de la cámara"},
                                                                       {EstadoRed::Obt, "Obturador", "cob", "Grabando no se puede cambiar"}, {EstadoRed::Fps, "FPS", "cfp", "Los del sensor. Grabando no se pueden cambiar"}};
    auto escribe = [&](EstadoRed::Que q, double v) { return q == EstadoRed::Nd ? v < .05 ? std::string("Clear") : Decimal(v, 2) : q == EstadoRed::Obt ? Decimal(v, 1) + "°" : Decimal(v, q == EstadoRed::Fps ? 3 : 0); };
    const float an = std::floor((ImGui::GetContentRegionAvail().x / S - 18) / 4);
    bool alguno = false;
    for (const auto& f : campos) {
        const MandoRed& x = e.m[f.q];
        if (!x.hay) continue;
        if (alguno) ImGui::SameLine();
        alguno = true;
        std::vector<std::string> op;
        for (double v : x.op) op.push_back(escribe(f.q, v));
        ImGui::BeginGroup();
        ImGui::BeginDisabled(!x.escribe);
        Rotulo(f.n, f.tip);
        const int r = Desplegable(f.id, x.texto.empty() ? escribe(f.q, x.v) : x.texto, op, an, 28, kCampo, nullptr, 12);
        ImGui::EndDisabled();
        ImGui::EndGroup();
        if (r >= 0 && r < (int)x.op.size()) m.PonMando(c, f.q, x.op[r]);
    }
    const MandoRed &wb = e.m[EstadoRed::Wb], &ti = e.m[EstadoRed::Tinte];
    if (wb.hay && wb.max > wb.min) {
        double v = wb.v;
        if (BarraFila("Blanco", v, wb.min, wb.max, 5600, std::to_string(std::lround(v)) + " K", "El balance de blancos de la cámara, no el del look")) m.PonMando(c, EstadoRed::Wb, std::round(v / 50) * 50);
    }
    if (ti.hay && ti.max > ti.min) {
        double v = ti.v;
        const bool fino = ti.max < 10;  // la FX3 va de −9 a 9, de cuarto en cuarto
        if (BarraFila("Tinte", v, ti.min, ti.max, 0, (v > 0 ? "+" : "") + Decimal(v, fino ? 2 : 0), "El tinte de la cámara, no el del look")) m.PonMando(c, EstadoRed::Tinte, fino ? std::round(v * 4) / 4 : std::round(v));
    }
    ImGui::EndDisabled();
}

void Interfaz::PanelNodos(Look& l, bool& cambia) {
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(4), P(3)));
    TxtCorto("Nodos · " + l.nombre, ImGui::GetContentRegionAvail().x - P(90), kGris, 11, false, 24);
    Derecha(P(78));
    const int a = Desplegable("mas", "+ Nodo", {"CDL", "Curvas de hue", "Curvas RGB", "LUT 3D"}, 78, 24, kCampo2, "Añadir nodo", 12);
    if (a >= 0) { const Nodo t[] = {Nodo::Cdl, Nodo::Hue, Nodo::Curvas, Nodo::Lut}; nodo = AnadeNodo(l, t[a]); cambia = true; }
    // salidas del look
    std::string quitaS;
    for (const auto& s : l.salidas) {
        ImGui::PushID(s.c_str());
        const bool on = l.salidas.size() > 1 && s == rama;
        Bot b;
        b.fondo = kAzul;
        b.transparente = !on;
        b.texto = on ? 0xffffff : 0xb4babf;
        b.h = 24;
        b.pt = 12;
        b.margen = 7;
        b.r = 5;
        if (Boton(SalidaCorta(NodoDeSalida(l, s)).c_str(), b)) { rama = s; nodo = -1; }
        if (on) { ImGui::SameLine(0, 0); if (Equis("q", "Quitar salida", 20, 24)) quitaS = s; }
        ImGui::SameLine();
        ImGui::PopID();
    }
    Bot bs;
    bs.fondo = kCampo2;
    bs.h = 24;
    bs.pt = 12;
    bs.margen = 8;
    bs.tip = "Otra salida, por ejemplo HDR. Comparte los nodos, y cada nodo puede ir en todas o solo en una";
    const char* tm = l.salidas.size() > 1 ? "+" : "+ Salida";
    Derecha(ImGui::CalcTextSize(tm).x + P(16));
    if (l.salidas.size() < 4 && Boton(tm, bs)) { rama = AnadeSalida(l); nodo = (int)l.nodos.size() - 1; cambia = true; }
    if (l.salidas.size() >= 4) ImGui::NewLine();
    if (!quitaS.empty()) { QuitaSalida(l, quitaS); rama = l.salidas[0]; nodo = -1; cambia = true; }

    auto primero = [&] { for (int i : Secuencia(l, rama)) if (l.nodos[i].t == Nodo::Cdl) return i; return 0; };
    if (nodo < 0 || nodo >= (int)l.nodos.size() || (!l.nodos[nodo].salida.empty() && l.nodos[nodo].salida != rama)) nodo = primero();
    const auto dest = Destinos(l, rama);
    const int vista_ = m.Cam(cam).vista, pri = primero();
    int de = -1, aa = -1, quita = -1;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, P(2)));
    for (int i : Secuencia(l, rama)) {
        const NodoColor& n = l.nodos[i];
        ImGui::PushID("nodo");
        ImGui::PushID(i);
        const bool fija = n.t == Nodo::Idt || n.EsSalida() || i == pri;
        const bool apagado = vista_ == 2 || (vista_ == 1 && (n.t == Nodo::Cdl || n.t == Nodo::Hue || n.t == Nodo::Curvas));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, apagado || n.Apagado() ? .35f : 1.f);
        const float al = ImGui::GetStyle().Alpha;
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(28));
        ImGui::SetNextItemAllowOverlap();
        if (ImGui::InvisibleButton("n", z)) nodo = i;
        const bool enc = ImGui::IsItemHovered();
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(i == nodo ? kSel : enc ? 0x2d3135 : kCaja, al), P(4));
        if (n.t != Nodo::Idt && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("nodo", &i, sizeof(i)); ImGui::EndDragDropSource(); }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("nodo")) { de = *(const int*)pl->Data; aa = i; }
            ImGui::EndDragDropTarget();
        }
        if (enc && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { nodo = i; menu = "nodo"; menuId = std::to_string(i); abreMenu = true; }
        Tip(n.Fijo() ? "Arrastra para cambiar el orden" : "Arrastra para cambiar el orden. Clic derecho: copiarlo, para pegarlo en varios clips");
        const char* tipos[] = {"IDT", "CDL", "HUE", "CRV", "LUT", "ODT"};
        std::string nom = n.t == Nodo::Hue ? "Curvas de hue" : n.t == Nodo::Curvas ? "Curvas RGB" : n.nombre;
        if (n.t == Nodo::Odt) nom = n.nombre.substr(n.nombre.find(" · ") + 4);
        if (n.t == Nodo::Lut && n.nombre.empty()) nom = "Elige un LUT";
        const char* nota[] = {"", "CDL", "AMF", "solo LUT"};
        const unsigned cn[] = {kGris, kAzulClaro, 0xa8e0b4, kGris};
        const char* tn[] = {"", "Viaja en el CDL del clip, junto con los demás CDL", "No va en el CDL. Viaja en el AMF y en el LUT", "Solo para el vivo y el LUT exportado"};
        const bool hayCurva = std::any_of(n.c.begin(), n.c.end(), [](const auto& q) { return !CurvaNeutra(q.first, q.second); });
        const bool rest = n.t == Nodo::Cdl || n.t == Nodo::Hue || n.t == Nodo::Curvas || (n.t == Nodo::Lut && !n.principal), tocado = n.t == Nodo::Cdl ? !n.g.Cero() : n.t == Nodo::Lut ? !n.nombre.empty() : hayCurva;
        float x = p.x + z.x - (fija ? P(8) : P(26)) - (rest ? P(22) : 0);
        {
            Fuente f(11);
            const char* t = nota[(int)dest[i]];
            const float tw = ImGui::CalcTextSize(t).x;
            d->AddText(ImVec2(x - tw, p.y + (z.y - ImGui::GetFontSize()) / 2), C(cn[(int)dest[i]], al), t);
            if (*t && enc && ImGui::GetIO().MousePos.x > x - tw - P(4)) Tip(tn[(int)dest[i]]);
            x -= tw + P(6);
        }
        if (l.salidas.size() > 1 && !n.salida.empty() && !n.EsSalida()) {
            Fuente f(10, true);
            const std::string t = SalidaCorta(NodoDeSalida(l, n.salida)).substr(0, 3);
            const float tw = ImGui::CalcTextSize(t.c_str()).x;
            d->AddRectFilled(ImVec2(x - tw - P(10), p.y + P(7)), ImVec2(x, p.y + P(21)), C(0x4a3d24, al), P(3));
            d->AddText(ImVec2(x - tw - P(5), p.y + P(8)), C(kAmbar, al), t.c_str());
            x -= tw + P(16);
        }
        {
            Fuente f(10, true);
            d->AddText(ImVec2(p.x + P(24), p.y + (z.y - ImGui::GetFontSize()) / 2), C(0xc4c9ce, al), tipos[(int)n.t]);
        }
        const ImVec2 t = ImGui::CalcTextSize(nom.c_str());
        ImGui::RenderTextEllipsis(d, ImVec2(p.x + P(56), std::floor(p.y + (z.y - t.y) / 2)), ImVec2(x, p.y + z.y), x, nom.c_str(), nullptr, &t);
        if (!n.Fijo()) {  // el punto apaga y enciende el nodo
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.f);
            ImGui::SetCursorScreenPos(p);
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::InvisibleButton("on", ImVec2(P(22), z.y))) { l.nodos[i].apagado = !l.nodos[i].apagado; cambia = true; }
            const ImVec2 o = p + ImVec2(P(12), z.y / 2);
            const unsigned co = ImGui::IsItemHovered() ? 0xffffff : 0x8d949a;
            if (n.apagado) d->AddCircle(o, P(3.5f), C(co), 12, P(1.3f));
            else d->AddCircleFilled(o, P(3.5f), C(ImGui::IsItemHovered() ? 0xffffff : 0x5b9be6), 12);
            Tip(n.apagado ? "Encender este nodo" : ConAtajo("Apagar este nodo: ni se ve ni se exporta, y no se pierde lo que lleva", "nodo"));
            ImGui::PopStyleVar();
        }
        if (rest) {
            ImGui::SetCursorScreenPos(ImVec2(p.x + z.x - P(fija ? 26.f : 46.f), p.y));
            if (Restablece("r", n.t == Nodo::Lut ? "Quitar el LUT de este nodo" : "Restablecer este nodo", tocado, 22, 28)) {
                NodoColor& q = l.nodos[i];
                q.g = Mandos();
                q.c.clear();
                if (q.t == Nodo::Lut) q.nombre.clear();
                cambia = true;
            }
        }
        if (!fija) { ImGui::SetCursorScreenPos(ImVec2(p.x + z.x - P(24), p.y)); if (Equis("q", "Quitar nodo", 24, 28)) quita = i; }
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(z);
        ImGui::PopStyleVar();
        ImGui::PopID();
        ImGui::PopID();
    }
    ImGui::PopStyleVar(2);
    if (de >= 0 && de != aa) { nodo = MueveNodo(l, rama, de, aa); cambia = true; }
    if (quita >= 0) { l.nodos.erase(l.nodos.begin() + quita); nodo = -1; cambia = true; for (int i = 0; i < (int)l.nodos.size(); ++i) if (l.nodos[i].t == Nodo::Cdl) { nodo = i; break; } }
}

void Interfaz::PanelNodoElegido(Look& l, bool& cambia) {
    if (nodo < 0 || nodo >= (int)l.nodos.size()) return;
    if (l.salidas.size() > 1 && l.nodos[nodo].t != Nodo::Idt && !l.nodos[nodo].EsSalida()) {
        ImGui::BeginGroup();
        Rotulo("Este nodo va en");
        std::vector<std::string> op = {l.salidas.size() > 2 ? "Todas" : "Las dos"};
        int s = 0;
        for (int i = 0; i < (int)l.salidas.size(); ++i) {
            op.push_back("Solo " + SalidaCorta(NodoDeSalida(l, l.salidas[i])).substr(0, SalidaCorta(NodoDeSalida(l, l.salidas[i])).find(" · ")));
            if (l.nodos[nodo].salida == l.salidas[i]) s = i + 1;
        }
        const int r = Segmentos("va", op, s, {}, 26);
        ImGui::EndGroup();
        if (r >= 0) { const std::string a = r ? l.salidas[r - 1] : ""; nodo = NodoEnSalida(l, nodo, a, rama); if (r) rama = a; cambia = true; }
    }
    NodoColor& n = l.nodos[nodo];
    const auto dest = Destinos(l, rama);
    if (n.t == Nodo::Idt) {
        Rotulo("IDT · de qué cámara viene");
        const int r = Desplegable("idt", n.nombre, kIdt, 0);
        if (r >= 0) { n.nombre = kIdt[r]; cambia = true; }
        Parrafo("Sale de la cámara elegida en la entrada. Aquí se puede cambiar a mano.");
        if (l.p == Pipe::Aces13)
            cambia |= Casilla("gama", "Comprimir la gama", l.gama, "La compresión de gama de referencia de ACES 1.3: recupera el detalle en luces muy saturadas, como neones y LED azules. Va dentro del AMF. Con un CDL suelto hay que activarla también en el proyecto de DaVinci");
    } else if (n.t == Nodo::Odt) {
        Rotulo("ODT · para qué pantalla");
        std::vector<std::string> op = {"#ACES 2.0"}, id = {""};
        for (const auto* v : {&kOdt2, &kOdt1}) {
            if (v == &kOdt1) { op.push_back("#ACES 1.3"); id.push_back(""); }
            for (const auto& x : *v) { op.push_back(x.substr(x.find(" · ") + 4)); id.push_back(x); }
        }
        const int r = Desplegable("odt", n.nombre.substr(n.nombre.find(" · ") + 4), op, 0);
        if (r >= 0 && !id[r].empty()) {
            const Pipe p = id[r][0] == '2' ? Pipe::Aces2 : Pipe::Aces13;
            if (p != l.p) PonPipeline(l, p);
            for (auto& q : l.nodos) if (q.t == Nodo::Odt && q.salida == rama) q.nombre = id[r];
            cambia = true;
        }
        if (l.nodos[nodo].nombre.find("HDR") != std::string::npos) Parrafo("Salida HDR: el monitor tiene que estar en ese modo. En la pantalla del ordenador se ve apagada.", kAmbar);
    } else if (n.t == Nodo::Lut) {
        Rotulo("LUT 3D de este nodo");
        Bot b;
        b.h = 30;
        b.fondo = kAzul;
        b.texto = 0xffffff;
        b.w = 104;
        b.margen = 8;
        b.tip = "Abre el buscador de archivos. También puedes arrastrar un .cube a la ventana";
        const float wn = ImGui::GetContentRegionAvail().x - P(110);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, p + ImVec2(wn, P(30)), C(kCampo), P(4));
        ImGui::SetCursorScreenPos(p + ImVec2(P(8), 0));
        TxtCorto(n.nombre.empty() ? "Ninguno" : n.nombre, wn - P(14), n.nombre.empty() ? kGris : kTexto, 13, false, 30);
        Tip(n.nombre.c_str());
        ImGui::SetCursorScreenPos(p + ImVec2(wn + P(6), 0));
        if (Boton("Buscar LUT…", b)) {
            plat::PideArchivo("Buscar un LUT 3D", "LUT 3D", "cube", [this, id = cam, clip = m.Cam(cam).play, i = nodo](const std::string& f) {
                std::string nom, err;
                if (!m.CargaCube(f, nom, err)) { m.error = "No se puede cargar el LUT: " + err; return; }
                m.error.clear();
                Camara& c = m.Cam(id);
                const Look a = m.LookDe(c);
                if (c.id != id || c.play != clip || i < 0 || i >= (int)a.nodos.size() || a.nodos[i].t != Nodo::Lut) { Avisa("LUT cargado: " + nom + ". Está en «Ya cargados»"); return; }
                Look l = a;
                l.nodos[i].nombre = nom;
                const std::string no = m.Reparte(c, a, l);
                if (!no.empty()) Avisa(no);
            });
        }
        Rotulo("Ya cargados");
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, P(2)));
        for (const auto& x : m.Luts()) {
            Bot q;
            q.w = -1;
            q.h = 27;
            q.pt = 12;
            q.izquierda = true;
            q.margen = 8;
            q.fondo = x == n.nombre ? kSel : kCaja;
            if (Boton((x + "##lut").c_str(), q)) { n.nombre = x; cambia = true; }
        }
        ImGui::PopStyleVar();
        if (!n.nombre.empty() && m.LutId(n.nombre) < 0) Parrafo("Este LUT no está cargado: la imagen sale sin él.", kAmbar);
        const auto sq = Secuencia(l, rama);
        bool antes = false;
        for (int i : sq) { if (i == nodo) { antes = true; break; } if (l.nodos[i].EsSalida()) break; }
        if (!n.principal && l.Aces()) Parrafo(antes ? "Va antes de la ODT: el LUT tiene que estar hecho para ACEScct." : "Va después de la ODT: recibe la imagen ya convertida para la pantalla.");
    } else if (n.t == Nodo::Hue || n.t == Nodo::Curvas) {
        const bool hue = n.t == Nodo::Hue;
        const std::vector<std::string> ids = hue ? std::vector<std::string>{"hh", "hs", "hl", "ls", "ss"} : std::vector<std::string>{"m", "r", "g", "b"};
        const std::vector<std::string> nom = hue ? std::vector<std::string>{"Hue vs Hue", "Hue vs Sat", "Hue vs Lum", "Lum vs Sat", "Sat vs Sat"} : std::vector<std::string>{"RGB", "R", "G", "B"};
        std::string& cu = hue ? curHue : curRgb;
        const int k = (int)(std::find(ids.begin(), ids.end(), cu) - ids.begin());
        const int r = Desplegable("curva", nom[k], nom, ImGui::GetContentRegionAvail().x / S - 72);
        if (r >= 0) cu = ids[r];
        ImGui::SameLine();
        std::vector<double> v = n.c.count(cu) ? n.c[cu] : std::vector<double>();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + P(20));
        if (Restablece("cr", "Restablecer esta curva", !CurvaNeutra(cu, v), 28, 30)) { n.c.erase(cu); v.clear(); cambia = true; }
        if (EditorCurva(cu, v)) { if (v.empty()) n.c.erase(cu); else n.c[cu] = v; cambia = true; }
        const std::map<std::string, const char*> que = {{"hh", "Cambia un color por otro: arriba y abajo giran el tono, hasta 60°."}, {"hs", "Satura o desatura solo ese color."}, {"hl", "Sube o baja la luz de ese color. Los grises no se mueven."},
            {"ls", "Saturación según la luz: a la izquierda, las sombras."}, {"ss", "Saturación según lo saturado que ya esté."}, {"m", "Los tres canales a la vez."}, {"r", "Solo el rojo."}, {"g", "Solo el verde."}, {"b", "Solo el azul."}};
        Parrafo(std::string(que.at(cu)) + " Clic en la curva: punto nuevo. Doble clic en un punto: quitarlo.", kGris2, 11);
    } else {
        Mandos& g = n.g;
        const bool era = g.Cero();
        bool c = false;
        {
            const bool sop = m.mesas.sop;
            double rv[3][3];
            Ruedas(g, sop, rv);
            bool cr = false;
            struct R : Rueda { double* v; } rs[] = {{RuedaDe(sop, 0), rv[0]}, {RuedaDe(sop, 1), rv[1]}, {RuedaDe(sop, 2), rv[2]}};
            const float w = ImGui::GetContentRegionAvail().x, cada = P(92), paso = (w - cada) / 2;
            const ImVec2 o = ImGui::GetCursorScreenPos();
            for (int i = 0; i < 3; ++i) {
                R& q = rs[i];
                ImGui::PushID(q.n);
                const ImVec2 p = o + ImVec2(i * paso, P(24)), cn = p + ImVec2(cada / 2, P(42));
                ImGui::SetCursorScreenPos(p + ImVec2(P(4), 0));
                ImGui::InvisibleButton("rueda", ImVec2(P(84), P(84)));
                const double md = (q.v[0] + q.v[1] + q.v[2]) / 3;
                // La bola reparte entre canales sin mover la media
                if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 0)) {
                    const ImVec2 dd = ImGui::GetIO().MouseDelta;
                    const double fino = (ImGui::GetIO().KeyShift ? .1 : .35) / S / 31;
                    MueveBola(q.v, q, dd.x * fino, -dd.y * fino);
                    cr = cr || dd.x != 0 || dd.y != 0;
                }
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { for (int k = 0; k < 3; ++k) q.v[k] = md; cr = true; }
                Tip("Arrastra la bola; con Mayúsculas, más fino. Doble clic: sin color");
                ImDrawList* d = ImGui::GetWindowDrawList();
                const int seg = 48;
                for (int s = 0; s < seg; ++s) {
                    const float giro = (float)AnguloCanal(0), a0 = -s * 6.2831853f / seg - giro, a1 = -(s + 1.35f) * 6.2831853f / seg - giro;
                    float cr, cg, cb;
                    ImGui::ColorConvertHSVtoRGB((float)s / seg, .62f, .84f, cr, cg, cb);
                    d->PathArcTo(cn, P(39), a0, a1, 3);
                    d->PathStroke(ImGui::GetColorU32(ImVec4(cr, cg, cb, 1)), 0, P(6));
                }
                double bx, by;
                PosBola(q.v, q, bx, by);
                bx *= 31;
                by *= -31;
                const double lg = std::hypot(bx, by);
                if (lg > 31) { bx *= 31 / lg; by *= 31 / lg; }
                d->AddLine(cn - ImVec2(P(5), 0), cn + ImVec2(P(5), 0), C(0x3a3e42));
                d->AddLine(cn - ImVec2(0, P(5)), cn + ImVec2(0, P(5)), C(0x3a3e42));
                d->AddCircleFilled(cn + ImVec2(P((float)bx), P((float)by)), P(4.5f), C(kTexto), 20);
                {
                    Fuente f(12, true);
                    const float tw = ImGui::CalcTextSize(q.n).x;
                    d->AddText(ImVec2(cn.x - tw / 2 - P(8), p.y - P(20)), C(kTexto), q.n);
                    ImGui::SetCursorScreenPos(ImVec2(cn.x + tw / 2 - P(6), p.y - P(24)));
                }
                if (Restablece("r", "Restablecer", q.v[0] != q.cero || q.v[1] != q.cero || q.v[2] != q.cero, 22, 22)) { for (int k = 0; k < 3; ++k) q.v[k] = q.cero; cr = true; }
                ImGui::SetCursorScreenPos(p + ImVec2(P(2), P(90)));
                double x = md;
                if (BarraSola("aro", x, q.min, q.max, P(88))) { for (int k = 0; k < 3; ++k) q.v[k] += x - md; cr = true; }
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { for (int k = 0; k < 3; ++k) q.v[k] = q.cero; cr = true; }
                Tip("Los tres canales a la vez. Doble clic para volver a cero");
                {
                    Fuente f(11);
                    const std::string t = ConComa(q.v[0], 2) + " " + ConComa(q.v[1], 2) + " " + ConComa(q.v[2], 2);
                    d->AddText(ImVec2(cn.x - ImGui::CalcTextSize(t.c_str()).x / 2, p.y + P(110)), C(kGris), t.c_str());
                }
                ImGui::PopID();
            }
            if (cr) { PonRuedas(g, sop, rv); c = true; }
            ImGui::SetCursorScreenPos(o);
            ImGui::Dummy(ImVec2(w, P(150)));
        }
        {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(2)));
            auto sg = [](double x) { return (x > .004 ? "+" : "") + ConComa(x, 2); };
            c |= BarraFila("Exposición", g.exp, -3, 3, 0, sg(g.exp), "En stops. Doble clic para volver a cero");
            c |= BarraFila("Contraste", g.con, .5, 1.5, 1, ConComa(g.con, 2), "Gira sobre el gris medio");
            c |= BarraFila("Temperatura", g.temp, -1, 1, 0, sg(g.temp), "Frío a la izquierda, cálido a la derecha");
            c |= BarraFila("Tinte", g.tinte, -1, 1, 0, sg(g.tinte), "Verde a la izquierda, magenta a la derecha");
            c |= BarraFila("Saturación", g.sat, 0, 2, 1, ConComa(g.sat, 2), "Va aparte en el CDL");
            ImGui::PopStyleVar();
        }
        if (c) { cambia = true; if (era) l.cdlEnAces = l.Aces(); }
    }
    // el CDL que se exporta
    const Cdl k = CdlDelClip(l, rama);
    const int cuantos = (int)std::count(dest.begin(), dest.end(), Destino::Cdl);
    Tarjeta t("sop", kBarra, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(3)));
    std::string ti = "CDL del clip";
    if (cuantos > 1) ti += (NumCdls(l) > 1 ? " en " + SalidaCorta(NodoDeSalida(l, rama)).substr(0, 3) : "") + " · " + std::to_string(cuantos) + " nodos en uno";
    Txt(ti, kGris, 11);
    Tip("Lo que se exporta como CDL de este clip");
    const std::string s = "Sat " + ConComa(k.sat, 3);
    { Fuente f(11); Derecha(ImGui::CalcTextSize(s.c_str()).x); }
    Txt(s, kTexto, 11);
    const char* fn[] = {"Slope", "Offset", "Power"};
    const double* fv[] = {k.s, k.o, k.p};
    const float x0 = ImGui::GetCursorPosX(), col = (ImGui::GetContentRegionAvail().x - P(54)) / 3;
    for (int i = 0; i < 3; ++i) {
        Txt(fn[i], kGris, 11);
        for (int j = 0; j < 3; ++j) { ImGui::SameLine(x0 + P(54) + j * col); Txt(ConComa(fv[i][j], 3), kTexto, 11); }
    }
    if (l.nodos[nodo].t == Nodo::Cdl && dest[nodo] != Destino::Cdl) Parrafo("Este nodo está detrás de una curva o un LUT y no entra en el CDL.", kAmbar, 11);
    ImGui::PopStyleVar();
}

// ------------------------------------------------------------------ menús y ventanas
void Interfaz::Exporta(const std::vector<std::string>& v, const std::string& t) {
    expClips = v;
    expTitulo = t;
    if (op.carpeta.empty()) op.carpeta = carpeta::En("Exportar");
    m.hayOcf = false;  // puede haber tarjetas nuevas descargadas
    exportando = true;
}
void Interfaz::PegaLook(const std::vector<std::string>& v) {
    for (const auto& x : v) m.PonLookClip(x, m.portapapeles);
}

void Interfaz::PegaNodoAqui() {
    Camara& c = m.Cam(cam);
    const Look antes = m.LookDe(c);
    Look l = antes;
    int i = nodo;
    const Pegado p = PegaNodo(l, m.nodoCopiado, &i);
    if (p == Pegado::SinSalida) { Avisa("Aquí no hay salida " + m.nodoCopiado.clase + ", y ese nodo solo va en ella"); return; }
    nodo = i;
    if (p == Pegado::Estaba) { Avisa("Ese nodo ya está"); return; }
    const std::string no = m.Reparte(c, antes, l);
    if (!no.empty()) Avisa(no);
}

void Interfaz::Menus() {
    if (abreMenu) { ImGui::OpenPopup("menu"); abreMenu = false; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(5), P(5)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    if (ImGui::BeginPopup("menu")) {
        auto titulo = [](const std::string& t) { Hueco(1, 4); ImGui::Indent(P(9)); TxtCorto(t, P(220), kGris, 11); ImGui::Unindent(P(9)); Hueco(1, 4); };
        const char* cargar = "Cargar CDL, ALE, EDL o AMF…";
        auto quitaAmf = [&](const std::vector<std::string>& l) {
            int n = 0;
            for (const auto& r : m.AmfDe(l)) n += r.compare(r.size() - 4, 4, ".amf") == 0;
            if (n && Item(("Quitar " + std::to_string(n) + " AMF de " + (n == 1 ? "su original" : "los originales")).c_str(), true, "Borra solo los .amf y .clf que copió este programa junto a los originales de cámara")) m.QuitaAmf(l);
        };
        auto pegaNodo = [&](const std::vector<std::string>& l) {  // el nodo copiado, en estos clips
            if (!m.nodoCopiado.hay || l.empty()) return;
            int estan = 0, otros = 0;
            for (const auto& x : l) { const Look q = m.LookDeClip(x); const int i = NodoCopia(q, m.nodoCopiado.n.copia); estan += i >= 0; otros += i >= 0 && !IgualNodo(q.nodos[i], m.nodoCopiado.n); }
            const std::string n = NombreNodo(m.nodoCopiado.n), en = l.size() == 1 ? "" : " en los " + std::to_string(l.size());
            if (Item(("Pegar nodo" + en).c_str(), estan < (int)l.size(), ("«" + n + "». Se añade a lo que ya lleva cada clip, sin tocar lo demás").c_str())) Avisa(m.PegaNodoEn(l, Motor::Pega));
            if (otros && Item(("Cambiar ese nodo en " + Clips(otros)).c_str(), true, "Ya lo tienen, pero no como lo has copiado ahora: lo deja igual en todos")) Avisa(m.PegaNodoEn(l, Motor::Cambia));
            if (estan && Item(("Quitar ese nodo de " + Clips(estan)).c_str(), true, ("Quita solo «" + n + "»").c_str())) Avisa(m.PegaNodoEn(l, Motor::Quita));
        };
        auto compara = [&](const std::string& clip, char menos) {  // en qué entrada sale la cortinilla con ese clip
            if (Sub s{"Comparar con"}) {
                std::vector<std::pair<char, std::string>> v;
                for (const auto* q : {&m.cams, &m.refs}) for (const auto& c : *q) if (c.id != menos && c.play != clip) v.push_back({c.id, NombreDe(c.id) + (c.play.empty() ? "" : " · " + m.pr.NombreDe(c.play)) + (Comparando(c) && m.Cam(c.con).play == clip ? "  ✓" : "")});
                for (const auto& x : v) if (Item((x.second + "##cc").c_str(), true, "Una cortinilla en esa entrada. Sale en todas las capas que la enseñen")) Compara(x.first, clip);
                if (v.empty()) Item("No hay con qué", false);
            }
        };
        auto exporta = [&](const std::vector<std::string>& l, const std::string& nom, const std::string& cuales) {
            if (Sub s{"Exportar", !l.empty()}) {
                if (Item((cuales + "…##ex").c_str())) Exporta(l, nom);
                size_t n = 0;
                for (const auto& x : l) n += m.pr.Busca(x)->marcas.size();
                if (Item(l.size() == 1 ? "Sus marcas…" : "Las marcas…", n > 0, n ? "Una imagen de cada marca" : "No tienen ninguna marca")) { marcasClips = l; marcasTitulo = nom; marcasOn = true; }
                quitaAmf(l);
            }
        };
        if (menu == "marca") {
            const char g = menuId[0] == '0' ? 0 : menuId[0];
            const double t = atof(menuId.c_str() + 1);
            const Transporte* tr = m.Tr(g);
            int et = -1;
            bool hay = false;
            if (tr) for (const auto& x : m.Marcas(*tr)) if (std::fabs(x.t - t) < m.CuadroDe(*tr) * .6) { et = x.et; hay = true; }
            if (!hay) ImGui::CloseCurrentPopup();
            else {
                titulo("Marca · " + m.TcDe(*tr, t));
                for (int i = 0; i < (int)m.pr.etiquetas.size(); ++i)
                    if (Item(("●  " + m.pr.etiquetas[i].nombre + (et == i ? "  ✓" : "") + "##" + std::to_string(i)).c_str(), true, nullptr, m.pr.etiquetas[i].color)) m.EtiquetaMarca(g, t, i);
                if (Item("Sin etiqueta", et >= 0)) m.EtiquetaMarca(g, t, -1);
                if (Item("Quitar la marca", true, nullptr, 0xff9b90)) m.QuitaMarca(g, t);
            }
        } else if (menu == "refs") {
            std::string r;
            for (char q : refSel) if (m.Busca(q)) r += q;
            if (r.empty()) ImGui::CloseCurrentPopup();
            else {
                const bool uno = r.size() == 1;
                const auto l = ClipsDe(r);
                std::string sucio;
                for (char q : r) if (m.borrador.count(m.Cam(q).play)) sucio += q;
                titulo(uno ? NombreDe(r[0]) + " · " + m.pr.NombreDe(l[0]) : std::to_string(r.size()) + " referencias");
                if (uno) compara(l[0], r[0]);
                else if (Item(("Layout con las " + std::to_string(r.size())).c_str(), true, "Un layout nuevo, con una al lado de otra")) LayoutCon(r);
                if (uno && Item("Copiar look")) { m.portapapeles = m.LookDeClip(l[0]); m.hayPortapapeles = true; }
                if (Item(uno ? "Pegar look" : ("Pegar look en las " + std::to_string(r.size())).c_str(), m.hayPortapapeles, "No pasa a la biblioteca hasta que lo guardes")) PegaLook(l);
                if (m.nodoCopiado.hay) if (Sub s{"Nodo copiado"}) pegaNodo(l);
                if (Item("Reset color", true, "Pone el CDL y las curvas a cero. Deja IDT, LUT y ODT")) for (const auto& x : l) { Look q = m.LookDeClip(x); ResetColor(q); m.PonLookClip(x, q); }
                if (Item(cargar, true, "En estas referencias, sin guardarlo aún en la biblioteca")) CargaColor(l, true);
                if (!sucio.empty()) {
                    if (Item(sucio.size() == 1 ? "Guardar el look en su clip" : ("Guardar el look en " + std::to_string(sucio.size()) + " clips").c_str())) for (char q : sucio) GuardaEnClip(m.Cam(q));
                    if (Item("Descartar los cambios", true, "Vuelve el look que tiene en la biblioteca")) for (char q : sucio) m.borrador.erase(m.Cam(q).play);
                }
                exporta(l, uno ? m.pr.NombreDe(l[0]) : Clips(l.size()), uno ? "El clip" : "Los " + std::to_string(l.size()) + " clips");
                if (Item(uno ? "Quitar la referencia" : ("Quitar las " + std::to_string(r.size())).c_str(), true, "El clip sigue en la biblioteca. Atajo: Supr", 0xff9b90)) { for (char q : r) m.QuitaRef(q); refSel.clear(); if (!m.Busca(cam)) { cam = m.cams[0].id; nodo = -1; } }
            }
        } else if (menu == "nodo") {
            Camara& c = m.Cam(cam);
            const Look l = m.LookDe(c);
            const int i = atoi(menuId.c_str());
            if (i < 0 || i >= (int)l.nodos.size()) ImGui::CloseCurrentPopup();
            else {
                titulo("Nodo · " + NombreNodo(l.nodos[i]));
                if (Item("Copiar nodo", !l.nodos[i].Fijo(), l.nodos[i].Fijo() ? "La IDT y la ODT van con el look entero" : "Después, clic derecho en los clips elegidos o en un grupo: «Pegar nodo»")) { nodo = i; Haz("nodo_copia"); }
                if (m.nodoCopiado.hay && Item("Pegar nodo", NodoCopia(l, m.nodoCopiado.n.copia) < 0, ("«" + NombreNodo(m.nodoCopiado.n) + "», aquí").c_str())) PegaNodoAqui();
                if (Item("Guardar en Looks", !l.nodos[i].Fijo(), "Solo este nodo. Después, con un clic se añade a cualquier look sin cambiar lo demás") && m.GuardaSuelto(l, i)) Avisa("Nodo guardado en Looks: «" + m.pr.sueltos.back().nombre + "»");
            }
        } else if (menu == "live") {
            Camara& c = m.Cam(menuId[0]);
            titulo(std::string("Directo · cámara ") + c.L());
            if (Item("Configurar la entrada…", true, "Toma SDI, cámara, curva y LUT box")) entradaDe = c.id;
            if (Item("Archivo de vídeo…", true, "Hace de señal de cámara, para probar sin tarjeta")) EligeArchivo(c);
            if (Item("Carta de prueba", !c.vivo.ruta.empty())) m.PonEntrada(c, "", false);
            {
                bool suyo = false;
                m.Proximo(c, &suyo);
                m.MiraReel(c);
                if (Item(("Tarjeta nueva · " + ReelMas(c.reel, 1)).c_str(), !suyo, suyo ? "El reel lo dice la cámara" : "Pasa al reel siguiente, y el clip vuelve a C001")) { m.TarjetaNueva(c); Avisa(std::string("Cámara ") + c.L() + ": el próximo clip será " + m.Proximo(c)); }
            }
            if (Item("Copiar look")) { m.portapapeles = c.look; m.hayPortapapeles = true; }
            if (Item("Pegar look", m.hayPortapapeles)) m.PonLookUnidas(c, m.portapapeles);
            if (Item("Guardar en Looks")) { Look l = c.look; l.nombre += " · " + std::string(1, c.L()); m.pr.looks.push_back(l); Avisa("Look guardado en la biblioteca"); }
            if (Item("Reset color", true, "Pone el CDL y las curvas a cero. Deja IDT, LUT y ODT")) { const Look a = c.look; Look l = a; ResetColor(l); m.Reparte(c, a, l); }
        } else if (menu == "clip" && m.pr.Busca(menuId)) {
            const auto l = ALos(menuId);
            const bool uno = l.size() == 1;
            const Clip k = *m.pr.Busca(menuId);
            const Look lk = m.borrador.count(menuId) ? m.borrador[menuId] : k.look;
            const std::string nom = uno ? k.Nombre() : Clips(l.size());
            titulo(nom);
            if (uno) {
                if (Item("Reproducir", !k.sinVideo, k.sinVideo ? "No se grabó su imagen, solo los datos" : "Lo mismo que doble clic en la miniatura")) { m.Reproduce(menuId); VeA(menuId); }
                if (Sub s{"Cargar en", !k.sinVideo}) {
                    std::string rs;
                    for (const auto& q : m.refs) rs += q.id;
                    if (const char q = m.RefLibre()) rs += q;
                    for (char q : rs) {
                        const Camara* ya = m.Busca(q);
                        const bool este = ya && ya->play == menuId;
                        if (Item((NombreDe(q) + (ya ? " · " + m.pr.NombreDe(ya->play) : " · libre") + (este ? "  ✓" : "") + "##ce").c_str(), true, "El clip queda parado en su in, o en el cuadro que estés viendo, y se puede poner en cualquier layout con «+ Capa»") && m.CargaRef(q, menuId)) {
                            cam = q;
                            nodo = -1;
                            if (!ya) Avisa(NombreDe(q) + ": " + k.Nombre() + ". Ponla en un layout con «+ Capa», o crea uno en «+» con la cámara al lado");
                        }
                    }
                }
                if (!k.sinVideo) compara(menuId, 0);
                if (Sub s{"Usar look en directo"}) {
                    std::string ids;
                    for (const auto& q : m.cams) ids += q.id;
                    for (char q : ids)
                        if (Item((NombreDe(q) + "##ul").c_str(), true, "Pasa a la cámara y a su LUT box, salvo que esté en privado")) {
                            m.Cam(q).look = lk;
                            if (!m.Cam(q).privado) m.Cam(q).enviado = lk;
                        }
                }
            } else if (Item(("Cargar los " + std::to_string(l.size()) + " como referencias").c_str(), true, "Hasta seis")) {
                refSel.clear();
                for (const auto& x : l) {
                    char r = 0;
                    for (const auto& q : m.refs) if (q.play == x) r = q.id;
                    if (!r) { if (m.pr.Busca(x)->sinVideo) continue; r = m.RefLibre(); if (!r) { Avisa("Caben seis referencias. No se han cargado todos los clips"); break; } if (!m.CargaRef(r, x)) continue; }
                    refSel += r;
                }
                if (!refSel.empty()) { cam = refSel[0]; nodo = -1; }
            }
            if (Sub s{"Look"}) {
                if (uno && Item("Copiar look", true, "Pipeline, nodos, CDL y LUT")) { m.portapapeles = lk; m.hayPortapapeles = true; }
                if (Item(uno ? "Pegar look" : ("Pegar look en los " + std::to_string(l.size())).c_str(), m.hayPortapapeles)) PegaLook(l);
                if (Item("Reset color", true, "Pone el CDL y las curvas a cero. Deja IDT, LUT y ODT"))
                    for (const auto& x : l) { Look q = m.LookDeClip(x); ResetColor(q); m.PonLookClip(x, q); }
                if (Item(cargar, true, uno ? "Con un solo CDL se carga en este clip, se llame como se llame" : "Cada uno en su clip, y solo en los elegidos")) CargaColor(l);
                if (uno && Item("Guardar en Looks")) { m.pr.looks.push_back(lk); Avisa("Look guardado en la biblioteca"); }
            }
            if (m.nodoCopiado.hay) if (Sub s{"Nodo copiado"}) pegaNodo(l);
            if (Sub s{"Marcar como"}) {
                auto todos = [&](auto f) { return std::all_of(l.begin(), l.end(), [&](const std::string& x) { return f(*m.pr.Busca(x)); }); };
                const bool en = todos([](const Clip& q) { return q.ensayo; }), cl = todos([](const Clip& q) { return !q.falso && !q.ensayo && q.etiqueta == 6; }), fa = todos([](const Clip& q) { return q.falso; });
                auto pon = [&](bool e, bool f, int et) { for (const auto& x : l) { Clip* q = m.pr.Busca(x); if (!e && !f && et < 0 && q->etiqueta != 0 && q->etiqueta != 6) { q->ensayo = q->falso = false; continue; } q->ensayo = e; q->falso = f; if (!e) q->etiqueta = et; } };
                if (Item(en ? "Ensayo  ✓" : "Ensayo", true, "No tiene original de cámara: no va en los CDL, el EDL, el ALE ni el CSV. Otra vez, deja de serlo")) pon(!en, false, -1);
                if (Item(cl ? "Claqueta  ✓" : "Claqueta", true, "Se marca como esté puesto en Ajustes › Grabación")) pon(false, false, cl ? -1 : 6);
                if (Item(fa ? "Clip falso  ✓" : "Clip falso", true, fa ? "Deja de serlo y recupera escena, plano y toma. No cambia el número de las demás tomas" : "Se marca como esté puesto en Ajustes › Grabación")) pon(false, !fa, fa ? -1 : 0);
            }
            if (!uno && Item("Enlazar para reproducirlos juntos", true, "Se reproducirán a la vez aunque sus timecodes no cuadren, empezando cada uno en su in")) {
                const std::string no = m.pr.Une(l);
                Avisa(no.empty() ? "Enlazados. Doble clic en cualquiera de ellos y salen todos" : no);
            }
            if (std::any_of(l.begin(), l.end(), [&](const std::string& x) { return ParejaDe(x).con.size() > 1; }) && Item("Desenlazar", true, "Al reproducirlo saldrá solo, y la otra cámara seguirá en directo")) m.pr.Separa(l);
            exporta(l, nom, uno ? "El clip" : "Los " + std::to_string(l.size()) + " clips");
            if (Item(uno ? "Eliminar…" : ("Eliminar los " + std::to_string(l.size()) + "…").c_str(), true, "Pregunta antes. Atajo: Supr, o Cmd + Retroceso en el Mac", 0xff9b90)) borrando = l;
        } else if (menu == "et") {
            const auto l = ALos(menuId);
            titulo("Etiqueta · " + (l.size() == 1 ? m.pr.NombreDe(menuId) : Clips(l.size())));
            for (int i = 0; i < (int)m.pr.etiquetas.size(); ++i)
                if (Item(("●  " + m.pr.etiquetas[i].nombre + "##" + std::to_string(i)).c_str(), true, nullptr, m.pr.etiquetas[i].color)) for (const auto& x : l) m.pr.Busca(x)->etiqueta = i;
            if (Item("Sin etiqueta")) for (const auto& x : l) m.pr.Busca(x)->etiqueta = -1;
        } else if (menu == "grupo") {
            const auto rutas = Rutas();
            const bool varios = rutas.size() > 1 && std::find(rutas.begin(), rutas.end(), menuId) != rutas.end();
            std::vector<std::string> l;
            for (int i : DeRutas(varios ? rutas : std::vector<std::string>{menuId})) l.push_back(m.pr.clips[i].id);
            const bool raiz = !varios && menuId.find('\x1f') == std::string::npos;
            const std::string nom = varios ? std::to_string(rutas.size()) + " grupos" : m.pr.NombreRuta(menuId);
            titulo(nom);
            exporta(l, nom, l.size() == 1 ? "El clip" : "Los " + std::to_string(l.size()) + " clips");
            if (Item(cargar, !l.empty(), "Cada uno en su clip, y solo en los de este grupo")) CargaColor(l);
            pegaNodo(l);
            if (raiz) {
                auto g = std::find_if(m.pr.grupos.begin(), m.pr.grupos.end(), [&](const Grupo& x) { return x.id == menuId; });
                if (g != m.pr.grupos.end()) {
                    const Grupo copia = *g;
                    if (Item("Editar grupo…")) { ed = copia; editaGrupo = true; }
                    if (Item("Duplicar grupo")) { Grupo x = copia; x.id = "g" + std::to_string(m.pr.grupos.size() + 100); x.nombre += " copia"; m.pr.grupos.push_back(x); }
                    else if (Item("Eliminar grupo", m.pr.grupos.size() > 1, "No borra ningún clip")) { m.pr.grupos.erase(g); foco = m.pr.grupos[0].id; focoMas.clear(); sel.clear(); }
                }
            } else if (Item("Seleccionar todos")) { if (!varios) { foco = menuId; focoMas.clear(); } sel = l; ultimo = EnBiblioteca; }
        } else if (menu == "col") {
            titulo(BuscaCampo(menuId) ? BuscaCampo(menuId)->nombre : "");
            auto q = [&] { orden = Columnas(); return std::find(orden.begin(), orden.end(), menuId); };
            if (Item("Ordenar de mayor a menor")) { ordenCol = menuId; ordenAsc = false; }
            if (Item("Ordenar de menor a mayor")) { ordenCol = menuId; ordenAsc = true; }
            if (Item("Volver al orden del grupo", !ordenCol.empty())) ordenCol.clear();
            if (Item("Quitar la columna", Columnas().size() > 1)) { const auto k = q(); if (k != orden.end()) orden.erase(k); }
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

void Interfaz::DialogoExportar() {
    if (!AbreDialogo("Exportar", 580)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(6)));
    Txt("Exportar", kTexto, 16, true);
    Txt(expTitulo, kGris);
    Hueco(1, 2);
    std::vector<const Clip*> v;
    for (const auto& x : expClips) if (const Clip* c = m.pr.Busca(x)) v.push_back(c);
    auto fila = [&](const char* id, const char* n, bool* on, const std::string& nota, const char* tip, const std::vector<std::string>& ops = {}, int* sl = nullptr) {
        ImGui::PushID(id);
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(33));
        ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(kPanel), P(6));
        ImGui::SetCursorScreenPos(p + ImVec2(P(10), P(8)));
        bool nada = false;
        ImGui::BeginDisabled(!on);
        Casilla("c", n, on ? *on : nada, tip);
        ImGui::EndDisabled();
        if (sl) { ImGui::SetCursorScreenPos(p + ImVec2(z.x - P(214), P(3))); const int r = Desplegable("o", ops[*sl], ops, 210, 27); if (r >= 0) *sl = r; }
        else if (!nota.empty()) { Fuente f(12); ImGui::SetCursorScreenPos(p + ImVec2(z.x - ImGui::CalcTextSize(nota.c_str()).x - P(10), P(9))); Txt(nota, kGris, 12); }
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(z);
        ImGui::PopID();
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(3)));
    int sinAces = 0;
    for (const Clip* c : v) sinAces += !c->look.Aces();
    fila("cdl", "CDL", &op.cdl, "", "Todos los nodos CDL de cada clip, unidos en uno", {".cdl, uno por clip", ".cc, uno por clip", ".ccc, uno para todos"}, &op.cdlTipo);
    fila("amf", "AMF", &op.amf, sinAces ? std::to_string(sinAces) + " sin ACES no lo llevan" : "Uno por salida, con su CLF si hace falta", "La cadena ACES entera: IDT, CDL y ODT, y las curvas y los LUT de antes de la ODT en un CLF. Probado con DaVinci en ACES 2.0; en ACES 1.3, aún sin probar");
    {
        const bool antes = op.davinci;
        std::string nota = "Copia cada AMF junto a su original de cámara";
        if (op.davinci) {
            size_t hay = 0;
            for (const Clip* c : v) hay += m.originales.count(c->id);
            nota = m.pr.ocf.empty() ? "Elige la carpeta en Ajustes › DaVinci" : m.BuscandoOriginales() ? "Buscando los originales…" : !m.hayOcf ? "" : hay == v.size() ? (hay == 1 ? "Encontrado su original" : "Encontrados los " + std::to_string(hay) + " originales") : std::to_string(hay) + " originales encontrados, faltan " + std::to_string(v.size() - hay);
        }
        fila("dv", "AMF · DaVinci workflow", &op.davinci, nota, "Después, en DaVinci: Automatically Link AMF › All Clips. Hazlo con las tarjetas ya descargadas");
        if (op.davinci && !antes) {
            if (m.pr.ocf.empty()) {  // se marca cuando la elija
                op.davinci = false;
                plat::PideCarpeta("Carpeta con los originales de cámara", [this](const std::string& f) { m.pr.ocf = f; op.davinci = true; m.BuscaOriginales(); });
            } else m.BuscaOriginales();
        } else if (op.davinci && !m.hayOcf && !m.BuscandoOriginales()) m.BuscaOriginales();
    }
    fila("edl", "EDL · ColorTrace", &op.edl, "", "Todos los CDL dentro de un EDL. En DaVinci, clic derecho en el timeline: ColorTrace from CDL. Si después pide un CCC, cancela", {"Uno por cámara y rollo", "Uno para todos"}, &op.edlTipo);
    fila("csv", "CSV de metadatos", &op.csv, "Para DaVinci", "En DaVinci: File › Import Metadata To › Media Pool. Marca nombre, timecode, Reel Name y los metadatos personalizados");
    fila("ale", "ALE", &op.ale, "Para Avid", "Con escena, toma, lente, look y el CDL de cada clip");
    fila("lut", "LUT 3D", &op.lut, "", "Un .cube por clip y salida, del log de la cámara a la imagen final, con todo el look", {"65 puntos", "33 puntos", "17 puntos"}, &op.lutTipo);
    fila("img", "Imagen de referencia", &op.imagen, "", "Un JPG de cada clip con su look", {"El cuadro central", "El primero", "Uno al azar"}, &op.imagenTipo);
    fila("pdf", "Informe PDF", &op.informe, "Con la ficha y el logo", "Por días: miniatura, escena, plano y toma, timecode, lente, look, CDL y comentarios");
    ImGui::PopStyleVar();
    Hueco(1, 2);
    Rotulo("Carpeta");
    Texto("dir", op.carpeta, 580 - 40 - 84, 30);
    ImGui::SameLine();
    Bot b;
    b.fondo = kCampo2;
    b.h = 30;
    b.w = -1;
    if (Boton("Elegir…", b)) plat::PideCarpeta("Dónde guardar", [this](const std::string& f) { op.carpeta = f; });
    Hueco(1, 2);
    Rotulo("Nombre de los archivos", "El nombre del clip va siempre dentro del CDL y del AMF, así que se reconoce aunque el archivo se llame de otra forma");
    {
        Tarjeta t("piezas", kPanel, 6);
        int quita = -1, de = -1, a = -1;
        float x = 0;
        for (int i = 0; i < (int)op.piezas.size(); ++i) {
            auto& pz = op.piezas[i];
            ImGui::PushID(i);
            const Campo* c = BuscaCampo(pz.first);
            const std::string n = c ? c->nombre : pz.first == "p" ? "Pipeline" : pz.first == "fecha" ? "Fecha" : pz.first == "proy" ? "Proyecto" : "";
            const float w = (pz.first == "txt" ? P(90) : ImGui::CalcTextSize(n.c_str()).x + P(12)) + P(24);
            if (i && x + w + P(110) < ImGui::GetContentRegionAvail().x) ImGui::SameLine(0, P(5)); else x = 0;
            x += w + P(5);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled(p, p + ImVec2(w, P(28)), C(kSel), P(5));
            if (pz.first == "txt") { ImGui::SetCursorScreenPos(p + ImVec2(P(5), P(3))); Texto("tx", pz.second, 80, 22, "texto", kPanel); }
            else {
                ImGui::InvisibleButton("pz", ImVec2(w - P(24), P(28)));
                ImGui::GetWindowDrawList()->AddText(p + ImVec2(P(9), (P(28) - ImGui::GetFontSize()) / 2), C(kTexto), n.c_str());
                if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("pz", &i, sizeof(i)); ImGui::EndDragDropSource(); }
                if (ImGui::BeginDragDropTarget()) { if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("pz")) { de = *(const int*)pl->Data; a = i; } ImGui::EndDragDropTarget(); }
                Tip("Arrastra para cambiar el orden");
            }
            ImGui::SetCursorScreenPos(p + ImVec2(w - P(24), 0));
            if (Equis("q", "Quitar", 24, 28) && op.piezas.size() > 1) quita = i;
            ImGui::PopID();
        }
        ImGui::SameLine(0, P(5));
        std::vector<std::string> ids, noms;
        for (const auto& c : kCampos) {
            const std::string k = c.id;
            if (k == "th" || k == "ban" || std::any_of(op.piezas.begin(), op.piezas.end(), [&](const auto& z) { return z.first == k; })) continue;
            ids.push_back(k);
            noms.push_back(c.nombre);
        }
        for (const auto& e : {std::make_pair("p", "Pipeline"), std::make_pair("fecha", "Fecha"), std::make_pair("proy", "Proyecto"), std::make_pair("txt", "Texto libre")}) { ids.push_back(e.first); noms.push_back(e.second); }
        const int r = Desplegable("mas", "+ Campo", noms, 92, 28, kCampo2, nullptr, 12);
        if (r >= 0) op.piezas.push_back({ids[r], ""});
        if (quita >= 0) op.piezas.erase(op.piezas.begin() + quita);
        if (de >= 0 && a >= 0) { const auto z = op.piezas[de]; op.piezas.erase(op.piezas.begin() + de); op.piezas.insert(op.piezas.begin() + a, z); }
    }
    std::vector<std::string> notas;
    Cocina coc;
    m.CocinaDe(coc);
    const auto arch = PreparaExportar(m.pr, v, op, notas, &coc, true);
    if (!v.empty()) {
        TxtCorto(NombreArchivo(m.pr, *v[0], op) + (op.cdl ? ".cdl" : op.amf ? ".amf" : ""), ImGui::GetContentRegionAvail().x - P(170), 0xc4c9ce, 12, false, 24);
        Derecha(P(150));
        TxtFila("Separador", kGris, 11, false, 24);
        ImGui::SameLine();
        const std::vector<std::string> sp = {"_", "-", ".", "espacio"};
        const int r = Desplegable("sep", op.sep == " " ? "espacio" : op.sep, sp, 0, 24, kCampo);
        if (r >= 0) op.sep = r == 3 ? " " : sp[r];
    }
    for (const auto& n : notas) Parrafo(n, kAmbar);
    int fuera = 0;
    if ((op.cdl || op.edl || op.ale) && !op.amf && !op.lut) for (const Clip* c : v) fuera += TieneCurvasOLut(c->look);
    if (fuera) Parrafo((fuera == 1 ? "1 clip lleva" : std::to_string(fuera) + " clips llevan") + std::string(" curvas o LUT, que no caben en un CDL: van en el AMF o en el LUT 3D"), kAmbar);
    Hueco(1, 4);
    const std::string te = "Exportar " + std::to_string(arch.size()) + (arch.size() == 1 ? " archivo" : " archivos");
    Hueco(1, 0);
    Derecha(P(96) + ImGui::CalcTextSize(te.c_str()).x + P(40));
    b = Bot();
    b.h = 34;
    b.w = 88;
    b.fondo = kCampo2;
    if (Boton("Cancelar", b) || ImGui::IsKeyPressed(ImGuiKey_Escape)) exportando = false;
    ImGui::SameLine();
    b.fondo = kAzul;
    b.texto = 0xffffff;
    b.w = -1;
    ImGui::BeginDisabled(arch.empty() || m.Exportando() || (op.davinci && m.BuscandoOriginales()));
    if (Boton(te.c_str(), b)) {
        m.Exporta(expClips, op);
        exportando = false;
    }
    ImGui::EndDisabled();
    if (!exportando) ImGui::CloseCurrentPopup();
    ImGui::PopStyleVar();
    CierraDialogo();
}

void Interfaz::DialogoGrupo() {
    if (!AbreDialogo("Grupo", 480)) return;
    Txt(ed.id.empty() ? "Grupo inteligente" : "Editar grupo", kTexto, 16, true);
    Hueco(1, 2);
    Rotulo("Nombre");
    Texto("nom", ed.nombre, 0, 30);
    Hueco(1, 2);
    Rotulo("Ordenar por, de arriba abajo", "Cada nivel cuelga del anterior en el árbol");
    std::vector<std::string> ids, noms;
    for (const auto& c : kCampos) if (std::string(c.id) != "th") { ids.push_back(c.id); noms.push_back(c.nombre); }
    int sube = -1, baja = -1, quita = -1;
    for (int i = 0; i < (int)ed.niveles.size(); ++i) {
        ImGui::PushID(i);
        TxtFila(std::to_string(i + 1), kGris2, 13, false, 30);
        ImGui::SameLine(P(38));
        const int r = Desplegable("n", BuscaCampo(ed.niveles[i])->nombre, noms, 480 - 40 - 18 - 108, 30);
        if (r >= 0) ed.niveles[i] = ids[r];
        Bot b;
        b.w = b.h = 30;
        ImGui::SameLine();
        if (Boton("↑", b)) sube = i;
        ImGui::SameLine();
        if (Boton("↓", b)) baja = i;
        ImGui::SameLine();
        if (Equis("q", "Quitar", 26, 30)) quita = i;
        ImGui::PopID();
    }
    if (sube > 0) std::swap(ed.niveles[sube], ed.niveles[sube - 1]);
    if (baja >= 0 && baja + 1 < (int)ed.niveles.size()) std::swap(ed.niveles[baja], ed.niveles[baja + 1]);
    if (quita >= 0 && ed.niveles.size() > 1) ed.niveles.erase(ed.niveles.begin() + quita);
    Bot b;
    b.transparente = true;
    b.borde = 0x4a5056;
    b.h = 30;
    b.texto = 0xb4babf;
    if (Boton("+ Nivel", b)) for (const auto& k : ids) if (std::find(ed.niveles.begin(), ed.niveles.end(), k) == ed.niveles.end()) { ed.niveles.push_back(k); break; }
    Hueco(1, 2);
    Rotulo("Solo los clips que cumplan, opcional");
    int r = Desplegable("fc", BuscaCampo(ed.f.campo)->nombre, noms, 160);
    if (r >= 0) ed.f.campo = ids[r];
    ImGui::SameLine();
    const std::vector<std::string> ops = {"es", "no es", "contiene"};
    r = Desplegable("fo", ops[ed.f.op], ops, 96);
    if (r >= 0) ed.f.op = r;
    ImGui::SameLine();
    Texto("fv", ed.f.valor, 0, 30, "Todos");
    Hueco(1, 6);
    int n = 0;
    for (const auto& c : m.pr.clips) n += m.pr.Cumple(c, ed.f);
    TxtFila(Clips(n), kGris, 12, false, 34);
    Derecha(P(184));
    b = Bot();
    b.h = 34;
    b.w = 88;
    b.fondo = kCampo2;
    if (Boton("Cancelar", b) || ImGui::IsKeyPressed(ImGuiKey_Escape)) editaGrupo = false;
    ImGui::SameLine();
    b.fondo = kAzul;
    b.texto = 0xffffff;
    if (Boton("Guardar", b)) {
        bool hay = false;
        for (auto& g : m.pr.grupos) if (!ed.id.empty() && g.id == ed.id) { g = ed; hay = true; }
        if (!hay) { static int k = 1000; ed.id = "g" + std::to_string(++k); m.pr.grupos.push_back(ed); }
        foco = ed.id;
        focoMas.clear();
        abiertos.insert(ed.id);
        editaGrupo = false;
    }
    if (!editaGrupo) ImGui::CloseCurrentPopup();
    CierraDialogo();
}

// Una imagen de cada marca, para dárselas al DOP
void Interfaz::DialogoMarcas() {
    if (!AbreDialogo("Exportar marcas", 560)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(12), P(10)));
    Txt("Exportar marcas", kTexto, 16, true);
    ImGui::SameLine(0, P(10));
    TxtFila(marcasTitulo, kGris, 12, false, 20);
    const float an = (ImGui::GetContentRegionAvail().x / S - 12) / 2;
    std::vector<std::string> ets, mar = {"Todas", "Sin etiqueta"}, cli = {"Todos", "La última toma de cada plano y cámara", "Con bandera"};
    for (const auto& e : m.pr.etiquetas) { mar.push_back("Etiqueta: " + e.nombre); cli.push_back("Etiqueta: " + e.nombre); }
    auto campo = [&](const char* n, int& v, const std::vector<std::string>& op_, bool sigue, const char* tip = nullptr) {
        if (sigue) ImGui::SameLine();
        ImGui::BeginGroup();
        Rotulo(n, tip);
        v = std::clamp(v, 0, (int)op_.size() - 1);
        const int r = Desplegable(n, op_[v], op_, an);
        if (r >= 0) v = r;
        ImGui::EndGroup();
    };
    campo("De qué clips", om.clips, cli, false);
    campo("Qué marcas", om.marcas, mar, true, "La etiqueta se pone con el clic derecho en la marca, en la línea de tiempo");
    campo("Imagen", om.imagen, {"Con look", "En log", "Las dos"}, false, "Con el look, o la señal tal como salió de la cámara");
    campo("Menú de la cámara", om.menu, {"Sin menú", "Con menú"}, true, "Sin menú necesita la zona marcada en esa cámara");
    campo("Formato", om.formato, {"JPG", "PNG", "TIFF, 16 bits"}, false);
    campo("Nombre", om.nombre, {"Clipname y timecode", "Escena, plano, toma y clipname"}, true);
    std::vector<const Clip*> v;
    for (const auto& x : marcasClips) if (const Clip* c = m.pr.Busca(x)) v.push_back(c);
    const auto ma = MarcasDe(m.pr, v, om);
    std::set<const Clip*> de;
    int sin = 0;
    for (const auto& x : ma) if (de.insert(x.first).second) sin += !om.menu && !m.ZonaClip(*x.first).Hay();
    const size_t n = ma.size() * (om.imagen == 2 ? 2 : 1);
    if (n) {  // de dónde salen, con el color de su etiqueta
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* d = ImGui::GetWindowDrawList();
        for (size_t i = 0; i < std::min<size_t>(ma.size(), 5); ++i) {
            const ImVec2 q = p + ImVec2(i * P(103), 0), z(P(98), P(56));
            d->AddRectFilled(q, q + z, C(0x101112), P(4));
            Imagen(m.Miniatura(*ma[i].first), ma[i].first->miniW, 90, q, q + z, P(3), om.menu ? Zona() : m.ZonaClip(*ma[i].first));
            const int et = ma[i].second.et;
            d->AddRectFilled(q + ImVec2(0, z.y - P(3)), q + z, C(et >= 0 && et < (int)m.pr.etiquetas.size() ? m.pr.etiquetas[et].color : kAmbar));
        }
        ImGui::Dummy(ImVec2(1, P(58)));
    }
    if (sin) Parrafo(sin == 1 ? "1 clip sale con el menú: su cámara no tiene marcada la zona sin menú." : std::to_string(sin) + " clips salen con el menú: su cámara no tiene marcada la zona sin menú.", kAmbar);
    Txt("Se guardan en Exportar/Marcas, dentro del proyecto", kGris, 12);
    const std::string t = !n ? "Ninguna marca con eso" : std::to_string(n) + (n == 1 ? " imagen" : " imágenes") + " de " + Clips(de.size());
    TxtFila(t, n ? kTexto : kAmbar, 13, true, 34);
    Derecha(P(88 + 6 + 100));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(8)));
    Bot b;
    b.h = 34;
    b.w = 88;
    b.fondo = kCampo2;
    if (Boton("Cancelar", b) || ImGui::IsKeyPressed(ImGuiKey_Escape)) marcasOn = false;
    ImGui::SameLine();
    b.w = 100;
    b.fondo = kAzul;
    b.texto = 0xffffff;
    ImGui::BeginDisabled(!n || m.Exportando());
    if (Boton("Exportar##m", b)) { m.ExportaMarcas(marcasClips, om); marcasOn = false; }
    ImGui::EndDisabled();
    ImGui::PopStyleVar(2);
    if (!marcasOn) ImGui::CloseCurrentPopup();
    CierraDialogo();
}

// ------------------------------------------------------------------ montaje
void Interfaz::EligeArchivo(Camara& c) {
    plat::PideArchivo(std::string("Vídeo que hace de cámara ") + c.L(), "Vídeo e imagen", "mov;mp4;m4v;mxf;mkv;dpx;tif;tiff;png;jpg", [this, id = c.id](const std::string& f) {
        Camara* q = m.Busca(id);
        if (!q) return;
        if (!m.PonEntrada(*q, f, false)) m.error = MediaFileName(f) + ": " + q->vivo.error;
        else m.error.clear();
    });
}
void Interfaz::Suelta(const std::vector<std::string>& a, float, float) {
    // Vídeos: uno por cámara, empezando por la elegida. Un .cube, al nodo LUT elegido
    std::vector<std::string> v, col;
    for (const auto& f : a) {
        if (EsColor(f)) { col.push_back(f); continue; }  // cada uno, a su clip
        if (IsMediaFile(f)) { v.push_back(f); continue; }
        if (f.size() < 5 || (f.substr(f.size() - 5) != ".cube" && f.substr(f.size() - 5) != ".CUBE")) continue;
        std::string nom, err;
        if (!m.CargaCube(f, nom, err)) { m.error = "No se puede cargar el LUT: " + err; continue; }
        Camara& c = m.Cam(cam);
        Look l = m.LookDe(c);
        if (nodo >= 0 && nodo < (int)l.nodos.size() && l.nodos[nodo].t == Nodo::Lut) { l.nodos[nodo].nombre = nom; m.PonLook(c, l); }
        else Avisa("LUT «" + nom + "» cargado: ya sale en los nodos LUT 3D");
    }
    if (!col.empty()) m.CargaColor(col, {});
    if (v.empty()) return;
    if (pantalla == Proyectos) { if (IsStillImageFile(v[0])) m.PonLogo(v[0]); return; }
    size_t i = 0;
    while (i < m.cams.size() && m.cams[i].id != cam) ++i;
    if (v.size() > 1 || i >= m.cams.size()) i = 0;
    for (const auto& f : v) {
        if (i >= m.cams.size()) break;
        if (!m.PonEntrada(m.cams[i], f, false)) m.error = MediaFileName(f) + ": " + m.cams[i].vivo.error;
        ++i;
    }
}

namespace {
}  // namespace

// ------------------------------------------------------------------ proyectos y ajustes
// Lo que se rellena una vez y hereda cada clip nuevo
void Interfaz::Ficha() {
    Tarjeta t("ficha", kPanel, 14, 10, 0, kLinea);
    const float w = ImGui::GetContentRegionAvail().x, wl = P(170), g = P(22), w1 = std::floor((w - wl - 2 * g) * .42f), w2 = w - wl - 2 * g - w1;
    Txt("Ficha del rodaje", kTexto, 13, true);
    ImGui::SameLine(0, P(10));
    Txt("Se escribe sola en cada clip que se grabe", kGris, 12);
    Hueco(1, 2);
    const ImVec2 o = ImGui::GetCursorScreenPos();
    auto& q = m.pr.claqueta;
    auto fila = [&](const char* id, const char* n, std::string& v, float x, float an) {
        ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetCursorScreenPos().y));
        ImGui::BeginGroup();
        Rotulo(n);
        Texto(id, v, an / S, 30);
        ImGui::EndGroup();
    };
    fila("nom", "Título", m.pr.nombre, o.x, w1);
    fila("prod", "Productora", q["prod"], o.x, w1);
    const float tr = (w1 - P(16)) / 3, y = ImGui::GetCursorScreenPos().y;
    fila("uni", "Unidad", q["uni"], o.x, tr);
    ImGui::SetCursorScreenPos(ImVec2(o.x, y));
    fila("temp", "Temporada", q["temp"], o.x + tr + P(8), tr);
    ImGui::SetCursorScreenPos(ImVec2(o.x, y));
    fila("ep", "Episodio", q["ep"], o.x + 2 * (tr + P(8)), tr);
    float abajo = ImGui::GetCursorScreenPos().y;
    // equipo: solo los puestos que se usen
    const float xe = o.x + w1 + g;
    ImGui::SetCursorScreenPos(ImVec2(xe, o.y));
    Rotulo("Equipo", "Elige los puestos que quieras. Todos existen en DaVinci y viajan en el CSV");
    auto libres = [&](const std::string& propio) {
        std::vector<std::string> v;
        for (const auto& k : kPuestos) if (k == propio || std::find(m.pr.equipo.begin(), m.pr.equipo.end(), k) == m.pr.equipo.end()) v.push_back(k);
        return v;
    };
    auto nombres = [](const std::vector<std::string>& v) { std::vector<std::string> n; for (const auto& k : v) n.push_back(BuscaCampo(k)->nombre); return n; };
    int quita = -1;
    for (int i = 0; i < (int)m.pr.equipo.size(); ++i) {
        std::string& k = m.pr.equipo[i];
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(ImVec2(xe, ImGui::GetCursorScreenPos().y));
        const auto v = libres(k);
        const int r = Desplegable("p", BuscaCampo(k)->nombre, nombres(v), 150, 30, kCaja);
        if (r >= 0 && v[r] != k) { q[v[r]] = q[k]; q[k].clear(); k = v[r]; }
        ImGui::SameLine();
        Texto("n", q[k], (w2 - P(150 + 6 + 30)) / S, 30, "Nombre");
        ImGui::SameLine(0, P(2));
        if (Equis("q", "Quitar", 26, 30)) quita = i;
        ImGui::PopID();
    }
    if (quita >= 0) { q[m.pr.equipo[quita]].clear(); m.pr.equipo.erase(m.pr.equipo.begin() + quita); }
    const auto l = libres("");
    if (!l.empty()) {
        ImGui::SetCursorScreenPos(ImVec2(xe, ImGui::GetCursorScreenPos().y));
        const int r = Desplegable("mas", "+ Puesto", nombres(l), 150, 28, kCampo2, nullptr, 12);
        if (r >= 0) m.pr.equipo.push_back(l[r]);
    }
    abajo = std::max(abajo, ImGui::GetCursorScreenPos().y);
    // logo
    const ImVec2 pl(o.x + w - wl, o.y);
    ImGui::SetCursorScreenPos(pl);
    Rotulo("Logo para los informes");
    const ImVec2 p(pl.x, ImGui::GetCursorScreenPos().y), z(wl, P(100));
    ImGui::SetCursorScreenPos(p);
    if (ImGui::InvisibleButton("logo", z)) plat::PideArchivo("Elegir el logo", "Imagen", "png;jpg;jpeg;tif;tiff", [this](const std::string& f) { m.PonLogo(f); });
    const bool enc = ImGui::IsItemHovered();
    Tip("Clic para elegirlo, o arrastra aquí una imagen. Sale en la cabecera de los informes");
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(p, p + z, C(enc ? 0x30343a : kCaja), P(6));
    int lw, lh;
    void* tx = m.Logo(lw, lh);
    if (tx) Imagen(tx, lw, lh, p + ImVec2(P(8), P(8)), p + z - ImVec2(P(8), P(8)));
    else {
        d->AddRect(p, p + z, C(0x4a5056), P(6));
        Fuente f(12);
        const char* a = "Arrastra una imagen";
        d->AddText(p + (z - ImGui::CalcTextSize(a)) * .5f, C(kGris), a);
    }
    Bot b;
    b.h = 26;
    b.pt = 12;
    if (tx) { ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + z.y + P(6))); if (Boton("Quitar logo", b)) m.PonLogo(""); }
    ImGui::SetCursorScreenPos(ImVec2(o.x, std::max(abajo, p.y + z.y + P(38)) + P(4)));
    const int n = m.pr.FaltaFicha();
    if (n) {
        b.h = 28;
        b.tip = "Rellena solo lo que esté vacío. Lo que hayas escrito en un clip no se toca";
        if (Boton((n == 1 ? std::string("Completar el clip ya grabado") : "Completar los " + std::to_string(n) + " clips ya grabados").c_str(), b)) { m.pr.PonFicha(); Avisa("Ficha del rodaje puesta en " + Clips(n)); }
    } else Txt("Todos los clips llevan ya la ficha", kGris, 12);
}

void Interfaz::CargaColor(const std::vector<std::string>& entre, bool sinGuardar) {
    plat::PideArchivos("Cargar CDL, ALE, EDL o AMF", "CDL, ALE, EDL y AMF", "cdl;cc;ccc;ale;edl;amf", true, [this, entre, sinGuardar](const std::vector<std::string>& v) { if (!v.empty()) m.CargaColor(v, entre, sinGuardar); });
}

void Interfaz::VentanaProyectos() {
    if (!AbreVentana("v_proyectos", 1100, 700)) return;
    if (ImGui::IsWindowAppearing()) { m.pide = {PideProyecto::Lista}; elegido.clear(); creando = false; m.errorProyecto.clear(); }
    if (Cabecera("Proyectos", "", "Listo", true)) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    const ImVec2 o = ImGui::GetCursorScreenPos();
    const float alto = ImGui::GetContentRegionAvail().y;
    ImGui::GetWindowDrawList()->AddRectFilled(o, o + ImVec2(P(270), alto), C(kPanel));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(12), P(12)));
    ImGui::BeginChild("lista", ImVec2(P(270), alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    const FichaProyecto* q = nullptr;
    const std::string dia = m.pr.claqueta["d"];
    for (int i = 0; i < (int)m.proyectos.size(); ++i) {
        const FichaProyecto& x = m.proyectos[i];
        const bool este = x.abierto ? elegido.empty() || elegido == x.dir : elegido == x.dir;
        if (este) q = &x;
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(54));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("p", z)) { elegido = x.dir; m.errorProyecto.clear(); }
        const bool doble = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0);
        if (x.falta) Tip("No se encuentra: puede que su disco no esté conectado");
        else if (!x.abierto) Tip("Doble clic para abrirlo");
        ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(este ? kSel : kCaja), P(8));
        const std::string pie = x.falta ? "No se encuentra" : x.abierto ? "Abierto" + (dia.empty() ? std::string() : " · día " + dia) + " · " + Clips(m.pr.clips.size()) : (x.dias ? std::to_string(x.dias) + (x.dias == 1 ? " día · " : " días · ") : std::string()) + Clips(x.clips);
        ImGui::SetCursorScreenPos(p + ImVec2(P(12), P(9)));
        TxtCorto(x.abierto ? m.pr.nombre : x.nombre, z.x - P(24), x.falta ? kGris2 : kTexto, 13, true);
        ImGui::SetCursorScreenPos(p + ImVec2(P(12), P(29)));
        Txt(pie, x.falta ? kGris2 : 0xb4babf, 12);
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(z);
        if (doble && !x.abierto && !x.falta) { m.pide = {PideProyecto::Abrir, x.dir}; elegido.clear(); }
        ImGui::PopID();
    }
    Bot b;
    b.transparente = true;
    b.borde = 0x4a5056;
    b.texto = 0xb4babf;
    b.w = -1;
    b.h = 36;
    b.r = 8;
    const bool ocupado = m.grabando;
    ImGui::BeginDisabled(ocupado);
    if (creando) {
        Tarjeta t("nuevo", kCaja, 10, 8);
        Rotulo("Nombre del proyecto nuevo");
        const bool intro = Texto("nn", nuevoNombre, -1, 30, nullptr, kCampo, ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere(-1);
        Casilla("cl", "Con los looks y la ficha de este", copiaLooks, "Copia looks, LUT, columnas, grupos, etiquetas, equipo, productora y logo. Los clips, no");
        Bot c;
        c.w = 90;
        if (Boton("Cancelar", c)) { creando = false; m.errorProyecto.clear(); }
        ImGui::SameLine();
        c.fondo = kAzul;
        c.texto = 0xffffff;
        c.w = -1;
        if (Boton("Crear", c) || intro) { m.pide = {PideProyecto::Crear, nuevoNombre, copiaLooks}; elegido.clear(); }
    } else {
        if (Boton("+ Proyecto", b)) { creando = true; nuevoNombre.clear(); m.errorProyecto.clear(); }
        b.tip = "Un proyecto que esté en otro sitio, o que te hayan pasado: elige su carpeta";
        if (Boton("Abrir una carpeta…", b)) plat::PideCarpeta("La carpeta del proyecto", [this](const std::string& f) { m.pide = {PideProyecto::Abrir, f}; elegido.clear(); });
    }
    ImGui::EndDisabled();
    if (ocupado) Parrafo("Mientras se graba no se puede cambiar de proyecto.", kAmbar, 12);
    if (!m.errorProyecto.empty()) Parrafo(m.errorProyecto, 0xff9b90, 12);
    Hueco(1, 6);
    Rotulo("Los proyectos nuevos se crean en", "Los que ya hay se quedan donde están");
    TxtCorto(carpeta::Bonita(m.raiz), ImGui::GetContentRegionAvail().x, 0xb4babf, 12);
    if (ImGui::IsItemHovered()) Tip(carpeta::Bonita(m.raiz).c_str());
    b = Bot();
    b.h = 26;
    b.pt = 12;
    if (Boton("Cambiar…", b)) plat::PideCarpeta("Dónde crear los proyectos", [this](const std::string& f) { m.pide = {PideProyecto::Raiz, f}; });
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(o + ImVec2(P(270), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(20)));
    ImGui::BeginChild("det", ImVec2(0, alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    if (!m.error.empty()) Aviso(m.error, 0xff9b90, 0x3a1f1c);
    if (!q || q->abierto) {
        Txt(m.pr.nombre, kTexto, 18, true);
        Derecha(P(110));
        b = Bot();
        b.w = 110;
        b.tip = "Clips, looks, LUT y ajustes van dentro. Copiar esta carpeta es copiar el proyecto entero";
        if (Boton("Abrir carpeta", b)) plat::OpenFolder(carpeta::En(""));
        TxtCorto(carpeta::Bonita(carpeta::Abierta().empty() ? carpeta::En("") : carpeta::Abierta()), ImGui::GetContentRegionAvail().x, kGris, 12);
        Hueco(1, 2);
        {
            Tarjeta t("solo", kCaja, 8);
            TxtFila("Todo se guarda solo. Los clips de partida son inventados.", kGris, 12, false, 26);
            Derecha(ImGui::CalcTextSize("Volver a los datos de prueba").x + P(24));
            Bot z;
            z.h = 26;
            z.pt = 12;
            z.tip = "Solo en esta versión de prueba: clips, looks y grupos, como la primera vez. Lo de ahora se queda en la carpeta Copias";
            if (Boton("Volver a los datos de prueba", z)) ImGui::OpenPopup("deprueba");
            if (ImGui::BeginPopup("deprueba")) {
                Txt("Los clips y looks que tienes se quitan de este proyecto.", kTexto, 12);
                if (Boton("Quitarlos")) { m.DatosDePrueba(); sel.clear(); focoMas.clear(); foco = "g1\x1f" "3\x1f" "42"; nodo = -1; ImGui::CloseCurrentPopup(); }
                ImGui::EndPopup();
            }
        }
        Hueco(1, 4);
        Ficha();
        Hueco(1, 8);
        Llegadas();
    } else {
        Txt(q->nombre, kTexto, 18, true);
        TxtCorto(carpeta::Bonita(q->dir), ImGui::GetContentRegionAvail().x, kGris, 12);
        Hueco(1, 6);
        if (q->falta) Parrafo("No se encuentra esa carpeta. Si está en un disco externo, conéctalo.", kAmbar, 13);
        else {
            Parrafo((q->dias ? std::to_string(q->dias) + (q->dias == 1 ? " día, " : " días, ") : std::string()) + Clips(q->clips) + ".", kTexto, 13);
            Parrafo("Al abrirlo se cierra el de ahora, que ya está guardado. Las cámaras, las salidas y los layouts se quedan como están.", kGris, 12);
        }
        Hueco(1, 6);
        b = Bot();
        b.h = 34;
        b.fondo = kAzul;
        b.texto = 0xffffff;
        ImGui::BeginDisabled(q->falta || m.grabando);
        if (Boton("Abrir este proyecto", b)) { m.pide = {PideProyecto::Abrir, q->dir}; elegido.clear(); }
        ImGui::EndDisabled();
        ImGui::SameLine();
        b = Bot();
        b.h = 34;
        ImGui::BeginDisabled(q->falta);
        if (Boton("Ver su carpeta", b)) plat::OpenFolder(q->dir);
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
    CierraDialogo();
}

void Interfaz::Llegadas() {
    Tarjeta t("llegan", kPanel, 14, 10, 0, kLinea);
    TxtFila("CDL y AMF que llegan", kTexto, 13, true);
    ImGui::SameLine(0, P(10));
    TxtFila("Lo que dejes en la carpeta vigilada se carga solo en su clip", kGris, 12);
    Bot b;
    b.tip = "CDL, ALE, EDL y AMF de cualquier sitio. También se pueden arrastrar a la ventana";
    Derecha(ImGui::CalcTextSize("Cargar archivos…").x + P(24));
    if (Boton("Cargar archivos…", b)) CargaColor({});
    // la carpeta
    const float w = ImGui::GetContentRegionAvail().x, wa = P(150);
    const ImVec2 o = ImGui::GetCursorScreenPos();
    Rotulo("Carpeta vigilada", "De fábrica, «Importar», dentro del proyecto. Puede ser otra, por ejemplo una compartida con el laboratorio");
    TxtCorto(carpeta::Bonita(m.Vigilada()), w - wa - P(200), kTexto, 12, false, 28);
    ImGui::SameLine(0, P(8));
    b = Bot();
    if (Boton("Elegir…", b)) plat::PideCarpeta("Carpeta vigilada", [this](const std::string& f) { m.pr.vigila = f; m.pr.leidos.clear(); });
    ImGui::SameLine();
    if (!m.pr.vigila.empty()) { if (Restablece("rv", "Volver a «Importar»", true)) { m.pr.vigila.clear(); m.pr.leidos.clear(); } ImGui::SameLine(); }
    if (Boton("Abrir##vig", b)) plat::OpenFolder(m.Vigilada());
    ImGui::SetCursorScreenPos(ImVec2(o.x + w - wa, o.y));
    ImGui::BeginGroup();
    Rotulo("Una vez cargados", "El programa ya no los necesita");
    const std::vector<std::string> op3 = {"Pasan a «Hechos»", "Se borran", "Se quedan"};
    const int r = Desplegable("alc", op3[m.pr.alCargar], op3, wa / S, 28);
    if (r >= 0) m.pr.alCargar = r;
    ImGui::EndGroup();
    Hueco(1, 2);
    auto& v = m.pr.llegados;
    if (v.empty()) { Parrafo("Aún no ha llegado ninguno.", kGris, 12); return; }
    int ok = 0;
    for (const auto& x : v) ok += x.que == Llegado::Aplicado;
    const int rev = m.PorRevisar();
    const int f = Pestanas("fil", {"Todos · " + std::to_string(v.size()), "Aplicados · " + std::to_string(ok), "Por revisar · " + std::to_string(rev)}, filtroImp);
    if (f >= 0) filtroImp = f;
    int haz = -1;
    std::string clip;
    bool deshaz = false;
    if (ImGui::BeginTable("imp", 5, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(0, P(std::min<float>(300, 34 + 32.f * v.size()))))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("c", ImGuiTableColumnFlags_WidthFixed, P(170));
        ImGui::TableSetupColumn("p", ImGuiTableColumnFlags_WidthStretch, .8f);
        ImGui::TableSetupColumn("e", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthFixed, P(86));
        ImGui::TableNextRow();
        for (const char* h : {"Llega en", "Clip", "Reconocido por", "Estado", ""}) { ImGui::TableNextColumn(); Txt(h, kGris, 12); }
        auto celda = [&](const std::string& s, unsigned c) { ImGui::TableNextColumn(); TxtCorto(s, ImGui::GetContentRegionAvail().x, c, 12, false, 28); };
        for (int i = 0; i < (int)v.size(); ++i) {
            const Llegado& x = v[i];
            if ((filtroImp == 1 && x.que != Llegado::Aplicado) || (filtroImp == 2 && x.que != Llegado::Revisar)) continue;
            ImGui::PushID(i);
            ImGui::TableNextRow(0, P(32));
            const std::string& a = x.c.archivo;
            celda(a.substr(a.find_last_of("/\\") + 1), kTexto);
            if (!x.c.Nombre().empty()) Tip(("Dentro pone: " + x.c.Nombre()).c_str());
            if (x.que == Llegado::Revisar && (!x.c.nombres.empty() || !x.posibles.empty())) {
                ImGui::TableNextColumn();
                std::vector<std::string> l = x.posibles;
                for (const auto& k : m.pr.clips) if (std::find(l.begin(), l.end(), k.id) == l.end()) l.push_back(k.id);
                std::vector<std::string> ln;
                for (const auto& id : l) ln.push_back(m.pr.NombreDe(id));
                const int e = Desplegable("cl", x.clip.empty() ? "Elegir clip" : m.pr.NombreDe(x.clip), ln, 164, 26, kCampo, "Se carga en el clip que elijas", 12);
                if (e >= 0) { haz = i; clip = l[e]; }
            } else celda(x.clip.empty() ? "—" : m.pr.NombreDe(x.clip), kTexto);
            celda(x.por.empty() ? "—" : x.por, 0xb4babf);
            celda(x.estado, x.que == Llegado::Aplicado ? kVerde : x.que == Llegado::Revisar ? kAmbar : kGris);
            ImGui::TableNextColumn();
            Bot q;
            q.h = 24;
            q.pt = 12;
            q.margen = 8;
            if (x.que == Llegado::Aplicado) { q.tip = "El clip vuelve al look que tenía antes de cargarlo"; if (Boton("Deshacer", q)) { haz = i; deshaz = true; } }
            else if (x.que == Llegado::Revisar) { q.tip = "No cargarlo en ningún clip"; if (Boton("Descartar", q)) haz = i; }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (haz >= 0 && deshaz) m.DeshazLlegado(haz);
    else if (haz >= 0) m.ResuelveLlegado(haz, clip);
}

void Interfaz::DialogoDudas() {
    if (paraDuda.size() != m.dudas.size()) {
        paraDuda.clear();
        for (const auto& d : m.dudas) paraDuda.push_back(d.posibles.size() == 1 && d.estado != "Llegan dos distintos" ? d.posibles[0] : "");
    }
    if (!AbreDialogo("Color por colocar", 640)) return;
    const size_t n = m.dudas.size();
    Txt(n == 1 ? "Uno no está claro" : std::to_string(n) + " no están claros", kTexto, 16, true);
    Parrafo("Elige a qué clip va cada uno. Lo demás ya está cargado.", kGris, 12);
    Hueco(1, 2);
    ImGui::BeginChild("dudas", ImVec2(0, P(std::min<float>(360, 46.f * n))));
    size_t van = 0;
    for (size_t i = 0; i < n; ++i) {
        const Llegado& d = m.dudas[i];
        ImGui::PushID((int)i);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const std::string a = d.c.archivo.substr(d.c.archivo.find_last_of("/\\") + 1);
        TxtCorto(d.c.Nombre().empty() ? a : d.c.Nombre(), P(340), kTexto, 13);
        TxtCorto(d.estado + (d.c.Nombre().empty() ? "" : " · " + a), P(340), kAmbar, 11);
        ImGui::SetCursorScreenPos(p + ImVec2(P(352), P(4)));
        std::vector<std::string> l = {"No cargarlo"};
        l.insert(l.end(), d.posibles.begin(), d.posibles.end());
        for (const auto& k : m.pr.clips) if (std::find(l.begin(), l.end(), k.id) == l.end()) l.push_back(k.id);
        std::vector<std::string> ln = {l[0]};
        for (size_t k = 1; k < l.size(); ++k) ln.push_back(m.pr.NombreDe(l[k]));
        const int e = Desplegable("cl", paraDuda[i].empty() ? l[0] : m.pr.NombreDe(paraDuda[i]), ln, 224, 28);
        if (e >= 0) paraDuda[i] = e ? l[e] : "";
        van += !paraDuda[i].empty();
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(ImVec2(1, P(42)));
        ImGui::PopID();
    }
    ImGui::EndChild();
    Hueco(1, 4);
    bool fin = false;
    Bot b;
    b.h = 34;
    b.w = 88;
    b.fondo = kCampo2;
    if (Boton("Cancelar", b) || ImGui::IsKeyPressed(ImGuiKey_Escape)) fin = true;
    const std::string te = van ? "Cargar en " + Clips(van) : "Cargar";
    b.w = 0;
    b.margen = 14;
    b.fondo = kAzul;
    b.texto = 0xffffff;
    Derecha(ImGui::CalcTextSize(te.c_str()).x + P(28));
    ImGui::BeginDisabled(!van);
    if (Boton(te.c_str(), b)) {
        size_t k = 0;
        for (size_t i = 0; i < n; ++i) if (!paraDuda[i].empty()) { Llegado d = m.dudas[i]; d.clip = paraDuda[i]; d.por = "Elegido a mano"; k += m.AplicaLlegado(d); }
        Avisa("Color cargado en " + Clips(k));
        fin = true;
    }
    ImGui::EndDisabled();
    if (fin) { m.dudas.clear(); paraDuda.clear(); ImGui::CloseCurrentPopup(); }
    CierraDialogo();
}

void Interfaz::VentanaAjustes() {
    if (!AbreVentana("v_ajustes", 900, 620)) return;
    if (Cabecera("Ajustes", "", "Cerrar", false)) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    const ImVec2 o = ImGui::GetCursorScreenPos();
    const float alto = ImGui::GetContentRegionAvail().y;
    ImGui::GetWindowDrawList()->AddRectFilled(o, o + ImVec2(P(220), alto), C(kPanel));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(10), P(10)));
    ImGui::BeginChild("tabs", ImVec2(P(220), alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, P(2)));
    const std::pair<const char*, const char*> t[] = {{"", "Programa"}, {"general", "General"}, {"dispositivos", "Dispositivos"}, {"tangent", "Mesas de color"}, {"deck", "Stream Deck"}, {"atajos", "Atajos de teclado"},
                                                     {"", "Este proyecto"}, {"proyecto", "Proyecto"}, {"grabacion", "Grabación"}, {"etiquetas", "Etiquetas"}, {"exportar", "Exportar"}, {"davinci", "DaVinci"}};
    std::string titulo;
    for (const auto& x : t) {
        if (!*x.first) { Hueco(1, 6); ImGui::Indent(P(8)); Txt(x.second, kGris2, 11); ImGui::Unindent(P(8)); Hueco(1, 3); continue; }
        Bot b;
        b.izquierda = true;
        b.w = -1;
        b.h = 30;
        b.r = 5;
        b.margen = 10;
        b.transparente = ajuste != x.first;
        b.fondo = kAzul;
        b.texto = ajuste == x.first ? 0xffffff : 0xc4c9ce;
        if (ajuste == x.first) titulo = x.second;
        if (Boton(x.second, b)) ajuste = x.first;
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(o + ImVec2(P(220), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(20)));
    ImGui::BeginChild("cont", ImVec2(std::min(ImGui::GetContentRegionAvail().x, P(800)), alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(12)));
    Txt(titulo, kTexto, 16, true);
    auto nombre = [&](const char* n, const char* tip = nullptr) { const float x = ImGui::GetCursorPosX(); TxtFila(n, kGris, 13, false, 30); Tip(tip); ImGui::SameLine(x + P(236)); };
    auto elige = [&](const char* n, int& v, const std::vector<std::string>& op_, const char* tip = nullptr) { nombre(n, tip); const int r = Desplegable(n, op_[v], op_, 0); if (r >= 0) v = r; };
    if (ajuste == "grabacion") {
        elige("Imagen de las tomas SDI", m.pr.codec, {"No grabarla, solo los datos", "ProRes 422 Proxy", "ProRes 422 LT", "ProRes 422", "ProRes 422 HQ"}, "Se graba la señal tal como llega, en log y sin el look, con su timecode. Si la señal es RGB 4:4:4, en ProRes 4444");
        nombre("Carpeta de los clips");
        TxtCorto(m.pr.grabarEn.empty() ? "Clips, dentro del proyecto" : carpeta::Bonita(m.pr.grabarEn), P(250), kTexto, 13, false, 30);
        ImGui::SameLine();
        {
            Bot b;
            b.h = 30;
            b.tip = "Por ejemplo, un disco más rápido o con más sitio. Dentro se hace una carpeta por día";
            if (Boton("Elegir…", b)) plat::PideCarpeta("Dónde grabar los clips", [this](const std::string& f) { m.pr.grabarEn = f; });
            if (!m.pr.grabarEn.empty()) { ImGui::SameLine(); if (Restablece("rg", "Volver a la carpeta del proyecto", true, 24, 30)) m.pr.grabarEn.clear(); }
        }
        m.MideDisco();
        const double queda = m.libreDisco;
        if (m.pr.codec && queda > 0) {
            const double hs = queda / 1e6 / m.MbS(m.pr.codec) / 3600;
            nombre("Queda en ese disco");
            TxtFila((queda > 1e12 ? ConComa(queda / 1e12, 1) + " TB" : ConComa(queda / 1e9, 0) + " GB") + " · unas " + ConComa(hs, hs < 10 ? 1 : 0) + " horas de una cámara en HD a 25", hs < 1 ? kAmbar : kGris, 13, false, 30);
        }
        elige("Al dejar de grabar", m.pr.alParar, {"Seguir en directo", "Pasar a playback"}, "En playback salen desde el in los clips recién grabados, todas las cámaras a la vez. Si no paran juntas, espera a la última. Un clip corto se queda en directo. Si se vuelve a grabar, vuelve a directo");
        elige("Menú de la cámara en playback", m.pr.menuPlay, {"Igual que en directo", "Siempre sin menú", "Siempre con menú"}, "El clip se graba siempre entero, con el menú. Esto es solo lo que se enseña. Hace falta haber marcado la zona sin menú en una capa de esa cámara");
        elige("Menú de la cámara en capturas e imágenes", m.pr.menuFotos, {"Sin menú", "Con menú"}, "Capturas, miniaturas, imágenes de referencia e informe");
        const std::vector<std::string> seg = {"No usarlo", "1 segundo", "2 segundos", "3 segundos", "5 segundos"}, dej = {"Poner «-»", "Dejar vacío", "Dejar como está"};
        const int val[] = {0, 1, 2, 3, 5};
        int k = 0;
        for (int i = 0; i < 5; ++i) if (val[i] == m.pr.cortoSeg) k = i;
        elige("Clip corto: dura menos de", k, seg, "Tiempo real desde el trigger, no timecode");
        m.pr.cortoSeg = val[k];
        elige("Un clip corto es", m.pr.cortoEs, {"Clip falso", "Claqueta de una serie"});
        elige("Clip falso · escena y plano", m.pr.reglaFalso.escena, dej);
        elige("Clip falso · toma", m.pr.reglaFalso.toma, dej);
        elige("Claqueta · escena y plano", m.pr.reglaClaqueta.escena, dej);
        elige("Claqueta · toma", m.pr.reglaClaqueta.toma, dej);
    } else if (ajuste == "etiquetas") {
        Parrafo("Qué significa cada color en este proyecto. El color que eliges aquí es el que se escribe en DaVinci.", kGris, 13);
        etiqueta = std::clamp(etiqueta, 0, (int)m.pr.etiquetas.size() - 1);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(10), P(8)));
        for (int i = 0; i < (int)m.pr.etiquetas.size(); ++i) {
            auto& e = m.pr.etiquetas[i];
            ImGui::PushID(i);
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(P(34), P(30));
            if (ImGui::InvisibleButton("c", z)) etiqueta = i;
            Tip(("Cambiar el color. Ahora: " + e.davinci).c_str());
            ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(e.color), P(6));
            if (i == etiqueta) ImGui::GetWindowDrawList()->AddRect(p, p + z, C(kTexto), P(6), 0, P(2));
            ImGui::SameLine();
            Texto("n", e.nombre, 0, 30);
            if (ImGui::IsItemActivated()) etiqueta = i;
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
        Tarjeta t("pal", kCaja, 12, 8);
        auto& e = m.pr.etiquetas[etiqueta];
        Txt("Color de «" + e.nombre + "»", kGris, 11);
        const float w = (ImGui::GetContentRegionAvail().x - 8 * P(6)) / 9;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(6)));
        for (int i = 0; i < (int)kColoresDaVinci.size(); ++i) {
            const auto& c = kColoresDaVinci[i];
            if (i % 9) ImGui::SameLine();
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(w, P(28));
            if (ImGui::InvisibleButton(c.first.c_str(), z)) { e.davinci = c.first; e.color = c.second; }
            Tip(c.first == "Red" ? "Red. DaVinci no lo tiene en su menú de colores: falta comprobar que lo cargue" : c.first.c_str());
            ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(c.second), P(5));
            if (e.davinci == c.first) ImGui::GetWindowDrawList()->AddRect(p, p + z, C(0xffffff), P(5), 0, P(2));
        }
        ImGui::PopStyleVar();
    } else if (ajuste == "proyecto") {
        Parrafo("El pipeline va en cada look y los FPS en la entrada de cada cámara.", kGris, 13);
        nombre("Nombre");
        Texto("np", m.pr.nombre, 0, 30);
        nombre("Unidad");
        Texto("nu", m.pr.claqueta["uni"], 0, 30);
    } else if (ajuste == "dispositivos") {
        nombre("Driver de Blackmagic");
        TxtFila(m.driverBmd.empty() ? "No está instalado" : "Desktop Video " + m.driverBmd, kTexto, 13, false, 30);
        nombre("Driver de AJA");
        TxtFila(m.driverAja.empty() ? "No hay ninguna tarjeta AJA" : m.driverAja, kTexto, 13, false, 30);
        for (const auto& x : m.tomas) {
            nombre(x.info.name.c_str());
            const std::string q = m.QuienUsa(x.id);
            TxtFila(!x.info.active ? "Desactivada por el perfil de la tarjeta" : q.empty() ? (x.info.hasInput && x.info.hasOutput ? "Libre · entrada o salida" : x.info.hasInput ? "Libre · entrada" : "Libre · salida") : "En uso: " + q, q.empty() ? kGris : kTexto, 13, false, 30);
        }
    } else if (ajuste == "general") {
        nombre("Cámaras por red");
        const int sc = Segmentos("suelta", {"Se sueltan al pasar a otro programa", "Siguen conectadas"}, m.sueltaCamaras ? 0 : 1, {"Al volver a este se conectan solas. No se sueltan mientras graban ni si el trigger armado depende de ellas", "Este programa tiene la prioridad. Para dejar una a otro, «Soltar» en el «•••» de su cámara"}, 30, true, 430);
        if (sc >= 0) m.sueltaCamaras = sc == 0;
        nombre("Cámaras Sony");
        Bot bs;
        bs.h = 30;
        if (Boton("Condiciones…", bs)) verSony = true;
        ImGui::SameLine();
        TxtFila(m.sonyAceptado.empty() ? "Sin aceptar: FX3, FX6 y BURANO no se conectan" : "Aceptadas el " + m.sonyAceptado, kGris, 12, false, 30);
        if (verSony) DialogoSony();
        nombre("Gráficos");
        TxtFila(m.error.empty() ? "Funcionando" : m.error, kTexto, 13, false, 30);
        nombre("Carpeta del programa");
        Bot b;
        b.h = 30;
        if (Boton("Abrir", b)) { std::string c = plat::ConfigPath(""); plat::OpenFolder(c); }
    } else if (ajuste == "atajos") {
        AjustesAtajos();
    } else if (ajuste == "exportar") {
        Parrafo("Lo que sale marcado al abrir la ventana de Exportar.", kGris, 13);
        Casilla("c1", "CDL", op.cdl);
        Casilla("c2", "AMF", op.amf);
        Casilla("c3", "EDL · ColorTrace", op.edl);
        Casilla("c4", "CSV de metadatos", op.csv);
        Casilla("c5", "ALE", op.ale);
        Casilla("c6", "LUT 3D", op.lut);
        Casilla("c7", "Imagen de referencia", op.imagen);
        Casilla("c8", "Informe PDF", op.informe);
    } else if (ajuste == "davinci") {
        Parrafo("Para «AMF · DaVinci workflow», en Exportar: cada AMF se copia junto a su original de cámara, con su mismo nombre, y DaVinci los enlaza solo.", kGris, 13);
        Hueco(1, 4);
        const float w = ImGui::GetContentRegionAvail().x / S;
        Rotulo("Carpeta de los originales", "El disco o la carpeta donde descargas las tarjetas. Se mira también dentro de sus carpetas");
        std::string o2 = carpeta::Bonita(m.pr.ocf);
        if (Texto("ocf", o2, w - 96, 30, "Sin elegir")) { m.pr.ocf = o2; m.hayOcf = false; }
        ImGui::SameLine();
        Bot b;
        b.h = 30;
        b.w = -1;
        if (Boton("Elegir…", b)) plat::PideCarpeta("Carpeta con los originales de cámara", [this](const std::string& f) { m.pr.ocf = f; m.BuscaOriginales(); });
        Hueco(1, 2);
        Rotulo("Solo dentro de las carpetas que se llamen", "Vacío: en todas. Sirve para no tocar las copias ni los proxies");
        if (Texto("ocfs", m.pr.ocfSub, 200, 30)) m.hayOcf = false;
        Hueco(1, 2);
        Rotulo("Si un look tiene SDR y HDR, se copia el AMF de", "DaVinci enlaza un AMF por clip");
        const int h2 = Segmentos("hdr", {"SDR", "HDR"}, m.pr.ocfHdr, {}, 28, true, 160);
        if (h2 >= 0) m.pr.ocfHdr = h2;
        Hueco(1, 6);
        b = Bot();
        ImGui::BeginDisabled(m.pr.ocf.empty() || m.BuscandoOriginales());
        if (Boton(m.BuscandoOriginales() ? "Buscando…" : "Buscar ahora", b)) m.BuscaOriginales();
        ImGui::EndDisabled();
        if (m.hayOcf) { ImGui::SameLine(0, P(10)); TxtFila("Encontrados los originales de " + std::to_string(m.originales.size()) + " de " + Clips(m.pr.clips.size()), m.originales.empty() ? kAmbar : kGris, 12); }
    } else if (ajuste == "tangent") AjustesTangent();
    else if (ajuste == "deck") AjustesDeck();
    else {
        Parrafo("Este apartado aún no funciona en esta versión.", kGris, 13);
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    CierraDialogo();
}
