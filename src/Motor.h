// Cámaras, playback, grabación simulada, cadena de color y salidas. La señal de cada cámara llega de una toma de la tarjeta, de un
// archivo de vídeo que hace de SDI o de la carta de prueba. Las salidas SDI dibujan en su propio hilo, a partir de una foto
// (struct Foto) de lo que hay que enseñar: así siguen aunque la interfaz esté ocupada.
#pragma once
#include <atomic>
#include <chrono>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "CamaraRed.h"
#include "ColorGpu.h"
#include "Guardado.h"
#include "Layouts.h"
#include "Exportar.h"
#include "Grabadora.h"
#include "Modelo.h"
#include "Platform.h"
#include "Router.h"
#include "nucleo/Compositor.h"
#include "nucleo/FileInput.h"
#include "nucleo/Lut.h"
#include "nucleo/VideoIO.h"

constexpr int kMaxCams = 8, kMaxRefs = 6;
// Las capas llaman a cada imagen por su número: 0 a 7, las cámaras A a H; desde el 8, las referencias Ref 1, Ref 2… ('1', '2'…)
inline char IdDe(int n) { return n < kMaxCams ? (char)('A' + n) : (char)('1' + n - kMaxCams); }
inline int NumDe(char id) { return id >= 'A' ? id - 'A' : kMaxCams + id - '1'; }
inline char SoloDe(const std::string& layout) { return layout.size() == 2 && layout[0] == '=' ? layout[1] : 0; }  // una salida que enseña solo una cámara: «=A»
inline bool EsRef(char id) { return id >= '1' && id <= '9'; }
std::string NombreDe(char id);     // "Cámara A", "Ref 1"
char LetraDe(char id);             // la que le ha puesto el DIT a la cámara de ese hueco

struct Toma {  // una toma física de la tarjeta (o dos, según el equipo)
    std::unique_ptr<IConnector> con;
    std::string id;
    DeviceInfo info;
};

struct Senal {  // una señal abierta: la carta, un archivo o una toma
    std::string ruta;               // "" = carta de prueba; si no, el archivo o el id de la toma
    bool sdi = false;
    ICapture* cap = nullptr;
    IFilePlayer* rep = nullptr;
    std::string error;
    double reintento = 0, tCuadro = 0, sinSenal = 0, reabierta = 0;  // vigilancia de la captura
    uint64_t llamadas = 0;
    int serie = 0;                  // distinta cada vez que se abre: así no se confunde con la imagen de la anterior
    bool Abre(const std::string& r);
    bool AbreToma(Toma& t, int n);
    void Cierra();
    bool Hay() const;               // llega imagen ahora
    std::string Tc(int& fps) const;
};

struct Aparato {  // lo que cuelga de una cámara y va por red
    std::string t = "cb";           // cb, b1, b2, is, co: LUT boxes; cam: la propia cámara; hd: un monitor SmallHD
    std::string ip, usuario, clave, recibe = "SDR", manda = "Programa", sale = "Legal";
    bool suelta = false;            // la cámara, soltada a mano para que entre otro programa
    std::string huella;             // la de su SSH, para saber que es la misma
};
struct TipoAparato { const char *id, *nombre; };
const std::vector<TipoAparato>& Aparatos();

struct Camara {
    char id = 'A';                  // el hueco: con él la conocen las capas, el router y las sesiones. No cambia
    char letra = 0;                 // la que le pone el DIT, sin repetir. 0: la del hueco
    char L() const { return letra ? letra : id; }
    // cómo se llamará el próximo clip, si la cámara no lo dice
    int nombra = 0;                 // 0 con el reel y el clip, 1 con los campos que se elijan
    std::string reel;               // "A_0012"; vacío: aún sin mirar la biblioteca (MiraReel)
    int cl = 1;
    std::vector<std::string> cps = {"sc", "sh", "tk", "cam"};
    std::string sep = "_";
    std::map<std::string, std::string> mano;  // metadata escrita a mano: lo que la señal no trae
    Zona zona;                      // la imagen sin el menú de la cámara; entera, si no se ha marcado
    std::string modelo = "ALEXA 35", curva = "LogC4 · AWG4", ei = "800";
    Senal vivo, clip;
    Look look, enviado;             // el look del directo y el último enviado (modo privado)
    bool privado = false;
    bool unida = false;             // enlazada con las demás que también lo estén: el color se mueve a la vez
    int vista = 0;                  // 0 con look, 1 sin CDL, 2 limpio
    char con = 0;                   // cortinilla: la cámara o la referencia con la que se compara; se recuerda al quitarla
    bool cortina = false;
    int corte = 0;                  // 0 vertical, 1 horizontal, 2 mezcla
    double cortePos = .5;
    std::string play;               // clip en playback, "" = directo
    std::string entra = "Legal";
    std::vector<Aparato> ap;
    std::shared_ptr<CamaraRed> red; // la cámara, por red, si está en la lista
    std::string redDe, redVa;       // con qué está conectada, y con qué habría que conectarla
    double tRed = 0, tSuelta = -99;
    bool sola = false;              // solo deja entrar a un programa a la vez
    EstadoRed er;
    struct Cruce { int monitor = -1, caja = -1, tarjeta = -1; } cruce;  // en el router: el monitor del DIT, y por qué entradas le llegan la LUT box y la tarjeta
    bool mandos = false;            // se puede mover la cámara desde Color. Siempre empieza apagado
    Ojo ojo;                        // el REC comparando la imagen, cuadro a cuadro: lo aprende solo de lo que lee
    // leer en la imagen lo que la cámara escribe en ella (CuidaLector)
    bool lee = false;               // si graba y el nombre del clip
    std::vector<std::string> leeM;  // y estos campos
    struct Leido { std::string v, va; double t = -1e9, desde = -1e9; int veces = 0, fallos = 0; };  // v: lo último que vale; va: lo que se está viendo, y cuántas veces seguidas; fallos: cuántas lleva sin leerse
    std::map<std::string, Leido> leido;
    double tBusca = -1e9, tLee = -1e9;
    bool buscando = false;
    std::vector<uint8_t> ojoLee;    // el recuadro del REC en el momento de pedir que se lea: de ahí se aprende, no de lo que se vea al contestar
    double tarda = 0, busco = 0;    // lo que tarda en leerse un recuadro, y en buscarse en toda la imagen
    int ojoVe = -1, discrepa = 0;   // lo que dice la comparación, y lecturas seguidas que dicen lo contrario
    double tOjo = 0;                // desde cuándo lo dice
    bool recLeido = false;          // el REC sale de leer la palabra: llega un poco tarde
    double tRec = 0;                // cuándo ha empezado la grabación
    std::string enEspera;           // el nombre que enseñaba la imagen antes de grabar: el del clip anterior
    enum { Senal_, Imagen_, Red_ } recDe = Senal_, clipDe = Senal_;  // por dónde llegan el REC y el nombre del clip
    // grabación en curso
    bool rec = false;
    double recEn = 0;               // cuánto después de la primera cámara
    bool porTrigger = false;        // la ha arrancado ella: también la para
    bool porRed = false;            // y lo ha dicho por red, así que ha llegado algo tarde
    bool avisoRed = false;
    SignalData dato;                // lo que cuenta su señal ahora: REC, nombre del clip, EI…
    SignalData datoRec, datoVa;     // lo que contaba mientras grababa, y lo más nuevo
    double tDato = 0;
    bool pidio = false;             // ya se ha atendido este REC
    double sinDato = 0;
    std::string tcIni;
    std::string nomIni;             // el próximo, según la cámara, al empezar a grabar
    double posIni = 0;
    std::shared_ptr<Grabadora> graba;    // escucha su toma SDI
    std::shared_ptr<Grabacion> video;    // la que está en marcha
    bool armada = false;
    double tArma = -9;
    // para la interfaz, después de Cuadro: la imagen del directo (o de la referencia) con su look; nullptr sin señal
    void* tex = nullptr;
    int w = 0, h = 0;
    int N() const { return NumDe(id); }
    InputConfig Entrada() const;    // curva, EI y rango, para medir la señal
};

struct PideProyecto {  // lo que se pide desde la ventana de Proyectos; lo hace Guardado
    enum { Nada, Lista, Abrir, Crear, Raiz };
    int que = Nada;
    std::string texto;
    bool copiar = true;
};
struct FichaProyecto { std::string dir, nombre; int clips = 0, dias = 0; bool abierto = false, falta = false; };

struct Salida {  // un monitor: por una toma de la tarjeta o en una ventana
    std::string nombre = "Monitor 1", toma, layout = "A | B", rango = "SDR", formato = "auto";
    bool abierta = false;           // la ventana (si no va por una toma)
    bool directo = false;           // siempre el directo, con el look enviado: ni el playback ni las pruebas en privado
    std::string lut;                // el de calibración de ese monitor: lo último de todo, y solo en esa salida
    // en marcha
    plat::Sitio sitio;              // dónde estaba la ventana, para volver a abrirla allí
    int uid = 0, ventana = -1;
    IPlayout* out = nullptr;
    std::string modo, error, nota;
    int w = 1920, h = 1080, cola = 2;
    bool reinicia = true;
    double t0 = 0, cambio = 0;
    uint64_t base = ~0ull;
    std::vector<double> tarde;
};

// Lo que se está reproduciendo: el playback (uno o varios clips a la vez) o una referencia. Los tiempos van en segundos
struct Pista { char cam = 'A'; std::string clip; double ini = 0, dur = 0; };  // 'ini': en qué momento de la línea empieza su clip
struct Transporte {
    std::vector<Pista> p;           // la primera manda
    Proyecto::Enlace como = Proyecto::Solo;
    double t = 0, largo = 0;        // cabeza y duración de la línea
    bool pausa = false, espera = false;  // espera: todas van al mismo punto y arrancan juntas
    int vel = 1;                    // J, K y L: 1 normal; −1 hacia atrás; 2, 4 y 8, más deprisa
    double reloj = 0, recolocada = 0;
};

struct ConfigRouter {               // del ordenador, no del proyecto
    std::string marca, ip, clave;   // vh, kumo o nada
    struct Comb { std::string nombre; std::vector<int> ruta; };  // por destino, lo que recibe (−1: no se toca)
    std::vector<Comb> comb;
    std::set<int> fuera;            // destinos que no entran en las combinaciones que se guarden
};

const std::vector<std::pair<std::string, std::vector<std::string>>>& Modelos();
int MarcaRed(const std::string& modelo);                     // CamaraRed::Marca; −1: no se sabe conectar por red
std::string IdtDe(const Camara& c);

class Motor {
public:
    Motor();
    ~Motor();
    bool Init(Compositor& comp, ColorGpu& color, std::string& err);
    void Cierra();
    void Cuadro();                                   // una vez por cuadro de la interfaz, antes de dibujar
    void FinCuadro();                                // después de presentar la interfaz
    void Ventanas();                                 // las salidas que van en una ventana

    std::mutex gpu;                                  // el contexto de la GPU: lo comparten la interfaz y los hilos de salida
    bool prueba = false;                             // autoprueba: los shaders se preparan sin esperar a otro hilo

    Proyecto pr;
    std::vector<Camara> cams;
    std::vector<Camara> refs;                        // clips de la biblioteca cargados como Ref 1, Ref 2…
    std::vector<Salida> salidas;
    std::vector<Toma> tomas;
    std::string driverBmd, driverAja;
    ConfigMesas mesas;                               // las de color y el Stream Deck
    AppConfig cfg;                                   // layouts, presets de escalado y escalas de false color
    std::string soloLayout;                          // una capa a toda la salida
    int soloId = 0;
    std::map<std::string, Look> borrador, perdido;   // looks de playback sin guardar, y los que se dejaron sin guardar
    Look portapapeles;
    NodoCopiado nodoCopiado;                         // uno suelto, para pegarlo en otros clips
    void CopiaNodoDe(Camara& c, int i);
    enum QueNodo { Pega, Cambia, Quita };
    std::string PegaNodoEn(const std::vector<std::string>& clips, QueNodo que);  // devuelve qué ha pasado
    Look LookDeClip(const std::string& id) const;    // con lo que se esté retocando en playback
    bool hayPortapapeles = false;

    Camara* Busca(char id);
    Camara& Cam(char id);                            // la primera si no existe
    Camara* AnadeCamara();
    // letra, nombres y metadata (Nombres.cpp)
    Camara* PorLetra(char l);
    bool PonLetra(Camara& c, char l);                // false si la lleva otra
    void MiraReel(Camara& c) const;
    std::string Proximo(const Camara& c, bool* suyo = nullptr) const;  // el nombre del próximo clip; suyo: lo dice la cámara
    std::string PorReel(const Camara& c) const;
    std::string Compone(const Camara& c) const;
    void TarjetaNueva(Camara& c);
    std::string Meta(const Camara& c, const std::string& campo, bool& suyo) const;
    void PonMeta(Camara& c, const std::string& campo, const std::string& texto);
    std::string Renombra(const std::string& id, const std::string& campo, const std::string& texto);  // clipname, reel o clip; devuelve por qué no
    void QuitaCamara(char id);
    Look LookDe(const Camara& c) const;              // el que se está tocando: el del directo o el del clip en playback
    void PonLook(Camara& c, const Look& l);          // directo: al momento; playback: queda sin guardar
    void PonLookClip(const std::string& clip, const Look& l);
    std::vector<Camara*> Unidas(const Camara& c);    // las enlazadas con ella que están como ella (en directo o en playback)
    std::string Reparte(Camara& c, const Look& antes, const Look& ahora);  // a ella y, lo que ha cambiado, a sus enlazadas
    void PonLookUnidas(Camara& c, const Look& l);    // el mismo look a todas, cada una con su IDT

    // playback y referencias (Playback.cpp)
    void Reproduce(const std::string& clip, const std::map<std::string, Look>* conBorrador = nullptr);
    void VuelveADirecto();
    bool EnPlayback() const;
    bool CargaRef(char id, const std::string& clip, double t = -1);
    void QuitaRef(char id);
    char RefLibre() const;                           // la siguiente, 0 si no caben más
    Transporte* Tr(char g);                          // 0: el playback; '1'…: esa referencia. nullptr si no hay
    void Pausa(char g, bool si);
    void IrA(char g, double t);
    void Paso(char g, int cuadros);
    void Jkl(char g, int hacia);                     // −1, 0 y 1: J, K y L
    void SaltaMarca(char g, int hacia);              // in, out y marcas; −1 atrás, 1 adelante
    void PonIn(char g);
    void PonOut(char g);
    void PonMarca(char g);                           // en la cabeza; si ya hay una, la quita
    void QuitaMarca(char g, double t);
    void MueveIn(char g, double t);
    void MueveOut(char g, double t);
    void QuitaInOut(char g);
    double In(const Transporte& t) const;            // en la línea; sin poner, el principio
    double Out(const Transporte& t) const;
    std::vector<Marca> Marcas(const Transporte& t) const;
    void EtiquetaMarca(char g, double t, int et);
    double CuadroDe(const Transporte& t) const;      // lo que dura uno
    std::string TcDe(const Transporte& t, double en) const;
    // en directo, grabando
    void Graba(bool si, char solo = 0, bool trigger = false);  // todas las cámaras, o solo una
    bool CierraVideos() const { return !cerrando_.empty(); }  // hay vídeos sin acabar de cerrar
    std::string CarpetaDia() const;                  // dentro de ella, la del día
    std::string CarpetaClips() const;                // donde se graba la imagen de las tomas SDI
    static double MbS(int codec, double fps = 25);   // lo que ocupa en HD, en megabytes por segundo
    void MideDisco();                                // en otro hilo: un disco dormido o de red puede tardar
    double MinutosDisco();                           // para las tomas SDI que hay, todas a la vez; −1 si no se graba su imagen
    double libreDisco = -1, cadaDisco = 5;           // bytes, y cada cuánto se mira
    bool grabando = false;                           // alguna
    bool ensayo = false;                             // lo que se está grabando es un ensayo
    void Ensaya();                                   // empezarlo o pararlo
    bool armado = false;                             // el trigger: si está armado, la cámara arranca y para la grabación
    std::string NoCuadra(const Camara& c) const;     // lo que dice la señal y no es lo que hay puesto; vacío si todo cuadra
    void UsaLosDeLaSenal(Camara& c);
    Aparato* PorRed(Camara& c) const;                // la propia cámara, si está en su lista de aparatos
    void PonMando(Camara& c, EstadoRed::Que q, double v);
    ConfigRouter router;
    EstadoRouter rou;                                // cómo está el router ahora
    std::map<std::string, Ojo> ojos;                 // cómo se ve el REC en cada modelo: cada fabricante lo escribe en un sitio
    std::map<std::string, Cajas> cajas;              // dónde escribe cada modelo cada dato
    Caja* CajaDe(const Camara& c, const std::string& que);
    void PonCaja(Camara& c, const std::string& que, const Caja& q);  // a mano
    void PonLee(Camara& c, bool si);
    std::vector<std::string> QueLee(const Camara& c) const;
    bool SeLee(const Camara& c, const std::string& que) const;       // se está leyendo ahora
    bool Vale(const Camara& c, const std::string& que, double seg) const;  // leído hace menos de «seg»; más, si este ordenador tarda en leer
    void BuscaYa(Camara& c);                         // otra vez en toda la imagen
    std::string ErrorLector();
    void RecuerdaOjo(const Camara& c);               // ya aprendido: vale para las demás de ese modelo
    void TraeOjo(Camara& c);                         // el de su modelo, si no tiene el suyo
    std::string sonyAceptado;                        // cuándo se aceptaron las condiciones de Sony (NOTICE); vacío: FX3, FX6 y BURANO no se conectan
    bool FaltaSony(const Camara& c) const;
    void AceptaSony();                               // solo desde su ventana: lo acepta quien usa el programa
    std::string idEquipo;                            // con el que se presenta a las que hay que emparejar: siempre el mismo
    bool sueltaCamaras = true;                       // las que van por red, al pasar a otro programa
    int frente = -1;                                 // para las pruebas: 1 o 0; −1, lo que diga el sistema
    char elegida = 'A';                              // la cámara elegida en Color: manda si dos comparten monitor
    void Cruza(const std::vector<std::pair<int, int>>& v);  // destino y lo que recibe; se salta lo que ya está
    bool Combina(const std::string& nombre);
    bool EsComb(const ConfigRouter::Comb& c) const;  // es la que está puesta
    // registro de los datos de la señal, para descubrir los de cámaras sin documentar
    bool Registra(char id, const std::string& nota);  // empieza a guardar en un archivo
    void ParaRegistro();
    char registra = 0;                               // la cámara que se está guardando
    std::string archivoRegistro;
    double tRegistro = 0;
    double Reloj() const { return Ahora(); }
    size_t bytesRegistro = 0;
    double Grabado() const;                          // segundos que lleva
    void InicioAqui();                               // el in será el último que se marque; los de antes quedan de marcas
    void MarcaGrabando();
    double grabIn = -1;
    std::vector<double> grabMarcas;
    // proyectos
    PideProyecto pide;
    std::vector<FichaProyecto> proyectos;            // el abierto, primero
    std::string raiz, errorProyecto;
    // CDL, ALE, EDL y AMF (Carga.cpp)
    void CargaColor(const std::vector<std::string>& rutas, const std::vector<std::string>& entre, bool sinGuardar = false);  // a mano, entre esos clips (vacío: todos). sinGuardar: son referencias, y el look no pasa al clip hasta que se guarde
    std::vector<Llegado> dudas;                      // de lo cargado a mano, lo que hay que decidir
    bool AplicaLlegado(Llegado l);                   // en l.clip, y queda en la lista
    struct Lectura;                                  // lo que se lee de los archivos, fuera del hilo de la interfaz
    void ResuelveLlegado(int i, const std::string& clip);  // uno de la lista por revisar; clip vacío: descartarlo
    void DeshazLlegado(int i);
    int PorRevisar() const;
    std::string Vigilada() const;                    // la carpeta que se vigila
    // exportar, en segundo plano (Cocina.cpp)
    bool Exporta(const std::vector<std::string>& clips, const OpcionesExportar& o, const OpcionesMarcas* marcas = nullptr);
    bool ExportaMarcas(const std::vector<std::string>& clips, const OpcionesMarcas& o);  // en Exportar/Marcas
    bool Exportando() const { return encargo_ != nullptr; }
    void ParaExportar();
    void CocinaDe(Cocina& k);                        // para saber qué saldrá; sin imágenes
    bool CocinaLut(const std::vector<PasoColor>& ps, int n, Lut3D& l, std::string& err);  // esos pasos, en un LUT 3D
    void BuscaOriginales();                          // en la carpeta de Ajustes › DaVinci
    bool BuscandoOriginales() const;
    void EmparejaOriginales();
    bool hayOcf = false;                             // ya se ha buscado
    std::map<std::string, Original> originales;      // los encontrados, por clip
    std::vector<std::string> AmfDe(const std::vector<std::string>& clips) const;  // lo que hay copiado junto a sus originales
    void QuitaAmf(const std::vector<std::string>& clips);
    bool Captura(const Camara& c, std::string& archivo, std::string& err);  // lo que se ve en su hueco, en un JPG de la carpeta Capturas
    double cadaVigila = 2;
    void SueltaProyecto();                           // antes de abrir otro
    // biblioteca
    std::string Elimina(const std::vector<std::string>& ids, bool disco);  // devuelve lo que no se ha podido borrar
    std::string aviso;                               // para la interfaz
    std::string error;

    // tomas y salidas
    void BuscaTarjetas();
    void AnadeToma(std::unique_ptr<IConnector> c);
    Toma* BuscaToma(const std::string& id);
    std::string QuienUsa(const std::string& toma) const;  // "" si está libre
    std::vector<std::pair<std::string, std::string>> Libres(bool salida, const std::string& propia) const;  // id y nombre
    bool PonEntrada(Camara& c, const std::string& ruta, bool sdi);
    Salida& AnadeSalida();
    void QuitaSalida(int i);
    void TamanoLayout(const std::string& layout, int& w, int& h) const;  // al que sale, para calcular el escalado
    LayoutConfig* Layout(const std::string& nombre);
    double escalaEditor = 1;                         // a cuánto se ve: con ella, las guías no se pierden al reducirlo
    void* Editor(const std::string& layout, int& w, int& h);  // la composición, para la interfaz
    bool TamanoEntrada(int n, int& w, int& h);       // de la imagen de una cámara, 0 sin señal
    bool Muestra(int n, float u, float v, float rgb[3], float& y, bool& full);  // códigos de 10 bits de un punto de la señal
    std::string NotaFc(const LayerConfig& l);
    // la imagen sin el menú de la cámara
    Zona ZonaDe(const LayerConfig& l) const;         // la parte de la imagen que enseña esa capa (o que mide, si es un scope)
    Zona ZonaClip(const Clip& c) const;
    Zona ZonaMarcada(int entrada) const;             // la de lo que se ve ahora en esa entrada: su cámara o su clip
    void PonZona(int entrada, const Zona& z);
    int marcando = -1;                               // la entrada a la que se le está marcando: en el lienzo se ve entera
    // LUT de calibración: del ordenador, no del proyecto
    const std::vector<std::string>& Calibraciones();
    bool CargaCalibracion(const std::string& ruta, std::string& nombre, std::string& err);
    // nodos sueltos en Looks
    bool GuardaSuelto(const Look& l, int i);
    std::string PonSuelto(Camara& c, int i, int* donde = nullptr);  // devuelve lo que haya que decir
    // el montaje en un archivo, para otro ordenador u otra persona
    std::string TextoCompartir() const;
    bool LeeCompartido(const std::string& t, std::string& err);
    InputConfig Mide(const LayerConfig& l) const;    // qué mide su false color: la señal en log o la imagen ya convertida
    InputConfig MideImagen(const LayerConfig& l) const;  // y un scope, la imagen que enseña la capa
    bool preparando = false;                         // hay una transformación compilándose

    void* Miniatura(const Clip& c) const;
    const std::vector<std::string>& Luts() const { return listaLut_; }
    bool CargaCube(const std::string& ruta, std::string& nombre, std::string& err);
    bool CargaLut(const Lut3D& l, const std::string& datos, std::string& nombre, std::string& err);  // 'nombre' puede cambiar
    int LutId(const std::string& nombre);
    bool hayImagen = false;
    // autoguardado: qué se guarda y cómo se recupera (Guardado.h)
    void CargaFicha();                               // de las versiones que solo guardaban la ficha
    bool PonProyecto(const std::string& texto);
    void PonLayouts(const AppConfig& c);
    void PonSesion(Filas& f) const;                  // el color del directo, lo que esté sin guardar y lo que se esté grabando
    std::string LeeSesion(const std::vector<Fila>& f);  // devuelve lo que haya que decir
    void DatosDePrueba();
    bool guardaYa = false, guarda = false;           // guardar en este cuadro; hay autoguardado en marcha
    std::string errorGuardado;
    std::vector<std::pair<std::string, std::string>> archivos;  // por escribir: ruta y contenido
    std::string TextoMontaje(bool compartir = false) const;  // compartir: sin contraseñas, huellas ni la aceptación de Sony
    void LeeMontaje(const std::string& t);
    bool PonLogo(const std::string& ruta);           // "" lo quita
    void* Logo(int& w, int& h) const;

    static std::vector<uint8_t> Carta(int w, int h, int variante, int& rowBytes);  // r210, LogC4, niveles de vídeo

private:
    struct FotoLook {                                // los pasos de un look, para cada salida
        std::vector<std::string> rangos;             // "SDR...", "HDR..."
        std::vector<bool> rec2020, conv[2];          // conv: la imagen sale ya convertida para la pantalla
        std::vector<std::vector<PasoColor>> pasos[2];  // [con look, sin CDL][salida]
        std::vector<std::string> clave[2];
    };
    struct FotoCam {
        int n = 0, vista = 0;
        int con = -1, corte = 0;      // la cortinilla
        float cortePos = .5f;
        bool play = false, full = false, fullClip = false;
        Zona zona[2];                                // sin menú: la del directo y la del clip
        ICapture* cap[2] = {};                       // directo y clip
        bool carta[2] = {};
        int variante[2] = {}, serie[2] = {};         // qué carta; qué señal
        InputConfig in;
        FotoLook look, enviado;                      // el que se ve y el enviado (solo si hay un monitor siempre en directo)
        std::vector<PasoColor> pasosVivo;
        std::string claveVivo;
    };
    struct FotoSalida { std::string layout, rango; double fps = 25; bool directo = false; int lut = -1; };
    int LutSalida(const std::string& nombre);        // en el compositor; −1 si no hay
    std::map<std::string, int> idCalib_;
    std::vector<std::string> calib_;
    bool calibLeida_ = false;
    struct Foto {  // lo que hace falta para dibujar, sin tocar nada de la interfaz
        std::vector<FotoCam> cams;
        AppConfig cfg;
        std::map<int, FotoSalida> salidas;
        Guias guias;
        int menuPlay = 0;
        std::string soloLayout;
        int soloId = 0;
        ~Foto();
    };
    std::shared_ptr<const Foto> LaFoto();
    void Publica();
    bool Preparados(const std::vector<PasoColor>& p);
    bool Fotografia(const Look& l, FotoLook& f);     // false si aún se está compilando algo
    void Recibe(const Foto& f);                                                    // imágenes nuevas (con 'gpu')
    enum Cual { Normal, Miniatura_, Directo };       // lo que toque; el directo con el look que se ve; el directo con el enviado
    int Imagen(const Foto& f, int n, int vista, const std::string& rango, Cual cual, bool cruda, bool* r2020 = nullptr, bool* conv = nullptr);  // su ranura (con 'gpu')
    std::vector<LayerDraw> Capas(const Foto& f, const std::string& layout, const std::string& rango, int w, int h, bool hd, bool directo, bool& r2020, double guiaMin = 1, int entera = -1);  // entera: esa entrada se enseña sin recortar
    void Transporta();                               // una vez por cuadro: mueve las cabezas, repite y corrige
    void Manda(Transporte& t);                       // lleva las señales a la cabeza
    void Suelta();                                   // los looks sin guardar de clips que ya no están cargados
    const Clip* DeClip(const std::string& id) const;
    std::map<char, Transporte> tr_;                  // 0, el playback
    static std::shared_ptr<Lectura> LeeTodo(const std::vector<std::string>& rutas);
    bool Aplica(Llegado l, const Lectura& q);
    std::vector<std::string> LutsDe(const Lectura& q, ColorLeido& c);
    void SigueGrabando();                            // cierra los clips cuyo vídeo ya está en el disco
    void TerminaVideo(Clip& k, const Grabadora::Estado& e);
    struct Cerrando { std::string clip; std::shared_ptr<Grabacion> g; };
    std::vector<Cerrando> cerrando_;
    std::string trasGrabar_;                         // el clip que se pondrá en playback cuando estén todos
    struct Encargo;
    std::unique_ptr<Encargo> encargo_;
    std::vector<std::future<void>> capturas_;
    struct Medida { std::atomic<bool> fin{false}; double libre = 0; };
    std::shared_ptr<Medida> mide_;
    std::string dirMedida_;
    double tDisco_ = -99;
    std::string ultimaCaptura_;
    void SigueExportando();
    bool Dispon(const std::vector<PasoColor>& ps, std::string& err);
    bool Fotograma(const Clip& c, double t, int ancho, const std::vector<PasoColor>& ps, ImagenF& im, std::string& err, const Zona& z = Zona());  // t, desde el principio del clip; ancho, el de la zona
    std::vector<Original> ocf_;
    struct Rastreo { std::atomic<bool> para{false}, fin{false}; std::vector<Original> v; };
    std::shared_ptr<Rastreo> rastreo_;               // la búsqueda de originales; la que sobra se para sola
    int PonLlegados(const Lectura& q, std::vector<Llegado>& v);  // aplica los seguros; devuelve cuántos
    void VigilaImportar();
    void Termina(const std::string& archivo);        // lo aparta cuando ya no queda nada suyo por revisar
    std::future<std::shared_ptr<Lectura>> mirando_;
    std::map<std::string, std::string> firmas_;      // lo que había en la carpeta la última vez
    double tVigila_ = -9;
    std::map<std::string, std::string> clfLut_;      // CLF ya cargado: con qué nombre
    void DibujaSalida(int uid, uint8_t* dst, int fila);
    void Vigila();
    void Arranca(Salida& s);
    void Para(Salida& s);
    std::string ModoAuto() const;
    void Latencia(Salida& s);
    double Ahora() const;
    bool Mini(Clip& c);
    void CargaMini(Clip& c);
    void AbreClip(Camara& c, const Clip& k);
    Clip HazClip(const Camara& c, bool& corto) const;
    void CierraToma(bool buena);
    void OyeSenal();                                 // el REC y los metadatos de cada entrada
    void CuidaRouter();                              // conectar, y mover el monitor del DIT al entrar y salir de privado o del playback
    std::shared_ptr<RouterRed> router_;
    std::string rouDe_, rouVa_;
    double tRou_ = 0;
    double tFrente_ = 0;
    std::map<int, int> cruzado_;                     // lo último que se quiso en cada monitor
    void CuidaLector();
    Lector lector_;
    double tPide_ = -1;               // desde cuándo está leyendo, o -1
    void CuidaRed();                                 // las cámaras por red: conectar, soltar y leer cómo están
    void VuelcaRegistro();
    FILE* fRegistro_ = nullptr;

    Compositor* comp_ = nullptr;
    ColorGpu* color_ = nullptr;
    void CuidaLetras();
    std::unique_ptr<PintorCapas> pintor_;
    std::vector<uint8_t> carta_[2];
    int cartaFila_ = 0, logoW_ = 0, logoH_ = 0;
    double tInfo_ = -10;
    // de la grabación en curso: desde que arranca la primera cámara hasta que para la última
    std::string idGrab_;
    std::vector<std::string> buenos_;                // clips que ya han acabado, sin los cortos
    mutable std::mutex mFoto_;
    std::shared_ptr<const Foto> foto_;
    std::atomic<bool> scopesLo_{false};
    // con 'gpu'
    std::map<int, std::string> hecho_;               // destino -> qué se calculó (para no repetirlo)
    std::map<int, unsigned> version_;                // ranura -> imágenes recibidas
    std::map<int, uint64_t> seq_;
    unsigned recibidas_ = 0;
    std::map<int, int> origen_;                      // qué señal hay en cada ranura
    std::map<int, double> ema_;                      // lo que tarda en dibujarse cada salida
    std::vector<void*> prestadas_;                   // texturas que está usando la interfaz
    std::string errorGpu_;
    // transformaciones que se compilan aparte
    std::mutex mPide_;
    std::set<std::string> pidiendo_;
    std::vector<std::thread> hilos_;
    std::map<std::string, std::string> rutaLut_;
    std::map<std::string, int> idLut_;
    std::vector<std::string> listaLut_;
    std::map<std::string, std::string> hechoMini_;
    std::map<std::string, int> destMini_;
    int sigMini_ = 0, sigUid_ = 1;
    size_t turno_ = 0;
    std::chrono::steady_clock::time_point t0_, t00_ = std::chrono::steady_clock::now();
};
