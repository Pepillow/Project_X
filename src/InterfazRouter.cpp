// La ventana del router de vídeo: qué recibe cada destino, combinaciones con nombre, y qué se mueve solo con «Privado».
#include <algorithm>

#include "Interfaz.h"

using namespace ui;

namespace {
std::string Nombre(const std::vector<std::string>& v, int i, const char* que) {
    if (i < 0) return "Nada";
    return i < (int)v.size() && !v[i].empty() ? v[i] : que + std::string(" ") + std::to_string(i + 1);
}
}  // namespace

void Interfaz::VentanaRouter() {
    if (!AbreVentana("v_router", 940, 640)) return;
    const EstadoRouter& r = m.rou;
    ConfigRouter& c = m.router;
    if (Cabecera("Router de vídeo", "", "Listo", true)) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(P(24), P(16)));
    ImGui::BeginChild("cont", ImGui::GetContentRegionAvail(), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(P(8), P(8)));

    // ---- cuál es
    const std::vector<std::string> marcas = {"Ninguno", "Blackmagic Videohub", "AJA Kumo"};
    const std::vector<const char*> ids = {"", "vh", "kumo"};
    int k = 0;
    for (int i = 0; i < 3; ++i) if (c.marca == ids[i]) k = i;
    ImGui::BeginGroup();
    Rotulo("Router");
    const int q = Desplegable("marca", marcas[k], marcas, 210);
    if (q >= 0) c.marca = ids[q];
    ImGui::EndGroup();
    if (k) {
        ImGui::SameLine();
        ImGui::BeginGroup();
        Rotulo("IP");
        Texto("ip", c.ip, 150, 30, "172.16.10.30");
        ImGui::EndGroup();
        if (k == 2) {
            ImGui::SameLine();
            ImGui::BeginGroup();
            Rotulo("Contraseña", "Solo si el Kumo la tiene puesta. Se guarda en este ordenador");
            Texto("clave", c.clave, 130, 30, "", kCampo, ImGuiInputTextFlags_Password);
            ImGui::EndGroup();
        }
        ImGui::SameLine(0, P(14));
        ImGui::BeginGroup();
        Rotulo(" ");
        TxtCorto(c.ip.empty() ? "Falta la IP" : r.dentro ? (r.modelo.empty() ? "Conectado" : "Conectado · " + r.modelo) + (r.nota.empty() ? "" : " · " + r.nota) : r.nota.empty() ? "Conectando…" : r.nota, ImGui::GetContentRegionAvail().x, r.dentro && r.nota.empty() ? kVerde : kAmbar, 13, false, 30);
        ImGui::EndGroup();
    } else Parrafo("Con el router conectado, «Privado» mueve solo tu monitor, y las combinaciones se ponen con un clic o desde el Stream Deck.");
    if (k) {
        Hueco(1, 2);
        std::vector<std::string> de = {"Nada"}, en = {"Nada"};
        for (int i = 0; i < (int)r.salidas.size(); ++i) de.push_back(Nombre(r.salidas, i, "Salida"));
        for (int i = 0; i < (int)r.entradas.size(); ++i) en.push_back(Nombre(r.entradas, i, "Entrada"));
        // ---- lo que se mueve solo
        TxtFila("Con «Privado»", kTexto, 13, true, 22);
        ImGui::SameLine();
        TxtCorto("Tu monitor pasa a la tarjeta en privado y en playback, y vuelve a la LUT box al salir. Los demás destinos no se tocan", ImGui::GetContentRegionAvail().x, kGris, 12, false, 22);
        const float an = std::floor((ImGui::GetContentRegionAvail().x / S - 90 - 24) / 3);
        for (auto& cm : m.cams) {
            ImGui::PushID(cm.id);
            const bool pri = &cm == &m.cams[0];
            ImGui::BeginGroup();
            if (pri) Rotulo(" ");
            TxtFila(std::string("Cámara ") + cm.id, kTexto, 13, false, 30);
            ImGui::EndGroup();
            struct { const char *id, *n, *tip; int* v; bool dest; } f[] = {{"mon", "Tu monitor", "Si dos cámaras comparten monitor, sigue a la elegida en Color", &cm.cruce.monitor, true},
                                                                         {"caja", "En directo recibe", "La entrada del router donde está la salida de la LUT box de esta cámara", &cm.cruce.caja, false},
                                                                         {"tarj", "En privado y en playback", "La entrada del router donde está la salida de la tarjeta con tu layout", &cm.cruce.tarjeta, false}};
            for (int i = 0; i < 3; ++i) {
                ImGui::SameLine(P(90) + i * P(an + 8));
                ImGui::BeginGroup();
                if (pri) Rotulo(f[i].n, f[i].tip);
                const int x = Desplegable(f[i].id, Nombre(f[i].dest ? r.salidas : r.entradas, *f[i].v, f[i].dest ? "Salida" : "Entrada"), f[i].dest ? de : en, an);
                if (x >= 0) *f[i].v = x - 1;
                ImGui::EndGroup();
            }
            ImGui::PopID();
        }
        ImGui::GetWindowDrawList()->AddLine(ImGui::GetCursorScreenPos(), ImGui::GetCursorScreenPos() + ImVec2(ImGui::GetContentRegionAvail().x, 0), C(kLinea));
        Hueco(1, 1);
        // ---- combinaciones
        const float alto = std::max(P(180), ImGui::GetContentRegionAvail().y);
        ImGui::BeginChild("combs", ImVec2(P(230), alto));
        Rotulo("Combinaciones", "Clic derecho para cambiarles el nombre o quitarlas. También están en el Stream Deck y en los atajos de teclado");
        int quita = -1;
        for (int i = 0; i < (int)c.comb.size(); ++i) {
            auto& x = c.comb[i];
            ImGui::PushID(i);
            if (rouEd == i) {
                if (rouFoco) { ImGui::SetKeyboardFocusHere(); rouFoco = false; }
                Texto("n", rouNombre, ImGui::GetContentRegionAvail().x / S, 30);
                const bool acaba = ImGui::IsItemDeactivated();
                if (acaba) {
                    if (!rouNombre.empty() && std::none_of(c.comb.begin(), c.comb.end(), [&](const ConfigRouter::Comb& y) { return &y != &x && y.nombre == rouNombre; })) x.nombre = rouNombre;
                    rouEd = -1;
                }
            } else {
                const bool on = m.EsComb(x);
                Bot b;
                b.w = -1;
                b.h = 30;
                b.r = 5;
                b.izquierda = true;
                b.fondo = on ? kAzul : kCampo;
                b.texto = on ? 0xffffff : kTexto;
                ImGui::BeginDisabled(!r.dentro);
                if (Boton((x.nombre + "##c").c_str(), b)) m.Combina(x.nombre);
                ImGui::EndDisabled();
                if (ImGui::BeginPopupContextItem("menu")) {
                    if (ImGui::MenuItem("Cambiar nombre")) { rouEd = i; rouNombre = x.nombre; rouFoco = true; }
                    if (ImGui::MenuItem("Guardar como está ahora", nullptr, false, r.dentro)) x.ruta = RutaAhora();
                    if (ImGui::MenuItem("Quitar")) quita = i;
                    ImGui::EndPopup();
                }
            }
            ImGui::PopID();
        }
        if (quita >= 0) c.comb.erase(c.comb.begin() + quita);
        Bot g;
        g.w = -1;
        g.h = 30;
        g.r = 5;
        g.transparente = true;
        g.borde = 0x4a5056;
        g.texto = 0xb4babf;
        g.tip = "Guarda lo que recibe ahora cada destino marcado";
        ImGui::BeginDisabled(!r.dentro);
        if (Boton("+ Guardar esta", g)) {
            int n = (int)c.comb.size() + 1;
            auto hay = [&](const std::string& s) { return std::any_of(c.comb.begin(), c.comb.end(), [&](const ConfigRouter::Comb& y) { return y.nombre == s; }); };
            while (hay("Combinación " + std::to_string(n))) ++n;
            c.comb.push_back({"Combinación " + std::to_string(n), RutaAhora()});
            rouEd = (int)c.comb.size() - 1;
            rouNombre = c.comb.back().nombre;
            rouFoco = true;
        }
        ImGui::EndDisabled();
        ImGui::EndChild();
        ImGui::SameLine(0, P(20));
        // ---- los cruces
        ImGui::BeginChild("cruces", ImVec2(0, alto));
        Rotulo("Qué recibe cada destino ahora", "Los que quites de la izquierda no entran en las combinaciones que guardes");
        for (int i = 0; i < (int)r.salidas.size(); ++i) {
            ImGui::PushID(i);
            bool entra = !c.fuera.count(i);
            const float y = ImGui::GetCursorPosY();
            ImGui::SetCursorPosY(y + P(7));
            if (Casilla("e", "", entra, "Entra en las combinaciones que guardes")) { if (entra) c.fuera.erase(i); else c.fuera.insert(i); }
            ImGui::SameLine(P(30));
            ImGui::SetCursorPosY(y);
            TxtCorto(de[i + 1], P(170), kTexto, 13, false, 30);
            ImGui::SameLine(P(210));
            const int va = i < (int)r.ruta.size() ? r.ruta[i] : -1;
            const bool fija = i < (int)r.fija.size() && r.fija[i];
            ImGui::BeginDisabled(fija);
            const std::vector<std::string> op(en.begin() + 1, en.end());
            const int x = Desplegable("r", va < 0 ? "?" : Nombre(r.entradas, va, "Entrada"), op, ImGui::GetContentRegionAvail().x / S - 6, 30, kCampo, fija ? "Bloqueado en el router" : nullptr);
            ImGui::EndDisabled();
            if (x >= 0) m.Cruza({{i, x}});
            ImGui::PopID();
        }
        if (!r.dentro) Parrafo("Sin conexión con el router.", kGris);
        ImGui::EndChild();
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && rouEd < 0) { pantalla = Principal; ImGui::CloseCurrentPopup(); }
    CierraDialogo();
}
std::vector<int> Interfaz::RutaAhora() const {
    std::vector<int> v = m.rou.ruta;
    for (int i : m.router.fuera) if (i >= 0 && i < (int)v.size()) v[i] = -1;
    return v;
}
