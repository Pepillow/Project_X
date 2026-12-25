// El router de vídeo por red: qué recibe cada destino. Blackmagic Videohub (su protocolo es público: texto por TCP) y AJA Kumo (el
// que usa su página web, HTTP y JSON). Entradas y salidas, numeradas desde 0. Habla en su hilo.
// Probado con routers simulados; con uno de verdad, por probar.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct EstadoRouter {
    bool dentro = false;
    std::string nota, modelo;                   // por qué no está conectado, o lo que no ha aceptado
    std::vector<std::string> entradas, salidas; // sus nombres
    std::vector<int> ruta;                      // por salida, la entrada que recibe; −1, no se sabe
    std::vector<bool> fija;                     // bloqueada en el router
};
class RouterRed {
public:
    enum Marca { Videohub, Kumo };
    RouterRed(Marca m, const std::string& sitio, const std::string& clave = "");
    ~RouterRed();                               // no espera a la red
    EstadoRouter Ver() const;
    void Pon(const std::vector<std::pair<int, int>>& v);  // salida y entrada
    struct Dentro;

private:
    std::shared_ptr<Dentro> d_;
};
