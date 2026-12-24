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

#include "nucleo/VideoIO.h"

struct Grabacion;  // una en marcha: su cola y su hilo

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
    std::shared_ptr<Grabacion> Empieza(const std::string& dir, const std::string& nombre, int perfil, bool trigger);
    void ParaConLaCamara();             // la que está en marcha, aunque empezara a mano
    void Para(bool trigger);            // hasta el último cuadro en REC; si no, hasta ahora. Se cierra sola, aparte

private:
    struct Oido;
    std::shared_ptr<Oido> o_;
};
Grabadora::Estado Ver(const Grabacion& g);
void Espera(Grabacion& g);              // a que esté en el disco
