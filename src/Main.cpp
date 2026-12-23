// Project X: arranque, bucle principal y autoprueba (--selftest carpeta).
#include <functional>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "ColorGpu.h"
#include "Exportar.h"
#include "Interfaz.h"
#include "Motor.h"
#include "Platform.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "nucleo/Compositor.h"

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

// Una pantalla de la autoprueba: cómo se pone y, si acaso, un clic (en puntos del boceto; botón -1 = solo pasar por encima)
struct Escena { const char* nombre; std::function<void(Interfaz&, Motor&)> pon; float x = -1, y = -1; int boton = -1; };
int erroresUi = 0;
}  // namespace

int ProjectXMain(int argc, char** argv) {
    std::string prueba, video, video2, logo;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--selftest" && i + 1 < argc) prueba = argv[++i];
        else if (a == "--video" && i + 1 < argc) video = argv[++i];
        else if (a == "--video2" && i + 1 < argc) video2 = argv[++i];
        else if (a == "--logo" && i + 1 < argc) logo = argv[++i];
    }
    const bool test = !prueba.empty();
    Prueba pr;
    if (test) {
        plat::SetNoDialogs(true);
        plat::MakeDir(prueba);
        pr.f = plat::OpenFile(prueba + "/resultado.txt", "w");
        if (!pr.f) return 2;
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
    if (test) { PruebaDatos(pr); PruebaColor(pr, *color, paq); }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigInputTextCursorBlink = !test;
    if (test) ImGui::GetCurrentContext()->ErrorCallback = [](ImGuiContext*, void*, const char* t) { ++erroresUi; fprintf(stderr, "interfaz: %s\n", t); };
    if (!plat::CreateMainWindow(1600, 960, !test, *comp, err)) return falla(err);
    ui::S = plat::WindowDpi();
    const plat::Fonts fu = plat::SystemFonts();
    ui::normal = fu.regular.empty() ? nullptr : io.Fonts->AddFontFromFileTTF(fu.regular.c_str(), 13);
    ui::negrita = fu.bold.empty() ? nullptr : io.Fonts->AddFontFromFileTTF(fu.bold.c_str(), 13);
    if (!ui::normal) ui::normal = io.Fonts->AddFontDefault();
    if (!ui::negrita) ui::negrita = ui::normal;
    ui::Estilo();

    Motor motor;
    if (!motor.Init(*comp, *color, err)) return falla(err);
    if (!test) motor.CargaFicha();
    Interfaz ventana(motor);
    if (!video.empty() && !motor.cams[0].vivo.Abre(video)) motor.error = motor.cams[0].vivo.error;
    if (!video2.empty() && !motor.cams[1].vivo.Abre(video2)) motor.error = motor.cams[1].vivo.error;

    static const Escena esc[] = {
        {"01_principal", [](Interfaz&, Motor&) {}},
        {"02_ajustes_color", [](Interfaz& v, Motor& m) { v.modo = 1; Look l = m.cams[0].look; l.nodos[1].g.exp = .6; l.nodos[1].g.con = 1.15; l.nodos[1].g.temp = .3; m.PonLook(m.cams[0], l); v.sel = {"A012C007", "B008C007", "A012C006"}; }},
        {"03_sdr_hdr", [](Interfaz& v, Motor& m) { v.modo = 0; Look l = m.cams[0].look; AnadeNodo(l, Nodo::Hue); v.rama = AnadeSalida(l); m.PonLook(m.cams[0], l); v.nodo = (int)l.nodos.size() - 1; }},
        {"04_playback", [](Interfaz& v, Motor& m) { m.Reproduce("A012C007"); v.cam = 'A'; v.nodo = -1; Look l = m.LookDe(m.cams[0]); l.nodos[1].g.gain[0] = 1.15; m.PonLook(m.cams[0], l); }},
        {"05_sin_aces", [](Interfaz& v, Motor& m) { m.VuelveADirecto(); v.cam = 'B'; v.nodo = -1; Look l = m.cams[1].look; PonPipeline(l, Pipe::Log); m.PonLook(m.cams[1], l); m.cams[1].privado = true; }},
        {"06_exportar", [](Interfaz& v, Motor& m) { m.perdido.clear(); m.cams[1].privado = false; v.sel.clear(); for (const auto& c : m.pr.clips) v.expClips.push_back(c.id); v.expTitulo = "Rodaje"; v.op.edl = v.op.csv = true; v.op.carpeta = "Exportar"; v.exportando = true; }},
        {"07_montaje", [](Interfaz& v, Motor&) { v.exportando = false; v.pantalla = Interfaz::Montaje; }},
        {"08_proyectos", [&](Interfaz& v, Motor& m) { v.pantalla = Interfaz::Proyectos; m.pr.claqueta["prod"] = "Productora de prueba"; m.pr.claqueta["dir"] = "Nombre Apellido"; m.pr.claqueta["dit"] = "Nombre Apellido"; if (!logo.empty()) { int w = 0, h = 0; pr.Di(m.PonLogo(logo) && m.Logo(w, h) && w == 600 && h == 300, "el logo se carga de un PNG"); } }},
        {"09_ajustes", [](Interfaz& v, Motor&) { v.pantalla = Interfaz::Ajustes; v.ajuste = "etiquetas"; }},
        {"10_grabando", [](Interfaz& v, Motor& m) { v.pantalla = Interfaz::Principal; v.cam = 'A'; m.Graba(true); }},
        {"11_grabado", [](Interfaz& v, Motor& m) { m.pr.cortoSeg = 0; m.Graba(false); v.foco = "g1"; }},
        {"12_playback_grabado", [](Interfaz& v, Motor& m) { m.Reproduce(m.pr.clips[0].id); v.sel = {m.pr.clips[0].id}; }},
        {"13_metadatos", [](Interfaz& v, Motor& m) { m.VuelveADirecto(); v.centro = 2; }},
        {"14_menu_clip", [](Interfaz& v, Motor&) { v.centro = 0; v.nodo = -1; v.foco = "g1\x1f" "3\x1f" "42"; }, 640, 330, 1},
        {"15_menu_fuera", [](Interfaz&, Motor&) {}, 640, 780, 0},
        {"16_desplegable", [](Interfaz&, Motor&) {}, 1430, 172, 0},
        {"17_desplegable_fuera", [](Interfaz&, Motor&) {}, 640, 780, 0},
        {"18_tooltip", [](Interfaz&, Motor&) {}, 1320, 118, -1},
        {"19_menu_grupo", [](Interfaz&, Motor&) {}, 100, 60, 1},
        {"20_fuera", [](Interfaz&, Motor&) {}, 640, 780, 0},
        {"21_grupo", [](Interfaz&, Motor&) {}, 120, 359, 0},
    };
    const int nEsc = (int)(sizeof(esc) / sizeof(esc[0]));
    int escena = -1, cuadro = 0;
    std::mutex gpu;
    if (test) plat::SetWindowSize(1600, 960);
    const auto t0 = std::chrono::steady_clock::now();
    long cuadros = 0;
    while (plat::PumpEvents()) {
        const float d = plat::TakeDpiChange();
        if (d > 0) { ui::S = d; ui::Estilo(); }
        std::vector<std::string> sueltos;
        float x = 0, y = 0;
        std::string foto;
        if (test) {
            if (cuadro == 0) {
                if (++escena >= nEsc) break;
                esc[escena].pon(ventana, motor);
            }
            // Unos cuadros para que todo se coloque; la grabación necesita que pase el tiempo
            const int espera = std::string(esc[escena].nombre) == "10_grabando" ? 45 : 12;
            const Escena& es = esc[escena];
            if (es.x >= 0) {
                if (cuadro == 1) io.AddMousePosEvent(es.x * ui::S, es.y * ui::S);
                if (cuadro == 3 && es.boton >= 0) io.AddMouseButtonEvent(es.boton, true);
                if (cuadro == 5 && es.boton >= 0) io.AddMouseButtonEvent(es.boton, false);
                if (es.boton < 0) std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
            if (++cuadro >= espera) { foto = prueba + "/" + esc[escena].nombre + ".ppm"; cuadro = 0; }
            if (escena == 9) std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
        motor.Cuadro();
        for (int i = 0; i < plat::kExtWindows; ++i) {
            const bool quiere = i < (int)motor.monitores.size() && ventana.monitorAbierto[i];
            static bool abierta[plat::kExtWindows] = {};
            if (quiere && !abierta[i]) abierta[i] = plat::ExtWindowOpen(i, ("Monitor " + std::to_string(i + 1)).c_str());
            else if (!quiere && abierta[i]) { plat::ExtWindowClose(i); abierta[i] = false; }
            else if (abierta[i] && !plat::ExtWindowIsOpen(i)) abierta[i] = ventana.monitorAbierto[i] = false;  // cerrada con su botón
            int w = 0, h = 0;
            if (abierta[i]) plat::ExtWindowSize(i, w, h);
            if (w > 0 && h > 0) { motor.DibujaMonitor(i, w, h); plat::ExtWindowPresent(i, comp->ViewNativeTexture(), w, h); }
        }
        plat::BeginFrame(gpu);
        ImGui::NewFrame();
        if (plat::TakeDroppedFiles(sueltos, x, y)) ventana.Suelta(sueltos, x, y);
        ventana.Dibuja();
        ImGui::Render();
        plat::EndFrame(gpu, foto);
        ++cuadros;
    }
    int cod = 0;
    if (test) {
        fprintf(pr.f, "\n== Programa\n");
        pr.Di(escena >= nEsc, "han salido las " + std::to_string(nEsc) + " pantallas");
        pr.Di(erroresUi == 0, "la interfaz no da errores" + (erroresUi ? ": " + std::to_string(erroresUi) : std::string()));
        pr.Di(motor.hayImagen && motor.error.empty(), "la imagen pasa por la cadena de color" + (motor.error.empty() ? std::string() : ": " + motor.error));
        pr.Di(motor.pr.clips.size() == 14, "la grabación simulada crea un clip por cámara");
        pr.Di(motor.pr.clips[0].D("dir") == "Nombre Apellido" && motor.pr.clips[1].D("prod") == "Productora de prueba", "los clips nuevos heredan la ficha del rodaje");
        if (!video.empty()) {
            const Clip& c = motor.pr.clips[0];
            pr.Di(!c.archivo.empty() && c.out > c.in, "el clip grabado del archivo tiene su tramo: " + N(c.in) + " a " + N(c.out) + " s, TC " + c.D("tc") + " a " + c.D("tco"));
            const CaptureStatus s = motor.cams[0].vivo.cap ? motor.cams[0].vivo.cap->GetStatus() : CaptureStatus();
            pr.Di(s.signal && s.frames > 5, "el archivo hace de cámara: " + s.modeName + ", " + s.note + ", TC " + s.timecode);
        }
        motor.DibujaMonitor(0, 1280, 720);
        pr.Di(comp->ViewNativeTexture() != nullptr, "el monitor A | B se dibuja");
        const double seg = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        fprintf(pr.f, "      %ld cuadros en %.1f s\n\n%s\n", cuadros, seg, pr.mal ? "HAY FALLOS" : "TODO BIEN");
        fclose(pr.f);
        cod = pr.mal ? 1 : 0;
    }
    if (!test) motor.GuardaFicha();
    motor.Cierra();
    plat::DestroyMainWindow();
    ImGui::DestroyContext();
    color.reset();
    comp.reset();
    return cod;
}
