// Datos del programa: looks y nodos, clips, grupos inteligentes, columnas y etiquetas. Código portable, sin interfaz.
#pragma once
#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "ColorGpu.h"
#include "Guias.h"
#include "Curvas.h"

// ---- look
struct Mandos {  // lo que se toca; el CDL sale de aquí (MandosACdl) y se guardan los dos
    double exp = 0, con = 1, temp = 0, tinte = 0;
    double gain[3] = {1, 1, 1}, lift[3] = {0, 0, 0}, gamma[3] = {1, 1, 1}, sat = 1;
    bool Cero() const;
};
enum class Nodo { Idt, Cdl, Hue, Curvas, Lut, Odt };
struct NodoColor {
    Nodo t = Nodo::Cdl;
    std::string nombre;                // CDL: su nombre. IDT, ODT y LUT: cuál es
    Mandos g;
    Curvas c;                          // sus puntos (Curvas.h): hh hs hl ls ss, o m r g b
    std::string salida;                // en qué salida va ("" = en todas)
    bool principal = false;            // sin ACES: el LUT que hace de ODT
    bool apagado = false;              // ni se ve ni se exporta, sin perder lo que lleva
    std::string copia;                 // si se ha copiado para pegarlo en otros clips: el mismo en todos los que lo llevan
    bool EsSalida() const { return t == Nodo::Odt || principal; }
    bool Fijo() const { return t == Nodo::Idt || EsSalida(); }
    bool Apagado() const { return apagado && !Fijo(); }
};
enum class Pipe { Aces2, Aces13, Log };
struct Look {
    Pipe p = Pipe::Aces2;
    bool cdlEnAces = true;             // en qué espacio se hizo el CDL
    bool gama = false;                 // compresión de gama de referencia de ACES 1.3, justo detrás de la IDT (en ACES 2.0 ya va en la ODT)
    std::string nombre;
    std::vector<std::string> salidas = {"s1"};
    std::vector<NodoColor> nodos;
    bool Aces() const { return p != Pipe::Log; }
    bool Comprime() const { return gama && p == Pipe::Aces13; }
};
enum class Destino { Nada, Cdl, Amf, SoloLut };  // dónde viaja cada nodo al exportar

const char* PipeNombre(Pipe p);
NodoColor NodoNuevo(Nodo t, const std::string& nombre = "");
std::vector<int> Secuencia(const Look& l, const std::string& sal);               // índices de los nodos de una salida
std::vector<Destino> Destinos(const Look& l, const std::string& sal);
Cdl MandosACdl(const Mandos& g, bool aces);
Cdl Une(const Cdl& a, const Cdl& b);                                            // a y después b
Cdl CdlDelClip(const Look& l, const std::string& sal);                          // el CDL que se exporta
int NumCdls(const Look& l);                                                     // 1, o uno por salida si no coinciden
const NodoColor* NodoDeSalida(const Look& l, const std::string& sal);
std::string SalidaCorta(const NodoColor* n);                                    // "SDR · Rec 709"
Look Ordena(const Look& l, const std::string& sal);
void PonPipeline(Look& l, Pipe p);
int AnadeNodo(Look& l, Nodo t);                                                 // devuelve dónde ha quedado
int MueveNodo(Look& l, const std::string& sal, int de, int a);
int NodoEnSalida(Look& l, int nodo, const std::string& sal, const std::string& activa);
std::string AnadeSalida(Look& l);
void QuitaSalida(Look& l, const std::string& sal);
void ResetColor(Look& l);
std::string NombreNodo(const NodoColor& n);
bool IgualNodo(const NodoColor& a, const NodoColor& b);                         // si hacen lo mismo
// Copiar un nodo suelto y pegarlo en otros looks: se añade a lo que ya llevan, sin tocar lo demás
struct NodoCopiado {
    NodoColor n;
    bool hay = false, despues = false, enCdl = false, aces = true;              // detrás de la ODT; entre los que se unen en el CDL
    std::string clase;                                                          // "SDR" o "HDR" si iba solo en esa salida
};
enum class Pegado { Puesto, Estaba, SinSalida };
NodoCopiado CopiaNodo(Look& l, int i);                                          // marca el de 'l', para reconocerlo después
Pegado PegaNodo(Look& l, const NodoCopiado& c, int* donde = nullptr);
int NodoCopia(const Look& l, const std::string& copia);                         // dónde está, o −1
bool IgualLook(const Look& a, const Look& b);                                   // si se ven y se exportan igual
bool TieneCurvasOLut(const Look& l);                                            // no cabe entero en un CDL
// Cámaras enlazadas: lo que ha cambiado de 'antes' a 'ahora', llevado a otro look. Los mandos se mueven lo mismo, así que cada cámara
// conserva su diferencia; volver un mando a cero o elegir una curva, un LUT o una ODT, igual en las dos. Cada una sigue con su IDT.
Look Traslada(const Look& antes, const Look& ahora, const Look& otro, bool& entero);
Look ConSuIdt(Look l, const Look& de);                                          // 'l' con la IDT de 'de'
// Pasos de la GPU para una salida. vista: 0 con look, 1 sin CDL, 2 limpio. lut(nombre) da el LUT cargado (-1 = no está).
template <class F> std::vector<PasoColor> PasosDe(const Look& l, const std::string& sal, int vista, F lut);

extern const std::vector<std::string> kIdt, kOdt2, kOdt1;
extern const char* kLutArri;

// Las tres ruedas, como lift, gamma y gain o como offset, power y slope: son los mismos mandos vistos de otra manera
struct Rueda { const char* n; double min, max, cero, z; };                      // z: cuánto se mueve la bola con el color
const Rueda& RuedaDe(bool sop, int i);
void Ruedas(const Mandos& g, bool sop, double v[3][3]);                         // [rueda][canal]
void PonRuedas(Mandos& g, bool sop, const double v[3][3]);
double AnguloCanal(int canal);                                                  // hacia dónde tira la bola, como en las ruedas de DaVinci: rojo arriba, un poco a la izquierda
void MueveBola(double v[3], const Rueda& r, double dx, double dy);              // reparte entre canales sin mover la media
void PosBola(const double v[3], const Rueda& r, double& x, double& y);          // ±1: el borde
// Lo que se mueve desde una mesa. De 0 a 17, las ruedas (rueda × 6 + parte); después, los ajustes
enum Mando { MBolaX, MBolaY, MAro, MRojo, MVerde, MAzul, MExp = 18, MCon, MTemp, MTinte, MSat, kMandos };
void MueveMando(Mandos& g, int que, double cuanto, bool sop);
double ValorMando(const Mandos& g, int que, bool sop, bool& cero);
void CeroMando(Mandos& g, int que, bool sop);

extern const std::vector<std::string> kAros, kBolas;                            // lo que puede mover cada uno: 0, nada
int MandoDeAro(int aro);                                                        // −1: nada, o algo que no es del color (kAroCortina, kAroCuadro)
int MandoDeBola(int bola, bool vertical);
constexpr int kAroCortina = 9, kAroCuadro = 10;
struct ConfigMesas {                                                            // del ordenador, no del proyecto
    double bolas = 1, aros = 1;                                                 // sensibilidad
    bool sop = false;
    // Los tres aros y las tres bolas de la mesa, y qué hacen sus botones A y B. Un botón puede cambiar lo que mueven aros y bolas
    struct Boton { int que = 0; bool interruptor = true; std::string accion; } boton[2];  // que: 0 sin uso, 1 cambia aros y bolas, 2 una acción; interruptor: una pulsación lo pone y otra lo quita
    struct Sitio { int aro = 0, bola = 0; };                                    // de kAros y kBolas
    Sitio capa[3][3] = {{{1, 1}, {2, 2}, {3, 3}}, {{4, 4}, {5, 0}, {6, 0}}, {}};  // normal, con A y con B
    std::map<std::string, std::string> atajos;                                  // los de teclado que se han cambiado: acción → teclas; vacío, ninguna
};

// ---- clips
struct Campo { const char* id; const char* nombre; bool editable; };
extern const std::vector<Campo> kCampos;
extern const std::vector<std::string> kVistaCamara;  // columnas de fábrica de la vista «Cámara»
extern const std::vector<std::string> kPuestos;  // campos del equipo técnico
const Campo* BuscaCampo(const std::string& id);

struct Marca { double t = 0; int et = -1; };  // segundos desde el principio del clip, y qué etiqueta del proyecto lleva (−1, ninguna)
struct Zona {                                 // la parte de la señal sin el menú de la cámara, de 0 a 1
    float x = 0, y = 0, w = 1, h = 1;
    bool Hay() const { return x > 0 || y > 0 || w < 1 || h < 1; }
};

struct Clip {
    std::string id;                          // identificador: no cambia nunca. Suele ser el nombre con el que se grabó
    std::string nombre;                      // el clipname, si no es 'id': se cambió después, o ya había otro igual
    std::map<std::string, std::string> d;    // datos por campo ("sc", "sh", "tk", "cam"...)
    Look look;
    bool falso = false, bandera = false, modificado = false;
    int etiqueta = -1;
    int fpsTc = 25;                          // base del timecode
    // Señal simulada: de dónde sale la imagen
    std::string archivo;
    bool sinVideo = false;                   // de una toma SDI, sin su imagen: no se grabó, o aún se está cerrando
    bool full = false;                       // la señal grabada iba en rango Full
    double in = 0, out = 0;                  // su tramo de 'archivo', en segundos
    bool propio = false;                     // 'archivo' lo ha grabado el programa (no es un vídeo que hace de cámara)
    // Playback, en segundos desde el principio del clip
    double desde = -1, hasta = -1;           // in y out (−1: sin poner)
    std::vector<Marca> marcas;
    Zona zona;                               // la de su cámara cuando se grabó
    bool ensayo = false;                     // grabado a mano sin que grabara la cámara: no hay original
    std::string grab;                        // el trigger con el que se grabó: junta los de todas las cámaras
    double grabEn = 0;                       // cuánto después del principio de esa grabación empezó este, si las cámaras no arrancaron a la vez
    double grabSeg = 0;                      // y cuánto duró de verdad (0: no se sabe)
    std::string enlace;                      // puesto a mano; "-" = que vaya solo
    double Dur() const;
    int mini = -1, miniW = 160;              // miniatura en la GPU (sin look) y su ancho
    std::string miniDe;                      // de dónde sale: "carta", su archivo en Miniaturas/ o nada
    const std::string& Nombre() const { return nombre.empty() ? id : nombre; }
    char Cam() const { const auto i = d.find("cam"); return i != d.end() && i->second.size() == 1 ? i->second[0] : Nombre().empty() ? 'A' : Nombre()[0]; }  // la letra de su cámara
    std::string D(const std::string& k) const { auto i = d.find(k); return i == d.end() ? std::string() : i->second; }
};

struct NodoSuelto { std::string nombre; NodoCopiado n; };  // en Looks: se añade a cualquier look sin cambiar lo demás

struct Etiqueta { unsigned color; std::string nombre, davinci; };  // 'davinci' manda: el color es el de esa etiqueta allí
extern const std::vector<std::pair<std::string, unsigned>> kColoresDaVinci;  // y Red, que no sale en su menú
unsigned ColorDaVinci(const std::string& n);

struct Filtro { std::string campo = "look"; int op = 0; std::string valor; };  // op: es, no es, contiene
struct Grupo { std::string id, nombre; std::vector<std::string> niveles; Filtro f; };
struct ReglaCorta { int escena = 0, toma = 0; };  // 0 poner «-», 1 vacío, 2 como estaba

// ---- lo que llega: un CDL, y de qué clip es (Importar.h)
struct ColorLeido {
    std::string archivo;                  // de qué archivo sale, con su ruta
    std::vector<std::string> nombres;     // cómo se llama el clip, por orden de confianza y sin extensión
    std::string rollo, tc;                // si los trae: "A012" y el timecode de entrada
    Cdl cdl;
    bool amf = false;                     // un AMF dice todo lo demás; los otros, solo el CDL
    Pipe pipe = Pipe::Aces2;
    std::string idt, odt;                 // AMF: con nuestros nombres; vacíos si no se conocen
    std::vector<std::string> clf;         // AMF: sus CLF, detrás del CDL
    bool gama = false;                    // AMF: lleva la compresión de gama de ACES 1.3
    std::string nota;                     // lo que no se ha podido llevar
    std::string Nombre() const { return nombres.empty() ? std::string() : nombres[0]; }
};
struct Llegado {
    enum { Aplicado, Revisar, Fuera };    // Fuera: descartado o deshecho
    ColorLeido c;
    std::string clip, por, estado;        // a qué clip va, por qué se sabe y qué ha pasado
    int que = Revisar;
    std::vector<std::string> posibles;    // los clips que encajan
    Look antes;                           // para deshacerlo
    bool eraMod = false;
};

struct Proyecto {
    std::string nombre, carpeta;
    std::vector<Clip> clips;
    std::vector<Look> looks;
    std::vector<Grupo> grupos;
    std::vector<Etiqueta> etiquetas;
    std::map<std::string, std::vector<std::string>> vistas;
    int cortoSeg = 3, cortoEs = 0;           // 0 clip falso, 1 claqueta de una serie
    ReglaCorta reglaFalso{0, 0}, reglaClaqueta{2, 2};
    int codec = 3;                           // imagen de las tomas SDI: 0 no se graba; 1 a 4, ProRes Proxy, LT, 422 y HQ
    std::string grabarEn;                    // dónde, si no es en «Clips»
    int alParar = 0;                         // al dejar de grabar: 0 seguir en directo, 1 pasar a playback
    int menuPlay = 0;                        // el menú de la cámara en playback: 0 igual que en directo, 1 siempre sin él, 2 siempre con él
    int menuFotos = 0;                       // y en capturas, miniaturas e imágenes exportadas: 0 sin él, 1 con él
    std::vector<NodoSuelto> sueltos;
    std::map<std::string, std::string> claqueta;  // d, sc, sh, tk, loc, ie, dn... y la ficha del rodaje: lo hereda cada clip nuevo
    std::vector<std::string> equipo = {"dir", "dop", "foq", "dit"};  // puestos que se ven en la ficha, en orden
    std::map<std::string, std::string> luts; // los LUT cargados: nombre y archivo en LUT/
    std::string logo;                        // imagen para los informes
    std::vector<Llegado> llegados;           // CDL y AMF que han llegado, los últimos primero
    std::map<std::string, std::string> leidos;  // archivos de la carpeta vigilada ya mirados que siguen ahí: tamaño y fecha
    std::string vigila;                      // la carpeta vigilada, si no es «Importar»
    std::string ocf, ocfSub = "01_OCF";      // AMF · DaVinci workflow: dónde están los originales, y en qué subcarpeta
    int ocfHdr = 0;                          // si un look tiene SDR y HDR, cuál se copia
    std::map<std::string, std::string> amfCopiados;  // junto a los originales: ruta y clip
    Guias guias = GuiasDeFabrica();          // las de encuadre: cada capa dice si las enseña
    int alCargar = 0;                        // qué se hace con lo ya cargado: 0 pasarlo a «Hechos», 1 borrarlo, 2 dejarlo
    std::vector<std::string> CamposFicha() const;  // los que se rellenan una vez para todo el rodaje
    int FaltaFicha() const;                  // clips a los que les falta algún dato de la ficha
    void PonFicha();                         // rellena solo lo vacío
    std::string TextoFicha() const;          // para guardarla y recuperarla
    void LeeFicha(const std::string& t);
    Clip* Busca(const std::string& id);
    const Clip* Busca(const std::string& id) const { return const_cast<Proyecto*>(this)->Busca(id); }
    std::string NombreDe(const std::string& id) const { const Clip* c = Busca(id); return c ? c->Nombre() : id; }  // el clipname
    std::string IdLibre(const std::string& nombre) const;               // para un clip nuevo con ese nombre
    // Clipname, reel o clip escritos a mano; los tres van juntos. False si no vale
    bool PonNombre(Clip& c, const std::string& campo, const std::string& texto) const;
    std::string Valor(const Clip& c, const std::string& campo) const;   // lo que se ve en la tabla y en los grupos
    bool Cumple(const Clip& c, const Filtro& f) const;
    std::vector<int> DeRuta(const std::string& ruta) const;             // "g1/3/42" -> clips
    std::string NombreRuta(const std::string& ruta) const;
    const Grupo* GrupoDe(const std::string& ruta) const;
    // Los que se reproducen con ese clip, uno por cámara y él el primero: enlazados a mano, por el mismo trigger o por timecode
    enum Enlace { Solo, AMano, Trigger, Timecode };
    std::vector<std::string> Juntos(const std::string& clip, Enlace* como = nullptr) const;
    std::string Une(const std::vector<std::string>& ids);               // enlaza; devuelve por qué no, si no se puede
    void Separa(const std::vector<std::string>& ids);
};
std::string EtiquetaNivel(const std::string& campo, const std::string& valor);
bool MenorNatural(const std::string& a, const std::string& b);          // "2" antes que "10"
bool ContieneTexto(const std::string& texto, const std::string& busca); // sin mirar mayúsculas
Proyecto ProyectoDePrueba();
Proyecto ProyectoVacio();                                                // lo de fábrica, sin clips                                            // datos inventados
std::string TcMas(const std::string& tc, long fotogramas, int fps);
long TcAFotogramas(const std::string& tc, int fps);
std::string FotogramasATc(long f, int fps);
bool ParteClip(const std::string& id, std::string& rollo, int& num);      // "A012C003" o "A_0012C003_260706_…" -> "A012" y 3
struct NombrePartido { std::string reel, sep, clip, resto; };             // "A_0012", "", "C003", "_260706_…"
bool ParteNombre(const std::string& n, NombrePartido& p);
std::string ReelMas(const std::string& reel, int cuanto);                 // "A_0012" -> "A_0013"
std::string ClipNum(int n);                                               // 7 -> "C007"
std::string SinRaros(const std::string& s);                               // lo que no cabe en un nombre de archivo, fuera
std::string ConComa(double v, int decimales);                           // 1,05 con el signo − tipográfico

template <class F> std::vector<PasoColor> PasosDe(const Look& l, const std::string& sal, int vista, F lut) {
    std::vector<PasoColor> r;
    if (vista == 2) return r;
    const std::vector<Destino> de = Destinos(l, sal);
    Cdl junto;
    bool hay = false;
    auto suelta = [&] {
        if (hay && !junto.Neutro()) { PasoColor p; p.tipo = PasoColor::CdlP; p.cdl = junto; p.recorta = !l.Aces(); r.push_back(p); }
        junto = Cdl();
        hay = false;
    };
    bool despues = false;
    for (int i : Secuencia(l, sal)) {
        const NodoColor& n = l.nodos[i];
        if (n.Apagado()) continue;
        if (n.t == Nodo::Cdl) {
            if (vista == 1) continue;
            junto = Une(junto, MandosACdl(n.g, l.Aces() && !despues));
            hay = true;
            continue;
        }
        suelta();
        PasoColor p;
        if (n.t == Nodo::Hue || n.t == Nodo::Curvas) {
            if (vista == 0 && PasoDeCurvas(n.c, n.t == Nodo::Hue, despues, p)) r.push_back(p);
            continue;
        }
        if (n.t == Nodo::Lut) {
            const int k = lut(n.nombre);
            if (k < 0) continue;
            p.tipo = PasoColor::Lut;
            p.lut = k;
        } else {
            p.tipo = PasoColor::Transforma;
            p.id = (n.t == Nodo::Idt ? "idt/" : "odt/") + n.nombre;
        }
        if (n.EsSalida()) despues = true;
        r.push_back(p);
        if (n.t == Nodo::Idt && l.Comprime()) { p.id = "lmt/gama"; r.push_back(p); }
    }
    suelta();
    return r;
}
