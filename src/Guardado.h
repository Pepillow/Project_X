// Autoguardado. No hay opción de guardar: cada cambio va al disco solo, y al abrir el programa sigue como se dejó, también
// después de un cuelgue o de un corte de luz. Cuatro archivos en la carpeta de ajustes: proyecto.txt (clips, looks, grupos...),
// sesion.txt (cómo estaba la pantalla y el color del directo), montaje.txt (cámaras y salidas) y layouts.ini.
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Modelo.h"

// ---- texto por filas: campos separados por tabuladores. La primera fila dice qué es y la última, «fin»: si falta, está a medias
using Fila = std::vector<std::string>;
struct Filas {
    std::string s;
    explicit Filas(const std::string& tipo = "") { if (!tipo.empty()) F({"projectx", "1", tipo}); }
    void F(const Fila& v);
    std::string Fin() { F({"fin"}); return std::move(s); }
};
std::vector<Fila> LeeFilas(const std::string& t);
std::string MontajeViejo(const std::string& t);                    // el de antes del autoguardado, puesto al día
bool Entero(const std::string& t, const std::string& tipo);       // es de ese tipo y está completo
std::string Num(double v);                                         // sin perder decimales
double ANum(const Fila& f, size_t i, double si_no = 0);
std::string ATexto(const Fila& f, size_t i, const std::string& si_no = "");

Zona LeeZona(const Fila& f, size_t i);                              // desde el campo 'i'
void PonLook(Filas& f, const Look& l);
bool LeeLook(const std::vector<Fila>& f, size_t& i, Look& l);      // en 'i', la fila del look; lo deja en la última suya
void PonClip(Filas& f, const char* tipo, const Clip& c);
bool LeeClip(const std::vector<Fila>& f, size_t& i, Clip& c);
std::string TextoProyecto(const Proyecto& p);
bool EsProyecto(const std::string& dir);
bool LeeProyecto(const std::string& t, Proyecto& p);

// ---- archivos
std::string LeeArchivo(const std::string& ruta);
bool EscribeSeguro(const std::string& ruta, const std::string& datos);  // o queda el nuevo entero o sigue el anterior

class Motor;
class Interfaz;
class Guardado {
public:
    Guardado(Motor& m, Interfaz& v) : m_(m), v_(v) {}
    ~Guardado() { Cierra(); }
    void Carga();                 // al arrancar. Deja un aviso si ha habido que tirar de una copia
    void Cuadro();                // cada cuadro: mira una vez por segundo si algo ha cambiado
    void Cierra();                // lo último, y espera a que esté en el disco
    bool Abre(const std::string& dir, std::string& err);                      // otro proyecto: guarda el de ahora y carga ese, con su sesión
    bool Crea(const std::string& nombre, bool copiar, std::string& err);      // en la carpeta de proyectos, y lo abre
    void Atiende();               // lo que pide la ventana de Proyectos
    double cada = 1;              // segundos entre miradas

private:
    struct Cosa { std::string ruta, datos; };
    void Mira();
    void Vacia();                 // espera a que esté todo en el disco
    void LeeGeneral();
    void PonGeneral();
    void PrimeraCarpeta(std::vector<std::string>& di);
    void BuscaProyectos();
    std::string raiz_, abierto_;
    std::vector<std::string> recientes_;
    void Manda(const std::string& ruta, std::string datos, bool siempre = false);
    void Escribe();
    std::string Elige(const std::string& nombre, const std::string& tipo, bool& copia);
    Motor& m_;
    Interfaz& v_;
    std::map<std::string, std::string> ultimo_;  // lo que ya se ha mandado a cada archivo
    std::thread hilo_;
    std::mutex mu_;
    std::condition_variable cv_, vacia_;
    bool escribiendo_ = false;
    std::deque<Cosa> cola_;
    std::vector<std::string> fallos_;            // rutas que no se han podido escribir
    bool acaba_ = false, cargado_ = false;
    double t_ = 0, tCopia_ = 0, tArranque_ = -1;
    std::string copiado_;
    bool estable_ = false;
};
