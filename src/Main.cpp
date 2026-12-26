// Project X: arranque, bucle principal y autoprueba (--selftest carpeta).
#include <functional>
#include <map>
#include <set>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <filesystem>
#include <fstream>
#include <vector>

#include "ColorGpu.h"
#include "Exportar.h"
#include "Carpeta.h"
#include "Escritor.h"
#include "Guardado.h"
#include "Importar.h"
#include "nucleo/FalseColor.h"
#include "Interfaz.h"
#include "Layouts.h"
#include "Motor.h"
#include "Platform.h"
#include "Simulada.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "nucleo/Compositor.h"
#include "nucleo/FalseColor.h"
#include "nucleo/VideoIO.h"

// ---- controles con el mismo identificador en un cuadro (solo en la autoprueba)
namespace {
std::map<ImGuiID, std::string> vistos;
std::set<std::string> repetidos;
std::string dondeUi;
}  // namespace
void ImGuiTestEngineHook_ItemAdd(ImGuiContext* c, ImGuiID id, const ImRect& r, const ImGuiLastItemData*) {
    if (!id || !c->CurrentWindow) return;
    char b[200];
    snprintf(b, sizeof(b), "%s (%.0f, %.0f)", c->CurrentWindow->Name, r.Min.x, r.Min.y);
    const auto i = vistos.emplace(id, b);
    if (!i.second && i.first->second != b) repetidos.insert(dondeUi + ": " + i.first->second + " y " + b);
}
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID, const char*, ImGuiItemStatusFlags) {}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID) { return nullptr; }

namespace {
struct Prueba {
    FILE* f = nullptr;
    int mal = 0;
    void Di(bool ok, const std::string& t) {
        if (!ok) ++mal;
        fprintf(f, "%s  %s\n", ok ? "bien" : "MAL ", t.c_str());
        fflush(f);
    }
};
std::string N(double v) { char b[32]; snprintf(b, sizeof(b), "%.3f", v); return b; }

// Error sobre 1023 entre la GPU y OpenColorIO
void Compara(Prueba& p, ColorGpu& c, int destino, const std::vector<float>& ref, const std::string& n, double tolMax, double tolMedia) {
    std::vector<float> v;
    int w = 0, h = 0;
    if (!c.Lee(destino, v, w, h) || v.size() != ref.size()) { p.Di(false, n + ": no se ha podido leer"); return; }
    double mx = 0, s = 0;
    size_t peor = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        double e = std::fabs((double)v[i] - ref[i]) * 1023 / std::max(1.0, std::fabs((double)ref[i]));
        if (!std::isfinite(e)) e = 1e9;
        if (e > mx) { mx = e; peor = i; }
        s += e;
    }
    s /= (double)v.size();
    p.Di(mx <= tolMax && s <= tolMedia, n + ": error medio " + N(s) + ", máximo " + N(mx) + " sobre 1023" + (mx > tolMax ? " (muestra " + std::to_string(peor / 3) + " canal " + std::to_string(peor % 3) + ": " + N(v[peor]) + " en vez de " + N(ref[peor]) + ")" : ""));
}

void PruebaColor(Prueba& p, ColorGpu& c, const ColorPaquete& q) {
    fprintf(p.f, "\n== Color en la GPU comparado con OpenColorIO %s\n", q.Texto("ocio").c_str());
    const auto log = q.Floats("ref/log"), cct = q.Floats("ref/cct");
    const int n = (int)log.size() / 3;
    c.Sube(log.data(), n, 1, 900);
    c.Sube(cct.data(), n, 1, 901);
    std::string err;
    auto pasa = [&](int src, const std::vector<PasoColor>& v, const std::string& nom) {
        err.clear();
        if (c.Procesa(c.Textura(src), n, 1, v, 902, err)) return true;
        p.Di(false, nom + ": " + err);
        return false;
    };
    auto tr = [](const std::string& id) { PasoColor x; x.tipo = PasoColor::Transforma; x.id = id; return x; };
    double lento = 0;
    for (const char* k : {"idt", "odt"})
        for (const auto& nom : q.Lineas(std::string(k) + "s")) {
            const std::string id = std::string(k) + "/" + nom;
            const auto t0 = std::chrono::steady_clock::now();
            const bool ok = pasa(k[0] == 'i' ? 900 : 901, {tr(id)}, id);
            lento = std::max(lento, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            if (ok) Compara(p, c, 902, q.Floats("ref/" + id), id, 1.0, 0.35);
        }
    {
        const auto antes = q.Floats("ref/gama/antes"), desp = q.Floats("ref/lmt/gama");
        const int m = (int)antes.size() / 3;
        double toca = 0;
        for (size_t i = 0; i < antes.size(); ++i) toca = std::max(toca, (double)std::fabs(antes[i] - desp[i]));
        c.Sube(antes.data(), m, 1, 903);
        err.clear();
        const bool ok = c.Procesa(c.Textura(903), m, 1, {tr("lmt/gama")}, 902, err);
        p.Di(ok && toca > .02, "la compresión de gama se aplica" + (err.empty() ? std::string() : ": " + err));
        if (ok) Compara(p, c, 902, desp, "compresión de gama de referencia de ACES 1.3", 1.0, 0.35);
        c.Libera(903);
    }
    p.Di(true, "la transformación más lenta de preparar tarda " + N(lento) + " s");
    for (int i = 0; i < 2; ++i) {
        const auto g = q.Floats("ref/cdl" + std::to_string(i));
        PasoColor x;
        x.tipo = PasoColor::CdlP;
        for (int k = 0; k < 3; ++k) { x.cdl.s[k] = g[k]; x.cdl.o[k] = g[3 + k]; x.cdl.p[k] = g[6 + k]; }
        x.cdl.sat = g[9];
        for (const char* v : {"2.0", "1.3"}) {
            const std::string o = v[0] == '2' ? kOdt2[0] : kOdt1[0], nom = std::string("LogC4 → ACEScct → CDL ") + (i ? "fuerte" : "suave") + " → ACES " + v + " Rec 709";
            if (pasa(900, {tr("idt/ARRI LogC4"), x, tr("odt/" + o)}, nom)) Compara(p, c, 902, q.Floats("ref/cadena" + std::to_string(i) + "/" + v), nom, 1.0, 0.35);
        }
    }
    // LUT 3D: el de la GPU contra el cálculo de referencia en la CPU
    Lut3D l;
    if (LoadCube(plat::BundledPath("ARRI LogC4 a Rec 709.cube"), l, err)) {
        PasoColor x;
        x.tipo = PasoColor::Lut;
        x.lut = c.CreaLut(l, err);
        std::vector<float> ref(log.size());
        for (int i = 0; i < n; ++i) ApplyLut(l, &log[i * 3], &ref[i * 3]);
        if (pasa(900, {x}, "LUT 3D")) Compara(p, c, 902, ref, "LUT 3D de 65 puntos, tetraédrica", 0.6, 0.2);
        c.BorraLut(x.lut);
    } else p.Di(false, "LUT de ARRI: " + err);
    for (int d : {900, 901, 902}) c.Libera(d);
}

void PruebaDatos(Prueba& p) {
    fprintf(p.f, "\n== Looks, nodos y exportación\n");
    Mandos g;
    p.Di(MandosACdl(g, true).Neutro(), "mandos a cero dan un CDL neutro");
    g.gain[0] = 1.2; g.lift[0] = 0.05; g.gamma[0] = 1.25;
    Cdl c = MandosACdl(g, true);
    p.Di(std::fabs(c.s[0] - 1.15) < 1e-9 && std::fabs(c.o[0] - .05) < 1e-9 && std::fabs(c.p[0] - .8) < 1e-9, "LGG a CDL: slope = gain - lift, offset = lift, power = 1/gamma");
    g = Mandos();
    g.con = 1.3;
    c = MandosACdl(g, true);
    p.Di(std::fabs(0.4136 * c.s[0] + c.o[0] - 0.4136) < 1e-9, "el contraste no mueve el gris medio");
    Cdl a, b;
    a.s[0] = 1.2; a.o[0] = .1; b.s[0] = .5; b.o[0] = -.02; b.sat = .8;
    c = Une(a, b);
    p.Di(std::fabs(c.s[0] - .6) < 1e-9 && std::fabs(c.o[0] - .03) < 1e-9 && std::fabs(c.sat - .8) < 1e-9, "dos nodos CDL seguidos se unen en uno");
    Proyecto pr = ProyectoDePrueba();
    Look l = pr.clips[0].look;
    const int i = AnadeNodo(l, Nodo::Cdl);
    p.Di(i == 2 && Destinos(l, "s1")[2] == Destino::Cdl, "un CDL nuevo queda junto a los demás y viaja en el CDL");
    const int j = AnadeNodo(l, Nodo::Curvas);
    p.Di(l.nodos[j].t == Nodo::Curvas && Destinos(l, "s1")[j] == Destino::Amf, "una curva antes de la ODT viaja en el AMF");
    const int k = MueveNodo(l, "s1", j, (int)l.nodos.size() - 1);
    p.Di(l.nodos[k].t == Nodo::Curvas && Destinos(l, "s1")[k] == Destino::SoloLut, "arrastrada detrás de la ODT, solo va al LUT");
    p.Di(MueveNodo(l, "s1", 0, 2) == 0 && l.nodos[0].t == Nodo::Idt, "la IDT no se mueve");
    {   // nodos apagados
        Look q = pr.clips[0].look;
        q.nodos[1].g = Mandos();
        q.nodos[1].g.sat = 1.3;
        const int cu = AnadeNodo(q, Nodo::Curvas), cd = AnadeNodo(q, Nodo::Cdl);
        q.nodos[cd].g.exp = 1;
        const int cv = MueveNodo(q, "s1", cu, cd);
        for (auto& n : q.nodos) if (n.t == Nodo::Curvas) n.c["m"] = {0, 0, .5, .7, 1, 1};
        auto lut = [](const std::string&) { return -1; };
        const Look con = q;
        auto donde = [&](Nodo t, int n) { for (int i : Secuencia(q, "s1")) if (q.nodos[i].t == t && !n--) return i; return -1; };
        const int c1 = donde(Nodo::Cdl, 0), c2 = donde(Nodo::Cdl, 1), k1 = donde(Nodo::Curvas, 0);
        q = Ordena(q, "s1");
        (void)cv;
        q.nodos[c1].apagado = true;
        p.Di(!IgualLook(q, con) && std::fabs(CdlDelClip(q, "s1").sat - 1) < 1e-9, "un CDL apagado no se exporta");
        q.nodos[c1].apagado = false;
        q.nodos[k1].apagado = true;
        const auto ps = PasosDe(q, "s1", 0, lut);
        p.Di(Destinos(q, "s1")[c2] == Destino::Cdl && Destinos(q, "s1")[k1] == Destino::Nada && std::none_of(ps.begin(), ps.end(), [](const PasoColor& x) { return x.tipo == PasoColor::Rgb; }), "una curva apagada ni se ve ni corta el CDL");
        q.nodos[k1].apagado = false;
        q.nodos[k1].copia = "n1";
        Filas f;
        PonLook(f, q);
        Look r;
        size_t i0 = 0;
        const auto v = LeeFilas(f.s);
        p.Di(LeeLook(v, i0, r) && IgualLook(q, r) && r.nodos[k1].copia == "n1", "y se guarda");
        bool en;
        Look t = q;
        t.nodos[k1].apagado = true;
        p.Di(Traslada(q, t, con, en).nodos[k1].apagado && en, "con las cámaras enlazadas se apaga en todas");
    }
    {   // copiar un nodo suelto a clips ya igualados
        Look de = pr.clips[0].look, a = de, b;
        const int n = AnadeNodo(de, Nodo::Cdl);
        de.nodos[n].g.temp = .4;
        const NodoCopiado c = CopiaNodo(de, n);
        for (auto& x : a.nodos) if (x.t == Nodo::Cdl) { x.g = Mandos(); x.g.exp = -.7; x.g.gain[1] = 1.1; }
        const int curva = AnadeNodo(a, Nodo::Curvas);
        a.nodos[curva].c["m"] = {0, 0, .5, .6, 1, 1};
        const Look era = a;
        int d = -1;
        p.Di(PegaNodo(a, c, &d) == Pegado::Puesto && a.nodos.size() == era.nodos.size() + 1 && a.nodos[d].g.temp == .4 && Destinos(a, "s1")[d] == Destino::Cdl, "un nodo pegado se une a los CDL del clip");
        bool resto = true;
        for (size_t i = 0, k = 0; i < era.nodos.size(); ++i, ++k) { if ((int)k == d) ++k; resto = resto && IgualNodo(era.nodos[i], a.nodos[k]); }
        const Cdl junto = CdlDelClip(a, "s1"), espera = Une(CdlDelClip(era, "s1"), MandosACdl(c.n.g, true));
        p.Di(resto && std::fabs(junto.o[0] - espera.o[0]) < 1e-9 && std::fabs(junto.s[1] - espera.s[1]) < 1e-9, "sin tocar lo que ya llevaba, y sale en su CDL");
        p.Di(PegaNodo(a, c) == Pegado::Estaba && a.nodos.size() == era.nodos.size() + 1, "y no se pega dos veces");
        // detrás de la ODT, y solo en HDR
        Look h = pr.clips[0].look;
        const std::string sh = AnadeSalida(h);
        int k = NodoEnSalida(h, AnadeNodo(h, Nodo::Cdl), sh, "s1");
        const NodoCopiado soloHdr = CopiaNodo(h, k);
        b = pr.clips[1].look;
        const size_t cuantos = b.nodos.size();
        p.Di(soloHdr.clase == "HDR" && PegaNodo(b, soloHdr) == Pegado::SinSalida && b.nodos.size() == cuantos, "uno que solo va en HDR no entra en un look sin HDR");
        AnadeSalida(b);
        p.Di(PegaNodo(b, soloHdr, &d) == Pegado::Puesto && SalidaCorta(NodoDeSalida(b, b.nodos[d].salida)).compare(0, 3, "HDR") == 0, "y en uno que la tiene, va solo en ella");
        Look f = pr.clips[0].look;
        k = AnadeNodo(f, Nodo::Curvas);
        f.nodos[k].c["m"] = {0, 0, .5, .6, 1, 1};
        k = MueveNodo(f, "s1", k, (int)f.nodos.size() - 1);
        const NodoCopiado fin = CopiaNodo(f, k);
        b = pr.clips[1].look;
        p.Di(fin.despues && PegaNodo(b, fin, &d) == Pegado::Puesto && Destinos(b, "s1")[d] == Destino::SoloLut, "el que va detrás de la ODT se pega detrás");
        p.Di(!CopiaNodo(f, 0).hay, "la IDT no se copia suelta");
    }
    const std::string h = AnadeSalida(l);
    p.Di(NumCdls(l) == 1, "con SDR y HDR el CDL es el mismo");
    const int x = AnadeNodo(l, Nodo::Cdl);
    const int y = NodoEnSalida(l, x, h, "s1");
    p.Di(NumCdls(l) == 2 && l.nodos[y].salida == h, "un CDL solo de HDR da un segundo CDL");
    QuitaSalida(l, h);
    p.Di(l.salidas.size() == 1 && NodoDeSalida(l, "s1"), "al quitar la salida HDR queda la SDR");
    PonPipeline(l, Pipe::Log);
    p.Di(l.nodos[0].t != Nodo::Idt && NodoDeSalida(l, "s1")->t == Nodo::Lut, "sin ACES: no hay IDT y la ODT pasa a ser un LUT");
    PonPipeline(l, Pipe::Aces13);
    p.Di(l.nodos[0].t == Nodo::Idt && NodoDeSalida(l, "s1")->nombre == kOdt1[0], "de vuelta a ACES 1.3 recupera IDT y ODT");
    p.Di(pr.DeRuta("g1\x1f" "3\x1f" "42").size() == 6, "el grupo Día 3 › Escena 42 tiene sus clips (el falso queda fuera)");
    p.Di(pr.Juntos("A012C007").size() == 2 && pr.Juntos("B008C005").size() == 1, "los clips de las dos cámaras se emparejan por timecode");
    p.Di(MenorNatural("2", "10") && !MenorNatural("10", "2"), "el plano 2 va antes que el 10");
    p.Di(TcMas("23:59:59:24", 1, 25) == "00:00:00:00" && TcMas("10:58:52:09", 34 * 24, 24) == "10:59:26:09", "las cuentas de timecode cuadran");
    std::vector<const Clip*> v;
    for (const auto& q : pr.clips) v.push_back(&q);
    OpcionesExportar o;
    o.edl = o.csv = true;
    std::vector<std::string> notas;
    const auto ar = PreparaExportar(pr, v, o, notas);
    int cdl = 0, amf = 0, edl = 0, csv = 0;
    for (const auto& q : ar) {
        const std::string e = q.nombre.substr(q.nombre.rfind('.'));
        cdl += e == ".cdl"; amf += e == ".amf"; edl += e == ".edl"; csv += e == ".csv";
    }
    p.Di(cdl == 12 && edl == 4 && csv == 1, "exporta un CDL por clip, un EDL por cámara y rollo y un CSV");
    p.Di(amf == 6 && notas.size() == 2, "AMF solo de los que pueden llevarlo, y avisa del resto");
    const std::string ed = TextoEdl("x", {v[0]});
    p.Di(ed.find("001  A012C007 V     C        10:58:52:09 10:59:26:09 01:00:00:00 01:00:34:00") != std::string::npos && ed.find("* FROM CLIP NAME: A012C007.mxf") != std::string::npos, "el EDL lleva timecode, salida exclusiva y nombre de clip");
    p.Di(ed.find("*ASC_SOP (1.020000 1.000000 0.970000)(-0.010000 0.000000 0.010000)(1.000000 1.000000 1.000000)") != std::string::npos, "el EDL lleva el CDL con 6 decimales y punto");
    const std::string cs = TextoCsv(pr, v);
    p.Di(cs.size() > 4 && (unsigned char)cs[0] == 0xFF && (unsigned char)cs[1] == 0xFE && cs[2] == 'F' && cs[3] == 0, "el CSV va en UTF-16 como el de DaVinci");
    Proyecto f1 = ProyectoDePrueba();
    f1.nombre = "Título, con coma";
    f1.equipo = {"dir", "foq"};
    f1.claqueta["dir"] = "Nombre Uno";
    f1.claqueta["foq"] = "Nombre Dos";
    f1.clips[0].d["foq"] = "Otro";
    Proyecto f2 = ProyectoDePrueba();
    f2.LeeFicha(f1.TextoFicha());
    p.Di(f2.nombre == f1.nombre && f2.equipo == f1.equipo && f2.claqueta["foq"] == "Nombre Dos", "la ficha del rodaje se guarda y se recupera");
    p.Di(f1.FaltaFicha() == 12, "cuenta los clips a los que les falta la ficha");
    f1.PonFicha();
    p.Di(f1.FaltaFicha() == 0 && f1.clips[0].D("foq") == "Otro" && f1.clips[1].D("foq") == "Nombre Dos", "la ficha rellena solo lo vacío");
    const std::string ct = TextoCsv(f1, {&f1.clips[1]});
    std::string pl;
    for (size_t q = 2; q < ct.size(); q += 2) pl += ct[q + 1] ? '?' : ct[q];
    auto campos = [](const std::string& l) { int n = 1; bool c = false; for (char q : l) { if (q == '"') c = !c; if (q == ',' && !c) ++n; } return n; };
    const size_t nl = pl.find("\r\n");
    p.Di(campos(pl.substr(0, nl)) == 38 && campos(pl.substr(nl + 2, pl.size() - nl - 4)) == 38, "el CSV lleva el mismo número de columnas en la cabecera y en los clips");
    p.Di(pl.find("Nombre Uno") != std::string::npos && pl.find("Focus Puller") != std::string::npos, "el equipo viaja en el CSV con los nombres de DaVinci");
    p.Di(Numero(-0.0000001) == "0.000000" && Numero(-0.05) == "-0.050000", "los números no salen como -0");
}

void PruebaMandos(Prueba& p) {
    fprintf(p.f, "\n== Ruedas y mandos de las mesas\n");
    Mandos g;
    g.lift[0] = .02; g.lift[1] = -.01; g.lift[2] = .03;
    g.gamma[0] = 1.1; g.gamma[1] = .92; g.gamma[2] = 1.03;
    g.gain[0] = 1.2; g.gain[1] = .97; g.gain[2] = 1.05;
    g.exp = .4; g.con = 1.1; g.sat = .9;
    double v[3][3], peor = 0;
    Ruedas(g, true, v);
    Mandos q = g;
    PonRuedas(q, true, v);
    for (int k = 0; k < 3; ++k) for (double d : {q.lift[k] - g.lift[k], q.gamma[k] - g.gamma[k], q.gain[k] - g.gain[k]}) peor = std::max(peor, std::fabs(d));
    p.Di(peor < 1e-12, "offset, power y slope son los mismos mandos: ida y vuelta sin cambios");
    Mandos z;
    const double s[3][3] = {{.03, .01, -.02}, {1.2, .9, 1.05}, {1.1, .95, 1.3}};
    PonRuedas(z, true, s);
    const Cdl c = MandosACdl(z, true);
    peor = 0;
    for (int k = 0; k < 3; ++k) for (double d : {c.o[k] - s[0][k], c.p[k] - s[1][k], c.s[k] - s[2][k]}) peor = std::max(peor, std::fabs(d));
    p.Di(peor < 1e-12, "y lo que marcan las ruedas es lo que sale en el CDL");
    {
        double w[3] = {1.1, 1, .9}, x, y, x2, y2;
        const Rueda& r = RuedaDe(false, 2);
        PosBola(w, r, x, y);
        MueveBola(w, r, .2, -.35);
        PosBola(w, r, x2, y2);
        p.Di(std::fabs(x2 - x - .2) < 1e-9 && std::fabs(y2 - y + .35) < 1e-9 && std::fabs((w[0] + w[1] + w[2]) / 3 - 1) < 1e-12, "la bola se mueve lo que se le pide y no cambia la luz media");
    }
    {   // los ángulos, medidos en una captura de las ruedas de DaVinci
        const struct { double grados; int mas, menos; const char* n; } c[] = {{124, 0, -1, "rojo"}, {178, -1, 2, "amarillo"}, {233, 1, -1, "verde"}, {300, -1, 0, "cian"}, {351, 2, -1, "azul"}, {58, -1, 1, "magenta"}};
        std::string mal;
        for (const auto& q : c) {
            double w[3] = {1, 1, 1};
            const double a = q.grados * 3.14159265358979 / 180;
            MueveBola(w, RuedaDe(false, 2), std::cos(a), std::sin(a));
            for (int k = 0; k < 3; ++k) if ((q.mas >= 0 && k != q.mas && w[k] >= w[q.mas]) || (q.menos >= 0 && k != q.menos && w[k] <= w[q.menos])) mal += std::string(" ") + q.n;
        }
        p.Di(mal.empty(), "cada color queda donde en las ruedas de DaVinci" + (mal.empty() ? std::string() : ", menos" + mal));
    }
    MueveMando(g, MAro, -.5, false);
    p.Di(std::fabs((g.lift[0] + g.lift[1] + g.lift[2]) / 3 + .2) < 1e-12 && std::fabs(g.lift[0] - g.lift[1] - .03) < 1e-12, "un aro para en su tope y los canales guardan su diferencia");
    for (int k = 0; k < kMandos; ++k) CeroMando(g, k, false);
    p.Di(g.Cero(), "todos los mandos vuelven a cero");
}
void PruebaCurvas(Prueba& p, ColorGpu& g) {
    fprintf(p.f, "\n== Curvas\n");
    std::vector<double> v = CurvaDePartida("hs");
    PasoColor q;
    Curvas c;
    c["hs"] = v;
    p.Di(CurvaNeutra("hs", v) && CurvaNeutra("m", CurvaDePartida("m")) && !PasoDeCurvas(c, true, false, q), "sin tocar, una curva no hace nada");
    v[3] = 1;  // el amarillo, a 60°
    double mx = 0, mn = 0;
    for (int i = 0; i <= 1000; ++i) { const double y = CurvaValor("hs", v, i / 1000.0); mx = std::max(mx, y); mn = std::min(mn, y); }
    p.Di(std::fabs(CurvaValor("hs", v, 1 / 6.0) - 1) < 1e-9 && mx <= 1 + 1e-9 && mn >= -1e-9 && std::fabs(CurvaValor("hs", v, .5)) < 1e-9 && std::fabs(CurvaValor("hs", v, .999999) - CurvaValor("hs", v, 0)) < 1e-4, "pasa por sus puntos, no se pasa de largo y da la vuelta en el rojo");
    // la GPU hace lo mismo que la CPU
    std::vector<float> src;
    unsigned s = 7;
    auto az = [&] { s = s * 1103515245 + 12345; return ((s >> 16) & 32767) / 32767.f; };
    for (int i = 0; i < 1024; ++i) { const float b = az(); const int m = i % 4; for (int k = 0; k < 3; ++k) src.push_back(m == 0 ? b : m == 1 ? b * .6f + az() * .4f : az() * 1.4f - .2f); }
    g.Sube(src.data(), 1024, 1, 900);
    c.clear();
    c["hh"] = {0, .4, .3, -.5, .7, .9}; c["hs"] = {0, 0, .1, 1, .5, -1}; c["hl"] = {.2, .5, .6, -.8}; c["ls"] = {0, -1, .5, .3, 1, 0}; c["ss"] = {0, 0, .4, .8, 1, -.5};
    Curvas r;
    r["m"] = {0, 0, .3, .2, .7, .85, 1, 1}; r["r"] = {0, .05, 1, .9}; r["b"] = {0, 0, .5, .6, 1, 1};
    for (int k = 0; k < 3; ++k) {
        PasoColor x;
        std::string e;
        const bool ok = PasoDeCurvas(k == 2 ? r : c, k != 2, k == 1, x) && g.Procesa(g.Textura(900), 1024, 1, {x}, 902, e);
        if (!ok) { p.Di(false, "curvas en la GPU: " + e); continue; }
        std::vector<float> ref = src;
        for (size_t i = 0; i < ref.size(); i += 3) AplicaCurvas(x, &ref[i]);
        Compara(p, g, 902, ref, k == 2 ? "curvas RGB, GPU y CPU" : k ? "curvas de hue detrás de la ODT, GPU y CPU" : "curvas de hue, GPU y CPU", 1.0, 0.35);
    }
    // cada una toca solo lo suyo
    auto pasa = [](const Curvas& w, std::array<float, 3> x) { PasoColor t; PasoDeCurvas(w, true, false, t); AplicaCurvas(t, x.data()); return x; };
    auto luz = [](const std::array<float, 3>& x) { return x[0] * .2126f + x[1] * .7152f + x[2] * .0722f; };
    std::vector<double> sinRojo = CurvaDePartida("hs");
    sinRojo[1] = -1;
    const std::array<float, 3> rojo = {.6f, .3f, .3f}, azul = {.3f, .3f, .6f}, gris = {.4f, .4f, .4f};
    const auto a = pasa({{"hs", sinRojo}}, rojo), b = pasa({{"hs", sinRojo}}, azul), d = pasa({{"hl", {0, .8}}}, gris);
    p.Di(std::fabs(a[0] - a[1]) < 1e-4 && std::fabs(luz(a) - luz(rojo)) < 1e-4 && std::fabs(b[2] - .6f) < 1e-4 && std::fabs(b[0] - .3f) < 1e-4, "quitar saturación al rojo deja igual el azul y no cambia la luz");
    p.Di(std::fabs(d[0] - .4f) < 1e-5 && std::fabs(d[2] - .4f) < 1e-5, "los grises no se mueven con Hue vs Lum");
}

// Como el del manual de la cámara: cada borde, medido desde su lado
const char* kXmlArri = "<?xml version=\"1.0\"?>\n<framelines>\n<camera><type>ALEXA 35</type><hres>4608</hres><vres>2592</vres></camera>\n<!-- 2.39 -->\n"
    "<line><left>0</left><right>0</right><top>0.12809</top><width>4</width><color>user</color></line><line><left>0</left><right>0</right><bottom>0.12809</bottom><width>4</width><color>user</color></line>"
    "<line><top>0.12809</top><bottom>0.12809</bottom><left>0</left><width>4</width></line><line><top>0.12809</top><bottom>0.12809</bottom><right>0</right><width>4</width></line>\n"
    "<line><left>0.05</left><right>0.05</right><top>0.05</top><width>4</width></line><line><left>0.05</left><right>0.05</right><bottom>0.05</bottom><width>4</width></line>"
    "<line><top>0.05</top><bottom>0.05</bottom><left>0.05</left><width>4</width></line><line><top>0.05</top><bottom>0.05</bottom><right>0.05</right><width>4</width></line>\n</framelines>\n";

void PruebaAnc(Prueba& p) {
    fprintf(p.f, "\n== Datos auxiliares de la señal SDI (con paquetes hechos según los documentos de ARRI y RED)\n");
    auto lee = [](const CamaraSimulada& c, double seg = .4) {
        auto t = TomaSimulada("prueba", "Prueba");
        SimulaCamara("prueba", c);
        ICapture* k = t->CreateCapture(0, "", true);
        std::string e;
        k->Start(e);
        std::this_thread::sleep_for(std::chrono::duration<double>(seg));
        const CaptureStatus s = k->GetStatus();
        SignalData d = k->Anc()->Data();
        if (d.timecode != s.timecode) d.timecode = "mal";
        k->Drop();
        return d;
    };
    const SignalData a = lee({1, false, "A_0012C007_261224_101112_a1XYZ", 1600}), b = lee({1, true, "A_0012C007_261224_101112_a1XYZ", 1600});
    p.Di(a.rec == 0 && b.rec == 1 && a.brand == "ARRI" && a.hanc && a.vanc, "ARRI: se lee si está grabando o en espera");
    auto v = [&](const char* k) { auto i = b.d.find(k); return i == b.d.end() ? std::string("falta") : i->second; };
    p.Di(b.clip == "A_0012C007_261224_101112_a1XYZ" && v("ei") == "1600" && v("wb") == "5600 K" && v("obt") == "172,8°" && v("fps") == "24" && v("pfps") == "25" && v("nd") == "0,6" && v("focal") == "32 mm" && v("stop") == "T2,8" &&
         v("foco") == "2,35 m" && v("lens") == "Signature Prime 32" && v("camletra") == "A" && v("lutcam") == "Default.ALF4" && v("mod") == "Alexa 35", "y el clip, EI, balance, obturador, ND, óptica y look: " + b.clip + ", EI " + v("ei") + ", " + v("obt") + ", " + v("stop") + ", " + v("foco"));
    p.Di(b.timecode.size() == 11 && b.timecode.compare(0, 6, "11:00:") == 0, "el timecode sale de los mismos datos: " + b.timecode);
    const SignalData r = lee({2, true, "B003_C012_1224AZ", 800}), q = lee({2, false, "B003_C012_1224AZ", 800});
    p.Di(r.brand == "RED" && r.rec == 1 && q.rec == 0 && r.clip == "B003_C012_1224AZ", "RED: el REC y el clip salen del timecode: " + r.clip);
    AncReader x;  // unos user bits puestos a mano, como una fecha
    for (int i = 0; i < 60; ++i) x.UserBits(0x24122680, 25);
    p.Di(x.Data().rec < 0 && x.Data().clip.empty(), "unos user bits cualesquiera no se confunden con los de RED");
    std::vector<uint8_t> g = {0, 0, 0xFF, 0x00, 0xFF, 0xB0, 0x89, 0x52, 0x4D, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0};
    g.back() = (uint8_t)(0x52 + 0x4D + 11 + 2);
    std::vector<AncPacket> s1, s2;
    AncFromGump(g.data(), g.size(), s1);
    g.back() ^= 1;
    AncFromGump(g.data(), g.size(), s2);
    p.Di(s1.size() == 1 && s1[0].hanc && s1[0].y && s1[0].line == 9 && s1[0].d.size() == 11 && s2.empty(), "un paquete con ruido delante se encuentra, y uno que llega mal se descarta");
    p.Di([&] { std::string t; int n; return ParteClip("A012C003", t, n) && t == "A012" && n == 3 && ParteClip("A_0012C007_261224_101112_a1XYZ", t, n) && t == "A_0012" && n == 7 && ParteClip("B003_C012_1224AZ", t, n) && t == "B003" && n == 12 && !ParteClip("DSC_0001", t, n); }(), "el rollo y el número salen de los nombres de ARRI y de RED");
}

void PruebaEnlaces(Prueba& p) {
    fprintf(p.f, "\n== Clips juntos y cámaras enlazadas\n");
    Proyecto x = ProyectoDePrueba();
    Proyecto::Enlace e;
    p.Di(x.Juntos("A012C007", &e).size() == 2 && e == Proyecto::Timecode, "sin trigger guardado, van juntos por timecode");
    Clip &a = *x.Busca("A012C004"), &b = *x.Busca("B008C002"), &c = *x.Busca("A012C003");
    a.grab = b.grab = "123";
    p.Di(x.Juntos("B008C002", &e) == std::vector<std::string>({"B008C002", "A012C004"}) && e == Proyecto::Trigger, "dos clips del mismo trigger van juntos aunque su timecode no se parezca en nada");
    {   // B paró y volvió a grabar mientras A seguía
        Proyecto y = ProyectoDePrueba();
        Clip &l = *y.Busca("A012C004"), &u = *y.Busca("B008C002"), &v = *y.Busca("B008C005");
        l.grab = u.grab = v.grab = "9";
        l.in = u.in = v.in = 0; l.out = 60; u.out = 5; v.out = 20; v.grabEn = 30;
        p.Di(y.Juntos("A012C004") == std::vector<std::string>({"A012C004", "B008C005"}) && y.Juntos("B008C002") == std::vector<std::string>({"B008C002", "A012C004"}), "si una cámara grabó dos clips mientras la otra seguía, va con el que más coincide");
        l.out = 25;
        p.Di(y.Juntos("B008C005").size() == 1, "y si no llegaron a coincidir, va solo");
    }
    p.Di(!x.Une({"A012C004", "A012C003"}).empty() && c.enlace.empty(), "dos clips de la misma cámara no se enlazan, y lo dice");
    p.Di(x.Une({"A012C003", "B008C007"}).empty() && x.Juntos("B008C007", &e) == std::vector<std::string>({"B008C007", "A012C003"}) && e == Proyecto::AMano && x.Juntos("A012C007").size() == 1, "enlazados a mano, mandan sobre el timecode");
    x.Separa({"A012C003"});
    p.Di(x.Juntos("A012C003").size() == 1 && x.Juntos("B008C007").size() == 1, "desenlazar los deja solos");
    // cámaras
    Look l = x.looks[4], antes = l, otra = l;  // «Neutro»
    otra.nodos[1].g.exp = .5; otra.nodos[1].g.gain[0] = 1.1; otra.nodos[0].nombre = kIdt[1];
    l.nodos[1].g.exp = .25; l.nodos[1].g.gain[0] = 1.2;
    bool en;
    Look r = Traslada(antes, l, otra, en);
    p.Di(en && std::fabs(r.nodos[1].g.exp - .75) < 1e-9 && std::fabs(r.nodos[1].g.gain[0] - 1.32) < 1e-9 && r.nodos[0].nombre == kIdt[1], "enlazadas, la otra se mueve lo mismo, conserva su diferencia y su IDT");
    antes = l; l.nodos[1].g.exp = 0;
    r = Traslada(antes, l, r, en);
    p.Di(en && r.nodos[1].g.exp == 0, "restablecer un mando lo pone a cero en las dos");
    antes = l;
    const int n = AnadeNodo(l, Nodo::Hue);
    r = Traslada(antes, l, r, en);
    p.Di(en && r.nodos.size() == l.nodos.size() && r.nodos[n].t == Nodo::Hue && std::fabs(r.nodos[1].g.gain[0] - 1.32) < 1e-9 && r.nodos[0].nombre == kIdt[1], "un nodo nuevo llega a las dos sin perder lo de cada una");
    antes = l; l.nodos[n].c["hs"] = {0, .5};
    r = Traslada(antes, l, r, en);
    p.Di(en && r.nodos[n].c["hs"].size() == 2, "y una curva");
    antes = l; l.nodos[n].c["hs"] = {0, .7};
    Traslada(antes, l, otra, en);
    p.Di(!en, "si la otra no tiene ese nodo, avisa");
}

void PruebaLlegan(Prueba& p) {
    fprintf(p.f, "\n== Guías de encuadre\n");
    {
        const std::string dir = plat::ConfigPath("");
        auto cerca = [](const double a[4], double x, double y, double w, double h) { return std::fabs(a[0] - x) + std::fabs(a[1] - y) + std::fabs(a[2] - w) + std::fabs(a[3] - h) < 2e-4; };
        Guia g;
        double c[4];
        CajaDeGuia(g, 16 / 9., c);
        bool ok = cerca(c, 0, (1 - 16 / 9. / 2.39) / 2, 1, 16 / 9. / 2.39);
        g.prop = 9 / 16.; g.escala = 50; g.x = 10;
        CajaDeGuia(g, 16 / 9., c);
        ok = ok && cerca(c, .6 - 81 / 256. / 4, .25, 81 / 256. / 2, .5);
        g = Guia(); g.lienzo = 4608 / 3164.;  // Open Gate: la imagen llega con bandas a los lados
        CajaDeGuia(g, 16 / 9., c);
        const double lw = g.lienzo / (16 / 9.);
        ok = ok && cerca(c, (1 - lw) / 2, (1 - g.lienzo / 2.39) / 2, lw, g.lienzo / 2.39);
        p.Di(ok, "2,39 en 16:9, 9:16 a la mitad y desplazada, y 2,39 dentro de un Open Gate");
        p.Di(std::fabs(LeeProporcion("2,39") - 2.39) < 1e-9 && std::fabs(LeeProporcion("21:9") - 21 / 9.) < 1e-9 && std::fabs(LeeProporcion(" 2.2 : 1 ") - 2.2) < 1e-9 && !LeeProporcion("hola") && !LeeProporcion("2:") && !LeeProporcion("0") && !LeeProporcion("99") &&
             TextoProporcion(16 / 9.) == "16:9" && TextoProporcion(2.39) == "2,39:1", "las proporciones se escriben de varias formas");
        std::vector<Guia> v;
        std::string e;
        auto lee = [&](const std::string& n, const std::string& d) { v.clear(); e.clear(); EscribeSeguro(dir + n, d); return LeeGuias(dir + n, v, e); };
        ok = lee("g.xml", kXmlArri) && v.size() == 1 && v[0].lineas.size() == 32 && std::fabs(v[0].lienzo - 16 / 9.) < 1e-6;
        if (ok) CajaDeGuia(v[0], 16 / 9., c);
        p.Di(ok && cerca(c, 0, .05, 1, .9) && std::fabs(v[0].lineas[1] - .12809) < 1e-9 && std::fabs(v[0].lineas[5] - (1 - .12809)) < 1e-9, "un XML de ARRI: cada línea, medida desde su lado" + (e.empty() ? "" : ": " + e));
        const std::string fdl = "{\"uuid\":\"x\",\"version\":{\"major\":2,\"minor\":0},\"framing_intents\":[{\"label\":\"2.39 cine \\u00f1\",\"id\":\"i1\",\"aspect_ratio\":{\"width\":239,\"height\":100},\"protection\":0.0}],"
            "\"contexts\":[{\"label\":\"ALEXA 35\",\"canvases\":[{\"label\":\"Open Gate\",\"id\":\"c\",\"dimensions\":{\"width\":4608,\"height\":3164},\"anamorphic_squeeze\":1.0,\"framing_decisions\":"
            "[{\"id\":\"c-i1\",\"framing_intent_id\":\"i1\",\"dimensions\":{\"width\":4147.2,\"height\":1735.2},\"anchor_point\":{\"x\":230.4,\"y\":714.4}}]}]}]}";
        ok = lee("g.fdl", fdl) && v.size() == 1 && v[0].nombre == "2.39 cine ñ" && std::fabs(v[0].lienzo - 4608 / 3164.) < 1e-6;
        if (ok) CajaDeGuia(v[0], 4608 / 3164., c);
        p.Di(ok && cerca(c, .05, 714.4 / 3164, .9, 1735.2 / 3164), "un FDL de la ASC, con el nombre de su encuadre" + (e.empty() ? "" : ": " + e));
        int cuela = 0;
        for (size_t n = 0; n < fdl.size(); n += 13) cuela += lee("g.fdl", fdl.substr(0, n));
        for (size_t n = 0; n < std::string(kXmlArri).size() - 14; n += 13) cuela += lee("g.xml", std::string(kXmlArri).substr(0, n));
        p.Di(!cuela && !lee("g.xml", "<a><b>1</b></a>") && !lee("g.fdl", "{}"), "a medias, o si es otra cosa, no se cargan");
        Proyecto a = ProyectoDePrueba(), b;
        a.guias.v.push_back(Guia()); a.guias.v.back().nombre = "con\ttabulador"; a.guias.v.back().lineas = {0, .1, 1, .1}; a.guias.v.back().segura = 90; a.guias.grosor = 3; a.guias.sombra = .25; a.guias.centro = true;
        p.Di(LeeProyecto(TextoProyecto(a), b) && TextoProyecto(b) == TextoProyecto(a) && b.guias.v.size() == 2 && b.guias.v[1].lineas == a.guias.v[1].lineas && b.guias.centro, "se guardan con el proyecto");
        for (const char* n : {"g.xml", "g.fdl"}) std::remove((dir + n).c_str());
    }
    fprintf(p.f, "\n== CDL, ALE, EDL y AMF que llegan\n");
    Proyecto x = ProyectoDePrueba();
    const std::string dir = plat::ConfigPath("");
    auto lee = [&](const std::string& n, const std::string& d, std::vector<ColorLeido>& v) { v.clear(); std::string e; EscribeSeguro(dir + n, d); return LeeColor(dir + n, v, e); };
    std::vector<ColorLeido> v;
    // lo que sale del programa vuelve igual
    Clip& a = *x.Busca("A012C007");
    a.look = x.looks.back();
    Mandos& g = a.look.nodos[1].g;
    g.exp = .4; g.con = 1.1; g.temp = .2; g.gain[0] = 1.12; g.lift[2] = -.03; g.gamma[1] = 1.2; g.sat = .87;
    const Cdl k = CdlDelClip(a.look, "s1");
    for (int t = 0; t < 3; ++t) { const char* ext[] = {"v.cdl", "v.cc", "v.ccc"}; p.Di(lee(ext[t], TextoCdl({{a.id, k}}, t), v) && v.size() == 1 && v[0].Nombre() == a.id && IgualCdl(v[0].cdl, k, 1e-6), std::string("un .") + (ext[t] + 2) + " del programa se lee igual"); }
    const std::string edl = TextoEdl("prueba", {&a, x.Busca("B008C007")});
    p.Di(lee("v.edl", edl, v) && v.size() == 2 && v[0].Nombre() == a.id && IgualCdl(v[0].cdl, k, 1e-6), "y un EDL");
    std::string nota;
    const std::string amf = TextoAmf(a, "s1", nota);
    p.Di(lee("v.amf", amf, v) && v.size() == 1 && v[0].amf && v[0].Nombre() == a.id && v[0].idt == a.look.nodos[0].nombre && v[0].odt == NodoDeSalida(a.look, "s1")->nombre && v[0].pipe == Pipe::Aces2 && v[0].nota.empty() && IgualCdl(v[0].cdl, k, 1e-6), "y un AMF, con su IDT y su ODT" + (nota.empty() ? std::string() : ": " + nota));
    {
        Clip z = a;
        PonPipeline(z.look, Pipe::Aces13);
        const auto sin = TextoAmf(z, "s1", nota);
        const size_t np = PasosDe(z.look, "s1", 0, [](const std::string&) { return 0; }).size();
        z.look.gama = true;
        const auto ps = PasosDe(z.look, "s1", 0, [](const std::string&) { return 0; });
        const std::string con = TextoAmf(z, "s1", nota);
        const std::string rgc = "LMT.Academy.ReferenceGamutCompress.a1.v1.0";
        p.Di(ps.size() == np + 1 && ps[1].id == "lmt/gama" && sin.find(rgc) == std::string::npos && con.find(rgc) != std::string::npos && con.find(rgc) < con.find("ASC_SOP"), "ACES 1.3: la compresión de gama va detrás de la IDT, en la imagen y en el AMF");
        Look w;
        p.Di(lee("v.amf", con, v) && v[0].gama && v[0].nota.empty() && (PonColor(w = z.look, v[0], {}), w.Comprime()) && lee("v.amf", sin, v) && !v[0].gama && (PonColor(w, v[0], {}), !w.Comprime()), "y al leerlo vuelve a ponerse, o a quitarse si no la lleva" + (v.empty() ? std::string() : " " + v[0].nota));
        PonPipeline(z.look, Pipe::Aces2);
        p.Di(!z.look.Comprime() && TextoAmf(z, "s1", nota).find(rgc) == std::string::npos, "en ACES 2.0 no se pone: ya va dentro de su ODT");
        { std::ofstream f(std::filesystem::path(dir) / "gama13.amf", std::ios::binary); f << con; }
    }
    int cuela = 0;
    for (size_t n = 0; n < amf.size() - 3; n += 97) cuela += lee("v.amf", amf.substr(0, n), v);
    p.Di(!cuela, "un AMF a medias no se carga");
    Look l = x.looks[0];
    const size_t antes = l.nodos.size();
    ColorLeido c;
    c.cdl = k;
    AnadeNodo(l, Nodo::Cdl);
    AnadeNodo(l, Nodo::Hue);
    PonColor(l, c, {});
    p.Di(IgualCdl(CdlDelClip(l, l.salidas[0]), k, 1e-9) && l.nodos.size() == antes + 1, "cargar un CDL cambia el CDL y deja las curvas, el LUT y la ODT");
    c.amf = true; c.pipe = Pipe::Aces13; c.odt = kOdt1[4]; c.idt = kIdt[2];
    PonColor(l, c, {});
    p.Di(l.p == Pipe::Aces13 && l.nodos[0].nombre == kIdt[2] && NodoDeSalida(l, l.salidas[0])->nombre == kOdt1[4] && IgualCdl(CdlDelClip(l, l.salidas[0]), k, 1e-9), "un AMF trae además su versión de ACES, su IDT y su ODT");
    // de quién es cada uno
    const std::string cab = "Heading\r\nFIELD_DELIM\tTABS\r\nFPS\t25\r\n\r\nColumn\r\nName\tTape\tStart\tEnd\tASC_SOP\tASC_SAT\r\n\r\nData\r\n", sop = "(1.1000 1.0000 0.9000)(0.0100 0.0000 -0.0100)(1.0000 1.0000 1.0000)";
    auto ale = [&](const std::string& filas) { std::string u = "\xFF\xFE"; for (char q : cab + filas) { u += q; u += '\0'; } return lee("v.ale", u, v); };  // en UTF-16
    p.Di(ale("A012C007.mov\tA012\t10:58:52:09\t10:59:10:00\t" + sop + "\t0.9000\r\nB008C006\tB008\t10:55:32:10\t\t" + sop + "\t1.0000\r\nOtro\t\t\t\t\t\r\n") && v.size() == 2 && v[0].Nombre() == "A012C007" && v[0].cdl.s[2] == .9 && v[0].cdl.sat == .9 && v[0].rollo == "A012", "un ALE en UTF-16 se lee, y la fila sin CDL no cuenta");
    std::string por;
    bool seg;
    auto busca = [&](const std::string& n, const std::string& rollo = "", const std::string& tc = "") { ColorLeido q; if (!n.empty()) q.nombres = {n}; q.rollo = rollo; q.tc = tc; return BuscaClip(x, {}, q, por, seg); };
    p.Di(busca("a012c007") == std::vector<std::string>({"A012C007"}) && por == "Nombre", "por el nombre");
    p.Di(busca("A_0012C007_260706_152658_a1CNY") == std::vector<std::string>({"A012C007"}) && seg, "el nombre largo de una ALEXA 35 es el del corto: cámara, rollo y número");
    p.Di(busca("A_0013C007_260706_152658_a1CNY").empty() && busca("A012C099", "A012", "10:58:52:20").empty(), "y si no hay ninguno así, no se busca otro por el timecode");
    p.Di(busca("Toma buena", "A012", "10:58:52:20") == std::vector<std::string>({"A012C007"}) && seg && busca("Toma buena", "A011", "10:58:52:20").empty(), "sin nombre, por el timecode, dentro de su cámara y su rollo");
    p.Di(busca("", "", "10:58:52:20").size() == 2 && !seg, "solo con el timecode encaja con las dos cámaras, y queda por revisar");
    ColorLeido u, w;
    u.nombres = w.nombres = {"A012C007"};
    u.cdl = k; w.cdl = k; w.cdl.s[0] += 5e-5;
    auto r = ReparteColor(x, {u, w}, {}, false);
    p.Di(r.size() == 1 && r[0].que == Llegado::Aplicado, "el mismo CDL dos veces (un ALE redondea) es uno");
    w.cdl.s[0] += .1;
    r = ReparteColor(x, {u, w}, {}, false);
    p.Di(r.size() == 2 && r[0].que == Llegado::Revisar && r[1].que == Llegado::Revisar, "si llegan dos distintos, no se elige solo");
    a.modificado = true;
    p.Di(ReparteColor(x, {u}, {}, false)[0].que == Llegado::Revisar && ReparteColor(x, {u}, {}, true)[0].que == Llegado::Aplicado, "encima de lo retocado a mano no se carga sin preguntar");
    x.llegados = r;
    x.llegados[0].antes = a.look;
    x.leidos["x.ale"] = "12 34";
    Proyecto y;
    p.Di(LeeProyecto(TextoProyecto(x), y) && TextoProyecto(y) == TextoProyecto(x) && y.llegados.size() == 2 && IgualLook(y.llegados[0].antes, a.look), "la lista de lo que ha llegado se guarda con el proyecto");
}
void PruebaNombres(Prueba& p) {
    fprintf(p.f, "\n== Nombres, y lo que se lee en la imagen\n");
    NombrePartido n;
    p.Di(ParteNombre("A_0012C006_261224_101112_a1XYZ", n) && n.reel == "A_0012" && n.clip == "C006" && ParteNombre("A012C003", n) && n.reel == "A012" && ParteNombre("B003_C012_1224AZ", n) && n.reel == "B003" && n.clip == "C012" && n.sep == "_" && !ParteNombre("42-7-3-A", n), "un clipname se parte en reel y clip, también el de RED");
    p.Di(ReelMas("A_0012", 1) == "A_0013" && ReelMas("A099", 1) == "A100" && ReelMas("A_0001", -1) == "A_0001" && ClipNum(7) == "C007", "el reel siguiente y el clip siguiente");
    Proyecto x = ProyectoDePrueba();
    Clip c = x.clips[0];
    const std::string id = c.id;
    p.Di(x.PonNombre(c, "clip", "X_0003C021_261226") && c.id == id && c.Nombre() == "X_0003C021_261226" && c.D("reel") == "X_0003" && c.D("cnum") == "C021" && c.Cam() == 'X', "al cambiar el clipname cambian el reel, el clip y la cámara, y no su identificador");
    p.Di(x.PonNombre(c, "cnum", "22") && c.Nombre() == "X_0003C022_261226" && x.PonNombre(c, "reel", "X_0004") && c.Nombre() == "X_0004C022_261226" && !x.PonNombre(c, "cnum", "hola") && !x.PonNombre(c, "clip", ""), "y al revés; lo que no vale no se acepta");
    p.Di(NombreLeido("A_0012 C006") == "A_0012C006" && NombreLeido("AL0012C0O6") == "A_0012C006" && NombreLeido("A_OO12 C0I6") == "A_0012C016" && NombreLeido("A012C003") == "A012C003" && NombreLeido("A012 C003", true) == "A012_C003", "los nombres leídos en la imagen se arreglan donde solo caben cifras");
    p.Di(NombreLeido("LOG-C4").empty() && NombreLeido("SHUTTER 172.8").empty() && NombreLeido("A_0012").empty() && NombreLeido("10:21:32:05").empty() && NombreLeido("A_0012 C0061 X").empty() && NombreLeido("CARD A 512").empty(), "y lo que no tiene forma de nombre de clip se descarta");
    p.Di(RecLeido("STBY") == 0 && RecLeido("REC") == 1 && RecLeido("RECALL") < 0 && RecLeido("REC 709") < 0 && RecLeido("") < 0, "REC y STBY, y nada más");
    p.Di(DatoLeido("ei", "EI 800") == "800" && DatoLeido("ei", "REI800X").empty() && DatoLeido("nd", "ND 0.6") == "0,6" && DatoLeido("nd", "ND0.0") == "0" && DatoLeido("wb", "WB 5600K +0.0") == "5600 K" && DatoLeido("tint", "WB 5600K -1.5") == "-1,5" && DatoLeido("obt", "SHUTTER 172.8") == "172,8°" && DatoLeido("fps", "FPS 25.000") == "25" && DatoLeido("ei", "FPS 25.000").empty(), "cada dato se busca por su etiqueta y queda escrito como el que llega por la señal");
    // qué marcas se exportan
    std::vector<const Clip*> v;
    for (auto& k : x.clips) { k.marcas.clear(); k.falso = k.bandera = false; k.etiqueta = -1; }
    x.clips[0].marcas = {{1, 2}, {2, -1}};
    x.clips[1].marcas = {{1, 2}};
    x.clips[1].bandera = true;
    x.clips[2].marcas = {{3, 0}};
    x.clips[2].etiqueta = 1;
    for (const auto& k : x.clips) v.push_back(&k);
    auto n_ = [&](int cl, int ma) { OpcionesMarcas o; o.clips = cl; o.marcas = ma; return MarcasDe(x, v, o).size(); };
    p.Di(n_(0, 0) == 4 && n_(0, 1) == 1 && n_(0, 4) == 2 && n_(0, 2) == 1 && n_(2, 0) == 1 && n_(4, 0) == 1 && n_(3, 0) == 0, "las marcas se eligen por la etiqueta de la marca, la bandera o la etiqueta del clip");
    for (size_t i = 0; i < 3; ++i) { Clip& k = x.clips[i]; k.d["cam"] = i == 2 ? "B" : "A"; k.nombre = std::string(i == 2 ? "B" : "A") + "_0001C00" + std::to_string(i + 1); k.d["d"] = "9"; k.d["sc"] = "90"; k.d["sh"] = "1"; k.d["tk"] = std::to_string(i == 2 ? 1 : i + 1); }
    p.Di(n_(1, 0) == 2, "y con «la última toma», una por plano y cámara");
    // las imágenes que se escriben
    Imagen8 im;
    im.w = 5; im.h = 3; im.rgb.assign(45, 200);
    im.rgb[0] = 10;
    ImagenF f;
    f.w = 5; f.h = 3; f.rgb.assign(45, .5f);
    f.rgb[3 * 5 + 1] = 1;
    const std::string png = Png(im), tif = Tiff16(f), a = plat::ConfigPath("prueba.png"), b = plat::ConfigPath("prueba.tif");
    EscribeSeguro(a, png);
    EscribeSeguro(b, tif);
    std::string e;
    auto d1 = OpenMediaFile(a, e), d2 = OpenMediaFile(b, e);
    DecodedFrame q1, q2;
    p.Di(png.compare(1, 3, "PNG") == 0 && tif.compare(0, 2, "II") == 0 && d1 && d1->Next(q1) && q1.w == 5 && q1.h == 3 && d2 && d2->Next(q2) && q2.w == 5 && q2.h == 3, "el PNG y el TIFF de 16 bits se abren: " + e);
}
void PruebaGraba(Prueba& p) {
    fprintf(p.f, "\n== Grabar la imagen en ProRes\n");
    const int w = 1920, h = 1080, fila = 5120;
    std::vector<uint16_t> y(w), cb(w / 2), cr(w / 2), y2(w), cb2(w / 2), cr2(w / 2);
    std::vector<uint8_t> f((size_t)fila * h);
    for (int j = 0; j < h; ++j) {
        for (int x = 0; x < w; ++x) y[x] = (uint16_t)std::clamp(64 + (x * 876 / w + (int)(60 * std::sin(j * .02) * std::cos(x * .013))), 64, 940);
        for (int x = 0; x < w / 2; ++x) { cb[x] = (uint16_t)(512 + 120 * std::sin(x * .01 + j * .003)); cr[x] = (uint16_t)(512 + 120 * std::cos(x * .008 - j * .004)); }
        PackV210Line(y.data(), cb.data(), cr.data(), w, &f[(size_t)j * fila]);
    }
    PlanosV210(&f[(size_t)(h - 1) * fila], w, y2.data(), cb2.data(), cr2.data());
    p.Di(y2 == y && cb2 == cb && cr2 == cr, "los códigos de la señal pasan sin cambiar");
    const char* n[] = {"Proxy", "LT", "422", "HQ"};
    for (int k = 0; k < 4; ++k) {
        const std::string ruta = plat::ConfigPath("prueba.mov");
        auto e = CreaEscritor();
        std::string err;
        if (!e || !e->Abre(ruta, w, h, 25, false, k, "10:58:52:09", err)) { p.Di(false, "ProRes " + std::string(n[k]) + ": " + (e ? err : "no hay FFmpeg")); return; }
        const auto t0 = std::chrono::steady_clock::now();
        const int cu = 50;
        bool ok = true;
        for (int i = 0; i < cu; ++i) {
            ok = e->Cuadro(f.data(), fila, 1, i < 25 ? i : i + 3, err) && ok;  // a mitad faltan tres
            if (k != 2 || i != cu - 2) continue;
            const std::string c2 = plat::ConfigPath("corte.mov");  // como quedaría el archivo si se cortara la luz ahora
            carpeta::Copia(ruta, c2);
            std::string e2;
            auto d = OpenMediaFile(c2, e2);
            DecodedFrame q;
            int van = 0;
            while (d && d->Next(q)) ++van;
            fprintf(p.f, "      si se cortara la luz a mitad, se recuperarían %d cuadros de %d\n", van, i + 1);
        }
        ok = e->Cierra(err) && ok;
        const double fps = cu / std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        auto d = OpenMediaFile(ruta, err);
        DecodedFrame q;
        if (!ok || !d || !d->Next(q)) { p.Di(false, "ProRes " + std::string(n[k]) + ": " + err); continue; }
        double s = 0;
        for (int j = 0; j < h; j += 7) {
            PlanosV210(&f[(size_t)j * fila], w, y.data(), cb.data(), cr.data());
            PlanosV210(&q.data[(size_t)j * q.rowBytes], w, y2.data(), cb2.data(), cr2.data());
            for (int x = 0; x < w; ++x) s += std::abs((int)y[x] - (int)y2[x]);
        }
        s /= (double)w * ((h + 6) / 7);
        p.Di(q.w == w && q.h == h && q.fmt == 1 && s < 1.5 && std::fabs(d->Fps() - 25) < .6 && std::fabs(d->Duration() - 53 / 25.0) < .01 && d->StartFrame() == ((10 * 60L + 58) * 60 + 52) * 25 + 9,
             d->Codec() + ": error medio " + N(s) + " sobre 1023, " + N(d->Duration()) + " s, con su timecode, a " + N(fps) + " cuadros por segundo");
    }
}
void PruebaGuardado(Prueba& p) {
    fprintf(p.f, "\n== Autoguardado\n");
    Proyecto a = ProyectoDePrueba();
    a.nombre = "Tabulador\t, barra \\n, salto\nfin\n y «ñ»";
    a.claqueta["com"] = "\\\t\r\n";
    a.luts["Uno"] = "Uno.cube";
    Clip& c = a.clips[0];
    c.d["com"] = "línea 1\nlínea 2\t\\";
    c.archivo = "C:\\Vídeos\\nuevo.mov";
    c.in = 1.0 / 3; c.out = 2.0 / 3;
    AnadeSalida(c.look);
    c.look.nodos[AnadeNodo(c.look, Nodo::Curvas)].c["r"] = {.1, 1.0 / 7, .5, .4};
    c.desde = 1.0 / 3; c.hasta = 7; c.marcas = {{.1}, {2.0 / 3, 2}}; c.zona = {.1f, .2f, .5f, .25f}; c.nombre = "Z_0001C001"; a.clips[1].ensayo = true; a.menuPlay = 2; a.menuFotos = 1; c.grab = "17"; c.grabEn = 1.5; c.grabSeg = 9; a.clips[1].enlace = "-"; c.propio = true;
    c.look.nodos[1].g.gain[0] = 1.0 / 7;
    a.alParar = 1;
    const std::string t = TextoProyecto(a);
    Proyecto b;
    p.Di(LeeProyecto(t, b) && TextoProyecto(b) == t, "un proyecto guardado y vuelto a abrir es el mismo, " + std::to_string(t.size() / 1024) + " kB");
    p.Di(b.nombre == a.nombre && b.clips[0].D("com") == c.D("com") && b.clips[0].archivo == c.archivo && b.clips[0].in == c.in && IgualLook(b.clips[0].look, c.look) && b.clips[0].look.nodos[1].g.gain[0] == 1.0 / 7, "también con tabuladores, saltos de línea, rutas y todos los decimales");
    p.Di(b.clips[0].desde == c.desde && b.clips[0].hasta == 7 && b.clips[0].marcas.size() == 2 && b.clips[0].marcas[1].t == 2.0 / 3 && b.clips[0].marcas[1].et == 2 && b.clips[0].marcas[0].et == -1 && b.clips[0].zona.x == c.zona.x && b.clips[0].zona.h == c.zona.h && b.clips[0].Nombre() == "Z_0001C001" && b.clips[0].id != "Z_0001C001" && b.clips[1].ensayo && !b.clips[0].ensayo && b.menuPlay == 2 && b.menuFotos == 1 && b.clips[0].grab == "17" && b.clips[0].grabEn == 1.5 && b.clips[0].grabSeg == 9 && b.clips[1].enlace == "-" && b.clips[0].propio && b.clips[0].look.nodos[2].c["r"] == c.look.nodos[2].c["r"], "también in, out, marcas con su etiqueta, la zona sin menú, el clipname, enlaces y curvas");
    {   // de la versión anterior: curvas con valores en sitios fijos y la vista «Cámara» de fábrica
        std::vector<Fila> f = LeeFilas("look\taces2\t1\tX\ts1\nnodo\thue\t\t\t0\ncurva\ths\t0.3\t0\t0\t0\t0\t0\ncurva\thh\t0\t0\t0\t0\t0\t0\nfin\n");
        Look l;
        size_t i = 0;
        p.Di(LeeLook(f, i, l) && l.nodos.size() == 1 && l.nodos[0].c.size() == 1 && std::fabs(CurvaValor("hs", l.nodos[0].c["hs"], 0) - .3) < 1e-9, "las curvas guardadas por la versión anterior se leen");
        std::string v = t;
        const size_t k = v.find("vista\tCámara\t"), fin = v.find('\n', k);
        v.replace(k, fin - k, "vista\tCámara\tth\tcam\tclip\treel\ttc\ttco\tdur\tei\twb\ttint\tobt\tfps\tnd\tlens\tstop\tfoco");
        Proyecto z;
        p.Di(LeeProyecto(v, z) && z.vistas["Cámara"] == kVistaCamara, "y la vista «Cámara» gana los campos nuevos si no se había tocado");
    }
    int cuela = 0;
    for (size_t k = 0; k < t.size(); k += 211) cuela += LeeProyecto(t.substr(0, k), b);
    p.Di(cuela == 0, "un archivo a medias no se da nunca por bueno");
    const auto vj = LeeFilas(MontajeViejo("camara\tA\tarchivo\tC:\\Vídeos\\nuevo\\toma.mov\tALEXA 35\n"));
    p.Di(vj.size() == 1 && vj[0].size() == 5 && vj[0][3] == "C:\\Vídeos\\nuevo\\toma.mov", "las rutas de vídeo guardadas por la versión anterior se leen bien");
    const std::string f = plat::ConfigPath("prueba.txt");
    p.Di(EscribeSeguro(f, "uno") && EscribeSeguro(f, "dos") && LeeArchivo(f) == "dos" && LeeArchivo(f + ".anterior") == "uno", "se escribe de una vez y queda el anterior");
    const Clip q = a.clips[3];
    for (int k = 0; k < 2000; ++k) { a.clips.push_back(q); a.clips.back().id = "A" + std::to_string(100000 + k); }
    const auto t0 = std::chrono::steady_clock::now();
    const size_t n = TextoProyecto(a).size();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    p.Di(ms < 200, "con 2.000 clips, mirar si hay cambios cuesta " + N(ms) + " ms por segundo (" + std::to_string(n / 1024) + " kB)");
}

// ---- cierre a la fuerza: '--prueba-cierre carpeta' cambia cosas sin parar hasta que la matan, y '--revisa carpeta' mira qué se ha recuperado
void Trajina(Motor& m, int n) {
    m.cams[0].look.nodos[1].g.gain[0] = 1 + n * 1e-4;  // el directo, también durante el playback
    m.cams[0].enviado = m.cams[0].look;
    Look l;
    if (n == 2) { m.cams[1].privado = true; l = m.cams[1].look; l.nodos[1].g.exp = -.5; m.PonLook(m.cams[1], l); }
    if (n == 4) m.Graba(true);
    if (n == 8) { m.pr.cortoSeg = 0; m.Graba(false); m.pr.clips[1].d["com"] = "comentario"; m.pr.clips[1].d["val"] = "4"; }
    if (n == 10) { m.Reproduce("A012C007"); l = m.LookDe(m.cams[0]); l.nodos[1].g.sat = .5; m.PonLook(m.cams[0], l); }
    if (n == 13) m.Graba(true);
    if (n == 15) { m.pr.Une({"A012C003", "B008C002"}); m.CargaRef('2', "A012C002", 1); m.cams[0].unida = true; }
    if (n == 17) m.InicioAqui();
}
int Revisa(Prueba& p, Motor& m, const std::string& dir) {
    const int visto = atoi(LeeArchivo(dir + "/visto.txt").c_str()), n = (int)std::lround((m.cams[0].look.nodos[1].g.gain[0] - 1) * 1e4);
    fprintf(p.f, "      %s\n", m.aviso.c_str());
    p.Di(m.aviso.find("dañado") == std::string::npos && Entero(LeeArchivo(dir + "/machaca.txt"), "machaca"), "ningún archivo a medias");
    p.Di(n >= visto - 2 || visto < 3, "iba por el cambio " + std::to_string(visto) + " y vuelve en el " + std::to_string(n));
    if (visto > 5) p.Di(m.cams[1].privado && m.cams[1].look.nodos[1].g.exp == -.5 && m.cams[1].enviado.nodos[1].g.exp == 0, "la cámara B sigue en privado, con su prueba y con lo enviado");
    if (visto > 13) p.Di(m.perdido.count("A012C007") && m.perdido["A012C007"].nodos[1].g.sat == .5, "el look del playback sin guardar se puede recuperar");
    if (visto > 18) {
        p.Di(m.pr.clips.size() == 16 && m.aviso.find("se estaba grabando") != std::string::npos, "lo que se estaba grabando está en la biblioteca: " + std::to_string(m.pr.clips.size()) + " clips");
        p.Di(m.pr.clips[0].desde > 0 && m.pr.clips[0].grab == m.pr.clips[1].grab && !m.pr.clips[0].grab.empty(), "con el inicio marcado y emparejados: " + N(m.pr.clips[0].desde) + " s");
        p.Di(m.pr.Juntos("A012C003").size() == 2 && m.refs.size() == 1 && m.refs[0].id == '2' && m.refs[0].play == "A012C002" && m.cams[0].unida, "los clips enlazados, la referencia y la cadena de la cámara siguen puestos");
        p.Di(m.pr.clips[3].D("com") == "comentario" && m.pr.clips[3].D("val") == "4", "el clip grabado antes conserva comentario y estrellas");
    }
    return p.mal;
}

// Una pantalla de la autoprueba: cómo se pone y, si acaso, un clic (en puntos del boceto; botón -1 = solo pasar por encima)
struct Escena {
    const char* nombre;
    std::function<void(Interfaz&, Motor&)> pon;
    float x = -1, y = -1;
    int boton = -1;
    float x2 = -1, y2 = -1;                             // si no son -1, arrastra hasta ahí
    double segundos = 0;                                // lo que tiene que pasar, además de unos cuadros
    std::function<void(Interfaz&, Motor&)> mira;        // al acabar
    bool aguanta = false;                               // no suelta el botón: lo hace la siguiente
    std::function<bool(Interfaz&, Motor&)> listo = {};  // si aún no, espera un poco más: en un ordenador lento, lo que va por cuadros tarda
    double espera = 15;                                 // como mucho, esto
    const char* campo = nullptr;                        // en lugar de x e y, el sitio de un campo de Metadata: la cámara y el campo
};
int erroresUi = 0;
void Pulsa(ImGuiKey k, ImGuiKey con = ImGuiKey_None) {  // como si se pulsara
    ImGuiIO& io = ImGui::GetIO();
    if (con != ImGuiKey_None) io.AddKeyEvent(con, true);
    io.AddKeyEvent(k, true);
    io.AddKeyEvent(k, false);
    if (con != ImGuiKey_None) io.AddKeyEvent(con, false);
}
double PosClip(Motor& m, int i) {  // por dónde va de verdad cada archivo, desde el principio de su clip
    const Clip* k = m.pr.Busca(m.cams[i].play);
    return k && m.cams[i].clip.rep ? m.cams[i].clip.rep->Position() - k->in : -1;
}

// Luma y croma (códigos de 10 bits) de un píxel de una línea v210
int Y210(const std::vector<uint8_t>& d, int fila, int x, int y) {
    static const int w[6] = {0, 1, 1, 2, 3, 3}, sh[6] = {10, 0, 20, 10, 0, 20};
    uint32_t v;
    memcpy(&v, &d[(size_t)y * fila + x / 6 * 16 + w[x % 6] * 4], 4);
    return (v >> sh[x % 6]) & 1023;
}
}  // namespace

double MediaY(const std::string& toma) {  // luma media de lo que está saliendo
    const SalidaSimulada a = UltimoCuadro(toma);
    double s = 0;
    int n = 0;
    if (a.w) for (int y = 8; y < a.h; y += 40) for (int x = 6; x < a.w; x += 40, ++n) s += Y210(a.datos, a.fila, x, y);
    return n ? s / n : 0;
}

int ProjectXMain(int argc, char** argv) {
    std::string prueba, video, video2, logo, solo, cierre, revisa;
    std::string puertoSsh;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--selftest" && i + 1 < argc) prueba = argv[++i];
        else if (a == "--video" && i + 1 < argc) video = argv[++i];
        else if (a == "--video2" && i + 1 < argc) video2 = argv[++i];
        else if (a == "--solo" && i + 1 < argc) solo = "," + std::string(argv[++i]) + ",";  // solo esas pantallas, para probar rápido
        else if (a == "--ajustes" && i + 1 < argc) plat::SetConfigDir(std::string(argv[++i]) + "/");
        else if (a == "--prueba-cierre" && i + 1 < argc) cierre = argv[++i];
        else if (a == "--revisa" && i + 1 < argc) revisa = argv[++i];
        else if (a == "--logo" && i + 1 < argc) logo = argv[++i];
        else if (a == "--ssh" && i + 1 < argc) puertoSsh = argv[++i];  // dónde escucha pruebas/ssh.py, con usuario «dit» y contraseña «clave»
    }
    const bool test = !prueba.empty();
    Prueba pr;
    if (!cierre.empty() || !revisa.empty()) {
        const std::string d = cierre + revisa;
        plat::SetNoDialogs(true);
        plat::MakeDir(d);
        plat::SetConfigDir(d + "/");
        if (!revisa.empty()) pr.f = plat::OpenFile(d + "/revisa.txt", "w");
    }
    if (test) {
        plat::SetNoDialogs(true);
        plat::MakeDir(prueba);
        pr.f = plat::OpenFile(prueba + "/resultado.txt", "w");
        if (!pr.f) return 2;
        plat::MakeDir(prueba + "/ajustes");
        plat::SetConfigDir(prueba + "/ajustes/");
    }
    auto falla = [&](const std::string& e) {
        if (pr.f) { fprintf(pr.f, "MAL   %s\n", e.c_str()); fclose(pr.f); }
        plat::ShowError(e);
        return 1;
    };
    std::string err;
    auto comp = CreateCompositor();
    if (!comp || !comp->Init(err)) return falla("No se puede usar la tarjeta gráfica: " + err);
    ColorPaquete paq;
    if (!paq.Carga(plat::BundledPath("color.pak"), err)) return falla(err);
    auto color = CreaColorGpu();
    if (!color->Init(paq, comp->NativeDevice(), comp->NativeQueue(), err)) return falla(err);
    if (test && (solo.empty() || solo.find(",pruebas,") != std::string::npos)) { PruebaDatos(pr); PruebaMandos(pr); PruebaEnlaces(pr); PruebaAnc(pr); PruebaLlegan(pr); PruebaNombres(pr); PruebaGraba(pr); PruebaGuardado(pr); }
    if (test && solo.empty()) { PruebaColor(pr, *color, paq); PruebaCurvas(pr, *color); }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigInputTextCursorBlink = !test;
    io.ConfigDebugHighlightIdConflicts = false;  // es un aviso para programadores: de eso se ocupa la autoprueba
    ImGui::GetCurrentContext()->TestEngineHookItems = test;
    if (test) ImGui::GetCurrentContext()->ErrorCallback = [](ImGuiContext*, void*, const char* t) { ++erroresUi; fprintf(stderr, "interfaz: %s\n", t); };
    if (!plat::CreateMainWindow(1600, 960, !test && !pr.f && cierre.empty(), *comp, err)) return falla(err);
    ui::S = plat::WindowDpi();
    const plat::Fonts fu = plat::SystemFonts();
    ui::normal = fu.regular.empty() ? nullptr : io.Fonts->AddFontFromFileTTF(fu.regular.c_str(), 13);
    ui::negrita = fu.bold.empty() ? nullptr : io.Fonts->AddFontFromFileTTF(fu.bold.c_str(), 13);
    if (!ui::normal) ui::normal = io.Fonts->AddFontDefault();
    if (!ui::negrita) ui::negrita = ui::normal;
    ui::Estilo();

    Motor motor;
    motor.prueba = test;
    if (!motor.Init(*comp, *color, err)) return falla(err);
    Interfaz ventana(motor);
    Guardado guardado(motor, ventana);
    if (!test) {
        motor.guarda = true;
        guardado.Carga();
        if (!revisa.empty()) {
            const int n = Revisa(pr, motor, revisa);
            for (int i = 0; i < 6; ++i) { motor.Cuadro(); motor.FinCuadro(); }
            int con = 0;
            for (const auto& c : motor.pr.clips) con += motor.Miniatura(c) != nullptr;
            pr.Di(con >= 12, std::to_string(con) + " de " + std::to_string(motor.pr.clips.size()) + " miniaturas");
            fclose(pr.f);
            return n || pr.mal ? 1 : 0;
        }
        if (cierre.empty()) {
            AjaLog("arranque");
            plat::StartGuardian();
            motor.BuscaTarjetas();
            ventana.tangent = std::make_unique<Tangent>(plat::ConfigPath("tangent"));
            ventana.deck = std::make_unique<StreamDeck>(plat::BundledPath("Inter-SemiBold.ttf"));
        }
    }
    if (!cierre.empty()) {
        guardado.cada = 0;
        std::thread([] {  // y a la vez, otro archivo escrito sin descanso
            const std::string r = plat::ConfigPath("machaca.txt");
            for (int k = 0;; ++k) { Filas f("machaca"); for (int i = 0; i < 6000; ++i) f.F({"vuelta", std::to_string(k), "relleno para que tarde en escribirse"}); EscribeSeguro(r, f.Fin()); }
        }).detach();
    }
    for (int i = 0; i < 2 && i < (int)motor.cams.size(); ++i) {
        const std::string& v = i ? video2 : video;
        if (!v.empty() && !motor.PonEntrada(motor.cams[i], v, false)) motor.error = motor.cams[i].vivo.error;
    }

    using V = Interfaz;
    using M = Motor;
    double tInicio = 0, dop = 0, mio = 0;
    SalidaSimulada corteA, corteB;  // la cámara sola, y con la cortinilla
    std::vector<std::string> arrastrados;
    size_t conClips = 0;
    Look antesDeCargar;
    Cdl llega;
    uint64_t recIni = 0, recFin = 0;
    std::string recTc;
    FcScale escalaAntes;
    auto acaba = [](M& m) { for (int k = 0; k < 1200 && m.CierraVideos(); ++k) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); m.Cuadro(); m.FinCuadro(); } };
    HubSimulado hub;
    int conBuscador = 0;  // cuadros dibujados con un buscador del sistema abierto
    bool hayReal = false;
    PluginSimulado plugin;
    std::unique_ptr<CamaraWeb> web;
    std::unique_ptr<SonySimulada> sony;
    std::vector<std::string> venA;
    std::unique_ptr<RouterSimulado> rou;
    Look lookA;
    std::vector<Look> looksA;
    double tWeb = 0, duraWeb = 0;
    auto Reloj = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    int dosImagenes = 0;
    auto cdlDe = [](M& m, const char* id) { const Look& l = m.pr.Busca(id)->look; return CdlDelClip(l, l.salidas[0]); };
    std::string toma;
    static const std::vector<Escena> esc = {
        {"01_principal", [](V& v, M&) { v.meta = 0; }},
        {"02_ajustes_color", [](V& v, M& m) { Look l = m.cams[0].look; l.nodos[1].g.exp = .6; l.nodos[1].g.con = 1.15; l.nodos[1].g.temp = .3; m.PonLook(m.cams[0], l); v.sel = {"A012C007", "B008C007", "A012C006"}; v.capa = 0; v.escAbierto = true; }},
        {"03_sdr_hdr", [](V& v, M& m) { Look l = m.cams[0].look; AnadeNodo(l, Nodo::Hue); v.rama = AnadeSalida(l); m.PonLook(m.cams[0], l); v.nodo = (int)l.nodos.size() - 1; }},
        {"04_playback", [](V& v, M& m) { m.Reproduce("A012C007"); v.cam = 'A'; v.nodo = -1; Look l = m.LookDe(m.cams[0]); l.nodos[1].g.gain[0] = 1.15; m.PonLook(m.cams[0], l); }},
        {"05_privado", [](V& v, M& m) { m.VuelveADirecto(); v.cam = 'B'; v.nodo = -1; m.cams[1].privado = true; Look l = m.cams[1].look; PonPipeline(l, Pipe::Log); m.PonLook(m.cams[1], l); },
         -1, -1, -1, -1, -1, 0, [&](V&, M& m) { pr.Di(!IgualLook(m.cams[1].look, m.cams[1].enviado), "en privado, lo enviado no cambia"); }},
        {"06_exportar", [](V& v, M& m) { m.perdido.clear(); m.cams[1].privado = false; m.cams[1].enviado = m.cams[1].look; v.sel.clear(); for (const auto& c : m.pr.clips) v.expClips.push_back(c.id); v.expTitulo = "Rodaje"; v.op.edl = v.op.csv = true; v.op.carpeta = "Exportar"; v.exportando = true; }},
        {"07_scopes", [](V& v, M& m) { v.exportando = false; v.cam = 'A'; for (int i = 0; i < (int)m.cfg.layouts.size(); ++i) if (m.cfg.layouts[i].name == "A y B + scopes") v.layout = i; v.capa = (int)m.cfg.layouts[v.layout].layers.size() - 1; }},
        {"08_proyectos", [&](V& v, M& m) { v.pantalla = V::Proyectos; m.pr.claqueta["prod"] = "Productora de prueba"; m.pr.claqueta["dir"] = "Nombre Apellido"; m.pr.claqueta["dit"] = "Nombre Apellido"; if (!logo.empty()) { int w = 0, h = 0; pr.Di(m.PonLogo(logo) && m.Logo(w, h) && w == 600 && h == 300, "el logo se carga de un PNG"); } }},
        {"09_ajustes", [](V& v, M&) { v.pantalla = V::Ajustes; v.ajuste = "etiquetas"; }},
        {"10_grabando", [](V& v, M& m) { v.pantalla = V::Principal; v.cam = 'A'; v.layout = 0; v.capa = -1; m.Graba(true); }, -1, -1, -1, -1, -1, 1.5},
        {"inicio_aqui_1", [](V&, M&) { Pulsa(ImGuiKey_I); }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) { pr.Di(m.grabIn > 1 && m.grabMarcas.empty(), "grabando, la tecla I pone el inicio: " + N(m.grabIn) + " s"); tInicio = m.grabIn; }},
        {"10b_inicio_aqui", [](V&, M&) { Pulsa(ImGuiKey_I); }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) { pr.Di(m.grabIn > tInicio && m.grabMarcas == std::vector<double>({tInicio}), "otra vez, se queda el último, y el de antes pasa a ser una marca"); tInicio = m.grabIn; }},
        {"11_grabado", [](V& v, M& m) { m.pr.cortoSeg = 0; m.Graba(false); v.foco = "g1"; }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             const Clip &a = m.pr.clips[0], &b = m.pr.clips[1];
             pr.Di(!a.grab.empty() && a.grab == b.grab, "los clips del mismo trigger quedan emparejados");
             pr.Di(a.desde >= 0 && b.desde >= 0 && a.desde < a.Dur() && a.marcas.size() == 1 && (!a.archivo.empty() || a.desde == tInicio), "y llevan el inicio marcado: " + N(a.desde) + " de " + N(a.Dur()) + " s");
         }},
        {"12_playback_grabado", [](V& v, M& m) { m.Reproduce(m.pr.clips[0].id); v.sel = {m.pr.clips[0].id}; }},
        {"13_false_color", [](V& v, M& m) { m.VuelveADirecto(); v.sel.clear(); v.nodo = -1; v.foco = "g1\x1f" "3\x1f" "42"; LayoutConfig l = LayoutsDeFabrica()[0]; l.name = "Prueba"; l.layers[0].fc = "auto"; l.layers[0].cropOn = true; l.layers[0].cropMode = 1; l.layers[0].crop[0] = l.layers[0].crop[1] = .1f; l.layers[0].crop[2] = l.layers[0].crop[3] = .8f; l.layers[0].pins = {.5f, .5f}; m.cfg.layouts.push_back(l); v.layout = (int)m.cfg.layouts.size() - 1; v.capa = 0; }},
        // tarjetas de mentira: una cámara C por SDI y dos salidas a la vez, de distinto tamaño
        {"14_sdi", [&](V& v, M& m) {
             for (int i = 1; i <= 4; ++i) m.AnadeToma(TomaSimulada("sim:" + std::to_string(i), "Tarjeta de prueba SDI " + std::to_string(i)));
             Camara* c = m.AnadeCamara();
             pr.Di(c && c->id == 'C' && m.PonEntrada(*c, "sim:1", true), "una tercera cámara entra por una toma SDI");
             pr.Di(m.QuienUsa("sim:1") != "" && m.Libres(true, "").size() == 3, "la toma en uso no se ofrece a las salidas");
             LayoutConfig l;
             l.name = "C limpia";
             LayerConfig k;
             k.id = 1; k.input = 2; k.vista = 2;
             k.cell[0] = k.cell[1] = 0; k.cell[2] = k.cell[3] = 1;
             l.layers = {k};
             m.cfg.layouts.push_back(l);
             l.name = "C reducida";
             l.layers[0].cell[2] = l.layers[0].cell[3] = .5f;
             m.cfg.layouts.push_back(l);
             m.salidas[0].toma = "sim:2"; m.salidas[0].layout = "C limpia"; m.salidas[0].formato = "2160p25"; m.salidas[0].reinicia = true;
             Salida& s = m.AnadeSalida();
             s.toma = "sim:3"; s.layout = "C reducida";
             v.layout = (int)m.cfg.layouts.size() - 1; v.capa = 0; v.cam = 'C';
         }, -1, -1, -1, -1, -1, 4, [&](V&, M& m) {
             pr.Di(m.salidas[0].out && m.salidas[1].out, "las dos salidas SDI están en marcha: " + m.salidas[0].modo + " y " + m.salidas[1].modo + (m.salidas[0].error + m.salidas[1].error));
             const SalidaSimulada a = UltimoCuadro("sim:2"), b = UltimoCuadro("sim:3");
             pr.Di(a.w == 3840 && b.w == 1920 && a.cuadros > 1 && b.cuadros > 1, "cada una con su tamaño y su ritmo: " + std::to_string(a.cuadros) + " y " + std::to_string(b.cuadros) + " cuadros");
             int peor = 0, peor2 = 0;
             auto rampa = [](double p) { const int i = (int)p; const double f = p - i; auto v = [](int q) { return 64 + q * 876 / 1919; }; return (int)std::lround(v(i) * (1 - f) + v(i + 1) * f); };  // la señal ya viene en códigos enteros
             if (a.w == 3840 && b.w == 1920) {
                 for (int x = 40; x < 3800; x += 97) peor = std::max(peor, std::abs(Y210(a.datos, a.fila, x, 1000) - rampa(x / 2.0 - .25)));
                 for (int x = 20; x < 940; x += 37) peor2 = std::max(peor2, std::abs(Y210(b.datos, b.fila, x, 270) - rampa(x * 2 + .5)));
                 pr.Di(peor <= 1, "la señal limpia ampliada a UHD conserva los niveles: diferencia máxima de " + std::to_string(peor) + " sobre 1023");
                 pr.Di(peor2 <= 1, "reducida a la mitad, también: " + std::to_string(peor2) + " sobre 1023");
                 pr.Di(Y210(b.datos, b.fila, 1500, 800) == 64, "fuera de la capa, la salida va en negro");
             }
             m.salidas[0].formato = "auto";
             m.salidas[0].reinicia = true;
         }},
        {"15_sin_senal", [](V&, M&) { SenalSimulada(false); }, -1, -1, -1, -1, -1, 3, [&](V&, M& m) {
             const SalidaSimulada a = UltimoCuadro("sim:3");
             int mx = 0;
             if (a.w) for (int x = 0; x < 1920; x += 50) mx = std::max(mx, Y210(a.datos, a.fila, x, 270));
             pr.Di(a.w && mx <= 64, "al perder la señal, la salida se queda en negro, no con la imagen congelada (luma " + std::to_string(mx) + ")");
             int w, h;
             pr.Di(!m.TamanoEntrada(2, w, h), "y la cámara sale sin señal");
         }},
        {"16_entrada", [](V& v, M&) { SenalSimulada(true); v.entradaDe = 'C'; }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             m.cadaDisco = 1e9;  // y que no llegue otra medida a mitad de la prueba
             for (int k = 0; k < 40; ++k) { m.MinutosDisco(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
             const double min = m.MinutosDisco(), libre = m.libreDisco;
             pr.Di(libre > 0 && min > 0, "se sabe lo que queda en el disco para las tomas SDI: " + std::to_string((int)min) + " min");
             m.libreDisco = libre / 2;
             pr.Di(std::fabs(m.MinutosDisco() - min / 2) < 1 + min * .01, "con la mitad de sitio, la mitad");
             m.libreDisco = 122e6 / 8 * 60 * 12;  // unos doce minutos de ProRes 422 en HD: sale el aviso arriba
         }},
        {"disco", [](V& v, M&) { v.entradaDe = 0; }, -1, -1, -1, -1, -1, .3, [&](V&, M& m) { m.cadaDisco = 5; m.libreDisco = -1; }},
        {"17_montaje_guardado", [](V& v, M& m) { v.entradaDe = 0; }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             m.mesas.bolas = 1.5; m.mesas.sop = true; m.mesas.boton[0] = {2, true, "privado"}; m.mesas.boton[1] = {1, false, ""}; m.mesas.capa[2][1] = {kAroCuadro, 0}; m.mesas.atajos = {{"grabar", "Ctrl+Shift+G"}, {"layout:0|A | B", "F5"}, {"marca", ""}};
             const std::string t = m.TextoMontaje();
             m.mesas = ConfigMesas();
             m.LeeMontaje(t);
             pr.Di(m.mesas.bolas == 1.5 && m.mesas.sop && m.mesas.boton[0].que == 2 && m.mesas.boton[0].interruptor && m.mesas.boton[0].accion == "privado" && m.mesas.boton[1].que == 1 && !m.mesas.boton[1].interruptor && m.mesas.capa[2][1].aro == kAroCuadro && m.mesas.capa[2][1].bola == 0 && m.mesas.capa[0][0].aro == ConfigMesas().capa[0][0].aro && m.mesas.atajos.size() == 3 && m.mesas.atajos["grabar"] == "Ctrl+Shift+G" && m.mesas.atajos["layout:0|A | B"] == "F5" && m.mesas.atajos.count("marca") && m.mesas.atajos["marca"].empty(), "lo de las mesas y los atajos de teclado se guarda");
             pr.Di(m.TextoMontaje() == t && m.cams.size() == 3 && m.salidas.size() == 2, "cámaras y salidas se guardan y se recuperan");
             std::string e;
             AppConfig c;
             pr.Di(LoadConfigTexto(TextoConfig(m.cfg), c, e) && c.layouts.size() == m.cfg.layouts.size() && c.layouts.back().name == "C reducida" && c.layouts.back().layers[0].vista == 2, "y los layouts, con lo que enseña cada capa");
             m.mesas = ConfigMesas();
             m.QuitaSalida(1);
             m.QuitaCamara('C');
             m.salidas[0].toma.clear();
             m.salidas[0].reinicia = true;
             m.salidas[0].layout = m.cfg.layouts[0].name;
         }},
        {"privado_1", [](V& v, M& m) { m.aviso.clear(); v.layout = 0; v.capa = -1; v.cam = 'A'; v.nodo = -1; }, 1727, 120, 0, -1, -1, 0, [&](V&, M& m) {
             pr.Di(m.cams[0].privado, "el botón «Privado» lo activa");
             Look l = m.cams[0].look; l.nodos[1].g.exp = -.5; m.PonLook(m.cams[0], l);
         }},
        {"privado_2", [](V&, M&) {}, 1650, 120, 0, -1, -1, 0, [&](V&, M& m) { pr.Di(!m.cams[0].privado && m.cams[0].enviado.nodos[1].g.exp == -.5, "al volver a pulsarlo se desactiva y se envía lo cambiado"); m.aviso.clear(); }},
        {"ancho", [](V&, M&) {}, 449, 98, 0, 509, 98, 0, [&](V& v, M&) { pr.Di(v.anchos["clip"] > 125 && v.ordenCol.empty(), "las columnas se ensanchan arrastrando su borde: " + N(v.anchos["clip"]) + " puntos"); }},
        {"ordena_1", [](V&, M&) {}, 535, 98, 0, -1, -1, 0, [&](V& v, M&) { pr.Di(v.ordenCol == "sc" && !v.ordenAsc, "un clic en la cabecera ordena de mayor a menor"); }},
        {"ordena_2", [](V&, M&) {}, 537, 98, 0, -1, -1, 0, [&](V& v, M&) { pr.Di(v.ordenCol == "sc" && v.ordenAsc, "otro clic, de menor a mayor"); v.ordenCol.clear(); }},
        {"mueve_capa", [](V&, M&) {}, 650, 770, 0, 720, 790, 0, [&](V& v, M& m) {
             const auto& l = m.cfg.layouts[0];
             pr.Di(v.capa >= 0 && !l.autoLayout && l.layers[v.capa].cell[0] > .05f, "una capa se coge y se mueve con el ratón");
             m.cfg.layouts[0] = LayoutsDeFabrica()[0]; v.capa = -1;
         }},
        // ---- playback: dos clips del mismo trigger, con timecodes que no se parecen
        {"30_dos_a_la_vez", [&](V& v, M& m) {
             m.VuelveADirecto();
             v.foco = "g3"; v.sel.clear(); v.capa = -1; v.cam = 'A';
             for (int i = 0; i < 2; ++i) {
                 Clip k = m.pr.clips[i];
                 k.id = i ? "B001C902" : "A001C901";
                 k.archivo = video;
                 k.in = i ? .4 : 0; k.out = k.in + 2;
                 k.grab = "prueba"; k.desde = -1; k.marcas.clear();
                 k.d["tc"] = i ? "02:00:00:00" : "15:10:20:05"; k.d["tco"] = i ? "02:00:02:00" : "15:10:22:05"; k.fpsTc = 25;
                 m.pr.clips.push_back(k);
             }
             m.Reproduce("A001C901");
         }, -1, -1, -1, -1, -1, 3, [&](V&, M& m) {
             const Transporte* t = m.Tr(0);
             pr.Di(t && t->p.size() == 2 && t->como == Proyecto::Trigger && m.cams[0].play == "A001C901" && m.cams[1].play == "B001C902", "doble clic en uno y salen los dos, cada uno en su cámara");
             if (!video.empty()) pr.Di(std::fabs(PosClip(m, 0) - PosClip(m, 1)) < .13, "van a la vez: " + N(PosClip(m, 0)) + " y " + N(PosClip(m, 1)) + " s, después de dar la vuelta");
             pr.Di(std::fabs(t->largo - 2) < .01 && t->t < 2, "la línea dura lo que el clip y se repite: " + N(t->t) + " de " + N(t->largo) + " s");
         }},
        {"pausa", [](V&, M&) { Pulsa(ImGuiKey_Space); }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) { pr.Di(m.Tr(0)->pausa, "espacio: pausa"); m.IrA(0, 1); }},
        {"cuadro", [&](V&, M& m) { Pulsa(ImGuiKey_RightArrow); }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(std::fabs(m.Tr(0)->t - 1.04) < .001, "flecha derecha: un cuadro justo, de 1 a " + N(m.Tr(0)->t) + " s");
             if (!video.empty()) pr.Di(std::fabs(PosClip(m, 0) - 1.04) < .001 && std::fabs(PosClip(m, 1) - 1.04) < .001, "y los dos vídeos están en ese cuadro: " + N(PosClip(m, 0)) + " y " + N(PosClip(m, 1)));
         }},
        {"cuadro_atras", [&](V&, M&) { Pulsa(ImGuiKey_LeftArrow, ImGuiMod_Shift); }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) { pr.Di(std::fabs(m.Tr(0)->t - .64) < .001, "Mayúsculas y flecha izquierda: diez atrás"); }},
        {"pone_in", [&](V&, M&) { Pulsa(ImGuiKey_I); }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) { pr.Di(std::fabs(m.pr.Busca("A001C901")->desde - .64) < .001 && std::fabs(m.pr.Busca("B001C902")->desde - .64) < .001, "I pone el in en los dos clips"); m.IrA(0, 1.2); }},
        {"pone_marca", [&](V&, M&) { Pulsa(ImGuiKey_M); }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) { pr.Di(m.Marcas(*m.Tr(0)).size() == 1 && std::fabs(m.Marcas(*m.Tr(0))[0].t - 1.2) < .001, "M pone una marca"); m.IrA(0, 1.6); }},
        {"pone_out", [&](V&, M&) { Pulsa(ImGuiKey_O); }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) { pr.Di(std::fabs(m.Out(*m.Tr(0)) - 1.64) < .001, "O pone el out, con ese cuadro dentro"); }},
        {"31_marcas", [&](V&, M&) { Pulsa(ImGuiKey_UpArrow); }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(std::fabs(m.Tr(0)->t - 1.2) < .001, "flecha arriba: a la marca anterior");
             m.VuelveADirecto();
             m.Reproduce("B001C902");
         }},
        {"empieza_en_in", [&](V&, M&) {}, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             // sin dibujar la interfaz, que aquí va muy lenta: el motor y los archivos a su ritmo durante tres segundos
             double mn = 9, mx = 0, sep = 0, media = 0, ant = -1;
             int vueltas = 0, medidas = 0;
             const auto t0 = std::chrono::steady_clock::now();
             while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 3) {
                 m.Cuadro();
                 m.FinCuadro();
                 const Transporte& t = *m.Tr(0);
                 mn = std::min(mn, t.t); mx = std::max(mx, t.t);
                 vueltas += t.t < ant - .3;
                 ant = t.t;
                 if (!video.empty() && !t.espera) { const double q = std::fabs(PosClip(m, 0) - PosClip(m, 1)); ++medidas; media += q; sep = std::max(sep, q); }
                 std::this_thread::sleep_for(std::chrono::milliseconds(10));
             }
             pr.Di(m.Tr(0)->p[0].cam == 'B' && mn >= .639 && mx < 1.64 && mx > 1.4 && vueltas >= 1, "al dar a playback empieza en el in y se repite entre in y out: de " + N(mn) + " a " + N(mx) + " s, " + std::to_string(vueltas) + " vueltas");
             if (!video.empty()) pr.Di(media / medidas < .04 && sep < .17, "los dos archivos van a menos de un cuadro de media: " + N(media / medidas) + " s; lo que más, " + N(sep) + " s, en " + std::to_string(medidas) + " medidas");  // el equipo que compila va muy justo
             m.Pausa(0, true);
         }},
        {"linea_clic", [](V&, M&) {}, 905, 458, 0, -1, -1, .5, [&](V&, M& m) { pr.Di(std::fabs(m.Tr(0)->t - 1) < .05, "un clic en la línea lleva la cabeza ahí: " + N(m.Tr(0)->t) + " s"); }},
        {"linea_arrastra", [](V&, M&) {}, 905, 458, 0, 1100, 458, .5, [&](V&, M& m) { pr.Di(std::fabs(m.Tr(0)->t - 1.31) < .05 && m.Tr(0)->pausa, "y se arrastra: " + N(m.Tr(0)->t) + " s"); }},
        {"directo", [](V&, M&) { Pulsa(ImGuiKey_D); }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) { pr.Di(!m.EnPlayback() && !m.Tr(0), "D vuelve al directo"); }},
        // ---- referencias, y un monitor que no se entera de nada de esto
        {"32_referencias", [&](V& v, M& m) {
             m.CargaRef('1', "A001C901"); m.CargaRef('2', "A012C002");
             LayoutConfig l = LayoutsDeFabrica()[0];
             l.name = "A | Ref 1";
             l.layers[0].input = NumDe('1');
             m.cfg.layouts.push_back(l);
             v.layout = (int)m.cfg.layouts.size() - 1; v.cam = '1'; v.capa = 0;
         }, -1, -1, -1, -1, -1, 1.5, [&](V& v, M& m) {
             int w = 0, h = 0;
             pr.Di(m.refs.size() == 2 && m.TamanoEntrada(NumDe('1'), w, h) && m.TamanoEntrada(NumDe('2'), w, h) && !m.EnPlayback(), "dos clips de referencia con imagen, y las cámaras siguen en directo");
             pr.Di(m.Tr('1')->pausa && std::fabs(m.Tr('1')->t - .64) < .001 && v.Linea() == '1', "la referencia se queda parada en su in, y la línea de tiempo es la suya");
             Filas f("sesion");
             m.PonSesion(f);
             m.QuitaRef('1');
             m.LeeSesion(LeeFilas(f.Fin()));
             pr.Di(m.refs.size() == 2 && m.Tr('1') && std::fabs(m.Tr('1')->t - .64) < .001, "y se recupera al volver a abrir");
         }},
        {"dop_1", [&](V& v, M& m) {
             m.PonEntrada(m.cams[0], "", false);
             m.cams[0].enviado = m.cams[0].look;
             m.salidas[0].toma = "sim:2"; m.salidas[0].layout = "A"; m.salidas[0].directo = true; m.salidas[0].reinicia = true;
             Salida& s = m.AnadeSalida();
             s.toma = "sim:3"; s.layout = "A";
             v.layout = 1; v.cam = 'A';
         }, -1, -1, -1, -1, -1, 3, [&](V&, M& m) { dop = MediaY("sim:2"); mio = MediaY("sim:3"); pr.Di(dop > 100 && std::fabs(dop - mio) < 1, "en directo, los dos monitores enseñan lo mismo: " + N(dop) + " y " + N(mio)); }},
        {"33_dop_playback", [&](V&, M& m) { m.pr.Busca("A012C002")->look.nodos[1].g.exp = -2.5; m.Reproduce("A012C002"); }, -1, -1, -1, -1, -1, 3, [&](V&, M& m) {
             const double a = MediaY("sim:2"), b = MediaY("sim:3");
             pr.Di(std::fabs(a - dop) < 1 && b < mio - 40, "con un playback, el «siempre en directo» no cambia (" + N(a) + ") y el otro sí (" + N(b) + ")");
             m.VuelveADirecto();
             m.cams[0].privado = true;
             Look l = m.cams[0].look; l.nodos[1].g.exp = -2.5; m.PonLook(m.cams[0], l);
         }},
        {"dop_privado", [&](V&, M&) {}, -1, -1, -1, -1, -1, 3, [&](V&, M& m) {
             const double a = MediaY("sim:2"), b = MediaY("sim:3");
             pr.Di(std::fabs(a - dop) < 1 && b < mio - 40, "ni ve las pruebas en privado (" + N(a) + "; el otro, " + N(b) + ")");
             const std::string t = m.TextoMontaje();
             m.LeeMontaje(t);
             pr.Di(m.salidas[0].directo && !m.salidas[1].directo && m.TextoMontaje() == t, "el ajuste se guarda");
             m.cams[0].privado = false;
             m.QuitaSalida(1);
             m.salidas[0].toma.clear(); m.salidas[0].directo = false; m.salidas[0].reinicia = true;
             while (!m.refs.empty()) m.QuitaRef(m.refs[0].id);
             if (!video.empty()) m.PonEntrada(m.cams[0], video, false);
         }},
        // ---- false color: la escala sigue a lo que se mide
        {"34_escala", [&](V& v, M& m) {
             LayoutConfig l = LayoutsDeFabrica()[1];
             l.name = "FC";
             l.layers[0].fc = m.cfg.fcDefaultStops; l.layers[0].fcIre = m.cfg.fcDefaultIre; l.layers[0].fcAfterLut = true;
             LayerConfig k;
             k.kind = 1; k.parent = 1; k.id = 2; k.fc = l.layers[0].fc; k.rel[1] = .92f; k.rel[2] = 1; k.rel[3] = .08f;
             l.layers.push_back(k);
             SyncSubLayers(l);
             m.cfg.layouts.push_back(l);
             v.layout = (int)m.cfg.layouts.size() - 1; v.capa = 0; v.escAbierto = false; v.cam = 'A';
         }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             LayerConfig& l = m.cfg.layouts.back().layers[0];
             auto es = [&] { const FcScale* s = FcFindScale(m.cfg, EscalaFc(m.cfg, l, m.Mide(l))); return s && s->stops ? std::string("Stops") : std::string("IRE"); };
             const std::string a = es(); l.vista = 2; const std::string b = es(); l.vista = 0; const std::string c = es(); l.fcAfterLut = false; const std::string d = es();
             pr.Di(a == "IRE" && b == "Stops" && c == "IRE" && d == "Stops", "midiendo la imagen, con look va en IRE y en log pasa a Stops; midiendo la señal, en Stops: " + a + ", " + b + ", " + c + ", " + d);
             l.vista = 2; l.fcAfterLut = true;
         }},
        {"35_escala_log", [](V&, M&) {}, -1, -1, -1, -1, -1, 0, [&](V&, M& m) { SyncSubLayers(m.cfg.layouts.back()); pr.Di(m.cfg.layouts.back().layers[1].vista == 2 && m.cfg.layouts.back().layers[1].fcAfterLut, "y la leyenda la sigue"); m.cfg.layouts.pop_back(); }},
        // ---- cortinilla y guías, medidas en la salida SDI; la otra salida, «siempre en directo», enseña la cámara sin nada
        {"73_cortinilla", [&](V& v, M& m) {
             for (int i = 0; i < 2; ++i) { Camara& c = m.cams[i]; m.PonEntrada(c, "", false); c.vista = 0; c.privado = c.unida = false; c.look = m.pr.looks.back(); if (i) c.look.nodos[1].g.exp = -2.5; c.enviado = c.look; }
             LayoutConfig l;
             l.name = "Corte";
             l.layers = {LayerConfig()};
             l.layers[0].id = 1;
             m.cfg.layouts.push_back(l);
             v.layout = (int)m.cfg.layouts.size() - 1; v.capa = 0; v.cam = 'A'; v.pantalla = V::Principal;
             m.salidas[0].toma = "sim:2"; m.salidas[0].layout = "Corte"; m.salidas[0].directo = false; m.salidas[0].reinicia = true;
             Salida& s = m.AnadeSalida();
             s.toma = "sim:3"; s.layout = "Corte"; s.directo = true;
             pr.Di(v.Haz("cortina") && m.cams[0].cortina && m.cams[0].con == 'B', "la cortinilla se pone con su atajo; sin referencias, con la otra cámara");
         }, -1, -1, -1, -1, -1, 3, [&](V&, M& m) {
             corteA = UltimoCuadro("sim:3"); corteB = UltimoCuadro("sim:2");
             int izq = 0, der = 1023;
             if (corteA.w == 1920 && corteB.w == 1920)
                 for (int y = 330; y < 1000; y += 61) for (int x = 30; x < 1900; x += 53) { const int k = Y210(corteA.datos, corteA.fila, x, y) - Y210(corteB.datos, corteB.fila, x, y); if (x < 950) izq = std::max(izq, std::abs(k)); else if (x > 970 && Y210(corteA.datos, corteA.fila, x, y) > 300) der = std::min(der, k); }
             pr.Di(corteA.w && izq <= 1 && der > 40 && der < 1023, "vertical: a la izquierda, la misma cámara (" + std::to_string(izq) + "); a la derecha, la otra (al menos " + std::to_string(der) + " de diferencia). El «siempre en directo» no la enseña");
         }},
        {"cortinilla_arrastra", [](V&, M&) {}, 789, 850, 0, 694, 850, 0, [&](V&, M& m) {
             const LayerConfig& l = m.cfg.layouts.back().layers[0];
             pr.Di(std::fabs(m.cams[0].cortePos - .32) < .02 && l.cell[0] == 0 && l.cell[2] == 1, "la división se arrastra en la imagen, y la capa no se mueve: " + N(m.cams[0].cortePos));
             m.cams[0].corte = 1; m.cams[0].cortePos = .75;
         }},
        {"cortinilla_h", [](V&, M&) {}, -1, -1, -1, -1, -1, 2, [&](V&, M& m) {
             const SalidaSimulada b = UltimoCuadro("sim:2");
             int arr = 0, aba = 1023;
             if (b.w == 1920) for (int x = 30; x < 1900; x += 53) { arr = std::max(arr, std::abs(Y210(corteA.datos, corteA.fila, x, 700) - Y210(b.datos, b.fila, x, 700))); aba = std::min(aba, Y210(corteA.datos, corteA.fila, x, 1000) - Y210(b.datos, b.fila, x, 1000)); }
             pr.Di(b.w && arr <= 1 && aba > 40, "horizontal, al 75 %: encima la misma y debajo la otra");
             m.cams[0].corte = 2; m.cams[0].cortePos = .5;
         }},
        {"74_cortinilla_mezcla", [](V&, M&) {}, -1, -1, -1, -1, -1, 2, [&](V& v, M& m) {
             const SalidaSimulada b = UltimoCuadro("sim:2");
             double peor = 0;
             if (b.w == 1920) for (int y = 330; y < 1000; y += 61) for (int x = 980; x < 1900; x += 53) peor = std::max(peor, std::fabs((Y210(corteA.datos, corteA.fila, x, y) + Y210(corteB.datos, corteB.fila, x, y)) / 2.0 - Y210(b.datos, b.fila, x, y)));
             pr.Di(b.w && peor <= 1.5, "mezcla al 50 %: la media de las dos, con " + N(peor) + " sobre 1023 de error");
             Filas f("sesion");
             m.PonSesion(f);
             m.cams[0].cortina = false; m.cams[0].con = 0; m.cams[0].corte = 0; m.cams[0].cortePos = .1;
             m.LeeSesion(LeeFilas(f.Fin()));
             pr.Di(m.cams[0].cortina && m.cams[0].con == 'B' && m.cams[0].corte == 2 && m.cams[0].cortePos == .5, "la cortinilla se recuerda al volver a abrir");
             m.cams[0].corte = 0;
             m.CargaRef('1', "A012C002");
         }},
        {"75_cortinilla_ref", [&](V& v, M&) { v.Haz("cortina"); v.Haz("cortina"); }, -1, -1, -1, -1, -1, 1.5, [&](V& v, M& m) {
             pr.Di(m.cams[0].cortina && m.cams[0].con == 'B', "al volver a ponerla, sigue con la última que se usó");
             pr.Di(v.PonCortina(m.cams[0], '1') && v.PonCortina(m.refs[0], 'B') && !v.PonCortina(m.cams[0], 'A') && m.cams[0].con == '1', "vale para una referencia, y desde una referencia; con ella misma, no");
             m.refs[0].cortina = false;
             m.cams[0].cortina = false;
             m.cfg.layouts.back().layers[0].guias = true;
             m.pr.guias = GuiasDeFabrica();
             m.pr.guias.sombra = .5;
         }},
        {"76_guias", [](V&, M&) {}, -1, -1, -1, -1, -1, 2, [&](V& v, M& m) {
             const SalidaSimulada b = UltimoCuadro("sim:2");
             int linea = 0, junto = 0, fuera = 0;
             if (b.w == 1920) for (int x = 40; x < 1880; x += 41) {
                 auto a = [&](int y) { return Y210(corteA.datos, corteA.fila, x, y); };
                 auto g = [&](int y) { return Y210(b.datos, b.fila, x, y); };
                 for (int y : {138, 139}) linea = std::max(linea, std::abs(g(y) - (int)std::lround(a(y) * .1 + 940 * .9)));
                 junto = std::max(junto, std::abs(g(141) - a(141)));
                 fuera = std::max(fuera, std::abs(g(60) - (int)std::lround(64 + (a(60) - 64) * .5)));
             }
             pr.Di(b.w && linea <= 2 && junto <= 1 && fuera <= 2, "2,39:1 en HD: la línea en su sitio, por dentro limpio y por fuera a la mitad (" + std::to_string(linea) + ", " + std::to_string(junto) + " y " + std::to_string(fuera) + " sobre 1023)");
             m.QuitaSalida(1);
             m.salidas[0].toma.clear(); m.salidas[0].reinicia = true;
             m.pr.guias.v.push_back({"Redes", true, 9 / 16., 0, 100, 0, 0, 90, 1, {}});
             m.pr.guias.centro = true;
             v.capa = 0;
         }},
        {"77_guias_dos", [](V&, M&) {}, -1, -1, -1, -1, -1, .5},
        {"78_guias_ventana", [](V& v, M& m) { v.AbreGuias(0); v.guiaEd = 1; }, -1, -1, -1, -1, -1, .5, [&](V& v, M&) {
             EscribeSeguro(prueba + "/2.39 y 1.78.xml", kXmlArri);
             v.ImportaGuias(prueba + "/2.39 y 1.78.xml");
         }},
        {"79_guias_importada", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(m.pr.guias.v.size() == 3 && v.guiaEd == 2 && m.pr.guias.v[2].nombre == "2.39 y 1.78" && m.pr.guias.v[2].lineas.size() == 32, "se importan las de ARRI");
         }},
        {"guias_fin", [&](V& v, M& m) {
             v.pantalla = V::Principal; m.pr.guias = GuiasDeFabrica(); v.Haz("guias");
             pr.Di(!m.cfg.layouts.back().layers[0].guias, "y su atajo las quita y las pone");
             m.cfg.layouts.pop_back(); v.layout = 0; v.capa = -1; m.salidas[0].layout = m.cfg.layouts[0].name; m.aviso.clear();
             while (!m.refs.empty()) m.QuitaRef(m.refs[0].id);
             for (auto& c : m.cams) { c.con = 0; c.cortina = false; c.look = m.pr.looks.back(); c.enviado = c.look; }
             if (!video.empty()) m.PonEntrada(m.cams[0], video, false);
             if (!video2.empty()) m.PonEntrada(m.cams[1], video2, false);
         }},
        // ---- cámaras enlazadas y restablecer
        {"36_enlazadas", [&](V& v, M& m) { v.layout = 0; v.capa = -1; v.cam = 'A'; v.nodo = -1; for (int i = 0; i < 2; ++i) { m.cams[i].look = m.pr.looks[0]; m.cams[i].enviado = m.cams[i].look; m.cams[i].unida = true; } m.cams[1].look.nodos[1].g.exp = .4; m.cams[1].enviado = m.cams[1].look; }},
        {"enlazadas_mueve", [](V&, M&) {}, 1731, 570, 0, 1759, 570, 0, [&](V&, M& m) {
             const double a = m.cams[0].look.nodos[1].g.exp, b = m.cams[1].look.nodos[1].g.exp;
             pr.Di(a > .5 && std::fabs(b - a - .4) < 1e-6, "al mover la exposición de A, B se mueve lo mismo: " + N(a) + " y " + N(b));
         }},
        {"restablece_gain", [](V&, M&) {}, 1870, 410, 0, -1, -1, 0, [&](V&, M& m) { pr.Di(m.cams[0].look.nodos[1].g.gain[0] == 1 && m.cams[1].look.nodos[1].g.gain[2] == 1 && m.cams[0].look.nodos[1].g.exp > .5, "la flecha de una rueda restablece solo esa rueda, en las dos cámaras"); }},
        {"restablece_nodo", [](V&, M&) {}, 1884, 354, 0, -1, -1, 0, [&](V&, M& m) { pr.Di(m.cams[0].look.nodos[1].g.Cero() && m.cams[1].look.nodos[1].g.Cero(), "la flecha del nodo Balance lo pone entero a cero"); }},
        {"suelta_cadena", [](V&, M&) {}, 1711, 64, 0, -1, -1, 0, [&](V&, M& m) { pr.Di(!m.cams[0].unida && m.Unidas(m.cams[1]).empty(), "la cadena suelta la cámara"); }},
        {"37_curva", [&](V& v, M& m) { for (auto& c : m.cams) c.unida = false; Look l = m.cams[0].look; v.nodo = AnadeNodo(l, Nodo::Hue); l.nodos[v.nodo].c["hh"] = {0, 0, .1667, .5, .3333, 0, .6, -.4}; m.PonLook(m.cams[0], l); }},
        {"curva_punto", [](V&, M&) {}, 1840, 508, 0, 1840, 478, 0, [&](V& v, M& m) {
             auto& c = m.cams[0].look.nodos[v.nodo].c["hh"];
             pr.Di(c.size() == 10 && std::fabs(c[8] - .85) < .04 && c[9] > .4 && c[9] < .8, "un clic en la curva pone un punto y se arrastra: " + (c.size() > 9 ? N(c[8]) + ", " + N(c[9]) : std::string("no está")));
         }},
        {"curva_quita", [](V&, M&) {}, 1617, 483, 1, -1, -1, 0, [&](V& v, M& m) { pr.Di(m.cams[0].look.nodos[v.nodo].c["hh"].size() == 8, "clic derecho en un punto lo quita"); }},
        {"38_curva_rgb", [&](V& v, M& m) { Look l = m.cams[0].look; v.nodo = AnadeNodo(l, Nodo::Curvas); m.PonLook(m.cams[0], l); }},
        {"39_eliminar", [&](V& v, M&) { v.borrando = {"A001C901", "B001C902"}; }},
        {"elimina", [](V&, M&) {}, 957, 584, 0, -1, -1, 0, [&](V& v, M& m) {
             pr.Di(v.borrando.empty() && !m.pr.Busca("A001C901") && !m.pr.Busca("B001C902"), "«Solo de la biblioteca» quita los dos clips");
             FILE* f = video.empty() ? nullptr : plat::OpenFile(video, "rb");
             if (!video.empty()) pr.Di(f != nullptr, "y el vídeo que hace de cámara sigue en el disco");
             if (f) fclose(f);
             // borrar del disco: solo lo que ha grabado el programa
             const std::string a = prueba + "/propio.mov", b = prueba + "/ajeno.mov";
             EscribeSeguro(a, "a"); EscribeSeguro(b, "b");
             for (int i = 0; i < 2; ++i) { Clip k = m.pr.clips[0]; k.id = i ? "B009C002" : "A009C001"; k.archivo = i ? b : a; k.propio = !i; m.pr.clips.push_back(k); }
             const std::string e = m.Elimina({"A009C001", "B009C002"}, true);
             pr.Di(e.empty() && LeeArchivo(a).empty() && LeeArchivo(b) == "b" && !m.pr.Busca("A009C001"), "del disco solo se borra lo grabado por el programa, nunca otro vídeo" + (e.empty() ? "" : ": " + e));
             v.foco = "g1\x1f" "3\x1f" "42"; m.aviso.clear();
         }},
        {"elige_clip", [](V&, M&) {}, 420, 217, 0},
        {"supr", [](V&, M&) { Pulsa(ImGuiKey_Delete); }, -1, -1, -1, -1, -1, 0, [&](V& v, M&) { pr.Di(v.borrando == std::vector<std::string>({"A012C006"}), "Supr en la biblioteca pregunta antes de borrar"); }},
        {"cancela", [](V&, M&) { Pulsa(ImGuiKey_Escape); }, -1, -1, -1, -1, -1, 0, [&](V& v, M& m) { pr.Di(v.borrando.empty() && m.pr.Busca("A012C006"), "y con Esc no se borra nada"); v.sel.clear(); }},
        {"40_estrecha", [](V& v, M& m) { plat::SetWindowSize(1280, 720); m.Reproduce("A012C007"); m.PonMarca(0); }, -1, -1, -1, -1, -1, .5},
        {"41_ancha", [](V& v, M& m) { plat::SetWindowSize(1920, 1080); m.VuelveADirecto(); }},
        // ---- elegir con un recuadro y arrastrar clips
        {"42_recuadro", [](V& v, M& m) { m.aviso.clear(); v.foco = "g1\x1f" "3\x1f" "42\x1f" "7"; v.sel.clear(); v.capa = -1; v.cam = 'A'; }, 900, 420, 0, 500, 190, 0, [&](V& v, M& m) {
             size_t hay = 0;
             for (const auto& c : m.pr.clips) hay += m.pr.Valor(c, "sc") == "42" && m.pr.Valor(c, "sh") == "7";
             conClips = v.sel.size();
             pr.Di(hay > 3 && conClips == hay - 1, "arrastrando desde el fondo hasta la segunda fila se eligen todos menos el primero: " + std::to_string(conClips) + " de " + std::to_string(hay));
         }, true},
        {"recuadro_suelta", [](V&, M&) {}, 500, 190, 0, -1, -1, 0, [&](V& v, M&) { pr.Di(v.sel.size() == conClips, "y al soltar siguen elegidos"); }},
        {"recuadro_negro", [](V&, M&) {}, 570, 133, 0, 700, 217, 0, [&](V& v, M&) { pr.Di(v.sel.size() == 3, "también desde el negro de una fila: " + std::to_string(v.sel.size())); }},
        {"fondo_clic", [](V&, M&) {}, 900, 420, 0, -1, -1, 0, [&](V& v, M&) { pr.Di(v.sel.empty(), "un clic en el fondo no deja ninguno elegido"); }},
        {"recuadro_borde", [](V& v, M&) { v.foco = "g3"; }, 570, 133, 0, 800, 520, 2.5, [&](V& v, M& m) { pr.Di(v.sel.size() == m.pr.clips.size(), "al llegar al borde la lista se mueve sola: " + std::to_string(v.sel.size()) + " de " + std::to_string(m.pr.clips.size())); }, true, [](V& v, M& m) { return v.sel.size() == m.pr.clips.size(); }},
        {"recuadro_fin", [](V&, M&) {}, 800, 520, 0},
        {"clic_deja_uno", [](V&, M&) {}, 385, 217, 0, -1, -1, 0, [&](V& v, M&) { pr.Di(v.sel.size() == 1, "un clic en uno de los elegidos lo deja solo a él"); }},
        {"43_arrastra_a_ref", [&](V& v, M& m) { while (!m.refs.empty()) m.QuitaRef(m.refs[0].id); v.foco = "g1\x1f" "3\x1f" "42\x1f" "7"; v.sel.clear(); v.cam = 'A'; arrastrados.clear(); }, 312, 133, 0, 390, 900, .5, [&](V& v, M& m) { pr.Di(ImGui::GetDragDropPayload() && m.refs.empty() && v.sel.size() == 1, "la miniatura se coge y se arrastra"); arrastrados = v.sel; }, true},
        {"suelta_en_ref", [](V&, M&) {}, 390, 900, 0, -1, -1, 1, [&](V&, M& m) { pr.Di(m.refs.size() == 1 && m.refs[0].play == arrastrados[0], "al soltarlo en Entradas queda de referencia: " + (m.refs.empty() ? std::string("nada") : m.refs[0].play)); }},
        {"cambia_ref", [](V&, M&) {}, 385, 175, 0, 390, 920, 1, [&](V& v, M& m) { pr.Di(m.refs.size() == 1 && v.sel.size() == 1 && m.refs[0].play == v.sel[0] && v.sel != arrastrados, "soltado encima de una referencia, la cambia: " + m.refs[0].play); }},
        {"44_arrastra_a_capa", [](V& v, M&) { v.layout = 3; v.capa = -1; v.cam = 'A'; }, 312, 217, 0, 950, 720, .5, [&](V& v, M&) { arrastrados = v.sel; }, true},
        {"suelta_en_capa", [](V&, M&) {}, 950, 720, 0, -1, -1, 1, [&](V& v, M& m) {
             const auto& l = m.cfg.layouts[3].layers;
             const LayerConfig* k = v.capa >= 0 && v.capa < (int)l.size() ? &l[v.capa] : nullptr;
             pr.Di(k && k->kind == 2 && k->input == NumDe('2') && m.refs.size() == 2 && m.refs[1].play == arrastrados[0], "soltado en un scope, sigue siendo un scope y mide ese clip");
         }},
        {"45_menu_capa", [](V&, M&) {}, 950, 640, 1},
        {"46_menu_entrada", [](V&, M&) {}, 1000, 676, 0},
        {"menu_entrada_b", [](V&, M&) {}, 1200, 698, 0, -1, -1, 0, [&](V& v, M& m) { const auto& k = m.cfg.layouts[3].layers[std::max(0, v.capa)]; pr.Di(k.kind == 2 && k.input == 1, "en el clic derecho, «Entrada» la cambia a la cámara B y sigue siendo un scope"); }},
        {"suelta_en_lista", [](V&, M&) {}, 385, 259, 0, 1180, 542, 1, [&](V& v, M& m) { const auto& k = m.cfg.layouts[3].layers[std::max(0, v.capa)]; pr.Di(v.capa >= 0 && k.kind == 0 && EsRef(IdDe(k.input)) && m.Busca(IdDe(k.input))->play == v.sel[0], "en la lista de capas también: la imagen de la cámara A pasa a enseñar el clip"); }},
        {"arrastra_fin", [](V& v, M& m) { while (!m.refs.empty()) m.QuitaRef(m.refs[0].id); v.sel.clear(); v.capa = -1; v.cam = 'A'; v.foco = "g1\x1f" "3\x1f" "42"; m.cfg.layouts[3] = LayoutsDeFabrica()[3]; }},
        {"18_menu_clip", [](V& v, M&) { v.layout = 0; v.cam = 'A'; v.nodo = -1; }, 640, 200, 1},
        {"19_menu_fuera", [](V&, M&) {}, 1400, 66, 0},
        {"20_ordenar", [](V& v, M&) { v.ordenCol = "clip"; }},
        {"21_columnas", [](V& v, M&) { v.ordenCol.clear(); }, 1490, 62, 0},
        {"22_columnas_fuera", [](V&, M&) {}, 700, 62, 0},
        {"23_desplegable", [](V&, M&) {}, 1700, 205, 0},
        {"24_desplegable_fuera", [](V&, M&) {}, 700, 62, 0},
        {"27_estrecha", [](V& v, M&) { plat::SetWindowSize(1280, 720); v.capa = 0; }},
        {"28_ancha", [](V& v, M&) { plat::SetWindowSize(1920, 1080); v.capa = -1; }},
        {"25_menu_archivo", [](V&, M&) {}, 36, 21, 0},
        {"26_menu_archivo_fuera", [](V&, M&) {}, 700, 62, 0},
        // ---- el trigger y grabar a mano
        {"sin_trigger", [](V&, M&) {}, 1680, 21, 0, -1, -1, 0, [&](V&, M& m) { pr.Di(!m.armado, "sin ninguna entrada SDI no hay botón de trigger"); }},
        {"con_sdi", [](V&, M& m) { SenalSimulada(true); Camara* c = m.AnadeCamara(); m.PonEntrada(*c, "sim:1", true); }, -1, -1, -1, -1, -1, .5},
        // la cámara manda sus datos por la señal
        {"52_senal_datos", [&](V& v, M& m) { SimulaCamara("sim:1", {1, false, "C_0007C003_261224_101112_a1XYZ", 1600}); v.pantalla = V::Datos; v.datosDe = 'C'; conClips = m.pr.clips.size(); }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             const Camara& c = m.Cam('C');
             pr.Di(c.dato.rec == 0 && c.dato.clip == "C_0007C003_261224_101112_a1XYZ" && m.NoCuadra(c) == "EI 1600", "llegan sus datos, y avisa de que el EI no cuadra: " + m.NoCuadra(c));
             pr.Di(m.Registra('C', "Cámara de prueba"), "y se pueden guardar en un archivo");
             m.Cam('C').vivo.cap->Anc()->Marca("REC");
             SimulaCamara("sim:1", {1, true, "C_0007C003_261224_101112_a1XYZ", 1600});
         }},
        {"53_senal_guarda", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             m.ParaRegistro();
             const std::string t = LeeArchivo(m.archivoRegistro);
             const size_t a = t.find("# REC"), b = t.find("H Y 9 52 4D 0000000000000000000002");
             pr.Di(a != std::string::npos && b != std::string::npos && b > a && t.find("V Y 9 44 04 ") != std::string::npos, "el archivo lleva las marcas y lo que ha cambiado, en orden: " + std::to_string(t.size() / 1024) + " kB");
             pr.Di(m.Cam('C').dato.rec == 1 && !m.grabando && m.pr.clips.size() == conClips, "con el trigger desarmado, aunque la cámara grabe no se crea ningún clip");
             v.pantalla = V::Principal;
             SimulaCamara("sim:1", {1, false, "C_0007C003_261224_101112_a1XYZ", 1600});
         }},
        {"54_ficha_senal", [](V& v, M& m) { v.entradaDe = 'C'; }, -1, -1, -1, -1, -1, .5},
        {"54_cierra", [](V&, M&) { Pulsa(ImGuiKey_Escape); }, -1, -1, -1, -1, -1, 0, [&](V& v, M&) { pr.Di(!v.entradaDe, "Esc cierra la ficha"); }},
        {"trigger_arma", [&](V&, M& m) { conClips = m.pr.clips.size(); }, 1680, 21, 0, -1, -1, 0, [&](V&, M& m) {
             pr.Di(m.armado && !m.grabando, "un clic en el trigger lo arma, sin grabar");
             Filas f("sesion");
             m.PonSesion(f);
             m.armado = false;
             m.LeeSesion(LeeFilas(f.Fin()));
             pr.Di(m.armado, "y se recuerda al volver a abrir");
         }},
        {"47_trigger_armado", [](V&, M&) {}, 700, 62},
        {"trigger_rec", [&](V&, M& m) { m.pr.cortoSeg = 0; conClips = m.pr.clips.size(); SimulaCamara("sim:1", {1, true, "C_0007C004_261224_111213_a1XYZ", 1600}); }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(m.Cam('C').rec && !m.cams[0].rec && !m.cams[1].rec, "armado, el REC de una cámara la graba a ella sola");
             SimulaCamara("sim:1", {1, false, "C_0007C005_261224_111213_a1XYZ", 800});
         }},
        {"trigger_para", [](V&, M&) {}, -1, -1, -1, -1, -1, .6, [&](V&, M& m) {
             const Clip& c = m.pr.clips[0];
             pr.Di(!m.grabando && m.pr.clips.size() == conClips + 1 && c.id == "C_0007C004_261224_111213_a1XYZ", "al parar la cámara, para, y el clip se llama como en la cámara: " + c.id);
             pr.Di(c.D("ei") == "1600" && c.D("lens") == "Signature Prime 32" && c.D("lutcam") == "Default.ALF4" && c.D("obt") == "172,8°", "con sus metadatos: EI " + c.D("ei") + ", " + c.D("lens") + ", " + c.D("lutcam"));
             RecSimulado("sim:1", recIni, recFin, recTc);
             SimulaCamara("sim:1", {2, true, "C003_C012_1224AZ", 800});
         }},
        {"trigger_red", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(m.Cam('C').rec, "también con el REC de una RED");
             acaba(m);
             const Clip* cp = m.pr.Busca("C_0007C004_261224_111213_a1XYZ");
             if (!cp) { pr.Di(false, "no está el clip"); m.Graba(false, 'C'); return; }
             const Clip& c = *cp;
             std::string e;
             auto d = c.sinVideo ? nullptr : OpenMediaFile(c.archivo, e);
             DecodedFrame q;
             if (d && d->Next(q)) {
                 int van = 1, saltos = 0, pri = NumeroDeCuadro(q.data.data()), ult = pri;
                 while (d->Next(q)) { const int k = NumeroDeCuadro(q.data.data()); saltos += k != (ult + 1) % 100; ult = k; ++van; }
                 pr.Di(c.propio && pri == (int)(recIni % 100) && ult == (int)((recFin - 1) % 100) && van == (int)(recFin - recIni) && !saltos, "la imagen se graba entera, del primer cuadro en REC al último: " + std::to_string(van) + " cuadros, del " + std::to_string(pri) + " al " + std::to_string(ult) + " (la cámara, " + std::to_string(recFin - recIni) + ", del " + std::to_string(recIni % 100) + ")");
                 pr.Di(c.D("tc") == recTc && std::fabs(c.Dur() - van / 25.0) < 1e-6 && c.archivo.find("/Clips/Día ") != std::string::npos && c.archivo.find("/C_0007C004_261224_111213_a1XYZ.mov") != std::string::npos, "con el timecode y el nombre de la cámara: " + c.D("tc") + ", " + c.archivo);
             } else pr.Di(false, "no se ha grabado la imagen: " + (c.sinVideo ? m.error : e));
             m.Graba(false, 'C');
         }},
        {"trigger_mano", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             pr.Di(!m.grabando && m.pr.clips[0].id == "C003_C012_1224AZ", "si se para a mano, no vuelve a arrancar hasta el siguiente REC: " + m.pr.clips[0].id);
             SimulaCamara("sim:1", {});
             acaba(m);
             m.Reproduce("C_0007C004_261224_111213_a1XYZ");
         }},
        {"sdi_playback", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             const Camara& c = m.Cam('C');
             int w = 0, h = 0;
             pr.Di(m.EnPlayback() && c.clip.cap && c.clip.cap->GetStatus().signal && m.TamanoEntrada(c.N(), w, h) && w == 1920, "el clip grabado de la tarjeta se reproduce");
             m.VuelveADirecto();
             m.pr.alParar = 1;
             m.Graba(true, 'C');
         }},
        {"sdi_alparar_graba", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) { m.Graba(false, 'C'); }},
        {"sdi_alparar", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             acaba(m);
             if (m.error.find("le faltan") != std::string::npos) m.error.clear();  // en un ordenador lento, sin tarjeta gráfica, puede no dar abasto
             pr.Di(m.Cam('C').play == m.pr.clips[0].id && !m.pr.clips[0].sinVideo && m.error.empty(), "«Pasar a playback» también con una toma SDI" + (m.error.empty() ? std::string() : ": " + m.error));
             m.VuelveADirecto();
             m.pr.alParar = 0;
             m.Elimina({m.pr.clips[0].id}, false);
             m.Elimina({m.pr.clips[0].id, m.pr.clips[1].id}, false);
             conClips = m.pr.clips.size();
         }},
        {"trigger_bloqueado", [&](V&, M&) {
             auto rec = [](bool si, int n, int ms) { SimulaCamara("sim:1", {1, si, "C_0007C00" + std::to_string(n) + "_261224_111213_a1XYZ", 800}); std::this_thread::sleep_for(std::chrono::milliseconds(ms)); };
             rec(false, 6, 400); rec(true, 6, 1200); rec(false, 7, 400); rec(true, 7, 1200); rec(false, 8, 400);  // con la interfaz parada, como con un buscador de archivos abierto
         }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             acaba(m);
             const Clip *a = m.pr.Busca("C_0007C006_261224_111213_a1XYZ"), *b = m.pr.Busca("C_0007C007_261224_111213_a1XYZ");
             pr.Di(m.pr.clips.size() == conClips + 2 && a && b && !a->sinVideo && !b->sinVideo && std::fabs(a->Dur() - 1.2) < .2 && std::fabs(b->Dur() - 1.2) < .2, "con la interfaz parada, el trigger graba igual: " + std::to_string(m.pr.clips.size() - conClips) + " clips" + (a && b ? ", de " + N(a->Dur()) + " y " + N(b->Dur()) + " s" : ""));
             SimulaCamara("sim:1", {});
             while (m.pr.clips.size() > conClips) m.Elimina({m.pr.clips[0].id}, false);
         }},
        {"trigger_desarma", [](V&, M&) {}, 1680, 21, 0, -1, -1, 0, [&](V&, M& m) { pr.Di(!m.armado && !m.grabando && m.pr.clips.size() == conClips, "otro clic lo desarma, y no se ha creado ningún clip"); m.QuitaCamara('C'); }},
        // ---- apagar un nodo, con su punto y con la tecla
        {"nodo_apaga", [&](V& v, M& m) { v.cam = 'A'; v.nodo = -1; lookA = m.cams[0].look; Look l = m.pr.looks[0]; l.nodos[1].g.exp = 1; m.cams[0].look = l; }, 1566, 335, 0, -1, -1, 0, [&](V& v, M& m) {
             pr.Di(m.cams[0].look.nodos[1].apagado && PasosDe(m.cams[0].look, "s1", 0, [](const std::string&) { return -1; }).size() == 2, "el punto apaga el nodo, y la imagen sale sin él");
             v.nodo = AnadeNodo(m.cams[0].look, Nodo::Curvas);
             m.cams[0].look.nodos[v.nodo].c["m"] = {0, 0, .3, .2, .7, .85, 1, 1};
         }},
        {"88_nodo_apagado", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             v.Haz("nodo");
             pr.Di(m.cams[0].look.nodos[v.nodo].apagado, "y la acción «nodo» apaga el elegido");
             v.Haz("nodo");
             pr.Di(!m.cams[0].look.nodos[v.nodo].apagado, "y lo vuelve a encender");
             m.cams[0].look = lookA; v.nodo = -1;
         }},
        {"93_ajuste_soltar", [](V& v, M&) { v.pantalla = V::Ajustes; v.ajuste = "general"; }, -1, -1, -1, -1, -1, .3, [](V& v, M&) { v.pantalla = V::Principal; }},
        // ---- copiar un nodo y pegarlo en varios clips
        {"nodo_copia", [&](V& v, M& m) {
             lookA = m.cams[0].look;
             Look l = m.pr.looks[0];
             v.nodo = AnadeNodo(l, Nodo::Cdl);
             l.nodos[v.nodo].g.temp = .4;
             m.cams[0].look = m.cams[0].enviado = l;
             v.Haz("nodo_copia");
             v.sel = {"A012C004", "B008C005", "A012C006"};
             looksA.clear();
             for (const auto& x : v.sel) looksA.push_back(m.LookDeClip(x));
             pr.Di(m.nodoCopiado.hay && IgualLook(m.cams[0].look, m.cams[0].enviado), "copiar un nodo no cuenta como un cambio");
             v.nodo = 1;
         }, 1700, 365, 1, -1, -1, .3, [&](V& v, M&) { pr.Di(v.nodo == 2, "el clic derecho en un nodo lo elige y abre su menú"); }},
        {"91_nodo_menu_clips", [](V& v, M&) { v.AbreMenu("clip", "A012C004"); }, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             v.Haz("nodo_pega");
             int bien = 0;
             for (size_t i = 0; i < v.sel.size(); ++i) { const Look l = m.LookDeClip(v.sel[i]); const int k = NodoCopia(l, m.nodoCopiado.n.copia); bien += k >= 0 && l.nodos[k].g.temp == .4 && l.nodos.size() == looksA[i].nodos.size() + 1; }
             pr.Di(bien == 3 && m.aviso.find("en 3 clips") != std::string::npos, "se pega en los clips elegidos: " + m.aviso);
             m.cams[0].look.nodos[v.nodo].g.temp = .2;
             v.Haz("nodo_copia");
             const std::string ya = m.PegaNodoEn(v.sel, Motor::Pega), otra = m.PegaNodoEn(v.sel, Motor::Cambia);
             pr.Di(ya.find("3 ya lo tenían") != std::string::npos && otra.find("en 3 clips") != std::string::npos && m.LookDeClip("A012C006").nodos[NodoCopia(m.LookDeClip("A012C006"), m.nodoCopiado.n.copia)].g.temp == .2, "si se retoca y se vuelve a copiar, se cambia en los que lo tienen: " + otra);
         }},
        {"92_nodo_menu_cambia", [&](V& v, M& m) { m.cams[0].look.nodos[v.nodo].g.temp = .3; v.Haz("nodo_copia"); v.AbreMenu("clip", "A012C004"); }, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             const std::string q = m.PegaNodoEn(v.sel, Motor::Quita);
             bool igual = true;
             for (size_t i = 0; i < v.sel.size(); ++i) { igual = igual && IgualLook(m.LookDeClip(v.sel[i]), looksA[i]); if (Clip* k = m.pr.Busca(v.sel[i])) { k->look = looksA[i]; k->modificado = false; } }
             pr.Di(igual, "y se quita de todos sin tocar lo demás: " + q);
             Pulsa(ImGuiKey_Escape);
             m.nodoCopiado = NodoCopiado();
             m.cams[0].look = m.cams[0].enviado = lookA; v.nodo = -1; v.sel.clear(); m.aviso.clear();
         }},
        // ---- el router de vídeo
        {"router", [&](V& v, M& m) {
             rou = std::make_unique<RouterSimulado>(false);
             m.router.marca = "vh";
             m.router.ip = "127.0.0.1:" + std::to_string(rou->Puerto());
             v.cam = 'A';
             m.cams[0].privado = false;
             m.cams[0].cruce.monitor = 0; m.cams[0].cruce.caja = 0; m.cams[0].cruce.tarjeta = 2;
             m.cams[1].cruce.monitor = 0; m.cams[1].cruce.caja = 1; m.cams[1].cruce.tarjeta = 2;
             rou->Pon(0, 6);
         }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(m.rou.dentro && m.rou.modelo == "Smart Videohub 8x8" && m.rou.entradas.size() == 8 && m.rou.salidas[1] == "Monitor DOP" && m.rou.ruta[0] == 6, "un Videohub dice qué recibe cada destino");
             pr.Di(rou->ordenes == 0, "y al conectar no se mueve nada");
             v.Haz("privado");
         }, false, [](V&, M& m) { return m.rou.dentro; }},
        {"router_privado", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(rou->Vale(0) == 2 && rou->Vale(1) == 1 && m.rou.ruta[0] == 2, "en privado, el monitor del DIT pasa a la tarjeta y el del DOP se queda como estaba");
             v.Haz("privado");
         }, false, [&](V&, M& m) { return m.rou.dentro && m.rou.ruta[0] == 2; }},
        {"router_directo", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             pr.Di(rou->Vale(0) == 0, "al salir, vuelve a la LUT box");
             m.Reproduce("A012C007");
         }, false, [&](V&, M& m) { return m.rou.dentro && m.rou.ruta[0] == 0; }},
        {"router_playback", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(rou->Vale(0) == 2, "y en playback, a la tarjeta");
             m.VuelveADirecto();
             v.cam = 'B';
         }, false, [&](V&, M& m) { return m.rou.dentro && m.rou.ruta[0] == 2; }},
        {"router_camara_b", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(rou->Vale(0) == 1, "si comparten monitor, sigue a la cámara elegida");
             m.router.fuera = {0};
             m.router.comb = {{"Todo a grafismo", {-1, 6, 6, 6, -1, -1, -1, 6}}};
             v.Haz("ruta:Todo a grafismo");
             v.pantalla = V::Router;
         }, false, [&](V&, M& m) { return m.rou.dentro && m.rou.ruta[0] == 1; }},
        {"89_router", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(rou->Vale(0) == 1 && rou->Vale(1) == 6 && rou->Vale(3) == 6 && rou->Vale(7) == 7 && !m.EsComb(m.router.comb[0]), "una combinación mueve lo suyo, y no toca un destino bloqueado");
             m.router.comb[0].ruta[7] = -1;
             pr.Di(m.EsComb(m.router.comb[0]), "y se ve cuál está puesta");
             const std::string t = m.TextoMontaje();
             pr.Di(t.find("router\tvh\t127.0.0.1") != std::string::npos && t.find("comb\tTodo a grafismo\t-1\t6\t6\t6") != std::string::npos && t.find("cruce\tA\t0\t0\t2") != std::string::npos && t.find("rfuera\t0") != std::string::npos, "y todo se guarda");
             rou->Pon(2, 5);
             rou = std::make_unique<RouterSimulado>(true);
             m.router.marca = "kumo";
             m.router.ip = "127.0.0.1:" + std::to_string(rou->Puerto());
             v.pantalla = V::Principal;
         }, false, [&](V&, M& m) { return m.rou.dentro && m.rou.ruta[3] == 6; }},
        {"router_kumo", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.5, [&](V& v, M& m) {
             pr.Di(m.rou.dentro && m.rou.modelo == "KUMO" && m.rou.salidas.size() == 8 && m.rou.salidas[1] == "Monitor DOP" && m.rou.entradas[6] == "Grafismo", "también un Kumo: " + (m.rou.dentro ? m.rou.modelo : m.rou.nota));
             v.Haz("ruta:Todo a grafismo");
             rou->Pon(4, 3);
         }, false, [](V&, M& m) { return m.rou.dentro && m.rou.modelo == "KUMO"; }},
        {"router_fin", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(rou->Vale(1) == 6 && rou->Vale(2) == 6 && m.rou.ruta[4] == 3, "con sus cruces, y se entera de lo que se toca en él");
             m.router = ConfigRouter();
             for (auto& c : m.cams) c.cruce = Camara::Cruce();
             v.cam = 'A';
         }, false, [&](V&, M& m) { return m.rou.dentro && m.rou.ruta[4] == 3 && m.rou.ruta[3] == 6; }},
        {"router_suelta", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V&, M& m) { pr.Di(!m.rou.dentro, "al quitarlo se suelta"); rou.reset(); }},
        // ---- una VENICE: solo deja entrar a uno, así que se suelta al pasar a otro programa
        {"venice", [&](V& v, M& m) {
             web = std::make_unique<CamaraWeb>(CamaraRed::Venice);
             Camara& c = m.cams[0];
             venA = {c.modelo, c.curva, c.ei};
             c.modelo = "VENICE 2"; c.curva = "S-Log3 · S-Gamut3.Cine";
             c.ap = {{"cam", "127.0.0.1:" + std::to_string(web->Puerto()), "admin", "la que sea"}};
             m.frente = 1; m.armado = false; v.cam = 'A';
         }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             Camara& c = m.cams[0];
             pr.Di(c.er.dentro && c.dato.brand == "SONY" && c.dato.rec == 0 && c.dato.d["ei"] == "800" && c.dato.d["obt"] == "180°" && c.dato.clip == "A004C012_261225_R1AB", "una VENICE contesta por red: " + (c.er.dentro ? "EI " + c.dato.d["ei"] + ", " + c.dato.clip : c.er.nota));
             c.mandos = true;
             m.PonMando(c, EstadoRed::Ei, 1600); m.PonMando(c, EstadoRed::Nd, .6);
         }, false, [](V&, M& m) { return m.cams[0].er.dentro; }},
        {"venice_fuera", [&](V&, M&) {}, -1, -1, -1, -1, -1, .6, [&](V&, M& m) {
             pr.Di(web->Vale("Camera.Gain.ExposureIndex.Value") == 1600 && web->Vale("Camera.NDFilter.Value") == 4, "con sus mandos");
             m.frente = 0;
         }, false, [&](V&, M&) { return web->Vale("Camera.NDFilter.Value") == 4; }},
        {"venice_suelta", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.6, [&](V&, M& m) {
             pr.Di(!web->dentro && !m.cams[0].red && !m.cams[0].er.dentro, "al pasar a otro programa se suelta: " + m.cams[0].er.nota);
             m.armado = true;
         }, false, [&](V&, M&) { return !web->dentro; }},
        {"venice_trigger", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(web->dentro && m.cams[0].er.dentro, "con el trigger armado y sin otro REC, sigue conectada aunque se use otro programa");
             m.armado = false; m.frente = 1;
             m.cams[0].ap[0].suelta = true;
             v.entradaDe = 'A';
         }, false, [&](V&, M& m) { return m.cams[0].er.dentro; }},
        {"90_venice_soltada", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             pr.Di(!web->dentro && m.cams[0].er.nota == "Soltada para otro programa" && m.TextoMontaje().find("\tLegal\t1") != std::string::npos, "«Soltar» la deja libre, y se recuerda");
             m.cams[0].ap[0].suelta = false;
             v.entradaDe = 0;
         }, false, [&](V&, M&) { return !web->dentro; }},
        {"venice_vuelve", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V&, M& m) {
             Camara& c = m.cams[0];
             pr.Di(web->dentro && c.er.dentro, "«Conectar» vuelve a entrar");
             c.ap.clear();
             c.modelo = venA[0]; c.curva = venA[1]; c.ei = venA[2];
             m.frente = -1;
             Camara x;
             x.curva = "S-Log3 · S-Gamut3.Cine";
             auto fc = [&](const char* mo) { x.modelo = mo; const InputConfig in = x.Entrada(); return std::string(FcCameras(in.curve)[in.camera].name); };
             pr.Di(fc("FX3") == "Sony FX3" && fc("VENICE") == "Sony VENICE / VENICE 2 6K" && fc("VENICE 2") == "Sony VENICE 2 8K" && fc("BURANO") == "Sony BURANO", "el False Color sabe qué cámara es cada modelo");
         }, false, [](V&, M& m) { return m.cams[0].er.dentro; }},
        {"venice_fin", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V&, M&) { web.reset(); }},
        // ---- FX3, FX6 y BURANO: primero, aceptar las condiciones de Sony
        {"94_sony_condiciones", [&](V& v, M& m) {
             sony = std::make_unique<SonySimulada>(false);
             Camara& c = m.cams[0];
             venA = {c.modelo, c.curva, c.ei};
             c.modelo = "FX6"; c.curva = "S-Log3 · S-Gamut3.Cine";
             c.ap = {{"cam", "127.0.0.1:" + std::to_string(sony->Puerto())}};
             m.frente = 1; m.armado = false; v.cam = 'A'; v.entradaDe = 'A';
         }, -1, -1, -1, -1, -1, 2.5, [&](V&, M& m) {
             pr.Di(!sony->dentro && !m.cams[0].red && m.cams[0].er.nota == "Falta aceptar las condiciones de Sony" && m.TextoMontaje().find("\nsony\t") == std::string::npos, "sin aceptar las condiciones de Sony no se conecta");
         }},
        {"sony_cancela", [](V&, M&) {}, 1043, 606, 0, -1, -1, 2, [&](V& v, M& m) {
             pr.Di(m.sonyAceptado.empty() && !m.cams[0].red && v.entradaDe == 'A' && !v.verSony, "«Cancelar» las deja sin aceptar");
         }},
        {"sony_otra_vez", [](V&, M&) {}, 1181, 674, 0, -1, -1, .4, [&](V& v, M&) { pr.Di(v.verSony, "y con «Condiciones» se vuelven a ver"); }},
        {"sony_acepta", [](V&, M&) {}, 1147, 606, 0, -1, -1, 1, [&](V& v, M& m) {
             const Camara& c = m.cams[0];
             pr.Di(c.er.dentro && c.er.modelo == "ILME-FX6V" && c.dato.rec == 0 && c.dato.clip == "A004C012" && c.dato.d.at("ei") == "800" && c.dato.d.at("obt") == "180°" && c.dato.d.at("nd") == "Clear", "al aceptarlas, una FX6 contesta por red: " + (c.er.dentro ? "EI " + c.dato.d.at("ei") + ", " + c.dato.clip : c.er.nota));
             pr.Di(m.TextoMontaje().find("\nsony\t1\t" + m.sonyAceptado) != std::string::npos && m.sonyAceptado.size() == 10, "queda guardado cuándo: " + m.sonyAceptado);
             m.cams[0].mandos = true;
             for (const auto& x : std::vector<std::pair<EstadoRed::Que, double>>{{EstadoRed::Ei, 1600}, {EstadoRed::Nd, 1.2}, {EstadoRed::Obt, 90}, {EstadoRed::Fps, 50}, {EstadoRed::Wb, 4300}, {EstadoRed::Tinte, -7}}) m.PonMando(m.cams[0], x.first, x.second);
             sony->Rec(true);
         }, false, [](V&, M& m) { return m.cams[0].er.dentro; }},
        {"95_sony_dentro", [](V&, M&) {}, -1, -1, -1, -1, -1, .8, [&](V& v, M& m) {
             pr.Di(sony->Vale(0xD21E) == 1600 && sony->Vale(0xD018) == 2 && sony->Vale(0xD14F) == 120 && sony->Vale(0xD00E) == 90000 && sony->Vale(0xD051) == 2 && sony->Vale(0xD052) == 50 && sony->Vale(0xD20F) == 4300 && sony->Vale(0xD00D) == -7, "con sus mandos");
             pr.Di(m.cams[0].dato.rec == 1 && m.cams[0].recDe == Camara::Red_, "y dice cuándo graba");
             v.entradaDe = 0;
             m.frente = 0;
             sony->Rec(false);
         }, false, [&](V&, M& m) { return sony->Vale(0xD00D) == -7 && m.cams[0].dato.rec == 1; }},
        {"sony_fuera", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.7, [&](V&, M& m) {
             pr.Di(!sony->dentro && !m.cams[0].red, "al pasar a otro programa se suelta, y queda libre para él");
             sony = std::make_unique<SonySimulada>(true);
             sony->pregunta = true;
             m.cams[0].modelo = "FX3";
             m.cams[0].ap = {{"cam", "127.0.0.1:" + std::to_string(sony->Puerto())}};
             m.frente = 1;
         }, false, [&](V&, M&) { return !sony->dentro; }},
        {"sony_empareja", [](V&, M&) {}, -1, -1, -1, -1, -1, 5, [&](V&, M& m) {
             pr.Di(m.cams[0].er.nota.find("acepta «Project X»") != std::string::npos, "sin contraseña, pide que se acepte en la cámara: " + m.cams[0].er.nota);
             sony->pregunta = false;
         }, false, [](V&, M& m) { return m.cams[0].er.nota.find("acepta") != std::string::npos; }},
        {"sony_fx3", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             const Camara& c = m.cams[0];
             pr.Di(c.er.dentro && c.er.modelo == "ILME-FX3" && c.dato.d.at("ei") == "800" && !c.er.m[EstadoRed::Nd].hay && !c.er.m[EstadoRed::Fps].escribe && c.er.m[EstadoRed::Tinte].max == 9, "y una FX3, que no lleva filtros ND: " + (c.er.dentro ? c.er.modelo : c.er.nota));
             m.cams[0].ap.clear();
         }, false, [](V&, M& m) { return m.cams[0].er.dentro; }},
        {"sony_ssh", [&](V&, M& m) {
             sony.reset();
             if (puertoSsh.empty()) return;
             sony = std::make_unique<SonySimulada>(false, 15740);  // el puerto de verdad: es al que pide pasar
             m.cams[0].modelo = "BURANO";
             m.cams[0].ap = {{"cam", "127.0.0.1:" + puertoSsh, "dit", "clave"}};
         }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             if (puertoSsh.empty()) return;
             Camara& c = m.cams[0];
             pr.Di(c.er.dentro && c.dato.rec == 0 && c.ap[0].huella.size() == 43 && m.TextoMontaje().find(c.ap[0].huella) != std::string::npos, "con usuario y contraseña entra por SSH, y recuerda qué cámara es: " + (c.er.dentro ? c.ap[0].huella : c.er.nota));
             sony->Rec(true);
         }, false, [&](V&, M& m) { return puertoSsh.empty() || m.cams[0].er.dentro; }},
        {"sony_ssh_2", [](V&, M&) {}, -1, -1, -1, -1, -1, .8, [&](V&, M& m) {
             if (puertoSsh.empty()) return;
             pr.Di(m.cams[0].dato.rec == 1, "y también dice cuándo graba");
             m.cams[0].ap[0].clave = "otra";
             m.cams[0].redDe.clear();
         }},
        {"sony_ssh_3", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             if (puertoSsh.empty()) return;
             pr.Di(m.cams[0].er.nota == "el usuario o la contraseña no valen", "con otra contraseña no entra, y lo dice: " + m.cams[0].er.nota);
             m.cams[0].ap[0].clave = "clave";
             m.cams[0].ap[0].huella = "no es la misma";
             m.cams[0].redDe.clear();
         }, false, [&](V&, M& m) { return puertoSsh.empty() || m.cams[0].er.nota.find("no valen") != std::string::npos; }},
        {"sony_ssh_4", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             if (!puertoSsh.empty()) pr.Di(m.cams[0].er.nota.find("ya no es la misma cámara") == 0, "y si no es la misma cámara, no le da la contraseña: " + m.cams[0].er.nota);
             m.cams[0].ap.clear();
         }, false, [&](V&, M& m) { return puertoSsh.empty() || m.cams[0].er.nota.find("ya no es") == 0; }},
        {"fx9", [&](V&, M& m) {
             sony.reset();
             web = std::make_unique<CamaraWeb>(CamaraRed::Venice);
             m.cams[0].modelo = "FX9";
             m.cams[0].ap = {{"cam", "127.0.0.1:" + std::to_string(web->Puerto()), "admin", "la que sea"}};
             m.sonyAceptado.clear();
         }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             const Camara& c = m.cams[0];
             pr.Di(c.er.dentro && c.er.modelo == "FX9" && c.dato.d.at("ei") == "800" && !c.er.m[EstadoRed::Ei].escribe, "una FX9 entra como la VENICE, sin esas condiciones, y sus mandos solo se ven");
             m.cams[0].ap.clear();
             m.cams[0].modelo = venA[0]; m.cams[0].curva = venA[1]; m.cams[0].ei = venA[2];
             m.frente = -1;
         }, false, [](V&, M& m) { return m.cams[0].er.dentro; }},
        {"96_sony_ajustes", [&](V& v, M&) { v.pantalla = V::Ajustes; v.ajuste = "general"; }, -1, -1, -1, -1, -1, .3, [&](V& v, M&) { v.pantalla = V::Principal; web.reset(); }},
        // ---- la cámara por red y el REC leído en la imagen, con una tarjeta que no lo deja leer
        {"camara_por_red", [&](V& v, M& m) {
             SimulaCamara("sim:1", {});
             Camara* c = m.AnadeCamara();
             m.PonEntrada(*c, "sim:1", true);
             web = std::make_unique<CamaraWeb>(CamaraRed::Arri);
             c->ap.push_back({"co", "172.16.10.4"});
             c->ap.push_back({"cam", "127.0.0.1:" + std::to_string(web->Puerto())});
             v.cam = 'C'; v.nodo = -1; m.armado = false;
             conClips = m.pr.clips.size();
             const std::string t = m.TextoMontaje();
             pr.Di(t.find("aparato\tC\tco\t172.16.10.4") != std::string::npos && t.find("aparato\tC\tcam\t127.0.0.1") != std::string::npos, "los aparatos de cada cámara se guardan");
         }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             const Camara& c = m.Cam('C');
             pr.Di(c.er.dentro && c.dato.rec == 0 && c.recDe == Camara::Red_ && c.dato.brand == "ARRI", "la cámara contesta por red: " + (c.er.dentro ? "en espera" : c.er.nota));
             pr.Di(c.dato.d.count("ei") && c.dato.d.at("ei") == "800" && c.dato.d.at("obt") == "172.8°" && c.dato.d.at("nd") == "Clear" && c.dato.clip == "A004C012_261225_R1AB", "con sus datos");
             m.PonMando(m.Cam('C'), EstadoRed::Ei, 1600);
         }, false, [](V&, M& m) { return m.Cam('C').er.dentro; }},
        {"camara_suelta", [&](V&, M& m) { pr.Di(web->Vale("ExposureIndex") == 7, "sin activar los mandos no se toca nada"); m.frente = 0; }, -1, -1, -1, -1, -1, 2, [&](V&, M& m) {
             pr.Di(!m.Cam('C').er.dentro && !m.Cam('C').red && m.Cam('C').er.nota == "Soltada mientras usas otro programa", "al pasar a otro programa se sueltan todas, también una ARRI");
             m.sueltaCamaras = false;
             const std::string t = m.TextoMontaje();
             pr.Di(t.find("camaras_red\t0") != std::string::npos, "se puede cambiar en Ajustes › General, y se guarda");
         }},
        {"camara_no_suelta", [](V&, M&) {}, -1, -1, -1, -1, -1, 2, [&](V&, M& m) {
             pr.Di(m.Cam('C').er.dentro, "y entonces sigue conectada aunque se use otro programa");
             m.sueltaCamaras = true;
             m.frente = -1;
             m.Cam('C').ap[1].suelta = true;
         }, false, [](V&, M& m) { return m.Cam('C').er.dentro; }},
        {"camara_suelta_mano", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             pr.Di(!m.Cam('C').red && m.Cam('C').er.nota == "Soltada para otro programa" && m.Cam('C').dato.rec < 0, "también se puede soltar a mano");
             m.Cam('C').ap[1].suelta = false;
         }},
        {"80_camara_aparatos", [&](V& v, M&) { v.entradaDe = 'C'; }, -1, -1, -1, -1, -1, .6, {}, false, [](V&, M& m) { return m.Cam('C').er.dentro; }},
        {"81_camara_mandos", [&](V& v, M& m) {
             v.entradaDe = 0;
             Camara& c = m.Cam('C');
             c.mandos = true;
             m.PonMando(c, EstadoRed::Ei, 1280); m.PonMando(c, EstadoRed::Nd, 1.2); m.PonMando(c, EstadoRed::Obt, 90); m.PonMando(c, EstadoRed::Wb, 4300); m.PonMando(c, EstadoRed::Tinte, -3);
         }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             const Camara& c = m.Cam('C');
             pr.Di(web->Vale("ExposureIndex") == 9 && web->Vale("NDFilterPosition") == 2 && web->Vale("ShutterNominal") == 90 && web->Vale("WBCurrentKelvin") == 4300 && web->Vale("WBCurrentColorComp") == -3, "los mandos cambian la cámara");
             pr.Di(c.er.m[EstadoRed::Ei].v == 1280 && c.ei == "1280" && std::fabs(c.er.m[EstadoRed::Nd].v - 1.2) < .01, "y el EI se pone también en la entrada");
             m.pr.cortoSeg = 0; m.armado = true;
             tWeb = Reloj();
             web->Rec(true);
         }, false, [&](V&, M&) { return web->Vale("WBCurrentColorComp") == -3; }},
        {"82_camara_red_rec", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.5, [&](V&, M& m) {
             const Camara& c = m.Cam('C');
             pr.Di(c.rec && c.porRed && !m.cams[0].rec && !c.er.m[EstadoRed::Obt].escribe && c.er.m[EstadoRed::Ei].escribe, "su REC por red la graba a ella sola, y mientras no deja tocar obturador ni FPS");
             duraWeb = Reloj() - tWeb;
             web->Rec(false);
             web->Clip("A004C013_261225_R1AB");
         }, false, [](V&, M& m) { return m.Cam('C').rec; }},
        {"camara_red_para", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             acaba(m);
             const Clip& c = m.pr.clips[0];
             pr.Di(m.pr.clips.size() == conClips + 1 && c.id == "A004C012_261225_R1AB" && c.D("ei") == "1280" && c.D("nd") == "1.2", "al parar queda el clip con el nombre y los datos de la cámara: " + c.id + ", EI " + c.D("ei"));
             pr.Di(!c.sinVideo && c.Dur() > duraWeb && c.Dur() < Reloj() - tWeb + 2, "y no se pierde el principio: la cámara ha grabado " + N(duraWeb) + " s, y el clip dura " + N(c.Dur()));
             m.Cam('C').modelo = "V-RAPTOR"; m.Cam('C').curva = "Log3G10 · RWG";
             web.reset();
             web = std::make_unique<CamaraWeb>(CamaraRed::Red);
             m.Cam('C').ap[1].ip = "127.0.0.1:" + std::to_string(web->Puerto());
         }, false, [](V&, M& m) { return !m.grabando; }},
        {"83_camara_red_raptor", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.5, [&](V&, M& m) {
             Camara& c = m.Cam('C');
             pr.Di(c.er.dentro && c.dato.brand == "RED" && c.dato.rec == 0 && c.er.modelo == "V-RAPTOR", "también una RED: " + (c.er.dentro ? c.er.modelo : c.er.nota));
             c.mandos = true;
             m.PonMando(c, EstadoRed::Ei, 1600); m.PonMando(c, EstadoRed::Fps, 50);
             web->Rec(true);
         }, false, [](V&, M& m) { return m.Cam('C').er.dentro && m.Cam('C').dato.brand == "RED"; }},
        {"camara_red_corta", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(web->Vale("ISO") == 1600 && web->Vale("SENSOR_FRAME_RATE") == 50000 && m.Cam('C').rec, "con sus mandos y su REC");
             web.reset();
         }, false, [](V&, M& m) { return m.Cam('C').rec; }},
        {"84_camara_red_perdida", [](V&, M&) {}, -1, -1, -1, -1, -1, 11, [&](V&, M& m) {
             pr.Di(m.Cam('C').rec && !m.Cam('C').er.dentro && m.error.find("por red") != std::string::npos, "si se pierde la red a mitad de la toma, no se corta y se avisa");
             m.error.clear();
             m.Graba(false, 'C');
             acaba(m);
             Camara& c = m.Cam('C');
             c.ap.clear();
             c.modelo = "ALEXA 35"; c.curva = "LogC4 · AWG4";
             while (m.pr.clips.size() > conClips) m.Elimina({m.pr.clips[0].id}, false);
             m.cajas.clear(); m.ojos.clear();
             m.PonLee(c, true);
             c.leeM = {"ei", "nd", "wb"};
             m.armado = true;  // la primera toma, cuando aún no sabe cómo se ve grabando
             SimulaCamara("sim:1", {0, false, "A_0012C006", 800, true});
         }, false, [](V&, M& m) { return !m.error.empty(); }},
        {"85_lee_imagen", [](V& v, M&) { v.entradaDe = 'C'; }, -1, -1, -1, -1, -1, .6, [&](V&, M& m) {
             Camara& c = m.Cam('C');
             const Caja* q = m.CajaDe(c, "rec");
             pr.Di(!c.red && c.dato.rec == 0 && c.recDe == Camara::Imagen_, "sin red, el REC se lee en la imagen: en espera" + (m.ErrorLector().empty() ? "" : ". " + m.ErrorLector()));
             pr.Di(q && q->x > .4f && q->x < .6f && q->y < .08f && !q->mano, "el recuadro del REC lo encuentra solo" + (q ? ": " + N(q->x) + ", " + N(q->y) : std::string()));
             bool suyo = false;
             const std::string n = m.Proximo(c, &suyo);
             pr.Di(c.dato.clip == "A_0012C006" && suyo && n == "A_0012C007", "y el clipname. En espera enseña el último, así que el próximo es " + n);
             pr.Di(c.dato.d["ei"] == "800" && c.dato.d["nd"] == "0,6" && c.dato.d["wb"] == "5600 K", "con la metadata que se le ha pedido: EI " + c.dato.d["ei"] + ", ND " + c.dato.d["nd"] + ", " + c.dato.d["wb"]);
             pr.Di(!c.ojo.espera.empty() && c.ojo.graba.empty(), "y ha aprendido cómo se ve en espera");
             SimulaCamara("sim:1", {0, true, "A_0012C007", 1600, true});
         }, false, [](V&, M& m) { Camara& c = m.Cam('C'); return c.dato.rec == 0 && !c.dato.clip.empty() && c.dato.d.count("ei") && c.dato.d.count("nd") && c.dato.d.count("wb") && !c.ojo.espera.empty(); }, 60},
        {"86_lee_graba", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             Camara& c = m.Cam('C');
             pr.Di(c.dato.rec == 1 && c.dato.clip == "A_0012C007" && c.dato.d["ei"] == "1600" && c.rec, "al grabar cambia todo, también en la primera toma: " + c.dato.clip + ", EI " + c.dato.d["ei"]);
             pr.Di(c.graba->OjoDice() == 1, "ya sabe comparar cada cuadro: las dos muestras se diferencian en " + N(Distancia(c.ojo.espera, c.ojo.graba)));
             Camara otra, distinta;
             otra.lee = true;
             distinta.modelo = "V-RAPTOR";
             m.TraeOjo(otra);
             m.TraeOjo(distinta);
             pr.Di(otra.ojo.graba == c.ojo.graba && m.CajaDe(otra, "clip") && distinta.ojo.graba.empty() && !m.CajaDe(distinta, "clip"), "lo aprendido vale para las demás cámaras de ese modelo, y no para las otras");
             const std::string t = m.TextoMontaje();
             pr.Di(t.find("ojode\tALEXA 35\t1\t") != std::string::npos && t.find("caja\tALEXA 35\tclip\t") != std::string::npos && t.find("lee\tC\t1\tei\tnd\twb") != std::string::npos, "y se guarda");
             m.armado = false;
             m.Graba(false, 'C');
             acaba(m);
             pr.Di(m.pr.clips[0].Nombre() == "A_0012C007", "y ese es el nombre del clip: " + m.pr.clips[0].Nombre());
             while (m.pr.clips.size() > conClips) m.Elimina({m.pr.clips[0].id}, false);
             v.entradaDe = 0;
             SimulaCamara("sim:1", {0, false, "A_0012C007", 800, true});
         }, false, [](V&, M& m) { Camara& c = m.Cam('C'); return c.dato.rec == 1 && c.dato.clip == "A_0012C007" && !c.ojo.graba.empty() && c.dato.d["ei"] == "1600"; }, 60},
        {"ojo_espera", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, {}, false, [](V&, M& m) { return m.Cam('C').dato.rec == 0; }},
        {"ojo_arma", [](V&, M& m) { m.armado = true; }, -1, -1, -1, -1, -1, .6, [&](V&, M& m) {
             pr.Di(m.Cam('C').dato.rec == 0 && !m.Cam('C').rec, "en espera, no graba");
             SimulaCamara("sim:1", {0, true, "A_0012C008", 800, true});
         }},
        {"ojo_rec", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) { pr.Di(m.Cam('C').rec, "la cámara graba y se graba su clip"); SimulaCamara("sim:1", {0, false, "A_0012C008", 800, true}); }, false, [](V&, M& m) { return m.Cam('C').rec && m.Cam('C').dato.clip == "A_0012C008"; }},
        {"ojo_para", [](V&, M&) {}, -1, -1, -1, -1, -1, .6, [&](V&, M& m) {
             pr.Di(!m.grabando && m.pr.clips.size() == conClips + 1, "y para con ella");
             acaba(m);
             RecSimulado("sim:1", recIni, recFin, recTc);
             const Clip c = m.pr.clips[0];
             std::string e;
             auto d = c.sinVideo ? nullptr : OpenMediaFile(c.archivo, e);
             DecodedFrame q;
             int van = 0, pri = -1;
             while (d && d->Next(q)) { if (!van) pri = NumeroDeCuadro(q.data.data()); ++van; }
             pr.Di(pri == (int)(recIni % 100) && van == (int)(recFin - recIni), "con los mismos cuadros que la cámara: " + std::to_string(van) + " de " + std::to_string(recFin - recIni) + ", desde el " + std::to_string(pri));
             d.reset();
             bool suyo = false;
             pr.Di(c.Nombre() == "A_0012C008" && c.D("reel") == "A_0012" && c.D("cnum") == "C008" && c.D("ei") == "800" && m.Proximo(m.Cam('C'), &suyo) == "A_0012C009", "y con el nombre leído en la imagen: " + c.Nombre() + ". El próximo, " + m.Proximo(m.Cam('C')));
             SimulaCamara("sim:1", {});
             m.armado = false; m.error.clear(); m.aviso.clear();
             m.ojos.clear(); m.cajas.clear();
             while (m.pr.clips.size() > conClips) m.Elimina({m.pr.clips[0].id}, false);
             m.QuitaCamara('C');
         }, false, [](V&, M& m) { return !m.grabando; }},
        {"48_graba_a_mano", [](V& v, M&) { v.cam = 'A'; }, 1860, 21, 0, -1, -1, 1, [&](V&, M& m) { pr.Di(m.grabando, "«Grabar» graba a mano"); }},
        {"para_a_mano", [](V&, M&) {}, 1860, 21, 0, -1, -1, .5, [&](V&, M& m) { pr.Di(!m.grabando && m.pr.clips.size() == conClips + m.cams.size(), "y «Parar» deja un clip por cámara"); pr.Di(!m.EnPlayback(), "y se sigue en directo si no se ha pedido otra cosa"); }},
        // ---- al dejar de grabar, pasar a playback
        {"49_ajuste_grabacion", [](V& v, M& m) { v.pantalla = V::Ajustes; v.ajuste = "grabacion"; m.pr.alParar = 1; }},
        {"graba_corto", [](V& v, M& m) { v.pantalla = V::Principal; v.sel.clear(); m.pr.cortoSeg = 60; m.Graba(true); }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             m.Graba(false);
             pr.Di(!m.EnPlayback() && m.pr.clips[0].falso, "un clip corto se queda en directo");
             m.pr.cortoSeg = 0;
             m.Graba(true);
         }},
        {"graba_largo", [](V&, M& m) { m.InicioAqui(); }, -1, -1, -1, -1, -1, 1.5},
        {"para_y_playback", [](V&, M&) {}, 1860, 21, 0, -1, -1, 0, [&](V&, M& m) {
             bool todas = m.cams.size() > 1;
             for (size_t i = 0; i < m.cams.size(); ++i) todas = todas && m.cams[i].play == m.pr.clips[i].id;
             const Transporte* t = m.Tr(0);
             pr.Di(!m.grabando && todas && t && !t->pausa, "al dejar de grabar salen en playback los clips recién grabados, todas las cámaras: " + m.cams[0].play);
             pr.Di(t && m.pr.clips[0].desde > 0 && t->p[0].clip == m.pr.clips[0].id && std::fabs(m.In(*t) - m.pr.clips[0].desde) < 1e-6 && t->t >= m.In(*t) - .05, "y empiezan en el inicio marcado: " + (t ? N(t->t) : std::string("-")) + " de " + N(m.pr.clips[0].desde) + " s");
         }},
        {"50_playback_al_parar", [](V&, M&) {}, 700, 62, -1, -1, -1, .5, [&](V&, M& m) {
             const std::string otro = m.pr.clips[0].id;
             m.Graba(true);
             pr.Di(m.grabando && !m.EnPlayback(), "si se vuelve a grabar, vuelve a directo");
             m.Reproduce("A012C007");
             m.Graba(false);
             pr.Di(m.cams[0].play == "A012C007" && m.pr.clips[0].id != otro, "si se estaba viendo otro clip, no se le quita");
             m.VuelveADirecto();
         }},
        // ---- cada cámara por separado
        {"51_graba_solo_a", [&](V& v, M& m) { v.cam = 'A'; m.aviso.clear(); conClips = m.pr.clips.size(); toma = m.pr.claqueta["tk"]; }, 449, 682, 0, -1, -1, .8, [&](V&, M& m) { pr.Di(m.grabando && m.cams[0].rec && !m.cams[1].rec, "el botón de la cámara A graba solo la A"); }},
        {"graba_tambien_b", [](V&, M& m) { m.Graba(true, 'B'); }, -1, -1, -1, -1, -1, .8, [&](V&, M& m) {
             m.Graba(false, 'A');
             pr.Di(m.grabando && m.cams[1].rec && m.pr.clips.size() == conClips + 1 && m.pr.clips[0].Cam() == 'A' && m.pr.claqueta["tk"] == toma && !m.EnPlayback(), "la A para y la B sigue: hay un clip más, la toma aún no sube y se sigue en directo");
         }},
        {"para_b", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             m.Graba(false);
             const Transporte* t = m.Tr(0);
             const double lleva = m.pr.clips[0].grabEn;
             pr.Di(!m.grabando && m.pr.clips.size() == conClips + 2 && atoi(m.pr.claqueta["tk"].c_str()) == atoi(toma.c_str()) + 1, "al parar la última, la toma sube una sola vez: de " + toma + " a " + m.pr.claqueta["tk"]);
             pr.Di(t && t->p.size() == 2 && m.cams[0].play == m.pr.clips[1].id && m.cams[1].play == m.pr.clips[0].id, "y pasan las dos a playback, aunque no arrancaran juntas");
             double a = -1, b = -1;
             if (t) for (const auto& q : t->p) (q.cam == 'A' ? a : b) = q.ini;
             pr.Di(lleva > .3 && a == 0 && std::fabs(b - lleva) < 1e-6, "cada clip en su momento: la B entra " + N(b) + " s después");
             conClips = m.pr.clips.size();
         }},
        {"solo_b", [](V&, M& m) { m.Graba(true, 'B'); }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             m.Graba(false, 'B');
             pr.Di(m.pr.clips.size() == conClips + 1 && m.cams[0].play.empty() && m.cams[1].play == m.pr.clips[0].id, "si graba una sola, la otra sigue en directo");
             m.VuelveADirecto();
             m.pr.alParar = 0;
         }},
        // color que llega
        {"55_llegan", [&](V& v, M& m) {
             v.pantalla = V::Proyectos;
             m.cadaVigila = .2;
             const std::string d = m.Vigilada();
             carpeta::Estructura(d.substr(0, d.size() - 9));
             Clip k = *m.pr.Busca("A012C006");
             antesDeCargar = k.look;
             k.look.nodos[1].g.gain[0] = 1.31;
             llega = CdlDelClip(k.look, k.look.salidas[0]);
             EscribeSeguro(d + "/Dia 3.edl", TextoEdl("Dia 3", {&k}));
             EscribeSeguro(d + "/A099C001.cdl", TextoCdl({{"A099C001", CdlDelClip(k.look, k.look.salidas[0])}}, 0));
             m.pr.Busca("B008C006")->modificado = true;
             EscribeSeguro(d + "/B008C006.cdl", TextoCdl({{"B008C006", CdlDelClip(k.look, k.look.salidas[0])}}, 0));
             EscribeSeguro(d + "/leeme.txt", "esto no es nada");
         }, -1, -1, -1, -1, -1, 2.5, [&](V&, M& m) {
             const std::string d = m.Vigilada();
             pr.Di(IgualCdl(cdlDe(m, "A012C006"), llega, 1e-5) && !m.pr.Busca("A012C006")->modificado, "un EDL que llega a la carpeta vigilada se carga solo en su clip");
             pr.Di(m.pr.llegados.size() == 3 && m.PorRevisar() == 2, "y lo que no tiene clip, o se retocó a mano, queda por revisar: " + std::to_string(m.pr.llegados.size()) + " y " + std::to_string(m.PorRevisar()));
             pr.Di(carpeta::Existe(d + "/Hechos/Dia 3.edl") && !carpeta::Existe(d + "/Dia 3.edl") && carpeta::Existe(d + "/A099C001.cdl") && carpeta::Existe(d + "/leeme.txt"), "el que ya está cargado pasa a «Hechos»; los demás se quedan");
         }, false, [](V&, M& m) { return m.pr.llegados.size() >= 3; }},
        {"56_llegan_deshacer", [&](V&, M& m) {
             size_t i = 0;
             while (i < m.pr.llegados.size() && m.pr.llegados[i].que != Llegado::Aplicado) ++i;
             if (i < m.pr.llegados.size()) m.DeshazLlegado((int)i);
         }, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(IgualLook(m.pr.Busca("A012C006")->look, antesDeCargar), "deshacerlo devuelve el look que tenía");
             size_t i = 0;
             while (i < m.pr.llegados.size() && m.pr.llegados[i].clip != "B008C006") ++i;
             if (i < m.pr.llegados.size()) m.ResuelveLlegado((int)i, "B008C006");
             pr.Di(m.PorRevisar() == 1 && IgualCdl(cdlDe(m, "B008C006"), llega, 1e-5) && carpeta::Existe(m.Vigilada() + "/Hechos/B008C006.cdl"), "uno por revisar se carga a mano y también pasa a «Hechos»");
             EscribeSeguro(m.Vigilada() + "/A099C001.cdl", TextoCdl({{"B008C005", CdlDelClip(m.pr.Busca("B008C006")->look, "s1")}}, 0));
         }},
        {"llegan_cambiado", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.5, [&](V&, M& m) { pr.Di(m.PorRevisar() == 0 && !m.pr.llegados.empty() && m.pr.llegados[0].clip == "B008C005", "si el archivo cambia, se vuelve a leer"); m.pr.llegados.clear(); }, false, [](V&, M& m) { return !m.PorRevisar(); }},
        {"57_dudas", [&](V& v, M& m) {
             v.pantalla = V::Principal;
             m.aviso.clear();
             const std::string f = plat::ConfigPath("dudas.edl");
             Clip a = *m.pr.Busca("A012C006"), b = *m.pr.Busca("A012C007");
             a.look.nodos[1].g.sat = .5; b.look = a.look;
             llega = CdlDelClip(a.look, a.look.salidas[0]);
             std::string t = TextoEdl("Montaje", {&a, &b});
             for (const char* q : {"A012C006", "B008C006"}) for (size_t p; (p = t.find(q)) != std::string::npos;) t.replace(p, 8, "AX      ");  // de este solo se sabe el timecode
             EscribeSeguro(f, t);
             m.CargaColor({f}, {});
         }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             pr.Di(m.dudas.size() == 1 && !m.dudas[0].posibles.empty() && IgualCdl(cdlDe(m, "A012C007"), llega, 1e-5), "cargado a mano: lo claro, a su clip; lo dudoso se pregunta");
             m.dudas.clear();
             m.pr.llegados.clear();
         }},
        {"62_escalas", [&](V& v, M& m) {
             v.exportando = false;
             v.AbreEscalas(m.cfg.fcDefaultStops, 0, -1);
             v.tramo = 3;
             escalaAntes = *FcFindScale(m.cfg, m.cfg.fcDefaultStops);
         }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) { pr.Di(FcScaleToText(*FcFindScale(m.cfg, v.escEd)) == FcScaleToText(escalaAntes) && v.tramo == 3, "abrir las escalas de False Color no cambia nada"); v.pantalla = V::Principal; }},
        // exportar de verdad: CLF, LUT, ALE, imágenes, informe y AMF junto a los originales
        {"60_exportar_todo", [&](V& v, M& m) {
             v.pantalla = V::Principal;
             m.aviso.clear();
             const std::string oc = plat::ConfigPath("tarjetas");
             for (const char* d : {"/01_OCF/A012R1AB", "/02_PROXY"}) carpeta::CreaTodas(oc + d);
             for (const char* f : {"/01_OCF/A012R1AB/A012C007.mxf", "/01_OCF/A012R1AB/A_0012C006_260101_101010_a1CNY.mxf", "/01_OCF/A012R1AB/notas.txt", "/02_PROXY/A012C004.mov"}) EscribeSeguro(oc + f, "x");
             m.pr.ocf = oc;
             m.BuscaOriginales();
             Look l = m.pr.looks.back();
             l.nombre = "Con curvas";
             const int h = AnadeNodo(l, Nodo::Hue);
             l.nodos[h].c["hs"] = {0, .5, .33, .8, .66, .4};
             const int c = AnadeNodo(l, Nodo::Curvas);
             l.nodos[c].c["m"] = {0, .02, .45, .4, 1, .97};
             l.nodos[1].g.exp = .3;
             l.nodos[1].g.gain[0] = 1.08;
             m.pr.Busca("A012C006")->look = l;
             v.expClips = {"A012C007", "A012C006", "A012C004"};
             for (const auto& q : m.pr.clips) if (!q.archivo.empty() && v.expClips.size() < 5) v.expClips.push_back(q.id);
             v.expTitulo = "Prueba";
             v.op = OpcionesExportar();
             v.op.edl = v.op.csv = v.op.lut = v.op.ale = v.op.imagen = v.op.informe = v.op.davinci = true;
             v.op.carpeta = prueba + "/exportado";
             v.exportando = true;
         }, -1, -1, -1, -1, -1, 1, [&](V& v, M& m) {
             pr.Di(m.originales.size() == 2 && m.originales["A012C006"].nombre == "A_0012C006_260101_101010_a1CNY", "se encuentran los originales, también con el nombre incompleto, y no los de otra carpeta: " + std::to_string(m.originales.size()));
             pr.Di(m.Exporta(v.expClips, v.op), "empieza a exportar en segundo plano");
             v.exportando = false;
         }},
        {"exportado", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             const std::string d = prueba + "/exportado", oc = plat::ConfigPath("tarjetas") + "/01_OCF/A012R1AB/";
             std::map<std::string, int> n;
             std::string lista;
             for (const auto& f : carpeta::Lista(d)) { ++n[f.nombre.substr(f.nombre.find_last_of('.'))]; lista += f.nombre + " "; }
             pr.Di(!m.Exportando() && m.error.empty(), "termina de exportar" + (m.error.empty() ? std::string() : ": " + m.error));
             m.error.clear();
             pr.Di(n[".cdl"] == 5 && n[".clf"] == 1 && n[".cube"] == 5 && n[".ale"] >= 1 && n[".jpg"] == 2 && n[".pdf"] == 1 && n[".csv"] == 1, "salen todos los archivos: " + lista);
             Lut3D clf, cubo, ref;
             std::string e;
             const Look& l = m.pr.Busca("A012C006")->look;
             Cocina k;
             m.CocinaDe(k);
             auto mide = [&](const Lut3D& a, const std::vector<PasoColor>& ps, const std::string& que, double tolMed) {
                 if (!m.CocinaLut(ps, 24, ref, e)) { pr.Di(false, que + ": " + e); return; }  // en puntos que el LUT no tiene
                 double mx = 0, s = 0;
                 size_t c = 0;
                 for (int b = 0; b < 24; ++b) for (int g = 0; g < 24; ++g) for (int r = 0; r < 24; ++r) {
                     const float in[3] = {r / 23.f, g / 23.f, b / 23.f};
                     float o[3];
                     ApplyLut(a, in, o);
                     for (int q = 0; q < 3; ++q, ++c) { const double x = std::fabs(o[q] - ref.rgb[((size_t)(b * 24 + g) * 24 + r) * 3 + q]) * 1023; s += x; mx = std::max(mx, x); }
                 }
                 pr.Di(s / c < tolMed, que + ": error medio " + N(s / c) + ", máximo " + N(mx) + " sobre 1023");
             };
             if (LeeClf(oc + "A_0012C006_260101_101010_a1CNY.clf", clf, e)) mide(clf, PasosClf(l, "s1", k.id), "el CLF de las curvas, de " + std::to_string(clf.size) + " puntos", .5);
             else pr.Di(false, "el CLF: " + e);
             if (LoadCube(d + "/A012C006.cube", cubo, e)) mide(cubo, PasosDe(l, "s1", 0, k.id), "el LUT 3D de 65 puntos, del log a la imagen", 4);
             else pr.Di(false, "el LUT 3D: " + e);
             std::vector<ColorLeido> v;
             pr.Di(LeeColor(oc + "A_0012C006_260101_101010_a1CNY.amf", v, e) && v.size() == 1 && v[0].Nombre() == "A_0012C006_260101_101010_a1CNY" && v[0].clf.size() == 1 && carpeta::Existe(oc + "A012C007.amf"), "los AMF quedan junto a sus originales, con su nombre dentro");
             m.QuitaAmf({"A012C006"});
             pr.Di(!carpeta::Existe(oc + "A_0012C006_260101_101010_a1CNY.amf") && !carpeta::Existe(oc + "A_0012C006_260101_101010_a1CNY.clf") && carpeta::Existe(oc + "A_0012C006_260101_101010_a1CNY.mxf") && carpeta::Existe(oc + "A012C007.amf"), "y se quitan sin tocar nada más");
         }, false, [](V&, M& m) { return !m.Exportando(); }, 240},
        {"61_ajustes_davinci", [](V& v, M& m) { v.pantalla = V::Ajustes; v.ajuste = "davinci"; m.BuscaOriginales(); }, -1, -1, -1, -1, -1, .5},
        // El Stream Deck: aquí, un plugin de mentira; con el de verdad, en pruebas/streamdeck.mjs
        {"62_deck", [&](V& v, M& m) {
             v.pantalla = V::Principal; v.cam = 'A'; v.nodo = -1; m.VuelveADirecto();
             v.deck = std::make_unique<StreamDeck>(plat::BundledPath("Inter-SemiBold.ttf"), 0);
             for (int k = 0; k < 100 && !v.deck->Puerto(); ++k) std::this_thread::sleep_for(std::chrono::milliseconds(20));
             plugin.Conecta(v.deck->Puerto());
             plugin.Di("hola\t1");
             plugin.Di("ver\tgrabar\tcam:A\tcam:B\tprivado\tlayout+:0\tve:0|B\trueda:exp\texp+");
         }, -1, -1, -1, -1, -1, 1.6, [&](V& v, M& m) {
             plugin.Escucha();
             pr.Di(v.deck->Version() == 1 && plugin.png.size() == 8 && !plugin.mal && plugin.png["grabar"].compare(0, 11, "iVBORw0KGgo") == 0 && plugin.png["cam:A"] != plugin.png["cam:B"], "el plugin del Stream Deck recibe sus teclas, ya dibujadas: " + std::to_string(plugin.png.size()));
             int sal = 0, cam = 0, rue = 0;
             for (const auto& x : plugin.lista) { sal += !x.compare(0, 7, "salida\x1f"); cam += !x.compare(0, 7, "camara\x1f"); rue += !x.compare(0, 6, "rueda\x1f"); }
             pr.Di(plugin.listas == 1 && sal == (int)(m.salidas.size() * (m.cfg.layouts.size() + m.cams.size() + m.refs.size() + 3)) && cam >= 7 && rue == 8, "y la lista de lo que se puede elegir, una sola vez: " + std::to_string(plugin.lista.size()) + " acciones, " + std::to_string(sal) + " de salidas");
             pr.Di(plugin.texto["rueda:exp"].compare(0, 12, "Exposición|") == 0 || plugin.texto["rueda:exp"].find("Exposici") == 0, "las ruedas llevan su nombre y su valor: " + plugin.texto["rueda:exp"]);
             if (FILE* f = plat::OpenFile(prueba + "/deck_teclas.txt", "wb")) { for (const auto& x : plugin.png) fprintf(f, "%s\t%s\n", x.first.c_str(), x.second.c_str()); fclose(f); }
             dosImagenes = plugin.imagenes;
         }},
        {"63_deck_ajustes", [&](V& v, M&) { v.pantalla = V::Ajustes; v.ajuste = "deck"; plugin.Di("pulsa\tcam:B"); plugin.Di("suelta\tcam:B"); }, -1, -1, -1, -1, -1, .6, [&](V& v, M&) {
             plugin.Escucha();
             pr.Di(v.cam == 'B' && plugin.imagenes > dosImagenes && plugin.imagenes < dosImagenes + 8, "una tecla elige la cámara B, y solo se manda lo que cambia: " + std::to_string(plugin.imagenes - dosImagenes) + " teclas");
         }},
        {"deck_privado", [&](V&, M&) { plugin.Di("pulsa\tprivado"); plugin.Di("suelta\tprivado"); }, -1, -1, -1, -1, -1, .4, [&](V&, M& m) { pr.Di(m.Cam('B').privado && !m.Cam('A').privado, "«Privado», desde el Stream Deck"); }},
        {"64_deck_repite", [&](V& v, M&) { v.pantalla = V::Principal; plugin.Di("pulsa\texp+"); }, -1, -1, -1, -1, -1, 1.4, [&](V& v, M& m) {
             plugin.Di("suelta\texp+");
             const Look l = m.LookDe(m.Cam('B'));
             pr.Di(v.nodo >= 0 && l.nodos[v.nodo].t == Nodo::Cdl && l.nodos[v.nodo].g.exp > .25, "«Exposición +», mantenida, se repite: " + N(v.nodo >= 0 ? l.nodos[v.nodo].g.exp : 0));
         }},
        {"deck_rueda", [&](V& v, M& m) { tInicio = v.nodo >= 0 ? m.LookDe(m.Cam('B')).nodos[v.nodo].g.exp : -9; plugin.Di("gira\trueda:exp\t-3"); plugin.Di("gira\trueda:con\t5"); }, -1, -1, -1, -1, -1, .4, [&](V& v, M& m) {
             const Look l = m.LookDe(m.Cam('B'));
             pr.Di(std::fabs(l.nodos[v.nodo].g.exp - (tInicio - .15)) < .02 && std::fabs(l.nodos[v.nodo].g.con - 1.05) < 1e-6, "las ruedas mueven la exposición y el contraste: " + N(l.nodos[v.nodo].g.exp) + " y " + N(l.nodos[v.nodo].g.con));
             plugin.Di("pulsa\trueda:con"); plugin.Di("suelta\trueda:con");
         }},
        {"deck_rueda_2", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) { pr.Di(m.LookDe(m.Cam('B')).nodos[v.nodo].g.con == 1, "y al pulsarla se restablece"); }},
        {"deck_descarta", [&](V& v, M&) { v.Haz("descarta"); v.Haz("privado"); }, -1, -1, -1, -1, -1, .3, [&](V&, M& m) { pr.Di(!m.Cam('B').privado && IgualLook(m.Cam('B').look, m.Cam('B').enviado), "«Descartar» vuelve al look enviado"); }},
        {"65_deck_salidas", [&](V&, M& m) { m.salidas[0].layout = m.cfg.layouts[0].name; plugin.Di("pulsa\tve:0|B"); plugin.Di("suelta\tve:0|B"); }, -1, -1, -1, -1, -1, .6, [&](V& v, M& m) {
             plugin.Escucha();
             pr.Di(m.salidas[0].layout == "=B" && v.TeclaDe("ve:0|B").fondo != v.TeclaDe("ve:0|A").fondo && v.TeclaDe("layout+:0").a == "Solo la cámara B", "una tecla pone solo la cámara B en una salida");
             int w = 0, h = 0;
             pr.Di(m.Editor("=B", w, h) != nullptr && w > 0, "y se dibuja, sin que haga falta un layout");
             v.Haz("layout+:0");
             pr.Di(m.salidas[0].layout == m.cfg.layouts[0].name && v.Haz("layout+:0") && m.salidas[0].layout == m.cfg.layouts[1 % m.cfg.layouts.size()].name && v.Haz("vivo:0") && m.salidas[0].directo && v.Haz("vivo:0") && !v.Haz("ve:0|Z") && !v.Haz("ve:9|A"), "«Layout siguiente», «Siempre en directo», y lo que no existe no hace nada");
             m.salidas[0].layout = m.cfg.layouts[0].name;
         }},
        {"deck_playback", [&](V& v, M&) { v.pantalla = V::Principal; v.Haz("ultimo"); plugin.Di("ver\tpausa\tguarda\tcuadro+10"); }, -1, -1, -1, -1, -1, 1, [&](V& v, M& m) { plugin.Escucha(); pr.Di(m.EnPlayback() && plugin.texto["pausa"] == "Pausa|" && v.TeclaDe("pausa").a == "Pausa", "«Último clip» lo reproduce, y la tecla de pausa lo sabe"); plugin.Di("pulsa\tguarda"); }},
        {"deck_directo", [](V& v, M&) { v.Haz("directo"); }, -1, -1, -1, -1, -1, .4, [&](V& v, M& m) { plugin.Escucha(); pr.Di(!m.EnPlayback() && !v.Haz("pausa") && !v.Haz("no existe") && plugin.no == std::vector<std::string>({"guarda"}), "«Directo» vuelve, y si algo no se puede hacer, la tecla avisa"); plugin.Cierra(); }},
        {"deck_vuelve", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M&) { const bool fuera = !v.deck->Version() && v.deck->Pide().empty(); plugin.listas = 0; plugin.Conecta(v.deck->Puerto()); plugin.Di("hola\t1"); pr.Di(fuera, "si se cierra el programa de Elgato, se sabe"); }},
        {"deck_otra_vez", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M&) { plugin.Escucha(); pr.Di(v.deck->Version() == 1 && plugin.listas == 1, "y al volver, sigue"); plugin.Cierra(); v.deck.reset(); }},
        // los atajos de teclado
        {"65b_atajos", [](V& v, M& m) { m.mesas.atajos.clear(); v.pantalla = V::Ajustes; v.ajuste = "atajos"; v.buscaAtajo = "Mónitor"; v.atajoEd = "layout+:0"; }, -1, -1, -1, -1, -1, .3, [&](V&, M&) { Pulsa(ImGuiKey_F5); }},
        {"atajos_2", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) { pr.Di(v.atajoEd.empty() && m.mesas.atajos.size() == 1 && v.AtajoDe("layout+:0") == "F5", "un clic y una tecla ponen un atajo: " + v.AtajoDe("layout+:0")); v.atajoEd = "limpio"; Pulsa(ImGuiKey_P); }},
        {"atajos_3", [](V& v, M&) { v.buscaAtajo.clear(); }, -1, -1, -1, -1, -1, .3, [&](V& v, M&) { pr.Di(v.AtajoDe("limpio") == "P" && v.AtajoDe("privado").empty(), "si esa tecla ya era de otra acción, cambia de dueña"); v.pantalla = V::Principal; v.cam = 'A'; }},
        {"atajos_cierra", [](V&, M&) {}, -1, -1, -1, -1, -1, .2},
        {"atajos_4", [&](V&, M& m) { arrastrados = {m.salidas[0].layout}; Pulsa(ImGuiKey_F5); }, -1, -1, -1, -1, -1, .3, [&](V&, M& m) { pr.Di(m.salidas[0].layout != arrastrados[0], "y la tecla nueva hace lo suyo: " + m.salidas[0].layout); m.salidas[0].layout = arrastrados[0]; Pulsa(ImGuiKey_P); }},
        {"atajos_5", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V&, M& m) { pr.Di(m.Cam('A').vista == 2 && !m.Cam('A').privado, "la P, ahora, enseña la imagen limpia"); m.Cam('A').vista = 0; m.mesas.atajos.clear(); }},
        {"66_tangent", [&](V& v, M& m) {
             v.pantalla = V::Principal; v.cam = 'A'; v.nodo = -1;
             { Look l = m.LookDe(m.Cam('A')); ResetColor(l); m.PonLook(m.Cam('A'), l); }
             v.tangent = std::make_unique<Tangent>(plat::ConfigPath("tangent"), hub.Puerto());
         }, -1, -1, -1, -1, -1, .5, [&](V&, M&) {
             std::string prog, dir;
             unsigned modo = 0;
             const bool si = hub.Conecta(prog, dir, modo);
             pr.Di(si && prog == "Project X" && modo == Tangent::kModo && carpeta::Existe(dir + "/controls.xml") && carpeta::Existe(dir + "/ripple-map.xml"), "se presenta a Tangent Hub y le dice dónde están sus mandos");
             hub.Mueve(V::kIdMando + MBolaX, .5f);        // la bola de lift
             hub.Mueve(V::kIdMando + 12 + MAro, .125f);   // el aro de gain
             hub.Mueve(V::kIdMando + MExp, .25f);
             hub.Mueve(V::kIdEncoder + 5, -.1f);          // y el aro del centro de una Ripple, que cuenta al revés
         }},
        {"67_tangent_mueve", [&](V& v, M&) { v.pantalla = V::Ajustes; v.ajuste = "tangent"; }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             const Look l = m.LookDe(m.Cam('A'));
             const Mandos g = v.nodo >= 0 ? l.nodos[v.nodo].g : Mandos();
             hub.Oye(100);
             pr.Di(std::fabs(g.lift[0] - .5 * 31 / 400 * std::cos(AnguloCanal(0))) < 1e-9 && g.lift[2] > .038 && g.lift[2] < .039 && std::fabs(g.gain[1] - 1.125) < 1e-9 && std::fabs(g.exp - .25) < 1e-9 && g.gamma[0] > 1.01, "las bolas, los aros y los mandos mueven el CDL de la cámara elegida");
             auto val = [&](unsigned k) { return hub.valores.count(V::kIdMando + k) ? hub.valores[V::kIdMando + k] : std::pair<float, bool>(-9, false); };
             pr.Di(std::fabs(val(MBolaX).first - .5) < 1e-5 && !val(MBolaX).second && std::fabs(val(14).first - 1.125) < 1e-5 && val(MSat).second && hub.textos.size() == 3 && hub.textos[0] == "Camara A", "y a la mesa le llega cómo ha quedado cada uno");
             hub.Orden(3, V::kIdMando + MBolaX);
             hub.Orden(3, V::kIdMando + 6 + MAro);
             hub.Orden(3, V::kIdMando + 14);
             hub.Orden(3, V::kIdMando + MExp);
             hub.Orden(8, V::kIdAccion + 60);
         }},
        {"tangent_botones", [&](V& v, M&) { v.pantalla = V::Principal; }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             const Look l = m.LookDe(m.Cam('A'));
             bool cero = true;
             for (const auto& n : l.nodos) cero = cero && (n.t != Nodo::Cdl || n.g.Cero());
             pr.Di(cero && v.cam == 'B', "los botones de poner a cero y «Cámara siguiente»");
         }},
        {"68_tangent_sop", [&](V&, M& m) { m.mesas.sop = true; }, -1, -1, -1, -1, -1, .6, [&](V&, M&) {
             std::string prog, dir;
             unsigned modo = 0;
             pr.Di(hub.Conecta(prog, dir, modo), "al pasar a offset, power y slope se vuelve a presentar, para que la mesa los nombre");
         }},
        {"tangent_fin", [&](V& v, M& m) { v.tangent.reset(); m.mesas = ConfigMesas(); v.cam = 'A'; v.nodo = -1; }},
        {"69_captura", [&](V& v, M& m) {
             v.pantalla = V::Principal;
             for (const auto& x : carpeta::Lista(carpeta::En("Capturas"))) carpeta::Borra(carpeta::En("Capturas/" + x.nombre));
             { Look l = m.LookDe(m.Cam('A')); ResetColor(l); l.nodos[1].g.gain[0] = 1.3; m.PonLook(m.Cam('A'), l); }
         }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) {
             const bool si = v.Haz("captura");
             pr.Di(si && v.TeclaDe("captura").b == "Guardada", "«Captura»: " + m.aviso);
             v.Haz("captura");
             v.Haz("limpio");
             v.Haz("captura");
             v.Haz("limpio");
         }},
        {"captura_fin", [](V&, M&) {}, -1, -1, -1, -1, -1, 1.5, [&](V&, M& m) {
             const std::string d = carpeta::En("Capturas/Día " + m.pr.claqueta["d"]);
             size_t bien = 0;
             const auto l = carpeta::Lista(d);
             for (const auto& x : l) { const std::string t = LeeArchivo(d + "/" + x.nombre); bien += t.size() > 5000 && (uint8_t)t[0] == 0xFF && (uint8_t)t[1] == 0xD8 && x.nombre.compare(0, 2, "A_") == 0; }
             pr.Di(l.size() == 3 && bien == 3, "tres seguidas son tres JPG enteros, con la escena, el plano y la toma en el nombre: " + std::to_string(l.size()));
             Look q = m.LookDe(m.Cam('A')); ResetColor(q); m.PonLook(m.Cam('A'), q);
         }},
        // elegir carpetas: primero sin abrir nada, y después con el buscador de verdad
        {"elige_disco", [&](V& v, M& m) { v.pantalla = V::Ajustes; v.ajuste = "grabacion"; m.pr.grabarEn.clear(); m.cadaDisco = 5; plat::RespondeBuscador({prueba}); }, 1274, 370, 0, -1, -1, 1, [&](V&, M& m) {
             pr.Di(m.pr.grabarEn == prueba && m.CarpetaClips() == prueba && !plat::Buscando(), "«Elegir…» en la carpeta de los clips la cambia");
             pr.Di(m.libreDisco > 0, "y se mide lo que queda en ese disco, en otro hilo: " + std::to_string((int)(m.libreDisco / 1e9)) + " GB");
             plat::RespondeBuscador({});
         }, false, [](V&, M& m) { return m.libreDisco > 0; }},
        {"elige_disco_cancela", [&](V&, M&) {}, 1274, 370, 0, -1, -1, .3, [&](V&, M& m) { pr.Di(m.pr.grabarEn == prueba && !plat::Buscando(), "si se cancela, se queda la que estaba"); m.pr.grabarEn.clear(); }},
        {"70_buscador_real", [&](V& v, M& m) { conBuscador = 0; carpeta::CreaTodas(prueba + "/Disco de cámara"); hayReal = plat::ManejaBuscador(carpeta::Bonita(std::filesystem::absolute(std::filesystem::u8path(prueba + "/Disco de cámara")).u8string()), 6); if (!hayReal) plat::RespondeBuscador({prueba}); }, 1274, 370, 0, -1, -1, 1, [&](V&, M& m) {
             const std::string e = "/Disco de cámara";
             const std::string& g = m.pr.grabarEn;
             if (hayReal) pr.Di(g.size() > e.size() && carpeta::EsCarpeta(g) && g.compare(g.size() - e.size() + 1, e.size() - 1, e.substr(1)) == 0 && !plat::Buscando(), "el buscador de carpetas de verdad se abre, se elige y se cierra: " + g + " (" + plat::DiceManeja() + ")");
             if (hayReal) pr.Di(conBuscador >= 3, "y mientras está abierto la pantalla sigue viva: " + std::to_string(conBuscador) + " cuadros");
             m.pr.grabarEn.clear();
         }, false, [](V&, M&) { return !plat::Buscando(); }, 60},
        {"71_buscador_davinci", [&](V& v, M& m) { conBuscador = 0; v.ajuste = "davinci"; m.pr.ocf.clear(); hayReal = plat::ManejaBuscador(carpeta::Bonita(std::filesystem::absolute(std::filesystem::u8path(prueba + "/Disco de cámara")).u8string()), 3); if (!hayReal) plat::RespondeBuscador({prueba}); }, 1337, 397, 0, -1, -1, 1, [&](V&, M& m) {
             if (hayReal) pr.Di(!m.pr.ocf.empty() && carpeta::EsCarpeta(m.pr.ocf) && m.hayOcf && conBuscador >= 2, "también el de los originales de DaVinci, y busca dentro al momento (" + plat::DiceManeja() + ")");
         }, false, [](V&, M& m) { return !plat::Buscando() && !m.BuscandoOriginales(); }, 60},
        {"72_buscador_cancela", [&](V& v, M& m) { hayReal = plat::ManejaBuscador("", .5); if (!hayReal) plat::RespondeBuscador({}); }, 1337, 397, 0, -1, -1, 1, [&](V&, M& m) {
             if (hayReal) pr.Di(!m.pr.ocf.empty() && !plat::Buscando(), "cancelar en el de verdad no cambia nada (" + plat::DiceManeja() + ")");
             // un disco entero se recorre en otro hilo, y otra búsqueda corta la anterior
             const std::string a = m.pr.ocf, s = m.pr.ocfSub;
             const auto t = std::chrono::steady_clock::now();
             m.pr.ocfSub.clear();
             m.pr.ocf = carpeta::Bonita("C:/");
             m.BuscaOriginales();
             m.pr.ocf = a;
             m.BuscaOriginales();
             pr.Di(std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() < .5, "buscar en un disco entero no para el programa, y elegir otro corta la búsqueda");
             m.pr.ocfSub = s;
             m.pr.ocf.clear();
             m.BuscaOriginales();
             pr.Di(!m.BuscandoOriginales(), "sin carpeta, no busca");
#ifdef _WIN32
             const std::string raiz = "C:\\", d = raiz + "/PruebaProjectX/Día 3";  // la raíz de un disco llega con su barra
             carpeta::CreaTodas(d);
             pr.Di(!carpeta::EsCarpeta(d) || (EscribeSeguro(d + "/a.txt", "x") && LeeArchivo(d + "/a.txt") == "x"), "se puede grabar eligiendo la raíz de un disco");
             std::error_code e;
             std::filesystem::remove_all("C:\\PruebaProjectX", e);
#endif
         }, false, [](V&, M&) { return !plat::Buscando(); }, 60},
        // ---- la letra de la cámara, los nombres y la metadata de cada entrada
        {"100_letra", [&](V& v, M& m) {
             v.pantalla = V::Principal; v.meta = 2; v.cam = 'A'; v.capa = -1; v.nodo = -1; v.layout = 0; v.sel.clear(); m.aviso.clear(); m.VuelveADirecto();
             v.foco = "g1\x1f" "3\x1f" "42"; m.pr.cortoSeg = 0; m.pr.alParar = 0;
             conClips = m.pr.clips.size();
             Camara &a = m.cams[0], &b = m.cams[1];
             pr.Di(!m.PonLetra(a, 'B') && m.PonLetra(a, 'D') && LetraDe('A') == 'D' && NombreDe('A') == "Cámara D" && m.PorLetra('D') == &a && !m.PorLetra('A'), "la letra de una cámara se cambia, y no se puede repetir");
             m.PonMeta(a, "reel", "D_0021"); m.PonMeta(b, "reel", "B_0009"); m.PonMeta(b, "cnum", "4");
             pr.Di(m.Proximo(a) == "D_0021C001" && m.Proximo(b) == "B_0009C004", "sin que lo diga la cámara, el próximo clip se hace con su reel y su clip: " + m.Proximo(a) + " y " + m.Proximo(b));
             m.PonMeta(a, "cnum", "C012");
             m.TarjetaNueva(a);
             pr.Di(m.Proximo(a) == "D_0022C001", "«Tarjeta nueva» pasa al reel siguiente y el clip vuelve a C001");
             a.nombra = 1; a.sep = "-"; a.cps = {"sc", "sh", "tk", "cam"};
             const std::string q = m.pr.claqueta["sc"] + "-" + m.pr.claqueta["sh"] + "-" + m.pr.claqueta["tk"] + "-D";
             pr.Di(m.Proximo(a) == q, "o con los campos que se elijan: " + m.Proximo(a));
             const std::string t = m.TextoMontaje();
             m.LeeMontaje(t);
             pr.Di(m.TextoMontaje() == t && m.cams[0].L() == 'D' && m.cams[0].nombra == 1 && m.cams[0].sep == "-" && m.cams[0].cps.size() == 4, "y se guarda");
             v.entradaDe = 'A';
         }, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) { m.cams[0].nombra = 0; v.entradaDe = 0; m.cams[0].reel = "D_0022"; m.cams[0].cl = 1; m.cams[1].reel = "B_0009"; m.cams[1].cl = 4; }},
        {"101_metadata", [&](V&, M& m) { m.PonMeta(m.cams[0], "lens", "Signature 40"); }, 0, 0, 0, -1, -1, 0, {}, false, {}, 0, "Areel"},
        {"meta_escribe", [](V&, M&) { ImGui::GetIO().AddInputCharactersUTF8("D_0030"); }, -1, -1, -1, -1, -1, .2, [&](V&, M&) { Pulsa(ImGuiKey_Enter); }},
        {"meta_escrita", [](V&, M&) {}, -1, -1, -1, -1, -1, .2, [&](V&, M& m) { pr.Di(m.cams[0].reel == "D_0030" && m.cams[0].cl == 1, "un clic en el reel de la entrada y se escribe: " + m.cams[0].reel); }},
        {"meta_otra", [](V&, M&) {}, 0, 0, 0, -1, -1, 0, {}, false, {}, 0, "Acnum"},
        {"meta_flecha", [](V&, M&) { Pulsa(ImGuiKey_UpArrow); }, -1, -1, -1, -1, -1, .2, [&](V&, M&) { Pulsa(ImGuiKey_UpArrow); }},
        {"meta_flecha_2", [](V&, M&) {}, -1, -1, -1, -1, -1, .2, [&](V&, M& m) { pr.Di(m.cams[0].cl == 3 && m.Proximo(m.cams[0]) == "D_0030C003", "y con ↑ en el clip, uno más cada vez: " + m.Proximo(m.cams[0])); Pulsa(ImGuiKey_Enter); }},
        {"102_metadata_menu", [](V&, M&) {}, 403, 509, 0},
        {"meta_menu_fuera", [](V&, M&) {}, 700, 62, 0},
        // ---- ensayo
        {"103_ensayo", [&](V& v, M& m) { toma = m.pr.claqueta["tk"]; m.aviso.clear(); pr.Di(v.Haz("ensayo"), "la tecla E graba un ensayo"); }, -1, -1, -1, -1, -1, 1.2, [&](V& v, M& m) {
             pr.Di(m.grabando && m.ensayo && m.cams[0].rec && m.cams[1].rec && m.Proximo(m.cams[0]) == "D_0030C003", "graban todas, y no gasta número de clip");
             v.Haz("grabar");
             pr.Di(m.grabando && !m.ensayo && m.pr.clips.size() == conClips + 2 && m.pr.clips[0].ensayo && m.pr.clips[1].ensayo && m.pr.Valor(m.pr.clips[0], "tk") == "Ensayo" && m.pr.claqueta["tk"] == toma, "«Grabar» lo cierra y empieza la buena; la toma sigue igual: " + m.pr.clips[0].Nombre() + " y " + m.pr.clips[1].Nombre());
         }},
        {"104_buena", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             m.Graba(false);
             const Clip *a = m.pr.Busca("D_0030C003"), *b = m.pr.Busca("B_0009C004");
             pr.Di(a && b && !a->ensayo && a->Cam() == 'D' && a->D("reel") == "D_0030" && a->D("cnum") == "C003" && a->D("lens") == "Signature 40" && m.Proximo(m.cams[0]) == "D_0030C004" && m.Proximo(m.cams[1]) == "B_0009C005", "los buenos llevan su nombre y su metadata, y el próximo es el siguiente: " + m.Proximo(m.cams[0]));
             std::vector<std::string> notas;
             OpcionesExportar o;
             o.csv = o.edl = o.cdl = true;
             std::vector<const Clip*> v;
             for (int i = 0; i < 4; ++i) v.push_back(&m.pr.clips[i]);
             int con = 0;
             for (const auto& x : PreparaExportar(m.pr, v, o, notas, nullptr, true)) con += x.nombre.find(".cdl") != std::string::npos;
             pr.Di(con == 2 && !notas.empty(), "los ensayos no van en los CDL: no tienen original de cámara");
             m.Reproduce("D_0030C003");
             pr.Di(m.cams[0].play == "D_0030C003" && m.cams[1].play == "B_0009C004", "en playback, cada clip sale en la cámara de su letra");
             m.Pausa(0, true);
         }},
        // ---- J, K y L
        {"jkl", [&](V&, M& m) {
             m.VuelveADirecto();
             Clip k = m.pr.clips[0];
             k.id = "D_0050C001"; k.nombre.clear(); k.archivo = video; k.in = 0; k.out = 2; k.grab.clear(); k.grabSeg = k.grabEn = 0; k.desde = k.hasta = -1; k.marcas.clear(); k.propio = false; k.sinVideo = false; k.d["cam"] = "D"; k.d["tc"] = "10:00:00:00"; k.fpsTc = 25; k.zona = Zona();
             m.pr.clips.push_back(k);
             m.Reproduce("D_0050C001");
             Pulsa(ImGuiKey_L);
         }, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             auto mide = [&](double seg) {  // sin dibujar: cuánto anda la cabeza, y si la imagen va con ella
                 const Transporte& t = *m.Tr(0);
                 m.Cuadro();  // lo que haya tardado en dibujarse la interfaz no cuenta
                 double anda = 0, ant = t.t;
                 const auto t0 = std::chrono::steady_clock::now();
                 while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < seg) { m.Cuadro(); m.FinCuadro(); double d = t.t - ant; if (d > 1) d -= 2; if (d < -1) d += 2; anda += d; ant = t.t; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
                 return anda / seg;
             };
             pr.Di(m.Tr(0)->vel == 2, "L, con el clip en marcha, dobla la velocidad");
             const double dos = mide(1.5);
             v.Haz("adelante");
             const double cuatro = mide(1);
             v.Haz("atras");
             const double menos = mide(1.5);
             pr.Di(m.Tr(0)->vel == -1 && std::fabs(dos - 2) < .3 && std::fabs(cuatro - 4) < .7 && std::fabs(menos + 1) < .25, "va a 2, a 4 y, con J, hacia atrás: " + N(dos) + ", " + N(cuatro) + " y " + N(menos));
             if (!video.empty()) { const double s = std::fabs(PosClip(m, 0) - m.Tr(0)->t); pr.Di(s < .3 || s > 1.7, "y la imagen va con la cabeza, también hacia atrás: a " + N(s) + " s"); }
             v.Haz("alto");
             pr.Di(m.Tr(0)->pausa && m.Tr(0)->vel == 1, "K para, y vuelve a la velocidad normal");
             m.IrA(0, .5);
         }},
        // ---- marcas con etiqueta, y exportarlas
        {"105_marcas", [&](V&, M& m) {
             m.PonMarca(0); m.EtiquetaMarca(0, .5, 1);
             m.IrA(0, 1.2); m.PonMarca(0);
             m.pr.Busca("D_0050C001")->zona = {.25f, .25f, .5f, .5f};
         }, -1, -1, -1, -1, -1, .4, [&](V& v, M& m) {
             const auto x = m.pr.Busca("D_0050C001")->marcas;
             pr.Di(x.size() == 2 && x[0].et == 1 && x[1].et == -1, "una marca lleva su etiqueta y la otra no");
             v.AbreMenu("marca", "0" + Num(.5));
         }},
        {"106_menu_marca", [](V&, M&) {}, 700, 62, -1, -1, -1, .3, [&](V&, M&) { Pulsa(ImGuiKey_Escape); }},
        {"menu_marca_fuera", [](V&, M&) {}, -1, -1, -1, -1, -1, .2},
        {"107_exportar_marcas", [](V& v, M&) { v.marcasClips = {"D_0050C001", "B_0009C004"}; v.marcasTitulo = "2 clips"; v.marcasOn = true; v.om = OpcionesMarcas(); }, -1, -1, -1, -1, -1, .4, [&](V& v, M& m) {
             v.marcasOn = false;
             carpeta::CreaTodas(carpeta::En("Exportar/Marcas"));
             for (const auto& f : carpeta::Lista(carpeta::En("Exportar/Marcas"))) carpeta::Borra(carpeta::En("Exportar/Marcas/" + f.nombre));
             OpcionesMarcas o;
             o.imagen = 2; o.formato = 2;
             pr.Di(m.ExportaMarcas({"D_0050C001"}, o), "empieza a exportar las marcas");
         }},
        {"marcas_tiff", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             const std::string d = carpeta::En("Exportar/Marcas/");
             int bien = 0, logs = 0;
             std::string lista, e;
             for (const auto& f : carpeta::Lista(d)) { auto q = OpenMediaFile(d + f.nombre, e); DecodedFrame x; bien += q && q->Next(x) && x.w == (video.empty() ? 960 : 320) && x.h == (video.empty() ? 540 : 180);  // la mitad del vídeo de prueba
                 logs += f.nombre.find("_log.tif") != std::string::npos; lista += " " + f.nombre; }
             pr.Di(bien == 4 && logs == 2 && m.error.empty(), "dos marcas, con look y en log, en TIFF y sin el menú de la cámara:" + lista + (m.error.empty() ? "" : ". " + m.error));
             OpcionesMarcas o;
             o.marcas = 3; o.menu = 1; o.formato = 1; o.nombre = 1;
             m.ExportaMarcas({"D_0050C001"}, o);
         }, false, [](V&, M& m) { return !m.Exportando(); }, 60},
        {"marcas_png", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             const std::string d = carpeta::En("Exportar/Marcas/");
             int bien = 0;
             std::string n, e;
             for (const auto& f : carpeta::Lista(d)) if (f.nombre.find(".png") != std::string::npos) { auto q = OpenMediaFile(d + f.nombre, e); DecodedFrame x; bien += q && q->Next(x) && x.w == 640 && x.h == 360; n += f.nombre; }
             pr.Di(bien == 1 && n.find("_D_0050C001_10h00m00s13.png") != std::string::npos, "solo la de una etiqueta, con el menú, en PNG: " + n);
             m.VuelveADirecto();
             m.pr.cortoSeg = 3;
         }, false, [](V&, M& m) { return !m.Exportando(); }, 60},
        // ---- cambiar el nombre de un clip cambia el de su vídeo
        {"renombra", [](V&, M&) {}, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             const std::string d = prueba + "/nombres";
             carpeta::CreaTodas(d);
             EscribeSeguro(d + "/D_0050C009.mov", "x"); EscribeSeguro(d + "/ajeno.mov", "x");
             Clip k = m.pr.clips[0];
             k.id = "D_0050C009"; k.nombre.clear(); k.propio = true; k.archivo = d + "/D_0050C009.mov"; m.pr.clips.push_back(k);
             k.id = "D_0050C010"; k.propio = false; k.archivo = d + "/ajeno.mov"; m.pr.clips.push_back(k);
             pr.Di(m.Renombra("D_0050C009", "cnum", "C077").empty() && m.pr.Busca("D_0050C009")->Nombre() == "D_0050C077" && carpeta::Existe(d + "/D_0050C077.mov") && !carpeta::Existe(d + "/D_0050C009.mov") && m.pr.Busca("D_0050C009")->archivo.find("D_0050C077.mov") != std::string::npos, "al cambiar el clip cambia también el nombre del vídeo que grabó el programa");
             pr.Di(m.Renombra("D_0050C010", "clip", "D_0050C078").empty() && carpeta::Existe(d + "/ajeno.mov") && m.pr.Busca("D_0050C010")->archivo.find("ajeno.mov") != std::string::npos, "un vídeo de fuera no se toca");
             pr.Di(!m.Renombra("D_0050C010", "cnum", "ocho").empty(), "lo que no vale, se dice: " + m.Renombra("D_0050C010", "cnum", "ocho"));
             m.Elimina({"D_0050C009", "D_0050C010"}, false);
         }},
        // ---- la imagen sin el menú de la cámara
        {"108_zona", [&](V& v, M& m) {
             SenalSimulada(true); SimulaCamara("sim:1", {});
             Camara* c = m.AnadeCamara();
             m.PonEntrada(*c, "sim:1", true);
             LayoutConfig l;
             l.name = "Sin menú";
             LayerConfig k;
             k.id = 1; k.input = 2; k.vista = 2; k.sinMenu = true;
             l.layers = {k};
             m.cfg.layouts.push_back(l);
             m.PonZona(2, {.25f, .25f, .5f, .5f});
             v.layout = (int)m.cfg.layouts.size() - 1; v.capa = 0; v.cam = 'C';
             m.salidas[0].toma = "sim:2"; m.salidas[0].layout = "Sin menú"; m.salidas[0].directo = true; m.salidas[0].reinicia = true;
         }, -1, -1, -1, -1, -1, 3, [&](V& v, M& m) {
             const SalidaSimulada a = UltimoCuadro("sim:2");
             int peor = 0;
             if (a.w == 1920) for (int x = 20; x < 1900; x += 97) peor = std::max(peor, std::abs(Y210(a.datos, a.fila, x, 500) - (int)std::lround(64 + (480 + x / 2. - .25) * 876 / 1919)));
             pr.Di(a.w == 1920 && peor <= 2, "«Sin menú» llena la capa con la zona marcada: a menos de " + std::to_string(peor) + " sobre 1023 de donde toca");
             const Clip* cl = nullptr;
             for (const auto& x : m.pr.clips) if (x.id == "D_0050C001") cl = &x;
             pr.Di(cl && m.ZonaClip(*cl).w == .5f && m.TextoMontaje().find("\t0.25\t0.25\t0.5\t0.5") != std::string::npos, "la zona se guarda con la cámara, y cada clip lleva la suya");
             v.MarcaZona(0);
         }},
        {"109_marca_zona", [](V&, M&) {}, -1, -1, -1, -1, -1, .5, [&](V& v, M& m) { pr.Di(v.zonaCapa == 1 && m.marcando == 2 && m.ZonaDe(m.cfg.layouts.back().layers[0]).w == 1, "mientras se marca se ve la imagen entera, solo en el lienzo"); }},
        {"zona_arrastra", [](V&, M&) {}, 660, 780, 0, 600, 780, .3, [&](V& v, M&) { pr.Di(v.zonaEd.x < .24f && v.zonaEd.x + v.zonaEd.w > .749f && v.zonaEd.x + v.zonaEd.w < .751f && std::fabs(v.zonaEd.y - .25f) < .01f, "el borde se arrastra encima de la imagen: " + N(v.zonaEd.x) + ", " + N(v.zonaEd.w)); }},
        {"zona_usa", [](V&, M&) {}, 836, 815, 0, -1, -1, .3, [&](V& v, M& m) { pr.Di(v.zonaCapa < 0 && m.marcando < 0 && m.cams[2].zona.x == v.zonaEd.x && m.cfg.layouts.back().layers[0].sinMenu, "«Usar esta zona» la deja puesta para esa cámara" + (v.zonaCapa < 0 ? std::string() : ": sigue marcando, con el ratón en " + N(io.MousePos.x) + ", " + N(io.MousePos.y))); m.PonZona(2, {.25f, .25f, .5f, .5f}); m.armado = true; SimulaCamara("sim:1", {1, false, "C_0007C020_261226_101112_a1XYZ", 800}); }},
        // un ensayo, y la cámara entra en REC
        {"ensayo_sdi", [](V& v, M&) { v.Haz("ensayo"); }, -1, -1, -1, -1, -1, .8, [&](V&, M& m) { pr.Di(m.ensayo && m.cams[2].rec, "un ensayo con una cámara por SDI"); SimulaCamara("sim:1", {1, true, "C_0007C020_261226_101112_a1XYZ", 800}); }},
        {"ensayo_rec", [](V&, M&) {}, -1, -1, -1, -1, -1, 1, [&](V&, M& m) {
             pr.Di(!m.ensayo && m.cams[2].rec && !m.cams[0].rec && !m.cams[1].rec, "si la cámara graba, el ensayo se cierra solo y empieza su toma");
             SimulaCamara("sim:1", {1, false, "C_0007C021_261226_101112_a1XYZ", 800});
         }},
        {"ensayo_rec_fin", [](V&, M&) {}, -1, -1, -1, -1, -1, .6, [&](V&, M& m) {
             acaba(m);
             const Clip *a = m.pr.Busca("C_0007C020_261226_101112_a1XYZ"), *e = nullptr;
             for (const auto& x : m.pr.clips) if (!e && x.ensayo && x.Cam() == 'C') e = &x;
             pr.Di(a && !a->sinVideo && !a->ensayo && e && !e->sinVideo && e->Dur() > 2.5, "los dos clips tienen su imagen, y el ensayo empieza unos segundos antes: " + (e ? N(e->Dur()) : std::string("no está")) + " s");
             m.armado = false;
             SimulaCamara("sim:1", {});
         }},
        // ---- LUT de calibración, solo en su salida
        {"110_calibracion", [&](V&, M& m) {
             const std::string f = prueba + "/Del revés.cube";
             std::string t = "LUT_3D_SIZE 2\n", n, e;
             for (int i = 0; i < 8; ++i) t += std::string(i & 1 ? "0 " : "1 ") + (i & 2 ? "0 " : "1 ") + (i & 4 ? "0\n" : "1\n");
             EscribeSeguro(f, t);
             pr.Di(m.CargaCalibracion(f, n, e) && n == "Del revés" && m.Calibraciones() == std::vector<std::string>({"Del revés"}), "se carga un LUT de calibración: " + n + e);
             Salida& s = m.AnadeSalida();
             s.toma = "sim:3"; s.layout = "Sin menú"; s.lut = n;
         }, -1, -1, -1, -1, -1, 3, [&](V&, M& m) {
             const SalidaSimulada a = UltimoCuadro("sim:2"), b = UltimoCuadro("sim:3");
             int peor = 0;
             if (a.w == 1920 && b.w == 1920) for (int x = 20; x < 1900; x += 97) peor = std::max(peor, std::abs(1004 - Y210(a.datos, a.fila, x, 500) - Y210(b.datos, b.fila, x, 500)));
             pr.Di(a.w && b.w && peor <= 2, "se aplica en esa salida y en la otra no: " + std::to_string(peor) + " sobre 1023 de error");
             const std::string t = m.TextoMontaje();
             m.LeeMontaje(t);
             pr.Di(m.salidas[1].lut == "Del revés" && m.TextoMontaje() == t, "y se guarda");
         }},
        // ---- el montaje en un archivo
        {"montaje_archivo", [](V&, M&) {}, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             m.cams[1].ap = {{"cam", "10.0.0.7", "dit", "secreta"}};
             m.cams[1].ap[0].huella = "HUELLA";
             m.router.marca = "vh"; m.router.ip = "10.0.0.9"; m.router.clave = "otra secreta";
             m.sonyAceptado = "26/12/2026";
             m.mesas.bolas = 1.7;
             const std::string t = m.TextoCompartir();
             pr.Di(t.find("secreta") == std::string::npos && t.find("HUELLA") == std::string::npos && t.find("26/12/2026") == std::string::npos && t.find("10.0.0.7") != std::string::npos, "el archivo del montaje no lleva contraseñas, huellas ni las condiciones de Sony");
             const size_t salidas = m.salidas.size(), layouts = m.cfg.layouts.size(), clips = m.pr.clips.size();
             m.QuitaSalida(1);
             m.QuitaCamara('C');
             m.cfg.layouts.pop_back();
             m.mesas.bolas = 1;
             m.PonLetra(m.cams[0], 'E');
             std::string e;
             pr.Di(m.LeeCompartido(t, e) && m.salidas.size() == salidas && m.cams.size() == 3 && m.cfg.layouts.size() == layouts && m.mesas.bolas == 1.7 && m.cams[0].L() == 'D' && m.pr.clips.size() == clips, "al cargarlo vuelven cámaras, salidas, layouts y mesas, y los clips no se tocan" + (e.empty() ? "" : ": " + e));
             pr.Di(m.cams[1].ap.size() == 1 && m.cams[1].ap[0].clave == "secreta" && m.router.clave == "otra secreta" && m.sonyAceptado == "26/12/2026", "y las contraseñas de este ordenador se quedan");
             pr.Di(!m.LeeCompartido("hola", e) && !e.empty(), "un archivo que no es un montaje no cambia nada: " + e);
             m.cams[1].ap.clear(); m.router = ConfigRouter(); m.sonyAceptado.clear(); m.mesas = ConfigMesas(); m.aviso.clear(); m.error.clear();
             m.QuitaSalida(1); m.QuitaCamara('C'); m.cfg.layouts.pop_back();
             m.salidas[0].toma.clear(); m.salidas[0].directo = false; m.salidas[0].reinicia = true; m.salidas[0].layout = m.cfg.layouts[0].name;
         }},
        // ---- las teclas valen donde ha sido el último clic
        {"ultimo_capa", [](V& v, M& m) { v.meta = 0; v.layout = 0; v.capa = -1; v.cam = 'B'; v.sel = {"A012C006"}; m.cfg.layouts[0] = LayoutsDeFabrica()[0]; m.CargaRef('1', "A012C002"); m.CargaRef('2', "A012C003"); }, 660, 770, 0, -1, -1, .2, [&](V& v, M&) {
             pr.Di(v.ultimo == V::EnCapas && v.capa >= 0 && v.cam == 'A', "un clic en una capa elige también su cámara");
             Pulsa(ImGuiKey_Delete);
         }},
        {"111_ultimo_supr", [](V&, M&) {}, -1, -1, -1, -1, -1, .2, [&](V& v, M& m) { pr.Di(m.cfg.layouts[0].layers.size() == 1 && v.borrando.empty() && v.sel.size() == 1, "Supr borra la capa, y no pregunta por el clip elegido en la biblioteca"); m.cfg.layouts[0] = LayoutsDeFabrica()[0]; }},
        {"ultimo_clip", [](V&, M&) {}, 420, 217, 0, -1, -1, .2, [&](V& v, M&) { pr.Di(v.ultimo == V::EnBiblioteca && v.sel == std::vector<std::string>({"A012C006"}), "un clic en un clip"); v.capa = 0; Pulsa(ImGuiKey_Delete); }},
        {"ultimo_clip_supr", [](V&, M&) {}, -1, -1, -1, -1, -1, .2, [&](V& v, M& m) { pr.Di(v.borrando == std::vector<std::string>({"A012C006"}) && m.cfg.layouts[0].layers.size() == 2, "y Supr pregunta por él, y deja la capa"); Pulsa(ImGuiKey_Escape); }},
        {"ultimo_ref", [](V&, M&) {}, 390, 960, 0, -1, -1, .2, [&](V& v, M&) { pr.Di(v.ultimo == V::EnReferencias && v.refSel.size() == 1, "un clic en una referencia: " + v.refSel); Pulsa(ImGuiKey_A, ImGuiMod_Ctrl); }},
        {"112_refs_todas", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             pr.Di(v.refSel.size() == 2 && v.sel.size() == 1, "Ctrl+A elige todas las referencias, no los clips");
             m.portapapeles = m.pr.looks[0]; m.portapapeles.nodos[1].g.exp = .77; m.hayPortapapeles = true;
             const Look era = m.pr.Busca("A012C002")->look;
             Pulsa(ImGuiKey_V, ImGuiMod_Ctrl);
             antesDeCargar = era;
         }},
        {"113_refs_menu", [](V& v, M&) { v.AbreMenu("refs", "1"); }, 700, 62, -1, -1, -1, .3, [&](V& v, M& m) {
             pr.Di(IgualLook(m.pr.Busca("A012C002")->look, antesDeCargar) && m.LookDeClip("A012C002").nodos[1].g.exp == .77 && m.LookDeClip("A012C003").nodos[1].g.exp == .77, "pegar un look en las referencias no lo pasa a la biblioteca hasta que se guarda");
             m.borrador.clear();
             v.LayoutCon(v.refSel);
             pr.Di(m.cfg.layouts.back().layers.size() == 2 && m.cfg.layouts.back().name == "Ref 1 + 2", "un layout con ellas: " + m.cfg.layouts.back().name);
             Pulsa(ImGuiKey_Escape);
         }},
        {"114_layout_refs", [](V&, M&) {}, -1, -1, -1, -1, -1, .8, [&](V& v, M& m) { m.cfg.layouts.pop_back(); v.layout = 0; v.capa = -1; }},
        {"ultimo_ref_supr", [](V&, M&) {}, 390, 960, 0, -1, -1, .2, [&](V&, M&) { Pulsa(ImGuiKey_A, ImGuiMod_Ctrl); }},
        {"ultimo_ref_supr_2", [](V&, M&) { Pulsa(ImGuiKey_Delete); }, -1, -1, -1, -1, -1, .2, [&](V& v, M& m) { pr.Di(m.refs.empty() && v.borrando.empty() && m.pr.Busca("A012C002"), "Supr quita las referencias, y sus clips siguen en la biblioteca"); }},
        // ---- comparar un clip con lo que se está viendo
        {"115_comparar", [&](V& v, M& m) { m.aviso.clear(); v.Compara('A', "A012C002"); }, -1, -1, -1, -1, -1, .8, [&](V& v, M& m) {
             pr.Di(m.refs.size() == 1 && m.cams[0].con == '1' && v.Comparando(m.cams[0]) && m.aviso.empty(), "«Comparar con» carga el clip de referencia y pone la cortinilla en esa cámara, sin avisos");
             v.Compara('A', "A012C003");
             pr.Di(m.refs.size() == 2 && m.cams[0].con == '2', "con otro clip, otra referencia");
             m.cams[0].cortina = false; m.cams[0].con = 0;
             while (!m.refs.empty()) m.QuitaRef(m.refs[0].id);
         }},
        // ---- desplegables
        {"menu_clip_raton", [](V& v, M&) { v.sel = {"A012C006"}; }, 700, 62, -1, -1, -1, .2},
        {"116_menu_clip", [](V& v, M&) { v.AbreMenu("clip", "A012C006"); }},
        {"117_menu_clip_look", [](V&, M&) {}, 760, 221, -1, -1, -1, .8},
        {"menu_clip_fuera", [](V&, M&) { Pulsa(ImGuiKey_Escape); }, -1, -1, -1, -1, -1, .2, [&](V&, M&) { Pulsa(ImGuiKey_Escape); }},
        // ---- varios grupos a la vez
        {"118_grupos", [](V& v, M&) { v.sel.clear(); v.foco = "g1\x1f" "2"; v.focoMas = {"g1\x1f" "3\x1f" "41"}; }, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             const size_t a = m.pr.DeRuta(v.foco).size(), b = m.pr.DeRuta(v.focoMas[0]).size();
             pr.Di(a && b && v.Visibles() == a + b, "con varios grupos elegidos se ven los clips de todos: " + std::to_string(a) + " y " + std::to_string(b));
             Filas f("sesion");
             v.PonSesion(f);
             v.focoMas.clear(); v.meta = 1;
             v.LeeSesion(LeeFilas(f.Fin()), false);
             pr.Di(v.focoMas.size() == 1 && v.meta == 0, "y se recuerda al volver a abrir");
             v.focoMas.clear(); v.foco = "g1\x1f" "3\x1f" "42";
         }},
        // ---- un nodo suelto en Looks
        {"119_sueltos", [&](V& v, M& m) {
             Look l = m.pr.looks[0];
             const int i = AnadeNodo(l, Nodo::Hue);
             l.nodos[i].c["hs"] = {0, .3, .5, 0};
             m.cams[0].look = m.cams[0].enviado = m.pr.looks[0];
             pr.Di(m.GuardaSuelto(l, i) && m.pr.sueltos.size() == 1, "un nodo se guarda suelto en Looks: " + (m.pr.sueltos.empty() ? "" : m.pr.sueltos[0].nombre));
             v.cam = 'A'; v.izq = 1;
             int d = -1;
             const std::string q = m.PonSuelto(m.cams[0], 0, &d);
             pr.Di(d >= 0 && m.cams[0].look.nodos.size() == m.pr.looks[0].nodos.size() + 1 && m.cams[0].look.nodos[d].c["hs"] == l.nodos[i].c["hs"], "y se añade a un look sin cambiar lo demás: " + q);
             pr.Di(m.PonSuelto(m.cams[0], 0, &d).find("ya estaba") != std::string::npos, "dos veces, no");
             Proyecto p2;
             pr.Di(LeeProyecto(TextoProyecto(m.pr), p2) && p2.sueltos.size() == 1 && IgualNodo(p2.sueltos[0].n.n, m.pr.sueltos[0].n.n), "y se guarda con el proyecto");
         }, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) { v.izq = 0; m.pr.sueltos.clear(); m.cams[0].look = m.cams[0].enviado = m.pr.looks[0]; v.nodo = -1; }},
        // ---- los botones A y B de la mesa, y qué mueve cada aro
        {"120_mesa_ab", [&](V& v, M& m) {
             v.cam = 'A'; v.nodo = -1;
             ConfigMesas& c = m.mesas;
             c = ConfigMesas();
             pr.Di(!c.boton[0].que && !c.boton[1].que, "A y B vienen sin uso");
             c.boton[0] = {1, false, ""};
             c.capa[1][0].aro = 0; c.capa[1][1].aro = 0; c.capa[1][2].aro = 0; c.capa[1][0].bola = 0;
             v.PulsaMesa(0, true);
             pr.Di(v.CapaMesa() == 1 && v.AvisoMesa() == "con A", "«Botón»: mientras se aprieta, los aros cambian, y arriba lo dice");
         }, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             v.PulsaMesa(0, false);
             pr.Di(v.CapaMesa() == 0 && v.AvisoMesa().empty(), "al soltarlo, vuelven");
             m.mesas.boton[1] = {1, true, ""};
             v.PulsaMesa(1, true); v.PulsaMesa(1, false);
             const bool puesto = v.CapaMesa() == 2;
             v.PulsaMesa(1, true); v.PulsaMesa(1, false);
             pr.Di(puesto && v.CapaMesa() == 0, "«Interruptor»: una pulsación lo pone y otra lo quita");
             m.mesas.boton[1] = {2, true, "limpio"};
             v.PulsaMesa(1, true); v.PulsaMesa(1, false);
             const int vi = m.cams[0].vista;
             v.PulsaMesa(1, true); v.PulsaMesa(1, false);
             pr.Di(vi == 2 && m.cams[0].vista == 0, "también con una acción, como ver limpio");
             m.mesas = ConfigMesas();
             v.pantalla = V::Ajustes; v.ajuste = "tangent"; m.mesas.boton[0] = {1, true, ""}; v.capaMesaEd = 1;
         }},
        {"121_ajustes_mesa", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V& v, M&) { v.ajuste = "grabacion"; }},
        {"122_ajustes_grabacion", [](V&, M&) {}, -1, -1, -1, -1, -1, .3, [&](V& v, M& m) {
             v.pantalla = V::Principal; m.mesas = ConfigMesas(); v.capaMesaEd = 0;
             m.PonLetra(m.cams[0], 'A');
             std::vector<std::string> fuera;
             for (size_t i = 0; i < m.pr.clips.size(); ++i) { const std::string& x = m.pr.clips[i].id; if (x.compare(0, 2, "D_") == 0 || x.compare(0, 6, "B_0009") == 0 || x.compare(0, 6, "C_0007") == 0 || m.pr.clips[i].ensayo) fuera.push_back(x); }
             m.Elimina(fuera, false);
             pr.Di(m.pr.clips.size() == conClips, "y se queda todo como estaba: " + std::to_string(m.pr.clips.size()) + " clips");
             m.aviso.clear(); m.error.clear();
         }},
        // proyectos, cada uno en su carpeta
        {"58_proyecto_nuevo", [&](V& v, M& m) { v.pantalla = V::Proyectos; m.aviso.clear(); conClips = m.pr.clips.size(); m.pide = {PideProyecto::Crear, "Anuncio: coche / prueba", true}; }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             const std::string d = plat::DocumentsPath() + "/Project X/Anuncio coche prueba";
             pr.Di(m.errorProyecto.empty() && carpeta::Abierta() == d && carpeta::Existe(d + "/proyecto.txt") && carpeta::EsCarpeta(d + "/Importar"), "un proyecto nuevo se crea en su carpeta" + (m.errorProyecto.empty() ? std::string() : ": " + m.errorProyecto));
             pr.Di(m.pr.clips.empty() && m.pr.nombre == "Anuncio: coche / prueba" && m.pr.claqueta["prod"] == "Productora de prueba" && !m.pr.looks.empty(), "sin clips, con los looks y la ficha del anterior");
             pr.Di(m.proyectos.size() == 1 && m.proyectos[0].abierto, "y sale en la lista");
         }},
        {"proyecto_otra_vez", [](V& v, M& m) { v.pantalla = V::Principal; m.pide = {PideProyecto::Crear, "Anuncio: coche / prueba", true}; }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) { pr.Di(!m.errorProyecto.empty() && m.pr.clips.empty(), "con el mismo nombre no se pisa: " + m.errorProyecto); }},
        {"59_proyecto_vuelve", [&](V&, M& m) { std::string d = plat::ConfigPath(""); d.pop_back(); m.pide = {PideProyecto::Abrir, d}; }, -1, -1, -1, -1, -1, .5, [&](V&, M& m) {
             pr.Di(m.errorProyecto.empty() && m.pr.clips.size() == conClips, "al abrir el de antes vuelven sus " + std::to_string(conClips) + " clips" + (m.errorProyecto.empty() ? std::string() : ": " + m.errorProyecto));
         }},
    };
    const int nEsc = (int)esc.size();
    int escena = -1, cuadro = 0;
    std::map<std::string, ImVec2> donde;
    if (test) ventana.donde = &donde;
    ImVec2 raton(-FLT_MAX, -FLT_MAX);  // el de la autoprueba: con la ventana delante, el sistema manda también el de verdad
    auto mueve = [&](float x, float y) { raton = ImVec2(x, y); io.AddMousePosEvent(x, y); };
    auto tEsc = std::chrono::steady_clock::now();
    if (test) plat::SetWindowSize(1920, 1080);
    const auto t0 = std::chrono::steady_clock::now();
    long cuadros = 0;
    while (plat::PumpEvents() && !ventana.salir) {
        const float d = plat::TakeDpiChange();
        if (d > 0) { ui::S = d; ui::Estilo(); }
        std::vector<std::string> sueltos;
        float x = 0, y = 0;
        std::string foto;
        if (test) {
            if (cuadro == 0) {
                do ++escena; while (escena < nEsc && !solo.empty() && solo.find("," + std::string(esc[escena].nombre) + ",") == std::string::npos);
                if (escena >= nEsc) break;
                tEsc = std::chrono::steady_clock::now();
                esc[escena].pon(ventana, motor);
            }
            // Unos cuadros para que todo se coloque; la grabación y las salidas necesitan que pase el tiempo
            const Escena& es = esc[escena];
            if (es.x >= 0) {
                if (cuadro == 1) mueve(es.campo ? donde[es.campo].x : es.x * ui::S, es.campo ? donde[es.campo].y : es.y * ui::S);
                if (cuadro == 3 && es.boton >= 0) io.AddMouseButtonEvent(es.boton, true);
                if (cuadro == 4 && es.x2 >= 0) mueve((es.x + es.x2) / 2 * ui::S, (es.y + es.y2) / 2 * ui::S);
                if (cuadro == 5 && es.x2 >= 0) mueve(es.x2 * ui::S, es.y2 * ui::S);
                if (cuadro == 7 && es.boton >= 0 && !es.aguanta) io.AddMouseButtonEvent(es.boton, false);
                if (es.boton < 0) std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
            if (++cuadro >= 14 && std::chrono::duration<double>(std::chrono::steady_clock::now() - tEsc).count() >= es.segundos + (es.listo && !es.listo(ventana, motor) ? es.espera : 0)) { foto = prueba + "/" + es.nombre + ".ppm"; cuadro = 0; }
        }
        if (!cierre.empty()) {
            Trajina(motor, (int)++cuadros);
            guardado.Cuadro();
            if (FILE* f = plat::OpenFile(cierre + "/visto.txt", "wb")) { fprintf(f, "%ld", cuadros - 1); fclose(f); }  // hasta el anterior tiene que estar
        } else if (!test) {
            plat::MainWindowSitio(ventana.sitio);
            guardado.Cuadro();
        } else guardado.Atiende();
        plat::AtiendeBuscador();
        conBuscador += plat::Buscando();
        motor.Cuadro();
        motor.Ventanas();
        plat::BeginFrame(motor.gpu);
        if (test && raton.x > -FLT_MAX) io.AddMousePosEvent(raton.x, raton.y);
        // Las flechas y el espacio son del playback: el teclado solo recorre los menús mientras hay uno abierto
        if (ImGui::GetCurrentContext()->OpenPopupStack.Size) io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        else io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
        vistos.clear();
        if (test) dondeUi = esc[escena].nombre;
        ImGui::NewFrame();
        if (plat::TakeDroppedFiles(sueltos, x, y)) ventana.Suelta(sueltos, x, y);
        ventana.Dibuja();
        ImGui::Render();
        plat::EndFrame(motor.gpu, foto);
        motor.FinCuadro();
        if (!foto.empty() && esc[escena].mira) esc[escena].mira(ventana, motor);
        if (cierre.empty()) ++cuadros;
    }
    int cod = 0;
    if (test) {
        fprintf(pr.f, "\n== Programa\n");
        pr.Di(escena >= nEsc, "han salido las " + std::to_string(nEsc) + " pantallas");
        std::string rep;
        for (const auto& x : repetidos) rep += "\n          " + x;
        pr.Di(repetidos.empty(), "no hay dos controles con el mismo identificador" + rep);
        pr.Di(erroresUi == 0, "la interfaz no da errores" + (erroresUi ? ": " + std::to_string(erroresUi) : std::string()));
        pr.Di(motor.hayImagen && motor.error.empty(), "la imagen pasa por la cadena de color" + (motor.error.empty() ? std::string() : ": " + motor.error));
        pr.Di(motor.pr.clips.size() == 25, "las grabaciones han creado un clip por cada cámara que grababa: " + std::to_string(motor.pr.clips.size()));
        pr.Di(motor.pr.clips[0].D("dir") == "Nombre Apellido" && motor.pr.clips[1].D("prod") == "Productora de prueba", "los clips nuevos heredan la ficha del rodaje");
        pr.Di(AjaRegistryTest(), "el registro de canales de AJA no toca los de otros programas");
        if (!video.empty()) {
            const Clip& c = motor.pr.clips[0];
            pr.Di(!c.archivo.empty() && c.out > c.in, "el clip grabado del archivo tiene su tramo: " + N(c.in) + " a " + N(c.out) + " s, TC " + c.D("tc") + " a " + c.D("tco"));
            const CaptureStatus s = motor.cams[0].vivo.cap ? motor.cams[0].vivo.cap->GetStatus() : CaptureStatus();
            pr.Di(s.signal && s.frames > 5, "el archivo hace de cámara: " + s.modeName + ", " + s.note + ", TC " + s.timecode);
        }
        const double seg = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        fprintf(pr.f, "      %ld cuadros en %.1f s\n\n%s\n", cuadros, seg, pr.mal ? "HAY FALLOS" : "TODO BIEN");
        fclose(pr.f);
        cod = pr.mal ? 1 : 0;
    }
    guardado.Cierra();
    motor.Cierra();
    plat::DestroyMainWindow();
    ImGui::DestroyContext();
    color.reset();
    comp.reset();
    return cod;
}
