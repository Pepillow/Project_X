// Curvas de un nodo: puntos sueltos (x, y, x, y…) con x de 0 a 1, ordenados. La misma función las dibuja y las aplica.
// De hue: hh, hs y hl (dan la vuelta: el 1 es otra vez el rojo), ls y ss. En ellas y es un desplazamiento de −1 a 1.
// RGB: m, r, g y b, donde y es la salida. Sin puntos, la curva no hace nada.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "ColorGpu.h"

using Curvas = std::map<std::string, std::vector<double>>;
constexpr int kMaxPuntos = 16;

bool CurvaDaVuelta(const std::string& id);
bool CurvaRgb(const std::string& id);
double CurvaCero(const std::string& id, double x);                               // lo que vale sin tocar
std::vector<double> CurvaDePartida(const std::string& id);                       // los puntos que se ofrecen para empezar
bool CurvaNeutra(const std::string& id, const std::vector<double>& p);
double CurvaValor(const std::string& id, const std::vector<double>& p, double x);
std::vector<double> CurvaVieja(const std::string& id, const std::vector<double>& v);  // de antes, con valores en sitios fijos
// Un paso de la GPU con la curva ya tabulada. 'luz': la imagen ya está convertida para la pantalla (detrás de la ODT)
bool PasoDeCurvas(const Curvas& c, bool hue, bool luz, PasoColor& p, double fuerza = 1);  // fuerza: cuánto de lo que hacen, de 0 a 1
void AplicaCurvas(const PasoColor& p, float rgb[3]);                             // lo mismo que hace la GPU, en la CPU
