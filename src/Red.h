// Conexión TCP mínima, igual en Windows y en macOS. No bloquea más de lo que se le diga.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

class Tcp {
public:
    Tcp() = default;
    ~Tcp() { Cierra(); }
    Tcp(const Tcp&) = delete;
    Tcp& operator=(const Tcp&) = delete;
    bool Conecta(const std::string& ip, int puerto, int ms, std::string& err);
    bool Envia(const void* d, size_t n, int ms = 2000);  // todo o nada
    int Recibe(void* d, size_t n, int ms);               // bytes; 0: no ha llegado nada en ese tiempo; −1: se ha cortado
    void Espera(bool escribir, int ms);                  // hasta que se pueda leer (o escribir), o pase ese tiempo
    static void Espera(const Tcp& a, const Tcp& b, int ms);  // a que llegue algo por cualquiera de las dos
    intptr_t Zocalo() const { return s_; }
    void Cierra();
    bool Abierta() const { return s_ != -1; }
    // el otro extremo, para las pruebas
    bool Escucha(int& puerto);                           // 0: el que haya libre
    bool Acepta(Tcp& c, int ms);

private:
    intptr_t s_ = -1;
};
