// Las pantallas del boceto: principal, Proyectos y Ajustes. Entradas, layouts y salidas, en InterfazLayouts.cpp.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "Exportar.h"
#include "Motor.h"
#include "StreamDeck.h"
#include "Tangent.h"
#include "Ui.h"

class Interfaz {
public:
    explicit Interfaz(Motor& m) : m(m) {}
    void AbreMenu(const std::string& que, const std::string& id) { menu = que; menuId = id; abreMenu = true; }  // para las pruebas
    void Dibuja();  // un cuadro
    void Suelta(const std::vector<std::string>& archivos, float x, float y);  // arrastrados a la ventana

    void PonSesion(Filas& f) const;  // cómo está la pantalla, para volver a abrirla igual
    void LeeSesion(const std::vector<Fila>& f, bool conVentana = true);
    void OtroProyecto();             // se ha abierto otro: fuera lo que era del anterior
    plat::Sitio sitio;               // de la ventana principal

    enum Pantalla { Principal, Proyectos, Ajustes, Datos, Escalas, Encuadre, Router } pantalla = Principal;
    void AbreEscalas(const std::string& escala, int camara, int capaId);  // la ventana de escalas de False Color
    void AbreGuias(int entrada);     // la de guías de encuadre
    void ImportaGuias(const std::string& archivo);
    int guiaEd = 0;
    size_t Visibles() const { return ListaVisible().size(); }
    bool Comparando(const Camara& c) const;         // con la cortinilla puesta
    bool PonCortina(Camara& c, char con = 0);       // con esa cámara o referencia; 0, la última, o la primera referencia
    std::string escEd, escDice, escLayout;  // la que se cambia; de qué layout es la capa que la abrió
    int escCam = 0, escCapa = -1, tramo = -1, escArr = 0;
    char datosDe = 0;                // la cámara de la ventana de datos SDI
    // Estado, público para la autoprueba
    int izq = 0;
    char cam = 'A';
    int nodo = -1;
    std::string rama;
    std::string foco = "g1\x1f" "3\x1f" "42";
    std::vector<std::string> sel;
    std::string ajuste = "grabacion";
    bool exportando = false;
    std::vector<std::string> expClips;
    std::string expTitulo;
    OpcionesExportar op;
    bool salir = false;
    char entradaDe = 0;              // cámara que se está configurando
    bool verSony = false;            // las condiciones de Sony, a la vista
    int layout = 0, capa = -1, colDer = 0;
    enum Donde { EnNada, EnBiblioteca, EnCapas, EnReferencias } ultimo = EnNada;  // el último clic: Supr, copiar, pegar, elegir todo y Escape valen solo ahí
    std::vector<std::string> focoMas;  // otros grupos elegidos a la vez que 'foco'
    std::string refSel;              // referencias elegidas, por su identificador: "13"
    int meta = 2;                    // la metadata debajo de cada entrada: 0 oculta, 1 una línea, 2 completa
    std::vector<std::string> metaCampos = {"reel", "cnum", "ei", "obt", "wb", "lens"};
    bool marcasOn = false;           // la ventana de exportar marcas
    std::vector<std::string> marcasClips;
    std::string marcasTitulo;
    OpcionesMarcas om;
    int zonaCapa = -1;               // la capa donde se está marcando la zona sin menú
    Zona zonaEd;
    void MarcaZona(int capaI);       // empieza a marcarla
    void ElijeCapa(int i);           // y con ella, su entrada
    void Compara(char en, const std::string& clip);  // la cortinilla de esa entrada, con ese clip
    void LayoutCon(const std::string& refs);
    bool escAbierto = false, panelCol = false;
    std::string ordenCol;            // "" = el orden del grupo
    bool ordenAsc = false;
    std::map<std::string, float> anchos;  // de cada columna, en puntos
    float reparto = .44f;            // altura de la biblioteca
    std::map<std::string, ImVec2>* donde = nullptr;  // para la autoprueba: en qué sitio ha quedado cada campo de Metadata
    std::vector<std::string> borrando;  // clips que se van a eliminar, a falta de confirmarlo
    // mesas de color y Stream Deck (InterfazMesas.cpp)
    static constexpr unsigned kIdMando = 0x00020000, kIdAccion = 0x00030000, kIdEncoder = 0x00040000, kIdBoton = 0x00050000;  // los números con que los conoce Tangent Hub
    std::unique_ptr<Tangent> tangent;
    std::unique_ptr<StreamDeck> deck;
    std::string atajoEd, buscaAtajo;  // en Ajustes: la acción a la que se le está poniendo tecla, y lo que se busca
    int CapaMesa() const;            // qué mueven ahora aros y bolas: 0 lo normal, 1 con A, 2 con B
    std::string AvisoMesa() const;   // «con A», si está puesto
    void PulsaMesa(int boton, bool si);
    int capaMesaEd = 0;              // en Ajustes, la que se está cambiando
    std::string AtajoDe(const std::string& accion) const;  // «Ctrl+R», «LeftArrow»…; vacío, ninguno
    bool Haz(const std::string& accion);  // false si ahora no se puede
    Tecla TeclaDe(const std::string& accion);
    char Linea();                    // la línea de tiempo que se maneja: 0, el playback; '1'…, esa referencia

private:
    Motor& m;
    // layouts
    LayoutConfig* LayoutAhora();
    void Sincroniza(LayoutConfig& l);
    void BorraCapa(LayoutConfig& l);
    void TipoCapa(LayoutConfig& l, int i, int tipo);
    void NuevaCapa(LayoutConfig& l, int entrada, int tipo, float cx, float cy);
    void MenuCapa(LayoutConfig& l, float x, float y);
    void MenuClic(LayoutConfig& l);  // el del clic derecho en una capa, en el lienzo o en la lista
    std::string ClipEncima(bool& suelta, bool dice);  // el clip que se trae arrastrando sobre el último control; dice: el sitio ya lo nombra, no hace falta junto al ratón
    char RefPara(const LayoutConfig& l, int i, const std::string& clip) const;  // en qué referencia se carga al soltarlo en una capa
    bool PonClip(LayoutConfig& l, int i, const std::string& clip);  // cambia la entrada de la capa y deja lo demás; sin capa, hace una de imagen
    void PegaCapa(LayoutConfig& l, const std::vector<LayerConfig>& v);
    std::vector<LayerConfig> CapaConHijas(const LayoutConfig& l, int i) const;
    void Divide(LayoutConfig& l, int modo);
    std::string TextoPunto(const LayerConfig& l, const float cod[3], float y, bool full, bool todo);
    std::vector<LayerConfig> copiaCapa;
    bool iman = true, enfocaNombre = false, rejVert = false;
    int renombra = -1, pestana_ = -1, rejCol = 2, rejFil = 2;
    std::string nombreLayout, nombrePreset;
    float ctx[2] = {.5f, .5f};
    // principal
    void PantallaPrincipal();
    void Grupos();
    void Looks();
    void Biblioteca();
    void Tabla(const std::vector<int>& lista);
    void Recuadro(const std::vector<int>& lista, float y0, float alto);
    int coge_ = 0;                   // al pulsar en la biblioteca: 1, se lleva el clip; 2, empieza un recuadro; 3, el recuadro
    float recu_[2] = {0, 0};         // dónde empezó el recuadro, desde la primera fila
    std::vector<std::string> recuBase_;  // lo que ya estaba elegido, con Ctrl o Mayúsculas
    std::string reduce_;             // un clic en uno de varios elegidos lo deja solo al soltar, por si se iba a arrastrar
    void Claqueta();
    void DialogoMarcas();
    void VentanaMeta();
    void MetaDe(Camara& c, float w);
    void ProximoDe(Camara& c);       // en el «•••»: cómo se llamará el próximo clip
    void LeeImagen(Camara& c, ImVec2 p, ImVec2 z);  // y lo que se lee en la imagen, con sus recuadros encima de 'p'
    std::string metaEd_, metaTxt_, ancRef_, ancFoco_, cajaCoge_;
    bool metaFoco_ = false, metaFija_ = false;
    ImVec2 metaP_ = ImVec2(0, 0);
    int zonaCoge_ = 0;
    std::vector<std::string> ClipsDe(const std::string& refs) const;
    std::vector<std::string> Rutas() const;  // los grupos elegidos
    std::vector<int> DeRutas(const std::vector<std::string>& rutas) const;
    void VeA(const std::string& clip);       // la cámara donde sale
    Zona ZonaMini(const Clip& c) const;
    float AltoLinea();
    void LineaTiempo(float w, float h);
    void Teclas();
    bool EditorCurva(const std::string& id, std::vector<double>& v);
    void DialogoEliminar();
    int coge = 0, punto = -1;        // qué se arrastra en la línea de tiempo; qué punto de la curva
    bool seguia = false;
    struct Pareja { double t = -9; std::vector<std::string> con; Proyecto::Enlace como = Proyecto::Solo; };
    std::map<std::string, Pareja> parejas;  // con quién se reproduce cada clip a la vista; se mira dos veces por segundo
    const Pareja& ParejaDe(const std::string& clip);
    void BarraMenus(float alto);
    void PanelColumnas();
    void Entradas(float w, float h);
    void DialogoEntrada();
    void AparatosDe(Camara& c);
    void SueltaCamara(const Camara& c, Aparato& a, float w, float h);
    void MandosDeCamara(Camara& c);
    void Layouts(float w, float h);
    void Lienzo(LayoutConfig& l);
    void Capas(float w, float h);
    void CapaElegida(LayoutConfig& l);
    void Escalado(LayerConfig& l);
    void Recorte(LayerConfig& l);
    void OpcionesScope(LayerConfig& l);
    void Salidas(float w, float h);
    void PanelColor();
    void PanelNodos(Look& l, bool& cambia);
    void PanelNodoElegido(Look& l, bool& cambia);
    void Mesas();                    // una vez por cuadro: lo que llega de fuera, y lo que enseñan
    void DefineTangent();
    void AjustesTangent();
    void AjustesDeck();
    void AjustesAtajos();
    const char* ConAtajo(const std::string& texto, const std::string& accion, bool boton = false);  // vale hasta cuatro llamadas después
    std::vector<std::pair<std::string, std::string>> Acciones() const;
    void Gira(const std::string& accion, int pasos);
    std::string NombreLayout(const std::string& l) const;
    void Mueve(const std::function<void(Mandos&)>& f);
    void PonPrivado(Camara& c);
    bool Pendiente(Camara& c);
    void Descarta(Camara& c);
    void GuardaEnClip(Camara& c);
    std::string defTan_, repite_;
    bool mesaOn_[2] = {}, mesaBaja_[2] = {};  // A y B: puesto, y apretado
    double mesaCuadro_ = 0, tMapa_ = -9;
    bool mapaPropio_ = false;
    std::vector<std::pair<int, std::string>> teclas_;  // las de cada acción, ya entendidas, y de qué salieron
    std::map<std::string, std::string> teclasDe_;
    size_t teclasN_ = 0;
    double suelta_ = 0, captura_ = -9, lista_ = -9;
    std::string conAtajo_[4];
    int conAtajoN_ = 0;
    void Menus();
    void PegaNodoAqui();             // el nodo copiado, en el look de la cámara elegida
    void DialogoExportar();
    void DialogoGrupo();
    // otras
    void VentanaProyectos();
    void Ficha();
    void Llegadas();                 // la lista de CDL y AMF que han llegado
    void DialogoDudas();             // lo cargado a mano que no está claro de qué clip es
    void CargaColor(const std::vector<std::string>& entre, bool sinGuardar = false);  // elige los archivos y los carga
    std::string elegido, nuevoNombre;  // en Proyectos: la carpeta elegida y el nombre del que se crea
    bool creando = false, copiaLooks = true;
    std::vector<std::string> paraDuda;  // a qué clip va cada duda
    void VentanaAjustes();
    void VentanaDatos();             // los datos auxiliares de la señal SDI, y guardarlos en un archivo
    std::string notaDatos, marcaDatos;
    void VentanaEscalas();           // las de False Color (InterfazEscalas.cpp)
    void EligeEscala(const std::string& id);
    void VentanaRouter();            // InterfazRouter.cpp
    void DialogoSony();              // InterfazLayouts.cpp
    std::string sonyVisto;           // para qué IP se ha enseñado ya sola
    std::vector<int> RutaAhora() const;
    int rouEd = -1;                  // la combinación a la que se le cambia el nombre
    std::string rouNombre;
    bool rouFoco = false;
    void VentanaGuias();             // las de encuadre, y la cortinilla (InterfazGuias.cpp)
    int guiaCam = 0, guiaTxtDe = -1;
    double guiaTxtP = 0;
    std::string guiaDice, guiaTxt;
    std::vector<char> ParaComparar(const Camara& c) const;
    void MenuCortina(Camara& c);
    void OpcionesCortina(Camara& c);
    void BarraEscala(FcScale& s, const InputConfig& in, float alto);
    void EligeArchivo(Camara& c);
    void Imagen(void* t, int w, int h, ImVec2 a, ImVec2 b, float radio = 0, const Zona& zona = Zona());
    std::vector<std::string> ALos(const std::string& clip) const;
    void Exporta(const std::vector<std::string>& v, const std::string& titulo);
    void PegaLook(const std::vector<std::string>& v);
    void Avisa(const std::string& t) { m.aviso = t; }
    std::vector<std::string> Columnas() const;
    std::vector<int> ListaVisible() const;

    std::set<std::string> abiertos = {"g1", "g1\x1f" "3", "g1\x1f" "3\x1f" "42"};
    std::string busca, ancla, editando, textoEd;
    bool enfocaEd = false;
    std::string vista = "Rodaje", nombreVista;
    std::vector<std::string> orden;  // columnas cambiadas y aún sin guardar en una vista
    std::string buscaCol;
    std::string menu, menuId;        // qué menú está abierto y sobre qué
    bool abreMenu = false;
    std::string curHue = "hh", curRgb = "m";
    Grupo ed;
    bool editaGrupo = false;
    int filtroImp = 0, etiqueta = 0;
    std::map<std::string, std::string> ajustes;
};
