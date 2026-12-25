// Tomas de tarjeta de mentira, para la autoprueba: entran y salen por las mismas interfaces que las de verdad.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Red.h"
#include "StreamDeck.h"
#include "nucleo/VideoIO.h"

std::unique_ptr<IConnector> TomaSimulada(const std::string& id, const std::string& nombre);
void SenalSimulada(bool hay);  // como quitar o poner el cable de todas las entradas
struct SalidaSimulada { std::vector<uint8_t> datos; int w = 0, h = 0, fila = 0; long cuadros = 0; };
SalidaSimulada UltimoCuadro(const std::string& id);
// Lo que cuenta la cámara conectada a una toma, con los mismos bytes que mandaría una de verdad según los documentos de ARRI y RED
struct CamaraSimulada { int marca = 0; bool rec = false; std::string clip; int ei = 800; };  // 0, nada; 1, ARRI; 2, RED
void SimulaCamara(const std::string& id, const CamaraSimulada& c);
// Cada cuadro lleva escrito su número en gris, arriba a la izquierda (de 100 en 100). Aquí, el del primero en REC y el del primero ya fuera
void RecSimulado(const std::string& id, uint64_t& ini, uint64_t& fin, std::string& tc);
int NumeroDeCuadro(const uint8_t* v210);
// Lo que diría el plugin del Stream Deck
class PluginSimulado {
public:
    bool Conecta(int puerto);
    void Di(const std::string& m);
    void Escucha();                          // apunta lo que haya llegado
    void Cierra() { c_.Cierra(); }
    std::vector<std::string> lista, no;
    std::map<std::string, std::string> png, texto;  // de cada acción: la imagen, en base64, y «nombre|cómo está»
    int listas = 0, imagenes = 0, mal = 0;

private:
    Tcp c_;
    std::string b_;
};
// Un Tangent Hub con una Ripple
class HubSimulado {
public:
    HubSimulado();
    ~HubSimulado();
    int Puerto() const { return puerto_; }
    bool Conecta(std::string& programa, std::string& carpeta, unsigned& modo);  // espera al programa, le saluda y lee cómo se presenta
    void Mueve(unsigned mando, float cuanto);
    void Orden(int cual, unsigned id);        // 3, a cero; 4, pide el valor; 8, pulsa un botón; 11, lo suelta
    void Oye(int ms);                         // lee lo que haya llegado
    std::map<unsigned, std::pair<float, bool>> valores;  // el último de cada mando, y si está a cero
    std::vector<std::string> textos;

private:
    void Manda(const std::string& m);
    bool Mensaje(std::string& m, int ms);
    int puerto_ = 0;
    std::string llega_;
    class Tcp *oye_, *con_;
};
