// Datos auxiliares de la señal SDI (los que van en el HANC y en el VANC): si la cámara está grabando, el nombre
// del clip, el EI… Cada marca los manda a su manera:
// - ARRI: «ARRI SDI Metadata», 25/07/2023. El REC, en un paquete propio del HANC; lo demás, en un bloque de 4096 bytes en el VANC.
// - RED: «HD-SDI HANC Metadata Information», 910-0084 Rev C. Todo en los grupos binarios del timecode.
// De las demás no hay documento: para verlas está el registro (EmpiezaRegistro), que guarda todo lo que cambia.
#pragma once
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

struct AncPacket {
    uint8_t did = 0, sdid = 0;
    uint16_t line = 0;
    bool hanc = false, y = true;
    std::vector<uint8_t> d;  // las palabras de datos, 8 bits de cada una
};

// Los paquetes que entrega el extractor de AJA: FF, dos bytes de posición, DID, SDID, cuántos datos, los datos y la suma
void AncFromGump(const uint8_t* p, size_t n, std::vector<AncPacket>& out);

struct SignalData {  // lo que cuenta la señal
    int rec = -1;                          // −1: no lo dice; 0, en espera; 1, grabando
    bool hanc = false, vanc = false;       // la tarjeta está entregando paquetes de cada sitio
    std::string brand;                     // "ARRI", "RED" o nada
    std::string clip;                      // nombre del clip, tal como lo manda la cámara
    std::map<std::string, std::string> d;  // lo demás, con los nombres del catálogo de campos ("ei", "wb"…)
    std::string timecode;                  // vacío si no llega
};

struct AncKind {  // un tipo de paquete, para enseñarlo
    AncPacket last;
    uint64_t count = 0, changes = 0;
};

class AncReader {
public:
    void Frame(const std::vector<AncPacket>& p, double fps);           // todos los de un cuadro
    void UserBits(uint32_t bits, double fps);                          // los del timecode, si la tarjeta los da aparte
    void Reset();                                                      // sin señal
    SignalData Data() const;
    int RecAhora() const;                                              // el del último cuadro, sin esperar a que se repita
    std::vector<AncKind> Kinds() const;
    // Registro: cada paquete, solo cuando cambia, con su momento. Lo escribe quien llama a SacaRegistro.
    void EmpiezaRegistro(const std::string& cabecera);
    void ParaRegistro();
    void Marca(const std::string& texto);
    std::string SacaRegistro();
    bool Registrando() const;

private:
    struct Red {  // un orden posible de los grupos binarios
        uint8_t bloque[2][8] = {};
        bool hay[2] = {false, false};
        int alternos = 0, mi = -1;
    };
    void PonRec(int r, const char* marca);
    void Arri(const AncPacket& p);
    void ArriBloque(const std::vector<uint8_t>& b);
    void Timecode(const AncPacket& p, double fps);
    void PruebaRed(Red& r, const uint8_t g[8]);
    double T() const;

    mutable std::mutex m_;
    SignalData s_;
    int recVisto_ = -1, recVeces_ = 0;
    std::map<uint8_t, std::vector<uint8_t>> mensajes_;                 // los bloques de ARRI, según llegan
    std::map<uint8_t, int> sigue_;
    Red red_[2];
    std::map<uint64_t, AncKind> tipos_;
    std::map<uint64_t, std::vector<uint8_t>> previo_;
    bool tcLtc_ = false;
    // registro
    bool reg_ = false;
    std::string texto_;
    std::map<uint64_t, std::vector<uint8_t>> visto_;
    std::chrono::steady_clock::time_point t0_ = std::chrono::steady_clock::now();
};
