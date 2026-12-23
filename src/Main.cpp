// Project X: arranque, bucle principal y autoprueba (--selftest carpeta).
#include <functional>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "ColorGpu.h"
#include "Exportar.h"
#include "Guardado.h"
#include "Interfaz.h"
#include "Layouts.h"
#include "Motor.h"
#include "Platform.h"
#include "Simulada.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "nucleo/Compositor.h"
#include "nucleo/VideoIO.h"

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
    c.look.nodos[AnadeNodo(c.look, Nodo::Curvas)].c["r"] = {.1, -1.0 / 7, 0};
    c.look.nodos[1].g.gain[0] = 1.0 / 7;
    const std::string t = TextoProyecto(a);
    Proyecto b;
    p.Di(LeeProyecto(t, b) && TextoProyecto(b) == t, "un proyecto guardado y vuelto a abrir es el mismo, " + std::to_string(t.size() / 1024) + " kB");
    p.Di(b.nombre == a.nombre && b.clips[0].D("com") == c.D("com") && b.clips[0].archivo == c.archivo && b.clips[0].in == c.in && IgualLook(b.clips[0].look, c.look) && b.clips[0].look.nodos[1].g.gain[0] == 1.0 / 7, "también con tabuladores, saltos de línea, rutas y todos los decimales");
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
};
int erroresUi = 0;

// Luma y croma (códigos de 10 bits) de un píxel de una línea v210
int Y210(const std::vector<uint8_t>& d, int fila, int x, int y) {
    static const int w[6] = {0, 1, 1, 2, 3, 3}, sh[6] = {10, 0, 20, 10, 0, 20};
    uint32_t v;
    memcpy(&v, &d[(size_t)y * fila + x / 6 * 16 + w[x % 6] * 4], 4);
    return (v >> sh[x % 6]) & 1023;
}
}  // namespace

int ProjectXMain(int argc, char** argv) {
    std::string prueba, video, video2, logo, solo, cierre, revisa;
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
    if (test && solo.empty()) { PruebaDatos(pr); PruebaGuardado(pr); PruebaColor(pr, *color, paq); }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigInputTextCursorBlink = !test;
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
    static const std::vector<Escena> esc = {
        {"01_principal", [](V&, M&) {}},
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
        {"11_grabado", [](V& v, M& m) { m.pr.cortoSeg = 0; m.Graba(false); v.foco = "g1"; }},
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
        {"16_entrada", [](V& v, M&) { SenalSimulada(true); v.entradaDe = 'C'; }, -1, -1, -1, -1, -1, 1},
        {"17_montaje_guardado", [](V& v, M& m) { v.entradaDe = 0; }, -1, -1, -1, -1, -1, 0, [&](V&, M& m) {
             const std::string t = m.TextoMontaje();
             m.LeeMontaje(t);
             pr.Di(m.TextoMontaje() == t && m.cams.size() == 3 && m.salidas.size() == 2, "cámaras y salidas se guardan y se recuperan");
             std::string e;
             AppConfig c;
             pr.Di(LoadConfigTexto(TextoConfig(m.cfg), c, e) && c.layouts.size() == m.cfg.layouts.size() && c.layouts.back().name == "C reducida" && c.layouts.back().layers[0].vista == 2, "y los layouts, con lo que enseña cada capa");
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
    };
    const int nEsc = (int)esc.size();
    int escena = -1, cuadro = 0;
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
                if (cuadro == 1) io.AddMousePosEvent(es.x * ui::S, es.y * ui::S);
                if (cuadro == 3 && es.boton >= 0) io.AddMouseButtonEvent(es.boton, true);
                if (cuadro == 4 && es.x2 >= 0) io.AddMousePosEvent((es.x + es.x2) / 2 * ui::S, (es.y + es.y2) / 2 * ui::S);
                if (cuadro == 5 && es.x2 >= 0) io.AddMousePosEvent(es.x2 * ui::S, es.y2 * ui::S);
                if (cuadro == 7 && es.boton >= 0) io.AddMouseButtonEvent(es.boton, false);
                if (es.boton < 0) std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
            if (++cuadro >= 14 && std::chrono::duration<double>(std::chrono::steady_clock::now() - tEsc).count() >= es.segundos) { foto = prueba + "/" + es.nombre + ".ppm"; cuadro = 0; }
        }
        if (!cierre.empty()) {
            Trajina(motor, (int)++cuadros);
            guardado.Cuadro();
            if (FILE* f = plat::OpenFile(cierre + "/visto.txt", "wb")) { fprintf(f, "%ld", cuadros - 1); fclose(f); }  // hasta el anterior tiene que estar
        } else if (!test) {
            plat::MainWindowSitio(ventana.sitio);
            guardado.Cuadro();
        }
        motor.Cuadro();
        motor.Ventanas();
        plat::BeginFrame(motor.gpu);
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
        pr.Di(erroresUi == 0, "la interfaz no da errores" + (erroresUi ? ": " + std::to_string(erroresUi) : std::string()));
        pr.Di(motor.hayImagen && motor.error.empty(), "la imagen pasa por la cadena de color" + (motor.error.empty() ? std::string() : ": " + motor.error));
        pr.Di(motor.pr.clips.size() == 14, "la grabación simulada crea un clip por cámara");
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
