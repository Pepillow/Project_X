// Lo que sale del programa: CDL, EDL para ColorTrace, AMF y CSV de metadatos para DaVinci. Formatos probados con DaVinci.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Modelo.h"
#include "nucleo/Lut.h"

struct OpcionesExportar {
    bool cdl = true, amf = true, edl = false, csv = false;
    int cdlTipo = 0;      // 0 .cdl uno por clip, 1 .cc uno por clip, 2 .ccc uno para todos
    int edlTipo = 0;      // 0 uno por cámara y rollo, 1 uno para todos
    bool lut = false, ale = false, imagen = false, informe = false, davinci = false;
    int lutTipo = 0;      // 0 65 puntos, 1 33, 2 17
    int imagenTipo = 0;   // 0 el cuadro central, 1 el primero, 2 uno al azar
    std::string carpeta;
    std::vector<std::pair<std::string, std::string>> piezas = {{"clip", ""}};  // campo y, si es "txt", su texto
    std::string sep = "_";
};
struct Archivo {
    std::string nombre, datos;
    std::function<bool(std::string& datos, std::string& err)> haz;  // lo que cuesta (LUT, imágenes, informe) se hace al escribirlo
    std::string clip;     // AMF · DaVinci workflow: va junto al original de ese clip, y 'nombre' es su ruta entera
};
struct OpcionesMarcas {   // qué imágenes salen de las marcas de unos clips
    int clips = 0;        // 0 todos, 1 la última toma de cada plano, 2 con bandera; desde el 3, los de esa etiqueta
    int marcas = 0;       // 0 todas, 1 sin etiqueta; desde el 2, las de esa etiqueta
    int imagen = 0;       // 0 con look, 1 en log, 2 las dos
    int menu = 0;         // el de la cámara: 0 sin él, 1 con él
    int formato = 0;      // 0 JPG, 1 PNG, 2 TIFF de 16 bits
    int nombre = 0;       // 0 clipname y timecode; 1, delante, escena, plano y toma
};
struct Imagen8 { int w = 0, h = 0; std::vector<unsigned char> rgb; };
struct ImagenF { int w = 0, h = 0; std::vector<float> rgb; };  // de 0 a 1
void Recorta(ImagenF& im, const Zona& z);
Imagen8 A8(const ImagenF& im);
struct Original { std::string dir, nombre, ext; };  // un original de cámara
struct Cocina {           // lo que necesita la GPU o leer un vídeo; lo pone Motor (Cocina.cpp)
    std::function<int(const std::string&)> id;                                                         // un LUT cargado
    std::function<bool(const std::string&, Lut3D&)> cargado;                                            // y sus puntos
    std::function<bool(const std::vector<PasoColor>&, int, Lut3D&, std::string&)> lut;                   // esos pasos en un LUT de n puntos
    std::function<bool(const Clip&, double, int, bool, Imagen8&, std::string&)> cuadro;                  // clip, segundo, ancho, si vale la miniatura
    std::function<bool(const Clip&, double, bool, const Zona&, ImagenF&, std::string&)> foto;            // clip, segundo, en log, qué zona; a su tamaño
    std::function<bool(Imagen8&)> logo;
    std::map<std::string, Original> originales;                                                        // por clip
    int davinciSalida = 0;                                                                             // si hay SDR y HDR: 0 SDR, 1 HDR
};

std::string Numero(double v);  // 6 decimales con punto, sin depender del idioma del sistema
std::string NombreArchivo(const Proyecto& p, const Clip& c, const OpcionesExportar& o);
std::string ExtensionDe(const Clip& c);
std::string TextoCdl(const std::vector<std::pair<std::string, Cdl>>& v, int tipo);
std::string TextoEdl(const std::string& titulo, const std::vector<const Clip*>& v);
std::string TextoCsv(const Proyecto& p, const std::vector<const Clip*>& v);  // UTF-16, como el que exporta DaVinci
// AMF v2 de una salida; "" si la ODT aún no tiene identificador comprobado. 'nota' dice por qué.
std::string TextoAmf(const Clip& c, const std::string& salida, std::string& nota, const std::string& clf = "", const Original* original = nullptr);
std::string PuedeAmf(const Clip& c, const std::string& salida);              // por qué no; "" si puede
bool PideClf(const Look& l, const std::string& salida);                       // curvas o LUT antes de la ODT
std::vector<PasoColor> PasosClf(const Look& l, const std::string& salida, const std::function<int(const std::string&)>& id);  // de ACEScct a ACEScct
std::string TextoClf(const Lut3D& l, const std::string& nombre);              // un LUT 3D en ACEScct
std::string TextoAle(const Proyecto& p, const std::vector<const Clip*>& v, int fps);
std::string Jpg(const Imagen8& im, int calidad = 93);
std::string InformePdf(const Proyecto& p, const std::vector<const Clip*>& v, const Cocina* k);  // Informe.cpp
// Sin 'k' no se hacen los que la necesitan. 'nombres': solo cómo se llamarán, para enseñarlo mientras se eligen las opciones.
// 'p' y los clips tienen que seguir vivos mientras se escribe.
std::vector<Archivo> PreparaExportar(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesExportar& o, std::vector<std::string>& notas, const Cocina* k = nullptr, bool nombres = false);
std::vector<std::pair<const Clip*, Marca>> MarcasDe(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesMarcas& o);
std::vector<Archivo> PreparaMarcas(const Proyecto& p, const std::vector<const Clip*>& v, const OpcionesMarcas& o, const Cocina* k);
std::string Png(const Imagen8& im);
std::string Tiff16(const ImagenF& im);
bool EscribeUno(const Archivo& a, const std::string& carpeta, std::string& err);
bool EscribeExportar(const std::vector<Archivo>& v, const std::string& carpeta, std::string& err);
