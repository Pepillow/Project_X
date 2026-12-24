// Aparatos USB de tipo HID (el Stream Deck). HidWin.cpp en Windows, HidMac.mm en macOS.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct IHid {
    virtual ~IHid() {}
    virtual bool Escribe(const uint8_t* d, size_t n) = 0;    // informe de salida; el primer byte es su número
    virtual bool Caracteristica(const uint8_t* d, size_t n) = 0;  // «feature report»
    virtual int Lee(uint8_t* d, size_t n, int ms) = 0;       // bytes, con el número delante; 0: nada en ese tiempo; −1: desenchufado
};
struct HidInfo { std::string ruta; int pid = 0; };

namespace hid {
std::vector<HidInfo> Lista(int vid);
std::unique_ptr<IHid> Abre(const std::string& ruta, std::string& err);
bool ElgatoAbierto();  // el programa de Elgato está en marcha, y los dos escribirían a la vez en el aparato
}
