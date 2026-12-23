// Las cuatro pantallas del boceto: principal, Montaje, Proyectos y Ajustes.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Exportar.h"
#include "Motor.h"
#include "Ui.h"

class Interfaz {
public:
    explicit Interfaz(Motor& m) : m(m) {}
    void Dibuja();  // un cuadro
    void Suelta(const std::vector<std::string>& archivos, float x, float y);  // arrastrados a la ventana

    enum Pantalla { Principal, Montaje, Proyectos, Ajustes } pantalla = Principal;
    // Estado, público para la autoprueba
    int izq = 0, centro = 0, der = 0, modo = 0;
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
    bool monitorAbierto[4] = {};

private:
    Motor& m;
    // principal
    void PantallaPrincipal();
    void Grupos();
    void Looks();
    void Senales();
    void Biblioteca();
    void Tabla(const std::vector<int>& lista);
    void LayoutsYDemas();
    void Claqueta();
    void PanelColor();
    void PanelNodos(Look& l, bool& cambia);
    void PanelNodoElegido(Look& l, bool& cambia);
    void PanelSalida();
    void BarraInferior();
    void Menus();
    void DialogoExportar();
    void DialogoGrupo();
    // otras
    void PantallaMontaje();
    void Puesto(Camara& c);
    void PantallaProyectos();
    void Ficha();
    void PantallaAjustes();
    void EligeArchivo(Camara& c);
    void Imagen(void* t, int w, int h, ImVec2 a, ImVec2 b, float radio = 0);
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
    bool editaCol = false;
    std::string menu, menuId;        // qué menú está abierto y sobre qué
    bool abreMenu = false;
    std::string curHue = "hh", curRgb = "m";
    Grupo ed;
    bool editaGrupo = false;
    int filtroImp = 0, proyecto = 0;
    std::map<std::string, std::string> ajustes;
};
