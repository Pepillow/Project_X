// Lo que Project X necesita del sistema: ventana con la interfaz (Dear ImGui), diálogos, rutas,
// fuentes. Una implementación por plataforma: PlatformWin.cpp (Windows, Direct3D 11)
// y PlatformMac.mm (macOS, Metal). El resto del programa no sabe en qué sistema está.
#pragma once
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

class Compositor;

// Programa principal (App.cpp), común a todas las plataformas.
int ProjectXMain(int argc, char** argv);

namespace plat {

// ---- proceso y archivos
std::string ConfigPath(const char* file);   // carpeta de ajustes del usuario (+ archivo)
void SetConfigDir(const std::string& dir);  // otra carpeta de ajustes, para las pruebas
bool AlDisco(FILE* f);                      // que lo escrito esté de verdad en el disco, no en memoria
bool Sustituye(const std::string& nuevo, const std::string& ruta, const std::string& anterior);  // de una vez: nunca queda a medias
std::string DocumentsPath();                // la carpeta Documentos del usuario, sin barra final
std::string BundledPath(const char* name);  // recurso incluido con la app (junto al .exe o dentro del .app)
void MakeDir(const std::string& path);
FILE* OpenFile(const std::string& utf8Path, const char* mode);  // rutas UTF-8 con acentos
void StartGuardian();                       // vigilante: si el programa muere, deja las tarjetas AJA en negro y libres
void SetNoDialogs(bool on);                 // autoprueba: sin ventanas modales
void ShowError(const std::string& msg);
// Buscadores del sistema. No paran el programa: se abren aparte y, al elegir, llaman a la función desde AtiendeBuscador, en
// el hilo de la interfaz y fuera del dibujo. Si se cancela, no la llaman. Solo hay uno a la vez. Lo que la función necesite
// de la pantalla, por su nombre y no por referencia: mientras tanto puede haber cambiado.
// 'ext' sin punto; varias, separadas por ';' ("mov;mp4;png").
using Luego = std::function<void(const std::vector<std::string>&)>;  // vacío: cancelado
struct Pedido { enum Que { Archivos, Carpeta, Guardar } que = Archivos; std::string titulo, filtro, ext, nombre; bool varios = false; };
void Pide(const Pedido& p, Luego l);
void PideArchivos(const std::string& titulo, const char* filtro, const char* ext, bool varios, Luego l);
void PideArchivo(const std::string& titulo, const char* filtro, const char* ext, std::function<void(const std::string&)> f);
void PideCarpeta(const std::string& titulo, std::function<void(const std::string&)> f);
void PideGuardar(const std::string& titulo, const char* filtro, const char* ext, const std::string& nombre, std::function<void(const std::string&)> f);
bool Buscando();
void AtiendeBuscador();                     // una vez por cuadro
bool AlFrente();                            // false si se está usando otro programa
void RespondeBuscador(const std::vector<std::string>& r);  // autoprueba: lo que contesta el próximo, sin abrirlo
std::string DiceManeja();                                  // y qué ha hecho
bool ManejaBuscador(const std::string& ruta, double seg);   // autoprueba: espera al de verdad, lo deja abierto ese tiempo, escribe la ruta y acepta. False: aquí no se puede
void AbreBuscador(const Pedido& p, std::function<void(std::vector<std::string>)> entrega);  // el de cada sistema
// Archivos soltados en la ventana principal desde el último fotograma (y dónde, en coordenadas de ImGui).
bool TakeDroppedFiles(std::vector<std::string>& files, float& x, float& y);
bool ALaPapelera(const std::string& ruta);  // false si no se ha podido: no lo borra del todo
void OpenFolder(const std::string& path);  // en el Explorador o el Finder
bool AbreArchivo(const std::string& path);   // con el programa que le toque; false si no hay ninguno

// ---- fuentes del sistema para la interfaz (rutas vacías si no hay)
struct Fonts {
    std::string regular, bold;
};
Fonts SystemFonts();

// ---- ventana principal con ImGui
// Crea la ventana y los backends de ImGui (el contexto de ImGui ya debe existir).
bool CreateMainWindow(int w, int h, bool maximized, Compositor& comp, std::string& err);
float WindowDpi();                    // escala de la interfaz (1 = 100 %)
float FontRasterScale();              // resolución a la que dibujar las fuentes (2 en Retina; 1 en Windows)
bool PumpEvents();                    // procesa eventos; false si hay que cerrar
float TakeDpiChange();                // > 0: la escala ha cambiado (otra pantalla, ajustes)
void SetWindowSize(int w, int h);     // autoprueba
void BeginFrame(std::mutex& gpu);     // antes de ImGui::NewFrame
// Dibuja la interfaz y la presenta. Con 'screenshot' no vacío guarda la imagen (PPM) ahí.
void EndFrame(std::mutex& gpu, const std::string& screenshot);
void DestroyMainWindow();

// ---- ventana externa: otro layout en otro monitor del ordenador. Se arrastra al monitor y doble clic (o F)
// la pone a pantalla completa; Esc la devuelve a ventana. El lienzo es su tamaño en píxeles.
// Ventanas virtuales (hasta kExtWindows): cada una con su layout, para llevarla a otro monitor.
constexpr int kExtWindows = 4;
struct Sitio { int x = 0, y = 0, w = 0, h = 0; bool entera = false; };  // de una ventana; w = 0: sin saber
void MainWindowSitio(Sitio& s);                 // no cambia nada si está minimizada
void MainWindowPon(const Sitio& s);             // si esa pantalla ya no está, no la mueve
void ExtWindowSitio(int i, Sitio& s);
void ExtWindowPon(int i, const Sitio& s);
bool ExtWindowOpen(int i, const char* title);   // la crea o la muestra
void ExtWindowClose(int i);
bool ExtWindowIsOpen(int i);                    // false si el usuario la ha cerrado
void ExtWindowSize(int i, int& w, int& h);      // píxeles del lienzo (0 si no hay ventana)
bool ExtWindowFullscreen(int i);
void ExtWindowSetFullscreen(int i, bool on);
// Copia la imagen (Compositor::ViewNativeTexture, del tamaño de ExtWindowSize) a la ventana. Con 'gpu' tomado.
void ExtWindowPresent(int i, void* viewTexture, int w, int h);

}  // namespace plat
