// El Stream Deck, a través del programa de Elgato, para que conviva con los demás plugins. El de Project X está en streamdeck/ y se
// conecta aquí, en este mismo ordenador. Qué se dicen, al principio de su plugin.js.
#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct Tecla {  // lo que se ve en una tecla
    enum Dibujo { Nada, Rec, Reproducir, Pausa, CuadroAtras, CuadroAlante, MarcaAtras, MarcaAlante };
    std::string a, b;                    // el nombre, en una o dos líneas, y debajo, pequeño, cómo está
    unsigned fondo = 0x2a2d30, color = 0xe3e3e3;
    Dibujo dibujo = Nada;
    bool operator==(const Tecla& o) const { return a == o.a && b == o.b && fondo == o.fondo && color == o.color && dibujo == o.dibujo; }
};

class StreamDeck {
public:
    static constexpr int kPuerto = 51823, kVersion = 1, kLado = 144;  // 144: las teclas más finas; el programa de Elgato las reduce para las demás
    struct Opcion { std::string tipo, titulo, id, nombre; };          // tipo: en cuál de las acciones del plugin sale
    struct Suceso { std::string id; enum Que { Pulsa, Suelta, Gira } que; int pasos; };
    explicit StreamDeck(const std::string& fuente, int puerto = kPuerto);  // fuente: el .ttf; puerto 0: el que haya libre
    ~StreamDeck();
    void Lista(const std::vector<Opcion>& v);   // lo que se puede elegir
    std::vector<std::string> Pide() const;      // las acciones que están a la vista
    void Pon(const std::map<std::string, Tecla>& t);
    void No(const std::string& id);             // ahora no se puede
    std::vector<Suceso> Toma();
    int Version() const;                        // la del plugin; 0: no está conectado
    int Puerto() const;
    std::string Nota() const;                   // por qué no se puede usar, si se sabe

    static std::vector<uint8_t> Pinta(const Tecla& t, int px, const std::vector<uint8_t>& ttf);  // RGB

private:
    void Hilo();
    void Mensaje(const std::string& m);
    std::vector<uint8_t> ttf_;
    mutable std::mutex mu_;
    int puerto_, version_ = 0;
    std::string lista_, nota_;
    std::map<std::string, Tecla> teclas_;
    std::vector<std::string> pide_, no_;
    std::vector<Suceso> cola_;
    std::atomic<bool> fin_{false};
    std::thread hilo_;
};
