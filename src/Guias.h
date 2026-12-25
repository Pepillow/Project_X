// Guías de encuadre: varias a la vez sobre la imagen de una capa. Una guía es una proporción, o las líneas de un archivo de ARRI
// o de un FDL de la ASC. Van con el proyecto; cada capa dice si las enseña.
#pragma once
#include <string>
#include <vector>

struct Guia {
    std::string nombre;
    bool on = true;
    double prop = 2.39;            // ancho entre alto
    double lienzo = 0;             // proporción de lo que graba la cámara, centrado dentro de la señal; 0 = la señal entera
    double escala = 100;           // en % de lo que cabe
    double x = 0, y = 0;           // desplazada, en % del lienzo
    double segura = 0;             // zona segura, en % de la guía; 0 = sin ella
    int color = 0;                 // de kColorGuia
    std::vector<double> lineas;    // de un archivo: x0 y0 x1 y1 de cada una, de 0 a 1 en el lienzo. Con ellas, 'prop' no cuenta
};
struct Guias {
    std::vector<Guia> v;
    double grosor = 2;             // en una salida HD; en 4K, el doble de píxeles
    double sombra = 0;             // cuánto se oscurece lo que queda fuera de la primera que se vea: 0 a 1
    bool centro = false;
};
struct ColorGuia { const char* nombre; float rgb[3]; };
extern const ColorGuia kColorGuia[6];

struct LayerDraw;
struct LayerPlacement;
// La caja de una guía en la imagen (x, y, ancho y alto, de 0 a 1). 'ia': proporción de la imagen
void CajaDeGuia(const Guia& g, double ia, double c[4]);
// Las que se ven, listas para el compositor: rectángulos de un color
std::vector<LayerDraw> DibujaGuias(const Guias& g, const LayerPlacement& pl, int iw, int ih, int altoSalida, bool hdr, double minimo = 1);  // minimo: grosor, en píxeles
Guias GuiasDeFabrica();
double LeeProporcion(const std::string& t);        // «2,39», «2.39:1», «16:9»; 0 si no se entiende
std::string TextoProporcion(double p);
bool LeeGuias(const std::string& ruta, std::vector<Guia>& v, std::string& err);  // XML de ARRI o FDL (Importar.cpp)
