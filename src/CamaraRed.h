// La cámara, por red: si está grabando, sus datos y sus mandos (EI, ND, obturador, FPS y blanco). Sirve con cualquier tarjeta, porque
// no depende de lo que traiga la señal. Cada una habla en su hilo; nada de esto espera a la red desde la interfaz.
//  - ARRI: la web que lleva dentro la cámara (HTTP y JSON). Lo que se sabe de ella está en github.com/Pepillow/tiles (MIT).
//  - RED KOMODO y V-RAPTOR: RCP2, JSON por WebSocket.
//  - Sony VENICE: su web, MessagePack por WebSocket. Solo deja entrar a uno a la vez, y pide usuario y contraseña. La FX9, igual, pero solo mirar.
//  - Sony FX3, FX6 y BURANO: Camera Remote (PTP por la red), casi siempre dentro de SSH. Antes de conectar una hay que aceptar las condiciones
//    de Sony (ver NOTICE): de eso se encarga Motor.
// Probado con cámaras simuladas. Con cámaras de verdad, por probar.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "nucleo/Anc.h"

struct MandoRed {
    bool hay = false, escribe = false;
    double v = 0, min = 0, max = 0;
    std::vector<double> op;          // los que se pueden elegir, de menor a mayor; vacío: cualquiera entre min y max
    std::string texto;               // si la cámara no lo da en número
};
struct EstadoRed {
    enum Que { Ei, Nd, Obt, Fps, Wb, Tinte, N };  // ND en densidad (0: sin filtro), obturador en grados, blanco en kelvin
    bool dentro = false;
    std::string nota, modelo;        // por qué no está conectada
    std::string huella;              // la de su SSH, para reconocerla otro día
    SignalData dato;                 // como lo que cuenta la señal SDI, con los mismos nombres
    double hace = 0, margen = 0;     // desde cuándo está así el REC, y cuánto puede haber tardado en decirlo, en segundos
    MandoRed m[N];
};
class CamaraRed {
public:
    enum Marca { Arri, Red, Venice, Fx9, Sony };  // Sony: FX3, FX6 y BURANO
    // huella: la que tenía su SSH la otra vez (vacía: vale cualquiera). id: 32 cifras en hexadecimal, siempre las mismas en este ordenador, para emparejarse
    CamaraRed(Marca m, const std::string& sitio, const std::string& usuario = "", const std::string& clave = "", const std::string& huella = "", const std::string& id = "");
    ~CamaraRed();                    // no espera a la red
    EstadoRed Ver() const;
    void Pon(EstadoRed::Que q, double v);
    void Rec(bool si);
    struct Dentro;                   // lo que comparte con su hilo

private:
    std::shared_ptr<Dentro> d_;
};
