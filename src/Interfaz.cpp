#include "Interfaz.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Platform.h"
#include "imgui_internal.h"

using namespace ui;

namespace {
const char* kAun = "Aún no funciona en esta versión";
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
std::string Clips(size_t n) { return std::to_string(n) + (n == 1 ? " clip" : " clips"); }
}  // namespace

void Interfaz::Imagen(void* t, int w, int h, ImVec2 a, ImVec2 b, float radio) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (!t || w < 1 || h < 1) return;
    const float e = std::min((b.x - a.x) / w, (b.y - a.y) / h);
    const ImVec2 z(w * e, h * e), p(a.x + (b.x - a.x - z.x) / 2, a.y + (b.y - a.y - z.y) / 2);
    d->AddImageRounded((ImTextureID)(intptr_t)t, p, p + z, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, radio);
}

void Interfaz::Dibuja() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::PushFont(normal, 13 * S);
    ImGui::Begin("px", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    switch (pantalla) {
        case Principal: PantallaPrincipal(); break;
        case Montaje: PantallaMontaje(); break;
        case Proyectos: PantallaProyectos(); break;
        case Ajustes: PantallaAjustes(); break;
    }
    if (exportando) DialogoExportar();
    if (editaGrupo) DialogoGrupo();
    ImGui::End();
    ImGui::PopFont();
}

// ------------------------------------------------------------------ principal
void Interfaz::PantallaPrincipal() {
    const ImVec2 z = ImGui::GetContentRegionAvail();
    const float alto = z.y - P(52), li = P(250), ld = P(320);
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 o = ImGui::GetCursorScreenPos();
    d->AddRectFilled(o, o + ImVec2(li, alto), C(kPanel));
    d->AddRectFilled(o + ImVec2(z.x - ld, 0), o + ImVec2(z.x, alto), C(kPanel));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(8), P(8)));
    ImGui::BeginChild("izq", ImVec2(li, alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    const int p = Pestanas("izq", {"Grupos", "Looks"}, izq);
    if (p >= 0) izq = p;
    Hueco(1, 2);
    if (izq == 0) Grupos();
    else Looks();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(o + ImVec2(li, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(12), P(10)));
    ImGui::BeginChild("centro", ImVec2(z.x - li - ld, alto), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    Senales();
    const float altoClaq = P(43);
    ImGui::BeginChild("trabajo", ImVec2(0, ImGui::GetContentRegionAvail().y - altoClaq), ImGuiChildFlags_AlwaysUseWindowPadding);
    const int q = Pestanas("centro", {"Biblioteca", "Layouts", "Metadatos", "Scopes"}, centro);
    if (q >= 0) centro = q;
    Hueco(1, 2);
    if (centro == 0) Biblioteca();
    else LayoutsYDemas();
    ImGui::EndChild();
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - altoClaq);
    Claqueta();
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(o + ImVec2(z.x - ld, 0));
    ImGui::BeginChild("der", ImVec2(ld, alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    const int r = Pestanas("der", {"Color", "Salida"}, der);
    if (r >= 0) der = r;
    Hueco(1, 2);
    if (der == 0) PanelColor();
    else PanelSalida();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    d->AddLine(o + ImVec2(li, 0), o + ImVec2(li, alto), C(kLinea));
    d->AddLine(o + ImVec2(z.x - ld, 0), o + ImVec2(z.x - ld, alto), C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(0, alto));
    BarraInferior();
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
        if (f.ruta == foco || enc) d->AddRectFilled(p, p + z, C(f.ruta == foco ? kSel : 0x24272a), P(4));
        if (f.hay) Triangulo(ImVec2(x + P(10), p.y + z.y / 2), abiertos.count(f.ruta) != 0, C(kGris));
        if (clic) {
            const bool flecha = f.hay && ImGui::GetIO().MousePos.x < x + P(20), estaba = abiertos.count(f.ruta) != 0;
            if (flecha || (f.ruta == foco && f.hay)) { if (estaba) abiertos.erase(f.ruta); else abiertos.insert(f.ruta); }
            else if (f.hay) abiertos.insert(f.ruta);
            if (!flecha) { foco = f.ruta; sel.clear(); centro = 0; }
        }
        if (enc && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { menu = "grupo"; menuId = f.ruta; abreMenu = true; }
        if (enc && f.nivel == 0) {
            std::string t;
            for (const auto& n : m.pr.GrupoDe(f.ruta)->niveles) t += (t.empty() ? "" : " › ") + std::string(BuscaCampo(n)->nombre);
            Tip((t + ". Clic derecho para editar o exportar").c_str());
        } else Tip("Clic derecho para exportar");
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
        if (enc && ImGui::IsMouseDoubleClicked(0)) m.PonLook(m.Cam(cam), l);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(5), P(5)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        if (ImGui::BeginPopupContextItem("ml")) {
            if (Item("Usar en la cámara elegida")) m.PonLook(m.Cam(cam), l);
            if (Item("Copiar look")) { m.portapapeles = l; m.hayPortapapeles = true; }
            if (Item("Quitar de la biblioteca", m.pr.looks.size() > 1)) borra = n;
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
        ImGui::PopID();
        ++n;
    }
    if (borra >= 0) m.pr.looks.erase(m.pr.looks.begin() + borra);
    ImGui::EndChild();
}

void Interfaz::Senales() {
    const ImVec2 o = ImGui::GetCursorScreenPos();
    const float ancho = ImGui::GetContentRegionAvail().x, g = P(8), cada = (ancho - P(24) - 3 * g) / 4;
    ImDrawList* d = ImGui::GetWindowDrawList();
    auto modoDe = [&](const Camara& c) { return !c.play.empty() ? "PLAYBACK" : c.privado ? "PRIVADO" : "DIRECTO"; };
    for (int i = 0; i < 4; ++i) {
        const ImVec2 p = o + ImVec2(P(12) + i * (cada + g), P(10)), q = p + ImVec2(cada, P(54));
        ImGui::SetCursorScreenPos(p);
        ImGui::PushID(i);
        ImGui::InvisibleButton("s", ImVec2(cada, P(88)));
        const bool enc = ImGui::IsItemHovered();
        d->AddRectFilled(p, q, C(0x101112), P(4));
        std::string tipo, etq, nom, sub;
        unsigned col = kVerde;
        if (i < 2) {
            Camara& c = m.cams[i];
            tipo = "ENTRADA";
            nom = std::string(1, c.id) + " · " + c.modelo;
            const bool arch = c.vivo.cap != nullptr;
            int fps;
            sub = !c.vivo.error.empty() ? c.vivo.error : (arch ? MediaFileName(c.vivo.ruta) : "Carta de prueba") + " · " + c.vivo.Tc(fps);
            etq = !c.vivo.error.empty() ? "ERROR" : m.grabando ? "● REC" : "OK";
            if (m.grabando || !c.vivo.error.empty()) col = 0xff6b5c;
            int w, h;
            void* t = m.TexturaVivo(c, w, h);  // siempre el directo, también durante el playback
            Imagen(t, w, h, p, q);
            Tip("Doble clic: elegir un archivo de vídeo que haga de cámara. También puedes soltarlo encima");
            if (enc && ImGui::IsMouseDoubleClicked(0)) EligeArchivo(c);
        } else if (i == 2) {
            const Monitor& mo = m.monitores[0];
            tipo = "SALIDA";
            nom = "Monitor 1 · " + mo.layout;
            const std::string a = modoDe(m.cams[0]), b = modoDe(m.cams[1]);
            etq = a == b ? a : "A Y B";
            col = m.EnPlayback() ? kAzulClaro : m.cams[0].privado || m.cams[1].privado ? 0xf2b84b : kVerde;
            sub = monitorAbierto[0] ? "Ventana abierta" : "Clic para abrir su ventana";
            const bool dos = mo.layout == "A | B";
            for (int k = 0; k < 2; ++k) {
                if ((k == 0 && mo.layout == "Solo B") || (k == 1 && mo.layout == "Solo A")) continue;
                int w, h;
                m.Tamano(m.cams[k], w, h);
                const float me = dos ? (p.x + q.x) / 2 : 0;
                Imagen(m.Textura(m.cams[k], m.LookDe(m.cams[k]).salidas[0]), w, h, ImVec2(dos && k ? me : p.x, p.y), ImVec2(dos && !k ? me : q.x, q.y));
            }
            Tip("Abre el monitor en una ventana. Arrástrala a otra pantalla y haz doble clic para verla a pantalla completa");
            if (enc && ImGui::IsMouseClicked(0)) monitorAbierto[0] = !monitorAbierto[0];
        } else {
            tipo = "COMPARTIDA";
            nom = "Rotato";
            sub = "Aún no";
            etq = "—";
            col = kGris2;
            Tip(kAun);
        }
        d->AddRect(p, q, C(i == 2 ? 0x4a90e2 : 0x2e3134), P(4));
        {
            Fuente f(10);
            const ImVec2 t = ImGui::CalcTextSize(tipo.c_str());
            d->AddRectFilled(p + ImVec2(P(3), P(3)), p + ImVec2(P(7) + t.x, P(5) + t.y), C(0x101112, .75f), P(3));
            d->AddText(p + ImVec2(P(5), P(4)), C(0xc4c9ce), tipo.c_str());
        }
        {
            Fuente f(10, true);
            const ImVec2 t = ImGui::CalcTextSize(etq.c_str());
            d->AddRectFilled(q - t - ImVec2(P(8), P(6)), q - ImVec2(P(3), P(3)), C(0x101112, .75f), P(3));
            d->AddText(q - t - ImVec2(P(5), P(4)), C(col), etq.c_str());
        }
        ImGui::SetCursorScreenPos(ImVec2(p.x, q.y + P(3)));
        TxtCorto(nom, cada, kTexto, 12, true);
        ImGui::SetCursorScreenPos(ImVec2(p.x, q.y + P(19)));
        TxtCorto(sub, cada, kGris, 11);
        ImGui::PopID();
    }
    d->AddLine(o + ImVec2(0, P(104)), o + ImVec2(ancho, P(104)), C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(0, P(105)));
}

// ------------------------------------------------------------------ biblioteca
std::vector<std::string> Interfaz::Columnas() const {
    if (!orden.empty()) return orden;
    auto i = m.pr.vistas.find(vista);
    return i != m.pr.vistas.end() ? i->second : m.pr.vistas.begin()->second;
}
std::vector<int> Interfaz::ListaVisible() const {
    std::vector<int> r;
    for (int i : m.pr.DeRuta(foco)) {
        const Clip& c = m.pr.clips[i];
        bool ok = busca.empty();
        for (const char* k : {"sc", "sh", "tk", "cam", "clip", "lens", "filt", "com", "et", "look"}) ok = ok || ContieneTexto(m.pr.Valor(c, k), busca);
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
    return r;
}
std::vector<std::string> Interfaz::ALos(const std::string& c) const {
    return std::find(sel.begin(), sel.end(), c) != sel.end() ? sel : std::vector<std::string>{c};
}

void Interfaz::Biblioteca() {
    if (!m.perdido.empty()) {
        std::string n;
        for (const auto& x : m.perdido) n += (n.empty() ? "" : " y ") + x.first;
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
        if (rec) { const auto x = m.perdido; m.perdido.clear(); m.Reproduce(x.begin()->first, &x); cam = x.begin()->first[0]; nodo = -1; }
        if (fuera) m.perdido.clear();
    }
    if (m.EnPlayback()) {
        Tarjeta t("play", 0x24303d, 8);
        Bot b;
        b.fondo = kAzul;
        b.texto = 0xffffff;
        b.h = 32;
        b.w = 96;
        if (Boton(m.pausado ? "Reproducir" : "Pausa", b)) m.Pausa(!m.pausado);
        ImGui::SameLine(0, P(12));
        ImGui::BeginGroup();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        std::string n = m.cams[0].play;
        if (!m.cams[1].play.empty()) n += (n.empty() ? "" : "  +  ") + m.cams[1].play;
        const bool dos = !m.cams[0].play.empty() && !m.cams[1].play.empty();
        Txt(n, kTexto, 13, true);
        Txt(dos ? "En sync por timecode" : std::string("Solo cámara ") + (m.cams[0].play.empty() ? "B" : "A") + " · la otra sigue en directo", 0xb4babf, 11);
        ImGui::PopStyleVar();
        ImGui::EndGroup();
        ImGui::SameLine(0, P(14));
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x - P(140), y = p.y + P(14);
        if (w > 0) {
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w, y + P(4)), C(0x3f4c5a), P(2));
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w * (float)m.Progreso(), y + P(4)), C(kAzulClaro), P(2));
        }
        Derecha(P(126));
        b.fondo = kCampo2;
        b.texto = kTexto;
        b.w = 126;
        if (Boton("Volver a directo", b)) { m.VuelveADirecto(); nodo = -1; }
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
    const float x0 = ImGui::GetCursorPosX(), total = ImGui::GetContentRegionAvail().x, der_ = P(120 + 82 + 150 + 12 + (sel.size() > 1 ? 210 : 0));
    const std::string ruta = m.pr.NombreRuta(foco), cuantos = Clips(lista.size());
    const float tr = std::min(ImGui::CalcTextSize(ruta.c_str()).x + P(2), std::max(P(20), total - der_ - P(70)));
    TxtCorto(ruta, tr, 0xc4c9ce, 13, false, 28);
    if (total - der_ - tr > P(60)) { ImGui::SameLine(0, P(10)); TxtFila(cuantos, kGris2); }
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
        ImGui::SetCursorPosX(x0 + total - P(120 + 82 + 150 + 12));
    }
    std::vector<std::string> vs;
    for (const auto& v : m.pr.vistas) vs.push_back(v.first);
    const bool cambiada = !orden.empty() && orden != m.pr.vistas[vista];
    const int e = Desplegable("vista", vista + (cambiada ? " *" : ""), vs, 120, 28, kCampo, "Vistas de columnas guardadas");
    if (e >= 0) { vista = vs[e]; orden.clear(); nombreVista = vista; }
    ImGui::SameLine();
    b = Bot();
    b.w = 82;
    b.fondo = editaCol ? kAzul : kCampo;
    b.tip = "Añadir, quitar y guardar columnas";
    if (Boton(editaCol ? "Listo" : "Columnas", b)) { editaCol = !editaCol; nombreVista = vista; }
    ImGui::SameLine();
    Texto("busca", busca, 150, 28, "Buscar");
    if (editaCol) {
        Tarjeta t("edcol", 0x24303d, 6);
        std::vector<std::string> lib, ids;
        const auto cols = Columnas();
        for (const auto& c : kCampos)
            if (std::find(cols.begin(), cols.end(), c.id) == cols.end()) { lib.push_back(c.nombre); ids.push_back(c.id); }
        const int k = Desplegable("mas", "+ Columna", lib, 120, 28);
        if (k >= 0) { orden = cols; orden.push_back(ids[k]); }
        ImGui::SameLine();
        TxtFila("Arrastra las cabeceras para ordenarlas", 0xb4babf, 12);
        Derecha(P(250));
        TxtFila("Vista", 0xb4babf, 12);
        ImGui::SameLine();
        Texto("nomv", nombreVista, 130);
        ImGui::SameLine();
        b = Bot();
        b.fondo = kAzul;
        b.texto = 0xffffff;
        b.tip = "Con otro nombre crea una vista nueva";
        if (Boton("Guardar", b) && !nombreVista.empty()) {
            m.pr.vistas[nombreVista] = cols;
            vista = nombreVista;
            orden.clear();
            Avisa("Vista «" + vista + "» guardada");
        }
    }
    Tabla(lista);
}

void Interfaz::Tabla(const std::vector<int>& lista) {
    const auto cols = Columnas();
    if (cols.empty()) return;
    ImGui::PushStyleColor(ImGuiCol_TableRowBg, 0);
    ImGui::PushStyleColor(ImGuiCol_TableBorderLight, C(0x2a2d30));
    ImGui::PushFont(normal, 12 * S);
    std::string quita, reproduce;
    // El nombre lleva las columnas: al cambiarlas, la tabla empieza de nuevo con sus anchos
    std::string idt = "t";
    for (const auto& c : cols) idt += c;
    if (ImGui::BeginTable(idt.c_str(), (int)cols.size(), ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_NoPadOuterX,
                          ImVec2(0, ImGui::GetContentRegionAvail().y))) {
        for (const auto& c : cols) ImGui::TableSetupColumn(BuscaCampo(c)->nombre, ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableNextRow(0, P(28));
        for (int i = 0; i < (int)cols.size(); ++i) {
            ImGui::TableSetColumnIndex(i);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, C(kPanel));
            ImGui::PushID(i);
            const char* n = BuscaCampo(cols[i])->nombre;
            const ImVec2 t = ImGui::CalcTextSize(n), p = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("h", ImVec2(t.x + P(2), P(20)));
            ImGui::GetWindowDrawList()->AddText(p + ImVec2(0, (P(20) - t.y) / 2), C(kGris), n);
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) { ImGui::SetDragDropPayload("col", &i, sizeof(i)); ImGui::EndDragDropSource(); }
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("col")) {
                    const int de = *(const int*)pl->Data;
                    std::vector<std::string> v = cols;
                    if (de < (int)v.size()) { const std::string x = v[de]; v.erase(v.begin() + de); v.insert(v.begin() + i, x); orden = v; }
                }
                ImGui::EndDragDropTarget();
            }
            Tip("Arrastra para cambiarla de sitio");
            if (editaCol && cols.size() > 1) { ImGui::SameLine(0, P(2)); if (Equis("q", "Quitar columna", 16, 20, 0xff9b90)) quita = cols[i]; }
            ImGui::PopID();
        }
        for (int idx : lista) {
            Clip& c = m.pr.clips[idx];
            ImGui::PushID(c.id.c_str());
            ImGui::TableNextRow(0, P(42));
            const bool jug = m.Cam(c.Cam()).play == c.id, s = std::find(sel.begin(), sel.end(), c.id) != sel.end();
            if (jug || s) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, C(jug ? kSel : 0x33404d));
            for (int i = 0; i < (int)cols.size(); ++i) {
                const std::string& k = cols[i];
                const Campo* campo = BuscaCampo(k);
                ImGui::TableSetColumnIndex(i);
                const ImVec2 p = ImGui::GetCursorScreenPos();
                if (i == 0) {
                    ImGui::Selectable("##fila", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, P(34)));
                    if (ImGui::IsItemHovered()) {
                        if (ImGui::IsMouseClicked(0)) {
                            const ImGuiIO& io = ImGui::GetIO();
                            auto pos = [&](const std::string& id) { for (int q = 0; q < (int)lista.size(); ++q) if (m.pr.clips[lista[q]].id == id) return q; return -1; };
                            const int a = pos(ancla), z = pos(c.id);
                            if (io.KeyShift && a >= 0) {
                                sel.clear();
                                for (int q = std::min(a, z); q <= std::max(a, z); ++q) sel.push_back(m.pr.clips[lista[q]].id);
                            } else if (io.KeyCtrl || io.KeySuper) {
                                auto it = std::find(sel.begin(), sel.end(), c.id);
                                if (it != sel.end()) sel.erase(it); else sel.push_back(c.id);
                                ancla = c.id;
                            } else { sel = {c.id}; ancla = c.id; }
                        }
                        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                            if (!s) { sel = {c.id}; ancla = c.id; }
                            menu = "clip";
                            menuId = c.id;
                            abreMenu = true;
                        }
                    }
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
                };
                const std::string v = m.pr.Valor(c, k), clave = c.id + k;
                if (k == "th") {
                    ImGui::SetNextItemAllowOverlap();
                    const ImVec2 z(P(60), P(34));
                    ImGui::InvisibleButton("th", z);
                    ImDrawList* d = ImGui::GetWindowDrawList();
                    d->AddRectFilled(p, p + z, C(0x101112), P(4));
                    Imagen(m.Miniatura(c), c.miniW, 90, p, p + z, P(3));
                    if (jug) {
                        d->AddRect(p, p + z, C(kAzulClaro), P(4), 0, P(2));
                        Fuente f(10, true);
                        const ImVec2 t = ImGui::CalcTextSize("PLAY");
                        d->AddRectFilled(p + (z - t) * .5f - ImVec2(P(3), P(1)), p + (z + t) * .5f + ImVec2(P(3), P(1)), C(0x101112, .8f), P(3));
                        d->AddText(p + (z - t) * .5f, C(kAzulClaro), "PLAY");
                    }
                    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) reproduce = c.id;
                    Tip(m.pr.Juntos(c.id).size() == 2 ? "Doble clic: playback de las dos cámaras en sync" : "Doble clic: playback");
                } else if (k == "ban") {
                    ImGui::SetNextItemAllowOverlap();
                    if (ImGui::InvisibleButton("b", ImVec2(P(24), P(34)))) { const bool on = !c.bandera; for (const auto& x : ALos(c.id)) m.pr.Busca(x)->bandera = on; }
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
                    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + P(5)));
                    if (enfocaEd) { ImGui::SetKeyboardFocusHere(); enfocaEd = false; }
                    ImGui::SetNextItemAllowOverlap();
                    const bool intro = Texto("ed", textoEd, k == "com" ? 180.f : 70.f, 24, nullptr, kFondo, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) editando.clear();
                    else if (intro || ImGui::IsItemDeactivated()) {
                        for (const auto& x : ALos(c.id)) m.pr.Busca(x)->d[k] = textoEd;
                        editando.clear();
                    }
                } else {
                    const bool edita = campo->editable && !(c.falso && (k == "sc" || k == "sh" || k == "tk"));
                    if (edita) {
                        ImGui::SetNextItemAllowOverlap();
                        ImGui::InvisibleButton("t", ImVec2(std::max(P(k == "com" ? 90 : 26), ImGui::CalcTextSize(v.c_str()).x), P(34)));
                        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { editando = clave; textoEd = v == "—" ? "" : v; enfocaEd = true; }
                        Tip("Doble clic para cambiarlo. Con varios clips elegidos, se aplica a todos");
                        ImGui::SetCursorScreenPos(p);
                    }
                    linea(v == "—" && edita && k == "com" ? "" : v, kTexto);
                }
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
            if (ImGui::IsKeyChordPressed(ImGuiMod_Shortcut | ImGuiKey_A)) { sel.clear(); for (int i : lista) sel.push_back(m.pr.clips[i].id); }
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) sel.clear();
        }
        ImGui::EndTable();
    }
    ImGui::PopFont();
    ImGui::PopStyleColor(2);
    if (!quita.empty()) { orden = cols; orden.erase(std::find(orden.begin(), orden.end(), quita)); }
    if (!reproduce.empty()) { m.Reproduce(reproduce); cam = reproduce[0]; der = 0; nodo = -1; }
}

void Interfaz::LayoutsYDemas() {
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x;
    if (centro == 1) {
        const char* n[] = {"A | B", "Solo A", "Solo B"};
        const float cada = (w - 2 * P(12)) / 3;
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, P(12));
            Tarjeta t(n[i], kPanel, 10, 8, cada);
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(96));
            ImGui::Dummy(z);
            d = ImGui::GetWindowDrawList();
            d->AddRectFilled(p, p + z, C(0x101112), P(4));
            for (int k = 0; k < 2; ++k) {
                if (i == 1 + (1 - k)) continue;
                int iw, ih;
                m.Tamano(m.cams[k], iw, ih);
                const float me = p.x + z.x / 2;
                Imagen(m.Textura(m.cams[k], m.LookDe(m.cams[k]).salidas[0]), iw, ih, ImVec2(i == 0 && k ? me : p.x, p.y), ImVec2(i == 0 && !k ? me : p.x + z.x, p.y + z.y));
            }
            Txt(n[i], kTexto, 13, true);
            const bool on = m.monitores[0].layout == n[i];
            if (on) { Derecha(P(80)); Txt("En: monitor 1", kVerde, 11); }
            if (Boton("→ Monitor 1")) m.monitores[0].layout = n[i];
        }
        Hueco(1, 4);
        Parrafo("Los layouts propios, la cuadrícula y la referencia llegarán más adelante.", kGris2);
    } else if (centro == 2) {
        const float mitad = (w - P(16)) / 2;
        ImGui::BeginGroup();
        TxtFila("Rodaje", kTexto, 13, true, 22);
        struct { const char *k, *n; } g[] = {{"temp", "Temporada"}, {"ep", "Episodio"}, {"uni", "Unidad"}, {"d", "Día"}, {"sc", "Escena"}, {"sh", "Plano"}, {"tk", "Toma"},
                                             {"loc", "Localización"}, {"ie", "INT/EXT"}, {"dn", "Día/Noche"}};
        for (auto& x : g) {
            const float y = ImGui::GetCursorPosX();
            TxtFila(x.n, kGris, 13, false, 26);
            ImGui::SameLine();
            ImGui::SetCursorPosX(y + P(130));
            Texto(x.k, m.pr.claqueta[x.k], (mitad - P(130)) / S, 26);
        }
        Parrafo("El equipo se pone una vez en la ficha del rodaje (Proyectos).", kGris2);
        ImGui::EndGroup();
        ImGui::SameLine(0, P(16));
        ImGui::BeginGroup();
        const Camara& c = m.Cam(cam);
        TxtFila(std::string("Cámara ") + c.id + " · de la señal", kTexto, 13, true, 22);
        CaptureStatus s;
        if (c.vivo.cap) s = c.vivo.cap->GetStatus();
        int fps;
        const std::pair<const char*, std::string> f[] = {{"Señal", c.vivo.cap ? MediaFileName(c.vivo.ruta) : "Carta de prueba"}, {"Formato", c.vivo.cap ? s.modeName : "1920x1080 · carta"},
            {"Códec", c.vivo.cap ? s.note : "—"}, {"Timecode", c.vivo.Tc(fps)}, {"Grabando", m.grabando ? "Sí" : "No"}, {"Modelo", c.modelo}, {"Curva", c.curva}, {"EI", c.ei}};
        for (const auto& x : f) {
            const float y = ImGui::GetCursorPosX();
            TxtFila(x.first, kGris, 13, false, 26);
            ImGui::SameLine();
            ImGui::SetCursorPosX(y + P(110));
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(mitad - P(110), P(26));
            ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(kBarra), P(4));
            ImGui::GetWindowDrawList()->PushClipRect(p, p + z, true);
            ImGui::GetWindowDrawList()->AddText(p + ImVec2(P(7), (z.y - ImGui::GetFontSize()) / 2), C(kTexto), x.second.c_str());
            ImGui::GetWindowDrawList()->PopClipRect();
            ImGui::Dummy(z);
        }
        ImGui::EndGroup();
    } else {
        const float cada = (w - P(12)) / 2;
        const char* n[] = {"Waveform", "Vectorscopio"};
        for (int i = 0; i < 2; ++i) {
            if (i) ImGui::SameLine(0, P(12));
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(cada, P(240));
            ImGui::Dummy(z);
            d->AddRectFilled(p, p + z, C(0x101112), P(6));
            d->AddRect(p, p + z, C(kLinea), P(6));
            d->AddText(p + ImVec2(P(10), P(9)), C(kGris2), (std::string(n[i]) + " · cámara " + cam).c_str());
            const char* t = "Aún no. Las piezas de los scopes ya están traídas";
            d->AddText(p + (z - ImGui::CalcTextSize(t)) * .5f, C(kGris2), t);
        }
    }
}

void Interfaz::Claqueta() {
    const ImVec2 o = ImGui::GetCursorScreenPos(), z(ImGui::GetWindowWidth(), P(43));
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(o, o + z, C(kBarra));
    d->AddLine(o, o + ImVec2(z.x, 0), C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(P(12), P(8)));
    TxtFila("Claqueta", kTexto, 13, true, 26);
    struct { const char *k, *n; float w; } f[] = {{"d", "Día", 40}, {"sc", "Escena", 48}, {"sh", "Plano", 40}, {"tk", "Toma", 44}, {"loc", "Localización", 150}, {"ie", "INT/EXT", 48}, {"dn", "Día/Noche", 56}};
    for (auto& x : f) {
        const float falta = ImGui::CalcTextSize(x.n).x + P(x.w + 20);
        ImGui::SameLine(0, P(14));
        if (ImGui::GetCursorScreenPos().x + falta > o.x + z.x) break;
        TxtFila(x.n, kGris, 13, false, 26);
        ImGui::SameLine(0, P(6));
        Texto(x.k, m.pr.claqueta[x.k], x.w, 26);
    }
}

// ------------------------------------------------------------------ color
void Interfaz::PanelColor() {
    ImGui::BeginChild("color", ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(6), P(8)));
    // cámaras: directo o clip en playback
    const float w = ImGui::GetContentRegionAvail().x, cada = (w - P(6)) / 2;
    const ImVec2 o = ImGui::GetCursorScreenPos();
    for (int i = 0; i < 2; ++i) {
        Camara& c = m.cams[i];
        const ImVec2 p = o + ImVec2(i * (cada + P(6)), 0), z(cada, P(46));
        ImGui::SetCursorScreenPos(p);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("cam", z)) { cam = c.id; nodo = -1; }
        ImDrawList* d = ImGui::GetWindowDrawList();
        const bool pl = !c.play.empty();
        d->AddRectFilled(p, p + z, C(pl ? kSel : 0x263428), P(6));
        if (cam == c.id) d->AddRect(p, p + z, C(kAcento), P(6), 0, P(2));
        d->PushClipRect(p, p + z - ImVec2(P(6), 0), true);
        {
            Fuente f(13, true);
            d->AddText(p + ImVec2(P(10), P(7)), C(kTexto), (pl ? "Clip " + c.play : std::string("Directo ") + c.id).c_str());
        }
        {
            Fuente f(11);
            d->AddText(p + ImVec2(P(10), P(25)), C(0xc4c9ce), (pl ? std::string("Cámara ") + c.id + " · playback" : c.privado ? "En privado" : c.modelo).c_str());
        }
        d->PopClipRect();
        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { cam = c.id; menu = pl ? "clip" : "live"; menuId = pl ? c.play : std::string(1, c.id); abreMenu = true; }
        Tip("Clic derecho para más opciones");
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, P(46)));
    Camara& c = m.Cam(cam);
    Bot b;
    if (c.play.empty() && c.privado) {
        Tarjeta t("priv", 0x3d3214, 8);
        Parrafo("Pruebas en privado: la LUT box sigue con el look enviado.", kAmbar);
        b.fondo = kAzul;
        b.texto = 0xffffff;
        b.h = 26;
        b.margen = 10;
        if (Boton("Enviar look", b)) { c.enviado = c.look; c.privado = false; }
        ImGui::SameLine();
        b.fondo = 0x4a4426;
        b.texto = kAmbar;
        if (Boton("Descartar pruebas", b)) { c.look = c.enviado; c.privado = false; }
    }
    if (!c.play.empty() && m.borrador.count(c.play)) {
        Tarjeta t("sucio", 0x24303d, 8);
        TxtFila("Look sin guardar", kTexto, 12, false, 26);
        ImGui::SameLine();
        b.h = 26;
        b.margen = 9;
        b.fondo = kCampo2;
        Derecha(P(202));
        if (Boton("Descartar", b)) m.borrador.erase(c.play);
        ImGui::SameLine();
        b.fondo = kAzul;
        b.texto = 0xffffff;
        b.w = -1;
        if (Boton("Guardar en el clip", b) && m.borrador.count(c.play)) { Clip* k = m.pr.Busca(c.play); k->look = m.borrador[c.play]; k->modificado = true; m.borrador.erase(c.play); }
    }
    const int v = Segmentos("vista", {"Con look", "Sin CDL", "Limpio"}, c.vista, {"Pipeline entero. Solo cambia tu monitor: la LUT box sigue igual", "Solo el paso a Rec 709 o el LUT. Solo cambia tu monitor", "La señal de la cámara en log. Solo cambia tu monitor"});
    if (v >= 0) c.vista = v;
    Look l = m.LookDe(c);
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
    if (cambia) m.PonLook(c, l);
    ImGui::PopStyleVar();
    ImGui::EndChild();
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
        ImGui::PushID(i);
        const bool fija = n.t == Nodo::Idt || n.EsSalida() || i == pri;
        const bool apagado = vista_ == 2 || (vista_ == 1 && (n.t == Nodo::Cdl || n.t == Nodo::Hue || n.t == Nodo::Curvas));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, apagado ? .35f : 1.f);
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
        Tip("Arrastra para cambiar el orden");
        const char* tipos[] = {"IDT", "CDL", "HUE", "CRV", "LUT", "ODT"};
        std::string nom = n.t == Nodo::Hue ? "Curvas de hue" : n.t == Nodo::Curvas ? "Curvas RGB" : n.nombre;
        if (n.t == Nodo::Odt) nom = n.nombre.substr(n.nombre.find(" · ") + 4);
        if (n.t == Nodo::Lut && n.nombre.empty()) nom = "Elige un LUT";
        const char* nota[] = {"", "CDL", "AMF", "solo LUT"};
        const unsigned cn[] = {kGris, kAzulClaro, 0xa8e0b4, kGris};
        const char* tn[] = {"", "Viaja en el CDL del clip, junto con los demás CDL", "No va en el CDL. Viaja en el AMF y en el LUT", "Solo para el vivo y el LUT exportado"};
        float x = p.x + z.x - (fija ? P(8) : P(26));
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
            d->AddText(ImVec2(p.x + P(8), p.y + (z.y - ImGui::GetFontSize()) / 2), C(0xc4c9ce, al), tipos[(int)n.t]);
        }
        const ImVec2 t = ImGui::CalcTextSize(nom.c_str());
        ImGui::RenderTextEllipsis(d, ImVec2(p.x + P(44), std::floor(p.y + (z.y - t.y) / 2)), ImVec2(x, p.y + z.y), x, nom.c_str(), nullptr, &t);
        if (!fija) { ImGui::SetCursorScreenPos(ImVec2(p.x + z.x - P(24), p.y)); if (Equis("q", "Quitar nodo", 24, 28)) quita = i; ImGui::SetCursorScreenPos(p); ImGui::Dummy(z); }
        ImGui::PopStyleVar();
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
        Parrafo("Sale de la cámara configurada en Montaje. Aquí se puede cambiar a mano.");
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
        Rotulo("LUT 3D");
        std::vector<std::string> op = m.Luts();
        op.push_back("");
        op.push_back("Cargar .cube…");
        const int r = Desplegable("lut", n.nombre.empty() ? "Elige un LUT" : n.nombre, op, 0);
        if (r == (int)op.size() - 1) {
            const std::string f = plat::ChooseFile("Cargar un LUT 3D", "LUT", "cube");
            std::string nom, err;
            if (!f.empty()) { if (m.CargaCube(f, nom, err)) { n.nombre = nom; cambia = true; } else m.error = "No se puede cargar el LUT: " + err; }
        } else if (r >= 0) { n.nombre = op[r]; cambia = true; }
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
        Bot b;
        b.h = 30;
        b.w = -1;
        std::vector<double>& v = n.c[cu];
        if (v.empty()) v.assign(hue ? 6 : 5, 0.0);
        if (Boton("A cero", b)) { std::fill(v.begin(), v.end(), 0.0); cambia = true; }
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(110));
        ImGui::InvisibleButton("cv", z);
        const float e = z.x / 296;
        auto X = [&](int i) { return p.x + (8 + i * 280.f / (v.size() - 1)) * e; };
        auto Yb = [&](int i) { return hue ? 55.f : 102 - i * 94.f / 4; };
        auto Y = [&](int i) { return p.y + P(Yb(i) - (float)v[i] * (hue ? 46 : 40)); };
        if (ImGui::IsItemActive()) {
            const ImVec2 q = ImGui::GetIO().MousePos;
            const int i = std::clamp((int)std::lround((q.x - p.x - 8 * e) / (280 * e) * (v.size() - 1)), 0, (int)v.size() - 1);
            v[i] = std::clamp((Yb(i) - (q.y - p.y) / S) / (hue ? 46.0 : 40.0), -1.0, 1.0);
            cambia = true;
        }
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, p + z, C(0x141516), P(6));
        if (hue && cu[0] == 'h') {
            const unsigned h[] = {0xe05a5a, 0xe0d05a, 0x5ae07a, 0x5ad0e0, 0x5a78e0, 0xd05ae0};
            for (int i = 0; i < 6; ++i) d->AddRectFilled(ImVec2(p.x + (8 + i * 46.7f) * e, p.y + P(102)), ImVec2(p.x + (8 + (i + 1) * 46.7f) * e, p.y + P(106)), C(h[i], .75f));
        }
        d->AddLine(ImVec2(p.x + 8 * e, p.y + P(55)), ImVec2(p.x + 288 * e, p.y + P(55)), C(0x2e3236));
        for (int i = 0; i + 1 < (int)v.size(); ++i) d->AddLine(ImVec2(X(i), Y(i)), ImVec2(X(i + 1), Y(i + 1)), C(kAzulClaro), P(2));
        for (int i = 0; i < (int)v.size(); ++i) d->AddCircleFilled(ImVec2(X(i), Y(i)), P(4.5f), C(kTexto), 20);
        Parrafo("Las curvas se guardan con el look, pero en esta versión aún no cambian la imagen.", kAmbar);
    } else {
        const int r = Pestanas("modo", {"Lift Gamma Gain", "Ajustes"}, modo);
        if (r >= 0) modo = r;
        Mandos& g = n.g;
        const bool era = g.Cero();
        bool c = false;
        auto sat = [&] { c |= Barra("Saturación", g.sat, 0, 2, 1, ConComa(g.sat, 2), "Va aparte en el CDL. Doble clic para volver a cero"); };
        if (modo == 0) {
            struct R { const char* n; double* v; double min, max, cero, z; } rs[] = {{"Lift", g.lift, -.2, .2, 0, 400}, {"Gamma", g.gamma, .5, 1.5, 1, 200}, {"Gain", g.gain, .5, 1.5, 1, 400}};
            const float w = ImGui::GetContentRegionAvail().x, cada = P(92), paso = (w - cada) / 2;
            const ImVec2 o = ImGui::GetCursorScreenPos();
            for (int i = 0; i < 3; ++i) {
                R& q = rs[i];
                ImGui::PushID(i);
                const ImVec2 p = o + ImVec2(i * paso, 0), cn = p + ImVec2(cada / 2, P(42));
                ImGui::SetCursorScreenPos(p + ImVec2(P(4), 0));
                ImGui::InvisibleButton("rueda", ImVec2(P(84), P(84)));
                const double md = (q.v[0] + q.v[1] + q.v[2]) / 3;
                // La bola reparte entre canales sin mover la media: rojo a 0°, verde a 120° y azul a 240°
                if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 0)) {
                    const ImVec2 dd = ImGui::GetIO().MouseDelta;
                    const double fino = (ImGui::GetIO().KeyShift ? .1 : .35) / S / q.z;
                    for (int k = 0; k < 3; ++k) {
                        const double an = k * 2.0943951;
                        q.v[k] = std::clamp(q.v[k] + (dd.x * std::cos(an) - dd.y * std::sin(an)) * fino, q.min - .3, q.max + .3);
                    }
                    c = c || dd.x != 0 || dd.y != 0;
                }
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { for (int k = 0; k < 3; ++k) q.v[k] = md; c = true; }
                Tip("Arrastra la bola; con Mayúsculas, más fino. Doble clic: sin color");
                ImDrawList* d = ImGui::GetWindowDrawList();
                const int seg = 48;
                for (int s = 0; s < seg; ++s) {
                    const float a0 = -s * 6.2831853f / seg, a1 = -(s + 1.35f) * 6.2831853f / seg;
                    float cr, cg, cb;
                    ImGui::ColorConvertHSVtoRGB((float)s / seg, .62f, .84f, cr, cg, cb);
                    d->PathArcTo(cn, P(39), a0, a1, 3);
                    d->PathStroke(ImGui::GetColorU32(ImVec4(cr, cg, cb, 1)), 0, P(6));
                }
                double bx = 0, by = 0;
                for (int k = 0; k < 3; ++k) { bx += (q.v[k] - md) * std::cos(k * 2.0943951); by -= (q.v[k] - md) * std::sin(k * 2.0943951); }
                bx *= q.z / 1.5;
                by *= q.z / 1.5;
                const double lg = std::hypot(bx, by);
                if (lg > 31) { bx *= 31 / lg; by *= 31 / lg; }
                d->AddLine(cn - ImVec2(P(5), 0), cn + ImVec2(P(5), 0), C(0x3a3e42));
                d->AddLine(cn - ImVec2(0, P(5)), cn + ImVec2(0, P(5)), C(0x3a3e42));
                d->AddCircleFilled(cn + ImVec2(P((float)bx), P((float)by)), P(4.5f), C(kTexto), 20);
                {
                    Fuente f(13, true);
                    d->AddText(ImVec2(cn.x - ImGui::CalcTextSize(q.n).x / 2, p.y + P(89)), C(kTexto), q.n);
                }
                ImGui::SetCursorScreenPos(p + ImVec2(P(2), P(108)));
                double x = md;
                if (BarraSola("aro", x, q.min, q.max, P(88))) { for (int k = 0; k < 3; ++k) q.v[k] += x - md; c = true; }
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { for (int k = 0; k < 3; ++k) q.v[k] = q.cero; c = true; }
                Tip("Los tres canales a la vez. Doble clic para volver a cero");
                {
                    Fuente f(11);
                    const std::string t = ConComa(q.v[0], 2) + " " + ConComa(q.v[1], 2) + " " + ConComa(q.v[2], 2);
                    d->AddText(ImVec2(cn.x - ImGui::CalcTextSize(t.c_str()).x / 2, p.y + P(128)), C(kGris), t.c_str());
                }
                ImGui::PopID();
            }
            ImGui::SetCursorScreenPos(o);
            ImGui::Dummy(ImVec2(w, P(144)));
            sat();
        } else {
            auto sg = [](double x) { return (x > .004 ? "+" : "") + ConComa(x, 2); };
            c |= Barra("Exposición", g.exp, -3, 3, 0, sg(g.exp) + " stops", "En stops. Doble clic para volver a cero");
            c |= Barra("Contraste", g.con, .5, 1.5, 1, ConComa(g.con, 2), "Gira sobre el gris medio. Doble clic para volver a cero");
            c |= Barra("Temperatura", g.temp, -1, 1, 0, sg(g.temp), "Frío a la izquierda, cálido a la derecha. Doble clic para volver a cero");
            c |= Barra("Tinte", g.tinte, -1, 1, 0, sg(g.tinte), "Verde a la izquierda, magenta a la derecha. Doble clic para volver a cero");
            sat();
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

void Interfaz::PanelSalida() {
    Txt("Monitor 1 · ventana", kTexto, 13, true);
    Monitor& mo = m.monitores[0];
    Rotulo("Layout");
    const std::vector<std::string> ly = {"A | B", "Solo A", "Solo B"}, dr = {"SDR", "HDR"};
    int r = Desplegable("lay", mo.layout, ly, 0);
    if (r >= 0) mo.layout = ly[r];
    Rotulo("Salida del look");
    r = Desplegable("dr", mo.rango, dr, 0);
    if (r >= 0) mo.rango = dr[r];
    Rotulo("Ahora muestra");
    std::string t;
    for (const auto& c : m.cams) t += (t.empty() ? "" : " · ") + std::string(1, c.id) + ": " + (!c.play.empty() ? c.play : c.privado ? "privado" : "directo");
    Txt(t);
    Hueco(1, 4);
    Bot b;
    b.fondo = kAzul;
    b.texto = 0xffffff;
    b.w = -1;
    b.h = 32;
    if (Boton(monitorAbierto[0] ? "Cerrar la ventana del monitor" : "Abrir la ventana del monitor", b)) monitorAbierto[0] = !monitorAbierto[0];
    Parrafo("Arrástrala a otra pantalla y haz doble clic para verla entera. Esc la devuelve a ventana.");
    Parrafo("Cada cámara ocupa su hueco del layout, en directo, en playback o en privado. Durante el playback, el directo no cambia.");
}

void Interfaz::BarraInferior() {
    const ImVec2 o = ImGui::GetCursorScreenPos(), z(ImGui::GetWindowWidth(), P(52));
    ImGui::GetWindowDrawList()->AddRectFilled(o, o + z, C(kBarra));
    ImGui::GetWindowDrawList()->AddLine(o, o + ImVec2(z.x, 0), C(kLinea));
    ImGui::SetCursorScreenPos(o + ImVec2(P(16), P(9)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(12), 0));
    Bot b;
    b.h = 34;
    b.r = 6;
    b.negrita = true;
    b.tip = "Cambiar de proyecto, carpetas y CDL que llegan";
    if (Boton(m.pr.nombre.c_str(), b)) pantalla = Proyectos;
    ImGui::SameLine();
    TxtFila("Día " + m.pr.claqueta["d"], kGris, 13, false, 34);
    const std::string rec = m.grabando ? "Grabando A · B" : "Trigger armado A · B";
    float w = P(546) + ImGui::CalcTextSize(rec.c_str()).x;
    ImGui::SetCursorScreenPos(ImVec2(std::max(o.x + P(300), o.x + z.x - w), o.y + P(9)));
    TxtFila("Privado", kGris, 12, false, 34);
    Tip("Ves tus pruebas en tu monitor sin que lleguen a la LUT box. Al apagarlo, se envía el look");
    for (auto& c : m.cams) {
        ImGui::SameLine(0, P(6));
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, o.y + P(9)));
        b = Bot();
        b.w = 38;
        b.h = 34;
        b.r = 6;
        b.negrita = true;
        b.borde = c.privado ? 0xf2b84b : 0x3a3e42;
        b.fondo = c.privado ? 0x3d3214 : kCaja;
        b.texto = c.privado ? kAmbar : kTexto;
        b.tip = "Ves tus pruebas en tu monitor sin que lleguen a la LUT box. Al apagarlo, se envía el look";
        if (Boton(c.id == 'A' ? "A##p" : "B##p", b)) { c.privado = !c.privado; c.enviado = c.look; cam = c.id; }
    }
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, o.y + P(9)));
    b = Bot();
    b.h = 34;
    b.r = 6;
    b.borde = m.grabando ? 0xc0392b : 0x3a3e42;
    b.fondo = m.grabando ? 0x3a1f1c : kCaja;
    b.tip = m.grabando ? "Para y guarda los clips en la biblioteca" : "Simula el trigger: crea un clip por cámara con el tramo de vídeo que dure";
    if (Boton(("●  " + rec).c_str(), b)) m.Graba(!m.grabando);
    if (m.grabando) { Fuente f(13); ImGui::GetWindowDrawList()->AddText(ImGui::GetItemRectMin() + ImVec2(P(12), (P(34) - ImGui::CalcTextSize("●").y) / 2), C(0xff5a4a), "●"); }
    for (const char* n : {"Stream Deck", "Tangent"}) {
        ImGui::SameLine();
        b = Bot();
        b.h = 28;
        b.r = 14;
        b.fondo = kCaja;
        b.texto = kGris2;
        b.margen = 10;
        b.tip = kAun;
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, o.y + P(12)));
        Boton(n, b);
    }
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, o.y + P(9)));
    b = Bot();
    b.h = 34;
    b.r = 6;
    b.texto = 0xc4c9ce;
    b.tip = "Cámaras, salidas, cajas y rangos";
    if (Boton("Montaje", b)) pantalla = Montaje;
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, o.y + P(9)));
    b.tip = "Ajustes del programa y del proyecto";
    if (Boton("Ajustes", b)) pantalla = Ajustes;
    ImGui::PopStyleVar();
}

// ------------------------------------------------------------------ menús y ventanas
void Interfaz::Exporta(const std::vector<std::string>& v, const std::string& t) {
    expClips = v;
    expTitulo = t;
    if (op.carpeta.empty()) {
#ifdef _WIN32
        const char* h = getenv("USERPROFILE");
        op.carpeta = std::string(h ? h : ".") + "\\Documents\\Project X\\Exportar";
#else
        const char* h = getenv("HOME");
        op.carpeta = std::string(h ? h : ".") + "/Documents/Project X/Exportar";
#endif
    }
    exportando = true;
}
void Interfaz::PegaLook(const std::vector<std::string>& v) {
    for (const auto& x : v) m.PonLookClip(x, m.portapapeles);
}

void Interfaz::Menus() {
    if (abreMenu) { ImGui::OpenPopup("menu"); abreMenu = false; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(5), P(5)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    if (ImGui::BeginPopup("menu")) {
        auto titulo = [](const std::string& t) { Hueco(1, 4); ImGui::Indent(P(9)); TxtCorto(t, P(220), kGris, 11); ImGui::Unindent(P(9)); Hueco(1, 4); };
        const char* cargar = "Cargar CDL, ALE, EDL o AMF…";
        if (menu == "live") {
            Camara& c = m.Cam(menuId[0]);
            titulo("Directo · cámara " + menuId);
            if (Item("Elegir archivo de vídeo…", true, "Hace de señal de cámara, para probar sin tarjeta")) EligeArchivo(c);
            if (Item("Volver a la carta de prueba", c.vivo.cap != nullptr)) c.vivo.Abre("");
            if (Item("Copiar look")) { m.portapapeles = c.look; m.hayPortapapeles = true; }
            if (Item("Pegar look", m.hayPortapapeles)) m.PonLook(c, m.portapapeles);
            Item(cargar, false, kAun);
            if (Item("Guardar en Looks")) { Look l = c.look; l.nombre += " · " + std::string(1, c.id); m.pr.looks.push_back(l); Avisa("Look guardado en la biblioteca"); }
            if (Item("Reset color", true, "Pone el CDL y las curvas a cero. Deja IDT, LUT y ODT")) { Look l = c.look; ResetColor(l); m.PonLook(c, l); }
        } else if (menu == "clip" && m.pr.Busca(menuId)) {
            const auto l = ALos(menuId);
            const bool uno = l.size() == 1;
            const Clip k = *m.pr.Busca(menuId);
            const Look lk = m.borrador.count(menuId) ? m.borrador[menuId] : k.look;
            titulo(uno ? menuId : Clips(l.size()));
            if (uno) {
                if (Item("Reproducir", true, "Lo mismo que doble clic en la miniatura")) { m.Reproduce(menuId); cam = menuId[0]; der = 0; nodo = -1; }
                for (char q : {'A', 'B'})
                    if (Item((std::string("Usar look en directo · cámara ") + q).c_str(), true, "Pasa a la cámara y a su LUT box, salvo que esté en privado")) {
                        m.Cam(q).look = lk;
                        if (!m.Cam(q).privado) m.Cam(q).enviado = lk;
                    }
                if (Item("Copiar look", true, "Pipeline, nodos, CDL y LUT")) { m.portapapeles = lk; m.hayPortapapeles = true; }
            }
            if (Item(uno ? "Pegar look" : ("Pegar look en los " + std::to_string(l.size())).c_str(), m.hayPortapapeles)) PegaLook(l);
            if (Item("Reset color", true, "Pone el CDL y las curvas a cero. Deja IDT, LUT y ODT"))
                for (const auto& x : l) { Look q = m.borrador.count(x) ? m.borrador[x] : m.pr.Busca(x)->look; ResetColor(q); m.PonLookClip(x, q); }
            Item(cargar, false, kAun);
            if (uno && Item("Guardar en Looks")) { m.pr.looks.push_back(lk); Avisa("Look guardado en la biblioteca"); }
            if (Item("Marcar como claqueta", true, "Se marca como esté puesto en Ajustes › Grabación")) for (const auto& x : l) { Clip* q = m.pr.Busca(x); q->falso = false; q->etiqueta = 6; }
            const bool todos = std::all_of(l.begin(), l.end(), [&](const std::string& x) { return m.pr.Busca(x)->falso; });
            if (Item(todos ? "No es clip falso" : "Marcar como clip falso", true, todos ? "Recupera escena, plano y toma. No cambia el número de las demás tomas" : "Se marca como esté puesto en Ajustes › Grabación"))
                for (const auto& x : l) { Clip* q = m.pr.Busca(x); q->falso = !todos; q->etiqueta = todos ? -1 : 0; }
            if (Item(uno ? "Exportar…" : ("Exportar " + Clips(l.size()) + "…").c_str())) Exporta(l, uno ? menuId : Clips(l.size()));
        } else if (menu == "et") {
            const auto l = ALos(menuId);
            titulo("Etiqueta · " + (l.size() == 1 ? menuId : Clips(l.size())));
            for (int i = 0; i < (int)m.pr.etiquetas.size(); ++i)
                if (Item(("●  " + m.pr.etiquetas[i].nombre + "##" + std::to_string(i)).c_str(), true, nullptr, m.pr.etiquetas[i].color)) for (const auto& x : l) m.pr.Busca(x)->etiqueta = i;
            if (Item("Sin etiqueta")) for (const auto& x : l) m.pr.Busca(x)->etiqueta = -1;
        } else if (menu == "grupo") {
            std::vector<std::string> l;
            for (int i : m.pr.DeRuta(menuId)) l.push_back(m.pr.clips[i].id);
            const bool raiz = menuId.find('\x1f') == std::string::npos;
            const std::string nom = m.pr.NombreRuta(menuId);
            titulo(nom);
            if (Item(("Exportar " + Clips(l.size()) + "…").c_str(), !l.empty())) Exporta(l, nom);
            Item(cargar, false, kAun);
            if (raiz) {
                auto g = std::find_if(m.pr.grupos.begin(), m.pr.grupos.end(), [&](const Grupo& x) { return x.id == menuId; });
                if (g != m.pr.grupos.end()) {
                    const Grupo copia = *g;
                    if (Item("Editar grupo…")) { ed = copia; editaGrupo = true; }
                    if (Item("Duplicar grupo")) { Grupo x = copia; x.id = "g" + std::to_string(m.pr.grupos.size() + 100); x.nombre += " copia"; m.pr.grupos.push_back(x); }
                    else if (Item("Eliminar grupo", m.pr.grupos.size() > 1, "No borra ningún clip")) { m.pr.grupos.erase(g); foco = m.pr.grupos[0].id; sel.clear(); }
                }
            } else if (Item("Seleccionar todos")) { foco = menuId; sel = l; centro = 0; }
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
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(36));
        ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(kPanel), P(6));
        ImGui::SetCursorScreenPos(p + ImVec2(P(10), P(10)));
        bool nada = false;
        ImGui::BeginDisabled(!on);
        Casilla("c", n, on ? *on : nada, tip);
        ImGui::EndDisabled();
        if (sl) { ImGui::SetCursorScreenPos(p + ImVec2(z.x - P(236), P(3))); const int r = Desplegable("o", ops[*sl], ops, 230); if (r >= 0) *sl = r; }
        else if (!nota.empty()) { Fuente f(12); ImGui::SetCursorScreenPos(p + ImVec2(z.x - ImGui::CalcTextSize(nota.c_str()).x - P(10), P(10))); Txt(nota, kGris, 12); }
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(z);
        ImGui::PopID();
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(4)));
    int sinAces = 0;
    for (const Clip* c : v) sinAces += !c->look.Aces();
    fila("cdl", "CDL", &op.cdl, "", "Todos los nodos CDL de cada clip, unidos en uno", {".cdl, uno por clip", ".cc, uno por clip", ".ccc, uno para todos"}, &op.cdlTipo);
    fila("amf", "AMF", &op.amf, sinAces ? std::to_string(sinAces) + " sin ACES no lo llevan" : "Uno por salida", "La cadena ACES entera. De momento, ACES 2.0, LogC4 y sin curvas ni LUT");
    fila("edl", "EDL · ColorTrace", &op.edl, "", "Todos los CDL dentro de un EDL. En DaVinci, clic derecho en el timeline: ColorTrace from CDL. Si después pide un CCC, cancela", {"Uno por cámara y rollo", "Uno para todos"}, &op.edlTipo);
    fila("csv", "CSV de metadatos", &op.csv, "Para DaVinci", "En DaVinci: File › Import Metadata To › Media Pool. Marca nombre, timecode, Reel Name y los metadatos personalizados");
    for (const char* n : {"AMF · DaVinci workflow", "Imagen de referencia", "LUT 3D", "ALE", "Informe PDF"}) fila(n, n, nullptr, "Aún no", kAun);
    ImGui::PopStyleVar();
    Hueco(1, 2);
    Rotulo("Carpeta");
    Texto("dir", op.carpeta, 580 - 40 - 84, 30);
    ImGui::SameLine();
    Bot b;
    b.fondo = kCampo2;
    b.h = 30;
    b.w = -1;
    if (Boton("Elegir…", b)) { const std::string f = plat::ChooseFolder("Dónde guardar"); if (!f.empty()) op.carpeta = f; }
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
    const auto arch = PreparaExportar(m.pr, v, op, notas);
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
    for (const Clip* c : v) fuera += TieneCurvasOLut(c->look);
    if (fuera) Parrafo((fuera == 1 ? "1 clip lleva" : std::to_string(fuera) + " clips llevan") + std::string(" curvas o LUT que no caben en un CDL"), kAmbar);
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
    ImGui::BeginDisabled(arch.empty());
    if (Boton(te.c_str(), b)) {
        std::string err;
        if (EscribeExportar(arch, op.carpeta, err)) { Avisa(std::to_string(arch.size()) + " archivos en " + op.carpeta); m.error.clear(); plat::OpenFolder(op.carpeta); }
        else m.error = "No se ha podido exportar: " + err;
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
        abiertos.insert(ed.id);
        editaGrupo = false;
    }
    if (!editaGrupo) ImGui::CloseCurrentPopup();
    CierraDialogo();
}

// ------------------------------------------------------------------ montaje
void Interfaz::EligeArchivo(Camara& c) {
    const std::string f = plat::ChooseFile((std::string("Vídeo que hace de cámara ") + c.id).c_str(), "Vídeo e imagen", "mov;mp4;m4v;mxf;mkv;dpx;tif;tiff;png;jpg");
    if (f.empty()) return;
    if (!c.vivo.Abre(f)) m.error = MediaFileName(f) + ": " + c.vivo.error;
    else m.error.clear();
}
void Interfaz::Suelta(const std::vector<std::string>& a, float x, float) {
    // Dos archivos, uno por cámara; uno solo, a la cámara de esa mitad de la ventana
    std::vector<std::string> v;
    for (const auto& f : a) if (IsMediaFile(f)) v.push_back(f);
    if (v.empty()) return;
    if (pantalla == Proyectos) { if (IsStillImageFile(v[0])) m.PonLogo(v[0]); return; }
    for (size_t i = 0; i < v.size() && i < 2; ++i) {
        Camara& c = v.size() > 1 ? m.cams[i] : m.cams[pantalla == Montaje ? (x > ImGui::GetIO().DisplaySize.x / 2 ? 1 : 0) : (cam == 'B' ? 1 : 0)];
        if (!c.vivo.Abre(v[i])) m.error = MediaFileName(v[i]) + ": " + c.vivo.error;
    }
}

namespace {
bool Cabecera(const char* titulo, const std::string& sub, const char* boton, bool azul) {
    const ImVec2 o = ImGui::GetCursorScreenPos(), z(ImGui::GetWindowWidth(), P(52));
    ImGui::GetWindowDrawList()->AddRectFilled(o, o + z, C(kBarra));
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
    const bool r = Boton(boton, b) || (!ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) && ImGui::IsKeyPressed(ImGuiKey_Escape));
    ImGui::SetCursorScreenPos(o + ImVec2(0, P(53)));
    return r;
}
}  // namespace

void Interfaz::PantallaMontaje() {
    if (Cabecera("Montaje", m.pr.nombre, "Listo", true)) pantalla = Principal;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(16), P(16)));
    ImGui::BeginChild("mont", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    if (!m.error.empty()) Aviso(m.error, 0xff9b90, 0x3a1f1c);
    const float cada = (ImGui::GetContentRegionAvail().x - P(14)) / 2;
    for (int i = 0; i < 2; ++i) {
        if (i) ImGui::SameLine(0, P(14));
        Tarjeta t(i ? "B" : "A", kPanel, 16, 10, cada, kLinea);
        Puesto(m.cams[i]);
    }
    Hueco(1, 8);
    {
    Tarjeta t("mon", kPanel, 12, 10, 0, kLinea);
    TxtFila("Tus monitores", kTexto, 14, true, 30);
    const std::vector<std::string> ly = {"A | B", "Solo A", "Solo B"}, dr = {"SDR", "HDR"};
    int quita = -1;
    for (int i = 0; i < (int)m.monitores.size(); ++i) {
        Monitor& mo = m.monitores[i];
        ImGui::PushID(i);
        ImGui::SameLine(0, P(14));
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float w = P(82 + 92 + 76 + 96 + (i ? 30 : 0));
        if (p.x + w > ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - P(16)) ImGui::NewLine();
        TxtFila("Monitor " + std::to_string(i + 1), kTexto, 13, true, 30);
        ImGui::SameLine();
        int r = Desplegable("lay", mo.layout, ly, 86, 30, kCampo2, "Qué enseña");
        if (r >= 0) mo.layout = ly[r];
        ImGui::SameLine();
        r = Desplegable("dr", mo.rango, dr, 70, 30, kCampo2, "SDR o HDR, si el look tiene las dos");
        if (r >= 0) mo.rango = dr[r];
        ImGui::SameLine();
        Bot b;
        b.h = 30;
        b.w = 92;
        b.fondo = monitorAbierto[i] ? kAzul : kCampo2;
        b.tip = "Sin tarjeta, el monitor sale en una ventana. Arrástrala a otra pantalla y haz doble clic";
        if (Boton(monitorAbierto[i] ? "Cerrar" : "Ver ventana", b)) monitorAbierto[i] = !monitorAbierto[i];
        if (i) { ImGui::SameLine(0, 0); if (Equis("q", "Quitar monitor", 26, 30)) quita = i; }
        ImGui::PopID();
    }
    if (quita > 0) { m.monitores.erase(m.monitores.begin() + quita); for (int i = quita; i < 3; ++i) monitorAbierto[i] = monitorAbierto[i + 1]; monitorAbierto[3] = false; }
    ImGui::SameLine(0, P(14));
    Bot b;
    b.h = 30;
    b.transparente = true;
    b.borde = 0x4a5056;
    b.texto = 0xb4babf;
    if (m.monitores.size() < 4 && Boton("+ Monitor", b)) { Monitor x; x.layout = "Solo B"; m.monitores.push_back(x); }
    }
    ImGui::EndChild();
}

void Interfaz::Puesto(Camara& c) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 o = ImGui::GetCursorScreenPos();
    d->AddRectFilled(o, o + ImVec2(P(28), P(28)), C(c.id == 'A' ? 0x7fb3f0 : 0xf0c27f), P(6));
    {
        Fuente f(14, true);
        const char s[2] = {c.id, 0};
        d->AddText(o + (ImVec2(P(28), P(28)) - ImGui::CalcTextSize(s)) * .5f, C(0x101112), s);
    }
    ImGui::SetCursorScreenPos(o + ImVec2(P(38), P(6)));
    Txt(std::string("Cámara ") + c.id, kTexto, 15, true);
    CaptureStatus st;
    if (c.vivo.cap) st = c.vivo.cap->GetStatus();
    const std::string e = !c.vivo.error.empty() ? "Sin señal" : "● " + (c.vivo.cap ? st.modeName : std::string("Carta de prueba"));
    { Fuente f(12); Derecha(ImGui::CalcTextSize(e.c_str()).x); }
    Txt(e, c.vivo.error.empty() ? kVerde : 0xff9b8a, 12);
    ImGui::SetCursorScreenPos(o + ImVec2(0, P(42)));
    const float w = ImGui::GetContentRegionAvail().x, wi = std::floor((w - P(14)) * .555f), hi = std::floor(wi * 9 / 16);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("img", ImVec2(wi, hi));
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) EligeArchivo(c);
    Tip("Doble clic para elegir un archivo de vídeo, o suéltalo aquí");
    d->AddRectFilled(p, p + ImVec2(wi, hi), C(0x0c0d0e), P(6));
    int iw, ih;
    m.Tamano(c, iw, ih);
    Imagen(m.Textura(c, m.LookDe(c).salidas[0]), iw, ih, p, p + ImVec2(wi, hi), P(5));
    {
        Fuente f(12);
        const std::string t = c.vivo.cap ? MediaFileName(c.vivo.ruta) : "Carta de prueba";
        const ImVec2 tz = ImGui::CalcTextSize(t.c_str());
        d->AddRectFilled(p + ImVec2(P(8), hi - tz.y - P(14)), p + ImVec2(std::min(wi - P(8), tz.x + P(22)), hi - P(8)), C(0x101112, .85f), P(4));
        d->PushClipRect(p, p + ImVec2(wi - P(12), hi), true);
        d->AddText(p + ImVec2(P(15), hi - tz.y - P(11)), C(kTexto), t.c_str());
        d->PopClipRect();
    }
    ImGui::SetCursorScreenPos(p + ImVec2(wi + P(14), 0));
    ImGui::BeginGroup();
    std::vector<std::string> mods;
    int im = 0;
    for (const auto& x : Modelos()) { if (x.first == c.modelo) im = (int)mods.size(); mods.push_back(x.first); }
    const float wd = (w - wi - P(14)) / S;
    auto idt = [&] { for (auto& n : c.look.nodos) if (n.t == Nodo::Idt) n.nombre = IdtDe(c); if (!c.privado) c.enviado = c.look; };
    Rotulo("Modelo", "Lo pones tú; la señal solo confirma");
    int r = Desplegable("mod", c.modelo, mods, wd, 30, 0x2e3236);
    if (r >= 0) { c.modelo = mods[r]; c.curva = Modelos()[r].second[0]; im = r; idt(); }
    Rotulo("Curva y gamut", "Las curvas que tiene ese modelo");
    r = Desplegable("cur", c.curva, Modelos()[im].second, wd, 30, 0x2e3236);
    if (r >= 0) { c.curva = Modelos()[im].second[r]; idt(); }
    Rotulo("EI", "Cambia la IDT solo en LogC3");
    const std::vector<std::string> eis = {"200", "400", "800", "1600", "3200"};
    r = Desplegable("ei", c.ei, eis, wd * .4f, 30, 0x2e3236);
    if (r >= 0) c.ei = eis[r];
    Txt("IDT en ACES: ", kGris, 12);
    ImGui::SameLine(0, 0);
    TxtCorto(IdtDe(c), ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - P(16) - ImGui::GetCursorScreenPos().x, kTexto, 12);
    if (c.curva.find("LogC3") == 0 && c.ei != "800") Txt("De momento, LogC3 se calcula a EI 800", kAmbar, 12);
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos(ImVec2(p.x, std::max(p.y + hi, ImGui::GetItemRectMax().y) + P(12)));
    Rotulo("Por dónde entra");
    Bot b;
    b.fondo = c.vivo.cap ? kAzul : kCampo;
    b.texto = c.vivo.cap ? 0xffffff : kTexto;
    b.h = 32;
    b.tip = "Un vídeo o una imagen hace de señal SDI, en bucle y con su timecode. Es para probar sin tarjeta";
    if (Boton("Archivo de vídeo…", b)) EligeArchivo(c);
    ImGui::SameLine();
    b.fondo = c.vivo.cap ? kCampo : kAzul;
    b.texto = c.vivo.cap ? kTexto : 0xffffff;
    b.tip = "Grises, colores y tonos de piel en LogC4. La de la B es algo más fría, para tener algo que igualar";
    if (Boton("Carta de prueba", b)) c.vivo.Abre("");
    ImGui::SameLine();
    ImGui::BeginDisabled();
    b.fondo = kCampo;
    b.texto = kTexto;
    b.tip = "Llegará con la entrada de tarjeta";
    Boton("SDI · KONA y Duo 2", b);
    ImGui::EndDisabled();
    if (c.vivo.rep && !c.vivo.rep->IsStill()) {
        const bool on = c.vivo.rep->Playing();
        b = Bot();
        b.h = 32;
        b.fondo = kCampo2;
        ImGui::SameLine();
        if (Boton(on ? "Pausa" : "Reproducir", b)) c.vivo.rep->SetPlaying(!on);
        double t = c.vivo.rep->Position();
        if (BarraSola("pos", t, 0, std::max(.04, c.vivo.rep->Duration()), ImGui::GetContentRegionAvail().x)) c.vivo.rep->Seek(t);
    }
    // LUT box: se elige y se guarda, sin conectar todavía
    Hueco(1, 2);
    p = ImGui::GetCursorScreenPos();
    d->AddLine(p, p + ImVec2(w, 0), C(kLinea));
    Hueco(1, 6);
    Txt("LUT box", kTexto, 13, true);
    ImGui::SameLine(0, P(10));
    Txt(c.caja == "no" ? "El look solo se ve por el monitor" : "Sin conectar: aún no funciona en esta versión", kAmbar, 12);
    const std::pair<const char*, const char*> cj[] = {{"cb", "AJA ColorBox"}, {"b1", "FSI BoxIO · canal 1"}, {"b2", "FSI BoxIO · canal 2"}, {"is", "TVLogic IS-mini"}, {"co", "Teradek COLR"}, {"no", "Sin LUT box"}};
    std::vector<std::string> cn;
    std::string act;
    for (const auto& x : cj) { cn.push_back(x.second); if (c.caja == x.first) act = x.second; }
    ImGui::BeginGroup();
    Rotulo("Caja");
    r = Desplegable("caja", act, cn, w / S * .555f, 32, 0x2e3236);
    if (r >= 0) c.caja = cj[r].first;
    ImGui::EndGroup();
    ImGui::SameLine(0, P(14));
    ImGui::BeginGroup();
    Rotulo("IP");
    Texto("ip", c.ip, 0, 32, nullptr, 0x2e3236);
    ImGui::EndGroup();
    const bool sin = c.caja == "no", suya = c.manda == "Caja";
    const float w3 = (w - P(28)) / 3 / S;
    auto seg = [&](const char* id, const char* n, std::string& v, const std::vector<std::string>& o, bool on, const char* tip) {
        ImGui::BeginGroup();
        Rotulo(n, tip);
        const int q = Segmentos(id, o, v == o[0] ? 0 : 1, {}, 28, on, w3);
        ImGui::EndGroup();
        if (q >= 0) v = o[q];
    };
    seg("manda", "Quién manda en el rango", c.manda, {"Programa", "Caja"}, !sin, "Si manda el programa, se impone a lo que diga la app del fabricante y avisa si alguien lo cambia");
    ImGui::SameLine(0, P(14));
    seg("entra", "Entra · cámara", c.entra, {"Legal", "Full"}, !sin && !suya, "Cómo llega la señal de la cámara a la caja");
    ImGui::SameLine(0, P(14));
    seg("sale", "Sale · monitor", c.sale, {"Legal", "Full"}, !sin && !suya, "Cómo sale hacia el router y los monitores");
    TxtFila("Recibe", kGris, 12, false, 30);
    ImGui::SameLine();
    const std::vector<std::string> dr = {"SDR", "HDR"};
    r = Desplegable("rec", c.recibe, dr, 80, 30, 0x2e3236, "Si el look tiene SDR y HDR, cuál de las dos recibe esta caja");
    if (r >= 0) c.recibe = dr[r];
    const std::string& otra = m.cams[c.id == 'A' ? 1 : 0].caja;
    ImGui::SameLine();
    TxtFila(sin ? "" : suya ? "El programa lee el rango de la caja, pero no lo cambia." : c.caja[0] == 'b' && otra[0] == 'b' ? "Las dos cámaras en una BoxIO: el LUT baja de 33 a 17 puntos." : "", kGris, 12, false, 30);
}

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
    if (ImGui::InvisibleButton("logo", z)) { const std::string f = plat::ChooseFile("Elegir el logo", "Imagen", "png;jpg;jpeg;tif;tiff"); if (!f.empty()) m.PonLogo(f); }
    const bool enc = ImGui::IsItemHovered();
    Tip("Clic para elegirlo, o arrastra aquí una imagen. Los informes aún no salen en esta versión");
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

void Interfaz::PantallaProyectos() {
    if (Cabecera("Proyectos", "", "Abrir proyecto", true)) { pantalla = Principal; m.GuardaFicha(); }
    const ImVec2 o = ImGui::GetCursorScreenPos();
    const float alto = ImGui::GetContentRegionAvail().y;
    ImGui::GetWindowDrawList()->AddRectFilled(o, o + ImVec2(P(270), alto), C(kPanel));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(12), P(12)));
    ImGui::BeginChild("lista", ImVec2(P(270), alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    const std::pair<std::string, std::string> pr[] = {{m.pr.nombre, "Abierto · día " + m.pr.claqueta["d"] + " · " + Clips(m.pr.clips.size())}, {"Rodaje anterior", "12 días · 1.840 clips"}, {"Pruebas de cámara", "1 día · 24 clips"}};
    for (int i = 0; i < 3; ++i) {
        const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(54));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("p", z)) proyecto = i;
        ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(i == proyecto ? kSel : kCaja), P(8));
        { Fuente f(13, true); ImGui::GetWindowDrawList()->AddText(p + ImVec2(P(12), P(10)), C(kTexto), pr[i].first.c_str()); }
        { Fuente f(12); ImGui::GetWindowDrawList()->AddText(p + ImVec2(P(12), P(30)), C(0xb4babf), pr[i].second.c_str()); }
        ImGui::PopID();
    }
    Bot b;
    b.transparente = true;
    b.borde = 0x4a5056;
    b.texto = 0xb4babf;
    b.w = -1;
    b.h = 36;
    b.r = 8;
    b.tip = kAun;
    ImGui::BeginDisabled();
    Boton("+ Proyecto", b);
    Boton("Añadir una carpeta de proyecto", b);
    ImGui::EndDisabled();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(o + ImVec2(P(270), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(20)));
    ImGui::BeginChild("det", ImVec2(0, alto), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    Txt(pr[proyecto].first, kTexto, 18, true);
    Hueco(1, 2);
    Aviso("En esta versión solo se guarda la ficha del rodaje. Los clips son inventados y vuelven a su sitio al cerrar el programa.", kAmbar, 0x33301f);
    if (!m.error.empty()) Aviso(m.error, 0xff9b90, 0x3a1f1c);
    Hueco(1, 4);
    if (proyecto == 0) { Ficha(); Hueco(1, 8); }
    {
        Tarjeta t("carp", kPanel, 14, 10, P(330), kLinea);
        Txt("Su carpeta", kTexto, 13, true);
        Tip("Copiar esta carpeta es copiar el proyecto entero");
        struct { const char *n, *d; int k; } f[] = {{pr[proyecto].first.c_str(), "Se puede copiar entera", 0}, {"Proyecto", "Looks, metadatos y ajustes", 1}, {"Clips", "Una carpeta por día", 1}, {"Día 03", "ProRes grabados", 2}, {"Capturas", "", 1},
                                                    {"Looks y LUT", "Con los LUT que usan los clips", 1}, {"Importar", "CDL, ALE, EDL y AMF", 1}, {"Exportar", "Solo cuando los pides", 1}, {"Copias", "Cada 5 minutos", 1}};
        for (auto& x : f) {
            const ImVec2 p = ImGui::GetCursorScreenPos(), z(ImGui::GetContentRegionAvail().x, P(26));
            if (!strcmp(x.n, "Importar")) ImGui::GetWindowDrawList()->AddRectFilled(p, p + z, C(kSel), P(5));
            ImGui::SetCursorScreenPos(p + ImVec2(P(8 + x.k * 18.f), P(5)));
            Txt(x.n, kTexto, 13, x.k == 0);
            ImGui::SameLine(0, P(8));
            TxtCorto(x.d, ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - P(16) - ImGui::GetCursorScreenPos().x, kGris, 12);
            ImGui::SetCursorScreenPos(p);
            ImGui::Dummy(z);
        }
    }
    ImGui::SameLine(0, P(18));
    {
        Tarjeta t("llegan", kPanel, 14, 10, 0, kLinea);
        Txt("CDL y AMF que llegan", kTexto, 13, true);
        struct F { const char *a, *c, *p, *e; bool ok; } f[] = {{"Dia_03.ale", "A012C004", "Nombre", "Aplicado", true}, {"Dia_03.ale", "A012C006", "Nombre", "Aplicado", true}, {"Dia_03.ale", "B008C006", "Nombre", "Aplicado", true},
            {"Dia_03.ale", "A012C007", "Rollo A012 y timecode", "Aplicado", true}, {"Proyecto_Dia3_B008C007_1.amf", "B008C007", "Nombre dentro del AMF", "Aplicado", true}, {"Dia_03.ale", "B008C005", "Nombre", "Lo retocaste tú", false},
            {"Dia_03.ale", "A012C002", "Nombre", "Llegan dos distintos", false}, {"Montaje.edl", "—", "Solo timecode", "Encaja con A y con B", false}, {"A099C001.cdl", "—", "—", "No hay ningún clip así", false}};
        int ok = 0;
        for (auto& x : f) ok += x.ok;
        const int r = Pestanas("fil", {"Todos · 9", "Aplicados · " + std::to_string(ok), "Por revisar · " + std::to_string(9 - ok)}, filtroImp);
        if (r >= 0) filtroImp = r;
        if (ImGui::BeginTable("imp", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableNextRow();
            for (const char* h : {"Llega en", "Clip", "Reconocido por", "Estado"}) { ImGui::TableNextColumn(); Txt(h, kGris, 12); }
            for (auto& x : f) {
                if ((filtroImp == 1 && !x.ok) || (filtroImp == 2 && x.ok)) continue;
                ImGui::TableNextRow(0, P(28));
                ImGui::TableNextColumn(); Txt(x.a, kTexto, 12);
                ImGui::TableNextColumn(); Txt(x.c, kTexto, 12);
                ImGui::TableNextColumn(); Txt(x.p, 0xb4babf, 12);
                ImGui::TableNextColumn(); Txt(x.e, x.ok ? kVerde : kAmbar, 12);
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
}

void Interfaz::PantallaAjustes() {
    if (Cabecera("Ajustes", "", "Cerrar", false)) pantalla = Principal;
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
        Parrafo("Qué hace el programa cuando la cámara graba un clip muy corto. Funciona ya con la grabación simulada.", kGris, 13);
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
        Parrafo("La carpeta y el códec de grabación llegarán con la grabación real.", kGris2);
    } else if (ajuste == "etiquetas") {
        Parrafo("Qué significa cada color en este proyecto. A la derecha, el color que se escribe en Clip Color del CSV para DaVinci.", kGris, 13);
        const std::vector<std::string> dv = {"Orange", "Apricot", "Yellow", "Lime", "Olive", "Green", "Teal", "Navy", "Blue", "Purple", "Violet", "Pink", "Tan", "Beige", "Brown", "Chocolate"};
        for (int i = 0; i < (int)m.pr.etiquetas.size(); ++i) {
            auto& e = m.pr.etiquetas[i];
            ImGui::PushID(i);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddCircleFilled(p + ImVec2(P(8), P(15)), P(8), C(e.color), 24);
            ImGui::SetCursorScreenPos(p + ImVec2(P(28), 0));
            Texto("n", e.nombre, ImGui::GetContentRegionAvail().x / S - 180, 30);
            ImGui::SameLine();
            const int r = Desplegable("d", e.davinci, dv, 0);
            if (r >= 0) e.davinci = dv[r];
            ImGui::PopID();
        }
    } else if (ajuste == "proyecto") {
        Parrafo("El pipeline va en cada look y los FPS en la entrada de cada cámara.", kGris, 13);
        nombre("Nombre");
        Texto("np", m.pr.nombre, 0, 30);
        nombre("Unidad");
        Texto("nu", m.pr.claqueta["uni"], 0, 30);
    } else if (ajuste == "general") {
        nombre("Gráficos");
        TxtFila(m.error.empty() ? "Funcionando" : m.error, kTexto, 13, false, 30);
        nombre("Carpeta de ajustes");
        Bot b;
        b.h = 30;
        if (Boton("Abrir", b)) { std::string c = plat::ConfigPath(""); plat::OpenFolder(c); }
    } else if (ajuste == "atajos") {
        const std::pair<const char*, const char*> a[] = {{"Elegir varios clips", "Mayúsculas o Ctrl/Cmd"}, {"Elegir todos", "Ctrl/Cmd + A"}, {"Ajuste fino en bolas y barras", "Mayúsculas"}, {"Volver a cero un mando", "Doble clic"},
                                                         {"Monitor a pantalla completa", "Doble clic o F en su ventana"}, {"Salir de pantalla completa", "Esc"}};
        for (const auto& x : a) { nombre(x.first); TxtFila(x.second, kTexto, 13, false, 30); }
    } else if (ajuste == "exportar") {
        Parrafo("Lo que sale marcado al abrir la ventana de Exportar.", kGris, 13);
        Casilla("c1", "CDL", op.cdl);
        Casilla("c2", "AMF", op.amf);
        Casilla("c3", "EDL · ColorTrace", op.edl);
        Casilla("c4", "CSV de metadatos", op.csv);
    } else {
        Parrafo("Este apartado aún no funciona en esta versión.", kGris, 13);
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
}
