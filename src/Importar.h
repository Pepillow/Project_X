// Lo que llega: CDL, ALE, EDL y AMF. Se leen, se busca de qué clip es cada uno y se dice cuáles son seguros y cuáles hay que mirar.
// No toca nada: quien aplica es Motor.
#pragma once
#include <string>
#include <vector>

#include "Modelo.h"
#include "nucleo/Lut.h"

bool EsColor(const std::string& archivo);     // por su extensión: cdl, cc, ccc, ale, edl, amf
bool LeeColor(const std::string& ruta, std::vector<ColorLeido>& v, std::string& err);
std::string TextoDe(const std::string& datos);  // a UTF-8, venga como venga
// Los clips que encajan, entre esos (vacío: todos). 'por' dice por qué; por timecode sin saber el rollo nunca es seguro.
std::vector<std::string> BuscaClip(const Proyecto& p, const std::vector<std::string>& entre, const ColorLeido& c, std::string& por, bool& seguro);
// A qué clip va cada uno. 'todo': también encima de lo retocado a mano (se ha pedido para ese clip).
std::vector<Llegado> ReparteColor(const Proyecto& p, const std::vector<ColorLeido>& v, const std::vector<std::string>& entre, bool todo);
bool MismoClip(const std::string& a, const std::string& b);  // en mayúsculas: cámara, rollo y número, aunque uno lleve la cola larga y el otro no
Mandos CdlAMandos(const Cdl& c);
bool IgualCdl(const Cdl& a, const Cdl& b, double tol = 1e-4);  // un ALE solo trae cuatro decimales
// 'luts': los nombres con los que se han cargado sus CLF
void PonColor(Look& l, const ColorLeido& c, const std::vector<std::string>& luts);
bool LeeClf(const std::string& ruta, Lut3D& l, std::string& err);  // un LUT 3D en ACEScct, como los de DaVinci y los nuestros

// Identificadores de la Academia para los AMF, comprobados en su lista oficial
const char* AmfDeOdt(const std::string& odt);
std::string OdtDeAmf(const std::string& id);
const char* AmfDeIdt(const std::string& idt, Pipe p);
extern const char* const kGamaAmf;  // la compresión de gama de ACES 1.3
std::string IdtDeAmf(const std::string& id);
