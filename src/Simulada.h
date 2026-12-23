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
