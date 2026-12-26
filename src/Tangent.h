// Mesas de Tangent (Ripple, Element…) a través de Tangent Hub, el programa que se instala con ellas. El Hub espera en este
// ordenador, en el puerto 64246; Project X le dice dónde están los XML con sus mandos y sus botones, y el Hub manda lo que se
// mueve. Protocolo TIPC, documentado por terceros: https://docs.w3cub.com/hammerspoon/hs.tangent
#pragma once
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

class Tangent {
public:
    struct Mando { unsigned id; std::string nombre, corto; double min, max, paso; };
    struct Boton { unsigned id; std::string nombre, corto; };
    struct Suceso { enum Que { Mueve, Restablece, Pulsa, Suelta } que; unsigned id; double cuanto; };
    struct Valor { float v = 0; bool cero = true; bool operator==(const Valor& o) const { return v == o.v && cero == o.cero; } };
    static constexpr unsigned kModo = 0x00010001;

    explicit Tangent(const std::string& carpeta, int puerto = 64246);  // en la carpeta van los XML
    ~Tangent();
    void Define(const std::vector<std::pair<std::string, std::vector<Mando>>>& mandos, const std::vector<std::pair<std::string, std::vector<Boton>>>& botones, unsigned encoder, unsigned boton);  // por grupos; encoder y boton: desde qué número van los nueve de las bolas y los aros, y los dos botones
    std::vector<Suceso> Toma();                          // lo que se ha tocado desde la última vez
    void Valores(const std::map<unsigned, Valor>& v);    // cómo está cada mando: al Hub va lo que cambie
    void Textos(const std::vector<std::string>& t);      // las líneas de estado, en las mesas con pantalla
    bool Conectada() const { return conectada_; }
    std::string Paneles() const;                         // "Ripple"
    bool MapaPropio() const;                             // hay uno guardado desde Tangent Mapper: ese manda sobre el de Project X
    void QuitaMapaPropio();                              // lo aparta, sin borrarlo

    static std::string XmlMandos(const std::vector<std::pair<std::string, std::vector<Mando>>>& m, const std::vector<std::pair<std::string, std::vector<Boton>>>& b);
    static std::string XmlMapa(const char* panel, bool pantalla, unsigned encoder, unsigned boton);

private:
    void Hilo();
    void Lee(const std::string& m);
    bool Manda(const std::string& m);
    std::string carpeta_;
    int puerto_;
    mutable std::mutex mu_;
    std::condition_variable cv_;
    bool fin_ = false, otraVez_ = false;                 // otraVez_: los XML han cambiado
    std::atomic<bool> conectada_{false};
    std::vector<Suceso> cola_;
    std::map<unsigned, Valor> valores_, mandados_;
    std::vector<std::string> textos_, textosM_;
    std::string paneles_;
    class Tcp* red_ = nullptr;
    std::thread hilo_;
};
