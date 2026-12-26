// Graba la imagen de una toma SDI. Escucha todos los cuadros de la tarjeta y guarda siempre los últimos: cuando el programa se entera
// de que la cámara está en REC ya han pasado unos cuadros, y así el clip empieza en el mismo cuadro que el original de cámara.
// Con el trigger armado arranca y para ella sola, sin esperar a la interfaz: puede estar parada en un buscador de archivos.
#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "Lector.h"
#include "nucleo/VideoIO.h"

struct Grabacion;  // una en marcha: su cola y su hilo

struct Ojo {  // el REC, leído en los datos que la cámara escribe en la imagen: un recuadro, y cómo está en espera y grabando
    bool on = false;
    double x = .8, y = 0, w = .1, h = .06;           // de 0 a 1
    std::vector<uint8_t> espera, graba;              // lo que se veía en cada caso (OjoAhora)
    bool operator==(const Ojo& o) const { return on == o.on && x == o.x && y == o.y && w == o.w && h == o.h && espera == o.espera && graba == o.graba; }
};
double Distancia(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b);  // entre dos muestras; −1 si falta alguna

class Grabadora {
public:
    struct Estado {
        bool parada = false;            // ya no entran más cuadros
        bool fin = false;               // ya está cerrada en el disco
        int64_t cuadros = 0;            // lo que dura lo que ya está escrito, en cuadros
        double dura = 0;                // lo que durará, en segundos
        int64_t perdidos = 0;           // los que faltan (el disco o el ordenador no daban abasto, o no llegaron)
        double fps = 0;
        double hace = 0;                // segundos desde su primer cuadro
        SignalData datos;               // lo que contaba la cámara mientras grababa
        std::string tc, ruta, error;
    };
    Grabadora();
    ~Grabadora();
    void Escucha(ICapture* c);          // al abrir la toma, o al volver a abrirla
    // Armada: 'dir' es donde grabará, y 'nombre', por dónde empieza el del archivo
    void Arma(bool si, const std::string& dir = "", const std::string& nombre = "", int perfil = 2);
    bool HayPendiente() const;          // ha arrancado sola y nadie la ha recogido
    // trigger: desde el cuadro en que la cámara entró en REC (o la que ya haya arrancado sola); si no, desde ahora
    // antes: segundos hacia atrás, si el REC ha llegado por red y tarde
    std::shared_ptr<Grabacion> Empieza(const std::string& dir, const std::string& nombre, int perfil, bool trigger, double antes = 0);
    void Guarda(double seg);            // cuánto se tiene siempre guardado, para poder empezar antes
    void Mira(const Ojo& o);
    std::vector<uint8_t> OjoAhora() const;  // lo que hay ahora en el recuadro
    int OjoDice() const;                // −1 no se reconoce, 0 en espera, 1 grabando
    bool Foto(const Caja& c, ImagenBgr& im) const;  // esa parte del último cuadro, para leerla
    void ParaConLaCamara();             // la que está en marcha, aunque empezara a mano
    void Para(bool trigger);            // hasta el último cuadro en REC; si no, hasta ahora. Se cierra sola, aparte

private:
    struct Oido;
    std::shared_ptr<Oido> o_;
};
Grabadora::Estado Ver(const Grabacion& g);
void Espera(Grabacion& g);              // a que esté en el disco
