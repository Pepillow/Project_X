// Capas de un layout listas para el compositor: imagen de cada cámara, scopes, false color y leyenda. Sale de Rotato,
// adaptado a que la imagen de cada capa sea la de su cámara con look, sin CDL o limpia.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "nucleo/Compositor.h"
#include "nucleo/Config.h"

struct FuenteCapa {
    int slot = -1;       // en el compositor
    InputConfig in;      // curva y EI de la señal (Rec 709 si la imagen ya lleva el look)
};
// La imagen de una entrada: vista 0 con look, 1 sin CDL, 2 limpia. 'cruda' = siempre la señal de la cámara. False sin señal.
using PideFuente = std::function<bool(int input, int vista, bool cruda, FuenteCapa& f)>;

class PintorCapas {
public:
    explicit PintorCapas(Compositor& c) : c_(c) {}
    std::vector<LayerDraw> Capas(const std::vector<LayerConfig>& layers, const AppConfig& cfg, const PideFuente& pide, int w, int h, bool scopesHd);
    void Recoge();       // de vez en cuando: suelta leyendas, retículas y false color sin uso
    std::string NotaFc(int input, const std::string& escala, bool despues) const;

private:
    struct Cosa { int id = -1; std::string firma, nota; int ocio = 0; };
    int Fc(const AppConfig& c, int input, const InputConfig& in, const std::string& escala, bool despues);
    int Leyenda(const AppConfig& c, int input, const InputConfig& in, const std::string& escala, bool despues, int w, int h);
    int Reticula(const ScopeConfig& s, const InputConfig* curva, int w, int h);
    int Libre() const;
    LayerDraw Scope(const ScopeConfig& sc, int slot, int sw, int sh, const float* crop, int rot, const float* dest, const InputConfig* curva, bool hd);
    Compositor& c_;
    std::map<std::string, Cosa> fc_, ley_, ret_;
};

InputConfig MedidaFc(const InputConfig& in, bool despues);                  // lo que mide el false color
std::string EscalaFc(const AppConfig& c, const std::string& id, const InputConfig& in);  // la que se usa de verdad
std::vector<LayerConfig> SoloCapa(const std::vector<LayerConfig>& l, int id);  // esa capa, a toda la salida (0 = todas)
std::vector<LayoutConfig> LayoutsDeFabrica();
