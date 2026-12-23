// Lo que sale del programa: CDL, EDL para ColorTrace, AMF y CSV de metadatos para DaVinci. Formatos probados con DaVinci.
#pragma once
#include <string>
#include <vector>

#include "Modelo.h"

struct OpcionesExportar {
    bool cdl = true, amf = true, edl = false, csv = false;
    int cdlTipo = 0;      // 0 .cdl uno por clip, 1 .cc uno por clip, 2 .ccc uno para todos
    int edlTipo = 0;      // 0 uno por cámara y rollo, 1 uno para todos
    std::string carpeta;
    std::vector<std::pair<std::string, std::string>> piezas = {{"clip", ""}};  // campo y, si es "txt", su texto
    std::string sep = "_";
};
struct Archivo { std::string nombre, datos; };

std::string Numero(double v);  // 6 decimales con punto, sin depender del idioma del sistema
std::string NombreArchivo(const Proyecto& p, const Clip& c, const OpcionesExportar& o);
std::string ExtensionDe(const Clip& c);
std::string TextoCdl(const std::vector<std::pair<std::string, Cdl>>& v, int tipo);
std::string TextoEdl(const std::string& titulo, const std::vector<const Clip*>& v);
std::string TextoCsv(const Proyecto& p, const std::vector<const Clip*>& v);  // UTF-16, como el que exporta DaVinci
// AMF v2 de una salida; "" si la ODT aún no tiene identificador comprobado. 'nota' dice por qué.
std::string TextoAmf(const Clip& c, const std::string& salida, std::string& nota);
std::vector<Archivo> PreparaExportar(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesExportar& o, std::vector<std::string>& notas);
bool EscribeExportar(const std::vector<Archivo>& v, const std::string& carpeta, std::string& err);
