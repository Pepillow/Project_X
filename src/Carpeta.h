// La carpeta del proyecto abierto. Todo lo suyo va dentro y con rutas relativas, así copiar la carpeta es copiar el proyecto:
//   proyecto.txt, sesion.txt · Clips/Día 3/… · Capturas · Looks y LUT · Importar · Exportar · Copias · Miniaturas
#pragma once
#include <string>
#include <vector>

namespace carpeta {
void Pon(const std::string& dir);                    // vacía: la de ajustes (pruebas, y versiones anteriores)
const std::string& Abierta();
std::string En(const std::string& rel);              // la ruta entera de algo del proyecto
std::string Relativa(const std::string& ruta);       // "@/Clips/…" si está dentro; si no, tal cual
std::string Absoluta(const std::string& ruta);
std::string Bonita(std::string ruta);                // para enseñarla: en Windows, con todas las barras iguales
void CreaTodas(const std::string& dir);              // la carpeta y las que falten por el camino
void Estructura(const std::string& dir);             // crea la carpeta y las de dentro

bool Existe(const std::string& ruta);
bool EsCarpeta(const std::string& ruta);
struct Cosa { std::string nombre; bool carpeta = false, enlace = false; unsigned long long bytes = 0; long long fecha = 0; };
std::vector<Cosa> Lista(const std::string& dir);     // por orden alfabético
bool Copia(const std::string& de, const std::string& a);  // un archivo o una carpeta entera
bool Mueve(const std::string& de, const std::string& a);
bool Borra(const std::string& archivo);              // solo un archivo
std::string Libre(const std::string& dir, const std::string& nombre, const std::string& ext = "");  // "nombre", "nombre (2)"…
std::string Sano(const std::string& nombre);         // sin lo que no vale en un nombre de archivo
unsigned long long Queda(const std::string& dir);    // bytes libres en ese disco
}  // namespace carpeta
