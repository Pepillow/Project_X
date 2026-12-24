// Tomas de tarjeta de mentira, para la autoprueba: entran y salen por las mismas interfaces que las de verdad.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "nucleo/VideoIO.h"

std::unique_ptr<IConnector> TomaSimulada(const std::string& id, const std::string& nombre);
void SenalSimulada(bool hay);  // como quitar o poner el cable de todas las entradas
struct SalidaSimulada { std::vector<uint8_t> datos; int w = 0, h = 0, fila = 0; long cuadros = 0; };
SalidaSimulada UltimoCuadro(const std::string& id);
// Lo que cuenta la cámara conectada a una toma, con los mismos bytes que mandaría una de verdad según los documentos de ARRI y RED
struct CamaraSimulada { int marca = 0; bool rec = false; std::string clip; int ei = 800; };  // 0, nada; 1, ARRI; 2, RED
void SimulaCamara(const std::string& id, const CamaraSimulada& c);
