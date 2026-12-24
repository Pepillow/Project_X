// El Stream Deck, directo por USB, sin el programa de Elgato. Protocolo: https://docs.elgato.com/streamdeck/hid/ para los de
// ahora; el del primer modelo (2017) y el Mini, de https://github.com/abcminiuser/python-elgato-streamdeck
#pragma once
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Hid.h"

struct Tecla {  // lo que se ve en una tecla
    enum Dibujo { Nada, Rec, Reproducir, Pausa, CuadroAtras, CuadroAlante, MarcaAtras, MarcaAlante };
    std::string a, b;                    // el nombre, en una o dos líneas, y debajo, pequeño, cómo está
    unsigned fondo = 0x2a2d30, color = 0xe3e3e3;
    Dibujo dibujo = Nada;
    bool operator==(const Tecla& o) const { return a == o.a && b == o.b && fondo == o.fondo && color == o.color && dibujo == o.dibujo; }
};

class StreamDeck {
public:
    struct Modelo { int pid; const char* nombre; int cols, filas, px; enum Como { Actual, Derecho, Primero, Mini } como; };  // Derecho: la imagen no va girada
    struct Pulsa { int tecla; bool abajo; };  // la tecla, contando por filas
    struct Usb {                              // en las pruebas, uno de mentira
        std::function<std::vector<HidInfo>()> lista;
        std::function<std::unique_ptr<IHid>(const std::string&, std::string&)> abre;
        std::function<bool()> elgato;
    };
    explicit StreamDeck(const std::string& fuente, Usb usb = {});  // fuente: el .ttf
    ~StreamDeck();
    void Pon(const std::vector<Tecla>& t, int brillo);
    std::vector<Pulsa> Toma();
    Modelo Cual() const;                      // pid 0: no hay
    std::string Nota() const;                 // por qué no hay, si se sabe

    static const std::vector<Modelo>& Modelos();
    static std::vector<uint8_t> Pinta(const Tecla& t, int px, const std::vector<uint8_t>& ttf);  // RGB

private:
    void Hilo();
    bool Manda(IHid& h, const Modelo& m, int tecla, const Tecla& t);
    Usb usb_;
    std::vector<uint8_t> ttf_;
    mutable std::mutex mu_;
    std::condition_variable cv_;
    bool fin_ = false;
    std::vector<Tecla> teclas_;
    int brillo_ = 70;
    std::vector<Pulsa> cola_;
    Modelo cual_ = {0, "", 0, 0, 0, Modelo::Actual};
    std::string nota_;
    std::thread hilo_;
};
