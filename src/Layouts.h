// Capas de un layout listas para el compositor: imagen de cada cámara, scopes, false color y leyenda. Sale de Rotato,
// adaptado a que la imagen de cada capa sea la de su cámara con look, sin CDL o limpia.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Guias.h"
#include "Modelo.h"
#include "nucleo/Compositor.h"
#include "nucleo/Config.h"

struct FuenteCapa {
    int slot = -1;       // en el compositor
    InputConfig in;      // curva y EI de esa imagen (Rec 709 si ya está convertida para la pantalla)
    int con = -1;        // cortinilla: la entrada con la que se compara, −1 ninguna
    int corte = 0;       // 0 vertical, 1 horizontal, 2 mezcla
    float pos = .5f;
    Zona zona;           // la imagen sin el menú de la cámara
    int menu = 0;        // 0 lo que diga la capa, 1 siempre sin él, 2 siempre con él
};
// Qué parte de la imagen enseña una capa. Un scope mide siempre solo la zona, aunque la imagen enseñe el menú
InputConfig Recortada(const LayerConfig& l, const Zona& z, int menu);
// La imagen de una entrada: vista 0 con look, 1 sin CDL, 2 limpia. 'cruda' = siempre la señal de la cámara. False sin señal.
using PideFuente = std::function<bool(int input, int vista, bool cruda, FuenteCapa& f)>;

class PintorCapas {
public:
    explicit PintorCapas(Compositor& c) : c_(c) {}
    std::vector<LayerDraw> Capas(const std::vector<LayerConfig>& layers, const AppConfig& cfg, const PideFuente& pide, int w, int h, bool scopesHd, const Guias* guias = nullptr, bool hdr = false, double guiaMin = 1);
    void Recoge();       // de vez en cuando: suelta leyendas, retículas y false color sin uso
    std::string NotaFc(int input, const std::string& escala, const InputConfig& in) const;

private:
    struct Cosa { int id = -1; std::string firma, nota; int ocio = 0; };
    int Fc(const AppConfig& c, int input, const InputConfig& in, const std::string& escala);
    int Leyenda(const AppConfig& c, int input, const InputConfig& in, const std::string& escala, int w, int h);
    int Reticula(const ScopeConfig& s, const InputConfig* curva, int w, int h);
    int Libre() const;
    LayerDraw Scope(const ScopeConfig& sc, int slot, int sw, int sh, const float* crop, int rot, const float* dest, const InputConfig* curva, bool hd);
    Compositor& c_;
    std::map<std::string, Cosa> fc_, ley_, ret_;
};

InputConfig EnRec709(const InputConfig& in);                                // lo que se mide de una imagen ya convertida
// La escala del false color de una capa según lo que mide: una señal en log, la suya (en Stops, o la que se elija); una imagen ya
// convertida, solo en IRE. Se guardan las dos, así que al cambiar de una a otra vuelve la que había.
std::string EscalaFc(const AppConfig& c, const LayerConfig& l, const InputConfig& in);
std::vector<LayerConfig> SoloCapa(const std::vector<LayerConfig>& l, int id);  // esa capa, a toda la salida (0 = todas)
std::vector<LayoutConfig> LayoutsDeFabrica();
